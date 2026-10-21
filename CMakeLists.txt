cmake_minimum_required(VERSION 3.16)

# Declare manual created
# This is a better way to register your custom component directory
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/components")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# App version: ESP-IDF reads it from version.txt (raise it every release,
# OTA refuses an image that is not newer). The project name is the image
# name: build/fall_detector.bin.
project(fall_detector)
