/*
 *  Revolt - a remaster of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2005  Stuart Binge  <skbinge@gmail.com>
 *   Copyright (C) 2005  Joost Peters  <joostp@users.sourceforge.net>
 *   Copyright (C) 2006  Trent Waddington <qg@biodome.org>
 *   Copyright (C) 2006  Tarjei Knapstad <tarjei.knapstad@gmail.com>
 *   Copyright (C) 2010  Bohdan Stelmakh <chamel@users.sourceforge.net>
 *   Copyright (C) 2016, 2024-2025  Benoit Blancard <benblan@users.sourceforge.net>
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

#include "fs-kernel/model/train.h"

#include "fs-kernel/model/mission.h"
#include "fs-kernel/model/movement.h"
#include "fs-kernel/model/squad.h"
#include "fs-kernel/mgr/missionmanager.h"

namespace fs_knl {

TrainBody::TrainBody(uint16_t anId, uint8_t aType, Map *pMap, int startHp, bool isMoveOnXAxis, int maxSpeed) :
    Vehicle(anId, aType, pMap, maxSpeed) {

    setHealth(startHp);
    setStartHealth(startHp);

    pNextBody_ = nullptr;
    moveOnXaxis_ = isMoveOnXAxis;
}

TrainBody::~TrainBody() {
}

void TrainBody::dropAllPassengers(const Mission &mission, const TilePoint &dropPos) {
    while (!passengers_.empty()) {
        PedInstance *pPed = passengers_.front();
        pPed->leaveVehicle();
        pPed->setPosition(dropPos);
        // when leaving train, passengers walk towards the station
        if (pPed->isOurAgent()) {
            TilePoint movePos(dropPos);
            isMovementOnXAxis() ? movePos.ty += 2 : movePos.tx += 2;
            movePos.tz += 1; // train station are higher than trains
            mission.getSquad()->getPositionInSquadFormation(pPed->id(), &movePos);
            pPed->addActionWalk(movePos, false);
        } else {
            // here are only persuaded ped. So continue following owner
            pPed->setCurrentActionWithSource(Action::kActionDefault);
        }
        passengers_.pop_front();
    }
}

void TrainBody::changeTrainAndPassengersPosition(int distanceX, int distanceY) {
    addOffsetToPosition(distanceX, distanceY);

    if (!passengers_.empty()) {
        for (auto it = passengers_.begin();
            it != passengers_.end(); ++it
        ) {
            (*it)->setPosition(pos_);
        }
    }

    if (pNextBody_ != nullptr) {
        pNextBody_->changeTrainAndPassengersPosition(distanceX, distanceY);
    }
}

TrainHead::TrainHead(uint16_t anId, uint8_t aType, Map *pMap, int startHp, bool isMoveOnXAxis, int maxSpeed) :
    TrainBody(anId, aType, pMap, startHp, isMoveOnXAxis, maxSpeed) {}

TrainHead::~TrainHead() {

}

//! Set the destination to reach. The faithful train movement (see `doMove`)
//! only needs the destination point and starts from a zero per-tick step.
bool TrainHead::initMovementToDestination([[maybe_unused]] Mission *m,
        const TilePoint &destinationPt) {
    clearDestination();

    dest_path_.push_back(destinationPt);
    stop();

    return true;
}

/*!
 * Moves the train toward its destination, porting the train branch of
 * `person_goto_in_vehicle` (0x37110, taken when the vehicle type is 5/6).
 *
 * The train moves on the axis with the larger tile distance; the other axis is
 * eased toward the tile centre 0x80 (`center_block`, 0x36900). The per-tick
 * step (`person[0x54]`) is then adjusted from the remaining tile distance:
 *   0        -> stop
 *   1..2     -> decelerate by 0xc, at least 0xc
 *   3        -> half the maximum step
 *   > 3      -> accelerate by 4 up to the maximum step
 * and the head advances one step along its heading (`goto_angle`).
 * \param elapsed Unused: the original moves a fixed step per simulation tick.
 */
bool TrainHead::doMove([[maybe_unused]] uint32_t elapsed)
{
    if (dest_path_.empty()) {
        stop();
        return false;
    }

    const WorldPoint dest(dest_path_.front());
    const WorldPoint startPos(pos_);
    WorldPoint cursor = startPos;

    const int xdist = std::abs((dest.x >> 8) - (cursor.x >> 8));
    const int ydist = std::abs((dest.y >> 8) - (cursor.y >> 8));

    int dist;
    // The movement heading is kept separate from the loco sprite orientation
    // (`dir_`): the original `person_goto_in_vehicle` (0x37110) stores the
    // heading in `vehicle[0x29]` and never touches the sprite orientation
    // `vehicle[0x1a]`, which comes from the level data. This keeps the two
    // locomotives of a train facing their own way.
    uint8_t moveAngle;
    if (xdist > ydist) {
        // East/west: face the destination on x, centre y on 0x80.
        moveAngle = static_cast<uint8_t>(movement::getAngle(dest.x - cursor.x, 0));
        cursor.y = movement::centerBlock(cursor.y, 0x80);
        dist = xdist;
    } else {
        // North/south: face the destination on y, centre x on 0x80.
        moveAngle = static_cast<uint8_t>(movement::getAngle(0, dest.y - cursor.y));
        cursor.x = movement::centerBlock(cursor.x, 0x80);
        dist = ydist;
    }

    int step = speed();
    const int maxStep = maxSpeed();
    if (dist < 1) {
        step = 0;
    } else if (dist <= 2) {
        step = std::max(step - 0xc, 0xc);
    } else if (dist == 3) {
        step = maxStep / 2;
    } else {
        step = std::min(step + 4, maxStep);
    }

    // Arrival: the original calls new_state_person(); the port ends the
    // movement (DriveTrainAction observes the cleared destination).
    if ((cursor.x >> 8) == (dest.x >> 8)
            && (cursor.y >> 8) == (dest.y >> 8)) {
        clearDestination();
        stop();
        return true;
    }

    if (step > 0) {
        movement::gotoAngle(cursor, step, moveAngle);
    }
    changeTrainAndPassengersPosition(cursor.x - startPos.x,
                                     cursor.y - startPos.y);
    setSpeed(step);

    // A train that overlaps a ped runs it over (each car, original move_objects).
    Mission *pMission = MissionManager::singletonPtr() != nullptr
        ? MissionManager::singleton().mission() : nullptr;
    if (pMission != nullptr) {
        for (TrainBody *pBody = this; pBody != nullptr; pBody = pBody->getNext()) {
            movement::runOverPeds(pMission, pBody);
        }
    }
    return true;
}

void TrainHead::appendTrainBody(TrainBody *pTrainBodyToAdd) {
    TrainBody *pBody = this;
    while (pBody->getNext() != nullptr) {
        pBody = pBody->getNext();
    }
    pBody->setNext(pTrainBodyToAdd);
}

}
