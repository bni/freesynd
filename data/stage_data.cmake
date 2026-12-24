#  FreeSynd - a remake of the classic Bullfrog game "Syndicate".
#
#  Copyright (C) 2023-2026  Benoit Blancard <benblan@users.sourceforge.net>
#
#  This program is free software: you can redistribute it and/or
#  modify it under the terms of the GNU General Public License as
#  published by the Free Software Foundation, either version 3 of the
#  License, or (at your option) any later version.
#
#  This program is distributed in the hope that it will be useful,
#  but WITHOUT ANY WARRANTY; without even the implied warranty of
#  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
#  GNU General Public License for more details.
#
#  You should have received a copy of the GNU General Public License
#  along with this program. If not, see <https://www.gnu.org/licenses/>.

# ------------------------------------------------------------------
# Stages the FreeSynd runtime data into a single build-tree directory.
# Invoked by the "freesynd-data" target (see data/CMakeLists.txt).
#
# Resulting layout (identical on every platform):
#   ${FS_DATA_STAGE}/cursors
#   ${FS_DATA_STAGE}/lang
#   ${FS_DATA_STAGE}/ref
#   ${FS_DATA_STAGE}/data       <- selected original data
#
# Input variables (passed with -D):
#   FS_DATA_STAGE               destination directory
#   FS_SOURCE_DATA_DIR          FreeSynd's own data directory (data/)
#   FS_ORIGINAL_DATA_PATH       selected original data directory
#   FS_ORIGINAL_DATA_AVAILABLE  TRUE if the original data directory exists
#   FS_ORIGINAL_DATA_CRC        selected CRC list (may be empty)
# ------------------------------------------------------------------

file(REMOVE_RECURSE "${FS_DATA_STAGE}")
file(MAKE_DIRECTORY "${FS_DATA_STAGE}")

file(COPY "${FS_SOURCE_DATA_DIR}/cursors/" DESTINATION "${FS_DATA_STAGE}/cursors")
file(COPY "${FS_SOURCE_DATA_DIR}/lang/" DESTINATION "${FS_DATA_STAGE}/lang")

# FreeSynd's own reference data, but excluding the per-version CRC lists: only
# the selected list is staged below as ref/original_data.crc.
file(COPY "${FS_SOURCE_DATA_DIR}/ref/" DESTINATION "${FS_DATA_STAGE}/ref"
     PATTERN "*.crc" EXCLUDE)

if (FS_ORIGINAL_DATA_AVAILABLE)
    file(COPY "${FS_ORIGINAL_DATA_PATH}/" DESTINATION "${FS_DATA_STAGE}/data")
endif ()

if (FS_ORIGINAL_DATA_CRC)
    file(COPY "${FS_ORIGINAL_DATA_CRC}" DESTINATION "${FS_DATA_STAGE}/ref")
    get_filename_component(_crc_name "${FS_ORIGINAL_DATA_CRC}" NAME)
    if (NOT _crc_name STREQUAL "original_data.crc")
        file(RENAME "${FS_DATA_STAGE}/ref/${_crc_name}"
                    "${FS_DATA_STAGE}/ref/original_data.crc")
    endif ()
endif ()
