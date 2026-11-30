# Compile shared example logic into this project's main component. This is not
# part of the reusable BSP; it depends on SimpleFOC, UART and task scheduling.
get_filename_component(FOC_COMMON "${CMAKE_CURRENT_LIST_DIR}/../examples/common" ABSOLUTE)
idf_component_register(
    SRCS "main.cpp"
         "${FOC_COMMON}/src/app.cpp"
         "${FOC_COMMON}/src/console.cpp"
         "${FOC_COMMON}/src/motor_control.cpp"
         "${FOC_COMMON}/src/as5600_sensor.cpp"
         "${FOC_COMMON}/src/session.cpp"
    INCLUDE_DIRS "${FOC_COMMON}/include"
    PRIV_INCLUDE_DIRS "${FOC_COMMON}/src"
    PRIV_REQUIRES dengfoc_v4 espressif__esp_simplefoc esp_driver_i2c
                  esp_driver_uart esp_timer freertos vfs
)
target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
