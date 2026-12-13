# The following five lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.16)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# Which physical sensor to build for (see main/config.h): LIVING_ROOM or OFFICE
set(DEVICE "" CACHE STRING "Target device: LIVING_ROOM or OFFICE")
if(NOT DEVICE MATCHES "^(LIVING_ROOM|OFFICE)$")
    message(FATAL_ERROR "Set the device: idf.py -DDEVICE=LIVING_ROOM build (or -DDEVICE=OFFICE)")
endif()
idf_build_set_property(COMPILE_DEFINITIONS "DEVICE_${DEVICE}" APPEND)
# "Trim" the build. Include the minimal set of components, main, and anything it depends on.
project(climate_sensor_c3)
