/*
 *  FreeSynd - a remake of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2005  Stuart Binge  <skbinge@gmail.com>
 *   Copyright (C) 2005  Joost Peters  <joostp@users.sourceforge.net>
 *   Copyright (C) 2006  Trent Waddington <qg@biodome.org>
 *   Copyright (C) 2006  Tarjei Knapstad <tarjei.knapstad@gmail.com>
 *   Copyright (C) 2011  Bohdan Stelmakh <chamel@users.sourceforge.net>
 *   Copyright (C) 2011  Joey Parrish  <joey.parrish@gmail.com>
 *   Copyright (C) 2024-2025  Benoit Blancard <benblan@users.sourceforge.net>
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
#ifndef MODOWNER_H
#define MODOWNER_H

#include "fs-kernel/model/capability.h"
#include "fs-kernel/model/mod.h"

namespace fs_knl {

class ModOwner {
public:
    ModOwner() {
        for (int i = 0; i < 6; i++)
            slots_[i] = NULL;
    }
    virtual ~ModOwner() {}
    /*!
    * Returns true if the agent can be equiped with that mod version.
    */
    bool canHaveMod(Mod *pNewMod) {
        if (pNewMod == NULL) {
            return false;
        }

        Mod *pMod = slots_[pNewMod->getType()];
        if (pMod) {
            // Agent has a mod of the same type
            // Returns true if equiped version if less than new version
            return (pMod->getVersion() < pNewMod->getVersion());
        }

        // There is no mod of that type so agent can be equiped
        return true;
    }

    void addMod(Mod *pNewMod) {
        if (pNewMod) {
            slots_[pNewMod->getType()] = pNewMod;
            handleModAdded(pNewMod);
        }
    }

    Mod *slot(int n) {
        assert(n < 6);
        return slots_[n];
    }

    /*!
     * Returns true if the owner is equiped with mod of the
     * given type and at least of given version.
     */
    bool hasMinimumVersionOfMod(Mod::EModType type, Mod::EModVersion version) {
        Mod *pMod = slots_[type];
        return (pMod && pMod->getVersion() >= version);
    }

    void clearSlots() {
        for (int i = 0; i < 6; i++)
            slots_[i] = nullptr;
        handleModsCleared();
    }

    /*!
     * @brief Return true if ped has the right version of mod (Chest) to auto heal
     * @return True if the balance table gives a regeneration period to the Chest (V2+)
     */
    bool hasHealthRegeneration() const {
        return getChestRegenerationPeriod() != capability::kNoRegeneration;
    }

    /*!
     * @brief Returns the factor applied to the base max speed by the Legs mod.
     * @return x1 if owner has no Legs mod
     */
    float getLegsSpeedFactor() const {
        return baselineFor(Mod::MOD_LEGS, capability::kLegsSpeedFactors);
    }

    /*!
     * @brief Returns the shot delay baseline given by the Arms mod.
     * @return The delay in milliseconds before the IPA intensity is applied
     */
    float getArmsShotDelay() const {
        return baselineFor(Mod::MOD_ARMS, capability::kArmsShotDelays);
    }

    /*!
     * @brief Returns the aiming delay baseline given by the Arms mod.
     * @return The delay in milliseconds before the IPA intensity is applied
     */
    float getArmsAimingDelay() const {
        return baselineFor(Mod::MOD_ARMS, capability::kArmsAimingDelays);
    }

    /*!
     * @brief Returns the health regeneration period baseline given by the Chest mod.
     * @return The period in milliseconds, or capability::kNoRegeneration below Chest V2
     */
    float getChestRegenerationPeriod() const {
        return baselineFor(Mod::MOD_CHEST, capability::kChestRegenerationPeriods);
    }

    /*!
     * @brief Returns the accuracy baseline given by the Eyes mod.
     * @return The accuracy before the IPA intensity is applied
     */
    float getEyesAccuracy() const {
        return baselineFor(Mod::MOD_EYES, capability::kEyesAccuracies);
    }

    /*!
     * @brief Returns the perception range baseline given by the Eyes mod.
     * @return The range in distance units before the IPA intensity is applied
     */
    float getEyesPerceptionRange() const {
        return baselineFor(Mod::MOD_EYES, capability::kEyesPerceptionRanges);
    }

    /*!
     * @brief Returns the autonomy tier baseline given by the Brain mod.
     * @return The tier before the IPA intensity is applied
     */
    float getBrainAutonomyTier() const {
        return baselineFor(Mod::MOD_BRAIN, capability::kBrainAutonomyTiers);
    }

    /*!
     * @brief Returns the baseline number of threats tracked given by the Brain mod.
     * @return The number before the IPA intensity is applied
     */
    float getBrainThreatsTracked() const {
        return baselineFor(Mod::MOD_BRAIN, capability::kBrainThreatsTracked);
    }

    /*!
     * @brief Returns the scan interval baseline given by the Brain mod.
     * @return The interval in milliseconds before the IPA intensity is applied
     */
    float getBrainScanInterval() const {
        return baselineFor(Mod::MOD_BRAIN, capability::kBrainScanIntervals);
    }

    /*!
     * @brief Returns the autonomous reaction delay baseline given by the Brain mod.
     * @return The delay in milliseconds before the IPA intensity is applied
     */
    float getBrainAutonomousReactionDelay() const {
        return baselineFor(Mod::MOD_BRAIN, capability::kBrainAutonomousReactionDelays);
    }

    /*!
     * Return a damage reduction multiplier corresponding to the mod Chest.
     * @return x1 (no reduction) if Agent has no mod for chest
     */
    float getDamageResistance() {
        Mod *pMod = slots_[Mod::MOD_CHEST];
        if (pMod) {
            switch(pMod->getVersion()) {
                case Mod::MOD_V1:
                    return 0.9f;
                case Mod::MOD_V2:
                    return 0.75f;
                case Mod::MOD_V3:
                    return 0.6f;
            }
        }
        return 1.0f;
    }

    /*!
     * Returns the chest armour level (0 to 3) from the Chest mod version.
     * @return 0 with no Chest mod, else 1, 2 or 3 for versions V1, V2 and V3.
     */
    int getChestArmourLevel() const {
        Mod *pMod = slots_[Mod::MOD_CHEST];
        if (pMod) {
            switch(pMod->getVersion()) {
                case Mod::MOD_V1:
                    return 1;
                case Mod::MOD_V2:
                    return 2;
                case Mod::MOD_V3:
                    return 3;
            }
        }
        return 0;
    }

    /*!
     * Returns the divisor of the probability that a bullet penetrates the
     * chest armour. A hit removes one health point with probability
     * 1/divisor and is otherwise absorbed by the armour.
     * @return 1 with no Chest mod (always penetrates), else 2, 4 or 6.
     */
    int getBulletArmourDivisor() const {
        static const int kDivisors[4] = {1, 2, 4, 6};
        return kDivisors[getChestArmourLevel()];
    }

    /*!
     * @brief Returns how much longer the boost of every IPA level lasts with the Heart mod.
     * @return x1 if owner has no Heart mod
     */
    float getIPAHoldMultiplier() const {
        return baselineFor(Mod::MOD_HEART, capability::kHeartHoldMultipliers);
    }

    int getMaxWeight() {
        Mod *pMod = slots_[Mod::MOD_ARMS];
        if (pMod) {
            switch(pMod->getVersion()) {
                case Mod::MOD_V1:
                    return 10;
                case Mod::MOD_V2:
                    return 20;
                case Mod::MOD_V3:
                    return 200;
            }
        }
        return 5;
    }

    void transferMods(ModOwner &modOwner) {
        for (int i = 0; i < 6; i++) {
            modOwner.addMod(slots_[i]);
        }
    }

protected:
    //! Called when a mod has been added/upgraded.
    virtual void handleModAdded([[maybe_unused]] Mod *pNewMod) {}
    //! Called when all mods have been removed.
    virtual void handleModsCleared() {}

    Mod *slots_[6];

private:
    /*!
     * @brief Looks up the balance table entry matching the mod equipped in the given slot.
     * @param type The mod slot to read
     * @param table A balance table indexed by capability::modIndex()
     * @return The entry for the equipped version, or the "no mod" entry if the slot is empty
     */
    float baselineFor(Mod::EModType type,
                      const std::array<float, capability::kModTableSize> &table) const {
        return table[capability::modIndex(slots_[type])];
    }
};

};

#endif
