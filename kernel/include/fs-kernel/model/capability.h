/*
 *  FreeSynd - a remake of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2026  Benoit Blancard <benblan@users.sourceforge.net>
 *
 *   This program is free software: you can redistribute it and/or
 *  modify it under the terms of the GNU General Public License as
 *  published by the Free Software Foundation, either version 3 of the
 *  License, or (at your option) any later version.
 *
 *   This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 *  See the GNU General Public License for more details.
 *
 *   You should have received a copy of the GNU General Public License
 *  along with this program. If not, see <https://www.gnu.org/licenses/>.
 *
 */

#ifndef FreeSynd_capability_h
#define FreeSynd_capability_h

#include <array>
#include <cstddef>
#include <cstdint>

#include "fs-kernel/model/mod.h"

namespace fs_knl {

/*!
 * @brief Capability computation and balance table.
 *
 * A capability is described by a baseline given by the agent's mods, a ceiling
 * shared by every agent and a floor that is the baseline with performance halved.
 * An IPA intensity moves the capability from its baseline toward its ceiling
 * (positive) or its floor (negative).
 *
 * All balance values live here so they are easy to rebalance.
 * Tables indexed by mod use kNoModIndex for an agent without the mod,
 * then one entry per mod version (see modIndex()).
 */
namespace capability {

//! Number of entries in a table indexed by mod: no mod, V1, V2, V3
constexpr std::size_t kModTableSize = 4;
//! Index of the "no mod" entry in a table indexed by mod
constexpr std::size_t kNoModIndex = 0;
// modIndex() relies on mod versions starting at 0 and on exactly three versions
static_assert(Mod::MOD_V1 == 0 && Mod::MOD_V3 + 2 == kModTableSize);

//! Speed baseline for each Legs mod, as a factor of the agent base max speed
constexpr std::array<float, kModTableSize> kLegsSpeedFactors = {1.0f, 1.25f, 1.5f, 1.75f};

//! Baseline delay between two shots in milliseconds for each Arms mod
constexpr std::array<float, kModTableSize> kArmsShotDelays = {200.0f, 175.0f, 150.0f, 125.0f};

//! Baseline aiming delay in milliseconds for each Arms mod
constexpr std::array<float, kModTableSize> kArmsAimingDelays = {2000.0f, 1600.0f, 1200.0f, 800.0f};
//! Fixed aiming delay in milliseconds of guards and other non-agent peds
constexpr int kGuardAimingDelay = 2000;

//! Fixed reaction delay in milliseconds of persuaded peds, whatever their own Reactivity
constexpr int kPersuadedReactionDelay = 200;

/*!
 * Value in kChestRegenerationPeriods meaning the agent does not regenerate.
 * It is not a period: callers must check for it before using the value.
 */
constexpr float kNoRegeneration = 0.0f;
//! Baseline health regeneration period in milliseconds for each Chest mod
constexpr std::array<float, kModTableSize> kChestRegenerationPeriods =
    {kNoRegeneration, kNoRegeneration, 10000.0f, 4000.0f};

//! Baseline accuracy modifier for each Eyes mod
constexpr std::array<float, kModTableSize> kEyesAccuracies = {0.5f, 0.6f, 0.7f, 0.8f};

//! Baseline perception range in distance units for each Eyes mod
constexpr std::array<float, kModTableSize> kEyesPerceptionRanges = {1280.0f, 1536.0f, 1792.0f, 2048.0f};
//! Fixed perception range in distance units of guards and other non-agent peds
constexpr int kGuardPerceptionRange = 1500;

//! Fixed autonomous reaction delay in milliseconds of guards and other non-agent peds
constexpr int kGuardAutonomousReactionDelay = 800;

//! Baseline autonomy tier for each Brain mod
constexpr std::array<float, kModTableSize> kBrainAutonomyTiers = {0.0f, 1.0f, 2.0f, 2.5f};
//! Highest autonomy tier an agent can reach: the computed tier is capped at this value
constexpr float kAutonomyTierCeiling = 3.0f;
//! Autonomy tier of non-agent peds, which never act as player agents do
constexpr int kNonAgentAutonomyTier = 0;

//! Factor by which each Heart mod slows the timers of all IPA levels while boosted
constexpr std::array<float, kModTableSize> kHeartHoldMultipliers = {1.0f, 1.25f, 1.5f, 2.0f};

/*!
 * @brief Returns the index of a mod in a table indexed by mod.
 * @param pMod The mod in the slot, or nullptr when the slot is empty
 * @return kNoModIndex for no mod, else 1 for V1 up to 3 for V3
 */
inline std::size_t modIndex(Mod *pMod) {
    return pMod ? static_cast<std::size_t>(pMod->getVersion()) + 1 : kNoModIndex;
}

} // namespace capability

} // namespace fs_knl

#endif
