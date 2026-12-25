/*
 *  FreeSynd - a remake of the classic Bullfrog game "Syndicate".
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

#include "fs-kernel/ia/actions.h"

#include <cmath>

#include "fs-utils/log/log.h"
#include "fs-utils/misc/random.h"
#include "fs-engine/sound/soundmanager.h"
#include "fs-engine/events/event.h"
#include "fs-kernel/model/weapon.h"
#include "fs-kernel/model/movement.h"
#include "fs-kernel/model/trig.h"
#include "fs-kernel/model/ped.h"
#include "fs-kernel/model/vehicle.h"
#include "fs-kernel/model/train.h"
#include "fs-kernel/model/squad.h"
#include "fs-kernel/model/mission.h"
#include "fs-kernel/mgr/missionmanager.h"

namespace fs_knl {
//*************************************
// Constant definition
//*************************************
const int FollowAction::kFollowDistance = 192;
const int WalkBurnHitAction::kTimeToWalkBurning = 1000;
const int FireWeaponAction::kMinAutomaticShootingTime = 500;
const int FireWeaponAction::kMaxAutomaticShootingTime = 2000;
const int AutomaticShootAction::kMinAutonomousBurstTime = 500;
const int AutomaticShootAction::kMaxAutonomousBurstTime = 2000;
const uint8_t ShootAction::kShootActionNotAdded = 0;
const uint8_t ShootAction::kShootActionAutomaticShoot = 1;
const uint8_t ShootAction::kShootActionSingleShoot = 2;

/*!
 * Default constructor.
 * \param aType What type of action.
 * \param origin Who has created this action.
 */
Action::Action(ActionType aType) : timeToWaitTimer_(0) {
    status_ = kActStatusNotStarted;
    type_ = aType;
    source_ = kActionNotScripted;
}

/*!
 * Reset the action.
 */
void Action::reset() {
    status_ = kActStatusNotStarted;
}

/*!
 * Default constructor.
 * \param aType What type of action.
 * \param exclusive Does action allow shooting
 * \param canExecVehicle Is action is allowed while ped is in vehicle
 */
MovementAction::MovementAction(ActionType aType, bool exclusive, bool canExecVehicle, bool blocking) :
Action(aType) {
    pNext_ = NULL;
    pPrevious_ = NULL;
    isExclusive_ = exclusive;
    canExecInVehicle_ = canExecVehicle;
    targetState_ = kPedActionStateStanding;
    warnBehaviour_ = false;
    blocking_ = blocking;
}

/*!
 * Action execution.
 * If action is not started :
 *   - if ped is in a vehicle and action cannot be executed inside, fail
 *   - else call doStart()
 * If action has failed, exit.
 * Else change Ped's state to targetState.
 * Calls doExecute() method.
 * If action is finished (failed or succeeded), quits state.
 * \return True to update screen.
 */
bool MovementAction::execute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) {
    if (status_ == kActStatusNotStarted) {
        // Action is not started so start it
        status_ = kActStatusRunning;
        if (pPed->inVehicle() && !canExecInVehicle()) {
            // Ped is in a vehicle and action cannot be executed in a vehicle
            setFailed();
        } else {
            doStart(pMission, pPed);
        }
        if (status_ == kActStatusFailed) {
            // action failed so nothing changed
            return false;
        } else {
            // action has started correctly -> change state
            pPed->goToState(targetState_);
        }
    }

    bool update = false;
    if (!isFinished()) {
        update = doExecute(elapsed, pMission, pPed);
    }

    if (isFinished()) {
        pPed->leaveState(targetState_);
    }

    return update;
}

/*! \brief
 * Suspend the action if possible. Subclasses must call this method.
 * By default actions are suspendable but they are not suspended if they
 * are not started.
 * \param pPed PedInstance*
 * \return bool True if action has been suspended or if it was not started.
 *
 */
bool MovementAction::suspend(PedInstance *pPed) {
    if (status_ != kActStatusNotStarted) {
        pPed->leaveState(targetState_);
        savedStatus_ = status_;
        status_ = kActStatusSuspended;
    }

    return true;
}

void MovementAction::resume([[maybe_unused]] Mission *pMission, PedInstance *pPed) {
    status_ = savedStatus_;
    pPed->goToState(targetState_);
}

/*!
 * Insert the action between this action and his current next
 * \param pAction MovementAction*
 * \return void
 *
 */
void MovementAction::insertNext(MovementAction *pAction) {
    if (pNext_ != NULL) {
        pAction->link(pNext_);
    }

    this->link(pAction);
}

/*!
 * Insert the action between this action and his current previous.
 * \param pAction MovementAction*
 * \return void
 *
 */
void MovementAction::insertPrevious(MovementAction *pAction) {
    if (pAction != NULL) {
        if (pPrevious_ != NULL) {
            pPrevious_->link(pAction);
        }

        pAction->link(this);
    }
}

void MovementAction::unlinkNext() {
    if (pNext_ != NULL) {
        pNext_->setPrevious(NULL);
        pNext_ = NULL;
    }
}

/*!
 * Remove this action from the chain of actions.
 * Link the previous to the next.
 * \return void
 *
 */
void MovementAction::removeAndJoinChain() {
    MovementAction *pPrev = previous();
    MovementAction *pNext = next();

    // remove link to next
    unlinkNext();
    // remove link to previous
    if (pPrev != NULL) {
        pPrev->unlinkNext();
        // link previous and next
        pPrev->link(pNext);
    }

    pPrevious_ = NULL;
    pNext_ = NULL;
}

WalkAction::WalkAction(const TilePoint &locT) :
    MovementAction(kActTypeWalk) {
    destLocT_ = locT;
    targetState_ = kPedActionStateWalking;
}

/*! \brief
 *
 * \param smo ShootableMapObject*
 * \param speed int
 *
 */
WalkAction::WalkAction(ShootableMapObject *smo) : MovementAction(kActTypeWalk) {
    targetState_ = kPedActionStateWalking;
    setDestination(smo);
}

void WalkAction::setDestination(ShootableMapObject *smo) {
    // Set destination point
    destLocT_ = smo->position();
}

bool WalkAction::suspend(PedInstance *pPed) {
    pPed->stop();
    return MovementAction::suspend(pPed);
}

/*!
 * Resume action by reinitializing the path to destination.
 * @param pMission 
 * @param pPed 
 */
void WalkAction::resume(Mission *pMission, PedInstance *pPed) {
    doStart(pMission, pPed);
    MovementAction::resume(pMission, pPed);
}

void WalkAction::doStart(Mission *pMission, PedInstance *pPed) {
    // Go to given location at given speed
    if (!pPed->initMovementToDestination(pMission, destLocT_)) {
        setFailed();
        return;
    }
}

/*!
 * This method first updates movement for the ped.
 * Then if the ped has no more destination point, it means that
 * he has arrived.
 * Else action continue.
 * \param elapsed Time elapsed since last frame
 * \param pMission Mission data
 * \param pPed The ped executing the action.
 */
bool WalkAction::doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) {
    bool updated = pPed->doMove(elapsed);
    if (!pPed->hasDestination()) {
        // Ped has arrived at destination
        setSucceeded();
    }
    return updated;
}

WalkToDirectionAction::WalkToDirectionAction(const WorldPoint &destLocW) :
MovementAction(kActTypeWalk) {
    maxDistanceToWalk_ = 0;
    destLocW_ = destLocW;
    targetState_ = kPedActionStateWalking;
}

WalkToDirectionAction::WalkToDirectionAction() :
MovementAction(kActTypeWalk) {
    maxDistanceToWalk_ = 0;
    destLocW_.x = -1;
    destLocW_.y = -1;
    destLocW_.z = -1;
    targetState_ = kPedActionStateWalking;
}

bool WalkToDirectionAction::suspend(PedInstance *pPed) {
    pPed->stop();
    return MovementAction::suspend(pPed);
}

void WalkToDirectionAction::doStart([[maybe_unused]] Mission *pMission, PedInstance *pPed) {
    moveDirdesc_.clear();
    moveDirdesc_.bounce = true;
    pPed->setSpeedToMax();
    distWalked_ = 0;
}

/*!
 * Ped moves until he reaches destination.
 * \param elapsed Time elapsed since last frame
 * \param pMission Mission data
 * \param pPed The ped executing the action.
 */
GotoPointAction::GotoPointAction(const TilePoint &dest) :
        MovementAction(kActTypeWalk), dest_(dest) {
    targetState_ = kPedActionStateWalking;
}

void GotoPointAction::doStart([[maybe_unused]] Mission *pMission, PedInstance *pPed) {
    pPed->setSpeedToMax();
}

bool GotoPointAction::doExecute([[maybe_unused]] uint32_t elapsed, Mission *pMission,
        PedInstance *pPed) {
    // Original person_goto: step toward the goal, set the heading; on arrival
    // (goto_point returns -1) the state ends.
    WorldPoint pos(pPed->position());
    WorldPoint dest(dest_);
    int dx = dest.x - pos.x;
    int dy = dest.y - pos.y;
    // The original steps by `get_person_speed` (person[0x54]).
    const int step = pPed->movementStep();
    bool forcePoint1 = pPed->walkProbeUsesPoint1();
    if (movement::getDist(dx, dy) <= step) {
        // person_goto moves the cursor by (dx, dy); person_colide then snaps z
        // and commits the position (move_mapwho).
        int z = pos.z;
        movement::personColide(pMission, pPed, pos.x + dx, pos.y + dy, z);
        pPed->clearDestination();
        setSucceeded();
        return true;
    }

    int heading = movement::getAngle(dx, dy);
    if (!movement::canWalkInDirection(pMission, pos, step,
            static_cast<uint8_t>(heading), forcePoint1)) {
        // Faithful GOTO hug decision (0x307b0; the original passes timer 0x1f4).
        uint8_t newHeading = static_cast<uint8_t>(heading);
        movement::decideOnHugDirection(pMission, pPed, step, 0x1f4, dest, newHeading);
        heading = newHeading;
    }

    WorldPoint cursor = pos;
    movement::gotoAngle(cursor, step, static_cast<uint8_t>(heading));
    pPed->setDirection(heading);
    int z = cursor.z;
    movement::personColide(pMission, pPed, cursor.x, cursor.y, z);
    return true;
}

StandAction::StandAction() : MovementAction(kActTypeWalk) {
    targetState_ = kPedActionStateStanding;
}

bool StandAction::doExecute([[maybe_unused]] uint32_t elapsed,
        [[maybe_unused]] Mission *pMission, [[maybe_unused]] PedInstance *pPed) {
    // fn_S_PERSON_STAND: step 0, idle; reactions are handled by the behaviour.
    return false;
}

WanderAction::WanderAction() : MovementAction(kActTypeWalk) {
    targetState_ = kPedActionStateWalking;
    trainWaitTimer_ = 0;
}

void WanderAction::doStart([[maybe_unused]] Mission *pMission, PedInstance *pPed) {
    pPed->setSpeedToMax();
}

bool WanderAction::doExecute([[maybe_unused]] uint32_t elapsed, Mission *pMission, PedInstance *pPed) {
    // Original fn_S_PERSON_WANDER enters fn_S_PERSON_WAIT_FOR_TRAIN (state
    // 0x29) on a train platform: step 0 while the timer (0x42 = 0x64) runs
    // down, then the ped turns around.
    if (trainWaitTimer_ > 0) {
        --trainWaitTimer_;
        if (trainWaitTimer_ == 0) {
            uint8_t turned = static_cast<uint8_t>(pPed->direction() + 0x80);
            pPed->setDirection(turned);
            return true;
        }
        return false;
    }

    // Original fn_S_PERSON_WANDER: `person[0x54] = 0x10` (a fixed casual
    // walk, not get_person_speed).
    const int step = 0x10;
    WorldPoint pos(pPed->position());
    uint8_t heading = static_cast<uint8_t>(pPed->direction());
    bool forcePoint1 = pPed->walkProbeUsesPoint1();

    if (!movement::canWalkInDirection(pMission, pos, step, heading, forcePoint1)) {
        // Original move_objects collision reaction (func_2c0e0): a pedestrian
        // walking on a road switches to WALK_OFF_ROAD (0x27) when a model is in
        // the way; the port uses the road test as the trigger.
        if (movement::thereIsARoadHere(pMission, pos.x, pos.y, pos.z - 1)) {
            pPed->setNextStatePerson(PedInstance::kPersonStateWalkOffRoad);
            setSucceeded();
            return true;
        }
        // Original: quick_decide_on_hug_direction(person, 0xa) stores the hug
        // state and sets state HUG_RIGHT/HUG_LEFT; the ped then slides in the
        // hug state. Queue the hug and end this wander tick.
        uint8_t newHeading = heading;
        int side = movement::quickDecideOnHugDirection(pMission, pPed, step,
            0xa, pos, newHeading);
        heading = newHeading;
        heading = static_cast<uint8_t>(static_cast<int>(heading)
            + static_cast<int>(fs_utl::Random::nextU(3)) - 1);
        pPed->setDirection(heading);
        insertNext(new HugAction(side == 0x0e ? -0x40 : 0x40, pos));
        setSucceeded();
        return true;
    }

    // Advance the cursor by the step, then person_colide (probe + z snap +
    // move_mapwho).
    WorldPoint cursor = pos;
    movement::gotoAngle(cursor, step, heading);
    int z = cursor.z;
    movement::personColide(pMission, pPed, cursor.x, cursor.y, z);

    // Platform steering: look up the tile under the ped and, on a train
    // platform, face along it and start waiting for a train.
    WorldPoint newPos(pPed->position());
    uint8_t steered = heading;
    if (movement::steerWanderOnPlatform(pMission, newPos, steered)) {
        heading = steered;
        trainWaitTimer_ = 0x64;
    }

    // Original: heading += random(3) - 1.
    heading = static_cast<uint8_t>(static_cast<int>(heading)
        + static_cast<int>(fs_utl::Random::nextU(3)) - 1);
    pPed->setDirection(heading);
    pPed->goToState(kPedActionStateWalking);
    return true;
}

HugAction::HugAction(int offset, const WorldPoint &dest) :
        MovementAction(kActTypeWalk), offset_(offset), dest_(dest) {
    targetState_ = kPedActionStateWalking;
}

bool HugAction::doExecute([[maybe_unused]] uint32_t elapsed, Mission *pMission,
        PedInstance *pPed) {
    // Original HUG_RIGHT (0x32930) / HUG_LEFT (0x32aa0): do_a_hug picks a
    // direction and, when it allows the slide, the ped steps along it.
    const int step = pPed->movementStep();
    if (!movement::doAHug(pMission, pPed, step, offset_, dest_)) {
        setSucceeded();
        return false;
    }
    WorldPoint pos(pPed->position());
    WorldPoint cursor = pos;
    movement::gotoAngle(cursor, step, static_cast<uint8_t>(pPed->direction()));
    int z = cursor.z;
    movement::personColide(pMission, pPed, cursor.x, cursor.y, z);
    return true;
}

WaitToCrossRoadAction::WaitToCrossRoadAction() :
        MovementAction(kActTypeWalk) {
    targetState_ = kPedActionStateStanding;
}

bool WaitToCrossRoadAction::doExecute([[maybe_unused]] uint32_t elapsed,
        Mission *pMission, PedInstance *pPed) {
    // Original fn_S_PERSON_WAIT_TO_CROSS_ROAD (0x33b80): look one step ahead in
    // the current heading (the original adds the raw 8.8 sin/cos to x/y) and
    // leave the state when no car is coming.
    WorldPoint pos(pPed->position());
    uint8_t heading = static_cast<uint8_t>(pPed->direction());
    int x = pos.x + trig::sin8(heading);
    int y = pos.y + trig::cos8(heading);
    if (!movement::checkForOnComingCars(pMission, x, y, pos.z)) {
        setSucceeded();
        return true;
    }
    return false;
}

WalkOffRoadAction::WalkOffRoadAction() :
        MovementAction(kActTypeWalk) {
    targetState_ = kPedActionStateWalking;
}

bool WalkOffRoadAction::doExecute([[maybe_unused]] uint32_t elapsed,
        Mission *pMission, PedInstance *pPed) {
    // Original fn_S_PERSON_WALK_OFF_ROAD (0x33c00). The original steps the
    // global cursor; the port uses the ped position. Step is the fixed 0x20.
    WorldPoint pos(pPed->position());
    const int step = 0x20;
    uint8_t heading = static_cast<uint8_t>(pPed->direction());

    if (!movement::thereIsARoadHere(pMission, pos.x, pos.y, pos.z - 1)) {
        const int ox = pos.x & 0xff;
        const int oy = pos.y & 0xff;
        const int roadDir = static_cast<int>(pPed->roadDirection());
        const bool aligned =
            std::abs(static_cast<int>(heading) - roadDir) <= 0x40;
        // Only the four cardinal headings check the cursor offset; the other
        // headings just keep moving (jump_33d67).
        bool check = false;
        if (heading == 0x00) {
            check = oy >= 0x40;
        } else if (heading == 0x40) {
            check = ox >= 0x40;
        } else if (heading == 0x80) {
            check = oy <= 0xc0;
        } else if (heading == 0xc0) {
            check = ox <= 0xc0;
        }

        if (check) {
            if (!aligned) {
                // Turn around and store the old heading as the road direction
                // (the original sets state 0x26 and person[0x5b]).
                pPed->setRoadDirection(heading);
                heading = static_cast<uint8_t>(heading + 0x80);
            } else {
                // Off the road and aligned: clear the flag and re-dispatch.
                pPed->setNextStatePerson(0);
                setSucceeded();
                return true;
            }
        }
    }

    // Move one step along the heading, then commit with person_colide; on a
    // collision slide along the wall.
    WorldPoint cursor = pos;
    movement::gotoAngle(cursor, step, heading);
    pPed->setDirection(heading);
    int z = cursor.z;
    if (movement::personColide(pMission, pPed, cursor.x, cursor.y, z)) {
        uint8_t newHeading = heading;
        movement::quickDecideOnHugDirection(pMission, cursor, step, heading,
            newHeading, pPed->walkProbeUsesPoint1());
        pPed->setDirection(newHeading);
    }
    return true;
}

RunAwayAction::RunAwayAction() :
        MovementAction(kActTypeWalk) {
    targetState_ = kPedActionStateWalking;
}

bool RunAwayAction::doExecute([[maybe_unused]] uint32_t elapsed,
        Mission *pMission, PedInstance *pPed) {
    // Original fn_S_PERSON_RUNAWAY (0x33660): run away from the linked person
    // (person[0x2a]) at step 0x28; leave the state once far enough.
    PedInstance *pFleer = pPed->targetPerson();
    if (pFleer == nullptr || pFleer->isDead()) {
        pPed->setNextStatePerson(0);
        setSucceeded();
        return true;
    }

    WorldPoint pos(pPed->position());
    WorldPoint other(pFleer->position());
    // Opposite direction from the fleer.
    int heading = (movement::getAngle(other.x - pos.x, other.y - pos.y) + 0x80) & 0xff;
    const int step = 0x28;
    pPed->setDirection(heading);

    WorldPoint cursor = pos;
    movement::gotoAngle(cursor, step, static_cast<uint8_t>(heading));
    int z = cursor.z;
    if (movement::personColide(pMission, pPed, cursor.x, cursor.y, z)) {
        uint8_t newHeading = static_cast<uint8_t>(heading);
        movement::quickDecideOnHugDirection(pMission, cursor, step,
            static_cast<uint8_t>(heading), newHeading, pPed->walkProbeUsesPoint1());
        pPed->setDirection(newHeading);
    }

    const int rdist = movement::getRDist(other.x - cursor.x, other.y - cursor.y);
    if (rdist > pPed->getPersonPerception(0xa00)) {
        pPed->setNextStatePerson(0);
        setSucceeded();
        return true;
    }
    return true;
}

GiveWarningAction::GiveWarningAction() :
        MovementAction(kActTypeUndefined) {
    targetState_ = kPedActionStateStanding;
}

bool GiveWarningAction::doExecute([[maybe_unused]] uint32_t elapsed,
        Mission *pMission, PedInstance *pPed) {
    // Original fn_S_PERSON_GIVE_WARNING (0x33740): face the target, count down
    // person[0x2c]; the warning ends when the target puts its weapon away or
    // the timer runs out.
    PedInstance *pTarget = pPed->targetPerson();
    if (pTarget == nullptr || pPed->stateTimer() == 0
            || !pTarget->isArmed()) {
        // Stay in GIVE_WARNING while the target is still armed.
        return true;
    }
    pPed->setDirectionTowardObject(*pTarget);
    pPed->decrStateTimer();
    return true;
}

GuardAreaAction::GuardAreaAction() :
        MovementAction(kActTypeUndefined) {
    targetState_ = kPedActionStateStanding;
}

bool GuardAreaAction::doExecute([[maybe_unused]] uint32_t elapsed,
        [[maybe_unused]] Mission *pMission, [[maybe_unused]] PedInstance *pPed) {
    // Original fn_S_PERSON_GUARD_AREA (0x33120): stand and scan. The original
    // person_intel pass fills the threats; when one is visible the state moves
    // to FOLLOW_AND_ATTACK. The port keeps the tactical targeting in the
    // behaviour component and only stands here.
    return false;
}

FollowAndAttackAction::FollowAndAttackAction() :
        MovementAction(kActTypeWalk) {
    targetState_ = kPedActionStateWalking;
}

bool FollowAndAttackAction::doExecute([[maybe_unused]] uint32_t elapsed,
        Mission *pMission, PedInstance *pPed) {
    // Original fn_S_PERSON_FOLLOW_AND_ATTACK (0x337b0). The port bridges this to
    // its AimAction/FollowToShootAction/FireWeaponAction chain through the
    // hostile behaviour; this handler only turns toward the linked target.
    PedInstance *pTarget = pPed->targetPerson();
    if (pTarget == nullptr || pTarget->isDead()) {
        pPed->setNextStatePerson(PedInstance::kPersonStateGuardArea);
        setSucceeded();
        return true;
    }
    pPed->setDirectionTowardObject(*pTarget);
    return true;
}

bool WalkToDirectionAction::doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) {
    bool endAction = false;
    int distanceToWalk = 0;
    if (destLocW_.x != -1) {
        int diffx = destLocW_.x - pPed->tileX() * 256 - pPed->offX();
        int diffy = destLocW_.y - pPed->tileY() * 256 - pPed->offY();

        // In this case, distance is the distance between ped and destination location
        distanceToWalk = (int)sqrt((double)(diffx * diffx + diffy * diffy));

        if (distanceToWalk > 0) {
            pPed->moveToDir(pMission,
                            elapsed,
                            moveDirdesc_,
                            -1,
                            destLocW_.x, destLocW_.y,
                            &distanceToWalk);

            if (pPed->tileX() * 256 - pPed->offX() == destLocW_.x
                && pPed->tileY() * 256 - pPed->offY() == destLocW_.y)
                // TODO: add correct z or ignore it?
            {
                endAction = true;
            }
        } else {
            endAction = true;
        }
    } else if (maxDistanceToWalk_ != 0) {
        distanceToWalk = maxDistanceToWalk_ - distWalked_;
        pPed->moveToDir(pMission,
                        elapsed,
                        moveDirdesc_,
                        -1,
                        -1, -1,
                        &distanceToWalk, true);

        distWalked_ += distanceToWalk;
        endAction = distWalked_ >= maxDistanceToWalk_;
    } else {
        // just keep moving
        pPed->moveToDir(pMission,
                        elapsed,
                        moveDirdesc_);
    }

    if (endAction) {
        setSucceeded();
        pPed->clearDestination();
    }

    return true;
}

/*!
 * Constructor.
 * \param range Radius of the trigger zone
 * \param loc Center of the trigger zone
 */
TriggerAction::TriggerAction(int32_t range, const WorldPoint &loc) :
        MovementAction(kActTypeUndefined, false, true) {
    range_ = range;
    centerLoc_ = loc;
}

/*!
 * Check that at least one agent enters the zone.
 * \param elapsed Time elapsed since last frame
 * \param pMission Mission data
 * \param pPed The ped executing the action.
 */
bool TriggerAction::doExecute([[maybe_unused]] uint32_t elapsed, Mission *pMission, [[maybe_unused]] PedInstance *pPed) {
    for (auto it = pMission->getSquad()->alive_begin(); it != pMission->getSquad()->alive_end(); ++it) {
        fs_knl::PedInstance *pAgent = *it;
        if(pAgent->isCloseTo(centerLoc_, range_)) {
            setSucceeded();
            return true;
        }
    }
    return false;
}

/*!
 * This action only sets the ped's state to "Escaped".
 * \param elapsed Time elapsed since last frame
 * \param pMission Mission data
 * \param pPed The ped executing the action.
 */
bool EscapeAction::doExecute([[maybe_unused]] uint32_t elapsed, Mission *pMission, PedInstance *pPed) {
    setSucceeded();
    pMission->escape(pPed);
    return true;
}

/*!
 * Class constructor.
 * \param pTarget The ped to follow.
 */
FollowAction::FollowAction(PedInstance *pTarget) :
MovementAction(kActTypeFollow) {
    pTarget_ = pTarget;
    targetState_ = kPedActionStateWalking;
}

/*!
 * Saves the target current position in the targetLastPos_ field.
 */
void FollowAction::updateLastTargetPos() {
    targetLastPos_ = pTarget_->position();
}

void FollowAction::doStart(Mission *pMission, PedInstance *pPed) {
    updateLastTargetPos();
    // If target is not too close, then initiate movement.
    if (!pPed->isCloseTo(pTarget_, kFollowDistance)) {
        if (!pPed->initMovementToDestination(pMission, targetLastPos_)) {
            setFailed();
        }
    } else {
        // Else, Ped must stay standing. But the method Action::execute() will do a goToState()
        // right after doStart() has been called. So we'll have a walking
        // animation without the ped moving. See doExecute() for more
        targetState_ = kPedActionStateStanding;
    }
}

bool FollowAction::doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) {
    bool updated = false;

    if (pTarget_->isDead()) {
        // target is dead so stop moving and terminate action
        pPed->clearDestination();
        setFailed();
    } else {
        if (pPed->speed() != 0) {
            if (pPed->isCloseTo(pTarget_, kFollowDistance)) {
                // We reached the target so stop moving temporarily
                pPed->clearDestination();
                pPed->leaveState(targetState_);
            } else {
                updated = pPed->doMove(elapsed);
            }
        }

        // target has moved: we use checkCurrPosTileOnly() to give time to ped
        // to walk away else animation is buggy
        if (!pTarget_->sameTile(targetLastPos_)) {
            // resetting target position
            updateLastTargetPos();
            if (pPed->initMovementToDestination(pMission, targetLastPos_)) {
                targetState_ = kPedActionStateWalking;
                pPed->goToState(targetState_);
            } else {
                setFailed();
            }
        }
    }
    return updated;
}

/*!
 * Class constructor.
 * \param pTarget The ped to follow.
 */
FollowToShootAction::FollowToShootAction(PedInstance *pTarget) :
MovementAction(kActTypeFollowToShoot) {
    pTarget_ = pTarget;
    targetState_ = kPedActionStateWalking;
    followDistance_ = 0;
}

/*!
 * Saves the target current position in the targetLastPos_ field.
 */
void FollowToShootAction::updateLastTargetPos() {
    targetLastPosW_.convertFromTilePoint(pTarget_->position());
}

/*!
 * Init Action :
 * - If the ped's has no weapon, action fails
 * - If the target is close enough, action fails
 * - else init movement towards target
 * \param pMission Mission data
 * \param pPed The ped executing the action.
 */
void FollowToShootAction::doStart([[maybe_unused]] Mission *pMission, PedInstance *pPed) {
    if (pPed->selectedWeapon() == NULL) {
        setFailed();
        return;
    } else {
        followDistance_ = (pPed->selectedWeapon()->range() / 3 ) *2;
    }

    updateLastTargetPos();
    // If target is close enough, then we can stop the action without changing the state -> so fail.
    if (pPed->isCloseTo(pTarget_, followDistance_)) {
        setFailed();
    } else {
        // Else, start moving towards the target
        if (!pPed->initMovementToDestination(pMission, pTarget_->position())) {
            setFailed();
        }
    }
}

bool FollowToShootAction::doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) {
    bool updated = false;

    if (pTarget_->isDead()) {
        // target is dead so stop moving and terminate action
        pPed->clearDestination();
        setFailed();
    } else {
        WorldPoint pedPosW(pPed->position());
        WorldPoint targetNewPosW(pTarget_->position());
        // Ped stops walking if the target is in range of fire (ie close enough and not
        // hiding behing something)
        if (pPed->isCloseTo(pTarget_, followDistance_) &&
            pMission->checkBlockedByTile(pedPosW, &targetNewPosW, true, followDistance_) == 1) {
            // We reached the target so stop moving
            setSucceeded();
            pPed->clearDestination();
        } else {
            // If target has moved significantly since last time, then update path to it
            if (!pTarget_->isCloseTo(targetLastPosW_, 256)) {
                updateLastTargetPos();
                pPed->clearDestination();
                if (!pPed->initMovementToDestination(pMission, pTarget_->position())) {
                    setFailed();
                    return true;
                }
            }
            // move towards target
            updated = pPed->doMove(elapsed);
        }

    }
    return updated;
}

PutdownWeaponAction::PutdownWeaponAction(uint8_t weaponIdx) : MovementAction(kActTypeDrop, true) {
    weaponIdx_ = weaponIdx;
    targetState_ = kPedActionStatePutDown;
}

void PutdownWeaponAction::doStart([[maybe_unused]] Mission *pMission, [[maybe_unused]] PedInstance *pPed) {
    pPed->playPickupOrDropAnimation();
    waitForAnimation();
}

/*!
 * Action can be executed only when the animation of dropping a weapon is done.
 */
bool PutdownWeaponAction::doExecute([[maybe_unused]] uint32_t elapsed, [[maybe_unused]] Mission *pMission, PedInstance *pPed) {
    if (status_ != kActStatusWaitForAnim) {
        WeaponInstance *pWeapon = pPed->dropWeapon(weaponIdx_);
        // Dropping a timebomb means activate it to explode
        if (pWeapon->isInstanceOf(Weapon::TimeBomb)) {
            pWeapon->activate();
        }

        setSucceeded();
    }

    return true;
}

PickupWeaponAction::PickupWeaponAction(WeaponInstance *pWeapon) :
    MovementAction(kActTypePickUp, true) {
    pWeapon_ = pWeapon;
    targetState_ = kPedActionStatePickUp;
}

void PickupWeaponAction::doStart([[maybe_unused]] Mission *pMission, PedInstance *pPed) {
    // recheck here in case weapon was pickup between the time the action
    // was added and now
    if (pWeapon_->hasOwner() || pWeapon_->isDead() ||
        pPed->numWeapons() == WeaponHolder::kMaxHoldedWeapons ||
        !pPed->samePosition(pWeapon_)) {
        setFailed();
    } else {
        // the animation must run first then the object will be picked up
        pPed->playPickupOrDropAnimation();
        waitForAnimation();
    }
}

bool PickupWeaponAction::doExecute([[maybe_unused]] uint32_t elapsed, Mission *pMission, PedInstance *pPed) {
    if (status_ != kActStatusWaitForAnim) {
        pWeapon_->setOwner(pPed);
        pWeapon_->deactivate();
        pPed->addWeapon(pWeapon_);
        pMission->removeWeaponOnGround(pWeapon_);

        setSucceeded();
    }
    return true;
}

EnterVehicleAction::EnterVehicleAction(Vehicle *pVehicle) :
        MovementAction(kActTypeUndefined, true, false, true) {
    pVehicle_ = pVehicle;
}

void EnterVehicleAction::doStart([[maybe_unused]] Mission *pMission, [[maybe_unused]] PedInstance *pPed) {
    if (pVehicle_->isDead() || pPed->isInVehicle()) {
        setFailed();
    }
}

bool EnterVehicleAction::doExecute([[maybe_unused]] uint32_t elapsed, [[maybe_unused]] Mission *pMission, PedInstance *pPed) {
    // Ped needs to be near vehicle to get in
    if (pPed->samePosition(pVehicle_)) {
        // state of ped is set in addPassenger
        pVehicle_->addPassenger(pPed);
        setSucceeded();
    } else {
        // Vehicle is no longer where the ped expected it to be
        setFailed();
    }
    return true;
}

DriveVehicleAction::DriveVehicleAction(GenericCar *pVehicle, const TilePoint &dest) :
    MovementAction(kActTypeUndefined, false, true) {
    pVehicle_ = pVehicle;
    dest_ = dest;
}

void DriveVehicleAction::doStart(Mission *pMission, PedInstance *pPed) {
    if (pVehicle_->isDead() || !pVehicle_->containsPed(pPed)) {
        setFailed();
    } else if (!pVehicle_->initMovementToDestination(pMission, dest_)) {
        setFailed();
        LOG(Log::k_FLG_GAME, "DriveVehicleAction", "doStart", ("No path found for car %d to dest : %d, %d, %d", pVehicle_->id(), dest_.tx, dest_.ty, dest_.tz))
    }
}

bool DriveVehicleAction::doExecute([[maybe_unused]] uint32_t elapsed, [[maybe_unused]] Mission *pMission, PedInstance *pPed) {
    if (pPed->sameTile(dest_)) {
        setSucceeded();
    }
    return true;
}

DriveTrainAction::DriveTrainAction(TrainHead *pTrain, const TilePoint &dest) :
    MovementAction(kActTypeUndefined, false, true) {
    pTrain_ = pTrain;
    dest_ = dest;
}

void DriveTrainAction::doStart(Mission *pMission, PedInstance *pPed) {
    if (!pTrain_->containsPed(pPed)) {
        setFailed();
    }

    if (!pTrain_->initMovementToDestination(pMission, dest_)) {
        setFailed();
    }
}

bool DriveTrainAction::doExecute([[maybe_unused]] uint32_t elapsed, Mission *pMission, [[maybe_unused]] PedInstance *pPed) {
    if (!pTrain_->hasDestination()) {
        setSucceeded();

        dropAgents(*pMission);
    }

    return true;
}

void DriveTrainAction::dropAgents(const Mission &mission) {
    // find center of train
    // Train are always five elements long
    TrainBody *pBody = pTrain_->getNext()->getNext();
    TilePoint dropPos = pBody->position();

    // There should be passengers only in train body
    pBody = pTrain_->getNext();
    while (pBody->getType() != Vehicle::kVehicleTypeTrainHead) {
        pBody->dropAllPassengers(mission, dropPos);
        pBody = pBody->getNext();
    }
}

WaitAction::WaitAction(WaitEnum waitFor, uint32_t duration) :
MovementAction(kActTypeWait, true, true), waitTimer_(duration) {
    waitType_ = waitFor;
}

WaitAction::WaitAction(WaitEnum waitFor) :
MovementAction(kActTypeWait, true, true), waitTimer_(0) {
    waitType_ = waitFor;
}

void WaitAction::doStart([[maybe_unused]] Mission *pMission, [[maybe_unused]] PedInstance *pPed) {
    waitTimer_.reset();
}

bool WaitAction::doExecute(uint32_t elapsed, [[maybe_unused]] Mission *pMission, PedInstance *pPed) {
    if (waitType_ == kWaitTime) {
        if (waitTimer_.update(elapsed)) {
            setSucceeded();
            return true;
        }
    } else if (waitType_ == kWaitWeapon) {
        if (!pPed->isUsingWeapon()) {
            setSucceeded();
            return true;
        }
    }
    return false;
}

WaitBeforeShootingAction::WaitBeforeShootingAction(PedInstance *pPed) :
MovementAction(kActTypeWaitShoot, true), waitTimer_(2000) {
    pTarget_ = pPed;
}

void WaitBeforeShootingAction::doStart([[maybe_unused]] Mission *pMission, PedInstance *pPed) {
    if (pTarget_->isDead()) {
        setFailed();
    } else {
        waitTimer_.reset();
        pPed->clearDestination();
        pPed->selectShootingWeaponWithAmmo();
    }
}

bool WaitBeforeShootingAction::doExecute(uint32_t elapsed, [[maybe_unused]] Mission *pMission, PedInstance *pPed) {
    // point toward target
    pPed->setDirectionTowardObject(*pTarget_);

    if (waitTimer_.update(elapsed)) {
        if (pPed->type() == PedInstance::kPedTypeAgent && pTarget_->isOurAgent()) {
            // Warn only for player agents
            EventManager::fire<PoliceWarningEmittedEvent>(0);
        }
        setSucceeded();
        return true;
    }

    return false;
}

AimAction::AimAction(PedInstance *pTarget) :
        MovementAction(kActTypeAim), pTarget_(pTarget), aimTaken_(false),
        aimingDelay_(0), aimingTime_(0) {}

void AimAction::setTarget(PedInstance *pTarget) {
    pTarget_ = pTarget;
    aimTaken_ = false;
}

void AimAction::loseAim() {
    if (!isAiming()) {
        aimTaken_ = false;
    }
}

bool AimAction::isAiming() {
    return !aimTaken_ && (status_ == kActStatusRunning || status_ == kActStatusSuspended);
}

void AimAction::elapse(uint32_t elapsed) {
    if (isAiming()) {
        aimingTime_ += elapsed;
        if (aimingTime_ >= aimingDelay_) {
            aimTaken_ = true;
        }
    }
}

void AimAction::doStart([[maybe_unused]] Mission *pMission, PedInstance *pPed) {
    if (pTarget_->isDead()) {
        setFailed();
    } else if (aimTaken_) {
        // The aim on this target is still taken: go on with the approach
        setSucceeded();
    } else {
        pPed->clearDestination();
        pPed->selectShootingWeaponWithAmmo();
        WeaponInstance *pWeapon = pPed->selectedWeapon();
        if (pWeapon == nullptr) {
            setFailed();
            return;
        }
        aimingDelay_ = static_cast<uint32_t>(std::lround(
            static_cast<float>(pPed->getAimingDelay()) * pWeapon->getClass()->aimingFactor()));
        aimingTime_ = 0;
    }
}

bool AimAction::doExecute([[maybe_unused]] uint32_t elapsed, [[maybe_unused]] Mission *pMission, PedInstance *pPed) {
    pPed->setDirectionTowardObject(*pTarget_);

    if (aimTaken_) {
        setSucceeded();
    }
    return true;
}

FireWeaponAction::FireWeaponAction(PedInstance *pTarget, ShotKind kind) :
MovementAction(kActTypeFire), shootType_(ShootAction::kShootActionNotAdded), shotKind_(kind) {
    pTarget_ = pTarget;
}

void FireWeaponAction::doStart([[maybe_unused]] Mission *pMission, PedInstance *pPed) {
    if (pTarget_->isDead()) {
        setFailed();
    } else if (pPed->type() == PedInstance::kPedTypePolice && pTarget_->selectedWeapon() == NULL) {
        // Police man don't shoot on peds that don't have gun out
        setFailed();
    } else if (pTarget_->isEnergyShieldActivated()) {
        // Don't shoot if target has an energy shield
        setFailed();
    } else {
        WorldPoint targetLocW(pTarget_->position());
        // Aim at the body centre, not the feet (the player's aim does the same)
        targetLocW.z += pTarget_->sizeZ() >> 1;

        shootType_ = pPed->addActionShootAt(targetLocW, shotKind_);
        if (shootType_ == ShootAction::kShootActionNotAdded) {
            // failed to shoot because weapon has no ammo
            setFailed();
        } else if (shootType_ == ShootAction::kShootActionAutomaticShoot) {
            // limit the duration of an automatic shooting burst to a random time
            uint32_t shootingTime = kMinAutomaticShootingTime +
                    fs_utl::Random::nextU(kMaxAutomaticShootingTime - kMinAutomaticShootingTime + 1);
            waitForTime(shootingTime);
        }
    }
}

bool FireWeaponAction::suspend(PedInstance *pPed) {
    if (status_ == kActStatusWaitForTime && pPed->isFiringAutonomously()) {
        // The burst is in progress
        return false;
    }
    return MovementAction::suspend(pPed);
}

void FireWeaponAction::stopBurst(PedInstance *pPed) {
    if (status_ == kActStatusWaitForTime) {
        // A burst taken over by a player's order is not this action's to stop
        if (pPed->isFiringAutonomously()) {
            pPed->stopShooting();
        }
        // Only wait for the weapon now
        setRunning();
    }
}

bool FireWeaponAction::doExecute([[maybe_unused]] uint32_t elapsed, [[maybe_unused]] Mission *pMission, PedInstance *pPed) {
    // An autonomous burst keeps tracking the target as it moves (the player
    // re-aims with the cursor instead).
    if (pTarget_ != nullptr && !pTarget_->isDead()) {
        pPed->retargetShooting(pTarget_);
    }

    if (!pPed->isUsingWeapon()) {
        setSucceeded();
    } else if (status_ == kActStatusWaitForTime && timeToWaitTimer_.update(elapsed)) {
        stopBurst(pPed);
    }

    return true;
}

HitAction::HitAction(DamageToInflict &d) :
        MovementAction(kActTypeHit) {
    damage_.aimedLocW = d.aimedLocW;
    damage_.dtype = d.dtype;
    damage_.dvalue = d.dvalue;
    damage_.hitCount = d.hitCount;
    damage_.d_owner = d.d_owner;
    damage_.originLocW = d.originLocW;
    damage_.pWeapon = d.pWeapon;

    targetState_ = kPedActionStateHit;
}

bool HitAction::execute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) {
    if (status_ == kActStatusNotStarted) {
        setRunning();
        doStart(pMission, pPed);
        pPed->goToState(kPedActionStateHit);
        if (!isRunning()) {
            // not running means failed or waiting for next run
            return true;
        }
    }

    doExecute(elapsed, pMission, pPed);

    return true;
}

FallDeadHitAction::FallDeadHitAction(DamageToInflict &d) : HitAction(d) {}

/*!
 *
 * \param elapsed Time elapsed since last frame
 * \param pMission Mission data
 * \param pPed The ped executing the action.
 */
bool FallDeadHitAction::doExecute([[maybe_unused]] uint32_t elapsed, [[maybe_unused]] Mission *pMission, PedInstance *pPed) {
    if (status_ == kActStatusRunning) {
        pPed->takeDamage(damage_);
        pPed->handleDeath(damage_);
        setSucceeded();
    }
    return true;
}

RecoilHitAction::RecoilHitAction(DamageToInflict &d) : HitAction(d) {}

/*!
 *
 * \param pMission Mission data
 * \param pPed The ped executing the action.
 */
void RecoilHitAction::doStart([[maybe_unused]] Mission *pMission, PedInstance *pPed) {
    // Change direction due to impact
    pPed->setDirectionTowardPosition(damage_.originLocW);
    pPed->playHitAnimation();
    phase_ = kRecoilPhaseRecoil;
    waitForAnimation();
}

/*!
 *
 * \param elapsed Time elapsed since last frame
 * \param pMission Mission data
 * \param pPed The ped executing the action.
 */
bool RecoilHitAction::doExecute([[maybe_unused]] uint32_t elapsed, [[maybe_unused]] Mission *pMission, PedInstance *pPed) {
    if (isRunning()) {
        if (phase_ == kRecoilPhaseRecoil) {
            if (pPed->takeDamage(damage_)) {
                pPed->playDyingAnimation();
                phase_ = kRecoilPhaseDying;
                waitForAnimation();
            } else {
                pPed->leaveState(kPedActionStateHit);
                setSucceeded();
            }
        } else if (phase_ == kRecoilPhaseDying) {
            pPed->handleDeath(damage_);
            setSucceeded();
        }
    }
    return true;
}

LaserHitAction::LaserHitAction(DamageToInflict &d) : HitAction(d) {}

/*!
 *
 * \param pMission Mission data
 * \param pPed The ped executing the action.
 */
void LaserHitAction::doStart([[maybe_unused]] Mission *pMission, PedInstance *pPed) {
    // Change direction due to impact
    pPed->setDirectionTowardPosition(damage_.originLocW);
    pPed->playVaporizeAnimation();
    waitForAnimation();
}

/*!
 *
 * \param elapsed Time elapsed since last frame
 * \param pMission Mission data
 * \param pPed The ped executing the action.
 */
bool LaserHitAction::doExecute([[maybe_unused]] uint32_t elapsed, [[maybe_unused]] Mission *pMission, PedInstance *pPed) {
    if (isRunning()) {
        if (pPed->takeDamage(damage_)) {
            pPed->handleDeath(damage_);
        }
        setSucceeded();
    }
    return true;
}

WalkBurnHitAction::WalkBurnHitAction(DamageToInflict &d) :
    HitAction(d), burnTimer_(kTimeToWalkBurning) {
}

/*!
 *
 * \param pMission Mission data
 * \param pPed The ped executing the action.
 */
void WalkBurnHitAction::doStart([[maybe_unused]] Mission *pMission, PedInstance *pPed) {
    moveDirdesc_.clear();
    walkedDist_ = 0;
    moveDirection_ = fs_utl::Random::nextU(256);
    pPed->setSpeedToMax();
    pPed->playWalkBurnAnimation();
    phase_ = kBurnPhaseWalk;
}

/*!
 *
 * \param elapsed Time elapsed since last frame
 * \param pMission Mission data
 * \param pPed The ped executing the action.
 */
bool WalkBurnHitAction::doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) {
    switch (phase_) {
    case kBurnPhaseWalk:
    {
        int walkDistDiff = 0;
        pPed->moveToDir(pMission, elapsed, moveDirdesc_, moveDirection_, -1, -1, &walkDistDiff, true);
        walkedDist_ += walkDistDiff;

        if (burnTimer_.update(elapsed)) {
            pPed->takeDamage(damage_);
            phase_ = kBurnPhaseDying;
            pPed->playDyingBurnAnimation();
            waitForAnimation();
        }
    }
        break;
    case kBurnPhaseDying:
        phase_ = kBurnPhaseDead;
        pPed->playSmokeBurnAnimation();
        waitForAnimation();
        break;
    case kBurnPhaseDead:
        pPed->handleDeath(damage_);
        setSucceeded();
        break;
    } 

    return true;
}

PersuadedHitAction::PersuadedHitAction(DamageToInflict &d) :
HitAction(d) {
    warnBehaviour_ = true;
}

/*!
 *
 * \param pMission Mission data
 * \param pPed The ped executing the action.
 */
void PersuadedHitAction::doStart([[maybe_unused]] Mission *pMission, PedInstance *pPed) {
    pPed->playPersuadedAnimation();
    g_SoundMgr.play(fs_eng::PERSUADE);
    waitForAnimation();
}

/*!
 *
 * \param elapsed Time elapsed since last frame
 * \param pMission Mission data
 * \param pPed The ped executing the action.
 */
bool PersuadedHitAction::doExecute([[maybe_unused]] uint32_t elapsed, [[maybe_unused]] Mission *pMission, PedInstance *pPed) {
    if (status_ == kActStatusRunning) {
        PedInstance *pAgent = static_cast<PedInstance *>(damage_.d_owner);
        pPed->handlePersuadedBy(pAgent);
        pPed->leaveState(kPedActionStateHit);
        setSucceeded();
    }
    return true;
}

ShootAction::ShootAction(const WorldPoint &aimedAt, WeaponInstance *pWeapon, ShotKind kind) :
    UseWeaponAction(kActTypeShoot, pWeapon), kind_(kind) {
        aimedAt_ = aimedAt;
}

uint32_t ShootAction::timeBeforeNextShot(PedInstance *pShooter) {
    const int delay = kind_ == kShotAutonomous ?
        pShooter->getTimeBetweenAutonomousShots(pWeapon_) : pShooter->getTimeBetweenShoots(pWeapon_);
    // Reaction delays and reload times are positive durations
    return static_cast<uint32_t>(delay);
}

void ShootAction::becomeOrdered(PedInstance *pShooter) {
    kind_ = kShotOrdered;
    if (status_ == kActStatusWaitForTime) {
        // The timer keeps the time already waited
        timeToWaitTimer_.setMax(timeBeforeNextShot(pShooter));
    }
}

void ShootAction::setAimedAt(const WorldPoint &aimedAt) {
    aimedAt_ = aimedAt;
}

/*!
 * Execute the shoot action.
 * When action starts, it sets the firing state (and animation), fires
 * the weapon and then waits for the end of animation.
 * When animation is over, wait for weapon
 * to reload before finishing.
 * \param elapsed Time since last frame.
 * \param pMission Mission data
 * \param pPed The ped executing the action.
 * \return true to redraw
 */
bool ShootAction::execute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) {
    if (status_ == kActStatusNotStarted) {
        // TODO : stop moving only if shooting in different direction of movement
        if (pPed->hasDestination()) {
            pPed->currentAction()->suspend(pPed);
        }
        // Turn to target
        pPed->setDirectionTowardPosition(aimedAt_);
        // Shoot
        DamageToInflict dmg;
        fillDamageDesc(pPed, pWeapon_, dmg);
        pWeapon_->playSound();
        pWeapon_->fire(pMission, dmg, elapsed);
        // change state to firing
        pPed->goToState(kPedActionStateFiring);
        // waiting for animation to complete
        status_ = kActStatusWaitForAnim;
    } else if (status_ == kActStatusRunning) {
        // Shooting animation is finished
        pPed->leaveState(kPedActionStateFiring);
        // The bursts of the peds it has persuaded end with its shot
        pPed->stopPersuadedPedsShooting();
        if (pPed->isCurrentActionOfType(Action::kActTypeWalk)) {
            pPed->currentAction()->resume(pMission, pPed);
        }

        // The action is complete only after a certain laps of time to
        // simulate the fact that the weapon needs to be reloaded
        // and the shooter's reactivity to that
        waitForTime(timeBeforeNextShot(pPed));
    } else if (status_ == kActStatusWaitForTime) {
        if (timeToWaitTimer_.update(elapsed)) {
            // time is reached so action can finish
            setSucceeded();
        }
    }

    return true;
}

/*!
 * Fills the ShotAttributes structure with needed information.
 * \param targetLoc Where to shoot
 * \param dmg Structure to fill
 */
void ShootAction::fillDamageDesc(PedInstance *pShooter,
                                    WeaponInstance *pWeapon,
                                    DamageToInflict &dmg) {
    dmg.pWeapon = pWeapon;
    dmg.dtype = pWeapon->getClass()->dmgType();
    dmg.dvalue =  pWeapon->getClass()->damagePerShot();
    dmg.range = pWeapon->getClass()->range();
    dmg.d_owner = pShooter;
    dmg.aimedLocW = aimedAt_;
    dmg.originLocW.convertFromTilePoint(pShooter->position());
    // the weapon is located at half the size of the shooter
    dmg.originLocW.z += pShooter->sizeZ() >> 1;

    if (pWeapon->isInstanceOf(Weapon::Flamer)) {
        switch(pShooter->getDiscreteDirection()) {
        case 0:
            dmg.originLocW.y += 200;
            break;
        case 1:
            dmg.originLocW.x += 100;
            dmg.originLocW.y += 100;
            break;
        case 2:
            dmg.originLocW.x += 200;
            break;
        case 3:
            dmg.originLocW.x += 130;
            dmg.originLocW.y -= 120;
            break;
        case 4:
            dmg.originLocW.y -= 200;
            break;
        case 5:
            dmg.originLocW.x -= 100;
            dmg.originLocW.y -= 100;
            break;
        case 6:
            dmg.originLocW.x -= 200;
            break;
        case 7:
            dmg.originLocW.x -= 130;
            dmg.originLocW.y += 120;
            break;
        }
    }
}

AutomaticShootAction::AutomaticShootAction(const WorldPoint &aimedAt, WeaponInstance *pWeapon, ShotKind kind) :
        ShootAction(aimedAt, pWeapon, kind),
        fireRateTimer_(pWeapon->getClass()->fireRate()), stopRequested_(false),
        burstTimer_(0)
{
}

bool AutomaticShootAction::execute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) {
    bool firstTime = false;
    if (status_ == kActStatusNotStarted) {
        setRunning();
        // change state to firing
        pPed->goToState(kPedActionStateFiring);
        // If ped was moving, stop during shooting
        // TODO : stop moving only if shooting in different direction of movement
        if (pPed->hasDestination()) {
            pPed->currentAction()->suspend(pPed);
        }
        pWeapon_->setDirection(0);
        // An autonomous burst must end on its own: only a player order (a
        // release, or FireWeaponAction for an AI-controlled burst) stops it
        // otherwise, and it would fire until the magazine is empty.
        if (kind_ == kShotAutonomous) {
            uint32_t burstTime = kMinAutonomousBurstTime
                + fs_utl::Random::nextU(kMaxAutonomousBurstTime - kMinAutonomousBurstTime + 1);
            burstTimer_.reset(burstTime);
        }
        firstTime = true;
    }

    if (status_ == kActStatusRunning) {
        if (pPed->isDead() || pWeapon_->ammoRemaining() == 0) {
            stop();
        } else if (firstTime || fireRateTimer_.update(elapsed)) {
            pPed->setDirectionTowardPosition(aimedAt_);
            DamageToInflict dmg;
            fillDamageDesc(pPed, pWeapon_, dmg);
            pWeapon_->playSound();
            pWeapon_->fire(pMission, dmg, elapsed);

            if (stopRequested_) {
                stop();
            }
        }
        if (status_ == kActStatusRunning && kind_ == kShotAutonomous
                && burstTimer_.update(elapsed)) {
            stop();
        }
    } else if (status_ == kActStatusWaitForTime) {
        if (timeToWaitTimer_.update(elapsed)) {
            // time is reached so action can finish
            setSucceeded();
        }
    }

    return true;
}

void AutomaticShootAction::becomeOrdered(PedInstance *pShooter) {
    ShootAction::becomeOrdered(pShooter);
    // The burst ends, followed by the ordered delay
    stop();
}

void AutomaticShootAction::stop() {
    if (status_ == kActStatusNotStarted) {
        // A short click may be released before the first shot
        stopRequested_ = true;
    } else if (status_ == kActStatusRunning) {
        PedInstance *pPed = pWeapon_->owner();
        // The bursts of the peds it has persuaded end with its own
        pPed->stopPersuadedPedsShooting();
        // Shooting animation is finished
        pPed->leaveState(kPedActionStateFiring);
        // If ped was moving before starting shooting, then resume walking
        if (pPed->isCurrentActionOfType(Action::kActTypeWalk)) {
            pPed->currentAction()->resume(g_missionCtrl.mission(), pPed);
        }
        // The action is complete only after a certain laps of time to
        // simulate the fact that the weapon needs to be reloaded
        // and the shooter's reactivity to that
        waitForTime(timeBeforeNextShot(pPed));
    }
}

/*!
 * Execute the Use medikit action.
 * \param elapsed Time since last frame.
 * \param pMission Mission data
 * \param pPed The ped executing the action.
 * \return true to redraw
 */
bool UseMedikitAction::execute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) {
    bool update = false;
    if (status_ == kActStatusNotStarted) {
        // set time before completing action
        waitForTime(pPed->getTimeBetweenShoots(pWeapon_));

        if (!pWeapon_->isInstanceOf(Weapon::MediKit)) {
            setFailed();
        } else {
            pWeapon_->playSound();
            DamageToInflict dmg;
            dmg.d_owner = pPed;
            pWeapon_->fire(pMission, dmg, elapsed);
            update = true;
        }
    } else if (status_ == kActStatusWaitForTime) {
        if (timeToWaitTimer_.update(elapsed)) {
            // time is reached so action can finish
            setSucceeded();
            update = true;
        }
    }

    return update;
}

/*!
 * Execute the Use energy shield action.
 * Activates the shield on first call, then keeps ticking it while it stays
 * the ped's selected weapon. Ammo consumption is handled by the weapon
 * itself in WeaponInstance::doUpdateState().
 * \param elapsed Time since last frame.
 * \param pMission Mission data
 * \param pPed The ped executing the action.
 * \return true to redraw
 */
bool UseEnergyShieldAction::execute(uint32_t elapsed, [[maybe_unused]] Mission *pMission, PedInstance *pPed) {
    if (status_ == kActStatusNotStarted) {
        if (!pWeapon_->isInstanceOf(Weapon::EnergyShield)) {
            setFailed();
            return false;
        }
        status_ = kActStatusRunning;
        pWeapon_->activate();
        return true;
    }

    if (pPed->selectedWeapon() != pWeapon_) {
        // weapon has been switched away from: stop it immediately
        pWeapon_->deactivate();
        setSucceeded();
        return true;
    }

    pWeapon_->animate(elapsed);
    if (pWeapon_->ammoRemaining() == 0) {
        // no more ammo; weapon already deactivated itself in doUpdateState()
        setSucceeded();
    }

    return true;
}

void UseEnergyShieldAction::stop() {
    if (isRunning()) {
        pWeapon_->deactivate();
        setSucceeded();
    }
}

}