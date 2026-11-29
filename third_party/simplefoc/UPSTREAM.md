# SimpleFOC portable subset

Source: espressif/arduino-foc **2.4.0~1**, originally SimpleFOC by Antun Skuric, MIT license (included).
Only BLDCMotor, motor/sensor/current base classes, PI/PID and filtering are retained.
`upstream.json` records the original file hashes and package hash.

Local changes: replace ESP-specific compatibility includes with portable_runtime.h; remove the unused
serial monitoring API (useMonitoring/monitor/Print pointer); supply standard C++ math and clock functions
in core/src/runtime.cpp. Debug macros are compiled out. Control transforms, modulation, controllers,
sensor alignment and phase-current alignment are retained. No Arduino core, ESP-IDF headers, or STM32 HAL
headers are included by this subset. This is a locally adapted subset, not the untouched upstream package.
All vendor types remain private implementation details of foc::Engine.

Portability fixes also route the remaining `micros()` call through `_micros()` and expose
the standard float overload of `fabs` to avoid double-to-float list-initializer narrowing.

FOCMotor state/setpoint/feed-forward fields and the open-loop timestamp are explicitly initialized.
Upstream examples commonly use global zero-initialized motor objects; Engine allocates motors on the
heap, where relying on that storage initialization would leave invalid feed-forward and angle values.
A poisoned-storage construction test covers this difference. The control equations are unchanged.

Vendored source indentation whitespace, trailing whitespace and line endings are normalized for repository hygiene.
