cmake_minimum_required(VERSION 3.16)
project(foc_tests LANGUAGES C CXX)
enable_testing()
add_executable(core_tests core_tests.cpp ../examples/common/src/session.cpp)
target_include_directories(core_tests PRIVATE ../examples/common/include ../examples/common/src)
target_compile_features(core_tests PRIVATE cxx_std_17)
if(MSVC)
    target_compile_options(core_tests PRIVATE /UNDEBUG)
else()
    target_compile_options(core_tests PRIVATE -Wall -Wextra -Werror -UNDEBUG)
endif()
add_test(NAME core_tests COMMAND core_tests)

add_executable(board_tests board_tests.cpp ../components/dengfoc_v4/src/board_config.c)
target_include_directories(board_tests PRIVATE ../components/dengfoc_v4/include)
target_compile_features(board_tests PRIVATE c_std_11 cxx_std_17)
if(MSVC)
    target_compile_options(board_tests PRIVATE /UNDEBUG)
else()
    target_compile_options(board_tests PRIVATE -Wall -Wextra -Werror -UNDEBUG)
endif()
add_test(NAME board_tests COMMAND board_tests)

# Execute the production C BSP against fake peripheral calls. This checks
# lifecycle/interlock logic, not real GPIO timing or FreeRTOS concurrency.
add_executable(bsp_tests bsp_tests.c support/fake_idf.c
    ../components/dengfoc_v4/src/board_config.c ../components/dengfoc_v4/src/dengfoc_v4.c)
target_include_directories(bsp_tests PRIVATE support ../components/dengfoc_v4/include)
target_compile_features(bsp_tests PRIVATE c_std_11)
if(MSVC)
    target_compile_options(bsp_tests PRIVATE /UNDEBUG)
else()
    target_compile_options(bsp_tests PRIVATE -Wall -Wextra -Werror -UNDEBUG)
endif()
add_test(NAME bsp_tests COMMAND bsp_tests)

# Exercise the production settings helper with SDK configuration values, without
# bringing ESP-IDF or its drivers into the host tests.
function(add_settings_test name shunt_mohm gain expected_shunt expected_gain shunt_override gain_override)
    set(config_dir "${CMAKE_CURRENT_BINARY_DIR}/config/${name}")
    file(MAKE_DIRECTORY "${config_dir}")
    file(WRITE "${config_dir}/sdkconfig.h"
        "#define CONFIG_FOC_SHUNT_MOHM ${shunt_mohm}\n#define CONFIG_FOC_CURRENT_GAIN ${gain}\n")
    add_executable(${name} current_sense_settings_tests.cpp)
    target_include_directories(${name} PRIVATE "${config_dir}"
        ../examples/common/src ../components/dengfoc_v4/include)
    target_compile_features(${name} PRIVATE cxx_std_17)
    target_compile_definitions(${name} PRIVATE EXPECT_SHUNT_OHMS=${expected_shunt}
        EXPECT_GAIN=${expected_gain} EXPECT_SHUNT_OVERRIDE=${shunt_override}
        EXPECT_GAIN_OVERRIDE=${gain_override})
    if(MSVC)
        target_compile_options(${name} PRIVATE /UNDEBUG)
    else()
        target_compile_options(${name} PRIVATE -Wall -Wextra -Werror -UNDEBUG)
    endif()
    add_test(NAME ${name} COMMAND ${name})
endfunction()
add_settings_test(settings_board_defaults 0 0 0.020f 100 false false)
add_settings_test(settings_shunt_override 5 0 0.005f 100 true false)
add_settings_test(settings_gain_override 0 20 0.020f 20 false true)
add_settings_test(settings_both_overrides 5 20 0.005f 20 true true)
