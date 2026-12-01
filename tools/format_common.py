#!/usr/bin/env python3
"""Format/check example C++ sources and native host-test support with clang-format 19."""
from pathlib import Path
import argparse
import os
import re
import subprocess

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
mode = parser.add_mutually_exclusive_group(required=True)
mode.add_argument('--check', action='store_true')
mode.add_argument('--write', action='store_true')
parser.add_argument('--clang-format', default=os.environ.get('CLANG_FORMAT', 'clang-format'))
args = parser.parse_args()

try:
    version = subprocess.check_output([args.clang_format, '--version'], text=True)
except (OSError, subprocess.CalledProcessError) as error:
    parser.error(f'{error}; install with: python -m pip install clang-format==19.1.7')
if not re.search(r'\bversion 19\.', version):
    parser.error('Use clang-format 19 (CI pins 19.1.7) for reproducible formatting.')

# Explicit roots avoid formatting SDK downloads, build products or archived HTML.
files = sorted((root / 'examples').glob('*/main/*.cpp'))
files.extend(sorted(
    path for path in (root / 'examples/common').iterdir()
    if path.suffix in {'.hpp', '.cpp'}
))
files.extend(
    root / 'tests' / name
    for name in ['native_example_tests.cpp', 'example_config_tests.cpp',
                 'response_helpers_tests.cpp', 'async_console_tests.cpp', 'serial_console_tests.cpp', 'runtime_state_tests.cpp', 'synchronous_console_tests.cpp']
)
files.extend(sorted(
    path for path in (root / 'tests/native_support').rglob('*')
    if path.is_file() and path.suffix in {'.h', '.hpp', '.cpp'}
))

if not files:
    parser.error('No example C++ sources found.')
if args.write:
    subprocess.run([args.clang_format, '-style=file', '-i', *map(str, files)], check=True)
    print(f'Formatted {len(files)} example/test files.')
else:
    mismatches = []
    for path in files:
        formatted = subprocess.check_output([args.clang_format, '-style=file', str(path)])
        if formatted != path.read_bytes():
            mismatches.append(str(path.relative_to(root)))
    if mismatches:
        print('Run python3 tools/format_common.py --write for:\n' + '\n'.join(mismatches))
        raise SystemExit(1)
    print(f'PASS: {len(files)} example/test files match clang-format 19.')
