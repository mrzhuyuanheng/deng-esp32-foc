include("${CMAKE_CURRENT_LIST_DIR}/../../../../core/sources.cmake")
idf_component_register(SRCS ${FOC_SOURCES} INCLUDE_DIRS "${FOC_ROOT}/core/include" PRIV_INCLUDE_DIRS "${FOC_VENDOR}")
target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
target_compile_definitions(${COMPONENT_LIB} PRIVATE SIMPLEFOC_DISABLE_DEBUG)
