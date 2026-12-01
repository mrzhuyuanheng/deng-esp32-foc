#!/usr/bin/env python3
"""Check native example entry points, the independent diagnostic and BSP boundaries."""
from pathlib import Path
import json
import re

root = Path(__file__).resolve().parents[1]
examples = json.loads((root / 'examples/index.json').read_text(encoding='utf-8'))
required_example_files = [
    'CMakeLists.txt', 'sdkconfig.defaults', 'README.md', 'main/CMakeLists.txt',
    'main/main.cpp', 'main/idf_component.yml', 'main/Kconfig.projbuild',
]

for example in examples:
    directory = root / 'examples' / example['name']
    for name in required_example_files:
        assert (directory / name).is_file(), directory / name

    source = (directory / 'main/main.cpp').read_text(encoding='utf-8')
    cmake = (directory / 'main/CMakeLists.txt').read_text(encoding='utf-8')
    if example['mode'] == 'diagnostics':
        # Diagnostics must not acquire a path that initializes/enables motors.
        assert 'Commander command' in source and 'command.run()' in source, directory
        assert 'bsp_motor_gate_enable' not in source and 'BLDCMotor' not in source, directory
        assert 'example.cpp' not in cmake, directory
    else:
        assert 'foc::ExampleConfig config' in source and 'foc::run(config)' in source, directory
        assert all(field in source for field in ['config.motion', 'config.torque', 'config.modulation']), directory
        assert 'loopFOC(' not in source and 'command.run(' not in source, directory
        assert 'sources.cmake' in cmake and '${FOC_COMMON_SOURCES}' in cmake, directory

# The BSP remains independently reusable without the FOC application.
bsp = root / 'components/dengfoc_v4'
for name in [
    'CMakeLists.txt', 'idf_component.yml', 'README.md', 'include/bsp/esp-bsp.h',
    'include/bsp/dengfoc_v4.h', 'include/bsp/config.h', 'examples/board_info/main/main.c',
]:
    assert (bsp / name).is_file(), bsp / name
for folder in [bsp / 'include', bsp / 'src']:
    assert folder.is_dir(), folder
    for path in folder.rglob('*'):
        if path.suffix in {'.c', '.h', '.cpp', '.hpp'}:
            assert not re.search(
                r'#include\s*[<"](?:foc/|esp_simplefoc|SimpleFOC|Arduino)',
                path.read_text(encoding='utf-8'),
            ), path

common = root / 'examples/common'
assert {path.name for path in common.iterdir()} == {
    'Kconfig.projbuild', 'README.md', 'current_sense_settings.hpp',
    'example.hpp', 'example.cpp', 'example_config.hpp', 'example_config.cpp',
    'async_console.hpp', 'serial_console.hpp', 'runtime_diagnostics.hpp',
    'motor_runtime.hpp', 'motor_runtime.cpp', 'command_console.hpp', 'command_console.cpp',
    'runtime_state.hpp', 'sources.cmake',
}
motor = (common / 'motor_runtime.cpp').read_text(encoding='utf-8')
console = (common / 'command_console.cpp').read_text(encoding='utf-8')
state = (common / 'runtime_state.hpp').read_text(encoding='utf-8')
assert all(call in motor for call in ['motor.loopFOC()', 'motor.move(target)'])
assert 'context.command.run(' in console
# Keep the new boundaries real: no motor/hardware access in the command layer,
# and no UART/Commander/console implementation dependency in the control layer.
assert not any(token in console for token in ['BLDCMotor', 'AS5600', 'bsp_motor_', 'motor_runtime.hpp'])
assert not any(token in motor for token in ['Commander', 'SerialConsole', 'uart_', 'command_console.hpp'])
assert not any(token in state for token in ['esp_simplefoc.h', 'BLDCMotor', 'AS5600', 'InlineCurrentSense'])
print(f'PASS: {len(examples) - 1} configured native motor examples; independent diagnostics and BSP')
