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
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "fs-utils/misc/random.h"

namespace fs_utl {

uint16_t Random::seed_ = 0;

int Random::next(int bound) {
    if (bound <= 0 || bound > 0xFFFF) {
        // Invalid bound; keep the state advancing for determinism.
        nextRaw();
        return 0;
    }
    int16_t v = static_cast<int16_t>(nextRaw());
    // C++ % truncates toward zero, so the result takes the sign of the dividend.
    return static_cast<int>(v % static_cast<int>(static_cast<uint16_t>(bound)));
}

uint32_t Random::nextU(uint32_t bound) {
    if (bound == 0) {
        nextRaw();
        return 0;
    }
    return static_cast<uint32_t>(nextRaw()) % bound;
}

int Random::range(int min, int max) {
    if (max <= min) {
        return min;
    }
    return min + static_cast<int>(nextU(static_cast<uint32_t>(max - min + 1)));
}

}  // namespace fs_utl
