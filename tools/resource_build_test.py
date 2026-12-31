"""Local resource builder tests; no PlatformIO, device, or network required."""
import gzip
import hashlib
import json
from pathlib import Path
import shutil
import runpy
import sys
import types
from unittest.mock import patch
import tempfile
import unittest
from concurrent.futures import ThreadPoolExecutor

from resource_build import (ResourceError, active_project_sources, active_templates,
                            build_bundle, canonical_json, minify_json, webpack_chunks,
                            rule_active, macro_definitions)


PROJECT = Path(__file__).resolve().parent.parent
GLOBAL = 'FileFS.open("/pages_base/main.json");\nFileFS.open("/pages_base/config.json");\n'
BASE = {
    "src/base/global.h": GLOBAL,
    "src/base/web_server.h": 'data["url"] = "/#config-wifi";\n',
}
ONEWIRE = 'String baseJson = "/pages_base/";\nconfigJson("one-wire", "one-wire-25");\nconfigJson("ds1820");\n'
RESENDER = 'const String BASE_PATH_[] = {"empty", "fade", "event"};\nFileFS.open("/pages_base/rw/" + BASE_PATH_[pth-1] + ".json");\nFileFS.open("/pages_base/rw/data.json");\n'


class ResourceBuildTests(unittest.TestCase):
    def setUp(self):
        self.work = tempfile.TemporaryDirectory()
        self.project = Path(self.work.name)
        shutil.copytree(PROJECT / "data", self.project / "data")
        shutil.copyfile(PROJECT / "resources.json", self.project / "resources.json")
        self.output = self.project / "build" / "test" / "resources"

    def tearDown(self):
        self.work.cleanup()

    def build(self, sources=None, profile="test", output=None, macros=None):
        return build_bundle(self.project, output or self.output, profile, "3.10.3-1",
                            sources or BASE, macros or {})

    def test_macro_conditions_and_shared_path(self):
        macros = macro_definitions(["#define ANALOG_PINS {1}\n", "#define FEATURE 0\n", "#define ON 1\n"])
        self.assertTrue(rule_active({"any_of": ["ANALOG_PINS", "COUNTER_PINS"]}, macros))
        self.assertTrue(rule_active({"all_of": ["ANALOG_PINS", "FEATURE"], "none_of": ["OFF"]}, macros))
        self.assertFalse(rule_active({"enabled": ["FEATURE"]}, macros))
        self.assertTrue(rule_active({"enabled": ["ON"]}, macros))
        for name in ("ANALOG_PINS", "COUNTER_PINS"):
            result = self.build(macros={name: ""})
            self.assertIn("/pages_base/blank.json", [f["path"] for f in result["files"]])
        result = self.build(macros={"ANALOG_PINS": "", "COUNTER_PINS": ""})
        self.assertEqual([f["path"] for f in result["files"]].count("/pages_base/blank.json"), 1)

    def test_catalogue_cannot_include_protected_or_unsupported_files(self):
        path = self.project / "resources.json"
        original = json.loads(path.read_text())
        for name in ("/config/wifi.jsonl", "/screen/user.json", "/secret.json", "/pages/generated.json"):
            with self.subTest(name=name):
                catalogue = dict(original, files=dict(original["files"], **{name: {"always": True}}))
                path.write_text(json.dumps(catalogue))
                with self.assertRaises(ResourceError):
                    self.build()

    def test_numeric_modbus_rule(self):
        for value, expected in [("0", False), ("1", True)]:
            result = self.build(macros={"MY_485": "", "MY_485_CUSTOM_MODBUS_ENABLED": value})
            found = any(f["path"].startswith("/pages_base/my_485_custom") for f in result["files"])
            self.assertEqual(found, expected)

    def test_minify_preserves_numeric_tokens_unicode_and_escapes(self):
        original = b' { "x" : -0.0000012300e+005, "y" : "a \\" b", "z" : [1, 2] } '
        result = minify_json(original)
        self.assertEqual(result, b'{"x":-0.0000012300e+005,"y":"a \\" b","z":[1,2]}')
        self.assertEqual(json.loads(result), json.loads(original))
        with self.assertRaises(ValueError):
            minify_json(b'{"x":NaN}')

    def test_active_sources_exclude_inactive_and_non_consumers(self):
        lines = [
            '# 1 "src/base/global.h"\n', GLOBAL,
            '# 12 "/opt/sdk/some.h"\n', '"/pages_base/unrelated.json"\n',
            '# 1 "src/base/resource_update.h"\n', '"/pages_base/nonconsumer.json"\n',
            '# 13 "src/module/analog.h"\n', '"/pages_base/blank.json"\n',
        ]
        sources = active_project_sources(lines, self.project)
        self.assertEqual(active_templates(sources),
                         {"/pages_base/main.json", "/pages_base/config.json", "/pages_base/blank.json"})

    def test_active_dynamic_paths(self):
        sources = dict(BASE, **{"src/module/one-wire.h": ONEWIRE,
                                "src/module/resender.h": RESENDER,
                                "src/module/reSender/rule_types.h":
                                     "static constexpr unsigned resenderRuleTypes = 0x01U | 0x04U;"})
        templates = active_templates(sources)
        self.assertIn("/pages_base/one-wire.json", templates)
        self.assertIn("/pages_base/ds1820.json", templates)
        self.assertIn("/pages_base/rw/data.json", templates)
        self.assertIn("/pages_base/rw/empty.json", templates)
        self.assertIn("/pages_base/rw/event.json", templates)
        self.assertNotIn("/pages_base/rw/fade.json", templates)

    def test_missing_dynamic_mapping_and_unknown_dependency_fail_closed(self):
        for source in ('"/pages_base/unknown/"', '"/pages_base/a b.json"',
                       '"/pages_base/../secret.json"', '"/pages_base/rw/.hidden.json"'):
            with self.subTest(source=source), self.assertRaises(ResourceError):
                active_templates(dict(BASE, **{"src/module/future.h": source}))
        with self.assertRaises(ResourceError):
            active_templates(dict(BASE, **{"src/module/resender.h": RESENDER}))

    def test_template_path_with_dot_is_not_silently_omitted(self):
        path = "/pages_base/feature.v2.json"
        sources = dict(BASE, **{"src/module/future.h": '"' + path + '"'})
        self.assertIn(path, active_templates(sources))
        with self.assertRaises(ResourceError):
            self.build(sources)

    def test_mixed_known_and_unknown_webpack_mapping_fails(self):
        known = '({189:"editor",268:"ha_discovery"}[id]+".chunk.js?v=")'
        self.assertEqual(webpack_chunks(known), {"editor", "ha_discovery"})
        self.assertEqual(webpack_chunks('"/foo.bar.chunk.js?v=1"'), {"foo.bar"})
        with self.assertRaises(ResourceError):
            webpack_chunks(known + ';(unknown[id]+".chunk.js")')
        with self.assertRaises(ResourceError):
            webpack_chunks('({1:"editor",2:unknown}[id]+".chunk.js")')

    def test_bundle_determinism_content_hashes_and_exclusions(self):
        original = {p.relative_to(self.project / "data"): p.read_bytes()
                    for p in (self.project / "data").rglob("*") if p.is_file()}
        manifest = self.build()
        self.assertFalse((self.output / "manifest.json").exists())
        self.assertEqual(manifest["resource_version"],
                         hashlib.sha256(canonical_json(manifest["files"])).hexdigest())
        paths = {entry["path"] for entry in manifest["files"]}
        self.assertTrue({"/main.js.gz", "/index.html.gz", "/style.css.gz",
                         "/signals.chunk.js.gz", "/editor.chunk.js.gz",
                         "/system.chunk.js.gz", "/ha_discovery.chunk.js.gz",
                         "/pages/config-wifi.json", "/pages_base/main.json",
                         "/img/tooplate_body.jpg"} <= paths)
        self.assertFalse(any(path.startswith(("/config/", "/screen/", "/logs/")) for path in paths))
        self.assertNotIn("/pages/main.json", paths)
        self.assertNotIn("/pages/config-mqtt.json", paths)
        for entry in manifest["files"]:
            content = (self.output / "files" / entry["path"].lstrip("/")).read_bytes()
            self.assertEqual(len(content), entry["size"])
            self.assertEqual(hashlib.sha256(content).hexdigest(), entry["sha256"])
            if entry["path"].endswith(".gz"):
                self.assertTrue(gzip.decompress(content))
        self.assertEqual(manifest, self.build())
        self.assertFalse((self.output / "manifest.json").exists())
        self.assertEqual(original, {p.relative_to(self.project / "data"): p.read_bytes()
                                   for p in (self.project / "data").rglob("*") if p.is_file()})

    def test_missing_file_and_missing_chunk_preserve_previous_bundle(self):
        original = self.build()
        previous = {p.relative_to(self.output): p.read_bytes() for p in self.output.rglob("*") if p.is_file()}
        for path in ("pages_base/main.json", "signals.chunk.js.gz"):
            target = self.project / "data" / path
            content = target.read_bytes()
            target.unlink()
            with self.assertRaises(ResourceError):
                self.build()
            self.assertEqual(previous, {p.relative_to(self.output): p.read_bytes() for p in self.output.rglob("*") if p.is_file()})
            target.write_bytes(content)

    def test_parallel_profiles_and_switch_remove_stale_resources(self):
        module = dict(BASE, **{"src/module/analog.h": '"/pages_base/blank.json"'})
        second = self.output.parent.parent / "other" / "resources"
        with ThreadPoolExecutor(max_workers=2) as pool:
            first_future = pool.submit(self.build, module, "test", self.output, {"ANALOG_PINS": ""})
            second_future = pool.submit(self.build, BASE, "other", second)
            first, other = first_future.result(), second_future.result()
        self.assertNotEqual(first["resource_version"], other["resource_version"])
        self.assertEqual(first["profile"], "test")
        self.assertEqual(other["profile"], "other")
        stale = self.output / "files/pages_base/blank.json"
        self.assertTrue(stale.exists())
        self.build()
        self.assertFalse(stale.exists())
        self.assertFalse((second / "files/pages_base/blank.json").exists())


class PlatformTargetsTests(unittest.TestCase):
    class Env:
        def __init__(self):
            self.values = {}
            self.config = {}

        def subst(self, value):
            return value.replace("$PIOENV", "clock").replace("$BUILD_DIR", "/build/clock")

        def Append(self, **values):
            self.values.update(values)

        def Replace(self, **values):
            self.values.update(values)

        def GetProjectOption(self, name):
            return "chain"

        def GetProjectConfig(self):
            return self

        def set(self, section, key, value):
            self.config[section, key] = value

        def BuildProgram(self):
            return self.config["env:clock", "lib_ldf_mode"]

        def AddMethod(self, method, name):
            setattr(self, name, types.MethodType(method, self))

        def Exit(self, code):
            raise SystemExit(code)

    def execute(self, targets):
        env = self.Env()
        scons = types.ModuleType("SCons.Script")
        scons.COMMAND_LINE_TARGETS = targets
        with patch.dict(sys.modules, {"SCons.Script": scons}):
            runpy.run_path(str(PROJECT / "tools/resource_build_pre.py"),
                           init_globals={"Import": lambda _: None, "env": env})
        return env

    def test_stock_fs_targets_share_input_and_dependency_mode(self):
        for targets in (["buildfs"], ["uploadfs"], ["uploadfsota"]):
            with self.subTest(targets=targets):
                env = self.execute(targets)
                self.assertEqual(env.values["PROJECT_DATA_DIR"], "/build/clock/resources/files")
                self.assertEqual(env.BuildProgram(), "chain")
        with self.assertRaises(SystemExit):
            self.execute(["uploadfs", "nobuild"])


if __name__ == "__main__":
    unittest.main()
