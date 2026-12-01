# Native SimpleFOC pilot migration (07/08)

Final user decisions: use native Commander directly; follow official startup with automatic initialization and calibration on boot, target initially zero. Use a single loop containing loopFOC(), move(target_value), command.run(), and a 1 ms task delay. No separate UART reader, command queue, custom start/stop state machine, or sensor wrapper.

07/08 main.cpp directly declares native BLDCMotor, BLDCDriver3PWM and AS5600. 08 additionally uses native InlineCurrentSense. Retain board pins/shared gate handling and configuration/initialization failure checks; leave remaining nine examples on their original shared implementation. T sets/queries target; R prints applied target and measurements. Echo comes from Commander. No managed dependency edits, automatic commits or flashing.

- [x] Regression tests for automatic calibration, initial zero target, two successive T targets reaching move(), invalid targets, and startup failures keeping the shared gate off.
- [x] Implement short explicit main.cpp files and minimal CMake dependencies.
- [x] Rewrite docs around final startup/protocol; update architecture/layout/format checks.
- [x] Run host tests, build07/08 and a legacy dual-axis example. Record verification and physical-test limits.

Behavior changes: native AS5600 read errors follow upstream Sensor handling; custom magnetic health checks and runtime fault latch are removed. There is no serial command handling during blocking startup calibration. T0 requests zero speed/current, not gate shutdown. Native scalar parsing/line editing limitations remain upstream behavior. Native I2C timeout is configured to50ms (upstream Kconfig minimum), not the old custom5ms.
