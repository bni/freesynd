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

#include "fs-kernel/model/vehicle.h"

#include <stdio.h>
#include <string.h>
#include <assert.h>
#include <queue>

#include "fs-utils/log/log.h"
#include "fs-engine/gfx/animationmanager.h"
#include "fs-kernel/model/mission.h"
#include "fs-kernel/model/movement.h"
#include "fs-kernel/model/shot.h"
#include "fs-kernel/mgr/missionmanager.h"

namespace fs_knl {

const uint8_t Vehicle::kVehicleTypeLargeArmored = 0x01;
const uint8_t Vehicle::kVehicleTypeLargeArmoredDamaged = 0x04;
const uint8_t Vehicle::kVehicleTypeTrainHead = 0x05;
const uint8_t Vehicle::kVehicleTypeTrainBody = 0x09;
const uint8_t Vehicle::kVehicleTypeRegularCar = 0x0D;
const uint8_t Vehicle::kVehicleTypeFireFighter = 0x11;
const uint8_t Vehicle::kVehicleTypeSmallArmored = 0x1C;
const uint8_t Vehicle::kVehicleTypePolice = 0x24;
const uint8_t Vehicle::kVehicleTypeMedics = 0x28;

void Vehicle::draw(const Point2D &screenPos)
{
    Point2D posWithOffs = screenPos;
    posWithOffs.y += fs_eng::Tile::kTileHeight / 3;
    posWithOffs = addOffs(posWithOffs);

    // ensure on map; skip objects hidden behind the side panel (x<90, y<kScreenHeight)
    // but allow drawing in the area below the panel that becomes visible at larger game heights
    if (posWithOffs.y < -20)
        return;
    if (posWithOffs.x < 90 && posWithOffs.y < fs_eng::kScreenHeight)
        return;

    //offset anim depends on direction
    // for regular animation there is an empty animation between
    // each animation so we skip one out of 2
    uint16_t offsetAnim = getDiscreteDirection(4);
    if (animationPlayer_->isCurrentAnimation(regularAnimation_)) {
        offsetAnim *= 2;
    }
    animationPlayer_->draw(posWithOffs, offsetAnim);
}

void Vehicle::doUpdateState(uint32_t elapsed) {
    if (health_ > 0) {
        doMove(elapsed);
    }
}

/**
 * Adds given ped to the list of passengers.
 * \param pPed PedInstance*
 * \return void
 *
 */
void Vehicle::addPassenger(PedInstance *pPed) {
    if(!containsPed(pPed)) {
        passengers_.push_back(pPed);
        pPed->putInVehicle(this);
    }
}

/*!
 * Removes given passenger from vehicle.
 * \param pPed Ped to remove
 */
void Vehicle::dropPassenger(PedInstance *pPed) {
    for (auto it = passengers_.begin();
        it != passengers_.end(); ++it)
        {
            if ((*it)->id() == pPed->id()) {
                pPed->leaveVehicle();
                passengers_.erase(it);
                return;
            }
        }
}

/*!
 * Returns true if at least one of our agent is inside the vehicle.
 */
bool Vehicle::containsOurAgents() {
    for (auto it = passengers_.begin();
        it != passengers_.end(); ++it)
    {
        if ((*it)->isOurAgent()) {
            return true;
        }
    }
    return false;
}

/*!
 * Initialize the animations to use for this vehicle
 * @param baseSpriteAnimationId the base animation id to use
 */
void Vehicle::setAnimations(uint16_t baseSpriteAnimationId) {
    regularAnimation_ = animationPlayer_->addAnimation(baseSpriteAnimationId);

    burningAnimation_ = 
        animationPlayer_->addAnimation(baseSpriteAnimationId + 8,
                                       fs_eng::kAnimationModeLoop, 8, 10000);

    burntAnimation_ = animationPlayer_->addAnimation(baseSpriteAnimationId + 12);
}

void Vehicle::handleAnimationEnded() {
    if (animationPlayer_->isCurrentAnimation(burningAnimation_)) {
        // At the end of burning animation, there is the burnt animation
        animationPlayer_->play(burntAnimation_);
    }
}

GenericCar::GenericCar(uint16_t anId, uint8_t aType, Map *pMap, int maxSpeed):
    Vehicle(anId, aType, pMap, maxSpeed) {
    pDriver_ = nullptr;
    lastTileX_ = -1;
    lastTileY_ = -1;
    unblockPath();
}

/*!
 * Sets the destination the car drives to. The faithful car movement
 * (`person_goto_in_vehicle` 0x37110) only needs the destination point: the
 * route is followed locally by `drive_down_road` (0x36a50), there is no
 * precomputed path. `person[0x54]` (the per-tick step) starts at 0 and is
 * accelerated by `drive_down_road`.
 */
bool GenericCar::initMovementToDestination([[maybe_unused]] Mission *pMission,
        const TilePoint &destinationPt) {
    clearDestination();

    if (!isDrawable() || isDead()) {
        LOG(Log::k_FLG_GAME, "GenericCar", "initMovementToDestination", ("Car is invisible or dead"))
        return false;
    }

    dest_path_.push_back(destinationPt);
    lastTileX_ = -1;
    lastTileY_ = -1;
    stop();
    return true;
}

/*!
 * Drives the car toward its destination, porting the car branch of
 * `person_goto_in_vehicle` (0x37110).
 *
 * The car's `speed_` is the original `person[0x54]` per-tick step:
 *   1. `drive_down_road` (0x36a50) runs a 6-tile look-ahead that stops for
 *      cars/persons and adjusts the step (accelerate / decelerate);
 *   2. the axis perpendicular to the heading is eased toward the lane centre
 *      (`center_block` 0x36900);
 *   3. on entering a new tile the direction is re-selected with
 *      `vehicle_which_way` (0x36ec0);
 *   4. on the destination tile over a non-empty column the car arrives;
 *   5. otherwise the car advances one step along its heading (`goto_angle`).
 * \param elapsed Unused: the original moves a fixed step per simulation tick.
 */
bool GenericCar::doMove([[maybe_unused]] uint32_t elapsed) {
    if (dest_path_.empty()) {
        stop();
        return false;
    }

    // A door/static blocks the car (the port's `hold_on_`): wait until it calls
    // `unblockPath()` (a large door does when a vehicle is on its tile).
    if (hold_on_.pathBlocker != nullptr) {
        if (hold_on_.terminatePath) {
            clearDestination();
        }
        stop();
        return false;
    }

    Mission *pMission = MissionManager::singletonPtr() != nullptr
        ? MissionManager::singleton().mission() : nullptr;
    const TilePoint &destPt = dest_path_.front();
    const WorldPoint dest(destPt);

    int step = speed();
    const int maxStep = maxSpeed();

    uint8_t dir = static_cast<uint8_t>(dir_);
    const bool invulnerable = pDriver_ != nullptr
        && pDriver_->type() == PedInstance::kPedTypeAgent;

    // 1. Look-ahead road simulation (collision + turn detection, step adjust).
    WorldPoint lookahead(pos_);
    movement::driveDownRoad(pMission, this, dir, invulnerable, 6,
        dest.x, dest.y, step, maxStep, lookahead);

    // 2. Ease the car toward the lane centre on the axis across its heading.
    WorldPoint cursor(pos_);
    switch (dir) {
        case 0x00: cursor.x = movement::centerBlock(cursor.x, 0xc0); break;
        case 0x80: cursor.x = movement::centerBlock(cursor.x, 0x40); break;
        case 0x40: cursor.y = movement::centerBlock(cursor.y, 0x40); break;
        case 0xc0: cursor.y = movement::centerBlock(cursor.y, 0xc0); break;
        default: break;
    }

    // 3. Re-select the direction when the car enters a new tile.
    if ((cursor.x >> 8) != (lastTileX_ >> 8)
            || (cursor.y >> 8) != (lastTileY_ >> 8)) {
        dir = movement::vehicleWhichWay(pMission, cursor.x, cursor.y, cursor.z,
            dest.x, dest.y, dir);
        lastTileX_ = cursor.x;
        lastTileY_ = cursor.y;
    }

    // 4. Arrival on the destination tile, over a non-empty column.
    if ((cursor.x >> 8) == (dest.x >> 8)
            && (cursor.y >> 8) == (dest.y >> 8)
            && movement::tileTypeAt(pMission, cursor.x, cursor.y,
                   cursor.z - 1) != 0) {
        movement::wrapMapWhoPosition(cursor.x, cursor.y);
        setPosition(cursor);
        dir_ = dir;
        clearDestination();
        stop();
        return true;
    }

    // 5. Advance one step along the heading and commit the position.
    if (step > 0) {
        movement::gotoAngle(cursor, step, dir);
    }
    movement::wrapMapWhoPosition(cursor.x, cursor.y);
    setPosition(cursor);
    dir_ = dir;
    setSpeed(step);

    // A vehicle that overlaps a ped runs it over (the original move_objects
    // vehicle/person collision).
    movement::runOverPeds(pMission, this);

    // Passenger positions follow the car.
    for (auto passenger : passengers_) {
        passenger->setPosition(pos_);
    }
    return true;
}

/*!
 * Method called when object is hit by a weapon shot.
 * \param d Damage description
 */
void GenericCar::handleHit(DamageToInflict &d) {
    if (health_ <= 0)
        return;

    // Fixed damage per type: bullets and lasers do not damage a vehicle, fire
    // does little, collisions and explosions are heavy.
    int damage = 0;
    switch (d.dtype) {
        case kDmgTypeBurn:
            damage = 10;
            break;
        case kDmgTypeCollision:
        case kDmgTypeExplosion:
            damage = 300;
            break;
        default:
            damage = 0;
            break;
    }
    decreaseHealth(damage);
    if (health_ == 0) {
        clearDestination();
        switch (d.dtype) {
            case kDmgTypeBullet:
            case kDmgTypeLaser:
            case kDmgTypeBurn:
            case kDmgTypeExplosion:
                animationPlayer_->play(burningAnimation_);
                break;
            default:
                break;
        }
        pDriver_ = nullptr;
        while (!passengers_.empty())
        {
            PedInstance *p = *passengers_.begin();
            dropPassenger(p);
        }

        Explosion::createExplosion(g_missionCtrl.mission(), this, 512.0);
    } else if (pDriver_ != nullptr && !pDriver_->isOurAgent()) {
        // in case the car is drived by someone else than our agents
        // and one of our agent shot the car then
        // the driver is ejected from the car
        // Usually he is alone in the car so don't bother with any passengers
        auto pShooter = dynamic_cast<PedInstance *>(d.d_owner);
        if (pShooter && pShooter->isOurAgent()) {
            PedInstance *pPed = pDriver_;
            dropPassenger(pPed);
            // Remove scripted actions for driving car
            pPed->destroyAllActions(true);
            // Make the ped start walking
            pPed->addToDefaultActions(new WalkToDirectionAction());
        }
    }
}

/*!
 * Adds the given ped to the passenger but if the vehicle
 * has no driver, ped becomes the driver.
 * \param p The ped
 */
void GenericCar::addPassenger(PedInstance *p) {
    Vehicle::addPassenger(p);
    if (pDriver_ == nullptr && !p->isPersuaded()) {
        // Ped becomes the driver
        pDriver_ = p;
    }
}

/*!
 * Overload initial method to manage driver.
 * \param pPed The ped to remove.
 */
void GenericCar::dropPassenger(PedInstance *pPed) {
    Vehicle::dropPassenger(pPed);
    if (pDriver_ == pPed) {
        pDriver_ = nullptr;
        clearDestination();

        // find another driver in the remaining passengers
        for (auto it = passengers_.begin();
            it != passengers_.end(); ++it) {
            // take the first non persuaded
            if (!(*it)->isPersuaded()) {
                pDriver_ = *it;
                break;
            }
        }
    }
}

/**
 * Set this ped as the driver of the vehicle and add him as a passenger
 * if he's not already in the vehicle.
 * \param pPed PedInstance*
 * \param forceDriver bool if true, set the driver even if there is already
 * another driver
 * \return void
 *
 */
void GenericCar::setDriver(PedInstance *pPed, bool forceDriver) {
    if (pPed != nullptr) {
        if (pDriver_ == nullptr || forceDriver) {
            pDriver_ = pPed;
        }

        if (!containsPed(pPed)) {
            Vehicle::addPassenger(pPed);
        }
    }
}

}