add_library(foc_stm32 STATIC src/bridge.cpp)
target_include_directories(foc_stm32 PUBLIC include PRIVATE "${CMAKE_CURRENT_LIST_DIR}/../../examples")
target_link_libraries(foc_stm32 PUBLIC foc::core)
target_compile_features(foc_stm32 PUBLIC cxx_std_17)
