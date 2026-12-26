/*
 *  Revolt - a remaster of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2012  Ryan Cocks <ryan@ryancocks.net>
 *   Copyright (C) 2024-2026  Benoit Blancard <benblan@users.sourceforge.net>
 *
 *   This program is free software: you can redistribute it and/or
 *  modify it under the terms of the GNU General Public License as
 *  published by the Free Software Foundation, either version 3 of the
 *  License, or (at your option) any later version.
 *
 *   This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *   You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 */

#include "fs-kernel/model/ipastim.h"

#ifdef _DEBUG
#include <stdio.h>

const char * IPAStim::IPANames[3] = {
    "Adrenaline",
    "Perception",
    "Intelligence"
};
#endif

namespace {
/*!
 * Dependency period, in ticks, for mod versions V0/V1/V2/V3 (adjust_bar).
 */
constexpr uint8_t kDependencyPeriods[4] = {20, 28, 40, 128};
/*!
 * Amount/effect period, in ticks, for mod versions V0/V1/V2/V3 (adjust_bar).
 */
constexpr uint8_t kAmountPeriods[4] = {4, 8, 16, 40};

//! -1, 0 or +1
inline int signum(int v) {
    return (v > 0) - (v < 0);
}

//! Moves `value` one step toward `target`, wrapping at the byte bounds.
inline uint8_t stepToward(uint8_t value, int target) {
    return static_cast<uint8_t>(value + signum(target - value));
}
}  // namespace

IPAStim::IPAStim(IPAType ipa_type, uint8_t amount, uint8_t dependency)
: ipa_type_(ipa_type), amount_(amount), dependency_(dependency), effect_(dependency)
{
    // A fresh level is neutral: the effect starts at the dependency level and
    // the amount then chases it (adjust_bar).
}

void IPAStim::adjustBar(uint8_t counter, uint8_t modVersion) {
    // Original adjust_bar (0x2f990): the effect byte is the primary value (set by
    // commands / the drug slider) and the amount chases it. The dependency follows
    // the effect; in the fully neutral state it drifts back toward 0x80. The
    // equip-screen hold flag (person[0x4a]) branch is not modelled: the port has no
    // equip screen.
    const uint8_t version = modVersion & 0x3;
    const uint8_t dependencyPeriod = kDependencyPeriods[version];
    const uint8_t amountPeriod = kAmountPeriods[version];

    if (dependencyPeriod != 0 && counter % dependencyPeriod == 0) {
        const int base = (effect_ == dependency_ && dependency_ == amount_)
            ? 0x80 : effect_;
        dependency_ = stepToward(dependency_, base);
    }

    if (amountPeriod == 0 || counter % amountPeriod != 0) {
        return;
    }
    if (effect_ != amount_) {
        // The amount catches up with the effect.
        amount_ = stepToward(amount_, effect_);
    } else {
        // Amount and effect are equal: both follow the dependency.
        const int step = signum(static_cast<int>(dependency_) - static_cast<int>(effect_));
        amount_ = static_cast<uint8_t>(amount_ + step);
        effect_ = static_cast<uint8_t>(effect_ + step);
    }
}
