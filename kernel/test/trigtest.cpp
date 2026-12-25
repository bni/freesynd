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
#include <catch2/catch_test_macros.hpp>

#include "fs-kernel/model/trig.h"

using fs_knl::trig::sin8;
using fs_knl::trig::cos8;
using fs_knl::trig::arctan;

TEST_CASE( "Original 8.8 sine and cosine tables", "[kernel][trig]" ) {
    SECTION( "the cardinal angles match the extracted table") {
        REQUIRE( sin8(0) == 0 );
        REQUIRE( sin8(64) == 256 );
        REQUIRE( sin8(128) == 0 );
        REQUIRE( sin8(192) == -256 );
        REQUIRE( sin8(255) == -6 );
    }

    SECTION( "cosine is the sine shifted a quarter turn") {
        REQUIRE( cos8(0) == 256 );
        REQUIRE( cos8(64) == 0 );
        REQUIRE( cos8(128) == -256 );
        REQUIRE( cos8(192) == 0 );
        for (int i = 0; i < 256; ++i) {
            REQUIRE( cos8(static_cast<uint8_t>(i))
                == sin8(static_cast<uint8_t>(i + 64)) );
        }
    }

    SECTION( "the angle wraps") {
        REQUIRE( sin8(static_cast<uint8_t>(256)) == sin8(0) );
        REQUIRE( sin8(static_cast<uint8_t>(300)) == sin8(44) );
    }
}

TEST_CASE( "Original arctan table", "[kernel][trig]" ) {
    SECTION( "axis vectors give the four cardinal directions") {
        REQUIRE( arctan(1, 0) == 64 );
        REQUIRE( arctan(0, 1) == 0 );
        REQUIRE( arctan(-1, 0) == 192 );
        REQUIRE( arctan(0, -1) == 128 );
        REQUIRE( arctan(0, 0) == 0 );
    }

    SECTION( "diagonals give the octant boundaries") {
        REQUIRE( arctan(1, 1) == 32 );
        REQUIRE( arctan(1, -1) == 96 );
        REQUIRE( arctan(-1, 1) == 224 );
        REQUIRE( arctan(-1, -1) == 160 );
    }

    SECTION( "the result is always a valid angle") {
        for (int a = -300; a <= 300; a += 7) {
            for (int b = -300; b <= 300; b += 11) {
                int dir = arctan(static_cast<int16_t>(a), static_cast<int16_t>(b));
                REQUIRE( dir >= 0 );
                REQUIRE( dir < 256 );
            }
        }
    }
}
