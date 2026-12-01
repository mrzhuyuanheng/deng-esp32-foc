idf_component_register(SRCS "main.cpp"
    PRIV_INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}/../../common"
    PRIV_REQUIRES dengfoc_v4 espressif__esp_simplefoc esp_driver_uart freertos vfs esp_timer)
target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
