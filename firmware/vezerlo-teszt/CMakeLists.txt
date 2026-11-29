# Vezérlő v1 – élesztő firmware (ESP-IDF v5.5.5, ESP32-C6). Matter nélkül: gyors build.
cmake_minimum_required(VERSION 3.16)
set(EXTRA_COMPONENT_DIRS ../vezerlo-hw ../modul-protokoll)
set(COMPONENTS main)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(vezerlo_teszt)
