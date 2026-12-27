# NeuralPi as a WCLAP, see circuit-forge/cmake/circuit-forge.cmake for the two configurations.
# Submodules: modules/{json,RTNeural} and RTNeural's own modules/xsimd.
cmake_minimum_required(VERSION 3.25)
project(neural-pi-wclap VERSION 1.3.0 LANGUAGES C CXX ASM)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CIRCUIT_FORGE "${CMAKE_CURRENT_LIST_DIR}/../../circuit-forge" CACHE PATH "circuit-forge checkout")

set(CIRCUIT_FORGE_JUCE_DEFINITIONS
    JucePlugin_Name="NeuralPi" JucePlugin_Desc="NeuralPi" JucePlugin_Manufacturer="GuitarML"
    JucePlugin_VersionString="${PROJECT_VERSION}" JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=0
    JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0 JucePlugin_EditorRequiresKeyboardFocus=0
    JUCE_WEBCLAP_EXACT_SMOOTHING=1) # as the original's JUCE 6
include("${CIRCUIT_FORGE}/cmake/circuit-forge-juce.cmake")

set(ROOT "${CMAKE_CURRENT_LIST_DIR}/..")
set(MODULES "${ROOT}/modules")
set(BUNDLE "${CMAKE_BINARY_DIR}/neural-pi.wclap")

# xsimd 7 has no WebAssembly, but SSE. Emscripten has these intrinsics on WebAssembly's 128 bit, as plain headers that
# wasi-sdk's clang takes as well.
set(SSE "${CIRCUIT_FORGE_ROOT}/.toolchains/emsdk-7.0.0/upstream/emscripten/system/include/compat")
foreach(header xmmintrin emmintrin pmmintrin tmmintrin smmintrin)
    file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/sse/${header}.h" CONTENT "#include \"${SSE}/${header}.h\"\n")
endforeach()

# This version of the JSON library takes the iterators of a std::array for pointers, which they aren't in this libc++
set(SERIALIZER nlohmann/detail/output/serializer.hpp)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${MODULES}/json/include/${SERIALIZER}")
file(READ "${MODULES}/json/include/${SERIALIZER}" text)
string(REPLACE "auto* const" "const auto" text "${text}")
file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/patched/${SERIALIZER}" CONTENT "${text}" @ONLY)

set(SOURCES)
foreach(name Eq4Band PluginProcessor RTNeuralLSTM)
    list(APPEND SOURCES "${ROOT}/Source/${name}.cpp")
endforeach()
set(MODEL_FILES)
foreach(name BluesJr HT40_Overdrive TS9)
    list(APPEND MODEL_FILES "${ROOT}/models/${name}.json")
endforeach()

if(CIRCUIT_FORGE_VARIANT STREQUAL "editor")
    set(FONTS "${CIRCUIT_FORGE}/.toolchains/fonts/DejaVuSans.ttf" "${CIRCUIT_FORGE}/.toolchains/fonts/DejaVuSans-Bold.ttf")
    circuit_forge_binary_data(WEB_FONTS WebFonts ${FONTS})
    circuit_forge_binary_data(BINARY_DATA BinaryData ${MODEL_FILES} "${ROOT}/resources/npi_background.jpg")
    add_executable(neural_pi_editor editor.cpp ${SOURCES} "${ROOT}/Source/PluginEditor.cpp" ${WEB_FONTS} ${BINARY_DATA})
    set(TARGET neural_pi_editor)
else()
    circuit_forge_binary_data(BINARY_DATA BinaryData ${MODEL_FILES})
    add_executable(neural_pi_module module.cpp "${CIRCUIT_FORGE}/modules/wclap_juce/plugin.cpp" ${SOURCES} ${BINARY_DATA})
    target_compile_definitions(neural_pi_module PRIVATE NEURALPI_HEADLESS=1)
    set(TARGET neural_pi_module)
endif()
target_include_directories(${TARGET} PRIVATE . shim/Source "${CMAKE_BINARY_DIR}/patched" "${CMAKE_BINARY_DIR}/sse" "${CMAKE_CURRENT_BINARY_DIR}/generated" "${ROOT}/Source"
    "${MODULES}/json/include" "${MODULES}/RTNeural" "${MODULES}/RTNeural/modules/xsimd/include")
target_compile_definitions(${TARGET} PRIVATE __SSE__=1 __SSE2__=1 __SSE3__=1 __SSSE3__=1 __SSE4_1__=1
    USE_XSIMD=1)
target_compile_options(${TARGET} PRIVATE -w)
target_link_libraries(${TARGET} PRIVATE circuit_forge_juce)

if(CIRCUIT_FORGE_VARIANT STREQUAL "editor")
    circuit_forge_editor(${TARGET} BUNDLE "${BUNDLE}" PAGE "${CMAKE_CURRENT_LIST_DIR}/index.html")
else()
    circuit_forge_module(${TARGET} BUNDLE "${BUNDLE}")
endif()
