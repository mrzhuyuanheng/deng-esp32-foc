idf_component_register(SRCS "src/backend.cpp" "src/app.cpp"
    INCLUDE_DIRS "include" PRIV_INCLUDE_DIRS "src"
    REQUIRES foc_core boards
    PRIV_REQUIRES espressif__esp_simplefoc esp_driver_i2c esp_driver_gpio esp_driver_uart esp_timer vfs)
target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
