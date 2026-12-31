#!/usr/bin/env python3
"""Read-only adapter for the reviewed panel 25 stage5 build, no new build."""
import hashlib
import io
import json
import os
from pathlib import PurePosixPath
import re
import stat
import sys
import zipfile

PROJECT = "/mnt/Files/PlatformIO/Projects/MY_HOME"
STAGE = ".pio/panel-3102-5-stage/"
PROFILE = "industrial_panel_eth01"
VERSION = "3.10.2-5"
BOARD = 25
IMAGE = "01451d7fc889df1fbd2d3bb8f8060707063721695f96a8000ca41098a4dfaf23"
ELF = "ad95d54731176b42e0df9d71cfd8c11a36b1a063d6a8b0da3f24ce6bf1faac88"
LOG = "cfa94c4da47026915466450f4c8d94aefa2eec32d524bb47d401ccba8579ac4e"
ASSETS = "46be6bc31dbea850d63fa9800e2d94630568dce0d5df77d413ec261196f86591"
PACKAGE = "7f88adaabede12de8888883c563f0cd788ee3f50b8710c5310dfc730e318805f"
RELEASE = "b37708d61c26dc27d7b0c24dfa3ad72280bc20a82c64c94c9bb35d4ec4fba6ba"
ROLLBACK = "3ec57b8195e938b01739f9192baf1baa2d11d40a34596470e985a70902304790"
ROLLBACK_ELF = "60db19e474f98d48645c7542f45fed91cf1359fee9475319be0aa53149e55a3e"
SIZE = 1140992
FILE_LIMIT = 32 * 1024 * 1024
SHA = re.compile(r"[0-9a-f]{64}")


class Hold(Exception):
    pass


def require(ok, reason):
    if not ok:
        raise Hold(reason)


def sha(raw):
    return hashlib.sha256(raw).hexdigest()


def strict_json(raw):
    def pairs(items):
        result = {}
        for k, v in items:
            require(k not in result, "duplicate_key")
            result[k] = v
        return result

    def invalid(_):
        raise Hold("invalid_number")

    value = json.loads(raw, object_pairs_hook=pairs, parse_constant=invalid)
    require(type(value) is dict, "expected_object")
    return value


def read_fixed(relative, limit=FILE_LIMIT):
    # Every path is fixed by this reviewed adapter, never selected from a job.
    parts = PurePosixPath(PROJECT + "/" + relative).parts
    require(".." not in parts, "invalid_fixed_path")
    fd = os.open("/", os.O_RDONLY | os.O_DIRECTORY)
    try:
        for name in parts[1:-1]:
            child = os.open(name, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW, dir_fd=fd)
            os.close(fd)
            fd = child
        file = os.open(parts[-1], os.O_RDONLY | os.O_NONBLOCK | os.O_NOFOLLOW, dir_fd=fd)
        try:
            s = os.fstat(file)
            require(stat.S_ISREG(s.st_mode) and s.st_nlink == 1 and s.st_size <= limit, "unsafe_artifact")
            with os.fdopen(file, "rb", closefd=False) as src:
                raw = src.read(limit + 1)
            require(len(raw) == s.st_size and len(raw) <= limit, "artifact_length_changed")
            return raw
        finally:
            os.close(file)
    finally:
        os.close(fd)


def pinned(relative, expected, limit=FILE_LIMIT):
    raw = read_fixed(relative, limit)
    require(sha(raw) == expected, "artifact_digest_mismatch")
    return raw


def verify_build():
    report = strict_json(pinned(STAGE + "prepared-assets.json", ASSETS, 65536))
    release = strict_json(pinned(STAGE + "deployment/release.json", RELEASE, 65536))
    require(report["status"] == "PREPARED_OFFLINE_NOT_ADMITTED"
            and report["board"] == str(BOARD) and report["version"] == VERSION
            and release["version"] == VERSION and set(release["boards"]) == {str(BOARD)},
            "prepared_scope")
    item = release["boards"][str(BOARD)]
    require(item["profile"] == PROFILE and item["bin"] == report["bin"]
            and item["elf"] == report["elf"]
            and item["bin"]["sha256"] == IMAGE and item["bin"]["bytes"] == SIZE
            and item["elf"]["sha256"] == ELF
            and report["build_log"]["sha256"] == LOG, "prepared_identity")
    require(read_fixed(STAGE + "build-exit.txt", 32).strip() == b"0", "build_failed")
    log = pinned(STAGE + "logs/" + PROFILE + ".log", LOG, 1024 * 1024)
    require(b"Processing industrial_panel_eth01" in log
            and b"[SUCCESS]" in log and b"1 succeeded" in log, "build_log_failed")
    image = pinned(STAGE + "build/" + PROFILE + "/firmware.bin", IMAGE)
    elf = pinned(STAGE + "build/" + PROFILE + "/firmware.elf", ELF)
    require(len(image) == SIZE and image[:1] == b"\xe9"
            and elf[:4] == b"\x7fELF" and VERSION.encode() + b"\0" in elf, "image_format")
    return report, image, elf, log


def verify_package(report, image, elf, log):
    require(report["package"]["sha256"] == PACKAGE and report["rollback"]["sha256"] == ROLLBACK
            and report["rollback_elf"]["sha256"] == ROLLBACK_ELF, "package_identity")
    raw = pinned(STAGE + "panel-3.10.2-5-prepared-assets.zip", PACKAGE)
    with zipfile.ZipFile(io.BytesIO(raw)) as package:
        members = package.infolist()
        names = [m.filename for m in members]
        require(len(names) == len(set(names)) <= 32
                and sum(m.file_size for m in members) <= 4 * FILE_LIMIT
                and all(not m.is_dir() and m.file_size <= FILE_LIMIT
                        and not PurePosixPath(m.filename).is_absolute()
                        and ".." not in PurePosixPath(m.filename).parts
                        and not stat.S_ISLNK(m.external_attr >> 16)
                        for m in members), "package_members")
        manifest = {}
        for line in package.read("MANIFEST.sha256").decode("ascii").splitlines():
            digest, name = line.split("  ", 1)
            require(SHA.fullmatch(digest) and name not in manifest, "package_manifest")
            manifest[name] = digest
        require(set(manifest) == set(names) - {"MANIFEST.sha256"}, "package_manifest_scope")
        for name, digest in manifest.items():
            require(sha(package.read(name)) == digest, "package_member_digest")
        # Bind the real build outputs and previous rollback to the validated package.
        require(package.read("firmware/" + PROFILE + ".bin") == image
                and package.read("firmware/" + PROFILE + ".elf") == elf
                and package.read("build.log") == log
                and manifest.get("rollback/" + PROFILE + ".bin") == ROLLBACK
                and manifest.get("rollback/" + PROFILE + ".elf") == ROLLBACK_ELF, "package_outputs")
        # Compare every build-input manifest against the reviewed bytes in the artifact package.
        for key, name in (("input_seal", "build-input-seal.json"), ("source_manifest", "source.sha256"),
                          ("library_manifest", "lib.sha256"), ("dependency_manifest", "deps.sha256"),
                          ("recovery_manifest", "recovery.sha256"), ("source_delta", "source-delta.json"),
                          ("image_manifest", "images.sha256")):
            raw = pinned(STAGE + name, manifest[name])
            require(report[key]["sha256"] == sha(raw) and package.read(name) == raw, "input_manifest")


def adapter(req):
    stage = req.get("stage")
    common = {"schema", "stage", "project", "board", "version", "job_id"}
    expected = common if stage == "build" else common | {"artifact_sha256", "build_evidence"}
    require(stage in ("build", "test") and set(req) == expected
            and type(req["schema"]) is int and req["schema"] == 1
            and req["project"] == PROJECT and type(req["board"]) is int and req["board"] == BOARD
            and req["version"] == VERSION and isinstance(req["job_id"], str)
            and re.fullmatch(r"[0-9a-f]{32}", req["job_id"]), "unsupported_offline_scope")
    if stage == "test":
        require(req["artifact_sha256"] == IMAGE and req["build_evidence"] == LOG, "prepared_mismatch")
    report, image, elf, log = verify_build()
    result = {"status": "PASS", "board": BOARD, "version": VERSION,
              "artifact_sha256": IMAGE, "build_evidence": LOG}
    if stage == "test":
        verify_package(report, image, elf, log)
        # Existing report from prepare_panel25_stage5_assets.py records actual validated
        # package/manifest evidence; this adapter repeats the checks, not board acceptance.
        result["test_evidence"] = ASSETS
    return result


def main():
    try:
        raw = sys.stdin.buffer.read(4097)
        require(len(raw) <= 4096 and not sys.argv[1:], "invalid_request")
        result = adapter(strict_json(raw))
    except (Hold, OSError, ValueError, KeyError, TypeError, RuntimeError, UnicodeError, zipfile.BadZipFile) as error:
        # Do not return arbitrary contents or exception paths.
        result = {"status": "HOLD_NOT_ADMITTED",
                  "reason": str(error) if isinstance(error, Hold) else "offline_evidence_unavailable"}
    print(json.dumps(result, sort_keys=True))


if __name__ == "__main__":
    main()
