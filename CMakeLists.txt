cmake_minimum_required(VERSION 3.13)

include(pico_sdk_import.cmake)

project(pico_hdmi C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

set(PICO_BOARD pico2 CACHE STRING "Board type")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -g -fno-omit-frame-pointer")

pico_sdk_init()

# --- Video output options ---------------------------------------------------
# These cache variables MUST be turned into compile definitions below; a
# bare -D at configure time that nothing consumes silently builds the
# default mode (this previously produced "720p"/"DVI" UF2s that were
# byte-identical to the default 640x480 HDMI build).
set(SPI_TO_HDMI_VIDEO_MODE "640x480" CACHE STRING "Output mode: 640x480 (CEA VIC 1), 640x480-bpdi (VIC 1 timing with data islands in back porch), or 1280x720 (CEA VIC 4)")
set_property(CACHE SPI_TO_HDMI_VIDEO_MODE PROPERTY STRINGS 640x480 640x480-bpdi 1280x720)
option(SPI_TO_HDMI_DVI_MODE "Pure DVI output: no HDMI data islands, AVI/ACR/audio packets (default OFF = HDMI+audio standard boot; long-press button toggles to DVI, persisted in flash)" OFF)
option(SPI_TO_HDMI_DIAGNOSTICS "Enable event-driven diagnostics logging in src/main.c (printf via UART stdio, GPIO28/29)" OFF)
option(SPI_TO_HDMI_SUPPRESS_AVI "Diagnostic: HDMI mode but never send periodic AVI InfoFrame" OFF)
option(SPI_TO_HDMI_DIAG_PREAMBLE_ONLY "Diagnostic: pure DVI lines plus video preamble/guard before active video (forces DVI mode)" OFF)
option(SPI_TO_HDMI_DIAG_VBLANK_NULL_DI "Diagnostic: pure DVI active/vsync lines plus one null data island on blanking lines (forces DVI mode)" OFF)
option(SPI_TO_HDMI_DIAG_ACTIVE_NULL_DI "Diagnostic: pure DVI blanking/vsync lines plus one null data island on active lines (forces DVI mode)" OFF)
option(SPI_TO_HDMI_DIAG_VBLANK_REAL_DI "Diagnostic: pure DVI active/vsync lines plus real audio data islands on blanking lines (forces DVI mode)" OFF)
set(_spi_diag_count 0)
foreach(_d SPI_TO_HDMI_DIAG_PREAMBLE_ONLY SPI_TO_HDMI_DIAG_VBLANK_NULL_DI SPI_TO_HDMI_DIAG_ACTIVE_NULL_DI SPI_TO_HDMI_DIAG_VBLANK_REAL_DI)
    if(${_d})
        math(EXPR _spi_diag_count "${_spi_diag_count}+1")
    endif()
endforeach()
if(_spi_diag_count GREATER 1)
    message(FATAL_ERROR "SPI_TO_HDMI_DIAG_* options are mutually exclusive (at most one ON)")
endif()
option(SPI_TO_HDMI_STARTUP_LED "WS2812B startup flash on GPIO16 before video starts (default OFF: no flash, no ~3s boot delay; ON restores 3x boot flash)" OFF)
set(SPI_TO_HDMI_PAD_DRIVE "4MA" CACHE STRING "HSTX GPIO drive strength: 2MA, 4MA, 8MA or 12MA")
set_property(CACHE SPI_TO_HDMI_PAD_DRIVE PROPERTY STRINGS 2MA 4MA 8MA 12MA)
set(SPI_TO_HDMI_PAD_SLEW "SLOW" CACHE STRING "HSTX GPIO slew rate: SLOW or FAST")
set_property(CACHE SPI_TO_HDMI_PAD_SLEW PROPERTY STRINGS SLOW FAST)

if(NOT SPI_TO_HDMI_VIDEO_MODE STREQUAL "640x480" AND NOT SPI_TO_HDMI_VIDEO_MODE STREQUAL "640x480-bpdi" AND NOT SPI_TO_HDMI_VIDEO_MODE STREQUAL "1280x720")
    message(FATAL_ERROR "SPI_TO_HDMI_VIDEO_MODE='${SPI_TO_HDMI_VIDEO_MODE}' invalid: use 640x480, 640x480-bpdi or 1280x720")
endif()
if(NOT SPI_TO_HDMI_PAD_DRIVE MATCHES "^(2|4|8|12)MA$")
    message(FATAL_ERROR "SPI_TO_HDMI_PAD_DRIVE='${SPI_TO_HDMI_PAD_DRIVE}' invalid: use 2MA, 4MA, 8MA or 12MA")
endif()
if(NOT SPI_TO_HDMI_PAD_SLEW STREQUAL "SLOW" AND NOT SPI_TO_HDMI_PAD_SLEW STREQUAL "FAST")
    message(FATAL_ERROR "SPI_TO_HDMI_PAD_SLEW='${SPI_TO_HDMI_PAD_SLEW}' invalid: use SLOW or FAST")
endif()

# Map pad drive string to the SDK enum value (GPIO_DRIVE_STRENGTH_* == 0..3).
if(SPI_TO_HDMI_PAD_DRIVE STREQUAL "2MA")
    set(_spi_pad_drive 0)
elseif(SPI_TO_HDMI_PAD_DRIVE STREQUAL "4MA")
    set(_spi_pad_drive 1)
elseif(SPI_TO_HDMI_PAD_DRIVE STREQUAL "8MA")
    set(_spi_pad_drive 2)
else()
    set(_spi_pad_drive 3)
endif()
# GPIO_SLEW_RATE_SLOW == 0, GPIO_SLEW_RATE_FAST == 1.
if(SPI_TO_HDMI_PAD_SLEW STREQUAL "FAST")
    set(_spi_pad_slew 1)
else()
    set(_spi_pad_slew 0)
endif()

message(STATUS "SPI_TO_HDMI config: VIDEO_MODE=${SPI_TO_HDMI_VIDEO_MODE} "
               "DVI_MODE=${SPI_TO_HDMI_DVI_MODE} SUPPRESS_AVI=${SPI_TO_HDMI_SUPPRESS_AVI} "
               "DIAG_PREAMBLE_ONLY=${SPI_TO_HDMI_DIAG_PREAMBLE_ONLY} DIAG_VBLANK_NULL_DI=${SPI_TO_HDMI_DIAG_VBLANK_NULL_DI} "
               "DIAG_ACTIVE_NULL_DI=${SPI_TO_HDMI_DIAG_ACTIVE_NULL_DI} DIAG_VBLANK_REAL_DI=${SPI_TO_HDMI_DIAG_VBLANK_REAL_DI} "
               "STARTUP_LED=${SPI_TO_HDMI_STARTUP_LED} "
               "PAD_DRIVE=${SPI_TO_HDMI_PAD_DRIVE} PAD_SLEW=${SPI_TO_HDMI_PAD_SLEW}")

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
    SPI_TO_HDMI_GPIO_DRIVE=${_spi_pad_drive}
    SPI_TO_HDMI_GPIO_SLEW=${_spi_pad_slew}
    $<$<BOOL:${SPI_TO_HDMI_DVI_MODE}>:SPI_TO_HDMI_FORCE_DVI_MODE=1>
    $<$<BOOL:${SPI_TO_HDMI_SUPPRESS_AVI}>:SPI_TO_HDMI_SUPPRESS_AVI=1>
    $<$<BOOL:${SPI_TO_HDMI_DIAGNOSTICS}>:ENABLE_DIAGNOSTICS=1>
    $<$<BOOL:${SPI_TO_HDMI_DIAG_PREAMBLE_ONLY}>:SPI_TO_HDMI_DIAG_PREAMBLE_ONLY=1>
    $<$<BOOL:${SPI_TO_HDMI_DIAG_VBLANK_NULL_DI}>:SPI_TO_HDMI_DIAG_VBLANK_NULL_DI=1>
    $<$<BOOL:${SPI_TO_HDMI_DIAG_ACTIVE_NULL_DI}>:SPI_TO_HDMI_DIAG_ACTIVE_NULL_DI=1>
    $<$<BOOL:${SPI_TO_HDMI_DIAG_VBLANK_REAL_DI}>:SPI_TO_HDMI_DIAG_VBLANK_REAL_DI=1>
    $<$<NOT:$<BOOL:${SPI_TO_HDMI_STARTUP_LED}>>:SPI_TO_HDMI_DISABLE_STARTUP_LED=1>
    $<$<STREQUAL:${SPI_TO_HDMI_VIDEO_MODE},1280x720>:VIDEO_MODE_1280x720=1>
    $<$<STREQUAL:${SPI_TO_HDMI_VIDEO_MODE},640x480-bpdi>:MODE_640_BP_DI=1>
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
    hardware_flash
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
