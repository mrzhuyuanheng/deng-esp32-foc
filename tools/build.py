#!/usr/bin/env python3
"""Build one independent example in an activated ESP-IDF 5.5.x shell."""
from pathlib import Path
import argparse, os, subprocess, sys, json
root = Path(__file__).resolve().parents[1]
names = [e['name'] for e in json.loads((root/'examples/index.json').read_text(encoding='utf-8'))]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('example', choices=names)
parser.add_argument('--board', default='dengfoc_v4')
parser.add_argument('-p', '--port')
parser.add_argument('actions', nargs='*', default=['build'])
args = parser.parse_intermixed_args()
if not args.board.replace('_', '').isalnum() or not (root/'boards'/args.board/'board.cpp').is_file():
    parser.error('Unknown board')
idf = Path(os.environ.get('IDF_PATH', '')) / 'tools/idf.py'
if not idf.is_file():
    parser.error('Activate the ESP-IDF environment first (IDF_PATH is missing).')
build = root/'build'/args.board/args.example
cmd = [sys.executable, str(idf), '-C', str(root/'examples'/args.example), '-B', str(build),
       '-D', f'FOC_BOARD={args.board}', '-D', f'SDKCONFIG={build / "sdkconfig"}']
if args.port: cmd += ['-p', args.port]
cmd += args.actions or ['build']
raise SystemExit(subprocess.call(cmd))
