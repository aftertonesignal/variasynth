cmake_minimum_required(VERSION 3.24)

# De-duplicate static libraries on Apple link lines where CMake can; without
# it the linker reports the controller core once per path that reaches it.
if(POLICY CMP0156)
    cmake_policy(SET CMP0156 NEW)
endif()

project(VariasynthControl VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
include(CTest)

# The controller's own warning set. MSVC rejects the GCC/Clang spellings.
if(MSVC)
    set(VARIASYNTH_WARNING_FLAGS /W4)
else()
    set(VARIASYNTH_WARNING_FLAGS -Wall -Wextra -Wpedantic)
endif()

# The shared engine headers are checked under the project's own warning set
# by the firmware, the host tests, and VariasynthControllerCore. The two
# targets that also take JUCE's recommended set see them as system headers:
# that set adds -Wfloat-equal, and the engine compares floats exactly on
# purpose (an unchanged target is detected by identity, not by tolerance).
function(variasynth_shared_headers_are_system target)
    target_include_directories(${target} SYSTEM PRIVATE ../firmware/src)
endfunction()

set(JUCE_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(JUCE_BUILD_EXTRAS OFF CACHE BOOL "" FORCE)
set(JUCE_ENABLE_MODULE_SOURCE_GROUPS ON CACHE BOOL "" FORCE)

# JUCE 8.0.12, pinned to the exact revision already used by the sibling
# Aftertone & Signal plugin. A local FETCHCONTENT_SOURCE_DIR_JUCE override keeps
# normal builds offline without weakening the repository pin.
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 29396c22c93392d6738e021b83196283d6e4d850
    GIT_SHALLOW FALSE
)
FetchContent_MakeAvailable(JUCE)

add_library(VariasynthStateProtocol STATIC
    ../firmware/src/protocol/device_endpoint.cpp
    ../firmware/src/protocol/device_endpoint.hpp
    ../firmware/src/protocol/state_protocol.cpp
    ../firmware/src/protocol/state_protocol.hpp
)
target_include_directories(VariasynthStateProtocol
    PUBLIC
        ../firmware/src
)
target_compile_features(VariasynthStateProtocol PUBLIC cxx_std_14)
set_target_properties(VariasynthStateProtocol
    PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_options(VariasynthStateProtocol
    PRIVATE ${VARIASYNTH_WARNING_FLAGS})

add_library(VariasynthControllerCore STATIC
    src/controller_router.cpp
    src/controller_router.hpp
    src/library_artifact.cpp
    src/library_artifact.hpp
    src/modaline_body_control.cpp
    src/modaline_body_control.hpp
    src/modaline_body_limits.hpp
    src/program_editor_model.cpp
    src/program_editor_model.hpp
    src/protocol_session.cpp
    src/protocol_session.hpp
    src/read_only_transport_probe.cpp
    src/read_only_transport_probe.hpp
)
target_include_directories(VariasynthControllerCore
    PUBLIC
        src
        ../firmware/src
)
target_link_libraries(VariasynthControllerCore
    PUBLIC VariasynthStateProtocol)
target_compile_features(VariasynthControllerCore PUBLIC cxx_std_14)
set_target_properties(VariasynthControllerCore
    PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_options(VariasynthControllerCore
    PRIVATE ${VARIASYNTH_WARNING_FLAGS})

if(APPLE)
    find_library(COREMIDI_FRAMEWORK CoreMIDI REQUIRED)
    find_library(COREFOUNDATION_FRAMEWORK CoreFoundation REQUIRED)
    add_library(VariasynthStandaloneState STATIC
        src/coremidi_duplex.cpp
        src/coremidi_duplex.hpp
        src/standalone_state_client.cpp
        src/standalone_state_client.hpp
    )
    target_include_directories(VariasynthStandaloneState PUBLIC src)
    target_link_libraries(VariasynthStandaloneState
        PUBLIC
            VariasynthControllerCore
            juce::juce_events
        PRIVATE
            ${COREMIDI_FRAMEWORK}
            ${COREFOUNDATION_FRAMEWORK}
    )
    target_compile_options(VariasynthStandaloneState
        PRIVATE ${VARIASYNTH_WARNING_FLAGS})
    target_compile_features(VariasynthStandaloneState PUBLIC cxx_std_20)
    set_target_properties(VariasynthStandaloneState
        PROPERTIES POSITION_INDEPENDENT_CODE ON)
endif()

juce_add_plugin(VariasynthControl
    COMPANY_NAME "Aftertone & Signal"
    BUNDLE_ID "com.aftertone.variasynth-control.dev"
    PLUGIN_MANUFACTURER_CODE Aftr
    PLUGIN_CODE Vctl
    PRODUCT_NAME "Variasynth Control Dev"
    FORMATS VST3 Standalone
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT TRUE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Tools
)

target_sources(VariasynthControl PRIVATE
    src/controller_theme.cpp
    src/controller_theme.hpp
    src/patch_library.cpp
    src/patch_library.hpp
    src/plugin_editor.cpp
    src/plugin_editor.hpp
    src/plugin_processor.cpp
    src/plugin_processor.hpp
)
target_include_directories(VariasynthControl PRIVATE src)
target_link_libraries(VariasynthControl
    PRIVATE
        VariasynthControllerCore
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
if(APPLE)
    target_link_libraries(VariasynthControl
        PRIVATE VariasynthStandaloneState)
endif()
variasynth_shared_headers_are_system(VariasynthControl)
target_compile_definitions(VariasynthControl PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

if(APPLE)
    option(VARIASYNTH_ADHOC_SIGN_DEV_BUNDLES
           "Ad-hoc sign local development bundles after JUCE adds resources"
           ON)
    if(VARIASYNTH_ADHOC_SIGN_DEV_BUNDLES)
        foreach(bundle_target
                VariasynthControl_VST3
                VariasynthControl_Standalone)
            add_custom_command(TARGET ${bundle_target} POST_BUILD
                COMMAND /usr/bin/codesign --force --deep --sign -
                        "$<TARGET_BUNDLE_DIR:${bundle_target}>"
                COMMENT "Ad-hoc signing ${bundle_target} development bundle"
                VERBATIM)
        endforeach()
    endif()
endif()

if(BUILD_TESTING)
    add_executable(VariasynthLibraryArtifactTests
        tests/library_artifact_tests.cpp
    )
    target_link_libraries(VariasynthLibraryArtifactTests
        PRIVATE VariasynthControllerCore)
    target_compile_options(VariasynthLibraryArtifactTests
        PRIVATE ${VARIASYNTH_WARNING_FLAGS})
    add_test(NAME VariasynthLibraryArtifactTests
             COMMAND VariasynthLibraryArtifactTests)

    add_executable(VariasynthPatchLibraryTests
        src/patch_library.cpp
        src/patch_library.hpp
        tests/patch_library_tests.cpp
    )
    target_include_directories(VariasynthPatchLibraryTests PRIVATE src)
    target_link_libraries(VariasynthPatchLibraryTests
        PRIVATE
            VariasynthControllerCore
            juce::juce_core)
    target_compile_options(VariasynthPatchLibraryTests
        PRIVATE ${VARIASYNTH_WARNING_FLAGS})
    add_test(NAME VariasynthPatchLibraryTests
             COMMAND VariasynthPatchLibraryTests)

    add_executable(VariasynthProtocolSessionTests
        tests/protocol_session_tests.cpp
    )
    target_link_libraries(VariasynthProtocolSessionTests
        PRIVATE VariasynthControllerCore)
    target_compile_options(VariasynthProtocolSessionTests
        PRIVATE ${VARIASYNTH_WARNING_FLAGS})
    add_test(NAME VariasynthProtocolSessionTests
             COMMAND VariasynthProtocolSessionTests)

    add_executable(VariasynthControllerPluginTests
        src/controller_theme.cpp
        src/controller_theme.hpp
        src/patch_library.cpp
        src/patch_library.hpp
        src/plugin_editor.cpp
        src/plugin_editor.hpp
        src/plugin_processor.cpp
        src/plugin_processor.hpp
        tests/plugin_tests.cpp
    )
    target_include_directories(VariasynthControllerPluginTests PRIVATE src)
    target_link_libraries(VariasynthControllerPluginTests
        PRIVATE
            VariasynthControllerCore
            juce::juce_audio_utils
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags
    )
    if(APPLE)
        target_link_libraries(VariasynthControllerPluginTests
            PRIVATE VariasynthStandaloneState)
    endif()
    variasynth_shared_headers_are_system(VariasynthControllerPluginTests)
    target_compile_definitions(VariasynthControllerPluginTests PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
    )
    add_test(NAME VariasynthControllerPluginTests
             COMMAND VariasynthControllerPluginTests)
endif()
