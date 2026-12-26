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
# ------------------------------------------------------------------

file(REMOVE_RECURSE "${FS_DATA_STAGE}")
file(MAKE_DIRECTORY "${FS_DATA_STAGE}")

file(COPY "${FS_SOURCE_DATA_DIR}/cursors/" DESTINATION "${FS_DATA_STAGE}/cursors")
file(COPY "${FS_SOURCE_DATA_DIR}/lang/" DESTINATION "${FS_DATA_STAGE}/lang")

# FreeSynd's own reference data, including every per-version CRC list
# (data_floppy.crc, data_plus.crc, data_revolt.crc). The runtime selects the
# one matching the original data actually present.
file(COPY "${FS_SOURCE_DATA_DIR}/ref/" DESTINATION "${FS_DATA_STAGE}/ref")

if (FS_ORIGINAL_DATA_AVAILABLE)
    file(COPY "${FS_ORIGINAL_DATA_PATH}/" DESTINATION "${FS_DATA_STAGE}/data")
endif ()

# Original data provided as an absolute path may ship its own checksum list.
# Stage it so the runtime can verify it as an extra candidate.
if (EXISTS "${FS_ORIGINAL_DATA_PATH}/original_data.crc")
    file(COPY "${FS_ORIGINAL_DATA_PATH}/original_data.crc"
         DESTINATION "${FS_DATA_STAGE}/ref")
endif ()
