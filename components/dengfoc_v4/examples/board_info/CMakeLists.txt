# SPDX-FileCopyrightText: 2026 yhzhu
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.16)
get_filename_component(BSP_COMPONENT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
set(EXTRA_COMPONENT_DIRS "${BSP_COMPONENT}")
set(COMPONENTS main)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(dengfoc_v4_board_info)
