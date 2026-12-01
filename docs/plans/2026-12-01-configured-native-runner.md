# Configured native SimpleFOC example runner

**Goal:** Put repeated motor example code in common; each of the ten motor main.cpp files contains only native configuration and one call. Keep00_board_check an independent read-only diagnostic as agreed.

**Architecture:** common/example.hpp declares ExampleConfig (name, axes, native motion/torque/modulation enums, TargetMapping) and run(const ExampleConfig&). common/example.cpp owns native objects, parameter checks, initialization, sequential calibration, Commander callbacks and one control loop. Values remain sourced from existing CONFIG_FOC_* macros and BSP. No new protocol, UART thread/queue, motor abstraction, or fault state machine.

**Tech stack:** ESP-IDF5.5.x, esp_simplefoc1.4.2 / arduino-foc2.4, C++17; nativeAS5600/InlineCurrentSense/Commander.

## Constraints

- Preserve auto startup/calibration, initial zero targets, T/U/R/?, numeric limits, mode-specific target mapping, and open-loop timeout.
- 06 maps position error to bounded voltage;09_position_torque maps to bounded current. Dual axes calibrate one at a time, with shared gate cleared before failure diagnostics.
- Only construct sensors/current samplers when needed. Native objects live until reset; run is a startup-once interface.
- Invalid axes/enums/mappings must fail before motor object initialization or gate enable.
-00 remains non-actuating and does not link the shared motor runner.
- Keep08's139-line HTML and prior discussion as archived expanded-version teaching material; add current-source cross-links.

## Steps

- [x] Establish55-test baseline.
- [x] Add configuration rejection tests against the planned public interface; observe missing-interface failure.
- [x] Implement ExampleConfig/run and replace ten main.cpp bodies with native configs.
- [x] Compile common/example.cpp in each motor example and its host test; preserve00.
- [x] Run existing behavior tests and new rejection cases; add selective object-construction observations.
- [x] Update checks, docs and source references. Format common cpp alongside headers and example mains.
- [x] Build all11firmwares; read-only review; record evidence. Do not automatically commit or flash.

## Test contracts

ExampleConfig defaults to one axis, torque/voltage, SinePWM and direct mapping.
Valid native motion modes: torque, velocity, angle, velocity_openloop. Torque modes: voltage/foc_current.
Mappings: direct, position_to_voltage, position_to_current. Position conversions require torque motion and matching torque mode. Open loop requires voltage/direct. Axes must be1..BSP_MOTOR_AXIS_COUNT and name nonnull/nonempty.
New tests call foc::run(config) with invalid combinations and assert shared gate off, zero calibrations and no motor objects. Existing example tests still execute each app_main and observe mode, targets, phase updates, per-axis resources and failure cleanup via fake peripheral boundaries.

## Readability follow-up (user requested)

- Split stateless parameter rules into example_config.cpp/.hpp; keep all runtime state and the native loop together in example.cpp.
- Explain units, optional/static lifetime, ADC setup, sequential calibration and command timing in Chinese comments.
- Replace terse local names with context/axis/motor/axis_index; format native tests and fake boundaries too.
- Verify the existing behavior suite and firmware links without changing parameters or call order.
