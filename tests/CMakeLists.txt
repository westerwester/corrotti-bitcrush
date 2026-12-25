# Stand-alone build of the DSP test-suite (no JUCE needed):
#   cmake -S tests -B build-tests -DCMAKE_BUILD_TYPE=Release && cmake --build build-tests
cmake_minimum_required(VERSION 3.22)
project(corrotti_dsp_tests LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(SRC ${CMAKE_CURRENT_SOURCE_DIR}/../Source)
add_executable(corrotti_dsp_tests
    dsp_tests.cpp
    ${SRC}/dsp/Engine.cpp
    ${SRC}/core/ParamSpecs.cpp
    ${SRC}/core/FactoryPresets.cpp
    ${SRC}/core/Randomizer.cpp)
