#!/usr/bin/env python3
"""Check SDK boundaries and shared example catalog."""
from pathlib import Path
import json,re
r=Path(__file__).resolve().parents[1]
examples=json.loads((r/'examples/index.json').read_text(encoding='utf-8'))
catalog=(r/'examples/catalog.hpp').read_text()
for i,e in enumerate(examples):
    d=r/'examples'/e['name']
    assert (d/'README.md').is_file()
    assert f'catalog[{i}]' in (d/'example.hpp').read_text()
    assert f'{{"{e["name"]}", Mode::{e["mode"]}, {e["axes"]}, Modulation::{e["modulation"]}}}' in catalog
for folder in ['core','third_party/simplefoc/src','examples','platforms/stm32']:
    for p in (r/folder).rglob('*'):
        if p.suffix in {'.c','.cpp','.h','.hpp'}:
            assert not re.search(r'#include\s*[<"](?:esp_|driver/|freertos/|Arduino\.h|stm32\w*_hal)',p.read_text(encoding='utf-8')),p
assert not list((r/'examples').rglob('idf_component.yml'))
assert 'esp_simplefoc' not in (r/'platforms/esp_idf/main/idf_component.yml').read_text()
print(f'PASS: {len(examples)} shared examples; portable core and STM32 bridge have no SDK includes')
