cmake_minimum_required(VERSION 3.20)

if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    include(${CMAKE_CURRENT_LIST_DIR}/../third_party/libDaisy/cmake/toolchains/autodetect.cmake)
endif()

project(VariasynthSeed3 LANGUAGES C CXX ASM)

option(VARIASYNTH_CPU_BOOST "Run the STM32H750 at 480 MHz instead of 400 MHz" OFF)
option(
    VARIASYNTH_QSPI_ATTESTATION
    "Report a cold-start CRC of the boot-managed QSPI application sectors"
    OFF
)
set(VARIASYNTH_FIRMWARE_MODE
    "usb"
    CACHE STRING
    "Firmware backend: usb, analog, standalone, or machine2"
)
set_property(
    CACHE VARIASYNTH_FIRMWARE_MODE
    PROPERTY STRINGS usb analog standalone machine2
)
set(VARIASYNTH_ANALOG_FIXTURE
    "engine"
    CACHE STRING
    "Analog fixture: engine, silence, left, right, or stereo"
)
set_property(
    CACHE VARIASYNTH_ANALOG_FIXTURE
    PROPERTY STRINGS engine silence left right stereo
)

add_subdirectory(
    ${CMAKE_CURRENT_LIST_DIR}/../third_party/libDaisy
    ${CMAKE_CURRENT_BINARY_DIR}/libDaisy
)

set(FIRMWARE_NAME variasynth_seed3)
if(VARIASYNTH_FIRMWARE_MODE STREQUAL "usb")
    set(VARIASYNTH_USB_AUDIO ON)
    set(VARIASYNTH_TINYUSB ON)
    set(FIRMWARE_SOURCES
        src/main.cpp
        src/engine/engine.cpp
        src/protocol/state_protocol.cpp
        src/protocol/device_endpoint.cpp
        src/protocol/firmware_state_adapter.cpp
        src/platform/usb_platform.cpp
        src/platform/usb_descriptors.c
    )
elseif(VARIASYNTH_FIRMWARE_MODE STREQUAL "machine2")
    set(VARIASYNTH_USB_AUDIO ON)
    set(VARIASYNTH_TINYUSB ON)
    set(FIRMWARE_SOURCES
        src/main.cpp
        src/engine/machine2_experiment_engine.cpp
        src/platform/usb_platform.cpp
        src/platform/usb_descriptors.c
    )
elseif(VARIASYNTH_FIRMWARE_MODE STREQUAL "analog")
    set(VARIASYNTH_USB_AUDIO OFF)
    set(VARIASYNTH_TINYUSB ON)
    set(FIRMWARE_SOURCES
        src/analog_main.cpp
        src/engine/engine.cpp
        src/protocol/state_protocol.cpp
        src/protocol/device_endpoint.cpp
        src/protocol/firmware_state_adapter.cpp
        src/platform/midi_usb_platform.cpp
        src/platform/usb_descriptors.c
    )
elseif(VARIASYNTH_FIRMWARE_MODE STREQUAL "standalone")
    set(VARIASYNTH_USB_AUDIO OFF)
    set(VARIASYNTH_TINYUSB OFF)
    set(FIRMWARE_SOURCES
        src/standalone_main.cpp
        src/engine/engine.cpp
    )
else()
    message(
        FATAL_ERROR
        "VARIASYNTH_FIRMWARE_MODE must be usb, analog, standalone, or machine2"
    )
endif()

if(VARIASYNTH_ANALOG_FIXTURE STREQUAL "engine")
    set(VARIASYNTH_ANALOG_FIXTURE_VALUE 0)
elseif(VARIASYNTH_ANALOG_FIXTURE STREQUAL "silence")
    set(VARIASYNTH_ANALOG_FIXTURE_VALUE 1)
elseif(VARIASYNTH_ANALOG_FIXTURE STREQUAL "left")
    set(VARIASYNTH_ANALOG_FIXTURE_VALUE 2)
elseif(VARIASYNTH_ANALOG_FIXTURE STREQUAL "right")
    set(VARIASYNTH_ANALOG_FIXTURE_VALUE 3)
elseif(VARIASYNTH_ANALOG_FIXTURE STREQUAL "stereo")
    set(VARIASYNTH_ANALOG_FIXTURE_VALUE 4)
else()
    message(
        FATAL_ERROR
        "VARIASYNTH_ANALOG_FIXTURE must be engine, silence, left, right, or stereo"
    )
endif()
set(DAISY_STORAGE flash CACHE STRING "Firmware storage target")
set_property(CACHE DAISY_STORAGE PROPERTY STRINGS flash sram qspi)
if(NOT DAISY_STORAGE STREQUAL "flash"
   AND NOT DAISY_STORAGE STREQUAL "sram"
   AND NOT DAISY_STORAGE STREQUAL "qspi")
    message(FATAL_ERROR "DAISY_STORAGE must be flash, sram, or qspi")
endif()
if(VARIASYNTH_QSPI_ATTESTATION
   AND ((NOT VARIASYNTH_FIRMWARE_MODE STREQUAL "analog"
         AND NOT VARIASYNTH_FIRMWARE_MODE STREQUAL "usb")
        OR DAISY_STORAGE STREQUAL "flash"
        OR (VARIASYNTH_FIRMWARE_MODE STREQUAL "usb"
            AND NOT DAISY_STORAGE STREQUAL "sram")))
    message(
        FATAL_ERROR
        "VARIASYNTH_QSPI_ATTESTATION requires analog BOOT_SRAM/BOOT_QSPI or USB BOOT_SRAM"
    )
endif()

set(VARIASYNTH_PERSISTENT_PERFORMANCE OFF)
if(VARIASYNTH_FIRMWARE_MODE STREQUAL "analog"
   AND DAISY_STORAGE STREQUAL "sram"
   AND VARIASYNTH_ANALOG_FIXTURE STREQUAL "engine")
    set(VARIASYNTH_PERSISTENT_PERFORMANCE ON)
    list(APPEND FIRMWARE_SOURCES
        src/persistence/performance_journal.cpp
        src/platform/qspi_performance_storage.cpp
    )
endif()
set(DAISY_GENERATE_BIN
    ON
    CACHE BOOL "Generate raw image for ROM DFU flashing"
    FORCE
)

include(DaisyProject)

set(VARIASYNTH_LINK_MAP
    "${CMAKE_CURRENT_BINARY_DIR}/${FIRMWARE_NAME}.map"
)
target_link_options(
    ${FIRMWARE_NAME}
    PRIVATE
        "LINKER:-Map=${VARIASYNTH_LINK_MAP}"
        "LINKER:--cref"
)

set(TINYUSB_ROOT ${CMAKE_CURRENT_LIST_DIR}/../third_party/tinyusb)

if(VARIASYNTH_TINYUSB)
    set(VARIASYNTH_AUDIO_SOURCE)
    if(VARIASYNTH_USB_AUDIO)
        set(
            VARIASYNTH_AUDIO_SOURCE
            ${TINYUSB_ROOT}/src/class/audio/audio_device.c
        )
    endif()

    target_sources(${FIRMWARE_NAME}
        PRIVATE
            ${TINYUSB_ROOT}/src/tusb.c
            ${TINYUSB_ROOT}/src/common/tusb_fifo.c
            ${TINYUSB_ROOT}/src/device/usbd.c
            ${VARIASYNTH_AUDIO_SOURCE}
            ${TINYUSB_ROOT}/src/class/midi/midi_device.c
            ${TINYUSB_ROOT}/src/portable/synopsys/dwc2/dcd_dwc2.c
            ${TINYUSB_ROOT}/src/portable/synopsys/dwc2/dwc2_common.c
    )
endif()

target_include_directories(${FIRMWARE_NAME}
    PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}/src
        ${CMAKE_CURRENT_LIST_DIR}/src/platform
)

if(VARIASYNTH_PERSISTENT_PERFORMANCE)
    target_compile_definitions(
        ${FIRMWARE_NAME}
        PRIVATE
            VARIASYNTH_PERSISTENT_PERFORMANCE=1
    )
else()
    target_compile_definitions(
        ${FIRMWARE_NAME}
        PRIVATE
            VARIASYNTH_PERSISTENT_PERFORMANCE=0
    )
endif()

if(VARIASYNTH_TINYUSB)
    target_include_directories(
        ${FIRMWARE_NAME}
        PRIVATE
            ${TINYUSB_ROOT}/src
    )
    target_compile_definitions(${FIRMWARE_NAME}
        PRIVATE
            CFG_TUSB_MCU=OPT_MCU_STM32H7
            BOARD_TUD_RHPORT=0
            BOARD_TUD_MAX_SPEED=OPT_MODE_FULL_SPEED
    )
endif()

if(VARIASYNTH_FIRMWARE_MODE STREQUAL "analog")
    target_compile_definitions(
        ${FIRMWARE_NAME}
        PRIVATE
            VARIASYNTH_USB_AUDIO=0
            VARIASYNTH_ANALOG_FIXTURE=${VARIASYNTH_ANALOG_FIXTURE_VALUE}
    )
endif()

if(VARIASYNTH_QSPI_ATTESTATION)
    target_sources(
        ${FIRMWARE_NAME}
        PRIVATE
            src/platform/qspi_attestation.cpp
    )
    set_source_files_properties(
        src/platform/qspi_attestation.cpp
        PROPERTIES
            COMPILE_OPTIONS "-fno-lto"
    )
    target_compile_definitions(
        ${FIRMWARE_NAME}
        PRIVATE
            VARIASYNTH_QSPI_ATTESTATION=1
    )
    if(DAISY_STORAGE STREQUAL "sram")
        target_compile_definitions(
            ${FIRMWARE_NAME}
            PRIVATE
                VARIASYNTH_BOOT_EXECUTION_ORIGIN=0x24000000UL
        )
    else()
        target_compile_definitions(
            ${FIRMWARE_NAME}
            PRIVATE
                VARIASYNTH_BOOT_EXECUTION_ORIGIN=0x90040000UL
        )
    endif()
else()
    target_compile_definitions(
        ${FIRMWARE_NAME}
        PRIVATE
            VARIASYNTH_QSPI_ATTESTATION=0
    )
endif()

if(VARIASYNTH_FIRMWARE_MODE STREQUAL "machine2")
    target_compile_definitions(
        ${FIRMWARE_NAME}
        PRIVATE
            VARIASYNTH_MACHINE2_EXPERIMENT=1
    )
else()
    target_compile_definitions(
        ${FIRMWARE_NAME}
        PRIVATE
            VARIASYNTH_MACHINE2_EXPERIMENT=0
    )
endif()

if(VARIASYNTH_CPU_BOOST)
    target_compile_definitions(${FIRMWARE_NAME} PRIVATE VARIASYNTH_CPU_BOOST=1)
else()
    target_compile_definitions(${FIRMWARE_NAME} PRIVATE VARIASYNTH_CPU_BOOST=0)
endif()

target_compile_options(${FIRMWARE_NAME}
    PRIVATE
        -Wall
        -Wextra
)
