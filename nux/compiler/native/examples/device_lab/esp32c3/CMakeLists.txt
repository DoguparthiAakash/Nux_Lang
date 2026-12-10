cmake_minimum_required(VERSION 3.16)
set(IDF_TARGET "esp32c3" CACHE STRING "ESP target")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(nux_device_lab)
