set(FOC_COMMON "${CMAKE_CURRENT_LIST_DIR}/../../common")
include("${FOC_COMMON}/sources.cmake")
idf_component_register(SRCS "main.cpp"
         ${FOC_COMMON_SOURCES}
    PRIV_INCLUDE_DIRS "${FOC_COMMON}"
    PRIV_REQUIRES dengfoc_v4 espressif__esp_simplefoc esp_driver_uart esp_timer freertos vfs)
target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
