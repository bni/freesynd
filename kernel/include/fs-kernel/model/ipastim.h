/*
 *  FreeSynd - a remake of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2012  Ryan Cocks <ryan@ryancocks.net>
 *   Copyright (C) 2025-2026  Benoit Blancard <benblan@users.sourceforge.net>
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

#ifndef FreeSynd_ipastim_h
#define FreeSynd_ipastim_h

#include "fs-utils/misc/timer.h"

/*!
 * Stores the values for the Intelligence, Perception and
 * Adrenaline bars. Also gives the intensity with which each level
 * acts on the agent's capabilities.
 *
 * Each IPAStim tracks a few values and via the processTicks() method
 * these values will change over time as in the original Syndicate.
 */
class IPAStim
{
public:
    enum IPAType {
        Adrenaline,
        Perception,
        Intelligence
    };

    //! Highest value of an IPA amount, in percent
    static constexpr uint8_t kMaxAmount = 100;

    IPAStim(IPAType ipa_type, uint8_t amount = 50, uint8_t dependency = 50);

    IPAType type()   const { return ipa_type_; }
    uint8_t amount()     const { return amount_; }
    void setAmount(uint8_t percentage) { amount_ = percentage; }
    uint8_t dependency() const { return dependency_; }
    uint8_t effect()    const { return effect_; }

    /*!
     * @brief The original 0..255 amount level (person[0x49]) derived from the
     * stored percentage. Used by the exact `get_person_*` scaling formula.
     */
    uint8_t amount256() const {
        return static_cast<uint8_t>((static_cast<int>(amount_) * 255) / 100);
    }
    //! The original 0..255 dependency level (person[0x48]).
    uint8_t dependency256() const {
        return static_cast<uint8_t>(
            (static_cast<int>(dependency_) * 255) / 100);
    }
    //! The original 0..255 effect level (person[0x49]).
    uint8_t effect256() const {
        return static_cast<uint8_t>((static_cast<int>(effect_) * 255) / 100);
    }

    /*!
     * @brief Returns the signed strength with which this IPA level acts on its capabilities.
     * It depends only on the gap between amount and dependency: +1 brings a capability
     * to its ceiling, 0 leaves it at its baseline and -1 brings it down to its floor.
     * @return (amount - dependency) / 100, from -1 to +1
     */
    float intensity() const {
        return static_cast<float>(amount_ - dependency_) / static_cast<float>(kMaxAmount);
    }

    //! We are using percentages, the original data files are using uint8_t 256 ranges
    void setLevels256(int amount, int dependency, int effect)
    {
        setLevels(
            (uint8_t)((float)amount/256.0*100.0),
            (uint8_t)((float)dependency/256.0*100.0),
            (uint8_t)((float)effect/256.0*100.0)
        );
    }

    /*!
     * @brief Sets the factor applied to the timer periods while the amount is above dependency.
     * Used by the mod linked to this IPA level to make a boost last longer.
     * @param multiplier The hold multiplier (1 means no change)
     */
    void setHoldMultiplier(float multiplier) { holdMultiplier_ = multiplier; }

    void processTicks(uint32_t elapsed);

#ifdef _DEBUG
    const char * getName() const {
        return IPANames[ipa_type_];
    }
#endif

private:
    /*!
     * Note: this method takes percentages as arguments, use
     * setLevels256 to use the values from Syndicate's data files.
     * "effect" may not currently be used.
     */
    void setLevels(uint8_t amount, uint8_t dependency, uint8_t effect = 0);

    /*!
     * @brief Returns the given period, extended by the hold multiplier while amount is above dependency.
     * @param basePeriod The period in milliseconds without hold multiplier
     * @return The period to use in milliseconds
     */
    uint32_t holdPeriod(uint32_t basePeriod) const;

private:
    //! Base period in milliseconds between two moves of the effect level
    static constexpr uint32_t kEffectPeriod = 1000;
    //! Base period in milliseconds between two moves of the dependency level
    static constexpr uint32_t kDependencyPeriod = 4500;

    //! Used to select colors when rendering
    IPAType ipa_type_;

#ifdef _DEBUG
    // Allow pretty debug
    static const char * IPANames[3];
#endif

    /*!
     * This represent the amount of drug injected for the current type.
     * On screen, it is the bright color and is set by the player.
     * It is a percentage - 50% is the neutral mid-point.
     */
    uint8_t amount_;
    /*!
     * This represent the level of consumption and the effect of given amount of drug.
     * It's the darker bar on screen. It grows from the dependency line
     * to meet the currently set 'amount'.
     * Once the two are equal, it disappears and the 'amount' and effect start
     * moving towards the dependency line.
     */
    uint8_t effect_;
    /*!
     * This represent the level of dependency for the current type.
     * It is a percentage - 50% is the neutral mid-point.
     * The higher this level is set, the less time the effect will last.
     */
    uint8_t dependency_;

    //! A timer to control the update of effect level
    fs_utl::Timer effect_timer_;
    //! A timer to control the level of dependency
    fs_utl::Timer dependency_timer_;
    //! Factor applied to the timer periods while amount is above dependency
    float holdMultiplier_;
};

#endif
