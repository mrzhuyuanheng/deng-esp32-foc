idf_component_register(SRCS "main.cpp" "../src/hardware.cpp" "../src/app.cpp"
    "${FOC_ROOT}/boards/${FOC_BOARD}/esp_idf.cpp"
    INCLUDE_DIRS "../include" "../src" "${FOC_ROOT}/examples" "${FOC_ROOT}/examples/${FOC_EXAMPLE}"
    REQUIRES foc_core
    PRIV_REQUIRES esp_driver_mcpwm esp_driver_i2c esp_driver_gpio esp_driver_uart esp_adc esp_timer vfs)
target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
