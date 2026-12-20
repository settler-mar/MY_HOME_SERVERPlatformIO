#!/usr/bin/env python3
"""Manage the firmware semantic version.

Rules:
  major - large architecture change or a breaking batch of changes
  minor - new feature or functional block
  patch - bug fix or small release correction
  test - experimental build of the current release (MAJOR.MINOR.PATCH-N)
  release - remove the experimental build suffix
"""

from pathlib import Path
import argparse
import re

ROOT = Path(__file__).resolve().parents[1]
VERSION_FILE = ROOT / "VERSION"
CONFIG_FILE = ROOT / "src" / "base" / "config.h"
VERSION_RE = re.compile(r"^(\d+)\.(\d+)\.(\d+)(?:-(\d+))?$")


def read_version():
    value = VERSION_FILE.read_text().strip()
    match = VERSION_RE.fullmatch(value)
    if not match:
        raise SystemExit(f"Invalid version in {VERSION_FILE}: {value!r}")
    major, minor, patch, test = match.groups()
    return int(major), int(minor), int(patch), int(test) if test else None


def write_version(version):
    major, minor, patch, test = version
    value = f"{major}.{minor}.{patch}"
    if test is not None:
        value += f"-{test}"
    VERSION_FILE.write_text(value + "\n")
    text = CONFIG_FILE.read_text()
    updated, count = re.subn(
        r'(?m)^#define VERSION "\d+\.\d+\.\d+(?:-\d+)?"$',
        f'#define VERSION "{value}"',
        text,
        count=1,
    )
    if count != 1:
        raise SystemExit(f"VERSION define not found in {CONFIG_FILE}")
    CONFIG_FILE.write_text(updated)
    print(value)


def bump(kind):
    major, minor, patch, test = read_version()
    if kind == "major":
        major, minor, patch, test = major + 1, 0, 0, None
    elif kind == "minor":
        minor, patch, test = minor + 1, 0, None
    elif kind == "patch":
        patch, test = patch + 1, None
    elif kind == "test":
        test = 1 if test is None else test + 1
    elif kind == "release":
        test = None
    write_version((major, minor, patch, test))


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("action", choices=("show", "major", "minor", "patch", "test", "release"))
args = parser.parse_args()

if args.action == "show":
    major, minor, patch, test = read_version()
    value = f"{major}.{minor}.{patch}"
    print(value if test is None else f"{value}-{test}")
else:
    bump(args.action)
