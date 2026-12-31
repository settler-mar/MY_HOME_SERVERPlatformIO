"""Build an immutable MY_HOME resource bundle from active preprocessed source."""
import gzip
from fnmatch import fnmatchcase
import hashlib
import io
import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import tempfile

SCHEMA_VERSION = 1
SOURCE_MARKER = re.compile(r'^#\s+\d+\s+"([^"]+)"')
BASE_PATH = re.compile(r'"/pages_base/([^"\r\n]*)"')
TEMPLATE_NAME = re.compile(r'(?:rw/)?[A-Za-z0-9_-][A-Za-z0-9_.-]*\.json')
STATIC_PAGE = re.compile(r'"/pages/((?:config-[a-z]+|login)\.json)"')
CONFIG_ROUTE = re.compile(r'"/#(config-[a-z]+)"')
CHUNK_MAP = re.compile(r'\{((?:\d+:"[A-Za-z0-9_-]+",?)+)\}\[[\w$]+\]\+"\.chunk\.js')
CHUNK_NAME = re.compile(r'\d+:"([A-Za-z0-9_-]+)"')
CHUNK_LITERAL = re.compile(r'''["']/?([A-Za-z0-9_-][A-Za-z0-9_.-]*)\.chunk\.js(?=["'?])''')


class ResourceError(RuntimeError):
    pass


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def canonical_json(value):
    return json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii")


def minify_json(data):
    # Validate strict JSON, then remove only insignificant whitespace.
    # A parse/dump cycle can change numeric tokens or discard duplicate keys.
    def reject_constant(value):
        raise ValueError("Invalid JSON constant")

    text = data.decode("utf-8")
    json.loads(text, parse_constant=reject_constant)
    quoted, escaped = False, False
    result = []
    for char in text:
        if quoted:
            result.append(char)
            if escaped:
                escaped = False
            elif char == "\\":
                escaped = True
            elif char == '"':
                quoted = False
        elif char == '"':
            quoted = True
            result.append(char)
        elif char not in " \t\r\n":
            result.append(char)
    return "".join(result).encode("utf-8")


def active_project_sources(lines, project):
    """Retain preprocessed lines only from src/, not toolchain or secret config."""
    root = Path(project).resolve()
    sources = {}
    name = None
    for line in lines:
        marker = SOURCE_MARKER.match(line)
        if marker:
            name = None
            try:
                path = (root / marker[1]).resolve().relative_to(root)
            except ValueError:
                continue
            if path.parts and path.parts[0] == "src" and path.as_posix() != "src/base/resource_update.h":
                name = path.as_posix()
        elif name:
            sources.setdefault(name, []).append(line)
    return {name: "".join(lines) for name, lines in sources.items()}


def active_templates(sources):
    """Extract resource dependencies, including runtime-selected template names."""
    paths = set()
    for name, source in sources.items():
        for match in BASE_PATH.finditer(source):
            suffix = match[1]
            path = "/pages_base/" + suffix
            if (TEMPLATE_NAME.fullmatch(suffix) and ".." not in suffix and
                    len(path) <= 127):
                paths.add(path)
            elif (name, suffix) not in {
                ("src/module/one-wire.h", ""),
                ("src/module/resender.h", "rw/"),
                ("src/base/web_server.h", ""),
            }:
                raise ResourceError(f"Unknown or unsafe template dependency in {name}")

    onewire = sources.get("src/module/one-wire.h")
    if onewire:
        names = re.findall(r'\bconfigJson\s*\(\s*"([^"]*)"', onewire)
        if not names or any(not re.fullmatch(r"[A-Za-z0-9_-]+", name) for name in names):
            raise ResourceError("OneWire dynamic template names not found")
        paths.update(f"/pages_base/{name}.json" for name in names)

    resender = sources.get("src/module/resender.h")
    if resender:
        mapping = re.search(r"\bBASE_PATH_\s*\[\s*\]\s*=\s*\{([^}]+)\}", resender)
        types = sources.get("src/module/reSender/rule_types.h", "")
        mask_expr = re.search(r"\bresenderRuleTypes\s*=\s*([^;]+);", types)
        if not mapping or not mask_expr:
            raise ResourceError("ReSender dynamic template mapping not found")
        if not re.fullmatch(r'\s*"[A-Za-z0-9_-]+"(?:\s*,\s*"[A-Za-z0-9_-]+")*\s*,?\s*', mapping[1]):
            raise ResourceError("Unsupported ReSender template mapping")
        names = re.findall(r'"([A-Za-z0-9_-]+)"', mapping[1])
        expr = mask_expr[1].strip()
        if not re.fullmatch(r"0[xX][0-9a-fA-F]+[uU]?(?:\s*\|\s*0[xX][0-9a-fA-F]+[uU]?)*", expr):
            raise ResourceError("Unsupported ReSender rule mask")
        mask = 0
        for value in expr.split("|"):
            mask |= int(value.strip().rstrip("uU"), 16)
        if not names or mask >> len(names):
            raise ResourceError("ReSender mask does not match template mapping")
        paths.update(f"/pages_base/rw/{name}.json" for i, name in enumerate(names)
                     if mask & (1 << i))
    if not {"/pages_base/main.json", "/pages_base/config.json"} <= paths:
        raise ResourceError("Core template dependencies not found")
    return paths


def gzip_bytes(data):
    buffer = io.BytesIO()
    with gzip.GzipFile(filename="", mode="wb", fileobj=buffer, mtime=0,
                       compresslevel=9) as output:
        output.write(data)
    return buffer.getvalue()


def read_source(root, device_path):
    path = root / device_path.lstrip("/")
    if (not path.is_file() or not path.resolve().is_relative_to(root.resolve()) or
            any(part.is_symlink() for part in [path, *path.parents] if part != root and part.is_relative_to(root))):
        raise ResourceError(f"Missing or unsafe dependency: {device_path}")
    return path.read_bytes()


def compressed_source(root, path):
    """Always emit gzip siblings for code. The HTTP server prefers .gz."""
    gz_path = path + ".gz"
    if (root / gz_path.lstrip("/")).is_file():
        data = gzip.decompress(read_source(root, gz_path))
    else:
        data = read_source(root, path)
    return gzip_bytes(data)


def webpack_chunks(main):
    """Require every occurrence of a chunk suffix to have a known mapping."""
    chunks = set()
    known_ends = set()
    for mapping in CHUNK_MAP.finditer(main):
        chunks.update(CHUNK_NAME.findall(mapping[1]))
        known_ends.add(mapping.end())
    for literal in CHUNK_LITERAL.finditer(main):
        chunks.add(literal[1])
        known_ends.add(literal.end())
    if any(match.end() not in known_ends for match in re.finditer(r"\.chunk\.js", main)):
        raise ResourceError("Unknown Webpack chunk mapping")
    if any(".." in name or len("/" + name + ".chunk.js.gz") > 127 for name in chunks):
        raise ResourceError("Unsafe Webpack chunk name")
    return chunks


def required_resources(root, sources):
    data = {}
    templates = active_templates(sources)
    static_pages = set()
    for source in sources.values():
        static_pages.update("/pages/" + name for name in STATIC_PAGE.findall(source))
        static_pages.update("/pages/" + name + ".json" for name in CONFIG_ROUTE.findall(source))

    for path in sorted(templates | static_pages):
        try:
            data[path] = minify_json(read_source(root, path))
        except (UnicodeError, ValueError) as error:
            raise ResourceError(f"Invalid JSON dependency: {path}") from error

    # All bundles share one UI. Its webpack runtime selects lazy chunks.
    for path in ("/index.html", "/main.js", "/style.css"):
        data[path + ".gz"] = compressed_source(root, path)
    if any('handleFileRead("/edit.htm")' in source for source in sources.values()):
        data["/edit.htm.gz"] = compressed_source(root, "/edit.htm")
    main = gzip.decompress(data["/main.js.gz"]).decode("utf-8")
    chunks = webpack_chunks(main)
    for name in sorted(chunks):
        path = "/" + name + ".chunk.js"
        data[path + ".gz"] = compressed_source(root, path)

    # The browser requests a favicon independently. Existing user screens can
    # request any shipped /tpls/*.js, regardless of the controller profile.
    data["/favicon.ico"] = read_source(root, "/favicon.ico")
    for path in sorted((root / "tpls").glob("*.js")):
        device_path = "/tpls/" + path.name
        data[device_path + ".gz"] = compressed_source(root, device_path)
    css = gzip.decompress(data["/style.css.gz"]).decode("utf-8")
    for path in sorted(set(re.findall(r'(/img/[A-Za-z0-9_.-]+)', css))):
        data[path] = read_source(root, path)
    return data


def macro_definitions(lines):
    """Read the final macro table from the compiler -dM output."""
    macros = {}
    for line in lines:
        match = re.match(r"^#define ([A-Za-z_][A-Za-z0-9_]*)(?:\s+(.*))?$", line.rstrip())
        if match:
            macros[match[1]] = match[2] or ""
    return macros


def rule_active(rule, macros):
    keys = {"always", "any_of", "all_of", "none_of", "enabled", "referenced"}
    if not isinstance(rule, dict) or set(rule) - keys:
        raise ResourceError("Invalid resource rule")
    condition = set(rule) - {"referenced"}
    if not condition or ("always" in rule and (condition != {"always"} or rule["always"] is not True)):
        raise ResourceError("Resource rule needs an explicit condition")
    if "referenced" in rule and type(rule["referenced"]) is not bool:
        raise ResourceError("Invalid referenced flag")
    for key in ("any_of", "all_of", "none_of", "enabled"):
        if key in rule and (not isinstance(rule[key], list) or not rule[key] or
                any(not isinstance(name, str) or not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", name) for name in rule[key])):
            raise ResourceError(f"Invalid {key} macro list")
    if "any_of" in rule and not any(name in macros for name in rule["any_of"]):
        return False
    if not all(name in macros for name in rule.get("all_of", [])):
        return False
    if any(name in macros for name in rule.get("none_of", [])):
        return False
    for name in rule.get("enabled", []):
        if name not in macros:
            return False
        value = macros[name].strip()
        if not re.fullmatch(r"(?:0[xX][0-9a-fA-F]+|[0-9]+)[uUlL]*", value):
            raise ResourceError(f"Unsupported numeric condition: {name}")
        if int(value.rstrip("uUlL"), 16 if value.lower().startswith("0x") else 10) == 0:
            return False
    return True


def safe_resource_path(path, pattern=False):
    # The resource catalogue must never expose user data or generated pages.
    allowed = r"[A-Za-z0-9_.*-]+" if pattern else r"[A-Za-z0-9_.-]+"
    parts = path.strip("/").split("/")
    if (not path.startswith("/") or path.startswith("//") or ".." in path or
            any(not re.fullmatch(allowed, part) or part.startswith(".") for part in parts) or len(path) > 127):
        raise ResourceError(f"Invalid resource path: {path}")
    if parts[0].lower() in {"config", "configs", "screen", "screens", "log", "logs", "backup", "backups", "user", "users"}:
        raise ResourceError(f"Protected resource path: {path}")
    if parts[0] == "pages" and path not in {"/pages/config-wifi.json", "/pages/config-ethernet.json",
           "/pages/config-mqtt.json", "/pages/config-user.json", "/pages/login.json"}:
        raise ResourceError(f"Generated page is not a resource: {path}")


def resource_category(path):
    """Accept only paths supported by the firmware resource HTTP contract."""
    safe_resource_path(path)
    if re.fullmatch(r"/pages_base/(?:rw/)?[A-Za-z0-9_-][A-Za-z0-9_.-]*\.json", path):
        return "template"
    if (path in {"/index.html.gz", "/main.js.gz", "/style.css.gz", "/edit.htm.gz",
                 "/favicon.ico", "/robots.txt", "/pages/config-ethernet.json",
                 "/pages/config-mqtt.json", "/pages/config-user.json",
                 "/pages/config-wifi.json", "/pages/login.json"} or
            re.fullmatch(r"/[A-Za-z0-9_-][A-Za-z0-9_.-]*\.chunk\.js\.gz", path) or
            re.fullmatch(r"/tpls/[A-Za-z0-9_-][A-Za-z0-9_.-]*\.js\.gz", path) or
            re.fullmatch(r"/img/[A-Za-z0-9_-][A-Za-z0-9_.-]*\.(?:jpg|jpeg|png|gif|ico)", path)):
        return "static"
    raise ResourceError(f"Unsupported resource path: {path}")


def catalogue_paths(root, catalogue, macros, required):
    if type(catalogue.get("schema_version")) is not int or catalogue["schema_version"] != 1 or not isinstance(catalogue.get("files"), dict):
        raise ResourceError("Invalid common resource catalogue")
    selected = set()
    for pattern, rule in catalogue["files"].items():
        safe_resource_path(pattern, pattern=True)
        if not rule_active(rule, macros):
            continue
        if rule.get("referenced"):
            matches = [path for path in required if (path.startswith(pattern) if pattern.endswith("/") else fnmatchcase(path, pattern))]
        elif pattern.endswith("/") or "*" in pattern:
            source = pattern.lstrip("/")
            candidates = (root / source).rglob("*") if pattern.endswith("/") else root.glob(source)
            matches = ["/" + file.relative_to(root).as_posix() for file in candidates if file.is_file()]
            if not matches:
                raise ResourceError(f"Resource rule has no files: {pattern}")
        else:
            matches = [pattern]
        for path in matches:
            resource_category(path)
            selected.add(path)
    missing = sorted(set(required) - selected)
    if missing:
        raise ResourceError("Active dependencies missing from resources.json: " + ", ".join(missing))
    return selected


def select_resources(root, sources, catalogue, macros):
    required = required_resources(root, sources)
    paths = catalogue_paths(root, catalogue, macros, required)
    data = {}
    for path in sorted(paths):
        if path in required:
            data[path] = required[path]
        elif path.endswith(".gz"):
            data[path] = compressed_source(root, path[:-3])
        elif path.endswith(".json"):
            data[path] = minify_json(read_source(root, path))
        else:
            data[path] = read_source(root, path)
    return data


def build_bundle(project, output, profile, version, sources, macros):
    project, output = Path(project), Path(output)
    if not re.fullmatch(r"[A-Za-z0-9_.-]+", profile):
        raise ResourceError("Invalid environment profile")
    if not re.fullmatch(r"\d+\.\d+\.\d+(?:-\d+)?", version):
        raise ResourceError("Invalid firmware version")
    catalogue = json.loads((project / "resources.json").read_text(encoding="utf-8"))
    data = select_resources(project / "data", sources, catalogue, macros)
    files = [
        {"path": path, "size": len(content), "sha256": sha256(content),
         "category": resource_category(path)}
        for path, content in sorted(data.items())
    ]
    manifest = {
        "schema_version": SCHEMA_VERSION,
        "profile": profile,
        "firmware_compatibility": {"version": version},
        "resource_version": sha256(canonical_json(files)),
        "files": files,
    }
    output.parent.mkdir(parents=True, exist_ok=True)
    # Publish a complete bundle. Failure leaves the prior successful bundle
    # intact. Every write stays in the selected environment build directory.
    staging = Path(tempfile.mkdtemp(prefix=".resources-", dir=output.parent))
    backup = staging.with_name(staging.name + "-old")
    try:
        for path, content in data.items():
            relative = PurePosixPath(path).relative_to("/")
            target = staging / "files" / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(content)
        if output.exists():
            output.rename(backup)
        try:
            staging.rename(output)
        except BaseException:
            if backup.exists():
                backup.rename(output)
            raise
    finally:
        if staging.exists():
            shutil.rmtree(staging)
        if backup.exists() and output.exists():
            shutil.rmtree(backup)
    return manifest
