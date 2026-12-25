/*
 *  FreeSynd - a remake of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2005  Stuart Binge  <skbinge@gmail.com>
 *   Copyright (C) 2005  Joost Peters  <joostp@users.sourceforge.net>
 *   Copyright (C) 2006  Trent Waddington <qg@biodome.org>
 *   Copyright (C) 2006  Tarjei Knapstad <tarjei.knapstad@gmail.com>
 *   Copyright (C) 2010  Bohdan Stelmakh <chamel@users.sourceforge.net> 
 *   Copyright (C) 2013, 2025-2026  Benoit Blancard <benblan@users.sourceforge.net>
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

#ifndef WEAPON_HOLDER_H
#define WEAPON_HOLDER_H

#include <vector>

#include "fs-kernel/model/weapon.h"

namespace fs_knl {
/*!
 * A weapon holder is an object that can hold weapons.
 * Creation/destruction of weapons holds by the WeaponHolder is
 * not his responsibility.
 */
class WeaponHolder {
public:
    /*! Defines the maximum number of weapons an agent can carry.*/
    static const uint8_t kMaxHoldedWeapons;

    WeaponHolder();
    virtual ~WeaponHolder();

    size_t numWeapons() { return weapons_.size(); }

    WeaponInstance *weapon(size_t n) {
        assert(n < weapons_.size());
        return weapons_[n];
    }

    void addWeapon(WeaponInstance *w);

    //! Removes the weapon from the inventory at the given index.
    WeaponInstance *removeWeaponAtIndex(size_t n);

    //! Removes the given weapon from the inventory.
    void removeWeapon(WeaponInstance *w);

    // Return true if the weapon holder has a weapon of given type
    bool hasWeapon(const Weapon::WeaponType &weaponType);

    //! Selects the weapon at given index in the inventory
    void selectWeapon(size_t n);
    //! Selects the weapon in the inventory
    void selectWeapon(WeaponInstance *pWeaponToSelect);
    //! Deselects a selected weapon if any
    WeaponInstance * deselectWeapon();

    //! Returns the currently used weapon or null if no weapon is used
    WeaponInstance *selectedWeapon() const {
        return selectedWeapon_;
    }
    //! Return true if there is a weapon selected
    bool isAnyWeaponSelected() { return selectedWeapon_ != nullptr; }
    //! Return true if the given weapon is currently selected
    bool isWeaponSelected(WeaponInstance *pWeapon);
    //! Returns the range of the currently selected weapon, or 0 if none is selected
    int selectedWeaponRange() const { return selectedWeapon_ ? selectedWeapon_->range() : 0; }

    //! Select any shooting weapon with ammo
    void selectShootingWeaponWithAmmo();
    /*!
     * @brief Selects the best loaded shooting weapon when no weapon is selected
     * or when the selected weapon is an empty shooting weapon.
     * A selected weapon that does not shoot, such as a Persuadotron, is kept.
     * An empty weapon is kept if no loaded shooting weapon is in the inventory.
     */
    void selectShootingWeaponWithAmmoIfEmptyHanded();
    //! Select a shooting weapon of same type or another type if there is no of first type
    void selectShootingWeaponWithSameTypeFirst(WeaponInstance *pLeaderWeapon);
    void selectMedikitOrShield(Weapon::WeaponType weaponType);

    /*!
     * @brief Selects the best loaded shooting weapon that can reach the given
     * distance, using the original choose_best_weapon weapon preferences
     * (Laser > Minigun > Uzi > Flamer > Shotgun/LongRange > Pistol > Gauss).
     * @param distance The distance to the target
     * @return The selected weapon, or nullptr if no loaded shooting weapon can reach it
     */
    WeaponInstance *selectBestShootingWeaponForDistance(int distance);

    /*!
     * @brief Returns the range of the best shooting weapon held, using the
     * original `choose_best_weapon` (0x3a390) preference, without changing the
     * current selection.
     *
     * The original `person_intel` sensor (func_318fe) uses this weapon's range
     * (not the selected one) as the `v` argument of `get_person_perception`.
     * @return The weapon range in distance units, or 0 if no loaded shooting
     *     weapon is held
     */
    int bestShootingWeaponRange() const;

    void transferWeapons(WeaponHolder &anotherHolder);

    //! Return the weight of the whole inventory
    int getInventoryWeight();
    /*!
     * @brief Original `weapons_in_weight` (0x39fb0): the sum of
     * `weapon_weights[type]` over the held weapons. It is the weight input of
     * `get_person_speed`, distinct from the port's encumbrance `getInventoryWeight`.
     */
    int weaponsInWeight();

protected:
    struct WeaponSelectCriteria {
        
        /*!
         * @brief The criteria used for searching one or more weapons.
         */
        enum CriteriaType {
            //! Search weapon based on a given type
            kCritWeaponType,
            //! Search weapon that has the same type as the current selection
            kCritPlayerSelection,
            //! Search weapon who can shoot and has ammo
            kCritLoadedShoot
        };

        /*!
         * @brief For a criteria, this is the attribute to compare to.
         */
        union CriteriaValue {
            //! weapon index from weapons_ in mission_
            uint32_t indx;
            //! use only this weapon for attack
            WeaponInstance *wi;
            //! use only this type of weapon
            Weapon::WeaponType wpn_type;
            //! use weapon that inflicts this type of damage
            //! MapObject::DamageType
            uint32_t dmg_type;
        } criteria;

        //! Union descriptor
        CriteriaType desc;
        //! Select the final weapon based on the rank attribute
        bool use_ranks;
    };

    /*!
     * Called before a weapon is selected to check if weapon can be selected.
     * \param wi The weapon to select
     */
    virtual bool canSelectWeapon(WeaponInstance *pNewWeapon) { return pNewWeapon->isSelectable();}
    /*!
     * Called when a weapon has been deselected.
     * \param wi The deselected weapon
     */
    virtual void handleWeaponDeselected([[maybe_unused]] WeaponInstance * wi) {}
    /*!
     * Called when a weapon has been selected.
     * \param wi The selected weapon
     * \param previousWeapon The previous selected weapon (can be null if no weapon was selected)
     */
    virtual void handleWeaponSelected([[maybe_unused]] WeaponInstance * wi, [[maybe_unused]] WeaponInstance * previousWeapon) {}
    /*!
     * Called when a weapon has been added to the inventory.
     * \param wi The added weapon
     */
    virtual void handleWeaponAdded([[maybe_unused]] WeaponInstance * wi) {}
    /*!
     * Called when a weapon has been removed from the inventory.
     * \param wi The removed weapon
     */
    virtual void handleWeaponRemoved([[maybe_unused]] WeaponInstance * wi) {}

    //! Selects a weapon based on the given criteria
    bool selectRequiredWeapon(const WeaponSelectCriteria &criteria);
protected:
    /*!
     * The list of weapons carried by the holder.
     */
    std::vector<WeaponInstance *> weapons_;
    /*!
     * The currently selected weapon inside the inventory.
     */
    WeaponInstance * selectedWeapon_;
    /*!
     * On automatic weapon selection, weapon will be selected upon
     * this criteria.
     */
    WeaponSelectCriteria prefered_weapon_;
};
}

#endif
