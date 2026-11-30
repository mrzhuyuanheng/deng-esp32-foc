#!/usr/bin/env python3
"""Checks architectural boundaries and independent example entry points."""
from pathlib import Path
import json, re
root = Path(__file__).resolve().parents[1]
examples = json.loads((root/'examples/index.json').read_text(encoding='utf-8'))
for e in examples:
    d = root/'examples'/e['name']
    for f in ['CMakeLists.txt', 'sdkconfig.defaults', 'README.md', 'main/CMakeLists.txt', 'main/main.cpp']:
        assert (d/f).is_file(), d/f
    s = (d/'main/main.cpp').read_text(encoding='utf-8')
    assert f'Mode::{e["mode"]}' in s
    assert 'foc::run_example' in s
for d in [root/'components/foc_core', root/'boards']:
    for p in d.rglob('*'):
        if p.suffix in {'.cpp', '.hpp'}:
            s = p.read_text(encoding='utf-8')
            assert not re.search(r'#include\s*[<"](?:esp_|driver/|freertos/|Arduino|SimpleFOC)', s), p
for p in (root/'examples').rglob('main.cpp'):
    assert not re.search(r'GPIO_NUM_|ledc|mcpwm|Arduino.h', p.read_text(encoding='utf-8')), p
print(f'PASS: {len(examples)} independent examples; board/core platform boundaries')
