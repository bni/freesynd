#
#  FreeSynd - a remake of the classic Bullfrog game "Syndicate".
#
#   Copyright (C) 2023-2025  Benoit Blancard <benblan@users.sourceforge.net>
#
#   This program is free software: you can redistribute it and/or
#  modify it under the terms of the GNU General Public License as 
#  published by the Free Software Foundation, either version 3 of the
#  License, or (at your option) any later version.
#
#   This program is distributed in the hope that it will be useful,
#  but WITHOUT ANY WARRANTY; without even the implied warranty of 
#  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
#  See the GNU General Public License for more details.
#
#   You should have received a copy of the GNU General Public License
#  along with this program. If not, see <https://www.gnu.org/licenses/>. 
# 

cmake_minimum_required (VERSION 3.28)

project(
  Freesynd
  VERSION 0.961
  DESCRIPTION "Cross-platform, GPLed reimplementation of the classic Bullfrog game, Syndicate."
  HOMEPAGE_URL "https://freesynd.sourceforge.io/"
  LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20 CACHE STRING "The C++ standard to use")
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  message(STATUS "Setting build type to 'Debug' as none was specified.")
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "Choose the type of build." FORCE)

  # Set the possible values of build type for cmake-gui, ccmake
  set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS "Debug" "Release" "RelWithDebInfo")
endif ()

# ------------------------------------------------------------------
# System libraries (libpng, SDL3*, Catch2) are looked up with
# find_package(). The other dependencies (CLI11, utfcpp, CRCpp, Tracy,
# libADLMIDI) have no system lookup and are always downloaded with
# CMake's FetchContent.
# ------------------------------------------------------------------
include(FetchContent)

# --- libpng -------------------------------------------------------
find_package(PNG REQUIRED)

# --- CLI11 --------------------------------------------------------
FetchContent_Declare(
    cli11
    GIT_REPOSITORY https://github.com/CLIUtils/CLI11.git
    GIT_TAG        v2.4.2
)
FetchContent_MakeAvailable(cli11)

if(NOT TARGET CLI11::CLI11)
    add_library(CLI11::CLI11 INTERFACE IMPORTED)
    target_include_directories(CLI11::CLI11 INTERFACE "${cli11_SOURCE_DIR}/include")
endif()

# --- utfcpp (utf8cpp) ---------------------------------------------
FetchContent_Declare(
    utf8cpp
    GIT_REPOSITORY https://github.com/nemtrif/utfcpp.git
    GIT_TAG        v4.0.8
)
FetchContent_MakeAvailable(utf8cpp)

if(NOT TARGET utf8cpp)
    add_library(utf8cpp INTERFACE IMPORTED)
    target_include_directories(utf8cpp INTERFACE "${utf8cpp_SOURCE_DIR}/source")
endif()

# --- CRCpp --------------------------------------------------------
set(BUILD_TEST OFF CACHE BOOL "Disable CRCpp tests" FORCE)
set(BUILD_DOC OFF CACHE BOOL "Disable CRCpp docs" FORCE)
FetchContent_Declare(
    crccpp
    GIT_REPOSITORY https://github.com/d-bahr/CRCpp.git
    GIT_TAG        release-1.2.0.0
)
FetchContent_MakeAvailable(crccpp)

if(NOT TARGET CRCpp)
    message(FATAL_ERROR "CRCpp target not found after FetchContent_MakeAvailable")
endif()
add_library(crcpp::crcpp INTERFACE IMPORTED)
set_target_properties(crcpp::crcpp PROPERTIES
    INTERFACE_INCLUDE_DIRECTORIES "${crccpp_SOURCE_DIR}/inc"
    INTERFACE_LINK_LIBRARIES CRCpp
)

# --- Tracy (profiler) ---------------------------------------------
set(TRACY_ENABLE ON CACHE BOOL "Enable profiling with Tracy" FORCE)
FetchContent_Declare(
    tracy
    GIT_REPOSITORY https://github.com/wolfpld/tracy.git
    GIT_TAG        v0.13.1
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(tracy)

if(NOT TARGET Tracy::TracyClient)
    message(FATAL_ERROR "Tracy::TracyClient target not found after FetchContent_MakeAvailable")
endif()

# --- libADLMIDI ---------------------------------------------------
set(USE_JAVA_EMULATOR OFF CACHE BOOL "Disable the Java OPL3 emulator")
FetchContent_Declare(
    libAdl
    GIT_REPOSITORY https://github.com/Wohlstand/libADLMIDI.git
    GIT_TAG        v1.6.2.1
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(libAdl)

# --- Catch2 (tests only) ------------------------------------------
if(BUILD_TESTING)
    find_package(Catch2 3 REQUIRED)
endif()

configure_file(${CMAKE_CURRENT_SOURCE_DIR}/version.h.in ${CMAKE_CURRENT_SOURCE_DIR}/game/version.h)

#################################
# Compilation flags management
#################################

if (MSVC)
	# Add extra definitions just for MSVC.
	add_definitions (-D_CONSOLE -D_CRT_SECURE_NO_WARNINGS)
	# Override default flags for release builds.
	set (CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE} /O2 /Oi /Ot /GL")
	set (CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} /O2 /Oi /Ot /GL")
	set (CMAKE_EXE_LINKER_FLAGS_RELEASE "${CMAKE_EXE_LINKER_FLAGS_RELEASE} /LTCG")
endif ()

#################################
# Installation management
#################################

# Using GNU Coding Standards
include(GNUInstallDirs)

# FS_ETC_DIR controls the location of the freesynd.ini directory
if (NOT FS_ETC_DIR)
    if (UNIX)
        SET(FS_ETC_DIR "${CMAKE_INSTALL_FULL_SYSCONFDIR}/freesynd")
    elseif (WIN32)
        SET(FS_ETC_DIR "${CMAKE_INSTALL_PREFIX}")
    endif()
endif (NOT FS_ETC_DIR)

# FS_DATA_DIR controls the location of the freesynd data
if (NOT FS_DATA_DIR)
    if (UNIX)
        SET(FS_DATA_DIR "${CMAKE_INSTALL_FULL_DATADIR}/freesynd")
    elseif (WIN32)
        SET(FS_DATA_DIR "${CMAKE_INSTALL_PREFIX}")
    endif()
endif (NOT FS_DATA_DIR)

# FS_ORIGINAL_DATA selects which original Syndicate data set is bundled.
# It is either the name of a folder in the repository root (data_floppy,
# data_plus, data_revolt) or an absolute path to an original "DATA" directory.
set(FS_ORIGINAL_DATA "data_floppy" CACHE STRING
    "Original Syndicate data set: data_floppy|data_plus|data_revolt or an absolute path")
set_property(CACHE FS_ORIGINAL_DATA PROPERTY STRINGS data_floppy data_plus data_revolt)

if (IS_ABSOLUTE "${FS_ORIGINAL_DATA}")
    set(FS_ORIGINAL_DATA_PATH "${FS_ORIGINAL_DATA}")
else ()
    set(FS_ORIGINAL_DATA_PATH "${CMAKE_SOURCE_DIR}/${FS_ORIGINAL_DATA}")
endif ()

if (EXISTS "${FS_ORIGINAL_DATA_PATH}")
    set(FS_ORIGINAL_DATA_AVAILABLE TRUE)
else ()
    set(FS_ORIGINAL_DATA_AVAILABLE FALSE)
    message(WARNING
        "FS_ORIGINAL_DATA='${FS_ORIGINAL_DATA}' not found at '${FS_ORIGINAL_DATA_PATH}'.\n"
        "Place the original data in '${CMAKE_SOURCE_DIR}/${FS_ORIGINAL_DATA}' (or pass an absolute path) and reconfigure.")
endif ()

# Human readable name of the selected data set, used in log messages.
if (FS_ORIGINAL_DATA STREQUAL "data_floppy")
    set(FS_ORIGINAL_DATA_LABEL "Floppy")
elseif (FS_ORIGINAL_DATA STREQUAL "data_plus")
    set(FS_ORIGINAL_DATA_LABEL "Plus")
elseif (FS_ORIGINAL_DATA STREQUAL "data_revolt")
    set(FS_ORIGINAL_DATA_LABEL "Revolt")
else ()
    set(FS_ORIGINAL_DATA_LABEL "${FS_ORIGINAL_DATA}")
endif ()

# The CRC file matching the selected data set is staged as ref/original_data.crc.
set(FS_ORIGINAL_DATA_CRC "" CACHE FILEPATH
    "CRC list for the selected original data (auto-detected if empty)")
if (NOT FS_ORIGINAL_DATA_CRC)
    foreach (_crc_candidate
            "${FS_ORIGINAL_DATA_PATH}/original_data.crc"
            "${CMAKE_SOURCE_DIR}/data/ref/${FS_ORIGINAL_DATA}.crc")
        if (EXISTS "${_crc_candidate}")
            set(FS_ORIGINAL_DATA_CRC "${_crc_candidate}")
            break()
        endif ()
    endforeach ()
endif ()
if (FS_ORIGINAL_DATA_CRC)
    message(STATUS "Original data: ${FS_ORIGINAL_DATA} (CRC: ${FS_ORIGINAL_DATA_CRC})")
else ()
    message(WARNING "No CRC file found for original data '${FS_ORIGINAL_DATA}'; the runtime data test will fail.")
endif ()

# Single build-tree staging directory for all runtime data.
set(FS_DATA_STAGE "${CMAKE_BINARY_DIR}/data")

#################################
# Specify the project's components
#################################

if(BUILD_TESTING)
    find_package(Catch2 3 REQUIRED)
    if(CMAKE_PROJECT_NAME STREQUAL PROJECT_NAME)
        include(CTest)
        include(Catch)
    endif()
endif()


# Build the sources in these subdirectory.
add_subdirectory (data)
add_subdirectory (utils)
add_subdirectory (engine)
add_subdirectory (kernel)
add_subdirectory (game)

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    # The editor is build only in Development mode
    add_subdirectory (editor)
endif()

