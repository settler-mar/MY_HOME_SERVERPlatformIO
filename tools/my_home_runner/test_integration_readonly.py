"""Independent offline checks. Never access a device or start a service."""

import contextlib
import io
import json
import os
import tempfile
import time
import uuid
from unittest.mock import patch
from pathlib import Path
import subprocess
import sys
import unittest


HERE = Path(__file__).resolve().parent
PROJECT = HERE.parents[1]
ADAPTER = HERE / "artifact_adapter.py"
IMAGE = "01451d7fc889df1fbd2d3bb8f8060707063721695f96a8000ca41098a4dfaf23"
BUILD = "cfa94c4da47026915466450f4c8d94aefa2eec32d524bb47d401ccba8579ac4e"
TEST = "46be6bc31dbea850d63fa9800e2d94630568dce0d5df77d413ec261196f86591"


class ActualArtifactTests(unittest.TestCase):
    def invoke(self, **changes):
        request = {
            "schema": 1,
            "stage": "build",
            "project": str(PROJECT),
            "board": 25,
            "version": "3.10.2-5",
            "job_id": "0" * 32,
        }
        request.update(changes)
        result = subprocess.run(
            [sys.executable, "-I", "-B", str(ADAPTER)],
            input=json.dumps(request),
            text=True,
            capture_output=True,
            timeout=30,
            check=True,
        )
        self.assertEqual(result.stderr, "")
        return json.loads(result.stdout)

    def test_exact_existing_build_evidence(self):
        result = self.invoke()
        self.assertEqual(result["status"], "PASS")
        self.assertEqual(result["artifact_sha256"], IMAGE)
        self.assertEqual(result["build_evidence"], BUILD)

    def test_exact_existing_package_evidence(self):
        result = self.invoke(stage="test", artifact_sha256=IMAGE, build_evidence=BUILD)
        self.assertEqual(result["status"], "PASS")
        self.assertEqual(result["test_evidence"], TEST)

    def test_wrong_board_and_version(self):
        for changes in ({"board": 49}, {"version": "3.10.2"}):
            with self.subTest(changes=changes):
                self.assertEqual(self.invoke(**changes)["status"], "HOLD_NOT_ADMITTED")

    def test_wrong_artifact_and_build_evidence(self):
        for image, build in (("0" * 64, BUILD), (IMAGE, "0" * 64)):
            result = self.invoke(stage="test", artifact_sha256=image, build_evidence=build)
            self.assertEqual(result["status"], "HOLD_NOT_ADMITTED")

    def test_reject_executable_actions_and_extra_fields(self):
        for changes in (
            {"stage": "deploy"},
            {"stage": "snapshot"},
            {"stage": "admit"},
            {"stage": "verify"},
            {"command": "true"},
            {"project": "/tmp"},
            {"job_id": "../invalid"},
        ):
            with self.subTest(changes=changes):
                self.assertEqual(self.invoke(**changes)["status"], "HOLD_NOT_ADMITTED")


sys.path.insert(0, str(HERE))
import runner
import install
import runnerctl


class ReadOnlyRunnerTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.addCleanup(os.umask, os.umask(0o077))
        root = Path(self.tmp.name)
        self.home = root / "home"
        self.queue = root / "queue"
        self.service = root / "config" / "test.service"
        self.assertEqual(install.install(self.home, self.queue, self.service),
                         "INSTALLED_READONLY_NO_NETWORK_NO_OTA")

    def request(self, action="status", **changes):
        req = {"schema": 1, "id": uuid.uuid4().hex, "action": action,
               "expires_at": int(time.time()) + 1200}
        req.update(changes)
        return req

    def run_request(self, req):
        name = req["id"] + ".json"
        with runner.Runner(self.home, self.queue) as worker:
            runner.atomic_write(worker.requests, name, req)
            worker.tick()
            return runner.strict_json(runner.read_regular(worker.results, name, runner.MAX_RESULT))

    def test_existing_installation_and_status(self):
        self.assertEqual(install.install(self.home, self.queue, self.service), "EXISTING_READONLY_VERIFIED")
        result = self.run_request(self.request())
        self.assertEqual(result["status"], "PASS")
        self.assertEqual(result["deploy_boards"], [])
        self.assertFalse(result["network"])

    def test_prepare_only_existing_artifact(self):
        result = self.run_request(self.request("prepare", board=25, version="3.10.2-5"))
        self.assertEqual(result["status"], "PASS")
        self.assertEqual(result["artifact_sha256"], IMAGE)
        self.assertFalse(result["deploy_eligible"])
        self.assertEqual(result["phase"], "offline_evidence_only")
        self.assertEqual(result["ota_admission"], "NOT_EVALUATED")

    def test_deny_write_and_network(self):
        for req in (self.request("deploy", board=25, version="3.10.2-5", prepare_id="0" * 32),
                    self.request("ota_health"), self.request("prepare", board=109, version="3.10.2-3")):
            self.assertEqual(self.run_request(req)["status"], "HOLD_NOT_ADMITTED")

    def test_replay_and_changed_id(self):
        req = self.request()
        result = self.run_request(req)
        self.assertEqual(self.run_request(req), result)
        self.assertEqual(self.run_request(dict(req, action="inspect"))["status"], "REJECTED")

    def test_invalid_requests(self):
        for req in (self.request(command="true"), self.request(expires_at=0), self.request("exec")):
            self.assertEqual(self.run_request(req)["status"], "REJECTED")

    def test_symlink_fifo_and_hardlink(self):
        with runner.Runner(self.home, self.queue) as worker:
            req = self.request()
            name = req["id"] + ".json"
            path = self.queue / "requests" / name
            path.symlink_to(self.home / "policy.json")
            worker.tick()
            self.assertEqual(runner.strict_json(runner.read_regular(worker.results, name, runner.MAX_RESULT))["status"], "REJECTED")
            os.mkfifo(path, 0o600)
            worker.tick()
            self.assertEqual(runner.strict_json(runner.read_regular(worker.results, name, runner.MAX_RESULT))["status"], "REJECTED")
            os.link(self.home / "policy.json", path)
            worker.tick()
            self.assertEqual(worker.db.execute("SELECT count(*) FROM jobs").fetchone(), (0,))
            path.unlink()

    def test_missing_ledger_and_partial_installation(self):
        (self.home / "ledger.sqlite3").unlink()
        with self.assertRaises(OSError):
            runner.Runner(self.home, self.queue)
        with self.assertRaises(ValueError):
            install.install(self.home, self.queue, self.service)

    def test_changed_policy_and_directory_mode(self):
        path = self.home / "policy.json"
        path.write_bytes(runner.canonical(dict(runner.policy(self.queue), network=True)))
        with self.assertRaises(ValueError):
            runner.Runner(self.home, self.queue)
        path.write_bytes(runner.canonical(runner.policy(self.queue)))
        self.queue.chmod(0o777)
        with self.assertRaises(ValueError):
            runner.Runner(self.home, self.queue)

    def test_client_status_and_result(self):
        out = io.StringIO()
        with patch.object(runner, "QUEUE", self.queue), patch.object(sys, "argv", ["runnerctl", "status"]), contextlib.redirect_stdout(out):
            runnerctl.main()
        jid = out.getvalue().strip()
        with runner.Runner(self.home, self.queue) as worker:
            worker.tick()
        out = io.StringIO()
        with patch.object(runner, "QUEUE", self.queue), patch.object(sys, "argv", ["runnerctl", "result", jid]), contextlib.redirect_stdout(out):
            runnerctl.main()
        self.assertEqual(json.loads(out.getvalue())["status"], "PASS")


if __name__ == "__main__":
    unittest.main()
