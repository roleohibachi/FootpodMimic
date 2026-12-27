cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(footpod_radio_test)
target_sources(app PRIVATE src/main.c src/belt.c src/sensor.c src/sdm.c src/radio_ant.c src/ftms.c src/ftms_encode.c src/calibration.c)
