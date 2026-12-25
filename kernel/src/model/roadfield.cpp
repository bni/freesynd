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
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *   You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "fs-kernel/model/roadfield.h"

#include <format>
#include <string>

#include "fs-utils/io/file.h"

namespace fs_knl {

static uint32_t readLE32(const uint8_t *p) {
    return static_cast<uint32_t>(p[0])
        | (static_cast<uint32_t>(p[1]) << 8)
        | (static_cast<uint32_t>(p[2]) << 16)
        | (static_cast<uint32_t>(p[3]) << 24);
}

bool RoadField::parse(const uint8_t *data, size_t size) {
    offsets_.clear();
    data_.clear();
    width_ = height_ = depth_ = 0;

    // Header: width, height, depth (each a 32-bit little-endian word).
    constexpr size_t kHeaderSize = 12;
    if (data == nullptr || size < kHeaderSize) {
        return false;
    }
    width_ = static_cast<int>(readLE32(data));
    height_ = static_cast<int>(readLE32(data + 4));
    depth_ = static_cast<int>(readLE32(data + 8));
    if (width_ <= 0 || height_ <= 0 || depth_ <= 0) {
        return false;
    }

    size_t count = static_cast<size_t>(width_) * height_;
    if (kHeaderSize + count * 4 > size) {
        return false;
    }
    offsets_.resize(count);
    for (size_t i = 0; i < count; ++i) {
        offsets_[i] = readLE32(data + kHeaderSize + i * 4);
    }

    // Keep the raw buffer: the original converts the offsets to pointers into
    // it in place; resolving on demand lets the port keep the file bytes.
    data_.assign(data, data + size);
    return true;
}

bool RoadField::load(int mapNumber) {
    std::string filename = std::format("map{:02}.dat", mapNumber);
    size_t size = 0;
    uint8_t *data = fs_utl::File::loadOriginalFile(filename, size);
    if (data == nullptr) {
        return false;
    }
    bool ok = parse(data, size);
    delete[] data;
    return ok;
}

uint8_t RoadField::roadByteAt(int tx, int ty, int tz) const {
    if (tx < 0 || ty < 0 || tz < 0
            || tx >= width_ || ty >= height_ || tz >= depth_) {
        return 0;
    }
    size_t idx = static_cast<size_t>(tx) + static_cast<size_t>(ty) * width_;
    if (idx >= offsets_.size()) {
        return 0;
    }
    // init_map_data: pointer = (data + 0xc) + offset.
    size_t pos = 12 + offsets_[idx] + static_cast<size_t>(tz);
    if (pos >= data_.size()) {
        return 0;
    }
    return data_[pos];
}

}  // namespace fs_knl
