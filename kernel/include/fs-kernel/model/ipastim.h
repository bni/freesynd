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
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *   You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 */

#ifndef FreeSynd_ipastim_h
#define FreeSynd_ipastim_h

#include <cstdint>

/*!
 * Stores the raw 0..255 amount/dependency/effect levels of one IPA bar
 * (Intelligence, Perception or Adrenaline).
 *
 * The original stores these as three bytes in the person struct (amount
 * `+0x47`, dependency `+0x48`, effect `+0x49` for Adrenaline) and evolves them
 * once per tick in `adjust_bar` (`re/docs/03-constants.md` §7). The UI
 * percentages are derived from the raw bytes so the on-screen bar matches the
 * original.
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

    IPAStim(IPAType ipa_type, uint8_t amount = 128, uint8_t dependency = 128);

    IPAType type()   const { return ipa_type_; }

    //! On-screen amount, as a percentage (0..100)
    uint8_t amount()     const { return toPercent(amount_); }
    //! On-screen dependency, as a percentage (0..100)
    uint8_t dependency() const { return toPercent(dependency_); }
    //! On-screen effect, as a percentage (0..100)
    uint8_t effect()     const { return toPercent(effect_); }

    //! The original raw amount level (person[0x47]/[0x4b]/[0x4f])
    uint8_t amount256()     const { return amount_; }
    //! The original raw dependency level (person[0x48]/[0x4c]/[0x50])
    uint8_t dependency256() const { return dependency_; }
    //! The original raw effect level (person[0x49]/[0x4d]/[0x51])
    uint8_t effect256()     const { return effect_; }

    //! Sets the amount from a percentage (as the player's drug slider does)
    void setAmount(uint8_t percentage) { effect_ = toRaw(percentage); }

    /*!
     * @brief Returns the signed strength with which this IPA level acts on its
     * capabilities, from the raw effect and dependency gap.
     * @return (effect256 - dependency256) / 255, from -1 to +1
     */
    float intensity() const {
        return static_cast<float>(effect_ - dependency_) / 255.0f;
    }

    /*!
     * @brief Sets the raw levels from the values read in the level files.
     */
    void setLevels256(int amount, int dependency, int effect) {
        amount_ = clampByte(amount);
        dependency_ = clampByte(dependency);
        effect_ = clampByte(effect);
    }

    /*!
     * @brief One tick of the original `adjust_bar` (0x2f990), without the
     * equip-screen hold flag (`person[0x4a]`), which the port does not model.
     *
     * The bar rate depends on the linked mod version: the dependency moves every
     * 20/28/40/128 ticks and the amount every 4/8/16/40 ticks for V0/V1/V2/V3.
     * @param counter The ped's shared `person[0x53]` tick counter
     * @param modVersion The linked mod version (0 = none, 1..3 = V1..V3)
     */
    void adjustBar(uint8_t counter, uint8_t modVersion);

private:
    static uint8_t clampByte(int v) {
        return v < 0 ? 0 : (v > 255 ? 255 : static_cast<uint8_t>(v));
    }
    static uint8_t toPercent(uint8_t raw) {
        return static_cast<uint8_t>((static_cast<int>(raw) * 100) / 255);
    }
    static uint8_t toRaw(uint8_t percentage) {
        return static_cast<uint8_t>((static_cast<int>(percentage) * 255) / 100);
    }

private:
    //! Used to select colors when rendering / to pick the linked mod
    IPAType ipa_type_;

    //! Raw amount level, 0..255 (50% is 128)
    uint8_t amount_;
    //! Raw dependency level, 0..255
    uint8_t dependency_;
    //! Raw effect level, 0..255
    uint8_t effect_;
};

#endif
