/*
 *  Revolt - a remaster of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2010  Bohdan Stelmakh <chamel@users.sourceforge.net>
 *   Copyright (C) 2013, 2024-2025  Benoit Blancard <benblan@users.sourceforge.net>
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

#include "fs-kernel/model/objectivedesc.h"

#include "fs-utils/log/log.h"
#include "fs-engine/appcontext.h"
#include "fs-engine/events/event.h"
#include "fs-kernel/model/ped.h"
#include "fs-kernel/model/vehicle.h"
#include "fs-kernel/model/squad.h"
#include "fs-kernel/model/mission.h"

namespace fs_knl {

void ObjectiveDesc::start() {
    startObjective(true);
}

void ObjectiveDesc::startSilently() {
    startObjective(false);
}

void ObjectiveDesc::startObjective(bool fireEvents) {
    if (status == kNotStarted) {
        LOG(Log::k_FLG_GAME, "ObjectiveDesc","start", ("Objective has started"))
        status = kStarted;
    }
    // Emit the start event at most once. An objective armed with
    // startSilently() still emits it the first time it becomes the signalled
    // objective (Mission::cur_objective_).
    if (fireEvents && !notified_) {
        notified_ = true;
        handleStart();
    }
}
/*!
 * Evaluate the objective. By default, only started objectives can
 * be evaluated. Moreover, this method checks that not all squad is dead.
 * If so, the objective is failed.
 * @param pMission 
 */
void ObjectiveDesc::evaluate(Mission *pMission) {
    if ( status == kStarted) {
        if (pMission->getSquad()->isAllDead()) {
            LOG(Log::k_FLG_GAME, "ObjectiveDesc","evaluate", ("Mission failed cause all agents are dead"))
            endObjective(false);
        } else {
            doEvaluate(pMission);
        }
    }
}

/*!
 * A common method to end targeted objective.
 * \param succeeded True means objective is completed with success.
 */
void ObjectiveDesc::endObjective(bool succeeded) {
    if ( status == kStarted) {
        status = succeeded ? kCompleted : kFailed;

        EventManager::fire<ObjectiveEndedEvent>(succeeded);
    }
}

/*!
 * All targeted objectives sets the current target to the objective target.
 */
void TargetObjective::handleStart() {
    if (p_target_ != nullptr) {
        EventManager::fire<TargetObjectiveStartedEvent>(p_target_);
    }
}

ObjPersuade::ObjPersuade(MapObject * pMapObject) : TargetObjective(pMapObject) {
    msg = g_Ctx.getMessage("GOAL_PERSUADE");
}

/*!
 * Evaluate the objective.
 * \param evt
 * \param pMission
 */
void ObjPersuade::doEvaluate([[maybe_unused]] Mission *pMission) {
    auto p = static_cast<PedInstance *>(p_target_);
    if (p->isDead())
    {
        // Target is dead -> mission is failed
        endObjective(false);
    } else if (p->isPersuaded()) {
        endObjective(true);
    }
}

ObjAssassinate::ObjAssassinate(MapObject * pMapObject) : TargetObjective(pMapObject) {
    msg = g_Ctx.getMessage("GOAL_ASSASSINATE");
}

/*!
 * Evaluate the objective.
 * \param evt
 * \param pMission
 */
void ObjAssassinate::doEvaluate(Mission *pMission) {
    auto p = static_cast<PedInstance *>(p_target_);
    if (p->isDead()) {
        // Target is dead -> objective is completed
        endObjective(true);
    } else if (pMission->hasEscaped(p)) {
        endObjective(false);
    }
}

ObjProtect::ObjProtect(MapObject * pMapObject) : TargetObjective(pMapObject) {
    msg = g_Ctx.getMessage("GOAL_PROTECT");
}

/*!
 * Evaluate the objective.
 * \param evt
 * \param pMission
 */
void ObjProtect::doEvaluate([[maybe_unused]] Mission *pMission) {
    auto p = static_cast<PedInstance *>(p_target_);
    if (p == nullptr) {
        return;
    }
    if (p->isDead()) {
        // Target is dead -> objective is failed. Original type 0x03
        // (`func_10889`) only ever fails here; it never sets the slot's status
        // word. The mission is won by the scripted "protected target reached
        // destination" command (scenario type 11 -> MissionCompleteAction).
        endObjective(false);
    }
}

/*!
 * Constructeur.
 * \param
 */
ObjDestroyVehicle::ObjDestroyVehicle(MapObject * pVehicle) : TargetObjective(pVehicle) {
    msg = g_Ctx.getMessage("GOAL_DESTROY_VEHICLE");
}

/*!
 * Evaluate the objective.
 * \param evt
 * \param pMission
 */
void ObjDestroyVehicle::doEvaluate([[maybe_unused]] Mission *pMission) {
    auto pVehicle = static_cast<Vehicle *>(p_target_);

    if (pVehicle->isDead()) {
        endObjective(true);
    }
}

/*!
 * Constructor.
 * \param
 */
ObjUseVehicle::ObjUseVehicle(MapObject * pVehicle) : TargetObjective(pVehicle) {
    msg = g_Ctx.getMessage("GOAL_USE_VEHICLE");
}

/*!
 * Evaluate the objective.
 * \param evt
 * \param pMission
 */
void ObjUseVehicle::doEvaluate([[maybe_unused]] Mission *pMission) {
    auto pVehicle = static_cast<GenericCar *>(p_target_);

    if (pVehicle->isDead()) {
        endObjective(false);
        return;
    }

    PedInstance *p = pVehicle->getDriver();
    if (p && p->isOurAgent()) {
        endObjective(true);
    }
}

/*!
 * Constructeur.
 * \param
 */
ObjTakeWeapon::ObjTakeWeapon(MapObject * pWeapon) : TargetObjective(pWeapon) {
    msg = g_Ctx.getMessage("GOAL_TAKE_WEAPON");
}

/*!
 * Evaluate the objective.
 * \param evt
 * \param pMission
 */
void ObjTakeWeapon::doEvaluate([[maybe_unused]] Mission *pMission) {
    auto pWeapon = static_cast<WeaponInstance *>(p_target_);
    // The original type 0x05 (`func_108b8`) has no death check: if the weapon
    // is destroyed the objective simply never completes. `onTargetRemoved()`
    // clears the reference when the mission frees the destroyed weapon, so a
    // null target just leaves the objective active.
    if (pWeapon == nullptr) {
        return;
    }

    PedInstance *owner = pWeapon->owner();
    if (owner && owner->isOurAgent()) {
        endObjective(true);
    }
}

ObjEliminate::ObjEliminate(PedInstance::PedType pedType) :
        ObjectiveDesc(), pedType_(pedType), groupId_(0) {
    if (pedType == PedInstance::kPedTypeAgent) {
        msg = g_Ctx.getMessage("GOAL_ELIMINATE_AGENTS");
        groupId_ = PedInstance::kEnemyAgentGroupId;
    } else if (pedType == PedInstance::kPedTypePolice) {
        msg = g_Ctx.getMessage("GOAL_ELIMINATE_POLICE");
        groupId_ = PedInstance::kPoliceGroupId;
    }
}

/*!
 * Evaluate the objective.
 * \param pMission
 */
void ObjEliminate::doEvaluate(Mission *pMission) {
    for (size_t i = pMission->getSquad()->size(); i< pMission->numPeds(); i++) {
        PedInstance *pPed = pMission->ped(i);

        if(pPed->type() == pedType_
            // we can persuade them, will be
            // counted as eliminating for now
            && pPed->objGroupID() == groupId_
            && pPed->isAlive())
        {
            return;
        }
    }
    status = kCompleted;
}

ObjEvacuate::ObjEvacuate(int x, int y, int z, std::vector <PedInstance *> &lstOfPeds) :
        LocationObjective(x, y, z) {
    msg = g_Ctx.getMessage("GOAL_EVACUATE");
    // Copy all peds in the local list
    for (auto it_p = lstOfPeds.begin();
            it_p != lstOfPeds.end(); ++it_p)
    {
        pedsToEvacuate.push_back(*it_p);
    }
}

void ObjEvacuate::handleStart() {
    EventManager::fire<EvacuateObjectiveStartedEvent>(objectiveLocw_);
}


/*!
 * Evaluate the objective.
 * \param pMission
 */
void ObjEvacuate::doEvaluate(Mission *pMission) {
    // evacuating people
    for (const auto &ped : pedsToEvacuate) {
        if (ped->isDead()) {
            // One of the peds is dead, objective is failed
            endObjective(false);
            return;
        }

        if (!ped->isCloseTo(objectiveLocw_, 512)) {
            // one of the peds is not yet in the evacuation perimeter
            return;
        }
    }

    Squad *pSquad = pMission->getSquad();
    for (auto it = pSquad->alive_begin(); it != pSquad->alive_end(); ++it) {
        PedInstance *pAgent = *it;
        if (!pAgent->isCloseTo(objectiveLocw_, 512)) {
            // one of the peds is not yet in the evacuation perimeter
            return;
        }
    }

    // If we're here, then all peds are in the circle -> objective is completed
    endObjective(true);
}

}