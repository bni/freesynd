/*
 *  FreeSynd - a remake of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2026  FreeSynd contributors
 *
 *   This program is free software: you can redistribute it and/or
 *  modify it under the terms of the GNU General Public License as
 *  published by the Free Software Foundation, either version 3 of
 *  the License, or (at your option) any later version.
 *
 *   This program is distributed in the hope that it will be useful,
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *   You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#ifndef FS_KERNEL_MODEL_ROADFIELD_H
#define FS_KERNEL_MODEL_ROADFIELD_H

#include <cstddef>
#include <cstdint>
#include <vector>

namespace fs_knl {

/*!
 * The original map's road/height field (the global `data_55358` built by
 * `init_map_data` @ 0x235d0).
 *
 * `mapNN.dat` (RNC-compressed) holds a 12-byte header {width, height, depth},
 * followed by `width * height` 32-bit offsets. Each offset is relative to the
 * start of the offset array and points to a vertical column of `depth` road
 * bytes. The original turns the offsets into pointers in place; the port keeps
 * the raw buffer and resolves on demand.
 */
class RoadField {
public:
    /*!
     * Loads and parses `mapNN.dat` for the given map number.
     * \return true on success
     */
    bool load(int mapNumber);

    /*!
     * Parses an in-memory decompressed map file.
     * \return true if the header and offset array are consistent
     */
    bool parse(const uint8_t *data, size_t size);

    bool isValid() const { return !offsets_.empty(); }
    int width() const { return width_; }
    int height() const { return height_; }
    int depth() const { return depth_; }

    /*!
     * Original `i_can_walk_here` lookup: the road byte at the given tile.
     * \return the road byte, or 0 when the tile is out of range
     */
    uint8_t roadByteAt(int tx, int ty, int tz) const;

private:
    int width_ = 0;
    int height_ = 0;
    int depth_ = 0;
    std::vector<uint32_t> offsets_;
    std::vector<uint8_t> data_;
};

}  // namespace fs_knl

#endif  // FS_KERNEL_MODEL_ROADFIELD_H
