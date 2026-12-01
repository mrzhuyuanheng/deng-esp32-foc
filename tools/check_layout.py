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
    assert 'Commander command' in s and 'command.run()' in s, d
    assert 'foc::run_example' not in s, d
    cmake = (d/'main/CMakeLists.txt').read_text(encoding='utf-8')
    assert 'example_main.cmake' not in cmake, d
    if e['mode'] == 'diagnostics':
        assert 'bsp_motor_gate_enable' not in s and 'BLDCMotor' not in s, d
    else:
        assert 'BLDCMotor' in s and ('move(' in s or '->move(' in s), d
        if e['mode'] != 'open_velocity':
            assert 'AS5600' in s and 'initFOC()' in s and 'loopFOC()' in s, d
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
common = root/'examples/common'
assert {p.name for p in common.iterdir()} == {'Kconfig.projbuild', 'README.md', 'current_sense_settings.hpp'}
print(f'PASS: {len(examples)} native FOC examples; standalone BSP; minimal common directory')
