#!/usr/bin/env python3
"""Verify that the archived datasheets match their recorded SHA256 values."""
from pathlib import Path
import hashlib
import json

root = Path(__file__).resolve().parents[1] / 'docs/datasheets'
items = json.loads((root / 'manifest.json').read_text(encoding='utf-8'))
for item in items:
    path = root / item['file']
    data = path.read_bytes()
    if not data.startswith(b'%PDF') or hashlib.sha256(data).hexdigest() != item['sha256']:
        raise SystemExit(f'FAIL: {path.name}')
print(f'PASS: {len(items)} PDF datasheets and hashes')
