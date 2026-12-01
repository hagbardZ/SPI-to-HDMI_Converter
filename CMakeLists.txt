cmake_minimum_required(VERSION 3.13)

include(pico_sdk_import.cmake)

project(pico_hdmi C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

set(PICO_BOARD pico2 CACHE STRING "Board type")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -g -fno-omit-frame-pointer")

pico_sdk_init()

add_compile_options(
    -Wall
    -Wno-unused-function
    -Wno-unused-variable
    -O3
)

add_executable(spi_to_hdmi
    src/main.c
    src/audio_profiles.c
    src/hstx_data_island_queue.c
    src/hstx_packet.c
    src/video_output.c
)

target_compile_definitions(spi_to_hdmi PRIVATE
    USE_HSTX=1
    PICO_DEFAULT_UART=1
    PICO_DEFAULT_UART_TX_PIN=28
    PICO_DEFAULT_UART_RX_PIN=29
    PICO_DEFAULT_UART_BAUD_RATE=115200
)

pico_generate_pio_header(spi_to_hdmi ${CMAKE_CURRENT_LIST_DIR}/src/spi_capture.pio)
pico_generate_pio_header(spi_to_hdmi ${CMAKE_CURRENT_LIST_DIR}/src/i2s_audio.pio)
pico_generate_pio_header(spi_to_hdmi ${CMAKE_CURRENT_LIST_DIR}/src/ws2812.pio)

target_link_libraries(spi_to_hdmi
    pico_stdlib
    hardware_pio
    hardware_dma
    hardware_clocks
    pico_multicore
)

target_include_directories(spi_to_hdmi PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/include
    ${CMAKE_CURRENT_LIST_DIR}/include/pico_hdmi
)

pico_add_extra_outputs(spi_to_hdmi)
pico_enable_stdio_usb(spi_to_hdmi 0)
pico_enable_stdio_uart(spi_to_hdmi 1)
