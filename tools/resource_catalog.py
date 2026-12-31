#!/usr/bin/env python3
"""Build a selected environment and return its resource catalogue as JSON."""
import argparse
import json
from pathlib import Path
import re
import subprocess
import sys


ROOT = Path(__file__).resolve().parent.parent
PREFIX = 'RESOURCE_CATALOG_JSON='


def build_catalog(profile, project=ROOT):
    if not re.fullmatch(r'[A-Za-z0-9_.-]+', profile):
        raise ValueError('Invalid PlatformIO environment')
    project = Path(project).resolve()
    proc = subprocess.run(['pio', 'run', '-e', profile, '-t', 'resources'], cwd=project,
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=300, check=False)
    output = proc.stdout.decode('utf-8', errors='replace')
    if proc.returncode:
        errors = [line for line in output.splitlines() if line.startswith('Error: resource build:')]
        raise ValueError(errors[-1] if errors else 'PlatformIO resource build failed; run pio manually for diagnostics')
    records = [line[len(PREFIX):] for line in output.splitlines() if line.startswith(PREFIX)]
    if len(records) != 1:
        raise ValueError('Missing or ambiguous resource catalogue response')
    response = json.loads(records[0])
    if response.get('catalog_version') != 2 or response['catalog'].get('profile') != profile:
        raise ValueError('Resource catalogue version or profile mismatch')
    path = Path(response['bundle_path'])
    if not path.is_absolute() or not path.resolve().is_relative_to(project) or not (path / 'files').is_dir():
        raise ValueError('Resource bundle must be inside the project')
    return response


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('environment')
    args = parser.parse_args()
    try:
        print(json.dumps(build_catalog(args.environment), ensure_ascii=False))
        return 0
    except (OSError, ValueError, TypeError, KeyError, subprocess.TimeoutExpired) as error:
        print(f'Resource catalogue: {error}', file=sys.stderr)
        return 1


if __name__ == '__main__':
    sys.exit(main())
