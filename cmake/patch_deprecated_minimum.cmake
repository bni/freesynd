# Rewrites an old cmake_minimum_required(VERSION <x>) in a fetched dependency's
# CMakeLists.txt to 3.10 so that modern CMake does not emit:
#
#   CMake Warning (deprecated) ... Compatibility with CMake < 3.10 ...
#
# Only versions older than 3.10 are touched: a dependency that already requires
# 3.10 or newer is left unchanged. This script is invoked from FetchContent's
# PATCH_COMMAND, which runs with the dependency's source directory as the
# working directory, and it is idempotent so it is safe to run more than once.
#
# Usage: cmake -DFILE=CMakeLists.txt -P patch_deprecated_minimum.cmake

if(NOT DEFINED FILE)
    message(FATAL_ERROR "patch_deprecated_minimum.cmake: FILE is not defined")
endif()

if(NOT EXISTS "${FILE}")
    message(FATAL_ERROR "patch_deprecated_minimum.cmake: file not found: ${FILE}")
endif()

file(READ "${FILE}" _content)

if(_content MATCHES "cmake_minimum_required[ \t]*\\([ \t]*VERSION[ \t]+[0-9]+(\\.[0-9]+)*\\.\\.\\.")
    # A version range (e.g. "3.2...4.0") already avoids the deprecation warning.
    message(STATUS "No patch needed in ${FILE} (already uses a cmake_minimum_required() version range)")
elseif(_content MATCHES "cmake_minimum_required[ \t]*\\([ \t]*VERSION[ \t]+([0-9]+)\\.([0-9]+)")
    set(_major "${CMAKE_MATCH_1}")
    set(_minor "${CMAKE_MATCH_2}")

    if(_major LESS 3 OR _major EQUAL 3 AND _minor LESS 10)
        string(REGEX REPLACE
            "cmake_minimum_required[ \t]*\\([ \t]*VERSION[ \t]+[0-9]+(\\.[0-9]+)*"
            "cmake_minimum_required(VERSION 3.10"
            _content "${_content}")
        file(WRITE "${FILE}" "${_content}")
        message(STATUS "Patched deprecated cmake_minimum_required(VERSION ${_major}.${_minor}) in ${FILE}")
    else()
        message(STATUS "No deprecated cmake_minimum_required() in ${FILE} (VERSION ${_major}.${_minor})")
    endif()
else()
    message(STATUS "No cmake_minimum_required() found in ${FILE}")
endif()
