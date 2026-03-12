cmake_minimum_required(VERSION 3.16)
project(djconsole C)

set(LIBUSB_DIR ${CMAKE_SOURCE_DIR}/libs/libusb)

add_executable(djconsole
    src/main.c
    src/usb_dj.c
    src/midi_out.c
    src/mappings.c
)

target_compile_options(djconsole PRIVATE -Wall -Wextra -Wpedantic)

target_include_directories(djconsole PRIVATE
    src
    ${LIBUSB_DIR}/include
)

target_link_libraries(djconsole
    ${LIBUSB_DIR}/MinGW64/static/libusb-1.0.a
    winmm
    setupapi
)
