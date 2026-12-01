# Shared by ESP-IDF example components and host tests; diagnostics 00 stays independent.
set(FOC_COMMON_SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/example.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/example_config.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/motor_runtime.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/command_console.cpp")
