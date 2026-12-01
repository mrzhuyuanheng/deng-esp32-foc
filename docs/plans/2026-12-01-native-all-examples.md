# All examples: native SimpleFOC and minimal common directory

User requested extending the official-style migration to remaining examples and slimming common. Preserve prior explicit decisions: direct native AS5600/Commander, single-task loop, automatic startup/calibration, zero initial targets. Board diagnostics never enables the shared power gate. No automatic flashing/commits.

- [x] Extend host example tests to every mode, dual-axis independence, sequential calibration, startup cleanup and read-only diagnostics. Retain open-loop timeout as a short local check (no state machine).
- [x] Migrate nine remaining main.cpp files using native objects. T controls M0, U controls M1 in dual examples; R prints status. Position targets remain absolute rad. 06 and09_position_torque explicitly convert position error to bounded Uq/Iq; other position modes retain angle-velocity-current cascade.
- [x] Move the existing current-sense settings helper to common/current_sense_settings.hpp. Remove obsolete common app/console/session/motor_control/sensor/type code and example_main.cmake, along with tests solely for removed behavior. Retain BSP and current-sense settings tests.
- [x] Update layout checks and format scope; rewrite current docs for one architecture and command set. Record auto-zero position behavior and native runtime limitations.
- [x] Run host suite and all11 standard ESP-IDF builds; review mode semantics and diagnostics. No claims about physical motor response.

Final common directory: Kconfig.projbuild, current_sense_settings.hpp, README.md. Per-example direct control code is intentionally visible rather than routed through another runner.
