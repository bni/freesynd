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

#ifndef FS_KERNEL_MODEL_TRIG_H
#define FS_KERNEL_MODEL_TRIG_H

#include <cstdint>

namespace fs_knl {
namespace trig {

/*!
 * Original `data_5ab60` sine table: 256 entries of signed 16-bit 8.8 fixed
 * point (256 = 1.0), one full circle over 0..255. This is the table the
 * original movement primitives (`move_worlds`, `goto_angle`, `goto_point`)
 * and the deep routines use, so trajectories become bit-identical.
 * \param angle Angle 0..255 (wraps).
 * \return The signed 8.8 sine, in [-256, 256].
 */
int16_t sin8(uint8_t angle);

/*!
 * Original `data_5ad60` cosine: the same table shifted a quarter turn.
 * \param angle Angle 0..255 (wraps).
 * \return The signed 8.8 cosine, in [-256, 256].
 */
inline int16_t cos8(uint8_t angle) {
    return sin8(static_cast<uint8_t>(angle + 64));
}

/*!
 * Original `arctan` (0x4fad9): the direction 0..255 of the vector (a, b),
 * computed from the `data_5a95e` arctangent table with the original's integer
 * arithmetic. 0 means +b (south), 64 means +a (east), 128 means -b (north),
 * 192 means -a (west).
 * \param a Signed x delta.
 * \param b Signed y delta.
 * \return The direction 0..255, or 0 for the null vector.
 */
int arctan(int16_t a, int16_t b);

}  // namespace trig
}  // namespace fs_knl

#endif  // FS_KERNEL_MODEL_TRIG_H
