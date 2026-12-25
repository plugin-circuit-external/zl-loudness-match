# ZL Loudness Match as a WCLAP, see circuit-forge/cmake/circuit-forge.cmake for the two configurations. It needs no submodules.
cmake_minimum_required(VERSION 3.25)
project(zl-loudness-match-wclap VERSION 0.2.4 LANGUAGES C CXX ASM)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CIRCUIT_FORGE "${CMAKE_CURRENT_LIST_DIR}/../../circuit-forge" CACHE PATH "circuit-forge checkout")

# Name and manufacturer are also the folders of the editor's settings
set(CIRCUIT_FORGE_JUCE_DEFINITIONS
    JucePlugin_Name="ZL Loudness Match" JucePlugin_Desc="ZL Loudness Match" JucePlugin_Manufacturer="ZL"
    JucePlugin_VersionString="${PROJECT_VERSION}" JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=0
    JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0 JucePlugin_EditorRequiresKeyboardFocus=1)
include("${CIRCUIT_FORGE}/cmake/circuit-forge-juce.cmake")

set(ROOT "${CMAKE_CURRENT_LIST_DIR}/..")
set(SRC "${ROOT}/source")
set(BUNDLE "${CMAKE_BINARY_DIR}/zl-loudness-match.wclap")

set(BINARY_DATA)
if(CIRCUIT_FORGE_VARIANT STREQUAL "editor") # only the editor has a font and pictures
    circuit_forge_binary_data(BINARY_DATA BinaryData "${ROOT}/resources/logo.svg" "${ROOT}/resources/zlaudio.svg"
        "${ROOT}/resources/font/OpenSans-SemiBold.ttf")
endif()

add_library(zl_loudness_match_processor OBJECT "${SRC}/PluginProcessor.cpp" "${SRC}/State/dummy_processor.cpp"
    "${SRC}/DSP/LUFSMeter/Ebu128LoudnessMeter.cpp" "${SRC}/DSP/LUFSMeter/filters/SecondOrderIIRFilter.cpp" ${BINARY_DATA})
target_include_directories(zl_loudness_match_processor PUBLIC "${SRC}" "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_compile_definitions(zl_loudness_match_processor PUBLIC
    $<IF:$<STREQUAL:${CIRCUIT_FORGE_VARIANT},editor>,ZLLMATCH_EDITOR_ONLY=1,ZLLMATCH_HEADLESS=1>)
target_compile_options(zl_loudness_match_processor PRIVATE -w)
target_link_libraries(zl_loudness_match_processor PUBLIC circuit_forge_juce)

if(CIRCUIT_FORGE_VARIANT STREQUAL "editor")
    file(GLOB UI_SOURCES "${SRC}/Panel/*.cpp")
    add_executable(zl_loudness_match_editor editor.cpp "${SRC}/PluginEditor.cpp" "${SRC}/State/property.cpp" ${UI_SOURCES})
    target_compile_options(zl_loudness_match_editor PRIVATE -w)
    target_link_libraries(zl_loudness_match_editor PRIVATE zl_loudness_match_processor)
    circuit_forge_editor(zl_loudness_match_editor BUNDLE "${BUNDLE}" PAGE "${CMAKE_CURRENT_LIST_DIR}/index.html")
else()
    add_executable(zl_loudness_match_module module.cpp "${CIRCUIT_FORGE}/modules/wclap_juce/plugin.cpp")
    target_link_libraries(zl_loudness_match_module PRIVATE zl_loudness_match_processor)
    circuit_forge_module(zl_loudness_match_module BUNDLE "${BUNDLE}")
    add_custom_command(TARGET zl_loudness_match_module POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy "${ROOT}/LICENSE" "${CMAKE_CURRENT_LIST_DIR}/licenses/LICENSE-GPL-3.0.txt" "${BUNDLE}" VERBATIM)
endif()
