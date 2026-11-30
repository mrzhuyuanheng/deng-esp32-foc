#!/usr/bin/env python3
"""Format/check only shared example C++ sources with clang-format 19."""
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

files = sorted(p for folder in ['include', 'src']
               for p in (root/'examples/common'/folder).rglob('*')
               if p.is_file() and p.suffix in {'.cpp', '.hpp'})
if not files:
    parser.error('No shared example C++ sources found.')
if args.write:
    subprocess.run([args.clang_format, '-style=file', '-i', *map(str, files)], check=True)
    print(f'Formatted {len(files)} shared example files.')
else:
    mismatches = []
    for p in files:
        formatted = subprocess.check_output([args.clang_format, '-style=file', str(p)])
        if formatted != p.read_bytes():
            mismatches.append(str(p.relative_to(root)))
    if mismatches:
        print('Run python3 tools/format_common.py --write for:\n' + '\n'.join(mismatches))
        raise SystemExit(1)
    print(f'PASS: {len(files)} shared example files match clang-format 19.')
