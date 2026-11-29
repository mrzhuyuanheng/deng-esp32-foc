get_filename_component(FOC_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(FOC_VENDOR "${FOC_ROOT}/third_party/simplefoc/src")
set(FOC_SOURCES
    "${FOC_ROOT}/core/src/session.cpp" "${FOC_ROOT}/core/src/engine.cpp" "${FOC_ROOT}/core/src/runtime.cpp"
    "${FOC_VENDOR}/BLDCMotor.cpp" "${FOC_VENDOR}/common/pid.cpp" "${FOC_VENDOR}/common/lowpass_filter.cpp"
    "${FOC_VENDOR}/common/base_classes/CurrentSense.cpp" "${FOC_VENDOR}/common/base_classes/FOCMotor.cpp"
    "${FOC_VENDOR}/common/base_classes/Sensor.cpp")
