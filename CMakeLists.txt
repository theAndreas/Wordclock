cmake_minimum_required(VERSION 3.16)

# Top-level entry point. Selects which platform backend to build; the firmware
# core in src/ is shared and pulled in by the chosen platform. The version is the one
# src/Version/Version.h reports, which `make changelog` writes into both; on one line, as
# release.yml reads it.
project(Wordclock VERSION 0.1.0 LANGUAGES NONE)

# enable_testing() rather than include(CTest): the latter also pulls in the
# Nightly/Experimental/Continuous dashboard targets and wants a CTestConfig.cmake,
# none of which this project uses.
enable_testing()

# On by default because the tests share their objects with the application, so
# they cost one more translation unit and a link rather than a second build of
# the firmware core.
option(WORDCLOCK_BUILD_TESTS "Build the platform test executable" ON)

# WORDCLOCK_SANITIZE, WORDCLOCK_COVERAGE, WORDCLOCK_FUZZ and WORDCLOCK_CXX20, which the presets of
# those names turn on, are cmake/checks.cmake's, included by the simulator's build, the one they
# instrument; the simulator's build picks its standard by the last.

set(PLATFORM simulator CACHE STRING "Target platform: simulator | esp32 | avr-dx")

# The warnings both backends built here are compiled with, read from the list the host tests'
# run.sh read as well. Why each is on, and why some are not, is in that file.
file(STRINGS "${CMAKE_SOURCE_DIR}/platform/warnings.txt" WORDCLOCK_WARNINGS REGEX "^-")

# Utl, the small standard library the firmware builds on, is the submodule extern/Utl. Its
# sources are compiled into each image as the firmware's own are, with the same flags; its
# headers are included as a system's, so that neither the warnings nor clang-tidy read another
# project's code by this one's rules.
set(UTL_DIR "${CMAKE_SOURCE_DIR}/extern/Utl/src")
if(NOT EXISTS "${UTL_DIR}/Utl.h")
    message(FATAL_ERROR "extern/Utl is empty, as a clone without --recursive leaves it: "
                        "git submodule update --init --recursive")
endif()
file(GLOB_RECURSE UTL_SOURCES CONFIGURE_DEPENDS "${UTL_DIR}/*.cpp")

if(PLATFORM STREQUAL "simulator")
    add_subdirectory(platform/simulator)
elseif(PLATFORM STREQUAL "esp32")
    message(FATAL_ERROR
        "The esp32 platform is built with PlatformIO, not CMake: "
        "pio run -t upload -d platform/esp32. See platform/esp32/README.md.")
elseif(PLATFORM STREQUAL "avr-dx")
    # Checked here rather than in the backend: a compiler cannot be swapped after the
    # project is configured, so by the time that CMakeLists runs it is already too late
    # to say anything useful.
    if(NOT CMAKE_SYSTEM_PROCESSOR STREQUAL "avr")
        message(FATAL_ERROR
            "The avr-dx platform cross-compiles, and its toolchain has to be named when "
            "the build directory is created:\n"
            "  cmake --preset avr\n"
            "which is short for -DPLATFORM=avr-dx "
            "-DCMAKE_TOOLCHAIN_FILE=platform/avr-dx/toolchain-avr.cmake.\n"
            "See platform/avr-dx/README.md.")
    endif()
    add_subdirectory(platform/avr-dx)
else()
    message(FATAL_ERROR "Unknown PLATFORM '${PLATFORM}' (expected: simulator | esp32 | avr-dx)")
endif()
