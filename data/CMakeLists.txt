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

# Note that headers are optional, and do not affect add_library, but they will not
# show up in IDEs unless they are listed in add_library.

# ------------------------------------------------------------------
# Stage all runtime data into a single build-tree directory. FreeSynd's
# own data (cursors/, lang/, ref/) is copied next to the selected original
# Syndicate data set, which is staged as "data/". Every platform deploys
# from this directory so the resulting layout is identical everywhere:
#
#   ${FS_DATA_STAGE}/cursors
#   ${FS_DATA_STAGE}/lang
#   ${FS_DATA_STAGE}/ref
#   ${FS_DATA_STAGE}/data       <- selected original data
# ------------------------------------------------------------------
add_custom_target(freesynd-data ALL
    COMMAND ${CMAKE_COMMAND}
            "-DFS_DATA_STAGE=${FS_DATA_STAGE}"
            "-DFS_SOURCE_DATA_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
            "-DFS_ORIGINAL_DATA_PATH=${FS_ORIGINAL_DATA_PATH}"
            "-DFS_ORIGINAL_DATA_AVAILABLE=${FS_ORIGINAL_DATA_AVAILABLE}"
            "-DFS_ORIGINAL_DATA_CRC=${FS_ORIGINAL_DATA_CRC}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/stage_data.cmake"
    COMMENT "Staging FreeSynd data (original data set: ${FS_ORIGINAL_DATA})"
    VERBATIM)

if (NOT FS_ORIGINAL_DATA_AVAILABLE)
    message(WARNING
        "No original data found at '${FS_ORIGINAL_DATA_PATH}'. "
        "Building without original data; place the files there and reconfigure.")
endif ()

# Install data directory
if (APPLE)
    # On Mac the data is part of the app bundle. It is staged into the
    # bundle's Resources folder by a POST_BUILD command on the freesynd
    # target (see game/CMakeLists.txt), so nothing to do here.
elseif(WIN32)
    install (DIRECTORY "${FS_DATA_STAGE}/" DESTINATION "data")

    # Put the freesynd file in the same directory as the freesynd.exe
    install (FILES ${CMAKE_CURRENT_SOURCE_DIR}/freesynd.ini DESTINATION ".")
else ()
    install (DIRECTORY "${FS_DATA_STAGE}/" DESTINATION "${CMAKE_INSTALL_FULL_DATADIR}/freesynd")

    install (FILES ${CMAKE_CURRENT_SOURCE_DIR}/freesynd.ini DESTINATION "${FS_ETC_DIR}")
endif()
