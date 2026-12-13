cmake_minimum_required(VERSION 3.13.2)

project(maya_tools VERSION 1.0 DESCRIPTION "Maya tool utlilites.")

set (CMAKE_CXX_STANDARD 17)

# FindMaya.cmake
list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)

add_subdirectory(src)
