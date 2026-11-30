get_filename_component(FOC_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(EXTRA_COMPONENT_DIRS "${FOC_ROOT}/components/foc_core" "${FOC_ROOT}/boards" "${FOC_ROOT}/platforms/esp_idf")
set(SDKCONFIG_DEFAULTS "${FOC_ROOT}/sdkconfig.defaults;${CMAKE_CURRENT_SOURCE_DIR}/sdkconfig.defaults")
# Keep unrelated IDF networking components out of this bring-up firmware.
set(COMPONENTS main)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
