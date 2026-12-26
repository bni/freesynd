/*
 *  Revolt - a remaster of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2005  Stuart Binge  <skbinge@gmail.com>
 *   Copyright (C) 2005  Joost Peters  <joostp@users.sourceforge.net>
 *   Copyright (C) 2006  Trent Waddington <qg@biodome.org>
 *   Copyright (C) 2006  Tarjei Knapstad <tarjei.knapstad@gmail.com>
 *   Copyright (C) 2010  Bohdan Stelmakh <chamel@users.sourceforge.net> 
 *   Copyright (C) 2011  Mark <mentor66@users.sourceforge.net>
 *   Copyright (C) 2025  Benoit Blancard <benblan@users.sourceforge.net>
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

#ifndef WEAPON_H
#define WEAPON_H

#include <string>
#include <vector>

#include "fs-kernel/model/static.h"
#include "fs-kernel/model/sfxobject.h"
#include "fs-engine/sound/sound.h"
#include "fs-utils/io/configfile.h"
#include "fs-utils/misc/timer.h"

namespace fs_knl {

class FlamerShot;
class PedInstance;

/*!
 * Weapon class.
 */
class Weapon {
public:
    enum WeaponType {
        Unknown = 0,
        Pistol = 1,
        GaussGun = 2,
        Shotgun = 3,
        Uzi = 4,
        Minigun = 5,
        Laser = 6,
        Flamer = 7,
        LongRange = 8,
        Scanner = 9,
        MediKit = 10,
        TimeBomb = 11,
        AccessCard = 12,
        EnergyShield = 13,
        Persuadatron = 14
    };

    enum WeaponAnimIndex {
        Unarmed_Anim,
        Pistol_Anim,
        Minigun_Anim,
        Flamer_Anim,
        LongRange_Anim,
        EnergyShield_Anim,
        Uzi_Anim,
        Laser_Anim,
        Gauss_Anim,
        Shotgun_Anim
    };

    /*!
     * This structure holds animation ids of impacts for a weapon.
     */
    struct ImpactAnims {
        //! Animation played when impact is on the ground.
        SFXObject::SfxType groundHit;
        //! Animation played when impact is on a living object.
        SFXObject::SfxType objectHit;
        SFXObject::SfxType trace_anim;
        /*! if weapon can do range damage this is used for range definition
         * with animation.*/
        int rd_anim;
    };

    /*!
     * @brief Handling class of a shooting weapon.
     * It is unrelated to the weapon's weight and lengthens the aiming delay of an autonomous shot.
     */
    enum HandlingClass {
        //! The weapon does not shoot
        kHandlingNone,
        //! Pistol, Uzi: aiming factor x1
        kHandlingLight,
        //! Shotgun, flamethrower, long-range rifle: aiming factor x1.5
        kHandlingMedium,
        //! Minigun, laser, Gauss gun: aiming factor x2
        kHandlingHeavy
    };

    Weapon(WeaponType w_type, ConfigFile &conf);

    WeaponType getType() { return type_; }

    const char *getName() { return name_.c_str(); }
    int getSmallIconId() { return small_icon_; }
    int getBigIconId() { return big_icon_; }
    //! Return the id of animation when the weapon is on the ground on a map
    int onGroundAnimationId() { return anim_; }

    int cost() { return cost_; }
    //! Return the maximum ammo that the weapon can hold
    int ammoCapacity() { return ammoCapacity_; }
    int ammoCost() { return ammo_cost_; }
    int range() const { return range_; }
    int damagePerShot() { return dmg_per_shot_; }
    int ammoPerShot() { return ammo_per_shot_; }
    //! Time before a TimeBomb explodes, in milliseconds. Only meaningful for TimeBomb.
    uint32_t explosionDelay() { return explosionDelay_; }
    int reloadTime() { return reloadTime_; }
    int rangeDmg() { return range_dmg_; }
    double shotAngle() { return shot_angle_; }
    double shotAcurracy() { return shot_accuracy_; }
    int shotSpeed() { return shot_speed_; }
    int impactsPerAmmo() { return impactsPerAmmo_; }
    //! Returns the fire rate expressed in time between two shots
    int fireRate() { return fireRate_; }
    int rank() { return rank_; }
    int weight() {return weight_; }
    /*!
     * @brief The original `weapon_weights[type]` used by `weapons_in_weight`
     * (0x39fb0) and `get_person_speed`. Indexed by the raw weapon type; it is
     * unrelated to the port's encumbrance `weight_`.
     */
    int originalWeight() { return kOriginalWeights[type_]; }
    /*!
     * @brief The original `weapons_time_in_use[type]`: the `person[0x46]`
     * lockout set by `weapon_time_in_use` (0x39ff0) when the weapon is used
     * (2 ticks, 3 for the LongRange rifle).
     */
    int timeInUse() { return kTimeInUse[type_]; }
    /*!
     * @brief Return the handling class of the weapon, read from the weapon data.
     * @return kHandlingNone if the weapon does not shoot
     */
    HandlingClass handlingClass() { return handlingClass_; }
    /*!
     * @brief Return the factor applied to the shooter's aiming delay for this weapon.
     * @return 1 for a light weapon, 1.5 for a medium one, 2 for a heavy one
     * and 1 for a weapon that does not shoot
     */
    float aimingFactor();

    fs_eng::InGameSample getSound() { return sample_; }

    int selector() {
        return small_icon_ == 28 ? 1618 : small_icon_ - 14 + 1602;
    }

    WeaponAnimIndex index() { return idx_; }
    DamageType dmgType() { return dmg_type_; }

    bool operator==(Weapon weapon) { return this->type_ == weapon.getType(); }

    bool wasSubmittedToSearch() { return submittedToSearch_; }
    void submitToSearch() { submittedToSearch_ = true; }
    void resetSubmittedToSearch() { submittedToSearch_ = false; }

    bool canShoot() const {
        return (shot_property_ & Weapon::spe_CanShoot) != 0;
    }

    enum ShotPropertyEnum {
        spe_None = 0x0,
        // can target only owner
        spe_Owner = 0x0001,

        spe_PointToPoint = 0x0002,
        spe_PointToManyPoints = 0x0004,

        spe_TargetReachInstant = 0x0008,

        spe_TargetReachNeedTime = 0x0010,
        spe_CreatesProjectile = 0x0010,

        spe_RangeDamageOnReach = 0x0020,
        // ignore accuracy
        spe_ShootsWhileNoTarget = 0x0040,
        spe_UsesAmmo = 0x0080,
        spe_ChangeAttribute = 0x0100,
        spe_SelfDestruction = 0x0200,
        spe_TargetPedOnly = 0x0400,
        spe_CanShoot = 0x0800,
        //! Automatic weapon can shot continuously
        spe_Automatic = 0X1000
    };

    enum WeaponShotPropertyType {
        wspt_None = spe_None,
        wspt_Persuadatron = spe_None,
        wspt_Pistol =
            (spe_PointToPoint | spe_TargetReachInstant | spe_UsesAmmo
            | spe_CanShoot),
        wspt_GaussGun =
            (spe_PointToPoint | spe_TargetReachNeedTime | spe_UsesAmmo
            | spe_RangeDamageOnReach | spe_CanShoot),
        wspt_Shotgun =
            (spe_PointToManyPoints | spe_TargetReachInstant | spe_UsesAmmo
            | spe_CanShoot),
        wspt_Uzi = (spe_PointToPoint | spe_TargetReachInstant
            | spe_UsesAmmo | spe_CanShoot | spe_Automatic),
        wspt_Minigun =
            (spe_PointToManyPoints | spe_TargetReachInstant | spe_UsesAmmo
            | spe_CanShoot | spe_Automatic),
        wspt_Laser =
            (spe_PointToPoint | spe_TargetReachInstant
            | spe_RangeDamageOnReach | spe_UsesAmmo | spe_CanShoot),
        wspt_Flamer =
            (spe_PointToPoint | spe_TargetReachNeedTime | spe_UsesAmmo
            | spe_CanShoot | spe_Automatic),
        wspt_LongRange =
            (spe_PointToPoint | spe_TargetReachInstant | spe_UsesAmmo
            | spe_CanShoot),
        wspt_Scanner = (spe_Owner | spe_ChangeAttribute),
        wspt_MediKit = (spe_Owner | spe_UsesAmmo),
        wspt_TimeBomb = (spe_ShootsWhileNoTarget | spe_TargetReachInstant
            | spe_RangeDamageOnReach | spe_SelfDestruction),
        wspt_AccessCard = (spe_Owner | spe_ChangeAttribute),
        wspt_EnergyShield =
            (spe_Owner | spe_ChangeAttribute | spe_UsesAmmo),
    };

    enum SearchTargetMask {
        stm_AllObjects = MapObject::kNaturePed | MapObject::kNatureVehicle
        | MapObject::kNatureStatic | MapObject::kNatureWeapon
    };

    // (WeaponShotPropertyType)
    unsigned int shotProperty() { return shot_property_; }

    ImpactAnims * impactAnims() { return &impactAnims_; }

    bool usesAmmo() {
        return (shotProperty() & Weapon::spe_UsesAmmo) != 0;
    }
    /*!
     * Return true if weapon is automatic.
     * With automatic weapon, player can keep mouse clicked
     * to shoot continuously.
     */
    bool isAutomatic() {
        return (shotProperty() & Weapon::spe_Automatic) != 0;
    }

    //! Return the cost of reloading the weapon
    int calculateReloadingCost(int remaingAmmo);
protected:
    //! Init weapon from given config file
    void initFromConfig(WeaponType w_type, ConfigFile &conf);
    //! Return the handling class named by the given weapon data value
    static HandlingClass parseHandlingClass(const std::string &value);

protected:
    std::string name_;
    int small_icon_, big_icon_;
    /*! The price of this weapon.*/
    int cost_;
    /*! The price to reload the weapon.*/
    int ammo_cost_;
    /*!
     * Some weapon can have ammo and be reloaded.
     * Weapons that don't use ammo have a zero capacity
     */
    int ammoCapacity_;
    int range_, dmg_per_shot_;
    /*!Rank is used to order shooting weapons by value.*/
    int rank_;
    WeaponType type_;
    DamageType dmg_type_;
    int ammo_per_shot_;
    //! Time before a TimeBomb explodes. Only used by TimeBomb (see WeaponInstance::bombExplosionTimer).
    uint32_t explosionDelay_;
    //! time required to make weapon ready to shoot again
    int reloadTime_;
    /*! True when weapon was found and submit to search manager.*/
    bool submittedToSearch_;
    //WeaponShotPropertyType
    uint32_t shot_property_;
    int range_dmg_;
    //! some weapons have wider shot
    double shot_angle_;
    //! agent accuracy will be applied to this, later to shot_angle_
    double shot_accuracy_;
    //! only projectiles have this set (gauss, flamer)
    int shot_speed_;
    //! When shooting one ammo, how much impacts are caused
    int impactsPerAmmo_;
    //! The weight of a weapon influences the agent's speed
    int weight_;
    //! Original `weapon_weights` table (re/out/tables/weapon_weights.json)
    static const int kOriginalWeights[20];
    //! Original `weapons_time_in_use` table (2 ticks, 3 for LongRange)
    static const int kTimeInUse[20];
    //! Lengthens the aiming delay. Unrelated to the weight
    HandlingClass handlingClass_ = kHandlingNone;
    //! The fire rate expressed by time between two shots. Only for automatic weapons
    int fireRate_;
    //!
    WeaponAnimIndex idx_;
    int anim_;
    //! Set of ids of impacts animation
    ImpactAnims impactAnims_;
    //! Sound of weapon
    fs_eng::InGameSample sample_;
};

/*!
 * Weapon instance class.
 */
class WeaponInstance : public ShootableMapObject {
public:
    //! Creates a instance for the given weapon class
    static WeaponInstance *createInstance(Weapon *pWeaponClass, int remainingAmmo = -1);
    WeaponInstance(Weapon *w, uint16_t id, Map *pMap, int remainingAmmo = -1);

    ~WeaponInstance() {};

    /*!
     * @name Properties
     */
    ///@{
    Weapon *getClass() const { return pWeaponClass_; }

    bool isInstanceOf(Weapon::WeaponType weaponType) { return pWeaponClass_->getType() == weaponType; }
    bool hasSameTypeAs(const WeaponInstance & otherWeapon) { return pWeaponClass_->getType() == otherWeapon.getClass()->getType();}

    /*! Sets the owner of the weapon. */
    void setOwner(PedInstance *pOwner) { pOwner_ = pOwner; }
    /*! Return the owner of the weapon.*/
    PedInstance *owner() { return pOwner_; }
    /*! Return true if the weapon has an owner.*/
    bool hasOwner() { return pOwner_ != NULL; }

    int ammoRemaining() { return ammo_remaining_; }

    const char * name() { return pWeaponClass_->getName(); }
    int range() const { return pWeaponClass_->range(); }
    int ammoCapacity() { return pWeaponClass_->ammoCapacity(); }
    int rank() { return pWeaponClass_->rank(); }
    int getWeight() { return pWeaponClass_->weight(); }
    uint32_t shotProperty() { return pWeaponClass_->shotProperty(); }
    Weapon::WeaponAnimIndex index() { return pWeaponClass_->index(); }

    bool usesAmmo() {
        return (shotProperty() & Weapon::spe_UsesAmmo) != 0;
    }

    bool canShoot() const {
        return pWeaponClass_->canShoot();
    }

    DamageType dmgType() {
        return pWeaponClass_->dmgType();
    }

    //! Return true if weapon can be selected
    bool isSelectable();
    ///@}

    /*!
     * @name Behaviour
     */
    ///@{
    bool needsReloading() {
        return pWeaponClass_->ammoCapacity() > ammo_remaining_;
    }

    void reload() { ammo_remaining_ = pWeaponClass_->ammoCapacity(); }

    /*!
     * @brief Sets the remaining ammo directly.
     * Used by the CP AI, whose original turn loop refills the wielded weapon
     * to a quarter of its magazine (weapon_max_ammo / 4) each turn.
     * @param n The new remaining ammo
     */
    void setAmmoRemaining(int n) { ammo_remaining_ = n; }

    void activate();
    void deactivate();

    void handleHit(DamageToInflict & d) override;

    //! Use weapon
    void fire(Mission *pMission, DamageToInflict &dmg, uint32_t elapsed);

    bool consumeAmmoForEnergyShield(uint32_t elapsed);
    ///@}

    /*!
     * @name Animation
     */
    ///@{
    void draw(const Point2D &screenPos) override;
    
    //! Start the animation when a weapon is dropped by owner
    void playOnGroundAnimation() {
        animationPlayer_->play(onGroundAnim_);
    }
    //! Plays the weapon's sound.
    void playSound();
    ///@}

protected:
    void doUpdateState(uint32_t elapsed) override;
    //void handleAnimationEnded() override;

protected:
    static uint16_t weaponIdCnt;
    Weapon *pWeaponClass_;
    /*! Owner of the weapon.*/
    PedInstance *pOwner_;
    int ammo_remaining_;
    /*! used for timebomb sound effect.*/
    fs_utl::Timer bombSoundTimer;
    /*! Timer used for bomb explosion.*/
    fs_utl::Timer bombExplosionTimer;
    /*! Timer used for rotating flamer direction.*/
    fs_utl::Timer flamerTimer_;
    /*! Timer pacing ammo consumption while an EnergyShield is active (paced by fireRate()). */
    fs_utl::Timer shieldTimer_;
    /*! TimeBomb, Shield are activated on specific events.*/
    bool activated_;

    FlamerShot *pFlamerShot_;
    //! On ground Animation
    uint16_t onGroundAnim_;
};

}

#endif
