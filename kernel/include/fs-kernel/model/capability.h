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

//! Factor by which a floor halves the performance of a baseline
constexpr float kFloorFactor = 2.0f;

//! Speed baseline for each Legs mod, as a factor of the agent base max speed
constexpr std::array<float, kModTableSize> kLegsSpeedFactors = {1.0f, 1.25f, 1.5f, 1.75f};
//! Speed ceiling, as a factor of the agent base max speed
constexpr float kSpeedCeilingFactor = 2.0f;

//! Baseline delay between two shots in milliseconds for each Arms mod
constexpr std::array<float, kModTableSize> kArmsShotDelays = {200.0f, 175.0f, 150.0f, 125.0f};
//! Ceiling of the delay between two shots in milliseconds
constexpr float kShotDelayCeiling = 100.0f;

//! Baseline aiming delay in milliseconds for each Arms mod
constexpr std::array<float, kModTableSize> kArmsAimingDelays = {2000.0f, 1600.0f, 1200.0f, 800.0f};
//! Ceiling of the aiming delay in milliseconds
constexpr float kAimingDelayCeiling = 500.0f;
//! Fixed aiming delay in milliseconds of guards and other non-agent peds
constexpr int kGuardAimingDelay = 2000;

//! Fixed reaction delay in milliseconds of persuaded peds, whatever their own Reactivity
constexpr int kPersuadedReactionDelay = 200;

/*!
 * Value in kChestRegenerationPeriods meaning the agent does not regenerate.
 * It is not a period: callers must check for it before calling compute().
 */
constexpr float kNoRegeneration = 0.0f;
//! Baseline health regeneration period in milliseconds for each Chest mod
constexpr std::array<float, kModTableSize> kChestRegenerationPeriods =
    {kNoRegeneration, kNoRegeneration, 10000.0f, 4000.0f};
//! Ceiling of the health regeneration period in milliseconds
constexpr float kRegenerationPeriodCeiling = 2000.0f;

//! Baseline accuracy modifier for each Eyes mod
constexpr std::array<float, kModTableSize> kEyesAccuracies = {0.5f, 0.6f, 0.7f, 0.8f};
//! Ceiling of the accuracy modifier
constexpr float kAccuracyCeiling = 0.9f;

//! Baseline perception range in distance units for each Eyes mod
constexpr std::array<float, kModTableSize> kEyesPerceptionRanges = {1280.0f, 1536.0f, 1792.0f, 2048.0f};
//! Ceiling of the perception range in distance units
constexpr float kPerceptionRangeCeiling = 2560.0f;
//! Fixed perception range in distance units of guards and other non-agent peds
constexpr int kGuardPerceptionRange = 1500;

//! Baseline number of threats tracked for each Brain mod
constexpr std::array<float, kModTableSize> kBrainThreatsTracked = {1.0f, 2.0f, 3.0f, 4.0f};
//! Ceiling of the number of threats tracked
constexpr float kThreatsTrackedCeiling = 6.0f;
//! Lowest number of threats tracked, whatever the Intelligence
constexpr int kMinThreatsTracked = 1;
//! Fixed number of threats tracked by guards and other non-agent peds
constexpr int kGuardThreatsTracked = 2;

//! Baseline interval between two scans in milliseconds for each Brain mod
constexpr std::array<float, kModTableSize> kBrainScanIntervals = {500.0f, 400.0f, 300.0f, 200.0f};
//! Ceiling of the interval between two scans in milliseconds
constexpr float kScanIntervalCeiling = 100.0f;
//! Fixed interval between two scans in milliseconds of guards and other non-agent peds
constexpr int kGuardScanInterval = 300;

//! Baseline autonomous reaction delay in milliseconds for each Brain mod
constexpr std::array<float, kModTableSize> kBrainAutonomousReactionDelays = {800.0f, 700.0f, 600.0f, 500.0f};
//! Ceiling of the autonomous reaction delay in milliseconds
constexpr float kAutonomousReactionDelayCeiling = 400.0f;
//! Fixed autonomous reaction delay in milliseconds of guards and other non-agent peds
constexpr int kGuardAutonomousReactionDelay = 800;

//! Baseline autonomy tier for each Brain mod
constexpr std::array<float, kModTableSize> kBrainAutonomyTiers = {0.0f, 1.0f, 2.0f, 2.5f};
//! Ceiling the Brain baseline moves toward when computing the autonomy tier, before the cap
constexpr float kAutonomyTierComputationCeiling = 4.0f;
//! Highest autonomy tier an agent can reach: the computed tier is capped at this value
constexpr float kAutonomyTierCeiling = 3.0f;
//! Autonomy tier of non-agent peds, which never act as player agents do
constexpr int kNonAgentAutonomyTier = 0;

//! Factor by which each Heart mod slows the timers of all IPA levels while boosted
constexpr std::array<float, kModTableSize> kHeartHoldMultipliers = {0.50f, 1.25f, 1.5f, 2.0f};

/*!
 * @brief Returns the index of a mod in a table indexed by mod.
 * @param pMod The mod in the slot, or nullptr when the slot is empty
 * @return kNoModIndex for no mod, else 1 for V1 up to 3 for V3
 */
inline std::size_t modIndex(Mod *pMod) {
    return pMod ? static_cast<std::size_t>(pMod->getVersion()) + 1 : kNoModIndex;
}

/*!
 * @brief Returns the floor of a capability for which a larger value is better.
 * @param baseline The baseline of the capability
 * @return The baseline with performance halved
 */
constexpr float floorOfLargerIsBetter(float baseline) {
    return baseline / kFloorFactor;
}

/*!
 * @brief Returns the floor of a capability for which a smaller value is better.
 * @param baseline The baseline of the capability
 * @return The baseline with performance halved
 */
constexpr float floorOfSmallerIsBetter(float baseline) {
    return baseline * kFloorFactor;
}

/*!
 * @brief Computes the value of a capability under an IPA intensity.
 * Works whether a larger or a smaller value is better, as ceiling and
 * floor are given as values.
 * @param baseline The value given by the mods alone
 * @param ceiling The best value, reached at intensity +1
 * @param floor The worst value, reached at intensity -1
 * @param intensity The IPA intensity, from -1 to +1
 * @return The value of the capability
 */
constexpr float compute(float baseline, float ceiling, float floor, float intensity) {
    if (intensity >= 0.0f) {
        return baseline + intensity * (ceiling - baseline);
    }
    return baseline - intensity * (floor - baseline);
}

} // namespace capability

} // namespace fs_knl

#endif
