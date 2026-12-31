"""PlatformIO post hook: use the exact main.cpp compilation environment."""
Import("env")

from pathlib import Path
import re
import sys
import tempfile

from SCons.Action import Action
from SCons.Script import COMMAND_LINE_TARGETS

sys.path.insert(0, str(Path(env.subst("$PROJECT_DIR")) / "tools"))
from resource_build import ResourceError, active_project_sources, build_bundle, canonical_json, macro_definitions


def prepare_bundle():
    project = Path(env.subst("$PROJECT_DIR"))
    build = Path(env.subst("$BUILD_DIR"))
    profile = env.subst("$PIOENV")
    # BuildProgram has already resolved framework and library dependencies.
    nodes = [node for node in env.Flatten(env.get("PIOBUILDFILES", []))
             if any(Path(str(source)).name == "main.cpp" for source in getattr(node, "sources", []))]
    if len(nodes) != 1:
        raise ResourceError("Cannot identify the main.cpp compilation environment")
    node = nodes[0]
    compiler_env = node.get_executor().get_build_env().Clone()
    compiler_env.Append(CPPDEFINES=["MY_HOME_RESOURCE_SCAN"])
    command = str(compiler_env["CXXCOM"])
    command, count = re.subn(r"(?<!\S)-c(?!\S)", "-E", command)
    if count != 1:
        raise ResourceError("Cannot derive the main.cpp preprocessing command")
    compiler_env.Replace(CXXCOM=command)
    # Execute the actual SCons command so platform-specific quoting, include
    # paths and compile flags remain unchanged. Print only the action label.
    # Preprocessed output can contain credentials; keep it in a temporary file.
    with tempfile.TemporaryDirectory(prefix="my-home-preprocess-") as work:
        output = Path(work) / "main.ii"
        action = Action("$CXXCOM", "Scanning active resource dependencies")
        status = action([compiler_env.File(str(output))], node.sources, compiler_env)
        if status:
            raise ResourceError("Compiler preprocessing failed; check the normal firmware build")
        with output.open(encoding="utf-8", errors="replace") as stream:
            sources = active_project_sources(stream, project)
        compiler_env.Replace(CXXCOM=command.replace("-E", "-E -dM", 1))
        output = Path(work) / "macros.txt"
        status = action([compiler_env.File(str(output))], node.sources, compiler_env)
        if status:
            raise ResourceError("Compiler macro scan failed")
        with output.open(encoding="utf-8", errors="replace") as stream:
            macros = macro_definitions(stream)
    version = (project / "VERSION").read_text().strip()
    manifest = build_bundle(project, build / "resources", profile, version, sources, macros)
    print("Resources: %s, %d files, %d bytes" %
          (profile, len(manifest["files"]), sum(item["size"] for item in manifest["files"])))
    if "resources" in COMMAND_LINE_TARGETS:
        response = {"catalog_version": 2, "bundle_path": str((build / "resources").resolve()),
                    "catalog": manifest,
                    "default_configs": {"available": False, "files": [],
                                        "reason": "firmware_initialization"}}
        print("RESOURCE_CATALOG_JSON=" + canonical_json(response).decode("ascii"))


# Skip IDE metadata operations and firmware upload of a previously built image.
# For normal builds and filesystem targets, generate before the image action.
if not set(COMMAND_LINE_TARGETS) & {"nobuild", "idedata", "compiledb", "compiledbtc", "__test", "envdump", "targets"}:
    try:
        prepare_bundle()
    except (ResourceError, OSError, ValueError) as error:
        print("Error: resource build: %s" % error)
        env.Exit(1)

env.AddCustomTarget("resources", None, lambda target, source, env: 0,
                    title="Build resources", description="Build the selected environment resource bundle")
