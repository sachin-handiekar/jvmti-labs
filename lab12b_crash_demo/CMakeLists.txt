cmake_minimum_required(VERSION 3.10)
project(crash_demo C)

include(${CMAKE_CURRENT_LIST_DIR}/../cmake/JvmtiCommon.cmake)

add_jvmti_agent(crash_demo crash_demo.c)
