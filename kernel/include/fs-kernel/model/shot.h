/*
 *  Revolt - a remaster of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2005  Stuart Binge  <skbinge@gmail.com>
 *   Copyright (C) 2005  Joost Peters  <joostp@users.sourceforge.net>
 *   Copyright (C) 2006  Trent Waddington <qg@biodome.org>
 *   Copyright (C) 2006  Tarjei Knapstad <tarjei.knapstad@gmail.com>
 *   Copyright (C) 2010  Bohdan Stelmakh <chamel@users.sourceforge.net> 
 *   Copyright (C) 2013, 2025  Benoit Blancard <benblan@users.sourceforge.net>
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

#ifndef MODEL_SHOT_H_
#define MODEL_SHOT_H_

#include <vector>
#include <list>

#include "fs-kernel/model/sfxobject.h"

namespace fs_knl {

class Mission;
class WeaponInstance;
class PedInstance;

/*!
 * Rotates targetLocW around originLocW by a random angle bounded by
 * angleDegrees (applied independently on each axis). Used to simulate
 * imprecision, either from a weapon's inherent spread (multiple impacts)
 * or from a ped's shooting accuracy. Returns targetLocW unchanged when
 * angleDegrees is 0 or originLocW == targetLocW. The returned point is
 * not clamped to the map bounds.
 * \param originLocW Where the deviation is computed from (eg. the shooter)
 * \param targetLocW The point to deviate
 * \param angleDegrees Maximum deviation angle, in degrees
 * \return The deviated point
 */
WorldPoint computeAngularDeviation(const WorldPoint &originLocW,
    const WorldPoint &targetLocW, double angleDegrees);

/*!
 * Applies the original ped shooting deviation. `move_weapons` (0x3a970) makes
 * every weapon handler offset the effect heading by
 * `random(dev) - dev/2` in the 0..255 angle domain, where
 * `dev = 15 - get_person_perception(p, 15)` (an absolute deviation, not a
 * fraction of an angle) and the offset is horizontal only (the vertical
 * heading `person[0x1b]` is left unchanged).
 * \param originLocW Where the shot comes from (the shooter)
 * \param targetLocW The aimed point to deviate
 * \param deviation The absolute deviation `15 - perception`, 0..15
 * \return The deviated point, unchanged when `deviation <= 0`
 */
WorldPoint computeHeadingDeviation(const WorldPoint &originLocW,
    const WorldPoint &targetLocW, int deviation);

/*!
 * A shot is the result of the action of a weapon.
 * It's the shot that inflicts damage.
 */
class Shot {
 public:
    explicit Shot(const DamageToInflict &dmg) {
        dmg_ = dmg;
    }
    virtual ~Shot() {}

    virtual void inflictDamage(Mission *pMission) = 0;

    DamageToInflict & getAttributes() { return dmg_; }
 protected:
    //! The damage that will be inflicted by this shot
    DamageToInflict dmg_;
};

/*!
 * This class represents a shot where the impacts are immediatly
 * made. Weapons who use this type of shot are pistol, minigun, Shotgun,
 * uzi, laser, long range.
 */
class InstantImpactShot : public Shot {
 public:
    explicit InstantImpactShot(
        const DamageToInflict &dmg) : Shot(dmg) {}

    void inflictDamage(Mission *pMission) override;
 private:
    //! Spread the impact on the ground
    void diffuseImpact(Mission *m, const WorldPoint &originLocW,
                       WorldPoint *pImpactPosW);

    //!
    void createImpactAnimation(Mission *pMission,
                               ShootableMapObject * pTargetHit,
                               const WorldPoint impactPosW);
};

/*!
 * This class represents an explosion caused by a time bomb, an agent's
 * suicide or a car explosion.
 */
class Explosion : public Shot {
 public:
    //! Creates an explosion at the location of owner
    static void createExplosion(Mission *pMission, ShootableMapObject *pOwner,
                                double range, int dmgValue = 16);
    //! Creates an explosion at the given location
    static void createExplosion(Mission *pMission, ShootableMapObject *pOwner,
                                const WorldPoint &location, double range,
                                int dmgValue);

    explicit Explosion(const DamageToInflict &dmg);

    void inflictDamage(Mission *pMission) override;
 private:
    void generateFlameWaves(Mission *pMission, WorldPoint *pOrigin, double dmg_rng);
    //!
    void getAllShootablesWithinRange(
        Mission *pMission,
        const WorldPoint &originLocW,
        std::vector<ShootableMapObject *> &objInRangeLst);

 private:
    /*! Type of animation for the explosion.*/
    SFXObject::SfxType rngDmgAnim_;
};

/*!
 * Base class of shots whose path is drawn.
 */
class ProjectileShot: public Shot {
 public:
    //! Constructor
    explicit ProjectileShot(const DamageToInflict &dmg);

    //! Animate the shot
    virtual bool animate(uint32_t elapsed, Mission *m);

    //! Returns true if shot can be destroyed
    bool isLifeOver() { return lifeOver_; }

 protected:
    //! Update projectile position
    virtual bool moveProjectile(uint32_t elapsed, Mission *pMission);
    virtual void drawTrace(Mission *pMission) = 0;
 protected:
    /*! This tells if the shot object shot be destroyed.*/
    bool lifeOver_;
    bool startMove_;
    /*! Projectile speed.*/
    double speed_;

    /*! Current position of projectile.*/
    WorldPoint curPosW_;
    /*! Position of the target.*/
    WorldPoint targetLocW_;

    /*! Projectile position incrementation on X axis.*/
    double incX_;
    /*! Projectile position incrementation on Y axis.*/
    double incY_;
    /*! Projectile position incrementation on Z axis.*/
    double incZ_;

    /*! Maximum distance the projectile can go.*/
    double distanceMax_;
    /*! Updated distance from origin to current projectile's position.*/
    double currentDistance_;
    /*! flag to know if we can draw the impact of the shot.*/
    bool drawImpact_;
    /*! Not null if the projectile has to touch smth destroyable.*/
    ShootableMapObject * pShootableHit_;
};

/*!
 * Shot made by Gauss Gun.
 * The Gauss Gun shoots a projectile that flies until it hist its target
 * then it explodes burning everything around.
 * When flying, the projectile leaves a trace of smoke behind it.
 */
class GaussGunShot: public ProjectileShot {
 public:
    //! Constructor
    explicit GaussGunShot(const DamageToInflict &dmg);
    //! Destructor
    ~GaussGunShot() {}

    void inflictDamage(Mission *pMission) override;
 protected:
    //! Update projectile position
    void drawTrace(Mission *pMission) override;
 protected:
    /*! Position of the last trace animation.*/
    double lastAnimDist_;
};

/*!
 * Shot made with the flame thrower.
 */
class FlamerShot: public ProjectileShot {
 public:
    //! Constructor
    explicit FlamerShot(Mission *pMission, const DamageToInflict &dmg);

    void inflictDamage(Mission *pMission) override;

 protected:
    void drawTrace(Mission *pMission) override;
 protected:
    //! The flame that represents the shot
    SFXObject *pFlame_;
};

}

#endif  // MODEL_SHOT_H_
