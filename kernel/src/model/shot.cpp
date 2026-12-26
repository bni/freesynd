/*
 *  Revolt - a remaster of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2005  Stuart Binge  <skbinge@gmail.com>
 *   Copyright (C) 2005  Joost Peters  <joostp@users.sourceforge.net>
 *   Copyright (C) 2006  Trent Waddington <qg@biodome.org>
 *   Copyright (C) 2006  Tarjei Knapstad <tarjei.knapstad@gmail.com>
 *   Copyright (C) 2010  Bohdan Stelmakh <chamel@users.sourceforge.net>
 *   Copyright (C) 2013, 2024-2026  Benoit Blancard <benblan@users.sourceforge.net>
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

#include "fs-kernel/model/shot.h"

#include <algorithm>
#include <map>

#include "fs-utils/misc/random.h"

#include "fs-engine/sound/soundmanager.h"
#include "fs-kernel/model/mission.h"
#include "fs-kernel/model/ped.h"
#include "fs-kernel/model/trig.h"
#include "fs-kernel/model/vehicle.h"

namespace fs_knl {

WorldPoint computeAngularDeviation(const WorldPoint &originLocW,
    const WorldPoint &targetLocW, double angleDegrees) {
    if (angleDegrees <= 0.0)
        return targetLocW;

    double dtx = (double)(targetLocW.x - originLocW.x);
    double dty = (double)(targetLocW.y - originLocW.y);
    double dtz = (double)(targetLocW.z - originLocW.z);
    double dist = sqrt(dtx * dtx + dty * dty + dtz * dtz);
    if (dist == 0.0)
        return targetLocW;

    double angle = angleDegrees / (180.0 / fs_utl::kPI);
    double angx = acos(dtx / dist);
    double angy = acos(dty / dist);
    double angz = acos(dtz / dist);

    double setSign = (fs_utl::Random::nextU(100) < 50) ? -1.0 : 1.0;
    double diffAng = (angle * (double)(fs_utl::Random::nextU(100)) / 200.0) * setSign;
    angx += diffAng;
    angle -= fabs(diffAng);

    setSign = (fs_utl::Random::nextU(100) < 50) ? -1.0 : 1.0;
    diffAng = (angle * (double)(fs_utl::Random::nextU(100)) / 200.0) * setSign;
    angy += diffAng;
    angle -= fabs(diffAng);

    setSign = (fs_utl::Random::nextU(100) < 50) ? -1.0 : 1.0;
    angz += (angle * (double)(fs_utl::Random::nextU(100)) / 200.0) * setSign;

    WorldPoint deviatedLocW;
    deviatedLocW.x = std::max(0, originLocW.x + (int)(cos(angx) * dist));
    deviatedLocW.y = std::max(0, originLocW.y + (int)(cos(angy) * dist));
    deviatedLocW.z = std::max(0, originLocW.z + (int)(cos(angz) * dist));
    return deviatedLocW;
}

WorldPoint computeHeadingDeviation(const WorldPoint &originLocW,
    const WorldPoint &targetLocW, int deviation) {
    if (deviation <= 0)
        return targetLocW;

    // Original move_weapons (0x3a970): `offset = random(dev) - dev / 2` added to
    // the 0..255 heading `person[0x1a]` (horizontal only).
    int offset = static_cast<int>(fs_utl::Random::nextU(
        static_cast<uint32_t>(deviation))) - deviation / 2;
    if (offset == 0)
        return targetLocW;

    int dx = targetLocW.x - originLocW.x;
    int dy = targetLocW.y - originLocW.y;
    // Heading 0 = +y, 64 = +x, so (dx, dy) = step * (sin8, cos8); rotate the
    // horizontal vector by `offset` angle units with the 8.8 fixed-point tables.
    const uint8_t angle = static_cast<uint8_t>(offset);
    const int s = trig::sin8(angle);
    const int c = trig::cos8(angle);
    WorldPoint deviatedLocW = targetLocW;
    deviatedLocW.x = originLocW.x + ((dx * c + dy * s) >> 8);
    deviatedLocW.y = originLocW.y + ((dy * c - dx * s) >> 8);
    return deviatedLocW;
}

void InstantImpactShot::inflictDamage(Mission *pMission) {
    // get how much impacts does the weapon generate
    int nbImpacts = dmg_.pWeapon->getClass()->impactsPerAmmo();

    // If there are many impacts, a target can be hit by several impacts
    // so this map stores number of impacts for a target
    std::map<ShootableMapObject *, int> hitsByObject;
    // The original `create_ammo_effect` creates a single impact effect per shot
    // (its quantity field carries the impact count); one sprite is drawn, not
    // one per projectile.
    WorldPoint impactAnimPosW = dmg_.aimedLocW;
    ShootableMapObject *pImpactAnimHit = NULL;

    for (int i = 0; i < nbImpacts; ++i) {
        WorldPoint impactPosW = dmg_.aimedLocW;

        if (nbImpacts > 1) {
            // When multiple impacts, they're spread
            diffuseImpact(pMission, dmg_.originLocW, &impactPosW);
        }

        // Verify if shot hit something or was blocked by a tile
        Mission::BlockerCriteria crits;
        crits.setBlocker = true;
        crits.maxr = dmg_.pWeapon->range();
        crits.pOrigin = dmg_.d_owner;
        ShootableMapObject *pTargetHit = NULL;
        pMission->checkIfBlockersInShootingLine(dmg_.originLocW, crits, &pTargetHit, &impactPosW);

        if (pTargetHit != NULL) {
            hitsByObject[pTargetHit] = hitsByObject[pTargetHit] + 1;
        }
        if (i == 0) {
            impactAnimPosW = impactPosW;
            pImpactAnimHit = pTargetHit;
        }
    }

    // A single impact sprite per shot.
    createImpactAnimation(pMission, pImpactAnimHit, impactAnimPosW);

    // finally distribute damage
    std::map<ShootableMapObject *, int>::iterator it;
    for (it = hitsByObject.begin(); it != hitsByObject.end(); it++) {
        dmg_.dvalue = (*it).second * dmg_.pWeapon->getClass()->damagePerShot();
        // One hit per projectile: the target model applies the per-projectile
        // rules (e.g. a bullet costs one health point per penetrating projectile).
        dmg_.hitCount = (*it).second;
        (*it).first->handleHit(dmg_);

        if (dmg_.pWeapon->owner()->isOurAgent()) {
            // we don't differentiate hitting a tree and a ped
            pMission->stats()->incrHits();
        }
    }
}

void InstantImpactShot::diffuseImpact(Mission *pMission, const WorldPoint &originLocW, WorldPoint *pImpactPosW) {
    // Original move_weapons (0x3a970): a ped offsets each projectile's heading by
    // the absolute deviation `15 - get_person_perception(p, 15)` in 0..255 angle
    // units (`random(dev) - dev/2`), horizontal only.
    PedInstance *pShooter = dynamic_cast<PedInstance *>(dmg_.d_owner);
    if (pShooter != nullptr) {
        const int deviation = pShooter->getAccuracyDeviation();
        if (deviation <= 0)
            return;
        *pImpactPosW = computeHeadingDeviation(originLocW, *pImpactPosW, deviation);
        // Keep the impact inside the map (the original effect stops at the edge).
        const int max_x = (pMission->mmax_x_ - 1) * 256;
        const int max_y = (pMission->mmax_y_ - 1) * 256;
        const int max_z = (pMission->mmax_z_ - 1) * 128;
        pImpactPosW->x = std::clamp(pImpactPosW->x, 0, max_x);
        pImpactPosW->y = std::clamp(pImpactPosW->y, 0, max_y);
        pImpactPosW->z = std::clamp(pImpactPosW->z, 0, max_z);
        return;
    }

    // No ped accuracy (e.g. a vehicle weapon): fall back to the weapon's own
    // spread, in degrees, as before.
    double angle = dmg_.pWeapon->getClass()->shotAngle();
    if (angle == 0)
        return;

    angle *= (double)(69 + (fs_utl::Random::nextU(32))) / 100.0;
    int cx = originLocW.x;
    int cy = originLocW.y;
    int cz = originLocW.z;

    int tx = pImpactPosW->x;
    int ty = pImpactPosW->y;
    int tz = pImpactPosW->z;
    double dtx = (double)(tx - cx);
    double dty = (double)(ty - cy);
    double dtz = (double)(tz - cz);
    double dist_cur = 0.0;
    dist_cur = sqrt(dtx * dtx + dty * dty + dtz * dtz);
    if (dist_cur == 0.0)
        return;

    angle /= (180.0 / fs_utl::kPI);
    double angx = acos(dtx/dist_cur);
    double angy = acos(dty/dist_cur);
    double angz = acos(dtz/dist_cur);

    double set_sign = 1.0;
    if (fs_utl::Random::nextU(100) < 50)
        set_sign = -1.0;
    double diff_ang = (angle * (double)(fs_utl::Random::nextU(100)) / 200.0) * set_sign;
    angx += diff_ang;
    angle -= fabs(diff_ang);
    int gtx = cx + (int)(cos(angx) * dist_cur);

    set_sign = 1.0;
    if (fs_utl::Random::nextU(100) < 50)
        set_sign = -1.0;
    diff_ang = (angle * (double)(fs_utl::Random::nextU(100)) / 200.0) * set_sign;
    angy += diff_ang;
    angle -= fabs(diff_ang);
    int gty = cy + (int)(cos(angy) * dist_cur);

    set_sign = 1.0;
    if (fs_utl::Random::nextU(100) < 50)
        set_sign = -1.0;
    angz += (angle * (double)(fs_utl::Random::nextU(100)) / 200.0) * set_sign;

    int gtz = cz + (int)(cos(angz) * dist_cur);

    if (gtx < 0) {
        if (cos(angx) == 0.0) {
            gtx = 0;
        } else {
            dist_cur -= fabs((double)gtx / cos(angx));
            gtx = 0;
            gty = cy + (int)(cos(angy) * dist_cur);
            gtz = cz + (int)(cos(angz) * dist_cur);
        }
    }
    if (gty < 0) {
        if (cos(angy) == 0.0) {
            gty = 0;
        } else {
            dist_cur -= fabs((double)gty / cos(angy));
            gty = 0;
            gtx = cx + (int)(cos(angx) * dist_cur);
            gtz = cz + (int)(cos(angz) * dist_cur);
        }
    }
    if (gtz < 0) {
        if (cos(angz) == 0.0) {
            gtz = 0;
        } else {
            dist_cur -= fabs((double)gtz / cos(angz));
            gtz = 0;
            gtx = cx + (int)(cos(angx) * dist_cur);
            gty = cy + (int)(cos(angy) * dist_cur);
        }
    }

    int max_x = (pMission->mmax_x_ - 1) * 256;
    int max_y = (pMission->mmax_y_ - 1) * 256;
    int max_z = (pMission->mmax_z_ - 1) * 128;
    if (gtx > max_x) {
        if (cos(angx) == 0.0) {
            gtx = max_x;
        } else {
            dist_cur -= fabs((double)(gtx - max_x) / cos(angx));
            gtx = max_x;
            gty = cy + (int)(cos(angy) * dist_cur);
            gtz = cz + (int)(cos(angz) * dist_cur);
        }
    }
    if (gty > max_y) {
        if (cos(angy) == 0.0) {
            gty = max_y;
        } else {
            dist_cur -= fabs((double)(gty - max_y) / cos(angy));
            gty = max_y;
            gtx = cx + (int)(cos(angx) * dist_cur);
            gtz = cz + (int)(cos(angz) * dist_cur);
        }
    }
    if (gtz > max_z) {
        if (cos(angx) == 0.0) {
            gtz = max_z;
        } else {
            dist_cur -= fabs((double)(gtz - max_z) / cos(angz));
            gtz = max_z;
            gtx = cx + (int)(cos(angx) * dist_cur);
            gty = cy + (int)(cos(angy) * dist_cur);
        }
    }
    assert(gtx >= 0 && gty >= 0 && gtz >= 0);
    assert(gtx <= max_x && gty <= max_y && gtz <= max_z);

    pImpactPosW->x = gtx;
    pImpactPosW->y = gty;
    pImpactPosW->z = gtz;
}

/*!
 * Creates the impact animation based on the type of target hit.
 * Some weapons can have no animations for an impact.
 */
void InstantImpactShot::createImpactAnimation(Mission *pMission, ShootableMapObject * pTargetHit, const WorldPoint impactPosW) {
    SFXObject::SfxType impactAnimId =
        (pTargetHit != NULL ?
            dmg_.pWeapon->getClass()->impactAnims()->objectHit :
            dmg_.pWeapon->getClass()->impactAnims()->groundHit);

        if (impactAnimId != SFXObject::sfxt_Unknown) {
            auto sfx = std::make_unique<SFXObject>(pMission->map(), impactAnimId);
            sfx->setPosition(impactPosW);
            sfx->correctZ(pMission->map()->maxTz());
            pMission->addSfxObject(std::move(sfx));
        }
}

/*!
 * Convenient method to create explosions.
 * \param pMission Mission data
 * \param pOwner What's at the origin of the explosion
 * \param The range for damage
 * \param The value of the damage
 */
void Explosion::createExplosion(Mission *pMission, ShootableMapObject *pOwner, double range, int dmgValue) {
    WorldPoint location(pOwner->position());

    createExplosion(pMission, pOwner, location, range, dmgValue);
}

void Explosion::createExplosion(Mission *pMission, ShootableMapObject *pOwner, const WorldPoint &location, double range, int dmgValue) {
    DamageToInflict dmg;
    if (pOwner && pOwner->is(MapObject::kNatureWeapon)) {
        // Explosion is coming from a Bomb or a GaussGun
        dmg.pWeapon = dynamic_cast<WeaponInstance *>(pOwner);
    } else {
        // Else it can be car or an agent suicide
        dmg.pWeapon = NULL;
    }

    dmg.d_owner = pOwner;
    dmg.dtype = kDmgTypeExplosion;
    dmg.range = range;
    dmg.dvalue =  dmgValue;
    dmg.originLocW = location;
    dmg.originLocW.z += 8;

    Explosion explosion(dmg);
    explosion.inflictDamage(pMission);
}

Explosion::Explosion(const DamageToInflict &dmg) : Shot(dmg) {
    // GaussGun has a different animation for explosion
    if (dmg_.pWeapon && dmg_.pWeapon->isInstanceOf(Weapon::GaussGun)) {
        rngDmgAnim_ = SFXObject::sfxt_LargeFire;
    } else {
        rngDmgAnim_ = SFXObject::sfxt_ExplosionFire;
    }
};

/*!
 *
 */
void Explosion::inflictDamage(Mission *pMission) {
    std::vector<ShootableMapObject *> objInRangeLst;
    // Get all destructible objects in range
    getAllShootablesWithinRange(pMission, dmg_.originLocW, objInRangeLst);

    bool updateStat = false;
    if (dmg_.pWeapon && dmg_.pWeapon->isInstanceOf(Weapon::GaussGun)) {
        // We only count explosions from Gaussgun in stats
        // Gaussgun should always have a PedInstance as an owner
        if (dmg_.pWeapon->owner()->isOurAgent()) {
            updateStat = true;
        }
    }

    for (std::vector<ShootableMapObject *>::iterator it = objInRangeLst.begin();
        it != objInRangeLst.end(); it++)
    {
        ShootableMapObject *smo = *it;
        // distribute damage
        smo->handleHit(dmg_);
        if (updateStat && smo->is(MapObject::kNaturePed)) {
            // We update stats on when a ped is damaged and we stop
            // at the first ped otherwise hit percentage is > 100% for 1 shot
            pMission->stats()->incrHits();
            updateStat = false;
        }
        // draw a explosion ball above each object that was hit
        auto sfx = std::make_unique<SFXObject>(pMission->map(), SFXObject::sfxt_ExplosionBall);
        sfx->setPosition(smo->position());
        sfx->correctZ(pMission->map()->maxTz());
        pMission->addSfxObject(std::move(sfx));
    }
    // create the ring of fire around the origin of explosion
    generateFlameWaves(pMission, &(dmg_.originLocW), dmg_.range);

    g_SoundMgr.play(fs_eng::EXPLOSION_BIG);
}

/*! Draws animation of impact/explosion
 * \param pMission Mission data
 * \param pOrigin center of explosion
 * \param dmg_rng effective range for drawing
 */
void Explosion::generateFlameWaves(Mission *pMission, WorldPoint *pOrigin, double dmg_rng)
{
    WorldPoint base_pos = *pOrigin;
    pOrigin->z += 4;
    if (pOrigin->z > (pMission->mmax_z_ - 1) * 128)
        pOrigin->z = (pMission->mmax_z_ - 1) * 128;
    // TODO: exclude flames on water, put these flames to the ground,
    // don't draw in air(, stairs problem?)
    double angle_inc = fs_utl::kPI;
    const uint8_t waves = (int)dmg_rng / 144 + 1;

    for (uint8_t i = 0; i < waves; i++) {
        double base_angle = 0.0;
        if (fs_utl::Random::nextU(100) > 74)
            base_angle += angle_inc;

        for (int j = 0; j < (4 << i); j++) {
            double x = (double)(144 * i) * cos(base_angle);
            double y = (double)(144 * i) * sin(base_angle);
            base_angle += angle_inc;
            WorldPoint flamePosW;
            flamePosW.x = base_pos.x + (int)x;
            flamePosW.y = base_pos.y + (int)y;
            flamePosW.z = base_pos.z;

            uint8_t block_mask = pMission->checkBlockedByTile(*pOrigin, &flamePosW, true, dmg_rng);
            if (block_mask != 32) {
                auto sfx = std::make_unique<SFXObject>(pMission->map(),
                                                        rngDmgAnim_, true, 100 * (fs_utl::Random::nextU(16)));
                sfx->setPosition(flamePosW);
                pMission->addSfxObject(std::move(sfx));
            }
        }
        angle_inc /= 2.0;
    }
}

/*!
 * Returns all ShootableMapObject that are alive and in range of
 * weapon who generated this explosion.
 * Every object found is added to the objInRangeVec vector.
 * \param pMission Mission data
 * \param originLocW Origin of explosion
 * \param objInRangeVec Result list
 */
void Explosion::getAllShootablesWithinRange(Mission *pMission,
                                       const WorldPoint &originLocW,
                                       std::vector<ShootableMapObject *> &objInRangeVec) {
    // Look at all peds alive, in range of explosion and not in a vehicle
    for (size_t i = 0; i < pMission->numPeds(); ++i) {
        PedInstance *p = pMission->ped(i);
        if (p->isAlive() && p->isCloseTo(originLocW, dmg_.range) && p->inVehicle() == NULL) {
            WorldPoint pedPosW(p->position());
            if (pMission->checkBlockedByTile(originLocW, &pedPosW, false, dmg_.range) == 1) {
                objInRangeVec.push_back(p);
            }
        }
    }

    for (size_t i = 0; i < pMission->numStatics(); ++i) {
        Static *st = pMission->statics(i);
        if (st->canBlock() && st->isAlive() && st->isCloseTo(originLocW, dmg_.range)) {
            WorldPoint staticPosW(st->position());
            if (pMission->checkBlockedByTile(originLocW, &staticPosW, false, dmg_.range) == 1) {
                objInRangeVec.push_back(st);
            }
        }
    }

    // look at all vehicles
    for (size_t i = 0; i < pMission->numVehicles(); ++i) {
        ShootableMapObject *v = pMission->vehicle(i);
        if (v->isAlive() && v->isCloseTo(originLocW, dmg_.range)) {
            WorldPoint vehiclePosW(v->position());
            if (pMission->checkBlockedByTile(originLocW, &vehiclePosW, false, dmg_.range) == 1) {
                objInRangeVec.push_back(v);
            }
        }
    }

    // look at all bombs on the ground except the weapon that generated the shot
    for (size_t i = 0; i < pMission->numWeaponsOnGround(); ++i) {
        WeaponInstance *w = pMission->weaponOnGround(i);
        if (w->isInstanceOf(Weapon::TimeBomb) && w != dmg_.pWeapon && !w->hasOwner() && w->isAlive()) {
            WorldPoint weaponPosW(w->position());
            if (pMission->checkBlockedByTile(originLocW, &weaponPosW, false, dmg_.range) == 1) {
                objInRangeVec.push_back(w);
            }
        }
    }
}

ProjectileShot::ProjectileShot(const DamageToInflict &dmg) : Shot(dmg) {
    startMove_ = false;
    curPosW_ = dmg.originLocW;
    currentDistance_ = 0;
    lifeOver_ = false;
    drawImpact_ = false;
    pShootableHit_ = NULL;

    speed_ = dmg.pWeapon->getClass()->shotSpeed();
    // distance from origin of shoot to target on each axis
    targetLocW_.x = dmg.aimedLocW.x;
    targetLocW_.y = dmg.aimedLocW.y;
    targetLocW_.z = dmg.aimedLocW.z;

    double diffx = (double)(targetLocW_.x - curPosW_.x);
    double diffy = (double)(targetLocW_.y - curPosW_.y);
    double diffz = (double)(targetLocW_.z - curPosW_.z);

    double distanceToTarget  = sqrt(diffx * diffx + diffy * diffy + diffz * diffz);
    if (distanceToTarget != 0) {
        incX_ = diffx / distanceToTarget;
        incY_ = diffy / distanceToTarget;
        incZ_ = diffz / distanceToTarget;
    }

    distanceMax_ = dmg.pWeapon->getClass()->range();
    if (distanceToTarget < distanceMax_) {
        distanceMax_ = distanceToTarget;
    }
}

bool ProjectileShot::animate(uint32_t elapsed, Mission *pMission) {
    if (!startMove_) {
        // It's the first time the animate method is called since shot
        // was created : start counting
        startMove_ = true;
        return false;
    }

    if (moveProjectile(elapsed, pMission)) {
        inflictDamage(pMission);
    }

    return true;
}

/*!
 * Updates the projectile position and animation of trace.
 * \param elapsed Time elapsed since last frame.
 * \param pMission Mission data
 * \return True if projectile has reached its target or max distance.
 */
bool ProjectileShot::moveProjectile(uint32_t elapsed, Mission *pMission) {
    bool endMove = false;

    // Distance crossed in the elapsed time
    double inc_dist = speed_ * (double)elapsed / 1000;
    if ((currentDistance_ + inc_dist) > distanceMax_) {
        // Projectile reached the maximum distance
        if (currentDistance_ > distanceMax_) {
            currentDistance_ = distanceMax_;
        }
        inc_dist = distanceMax_ - currentDistance_;
        endMove = true;
    }

    // This is the distance after the move
    double nextDist = currentDistance_ + inc_dist;
    WorldPoint nextPosW; // This is the position of projectile after this move
    bool do_recalc = false;

    nextPosW.x = dmg_.originLocW.x + (int)(incX_ * nextDist);
    if (nextPosW.x < 0) {
        nextPosW.x = 0;
        endMove = true;
        do_recalc = true;
    } else if (nextPosW.x > (pMission->mmax_x_ - 1) * 256) {
        nextPosW.x = (pMission->mmax_x_ - 1) * 256;
        endMove = true;
        do_recalc = true;
    }
    if (do_recalc) {
        do_recalc = false;
        if (incX_ != 0) {
            nextDist = (double)(nextPosW.x - dmg_.originLocW.x) / incX_;
        }
    }

    nextPosW.y = dmg_.originLocW.y + (int)(incY_ * nextDist);
    if (nextPosW.y < 0) {
        nextPosW.y = 0;
        endMove = true;
        do_recalc = true;
    } else if (nextPosW.y > (pMission->mmax_y_ - 1) * 256) {
        nextPosW.y = (pMission->mmax_y_ - 1) * 256;
        endMove = true;
        do_recalc = true;
    }
    if (do_recalc) {
        do_recalc = false;
        if (incY_ != 0) {
            nextDist = (double)(nextPosW.y - dmg_.originLocW.y) / incY_;
            nextPosW.x = dmg_.originLocW.x + (int)(incX_ * nextDist);
        }
    }

    nextPosW.z = dmg_.originLocW.z + (int)(incZ_ * nextDist);
    if (nextPosW.z < 0) {
        nextPosW.z = 0;
        endMove = true;
        do_recalc = true;
    } else if (nextPosW.z > (pMission->mmax_z_ - 1) * 128) {
        nextPosW.z = (pMission->mmax_z_ - 1) * 128;
        endMove = true;
        do_recalc = true;
    }
    if (do_recalc) {
        if (incZ_ != 0) {
            nextDist = (double)(nextPosW.z - dmg_.originLocW.z) / incZ_;
            nextPosW.x = dmg_.originLocW.x + (int)(incX_ * nextDist);
            nextPosW.y = dmg_.originLocW.y + (int)(incY_ * nextDist);
        }
    }


    Mission::BlockerCriteria crits;
    crits.setBlocker = true;
    // maxr here is set to maximum that projectile can fly from its
    // current position
    crits.maxr = distanceMax_ - currentDistance_;
    crits.pOrigin = dmg_.d_owner;
    uint8_t block_mask = pMission->checkIfBlockersInShootingLine(curPosW_, crits,
                                                                    &pShootableHit_, &nextPosW);

    if (block_mask == 1) {
        // Projectile has reached initial target
        if (nextPosW.equals(targetLocW_)) {
            // we can stop the move and draw the explosion
            drawImpact_ = true;
            endMove = true;
        }
    } else if (block_mask == 32) {
        // projectile is out of map : do not draw explosion
        // not sure if necessary
        endMove = true;
    } else {
        // projectile has hit something
        drawImpact_ = true;
        endMove = true;
    }

    curPosW_ = nextPosW;
    currentDistance_ = nextDist;
    drawTrace(pMission);

    return endMove;
}

GaussGunShot::GaussGunShot(const DamageToInflict &dmg) : ProjectileShot(dmg) {
    lastAnimDist_ = 0;
}

void GaussGunShot::inflictDamage(Mission *pMission) {
    lifeOver_ = true;

    if (drawImpact_) {
        int dmgRange = dmg_.pWeapon->getClass()->rangeDmg();
        Explosion::createExplosion(pMission, dmg_.pWeapon, curPosW_, dmgRange, dmg_.dvalue);
    }
}

/*!
 * Draws the animation of smoke behind the projectile.
 * \param pMission Mission data
 */
void GaussGunShot::drawTrace(Mission *pMission) {
    // distance between 2 animations
    double anim_d = 64;

    double diffx = (double) (dmg_.originLocW.x - curPosW_.x);
    double diffy = (double) (dmg_.originLocW.y - curPosW_.y);
    double diffz = (double) (dmg_.originLocW.z - curPosW_.z);
    double d = sqrt(diffx * diffx + diffy * diffy
        + diffz * diffz);

    if (d > lastAnimDist_) {
        int diff_dist = (int) ((d - lastAnimDist_) / anim_d);
        if (diff_dist != 0) {
            for (int i = 1; i <= diff_dist; i++) {
                WorldPoint t;
                lastAnimDist_ += anim_d;
                t.x = dmg_.originLocW.x + (int)(lastAnimDist_ * incX_);
                t.y = dmg_.originLocW.y + (int)(lastAnimDist_ * incY_);
                t.z = dmg_.originLocW.z + (int)(lastAnimDist_ * incZ_);

                t.z += 128;
                if (t.z > (pMission->mmax_z_ - 1) * 128)
                    t.z = (pMission->mmax_z_ - 1) * 128;

                auto sfx = std::make_unique<SFXObject>(pMission->map(), 
                                dmg_.pWeapon->getClass()->impactAnims()->trace_anim);
                sfx->setPosition(t);
                pMission->addSfxObject(std::move(sfx));
            }
        }
    }
}

FlamerShot::FlamerShot(Mission *pMission, const DamageToInflict &dmg) :
        ProjectileShot(dmg) {
    // We create a SFXObjet
    auto sfx = std::make_unique<SFXObject>(
        pMission->map(),
        dmg_.pWeapon->getClass()->impactAnims()->trace_anim
    );

    sfx->setPosition(dmg.originLocW);

    // that we keep in memory to update its position
    pFlame_ = sfx.get();

    // Then store it in mission
    pMission->addSfxObject(std::move(sfx));
}

/*!
 * Draws the animation of smoke behind the projectile.
 * \param pMission Mission data
 */
void FlamerShot::drawTrace([[maybe_unused]] Mission *pMission) {

    pFlame_->setPosition(curPosW_);
}

void FlamerShot::inflictDamage(Mission *pMission) {
    lifeOver_ = true;
    // target was hit (or shot reached an end)  so we
    // can get rid of sfxobject
    // it will be destroyed by the GameplayMenu loop
    pFlame_->forceEndofLife();
    pFlame_ = nullptr;
    if (pShootableHit_ != NULL) {
        pShootableHit_->handleHit(dmg_);
        if (dmg_.pWeapon->owner()->isOurAgent()) {
            // we don't differentiate hitting a tree and a ped
            pMission->stats()->incrHits();
        }
    }
}
}
