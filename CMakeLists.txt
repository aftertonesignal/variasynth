cmake_minimum_required(VERSION 3.20)

project(VariasynthHost LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(variasynth_engine STATIC
    firmware/src/engine/engine.cpp
)

target_include_directories(variasynth_engine
    PUBLIC
        firmware/src
)

target_compile_options(variasynth_engine
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)

enable_testing()

add_library(variasynth_state_protocol STATIC
    firmware/src/protocol/state_protocol.cpp
    firmware/src/protocol/device_endpoint.cpp
)
target_include_directories(variasynth_state_protocol
    PUBLIC
        firmware/src
)
target_compile_options(variasynth_state_protocol
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)

add_library(variasynth_firmware_state_adapter STATIC
    firmware/src/protocol/firmware_state_adapter.cpp
)
target_include_directories(variasynth_firmware_state_adapter
    PUBLIC
        firmware/src
)
target_link_libraries(variasynth_firmware_state_adapter
    PUBLIC
        variasynth_engine
        variasynth_state_protocol
)
target_compile_options(variasynth_firmware_state_adapter
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)

add_library(variasynth_performance_journal STATIC
    firmware/src/persistence/performance_journal.cpp
)
target_include_directories(variasynth_performance_journal
    PUBLIC
        firmware/src
)
target_link_libraries(variasynth_performance_journal
    PUBLIC
        variasynth_state_protocol
)
target_compile_options(variasynth_performance_journal
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)

add_library(variasynth_controller_core STATIC
    controller/src/controller_router.cpp
    controller/src/modaline_body_control.cpp
    controller/src/program_editor_model.cpp
    controller/src/protocol_session.cpp
    controller/src/read_only_transport_probe.cpp
)
target_include_directories(variasynth_controller_core
    PUBLIC
        controller/src
        firmware/src
)
target_link_libraries(variasynth_controller_core
    PUBLIC
        variasynth_state_protocol
)
target_compile_options(variasynth_controller_core
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)

add_executable(controller_router_tests
    controller/tests/controller_router_tests.cpp
)
target_link_libraries(controller_router_tests
    PRIVATE
        variasynth_controller_core
)
target_compile_options(controller_router_tests
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)
add_test(NAME controller_router_tests COMMAND controller_router_tests)

add_executable(state_protocol_tests
    tests/state_protocol_tests.cpp
)
target_link_libraries(state_protocol_tests
    PRIVATE
        variasynth_state_protocol
)
target_compile_options(state_protocol_tests
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)
add_test(NAME state_protocol_tests COMMAND state_protocol_tests)

add_executable(firmware_state_adapter_tests
    tests/firmware_state_adapter_tests.cpp
)
target_link_libraries(firmware_state_adapter_tests
    PRIVATE
        variasynth_firmware_state_adapter
)
target_compile_options(firmware_state_adapter_tests
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)
add_test(NAME firmware_state_adapter_tests
         COMMAND firmware_state_adapter_tests)

add_executable(performance_journal_tests
    tests/performance_journal_tests.cpp
)
target_link_libraries(performance_journal_tests
    PRIVATE
        variasynth_performance_journal
)
target_compile_options(performance_journal_tests
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)
add_test(NAME performance_journal_tests
         COMMAND performance_journal_tests)

add_executable(protocol_session_tests
    controller/tests/protocol_session_tests.cpp
)
target_link_libraries(protocol_session_tests
    PRIVATE
        variasynth_controller_core
)
target_compile_options(protocol_session_tests
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)
add_test(NAME protocol_session_tests COMMAND protocol_session_tests)

add_executable(platform_tests
    tests/platform_tests.cpp
)
target_include_directories(platform_tests
    PRIVATE
        firmware/src
)
target_compile_options(platform_tests
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)
add_test(NAME platform_tests COMMAND platform_tests)

add_executable(output_filter_tests
    tests/output_filter_tests.cpp
)
target_include_directories(output_filter_tests
    PRIVATE
        firmware/src
)
target_compile_options(output_filter_tests
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)
add_test(NAME output_filter_tests COMMAND output_filter_tests)

add_executable(equal_power_pan_tests
    tests/equal_power_pan_tests.cpp
)
target_include_directories(equal_power_pan_tests
    PRIVATE
        firmware/src
)
target_compile_options(equal_power_pan_tests
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)
add_test(NAME equal_power_pan_tests COMMAND equal_power_pan_tests)

add_executable(stereo_motion_tests
    tests/stereo_motion_tests.cpp
)
target_include_directories(stereo_motion_tests
    PRIVATE
        firmware/src
)
target_compile_options(stereo_motion_tests
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)
add_test(NAME stereo_motion_tests COMMAND stereo_motion_tests)

add_executable(engine_tests
    tests/engine_tests.cpp
)
target_link_libraries(engine_tests PRIVATE variasynth_engine)
target_compile_options(engine_tests
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)
add_test(NAME engine_tests COMMAND engine_tests)

add_executable(render_demo
    tools/render_demo.cpp
)
target_link_libraries(render_demo PRIVATE variasynth_engine)

add_executable(render_benchmark
    tools/render_benchmark.cpp
)
target_link_libraries(render_benchmark PRIVATE variasynth_engine)
target_compile_options(render_benchmark
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)

add_executable(catalog_level_probe
    tools/catalog_level_probe.cpp
)
target_link_libraries(catalog_level_probe PRIVATE variasynth_engine)
target_compile_options(catalog_level_probe
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)
add_test(NAME catalog_level_probe COMMAND catalog_level_probe)

add_executable(catalog_velocity_probe
    tools/catalog_velocity_probe.cpp
)
target_link_libraries(catalog_velocity_probe PRIVATE variasynth_engine)
target_compile_options(catalog_velocity_probe
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)
add_test(NAME catalog_velocity_probe COMMAND catalog_velocity_probe)

add_executable(factory_program_probe
    tools/factory_program_probe.cpp
)
target_include_directories(factory_program_probe
    PRIVATE
        controller/src
)
target_link_libraries(factory_program_probe PRIVATE variasynth_engine)
target_compile_options(factory_program_probe
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)
add_test(NAME factory_program_probe COMMAND factory_program_probe)

add_executable(machine2_reference
    tools/machine2_reference.cpp
)
target_include_directories(machine2_reference
    PRIVATE
        firmware/src
)
target_compile_options(machine2_reference
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)
add_test(NAME machine2_reference_self_test
         COMMAND machine2_reference --self-test)

add_executable(stringline_reference
    tools/stringline_reference.cpp
)
target_include_directories(stringline_reference
    PRIVATE
        firmware/src
)
target_compile_options(stringline_reference
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)
add_test(NAME stringline_reference_self_test
         COMMAND stringline_reference --self-test)

add_executable(machine2_engine_tests
    tests/machine2_engine_tests.cpp
    firmware/src/engine/machine2_experiment_engine.cpp
)
target_include_directories(machine2_engine_tests
    PRIVATE
        firmware/src
)
target_compile_options(machine2_engine_tests
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)
add_test(NAME machine2_engine_tests COMMAND machine2_engine_tests)

add_executable(voice_slot_tests
    tests/voice_slot_tests.cpp
)
target_link_libraries(voice_slot_tests PRIVATE variasynth_engine)
target_compile_options(voice_slot_tests
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)
add_test(NAME voice_slot_tests COMMAND voice_slot_tests)

add_executable(stringline_replacement_benchmark
    tools/stringline_replacement_benchmark.cpp
)
target_link_libraries(stringline_replacement_benchmark PRIVATE variasynth_engine)
target_compile_options(stringline_replacement_benchmark
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)

add_executable(performance_publication_tests
    tests/performance_publication_tests.cpp
)
target_link_libraries(performance_publication_tests PRIVATE variasynth_engine)
target_compile_options(performance_publication_tests
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)
add_test(NAME performance_publication_tests COMMAND performance_publication_tests)

add_executable(machine2_benchmark
    tools/machine2_benchmark.cpp
)
target_include_directories(machine2_benchmark
    PRIVATE
        firmware/src
)
target_compile_options(machine2_benchmark
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)

add_executable(control_trajectory_probe
    tools/control_trajectory_probe.cpp
)
target_link_libraries(control_trajectory_probe PRIVATE variasynth_engine)
target_compile_options(control_trajectory_probe
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)
add_test(NAME control_trajectory_probe_self_test
         COMMAND control_trajectory_probe --self-test)

add_executable(pressure_modulation_probe
    tools/pressure_modulation_probe.cpp
)
target_link_libraries(pressure_modulation_probe PRIVATE variasynth_engine)
target_compile_options(pressure_modulation_probe
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)

add_executable(catalog_callback_benchmark
    tools/catalog_callback_benchmark.cpp
)
target_link_libraries(catalog_callback_benchmark PRIVATE variasynth_engine)
target_compile_options(catalog_callback_benchmark
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)

add_executable(catalog_activation_breakdown_benchmark
    tools/catalog_activation_breakdown_benchmark.cpp
)
target_link_libraries(catalog_activation_breakdown_benchmark
    PRIVATE variasynth_engine)
target_compile_options(catalog_activation_breakdown_benchmark
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)

add_executable(qspi_crc32
    tools/qspi_crc32.cpp
)
target_compile_options(qspi_crc32
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)
add_test(NAME qspi_crc32_self_test COMMAND qspi_crc32 --self-test)

add_executable(audio_capture_analysis_tests
    tests/audio_capture_analysis_tests.cpp
)
target_include_directories(audio_capture_analysis_tests
    PRIVATE
        tools
)
target_compile_options(audio_capture_analysis_tests
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)
add_test(NAME audio_capture_analysis_tests COMMAND audio_capture_analysis_tests)

add_executable(ready_file_tests
    tests/ready_file_tests.cpp
)
target_include_directories(ready_file_tests
    PRIVATE
        tools
)
target_compile_options(ready_file_tests
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)
add_test(NAME ready_file_tests COMMAND ready_file_tests)

add_test(NAME captured_midi_fixture_pipeline_self_test
         COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test-captured-midi-fixture.sh)

if(APPLE)
    find_library(COREMIDI_FRAMEWORK CoreMIDI REQUIRED)
    find_library(COREAUDIO_FRAMEWORK CoreAudio REQUIRED)
    find_library(COREFOUNDATION_FRAMEWORK CoreFoundation REQUIRED)

    add_executable(midi_probe
        tools/midi_probe.cpp
    )
    target_include_directories(midi_probe
        PRIVATE
            firmware/src
    )
    target_link_libraries(midi_probe
        PRIVATE
            ${COREMIDI_FRAMEWORK}
            ${COREFOUNDATION_FRAMEWORK}
    )
    target_compile_options(midi_probe
        PRIVATE
            -Wall
            -Wextra
            -Wpedantic
    )
    add_test(NAME midi_probe_self_test COMMAND midi_probe --self-test)

    add_executable(qspi_attestation_probe
        tools/qspi_attestation_probe.cpp
    )
    target_link_libraries(qspi_attestation_probe
        PRIVATE
            ${COREMIDI_FRAMEWORK}
            ${COREFOUNDATION_FRAMEWORK}
    )
    target_compile_options(qspi_attestation_probe
        PRIVATE
            -Wall
            -Wextra
            -Wpedantic
    )

    add_executable(diagnostic_probe
        tools/diagnostic_probe.cpp
    )
    target_link_libraries(diagnostic_probe
        PRIVATE
            ${COREMIDI_FRAMEWORK}
            ${COREFOUNDATION_FRAMEWORK}
    )
    target_compile_options(diagnostic_probe
        PRIVATE
            -Wall
            -Wextra
            -Wpedantic
    )

    add_executable(state_protocol_probe
        controller/src/coremidi_duplex.cpp
        controller/src/coremidi_duplex.hpp
        tools/state_protocol_probe.cpp
    )
    target_include_directories(state_protocol_probe
        PRIVATE
            controller/src
            firmware/src
    )
    target_link_libraries(state_protocol_probe
        PRIVATE
            variasynth_controller_core
            ${COREMIDI_FRAMEWORK}
            ${COREFOUNDATION_FRAMEWORK}
    )
    target_compile_options(state_protocol_probe
        PRIVATE
            -Wall
            -Wextra
            -Wpedantic
    )
    add_test(NAME state_protocol_probe_self_test
             COMMAND state_protocol_probe --self-test)

    add_executable(coreaudio_capture
        tools/coreaudio_capture.cpp
    )
    target_link_libraries(coreaudio_capture
        PRIVATE
            ${COREAUDIO_FRAMEWORK}
            ${COREFOUNDATION_FRAMEWORK}
    )
    target_compile_options(coreaudio_capture
        PRIVATE
            -Wall
            -Wextra
            -Wpedantic
    )
endif()
