#!/usr/bin/env python3
"""Checks architectural boundaries and independent example entry points."""
from pathlib import Path
import json, re
root = Path(__file__).resolve().parents[1]
examples = json.loads((root/'examples/index.json').read_text(encoding='utf-8'))
for e in examples:
    d = root/'examples'/e['name']
    for f in ['CMakeLists.txt', 'sdkconfig.defaults', 'README.md', 'main/CMakeLists.txt',
              'main/main.cpp', 'main/idf_component.yml', 'main/Kconfig.projbuild']:
        assert (d/f).is_file(), d/f
    s = (d/'main/main.cpp').read_text(encoding='utf-8')
    assert f'Mode::{e["mode"]}' in s
    assert 'foc::run_example' in s
    p = d/'main/main.cpp'
    assert not re.search(r'GPIO_NUM_|ledc|mcpwm|Arduino.h', p.read_text(encoding='utf-8')), p
bsp = root/'components/dengfoc_v4'
for f in ['CMakeLists.txt', 'idf_component.yml', 'README.md', 'include/bsp/esp-bsp.h',
          'include/bsp/dengfoc_v4.h', 'include/bsp/config.h',
          'examples/board_info/main/main.c']:
    assert (bsp/f).is_file(), bsp/f
for folder in [bsp/'include', bsp/'src']:
    assert folder.is_dir(), folder
    for p in folder.rglob('*'):
        if p.suffix in {'.c', '.h', '.cpp', '.hpp'}:
            assert not re.search(r'#include\s*[<"](?:foc/|esp_simplefoc|SimpleFOC|Arduino)',
                                 p.read_text(encoding='utf-8')), p
# The shared command/state code remains host-testable; application files may use IDF.
portable = list((root/'examples/common/include/foc').glob('*.hpp'))
portable.extend(root/'examples/common/src'/name
                for name in ['session.cpp', 'session.hpp', 'control_types.hpp'])
for p in portable:
    assert p.is_file(), p
    assert not re.search(r'#include\s*[<"](?:esp_|driver/|freertos/|bsp/|Arduino|SimpleFOC)',
                         p.read_text(encoding='utf-8')), p
print(f'PASS: {len(examples)} FOC examples; standalone BSP; portable command/state code')
