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

#include <algorithm>
#include <cmath>

#include "fs-utils/common.h"
#include "fs-utils/log/log.h"
#include "fs-utils/misc/random.h"
#include "fs-engine/gfx/animationmanager.h"
#include "fs-engine/events/event.h"
#include "fs-engine/system/system.h"
#include "fs-kernel/model/vehicle.h"
#include "fs-kernel/model/squad.h"
#include "fs-kernel/model/shot.h"
#include "fs-kernel/model/movement.h"
#include "fs-kernel/model/capability.h"
#include "fs-kernel/mgr/agentmanager.h"
#include "fs-kernel/mgr/missionmanager.h"
#include "fs-kernel/ia/behaviour.h"

namespace fs_knl {

//*************************************
// Constant definition
//*************************************
const int PedInstance::kAgentMaxHealth = 16;
const uint32_t PedInstance::kPlayerGroupId = 1;
const uint32_t PedInstance::kEnemyAgentGroupId = 2;
const uint32_t PedInstance::kGuardGroupId = 3;
const uint32_t PedInstance::kPoliceGroupId = 4;
const uint32_t PedInstance::kCivilianGroupId = 5;
const uint32_t PedInstance::kCriminalGroupId = 6;
const int PedInstance::kAgentMaxSpeedWithOverweight = 64;

PedInstance::PedInstance(uint16_t anId, Map *pMap, PedType pedType, bool isOur, int maxSpeed) :
    ShootableMovableMapObject(anId, pMap, kNaturePed, maxSpeed),
    type_(pedType),
    in_vehicle_(nullptr),
    baseMaxSpeed_(maxSpeed),
    state_(kPedActionStateStanding),
    obj_group_id_(0),
    owner_(nullptr),
    adrenaline_(IPAStim::Adrenaline),
    perception_(IPAStim::Perception),
    intelligence_(IPAStim::Intelligence)
{
    unblockPath();
    is_our_ = isOur;
    walkToStructure_ = false;
    hugLastDist_ = 0;
    hugDir_ = 0;
    hugCounter_ = 0;
    hugTimer_ = 0;
    hugging_ = false;
    hugOffset_ = 0;
    currentStatePerson_ = 0;
    nextStatePerson_ = 0;
    speedStat_ = 0x20;

    behaviour_.setOwner(this);
    currentAction_ = nullptr;
    defaultAction_ = nullptr;
    altAction_ = nullptr;
    pUseWeaponAction_ = nullptr;
    panicImmuned_ = false;
    totalPersuasionPoints_ = 0;
    pSelectedWeaponBeforeMedikit_ = nullptr;
}

PedInstance::~PedInstance() {
    destroyAllActions();
    destroyUseWeaponAction();
}

bool PedInstance::isInPanic() {
    // TODO : find a way to know if he's panicking
    return false;
}

/*!
 * A ped cannot panic only if:
 * - he's immuned because he's an mission objective
 * - he's in a car
 * - he's persuaded
 * @return True means he can't panic
 */
bool PedInstance::isImmunedToPanic() { 
    return panicImmuned_ || isInVehicle() || isPersuaded();
}

void PedInstance::synchDrawnAnimWithActionState() {
    switch (state_) {
        case kPedActionStateStanding:
        case kPedActionStateWalking:
            playStandOrWalkAnimation();
            break;
        case kPedActionStateStandingFiring:
            playStandAndShootAnimation();
            break;
        case kPedActionStateWalkingFiring:
            playWalkAndShootAnimation();
            break;
        default:
            // Hit/PickUp/PutDown animations are triggered explicitly by their action.
            break;
    }
}

/*!
 * Set the given state as the new state.
 * Update corresponding animation.
 * @param as new state
 * @param forceSync Force a sync of animation even if state did not change
 */
void PedInstance::goToState(PedActionState as, bool forceSync) {
    PedActionState prevState = state_;
    switch(as) {
        case kPedActionStateStanding:
            state_ = kPedActionStateStanding;
            break;
        case kPedActionStateWalking:
            state_ = state_ == kPedActionStateStandingFiring ?
                kPedActionStateWalkingFiring : kPedActionStateWalking;
            break;
        case kPedActionStateHit:
            state_ = kPedActionStateHit;
            break;
        case kPedActionStateFiring:
            state_ = state_ == kPedActionStateWalking ?
                kPedActionStateWalkingFiring : kPedActionStateStandingFiring;
            break;
        case kPedActionStatePickUp:
            state_ = kPedActionStatePickUp;
            break;
        case kPedActionStatePutDown:
            state_ = kPedActionStatePutDown;
            break;
        case kPedActionStateStandingFiring:
        case kPedActionStateWalkingFiring:
            // Not valid targets: reached only through kPedActionStateFiring.
            break;
    }

    if(prevState != state_ || forceSync) {
        synchDrawnAnimWithActionState();
    }
}

/*!
 * Leaves the given state.
 * Update corresponding animation.
 * \param as new state
 */
void PedInstance::leaveState(PedActionState as) {
    PedActionState prevState = state_;
    switch(as) {
        case kPedActionStateStanding:
            break;
        case kPedActionStateWalking:
            state_ = state_ == kPedActionStateWalkingFiring ?
                kPedActionStateStandingFiring : kPedActionStateStanding;
            break;
        case kPedActionStateHit:
            state_ = kPedActionStateStanding;
            break;
        case kPedActionStateFiring:
            state_ = state_ == kPedActionStateWalkingFiring ?
                kPedActionStateWalking : kPedActionStateStanding;
            break;
        case kPedActionStatePickUp:
        case kPedActionStatePutDown:
            state_ = kPedActionStateStanding;
            break;
        default:
            state_ = kPedActionStateStanding;
    }

    if (prevState != state_) {
        synchDrawnAnimWithActionState();
    }
}

/*!
 * @brief Return true if the ped is currently in the given state.
 * @param aState The state to test.
 * @return True if the ped's current state is exactly aState.
 */
bool PedInstance::isState(PedActionState aState) {
    return state_ == aState;
}

void PedInstance::setAnimations(uint16_t baseSpriteAnimationId) {
    animations_.standAnimations[Weapon::Unarmed_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId);
    
    if (baseSpriteAnimationId == 1) { // Animations for agents
        animations_.standAnimations[Weapon::EnergyShield_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 16, fs_eng::kAnimationModeLoop);
        animations_.standAnimations[Weapon::Pistol_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 24);
        animations_.standAnimations[Weapon::Uzi_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 24);
        animations_.standAnimations[Weapon::Shotgun_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 24);
        animations_.standAnimations[Weapon::Gauss_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 24);
        animations_.standAnimations[Weapon::Minigun_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 32);
        animations_.standAnimations[Weapon::Laser_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 24);
        animations_.standAnimations[Weapon::Flamer_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 40, fs_eng::kAnimationModeLoop);
        animations_.standAnimations[Weapon::LongRange_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 48);
        
        animations_.walkAnimations[Weapon::Unarmed_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 8, fs_eng::kAnimationModeLoop);
        animations_.walkAnimations[Weapon::EnergyShield_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 56, fs_eng::kAnimationModeLoop);
        animations_.walkAnimations[Weapon::Pistol_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 64, fs_eng::kAnimationModeLoop);
        animations_.walkAnimations[Weapon::Uzi_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 64, fs_eng::kAnimationModeLoop);
        animations_.walkAnimations[Weapon::Shotgun_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 64, fs_eng::kAnimationModeLoop);
        animations_.walkAnimations[Weapon::Gauss_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 64, fs_eng::kAnimationModeLoop);
        animations_.walkAnimations[Weapon::Minigun_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 72, fs_eng::kAnimationModeLoop);
        animations_.walkAnimations[Weapon::Laser_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 64, fs_eng::kAnimationModeLoop);
        animations_.walkAnimations[Weapon::Flamer_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 80, fs_eng::kAnimationModeLoop);
        animations_.walkAnimations[Weapon::LongRange_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 88, fs_eng::kAnimationModeLoop);

        // I think 97 was the original pistol shoot anim, but it wasn't sexy enough.
        animations_.standShootAnimations[Weapon::Pistol_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 104);
        animations_.standShootAnimations[Weapon::Uzi_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 104, fs_eng::kAnimationModeLoop);
        animations_.standShootAnimations[Weapon::Shotgun_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 104);
        animations_.standShootAnimations[Weapon::Gauss_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 104);
        animations_.standShootAnimations[Weapon::Minigun_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 112, fs_eng::kAnimationModeLoop);
        animations_.standShootAnimations[Weapon::Laser_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 120);
        animations_.standShootAnimations[Weapon::Flamer_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 128, fs_eng::kAnimationModeLoop);
        animations_.standShootAnimations[Weapon::LongRange_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 136);
        
        animations_.walkShootAnimations[Weapon::Pistol_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 152);
        animations_.walkShootAnimations[Weapon::Uzi_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 152);
        animations_.walkShootAnimations[Weapon::Shotgun_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 104);
        animations_.walkShootAnimations[Weapon::Gauss_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 152);
        animations_.walkShootAnimations[Weapon::Minigun_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 160);
        animations_.walkShootAnimations[Weapon::Laser_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 168);
        animations_.walkShootAnimations[Weapon::Flamer_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 176);
        animations_.walkShootAnimations[Weapon::LongRange_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 184);
    } else {
        // NOTE: peds other then agents have pistol like animations for
        // all weapons
        animations_.standAnimations[Weapon::EnergyShield_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId, fs_eng::kAnimationModeLoop);
        animations_.standAnimations[Weapon::Pistol_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 24);
        animations_.standAnimations[Weapon::Uzi_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 24);
        animations_.standAnimations[Weapon::Shotgun_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 24);
        animations_.standAnimations[Weapon::Gauss_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 24);
        animations_.standAnimations[Weapon::Minigun_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 24);
        animations_.standAnimations[Weapon::Laser_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 24);
        animations_.standAnimations[Weapon::Flamer_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 24, fs_eng::kAnimationModeLoop);
        animations_.standAnimations[Weapon::LongRange_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 24);
        
        animations_.walkAnimations[Weapon::Unarmed_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 8, fs_eng::kAnimationModeLoop);
        animations_.walkAnimations[Weapon::EnergyShield_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 24, fs_eng::kAnimationModeLoop);
        animations_.walkAnimations[Weapon::Pistol_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 64, fs_eng::kAnimationModeLoop);
        animations_.walkAnimations[Weapon::Uzi_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 64, fs_eng::kAnimationModeLoop);
        animations_.walkAnimations[Weapon::Shotgun_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 64, fs_eng::kAnimationModeLoop);
        animations_.walkAnimations[Weapon::Gauss_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 64, fs_eng::kAnimationModeLoop);
        animations_.walkAnimations[Weapon::Minigun_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 64, fs_eng::kAnimationModeLoop);
        animations_.walkAnimations[Weapon::Laser_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 64, fs_eng::kAnimationModeLoop);
        animations_.walkAnimations[Weapon::Flamer_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 64, fs_eng::kAnimationModeLoop);
        animations_.walkAnimations[Weapon::LongRange_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 64, fs_eng::kAnimationModeLoop);

        animations_.standShootAnimations[Weapon::Pistol_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 104);
        animations_.standShootAnimations[Weapon::Uzi_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 104, fs_eng::kAnimationModeLoop);
        animations_.standShootAnimations[Weapon::Shotgun_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 104);
        animations_.standShootAnimations[Weapon::Gauss_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 104);
        animations_.standShootAnimations[Weapon::Minigun_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 104, fs_eng::kAnimationModeLoop);
        animations_.standShootAnimations[Weapon::Laser_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 104);
        animations_.standShootAnimations[Weapon::Flamer_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 104, fs_eng::kAnimationModeLoop);
        animations_.standShootAnimations[Weapon::LongRange_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 104);
        
        animations_.walkShootAnimations[Weapon::Pistol_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 104);
        animations_.walkShootAnimations[Weapon::Uzi_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 104);
        animations_.walkShootAnimations[Weapon::Shotgun_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 104);
        animations_.walkShootAnimations[Weapon::Gauss_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 104);
        animations_.walkShootAnimations[Weapon::Minigun_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 104);
        animations_.walkShootAnimations[Weapon::Laser_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 104);
        animations_.walkShootAnimations[Weapon::Flamer_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 104);
        animations_.walkShootAnimations[Weapon::LongRange_Anim]  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 104);
    }

    animations_.pickAnimation  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 192);
    animations_.hitAnimation  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 193,
                                            fs_eng::kAnimationModeSingle, 6);
    animations_.vaporizeAnimation  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 197,
                                            fs_eng::kAnimationModeSingle, 6);
    animations_.dyingAnimation  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 205);
    animations_.deadAgentAnimation  = 
            animationPlayer_->addAnimation(205, fs_eng::kAnimationModeSingle, 2);
    animations_.deadAnimation  = 
            animationPlayer_->addAnimation(baseSpriteAnimationId + 206,
                                            fs_eng::kAnimationModeSingle, 2);
    animations_.walkBurnAnimation  =  animationPlayer_->addAnimation(209, fs_eng::kAnimationModeLoop);
    animations_.dyingBurnAnimation  = 
            animationPlayer_->addAnimation(210, fs_eng::kAnimationModeSingle, 6);
    animations_.smokeBurnAnimation  = 
            animationPlayer_->addAnimation(211, fs_eng::kAnimationModeLoop, 2, 7000);
    animations_.deadBurnAnimation  = 
            animationPlayer_->addAnimation(828, fs_eng::kAnimationModeSingle, 2);

    animations_.persuadedAnimation = animationPlayer_->addAnimation(236);

    /*
    TODO : should we use these animations?
    pedanim->setSinkAnim(201 + baseAnim);
    // 203 - die, 204 - dead, agent only
    pedanim->setDieAgentAnim(203 + baseAnim);
    // when this burning should be used?
    pedanim->setStandBurnAnim(208);
    */
}

void PedInstance::doUpdateState(uint32_t elapsed) {
    Mission *mission = g_missionCtrl.mission();
    // Original move_people (0x34110) dispatch (vtable_34054).
    executePersonState(elapsed, mission);

    // Execute current behaviour
    behaviour_.execute(elapsed, mission);

    // Execute any active action
    executeAction(elapsed, mission);

    // cannot shoot if ped is doing something exlusive
    if (currentAction_ == nullptr || !currentAction_->isExclusive()) {
        executeUseWeaponAction(elapsed, mission);
    }
}

void PedInstance::executePersonState(uint32_t elapsed, Mission *pMission) {
    // A dead ped keeps its death animation; it must not be re-dispatched to a
    // movement state once the fall action ends (otherwise it stands up again).
    if (isDead()) {
        return;
    }
    // Original move_people (0x34110) runs person_on_block (0x31340) on the
    // ped's own position before dispatching the state.
    personOnBlock(pMission);
    if (isDead()) {
        // The ped drowned this tick (func_313e7): its corpse keeps the animation.
        return;
    }
    // Original move_people (0x34110) dispatches person[0x19] through
    // vtable_34054 to the fn_S_PERSON_* handlers. A handler requests the next
    // state through person[0x58] (nextStatePerson_); 0 means "derive the
    // default" (new_state_person, 0x30250). The port implements the movement
    // states as MovementActions: when no action is running, the state machine
    // starts the action that matches the current state. The combat/vehicle
    // states are handled by their (state-driven) behaviour components, which the
    // dispatcher now runs instead of Behaviour::execute.
    if (nextStatePerson_ != 0) {
        currentStatePerson_ = nextStatePerson_;
    } else {
        newStatePerson();
    }

    // Hostile combat (GUARD_AREA / FOLLOW_AND_ATTACK) is now a ped state handler.
    if (hasHostileCombat()) {
        hostileTick(elapsed, pMission);
    }
    // Police combat (GIVE_WARNING / follow-and-shoot) is a ped state handler too.
    if (type_ == kPedTypePolice) {
        policeTick(elapsed, pMission);
    }
    // Player-agent autonomy is a ped state handler too (folded from its component).
    if (isOurAgent()) {
        agentTick(elapsed, pMission);
    }

    if (currentAction_ != nullptr || pUseWeaponAction_ != nullptr) {
        return;
    }
    switch (currentStatePerson_) {
        case kPersonStateWander:
            addMovementAction(new WanderAction(), false);
            break;
        case kPersonStateRunAway:
            addMovementAction(new RunAwayAction(), false);
            break;
        case kPersonStateGiveWarning:
            addMovementAction(new GiveWarningAction(), false);
            break;
        case kPersonStateWaitToCrossRoad:
            addMovementAction(new WaitToCrossRoadAction(), false);
            break;
        case kPersonStateWalkOffRoad:
            addMovementAction(new WalkOffRoadAction(), false);
            break;
        // STAND (0x00) runs no action: the behaviour components handle its
        // reactions and must be free to install their action chains.
        default:
            break;
    }
}

MovementAction *PedInstance::findAltAction(Action::ActionType type) {
    for (MovementAction *pAction = altAction_; pAction != nullptr; pAction = pAction->next()) {
        if (pAction->type() == type) {
            return pAction;
        }
    }
    return nullptr;
}

void PedInstance::stopAutonomousBurst() {
    auto pFire =
        dynamic_cast<FireWeaponAction *>(findAltAction(Action::kActTypeFire));
    if (pFire != nullptr) {
        pFire->stopBurst(this);
    }
}

void PedInstance::loseAim() {
    auto pAim = dynamic_cast<AimAction *>(findAltAction(Action::kActTypeAim));
    if (pAim == nullptr || pAim->isAiming()) {
        return;
    }
    pAim->loseAim();
    stopAutonomousBurst();
    setCurrentActionWithSource(Action::kActionAlt);
}

void PedInstance::retargetAltActions(PedInstance *pTarget) {
    for (MovementAction *pAction = altAction_; pAction != nullptr; pAction = pAction->next()) {
        switch (pAction->type()) {
        case Action::kActTypeAim:
            static_cast<AimAction *>(pAction)->setTarget(pTarget);
            break;
        case Action::kActTypeFollowToShoot:
            static_cast<FollowToShootAction *>(pAction)->setTarget(pTarget);
            break;
        case Action::kActTypeFire:
            static_cast<FireWeaponAction *>(pAction)->setTarget(pTarget);
            break;
        default:
            break;
        }
    }
}

void PedInstance::hostileEngage(PedInstance *pTarget) {
    combatStatus_ = 1;  // engaging
    setTargetPerson(pTarget);
    setNextStatePerson(kPersonStateFollowAndAttack);
    stopAutonomousBurst();
    if (altAction_ == nullptr) {
        addToAltActions(new AimAction(pTarget));
        addToAltActions(new FollowToShootAction(pTarget));
        addToAltActions(new FireWeaponAction(pTarget, kShotAutonomous));
        addToAltActions(new ResetScriptedAction(Action::kActionAlt));
    } else {
        retargetAltActions(pTarget);
    }
    setCurrentActionWithSource(Action::kActionAlt);
}

void PedInstance::hostileDisengage() {
    setTargetPerson(nullptr);
    setNextStatePerson(kPersonStateGuardArea);
    combatStatus_ = 2;  // disengaging
    // The current shot cannot be interrupted: the wait starts once it is over.
    auto pWait = new WaitAction(WaitAction::kWaitWeapon);
    pWait->setWarnBehaviour(true);
    addMovementAction(pWait, false);
}

void PedInstance::hostileResumeDefaultActions() {
    combatStatus_ = 0;  // default
    deselectWeapon();
    setCurrentActionWithSource(Action::kActionDefault);
}

void PedInstance::hostileTick(uint32_t elapsed, Mission *pMission) {
    // Former PlayerHostileBehaviourComponent::execute, now the GUARD_AREA /
    // FOLLOW_AND_ATTACK state handler (folded into the state dispatcher).
    auto pAim = dynamic_cast<AimAction *>(findAltAction(Action::kActTypeAim));
    if (pAim != nullptr) {
        pAim->elapse(elapsed);
    }

    TrackedThreats &threats = trackedThreats();
    threats.update(elapsed, pMission, this);

    if (isInVehicle()) {
        // A ped in a vehicle does not fire on its own.
        setTargetPerson(nullptr);
        if (combatStatus_ != 0) {
            stopAutonomousBurst();
            hostileResumeDefaultActions();
        }
        return;
    }

    PedInstance *pTarget = targetPerson();
    if (pTarget != nullptr && threats.contains(pTarget)) {
        return;
    }

    setTargetPerson(nullptr);
    if (!threats.isEmpty()) {
        hostileEngage(threats.first());
    } else if (combatStatus_ == 1) {
        hostileDisengage();
    } else if (combatStatus_ == 2 && currentAction_ == nullptr) {
        // The last shot is over: the WaitAction has finished.
        combatStatus_ = 3;
    } else if (combatStatus_ == 3) {
        hostileResumeDefaultActions();
    }
}

void PedInstance::hostileHitBy(PedInstance *pShooter) {
    // Former PlayerHostileBehaviourComponent::handleHitBy + the kBehvEvtHit part.
    PedInstance *pPreviousTarget = targetPerson();
    if (pShooter->isPersuaded() && isCloseTo(pShooter, getPerceptionRange())) {
        recordThreat(pShooter);
    }
    if (isThreat(pShooter)) {
        TrackedThreats &threats = trackedThreats();
        threats.setAggressor(g_missionCtrl.mission(), this, pShooter);
        if (threats.first() != targetPerson()) {
            hostileEngage(threats.first());
        }
    }
    // A shot makes the ped lose its aim. A new target already restarts the
    // engagement cycle with an aim.
    if (combatStatus_ == 1 && targetPerson() == pPreviousTarget) {
        loseAim();
    }
}

void PedInstance::policeTick(uint32_t elapsed, Mission *pMission) {
    // Former PoliceBehaviourComponent::execute, now a ped state handler.
    if (policeStatus_ == 1) {  // kPoliceStatusAlert
        policeScoutTimer_ -= static_cast<int>(elapsed);
        if (policeScoutTimer_ <= 0) {
            policeScoutTimer_ = 200;
            policeFindAndEngageNewTarget(pMission);
        }
    } else if (policeStatus_ == 4) {  // kPoliceStatusCheckReengageOrDefault
        bool foundNewTarget = policeFindAndEngageNewTarget(pMission);
        if (!foundNewTarget && !isCurrentActionFromSource(Action::kActionDefault)) {
            deselectWeapon();
            setCurrentActionWithSource(Action::kActionDefault);
            policeStatus_ = pMission->numArmedPeds() != 0 ? 1 : 0;
        }
    }
}

void PedInstance::policeEvent(const Behaviour::BehaviourEvent &event) {
    if (type_ != kPedTypePolice) {
        return;
    }
    switch (event.evtType) {
    case Behaviour::kBehvEvtEjectedFromVehicle:
        policeEjectionFromVehicle(event.pPed, event.pCtxt);
        break;
    case Behaviour::kBehvEvtWeaponOut:
        if (policeStatus_ == 0 && !inVehicle()) {
            policeStatus_ = 1;  // alert
        }
        break;
    case Behaviour::kBehvEvtWeaponCleared:
        if (policeStatus_ == 2 && targetPerson() == event.pCtxt) {
            policeStatus_ = 3;  // pending end of follow
            stopShooting();
            auto pWait = new WaitAction(WaitAction::kWaitWeapon, 1500);
            pWait->setWarnBehaviour(true);
            addMovementAction(pWait, false);
        } else if (policeStatus_ == 1) {
            policeStatus_ = 4;  // check re-engage or default
        }
        break;
    case Behaviour::kBehvEvtActionEnded: {
        auto *pType = static_cast<Action::ActionType *>(event.pCtxt);
        policeStatus_ = *pType == Action::kActTypeWait ? 4 : 1;
        break;
    }
    default:
        break;
    }
}

void PedInstance::policeEjectionFromVehicle(PedInstance *pPed, void *pCtxt) {
    pPed->destroyAllActions(true);
    pPed->addToDefaultActions(new WalkToDirectionAction());
    auto pShooter = static_cast<PedInstance *>(pCtxt);
    pPed->setDirectionTowardObject(*pShooter);
    // Add a walk action just to get away from the vehicle so that the ped can
    // shoot without being blocked by the vehicle.
    auto outOfCarAction = new WalkToDirectionAction();
    outOfCarAction->setMaxDistanceToWalk(20);
    outOfCarAction->setWarnBehaviour(true);
    pPed->addMovementAction(outOfCarAction, true);
    policeStatus_ = 5;  // out of vehicle
}

bool PedInstance::policeFindAndEngageNewTarget(Mission *pMission) {
    PedInstance *pArmedGuy = policeFindArmedPedNotPolice(pMission);
    if (pArmedGuy != nullptr) {
        policeFollowAndShootTarget(pArmedGuy);
    }
    return pArmedGuy != nullptr;
}

PedInstance *PedInstance::policeFindArmedPedNotPolice(Mission *pMission) {
    for (size_t i = 0; i < pMission->numArmedPeds(); i++) {
        PedInstance *pOtherPed = pMission->armedPedAtIndex(i);
        if (this != pOtherPed && pOtherPed->type() != kPedTypePolice
                && isCloseTo(pOtherPed, 1500)) {
            return pOtherPed;
        }
    }
    return nullptr;
}

void PedInstance::policeFollowAndShootTarget(PedInstance *pArmedGuy) {
    setTargetPerson(pArmedGuy);
    setNextStatePerson(kPersonStateGiveWarning);
    // Original set_who_shot_me: person[0x2c] = 30 - get_person_adrenlin(30).
    setStateTimer(getWarningDelayTicks());
    policeStatus_ = 2;  // follow and shoot
    if (altAction_ == nullptr) {
        addToAltActions(new WaitBeforeShootingAction(pArmedGuy));
        addToAltActions(new FollowToShootAction(pArmedGuy));
        // Police officers keep their short delay between two shots.
        addToAltActions(new FireWeaponAction(pArmedGuy, kShotOrdered));
        addToAltActions(new ResetScriptedAction(Action::kActionAlt));
    } else {
        for (MovementAction *pAction = altAction_; pAction != nullptr; pAction = pAction->next()) {
            switch (pAction->type()) {
            case Action::kActTypeWaitShoot:
                static_cast<WaitBeforeShootingAction *>(pAction)->setTarget(pArmedGuy);
                break;
            case Action::kActTypeFollowToShoot:
                static_cast<FollowToShootAction *>(pAction)->setTarget(pArmedGuy);
                break;
            case Action::kActTypeFire:
                static_cast<FireWeaponAction *>(pAction)->setTarget(pArmedGuy);
                break;
            default:
                break;
            }
        }
    }
    setCurrentActionWithSource(Action::kActionAlt);
}

PedInstance *PedInstance::agentChooseTarget(bool keepTarget) {
    // Former PlayerAgentBehaviourComponent::chooseTarget.
    if (!reactsToThreats()) {
        return nullptr;
    }
    TrackedThreats &threats = trackedThreats();
    WeaponInstance *pWeapon = selectedWeapon();
    if (!threats.isEmpty()) {
        selectShootingWeaponWithAmmoIfEmptyHanded();
        pWeapon = selectedWeapon();
    }
    if (pWeapon == nullptr || !pWeapon->canShoot() || pWeapon->ammoRemaining() == 0) {
        return nullptr;
    }
    PedInstance *pNearest = threats.nearest(this);
    if (pNearest != nullptr) {
        int distance = static_cast<int>(distanceToPosition(WorldPoint(pNearest->position())));
        if (distance > pWeapon->range()) {
            WeaponInstance *pBetter = selectBestShootingWeaponForDistance(distance);
            if (pBetter != nullptr) {
                pWeapon = pBetter;
            }
        }
    }
    PedInstance *pTarget = targetPerson();
    if (keepTarget && pTarget != nullptr && threats.contains(pTarget)
            && isCloseTo(pTarget, pWeapon->range())) {
        return pTarget;
    }
    Mission *pMission = g_missionCtrl.mission();
    if (pMission->isTacticalNetworkMember(this)) {
        // Members spread their fire over the threats that no other member engages.
        PedInstance *pOwn = targetPerson();
        std::vector<PedInstance *> others;
        for (PedInstance *pMember : pMission->tacticalNetwork()) {
            PedInstance *pThreat = pMember->targetPerson();
            if (pMember != this && pThreat != nullptr && pThreat != pOwn) {
                others.push_back(pThreat);
            }
        }
        return threats.firstNotEngagedWithin(pMission, this, pWeapon->range(), others);
    }
    return threats.firstWithin(this, pWeapon->range());
}

bool PedInstance::agentUpdateTarget(bool keepTarget) {
    PedInstance *pNewTarget = agentChooseTarget(keepTarget);
    if (pNewTarget == targetPerson()) {
        return false;
    }
    if (pNewTarget != nullptr) {
        agentEngage(pNewTarget);
    } else {
        agentDisengage();
    }
    return true;
}

void PedInstance::agentEngage(PedInstance *pTarget) {
    setTargetPerson(pTarget);
    stopAutonomousBurst();
    if (altAction_ == nullptr) {
        // No approach: the agent fires from where it stands.
        addToAltActions(new AimAction(pTarget));
        addToAltActions(new FireWeaponAction(pTarget, kShotAutonomous));
        addToAltActions(new ResetScriptedAction(Action::kActionAlt));
    } else {
        retargetAltActions(pTarget);
    }
    setCurrentActionWithSource(Action::kActionAlt);
}

void PedInstance::agentDisengage() {
    setTargetPerson(nullptr);
    // The target is gone (or dying): stop the autonomous burst at once.
    stopAutonomousBurst();
    // Player's agents have no default actions: the agent stands still once its
    // current shot, which cannot be interrupted, is over.
    setCurrentActionWithSource(Action::kActionDefault);
}

void PedInstance::agentSetAggressorAndWarnNetwork(PedInstance *pShooter) {
    Mission *pMission = g_missionCtrl.mission();
    trackedThreats().setAggressor(pMission, this, pShooter);
    if (!pMission->isTacticalNetworkMember(this)) {
        return;
    }
    for (PedInstance *pMember : pMission->tacticalNetwork()) {
        if (pMember != this) {
            pMember->behaviour().handleBehaviourEvent(Behaviour::kBehvEvtTeammateHit, this);
        }
    }
}

void PedInstance::agentCoverTeammate(PedInstance *pHitMember) {
    pHitMember->trackedThreats().rank(g_missionCtrl.mission(), pHitMember);
    if (pHitMember->reactsToThreats() && !pHitMember->isCarryingOutOrder()) {
        pHitMember->agentUpdateTarget(false);
    }
}

void PedInstance::agentTick(uint32_t elapsed, Mission *pMission) {
    // Former PlayerAgentBehaviourComponent::execute.
    if (targetPerson() != nullptr) {
        auto pAim = dynamic_cast<AimAction *>(findAltAction(Action::kActTypeAim));
        if (pAim != nullptr) {
            pAim->elapse(elapsed);
        }
    }
    trackedThreats().update(elapsed, pMission, this);

    if (isInVehicle()) {
        if (targetPerson() != nullptr) {
            stopAutonomousBurst();
            agentDisengage();
        }
        return;
    }
    if (isCarryingOutOrder()) {
        if (targetPerson() != nullptr) {
            stopAutonomousBurst();
        }
        setTargetPerson(nullptr);
        return;
    }
    agentUpdateTarget(true);
}

void PedInstance::agentEvent(const Behaviour::BehaviourEvent &event) {
    // Former PlayerAgentBehaviourComponent::handleBehaviourEvent (this ped owns it).
    if (!isOurAgent()) {
        return;
    }
    if (event.evtType == Behaviour::kBehvEvtTeammateHit) {
        agentCoverTeammate(event.pPed);
        return;
    }
    if (event.evtType != Behaviour::kBehvEvtHit || isDead() || isInVehicle()) {
        return;
    }
    auto pShooter = static_cast<ShootableMapObject *>(event.pCtxt);
    if (pShooter == nullptr) {
        return;
    }
    if (pShooter->nature() == kNaturePed) {
        auto pShooterPed = static_cast<PedInstance *>(pShooter);
        if (isThreat(pShooterPed)) {
            agentSetAggressorAndWarnNetwork(pShooterPed);
        }
    }
    if (isCarryingOutOrder()) {
        return;
    }
    if (!agentUpdateTarget(false) && targetPerson() != nullptr) {
        loseAim();
    }
}

void PedInstance::handleAnimationEnded() {
    // An action was waiting for the animation to finish
    if (currentAction_ && currentAction_->isWaitingForAnimation()) {
        // so continue action
        currentAction_->setRunning();
    }
    if (pUseWeaponAction_ && pUseWeaponAction_->isWaitingForAnimation()) {
        // so continue action
        pUseWeaponAction_->setRunning();
    }
}

void PedInstance::handleSelectedWeaponHasNoAmmo() {
    // when weapon is empty persuaded will drop weapon
    if (isPersuaded()) {
        // we should be able to suspend as by default it should be a follow action
        currentAction_->suspend(this);
        auto pDrop = new PutdownWeaponAction(0);
        pDrop->setWarnBehaviour(true);
        //
        pDrop->link(currentAction_);
        currentAction_ = pDrop;
    } else {
        // first deselect empty weapon
        WeaponInstance *pDeselectedWeapon = deselectWeapon();
        // selection was a shooting weapon so replace with the same type
        // or something else
        if (pDeselectedWeapon->canShoot()) {
            selectShootingWeaponWithSameTypeFirst(pDeselectedWeapon);
        } else if (pDeselectedWeapon->isInstanceOf(Weapon::EnergyShield)) {
            // Use another energy shield
            selectMedikitOrShield(Weapon::EnergyShield);
        } else if (pDeselectedWeapon->isInstanceOf(Weapon::MediKit)) {
            if (pSelectedWeaponBeforeMedikit_ != nullptr) {
                selectWeapon(pSelectedWeaponBeforeMedikit_);
                pSelectedWeaponBeforeMedikit_ = nullptr;
            }
        }
    }
}

/*!
 * Return true if :
 * - is not doing something that prevents him from using weapon
 * - is not already using a weapon
 * - weapon is usable (ie a shooting weapon or a medikit)
 */
bool PedInstance::canAddUseWeaponAction(WeaponInstance *pWeapon) {
    if (currentAction_ != nullptr && currentAction_->isExclusive()) {
        return false;
    }

    if (pUseWeaponAction_ != nullptr) {
        return false;
    }

    WeaponInstance *pWi = pWeapon != nullptr ? pWeapon : selectedWeapon();
    return pWi != nullptr && pWi->usesAmmo() && pWi->ammoRemaining() > 0;
}

bool PedInstance::isFiringAutonomously() {
    // The type of the action tells its class
    return pUseWeaponAction_ != nullptr && pUseWeaponAction_->type() == Action::kActTypeShoot &&
        static_cast<ShootAction *>(pUseWeaponAction_)->kind() == kShotAutonomous;
}

/*!
 * Terminate the current action of using weapon.
 */
void PedInstance::stopUsingWeapon() {
    if (isUsingWeapon()) {
        pUseWeaponAction_->stop();
    }
}

/*!
 * Terminate the current action of using weapon that shoots.
 */
void PedInstance::stopShooting() {
    if (isUsingWeapon()&& pUseWeaponAction_->type() == Action::kActTypeShoot) {
        // stop shooting in case of automatic shooting
        pUseWeaponAction_->stop();
    }
}

/*!
 * Terminate the shooting of the peds persuaded by this ped, when its shot or burst ends.
 */
void PedInstance::stopPersuadedPedsShooting() {
    for (PedInstance *pPersuaded : persuadedSet_) {
        pPersuaded->stopShooting();
    }
}

/*!
 * Update the ped's shooting target.
 * \param aimedPt New target position
 */
void PedInstance::updateShootingTarget(const WorldPoint &aimedPt) {
    if (pUseWeaponAction_->type() == Action::kActTypeShoot) {
        auto pShoot = dynamic_cast<ShootAction *>(pUseWeaponAction_);
        pShoot->setAimedAt(aimedPt);
    }
}

void PedInstance::retargetShooting(PedInstance *pTarget) {
    if (pUseWeaponAction_ == nullptr || pTarget == nullptr) {
        return;
    }
    WeaponInstance *pWeapon = selectedWeapon();
    if (pWeapon == nullptr) {
        return;
    }
    WorldPoint targetLocW(pTarget->position());
    targetLocW.z += pTarget->sizeZ() >> 1;
    adjustAimedPtWithRangeAndAccuracy(pWeapon->getClass(), &targetLocW);
    updateShootingTarget(targetLocW);
}

/*!
 * Returns the mean time between two shoots.
 * \param pWeapon The weapon used to shoot
 * \return Time to wait
 */
int PedInstance::getTimeBetweenShoots([[maybe_unused]] WeaponInstance *pWeapon) {
    // Original fn_S_PERSON_FOLLOW_AND_ATTACK (0x337b0): the cadence is the
    // `person[0x2c] = 50 - get_person_adrenlin(50)` tick timer (state 0xd,
    // WAIT_FOR_TIME). The fire animation is waited separately by the ShootAction;
    // the weapon's `reloadTime` is not part of the original cadence. A persuaded
    // ped has no timer of its own: it follows its owner (getAutonomousReactionDelay).
    return getAutonomousReactionDelay();
}

int PedInstance::getTimeBetweenAutonomousShots([[maybe_unused]] WeaponInstance *pWeapon) const {
    return getAutonomousReactionDelay();
}

/*!
 * Forces an agent to commit suicide.
 * If he's equiped with the good version of Mod Chest, he will
 * explode causing damage on nearby Peds and all his weapons will
 * be destroyed.
 * Else he dies alone leaving his weapons on the ground.
 */
void PedInstance::commitSuicide() {
    if (hasMinimumVersionOfMod(Mod::MOD_CHEST, Mod::MOD_V2)) {
        // Having a chest v2 makes agent explode
        Explosion::createExplosion(g_missionCtrl.mission(), this, 512.0, 16);
    } else {
        // else he just shoot himself
        DamageToInflict dit;
        dit.dtype = kDmgTypeBullet;
        dit.d_owner = this;
        // force damage value to agent health so he's killed at once
        dit.dvalue = kAgentMaxHealth;

        handleHit(dit);
    }
}

/*!
 * Energy Shield is activated when it is selected.
 * @return true if energy shield is activated
 */
bool PedInstance::isEnergyShieldActivated() {
    WeaponInstance *pWeapon = selectedWeapon();

    return pWeapon && pWeapon->isInstanceOf(Weapon::EnergyShield);
}

bool isOnScreen(int scrollX, int scrollY, int x, int y) {
    return x >= scrollX && y >= scrollY
            && x < scrollX + fs_eng::kScreenWidth - 129
            && y < scrollY + fs_eng::kScreenHeight;
}

bool getOnScreen(int scrollX, int scrollY, Point2D &scPt, const Point2D &tScPt) {
    bool off = false;

    // get x, y on screen
    while (!isOnScreen(scrollX, scrollY, scPt.x, scPt.y)) {
        if (abs(tScPt.x - scPt.x) != 0)
            scPt.x += (tScPt.x - scPt.x) / abs(tScPt.x - scPt.x);

        if (abs(tScPt.y - scPt.y) != 0)
            scPt.y += (tScPt.y - scPt.y) / abs(tScPt.y - scPt.y);

        off = true;
    }

    return off;
}

void PedInstance::showPath(int scrollX, int scrollY, fs_eng::FSColor color) {
    Point2D pedScPt;
    pMap_->tileToScreenPoint(pos_, &pedScPt);
    pedScPt.y = pedScPt.y - pos_.tz * fs_eng::Tile::kTileHeight/3 + fs_eng::Tile::kTileHeight/3;

    for (auto it = dest_path_.begin();
            it != dest_path_.end(); ++it) {
        TilePoint & d = *it;
        Point2D pathSp;
        pMap_->tileToScreenPoint(d, &pathSp);
        pathSp.y = pathSp.y - d.tz * fs_eng::Tile::kTileHeight/3 + fs_eng::Tile::kTileHeight/3;

        int ox = pathSp.x;
        int oy = pathSp.y;
        if (isOnScreen(scrollX, scrollY, pathSp.x, pathSp.y))
            getOnScreen(scrollX, scrollY, pedScPt, pathSp);
        else if (isOnScreen(scrollX, scrollY, pedScPt.x, pedScPt.y))
            getOnScreen(scrollX, scrollY, pathSp, pedScPt);
        else {
            pedScPt.x = pathSp.x;
            pedScPt.y = pathSp.y;
            continue;
        }

        g_System.drawLine(pedScPt.add(-scrollX + 129, - scrollY),
                            pathSp.add(- scrollX + 129, - scrollY), color);
        g_System.drawLine(pedScPt.add(-scrollX + 129 -1, - scrollY),
                            pathSp.add(- scrollX + 129 -1, - scrollY), color);
        /* g_System.drawLine(pedScPt.x - scrollX + 129 - 1, pedScPt.y - scrollY,
                pathSp.x - scrollX + 129 - 1, pathSp.y - scrollY, cl); */
        g_System.drawLine(pedScPt.add(-scrollX + 129, - scrollY- 1),
                            pathSp.add(- scrollX + 129, - scrollY -1), color);
        /* g_Sg_System.drawLine(pedScPt.x - scrollX + 129, pedScPt.y - scrollY - 1,
                pathSp.x - scrollX + 129, pathSp.y - scrollY - 1, cl); */
        g_System.drawLine(pedScPt.add(-scrollX + 129 - 1, - scrollY- 1),
                            pathSp.add(- scrollX + 129 - 1, - scrollY -1), color);
        /* g_System.drawLine(pedScPt.x - scrollX + 129 - 1, pedScPt.y - scrollY - 1,
                pathSp.x - scrollX + 129 - 1, pathSp.y - scrollY - 1, cl); */

        pedScPt.x = ox;
        pedScPt.y = oy;
    }
}

/*!
 * Play a stand or walk animation whether the ped is moving or not and depending
 * on the selected weapon. 
 */
void PedInstance::playStandOrWalkAnimation() {
    Weapon::WeaponAnimIndex weapon_idx =
        selectedWeapon() ? selectedWeapon()->index() : Weapon::Unarmed_Anim;
    // The walking animation follows the action state, not `speed_`: the faithful
    // movement (gotoPointStep/stepToward/stepAlongHeading) does not go through
    // the removed A* path that used to set `speed_`. `synchDrawnAnimWithActionState`
    // only calls this for the standing/walking states, so `state_` is the
    // authority.
    if (state_ == kPedActionStateWalking) {
        animationPlayer_->play(animations_.walkAnimations[weapon_idx]);
    } else {
        animationPlayer_->play(animations_.standAnimations[weapon_idx]);
    }
}

void PedInstance::playStandAndShootAnimation() {
    Weapon::WeaponAnimIndex weapon_idx =
        selectedWeapon() ? selectedWeapon()->index() : Weapon::Unarmed_Anim;
    animationPlayer_->play(animations_.standShootAnimations[weapon_idx]);
}

void PedInstance::playWalkAndShootAnimation() {
    Weapon::WeaponAnimIndex weapon_idx =
        selectedWeapon() ? selectedWeapon()->index() : Weapon::Unarmed_Anim;
    animationPlayer_->play(animations_.walkShootAnimations[weapon_idx]);
}

void PedInstance::playPickupOrDropAnimation() {
    animationPlayer_->play(animations_.pickAnimation);
}

void PedInstance::playHitAnimation() {
    animationPlayer_->play(animations_.hitAnimation);
}

void PedInstance::playDyingAnimation() {
    animationPlayer_->play(animations_.dyingAnimation);
}

void PedInstance::playDeadAnimation() {
    animationPlayer_->play(animations_.deadAnimation);
}

void PedInstance::playVaporizeAnimation() {
    animationPlayer_->play(animations_.vaporizeAnimation);
}

void PedInstance::playDeadAgentAnimation() {
    animationPlayer_->play(animations_.deadAgentAnimation);
}

void PedInstance::playWalkBurnAnimation() {
    animationPlayer_->play(animations_.walkBurnAnimation);
}

void PedInstance::playDyingBurnAnimation() {
    animationPlayer_->play(animations_.dyingBurnAnimation);
}

void PedInstance::playSmokeBurnAnimation() {
    animationPlayer_->play(animations_.smokeBurnAnimation);
}

void PedInstance::playDeadBurnAnimation() {
    animationPlayer_->play(animations_.deadBurnAnimation);
}

void PedInstance::playPersuadedAnimation() {
    animationPlayer_->play(animations_.persuadedAnimation);
}

void PedInstance::draw(const Point2D &screenPos) {

    // ensure on map; skip objects hidden behind the side panel (x<110, y<kScreenHeight)
    // but allow drawing in the area below the panel that becomes visible at larger game heights
    if (screenPos.y < 0 || !isDrawable())
        return;
    if (screenPos.x < 110 && screenPos.y < fs_eng::kScreenHeight)
        return;

    Weapon::WeaponAnimIndex weapon_idx =
        selectedWeapon() ? selectedWeapon()->index() : Weapon::Unarmed_Anim;
    Point2D posWithOffs = addOffs(screenPos);

    if (animationPlayer_->isCurrentAnimation(animations_.standAnimations[weapon_idx])) {
        animationPlayer_->draw(posWithOffs, getDiscreteDirection());
    } else if (animationPlayer_->isCurrentAnimation(animations_.walkAnimations[weapon_idx])) {
        animationPlayer_->draw(posWithOffs, getDiscreteDirection());
    } else if (animationPlayer_->isCurrentAnimation(animations_.standShootAnimations[weapon_idx])) {
        animationPlayer_->draw(posWithOffs, getDiscreteDirection());
    } else if (animationPlayer_->isCurrentAnimation(animations_.walkShootAnimations[weapon_idx])) {
        animationPlayer_->draw(posWithOffs, getDiscreteDirection());
    } else if (animationPlayer_->isCurrentAnimation(animations_.hitAnimation)) {
        // There are only 4 animations for hit
        animationPlayer_->draw(posWithOffs, getDiscreteDirection(4));
    } else if (animationPlayer_->isCurrentAnimation(animations_.vaporizeAnimation)) {
        // There are only 4 animations for vaporized
        animationPlayer_->draw(posWithOffs, getDiscreteDirection(4));
    } else {
        animationPlayer_->draw(posWithOffs, 0);
    }
}

void PedInstance::drawSelectorAnim(const Point2D &screenPos) {

    Weapon::WeaponAnimIndex weapon_idx =
        selectedWeapon() ? selectedWeapon()->index() : Weapon::Unarmed_Anim;

    if (animationPlayer_->isCurrentAnimation(animations_.standAnimations[weapon_idx])) {
        animationPlayer_->draw(screenPos, getDiscreteDirection());
    } else if (animationPlayer_->isCurrentAnimation(animations_.walkAnimations[weapon_idx])) {
        animationPlayer_->draw(screenPos, getDiscreteDirection());
    } else if (animationPlayer_->isCurrentAnimation(animations_.standShootAnimations[weapon_idx])) {
        animationPlayer_->draw(screenPos, getDiscreteDirection());
    } else if (animationPlayer_->isCurrentAnimation(animations_.walkShootAnimations[weapon_idx])) {
        animationPlayer_->draw(screenPos, getDiscreteDirection());
    } else if (animationPlayer_->isCurrentAnimation(animations_.hitAnimation)) {
        // There are only 4 animations for hit
        animationPlayer_->draw(screenPos, getDiscreteDirection(4));
    } else if (animationPlayer_->isCurrentAnimation(animations_.vaporizeAnimation)) {
        // There are only 4 animations for vaporized
        animationPlayer_->draw(screenPos, getDiscreteDirection(4));
    } else {
        animationPlayer_->draw(screenPos, 0);
    }
}

/*!
 * Called before a weapon is selected to check if weapon can be selected.
 * \param wi The weapon to select
 */
bool PedInstance::canSelectWeapon(WeaponInstance *pNewWeapon) {
    if (pNewWeapon->isInstanceOf(Weapon::MediKit)) {
        // we cas use medikit only if ped is hurt
        return health() != startHealth() &&
            canAddUseWeaponAction(pNewWeapon);
    } else if (pNewWeapon->isInstanceOf(Weapon::EnergyShield)) {
        return canAddUseWeaponAction(pNewWeapon);
    }

    return WeaponHolder::canSelectWeapon(pNewWeapon);
}

/*!
 * Called when a weapon has been deselected.
 * \param wi The deselected weapon
 */
void PedInstance::handleWeaponDeselected(WeaponInstance * wi) {
    if (wi->isInstanceOf(Weapon::Persuadatron)) {
        behaviour_.handleBehaviourEvent(Behaviour::kBehvEvtPersuadotronDeactivated);
    } else if (wi->canShoot() && (type_ != kPedTypePolice || isPersuaded())) {
        // don't warn if ped is police to limit calls
        EventManager::fire<ShootingWeaponSelectedEvent>(this, false);
    }
    // Update animation
    playStandOrWalkAnimation();
}

/*!
 * Called when a weapon has been selected.
 * \param wi The selected weapon
 * \param previousWeapon The previous selected weapon (can be null if no weapon was selected)
 */
void PedInstance::handleWeaponSelected(WeaponInstance * wi, WeaponInstance * previousWeapon) {
    switch(wi->getClass()->getType()) {
    case Weapon::EnergyShield:
        addActionUseEnergyShield(wi);
        playStandOrWalkAnimation();
        break;
    case Weapon::MediKit:
        if (previousWeapon != nullptr &&
            previousWeapon->getClass()->canShoot() &&
            previousWeapon->ammoRemaining() > 0) {
            pSelectedWeaponBeforeMedikit_ = previousWeapon;
        }
        addActionUseMedikit(wi);
        break;
    case Weapon::Persuadatron:
        behaviour_.handleBehaviourEvent(Behaviour::kBehvEvtPersuadotronActivated);
        break;
    default:
        if (wi->canShoot()) {
            playStandOrWalkAnimation();
        }
        break;
    }

    if (type_ != kPedTypePolice || isPersuaded()) {
        if ((previousWeapon == nullptr || !previousWeapon->canShoot()) && selectedWeapon()->canShoot()) {
            // alert if the ped shows a shooting weapon and either was not holding anything or a non shooting weapon
            EventManager::fire<ShootingWeaponSelectedEvent>(this, true);
        } else if (previousWeapon != nullptr && previousWeapon->canShoot() && !selectedWeapon()->canShoot()) {
            // or alert if ped go from a shooting weapon to a no shooting weapon like the persuadotron
            EventManager::fire<ShootingWeaponSelectedEvent>(this, false);
        }
    }
}

/*!
 * Called when a mod has been added/upgraded.
 * \param pNewMod The added mod
 */
void PedInstance::handleModAdded(Mod *pNewMod) {
    if (type_ != kPedTypeAgent) {
        FSERR(Log::k_FLG_GAME, "PedInstance", "handleModAdded", ("Mod has been added to a non agent Ped"))
        return;
    }

    if (pNewMod->getType() == Mod::MOD_LEGS) {
        updateMaxSpeed();
    }
}

/*!
 * Called when all mods have been removed.
 */
void PedInstance::handleModsCleared() {
    updateMaxSpeed();
}

/*!
 * Drops the weapon at given index on the ground.
 * \param index Index of weapon in the agent inventory.
 * \return the instance of dropped weapon
 */
WeaponInstance * PedInstance::dropWeapon(uint8_t index) {
    if (isWeaponSelected(weapon(index))) {
        stopUsingWeapon();
    }
    WeaponInstance *pWeapon = removeWeaponAtIndex(index);

    if(pWeapon) {
        pWeapon->setMap(map());
        pWeapon->setDrawable(true);
        pWeapon->setPosition(pos_);
        g_missionCtrl.mission()->addWeaponToGround(pWeapon);
    }

    return pWeapon;
}

/*!
 * Drop all the ped's weapons on the ground around him.
 * \return void
 *
 */
void PedInstance::dropAllWeapons() {
    while (!weapons_.empty()) {
        WeaponInstance *w = dropWeapon(0);

        // randomizing location for drop
        int ox = fs_utl::Random::nextU(256);
        int oy = fs_utl::Random::nextU(256);
        w->setPosition(pos_.tx, pos_.ty, pos_.tz, ox, oy);
        w->adjustPositionForSlope();
    }
}

bool PedInstance::pickupWeapon() {
    return state_ == kPedActionStatePickUp;
}

Vehicle *PedInstance::inVehicle() const {
    return in_vehicle_;
}

void PedInstance::putInVehicle(Vehicle * pVehicle)
{
    setDrawable(false);
    in_vehicle_ = pVehicle;
}

void PedInstance::leaveVehicle() {
    setDrawable(true);
    setPosition(in_vehicle_->position());
    in_vehicle_ = nullptr;
}

bool PedInstance::isFollowing() {
    if (currentAction_) {
        Action::ActionType type = currentAction_->type();
        return type == Action::ActionType::kActTypeFollow ||
            type == Action::ActionType::kActTypeFollowToShoot;
    }

    return false;
}

/*!
 * Return the damage after applying reduction of Mod protection.
 * @param damage Damage description
 * @return True if Ped has died due to damage received
 */
bool PedInstance::takeDamage(DamageToInflict &damage) {
    if (damage.dtype == kDmgTypeBullet) {
        // Each projectile costs one health point, and chest armour gives a
        // chance to absorb it entirely (penetration probability 1/2, 1/4 or
        // 1/6 for mod versions V1, V2 and V3).
        int divisor = getBulletArmourDivisor();
        int projectiles = damage.hitCount > 0 ? damage.hitCount : 1;
        for (int i = 0; i < projectiles; i++) {
            if (fs_utl::Random::nextU(static_cast<uint32_t>(divisor)) == 0) {
                decreaseHealth(1);
            }
        }
        return isDead();
    }

    if (damage.dtype == kDmgTypeExplosion || damage.dtype == kDmgTypeLaser
            || damage.dtype == kDmgTypeCollision) {
        // Explosions, lasers and vehicle collisions share the same model: they
        // are lethal unless the chest armour absorbs most of it. Armour levels
        // 0 and 1 die instantly, level 2 loses 8 points and level 3 loses 4.
        int level = getChestArmourLevel();
        if (level < 2) {
            setHealth(0);
        } else if (level == 2) {
            decreaseHealth(8);
        } else {
            decreaseHealth(4);
        }
        return isDead();
    }

    if (damage.dtype == kDmgTypeBurn) {
        // Fire is lethal with no chest armour, and loses 8, 4 or 2 points for
        // armour levels 1, 2 and 3.
        static const int kFireDamage[4] = {0, 8, 4, 2};
        int level = getChestArmourLevel();
        if (level == 0) {
            setHealth(0);
        } else {
            decreaseHealth(kFireDamage[level]);
        }
        return isDead();
    }

    // Every combat damage type is handled above, and persuasion is applied by
    // PersuadedHitAction. Any other type causes no health loss, like the
    // original handlers.
    return isDead();
}

/*!
 * Method called when object is hit by a weapon shot.
 * \param d Damage description
 */
void PedInstance::handleHit(DamageToInflict &d) {
    if (canTakeAction(Action::kActTypeHit)) {
        insertHitAction(d);

        // Alert behaviour
        if (hasHostileCombat() && d.d_owner != nullptr
                && d.d_owner->nature() == kNaturePed) {
            hostileHitBy(static_cast<PedInstance *>(d.d_owner));
        }
        behaviour_.handleBehaviourEvent(Behaviour::kBehvEvtHit, d.d_owner);
        return;
    }

    // The ped is already reacting to a hit, so no new reaction is inserted, but
    // the damage still applies: in the original every projectile reduces health
    // regardless of the current animation, otherwise a burst would be absorbed
    // by the flinch.
    if (isAlive() && takeDamage(d)) {
        handleDeath(d);
    }
}


/*!
 * This method do all things when a ped dies
 * @param damage The damage that caused the death 
 */
void PedInstance::handleDeath(const DamageToInflict &damage) {
    clearDestination();
    
    switch (damage.dtype) {
        case kDmgTypeBullet:
            dropAllWeapons();
            if (damage.d_owner == this) {
                // It's a suicide by bullet so fall down
                playDyingAnimation();
            } else {
                playDeadAnimation();
            }
            break;
        case kDmgTypeLaser:
            if (is_our_) {
                playDeadAgentAnimation();
                dropAllWeapons();
            } else {
                setDrawable(false);
            }
            break;
        case kDmgTypeExplosion:
        case kDmgTypeBurn:
            // weapons are dropped only if ped had enough protection or don't die by suicide
            if (hasMinimumVersionOfMod(Mod::MOD_CHEST, Mod::MOD_V2) && damage.d_owner != this) {
                dropAllWeapons();
            } else {
                playDeadBurnAnimation();
            }
            break;
        case kDmgTypeCollision:
            // Hit by a vehicle (fn_S_PERSON_HIT_BY_VEHICLE 0x32f60): the ped is
            // flown back and dies with the normal death animation.
            dropAllWeapons();
            playDeadAnimation();
            break;
        default:
            FSERR(Log::k_FLG_GAME, "PedInstance", "handleDeath", ("Unhandled damage type: %d\n", damage.dtype))
    }

    updatePersuadedRelations(g_missionCtrl.mission()->getSquad());

    // send an event to alert agent died
    if (isOurAgent()) {
        EventManager::fire<AgentDiedEvent>(this);
    }
}

bool PedInstance::isHitByBullet() {
    if (isState(kPedActionStateHit)) {
        return dynamic_cast<RecoilHitAction *>(currentAction_) != nullptr;
    }

    return false;
}

/*!
 * Initiate the amount, depend and effect level for a given type of IPA.
 * Levels passed to this method should come from original values and will be transformed into pourcentage.
 * @param type The type of IPA to init for this ped
 * @param amount The amount level
 * @param depend The depend level
 * @param effect The effect level
 */
void PedInstance::initAllLevelsForIPAType(IPAStim::IPAType type, uint8_t amount, uint8_t depend, uint8_t effect) {
    switch (type)
    {
    case IPAStim::IPAType::Adrenaline:
        adrenaline_.setLevels256(amount, depend, effect);
        break;
    case IPAStim::IPAType::Perception:
        perception_.setLevels256(amount, depend, effect);
        break;
    case IPAStim::IPAType::Intelligence:
        intelligence_.setLevels256(amount, depend, effect);
        break;
    default:
        break;
    }
}


/*!
 * Set amount for given IPA.
 * @param ipaType The type of IPA
 * @param percentage The amount expressed as a percentage
 */
void PedInstance::setIPAAmount(IPAStim::IPAType ipaType, uint8_t percentage) {
    switch(ipaType) {
        case IPAStim::Adrenaline:
            adrenaline_.setAmount(percentage);
            break;
        case IPAStim::Perception:
            perception_.setAmount(percentage);
            break;
        case IPAStim::Intelligence:
            intelligence_.setAmount(percentage);
            break;
    }
}

void PedInstance::updateAllIPA(uint32_t elapsed) {
    // Original adjust_bar_levels (0x2fae0) runs once per tick; the game loop and
    // the test scenario pass the fixed simulation step. Accumulate so a
    // fine-grained caller still ticks at the original ~70 Hz cadence.
    ipaAccumulator_ += elapsed;
    while (ipaAccumulator_ >= Mission::kSimulationTickMs) {
        ipaAccumulator_ -= Mission::kSimulationTickMs;
        adjustBarLevels();
    }
}

void PedInstance::adjustBarLevels() {
    // Original adjust_bar_levels (0x2fae0).
    auto counter = static_cast<uint8_t>(ipaCounter_ + 1);
    ipaCounter_ = counter;
    // A very low adrenaline effect makes the shared counter wrap every 8 ticks.
    if (adrenaline_.effect256() < 10) {
        counter &= 0x7;
        ipaCounter_ = counter;
    }

    // Health tick: a living agent heals on the Chest version period (128/64/32
    // ticks for V1/V2/V3), up to the agent max health.
    if (type_ == kPedTypeAgent && health() >= 0 && health() < kAgentMaxHealth) {
        switch (getModVersionBits(Mod::MOD_CHEST)) {
            case 1: if ((counter & 0x7f) == 0) increaseHealth(1); break;
            case 2: if ((counter & 0x3f) == 0) increaseHealth(1); break;
            case 3: if ((counter & 0x1f) == 0) increaseHealth(1); break;
            default: break;
        }
    }

    // Each bar's rate comes from its linked mod version (Heart/Brain/Eyes).
    adrenaline_.adjustBar(counter,
        static_cast<uint8_t>(getModVersionBits(Mod::MOD_HEART)));
    intelligence_.adjustBar(counter,
        static_cast<uint8_t>(getModVersionBits(Mod::MOD_BRAIN)));
    perception_.adjustBar(counter,
        static_cast<uint8_t>(getModVersionBits(Mod::MOD_EYES)));
}

int PedInstance::getPersonStat(int v, int base, int cur) {
    // Original get_person_* (0x30060 / 0x300c0 / 0x30120).
    int diff = cur - base;
    if (diff == 0) {
        return 0;
    }
    if (diff < 0) {
        return base == 0 ? 0 : v * diff / base;
    }
    return v * diff / (255 - base);
}

int PedInstance::getPersonAdrenaline(int v) const {
    return getPersonStat(v, adrenaline_.dependency256(),
        adrenaline_.effect256());
}

int PedInstance::getPersonIntelligence(int v) const {
    return getPersonStat(v, intelligence_.dependency256(),
        intelligence_.effect256());
}

int PedInstance::getPersonPerception(int v) const {
    return getPersonStat(v, perception_.dependency256(),
        perception_.effect256());
}

int PedInstance::applyIPA(int baseValue, const IPAStim &ipa,
        bool largerIsBetter) const {
    int delta = getPersonStat(baseValue, ipa.dependency256(),
        ipa.effect256());
    return largerIsBetter ? baseValue + delta : baseValue - delta;
}

int PedInstance::getPersonSpeed(int arg, int flags, int legsBits,
        int weaponsWeight, int adrBase, int adrCur) {
    // Original get_person_speed (0x30180).
    bool agentPath = (flags & 0x1002) != 0;
    int effectiveArg = arg;
    if (agentPath) {
        int base = 10000 * (legsBits >> 3) + 1000 - weaponsWeight;
        if (base < 0) {
            // Overloaded: reduce the speed stat before the adrenaline scaling.
            effectiveArg = (1000 - std::abs(base)) * arg / 1000;
            if (effectiveArg < 0x10) {
                effectiveArg = 0x10;
            }
        }
    }
    int speed = getPersonStat(effectiveArg, adrBase, adrCur);
    int floor = agentPath ? 0x10 : 0xc;
    if (speed < floor) {
        speed = floor;
    }
    return speed;
}

int PedInstance::newStatePerson() {
    // Original new_state_person (0x30250).
    int next = nextStatePerson_;
    if (next == currentStatePerson_ || next == 0) {
        if (isPersuaded()) {
            next = 0x1e;  // PERSUADED
        } else if (walks_ || isState(kPedActionStateWalking)) {
            next = 0x1d;  // WANDER
        } else if (defaultAction_ != nullptr) {
            next = 0x01;  // NEXT_COMMAND
        } else {
            next = 0x00;  // STAND
        }
    }
    currentStatePerson_ = next;
    return currentStatePerson_;
}

int PedInstance::movementStep() {
    // Original get_person_speed applied to this ped's data. `init_players_people`
    // overwrites our agents' speed stat from the Legs mod (0x28/0x30/0x38/
    // 0x40); all other peds keep the level file value (usually 0x20).
    int speedStat = speedStat_;
    if (isOurAgent()) {
        speedStat = 0x28 + (getLegsModBits() >> 3) * 8;
    }
    int flags = type_ == kPedTypeAgent ? 0x1002 : 0;
    return getPersonSpeed(speedStat, flags, getLegsModBits(),
        weaponsInWeight(), adrenaline_.dependency256(),
        adrenaline_.effect256());
}

bool PedInstance::initMovementToDestination([[maybe_unused]] Mission *m,
        [[maybe_unused]] const TilePoint &destinationPt) {
    // Peds move with the original cursor primitives (gotoPointStep/stepToward);
    // there is no planned path. Kept to satisfy ShootableMovableMapObject.
    return false;
}

bool PedInstance::doMove([[maybe_unused]] uint32_t elapsed) {
    return false;
}

bool PedInstance::gotoPointStep(Mission *pMission, const WorldPoint &destW, int hugTimer) {
    // Original person_goto (0x2fc10) + person_colide (0x2fc70), then the
    // fn_S_PERSON_GOTO_POINT step. The cursor is the port's own position.
    WorldPoint pos(position());
    int dx = destW.x - pos.x;
    int dy = destW.y - pos.y;
    const int step = movementStep();
    const bool forcePoint1 = walkProbeUsesPoint1();
    if (movement::getDist(dx, dy) <= step) {
        // goto_point moved the cursor exactly by (dx, dy) and returned -1.
        stopHug();
        int z = pos.z;
        movement::personColide(pMission, this, pos.x + dx, pos.y + dy, z);
        return true;
    }

    // While blocked, the original enters the HUG_RIGHT/HUG_LEFT state
    // (`person[0x19]` 0x0e/0x0f) and `do_a_hug` (0x30cc0) drives the slide for
    // several ticks before GOTO resumes. Re-deciding the wall direction every
    // tick instead makes the ped wiggle at the wall.
    if (isHugging()) {
        if (!movement::doAHug(pMission, this, step, hugOffset_, destW)) {
            stopHug();
            return false;
        }
        WorldPoint cursor = pos;
        movement::gotoAngle(cursor, step, static_cast<uint8_t>(direction()));
        int z = cursor.z;
        movement::personColide(pMission, this, cursor.x, cursor.y, z);
        return false;
    }

    int heading = movement::getAngle(dx, dy);
    // The original `person_goto` (0x2fc10) stores the target heading on the
    // person before the collision test, so `decide_on_hug_direction` quantizes
    // it (not the previous heading).
    setDirection(heading);
    if (!movement::canWalkInDirection(pMission, pos, step,
            static_cast<uint8_t>(heading), forcePoint1)) {
        auto newHeading = static_cast<uint8_t>(heading);
        int side = movement::decideOnHugDirection(pMission, this, step, hugTimer, destW, newHeading);
        setDirection(newHeading);
        if (side != 0) {
            // A wall was found: enter the HUG state and stay put this tick, as
            // the original does after `decide_on_hug_direction`.
            startHug(side == 0x0e ? -0x40 : 0x40);
            return false;
        }
        // Fully blocked: the original moves directly along the jittered
        // heading, staying in GOTO.
        heading = newHeading;
    }
    WorldPoint cursor = pos;
    movement::gotoAngle(cursor, step, static_cast<uint8_t>(heading));
    setDirection(heading);
    int z = cursor.z;
    movement::personColide(pMission, this, cursor.x, cursor.y, z);
    return false;
}

namespace {
/*!
 * The person states whose vtable_31244 entry is func_3135f, i.e. the states
 * that run the column-type (drown / walk-off-road) check in person_on_block:
 * 0x00..0x08, 0x16..0x1b, 0x1d, 0x1f, 0x20 and 0x23.
 */
bool isWalkingStateForOnBlock(int state) {
    return state <= 0x08
            || (state >= 0x16 && state <= 0x1b)
            || state == 0x1d || state == 0x1f || state == 0x20 || state == 0x23;
}
}  // namespace

void PedInstance::personOnBlock(Mission *pMission) {
    // Original person_on_block (0x31340): `move_people` (0x34110) dispatches
    // `person[0x19]` through vtable_31244. Only the walking states reach
    // func_3135f, which looks the column type up at (x, y, z - 1) and jumps
    // through jpt_313DF: a road type (6..9, 0x0b) runs the func_3140e road
    // reaction, type 0x0A (kWall / no ground) runs func_313e7 (DROWN).
    if (isInVehicle()) {
        return;
    }
    if (!isWalkingStateForOnBlock(currentStatePerson_)) {
        return;
    }
    WorldPoint pos(position());
    const int type = movement::tileTypeAt(pMission, pos.x, pos.y, pos.z - 1);

    if (type == 0x0A) {
        // func_313e7: DROWN (state 0x21), quantity -1.
        setHealth(-1);
        currentStatePerson_ = kPersonStateDrown;
        nextStatePerson_ = 0;
        playDyingAnimation();
        return;
    }

    const bool isRoad = (type >= 0x06 && type <= 0x09) || type == 0x0b;
    if (!isRoad) {
        return;
    }

    // func_3140e: step off the road when a car is coming.
    if (isDead() || currentStatePerson_ == kPersonStateWalkOffRoad) {
        return;
    }
    if (!movement::checkForOnComingCars(pMission, pos.x, pos.y, pos.z)) {
        return;
    }
    // person[0x5b] keeps the previous heading, person[0x1a] takes the exit one.
    setRoadDirection(direction());
    setDirection(movement::decideRoadExitDirection(pMission, pos.x, pos.y, pos.z));
    setNextStatePerson(kPersonStateWalkOffRoad);
}

int PedInstance::stepAlongHeading(Mission *pMission, int heading, int maxStep) {
    WorldPoint pos(position());
    int step = movementStep();
    if (maxStep > 0 && step > maxStep) {
        step = maxStep;
    }
    if (step <= 0) {
        return 0;
    }
    const bool forcePoint1 = walkProbeUsesPoint1();
    if (!movement::canWalkInDirection(pMission, pos, step,
            static_cast<uint8_t>(heading), forcePoint1)) {
        auto newHeading = static_cast<uint8_t>(heading);
        movement::quickDecideOnHugDirection(pMission, pos, step,
            static_cast<uint8_t>(heading), newHeading, forcePoint1);
        heading = newHeading;
    }
    WorldPoint cursor = pos;
    movement::gotoAngle(cursor, step, static_cast<uint8_t>(heading));
    setDirection(static_cast<uint8_t>(heading));
    int z = cursor.z;
    movement::personColide(pMission, this, cursor.x, cursor.y, z);
    WorldPoint newPos(position());
    return movement::getDist(newPos.x - pos.x, newPos.y - pos.y);
}

void PedInstance::stepToward(Mission *pMission, const WorldPoint &destW, int hugTimer) {
    // fn_S_PERSON_FOLLOW_AND_ATTACK: face the target, step the speed stat along
    // the heading and hug on collision (goto_angle + person_colide, no arrival).
    WorldPoint pos(position());
    const int step = movementStep();
    int heading = movement::getAngle(destW.x - pos.x, destW.y - pos.y);
    const bool forcePoint1 = walkProbeUsesPoint1();
    if (!movement::canWalkInDirection(pMission, pos, step,
            static_cast<uint8_t>(heading), forcePoint1)) {
        auto newHeading = static_cast<uint8_t>(heading);
        movement::decideOnHugDirection(pMission, this, step, hugTimer, destW, newHeading);
        heading = newHeading;
    }
    WorldPoint cursor = pos;
    movement::gotoAngle(cursor, step, static_cast<uint8_t>(heading));
    setDirection(heading);
    int z = cursor.z;
    movement::personColide(pMission, this, cursor.x, cursor.y, z);
}

/*!
 * Triggers Panic Mode: the amount of each IPA level is pushed to the maximum.
 * Nothing else changes, levels then evolve under the normal rules.
 */
void PedInstance::triggerPanicMode() {
    if (isDead()) {
        return;
    }

    adrenaline_.setAmount(IPAStim::kMaxAmount);
    perception_.setAmount(IPAStim::kMaxAmount);
    intelligence_.setAmount(IPAStim::kMaxAmount);
}

/*!
 * Recomputes the max speed as the speed baseline given by the Legs mod.
 * IPA and load penalty are applied dynamically in applySpeedModifier().
 * Called whenever the Legs mod changes.
 */
void PedInstance::updateMaxSpeed() {
    float speed_new = static_cast<float>(baseMaxSpeed_) * getLegsSpeedFactor();

    setMaxSpeed(static_cast<int>(speed_new));
}

/*!
 * @brief Applies the inventory weight penalty to a speed.
 * @param speed The speed before the penalty
 * @return The speed halved when overloaded, a fixed speed when heavily overloaded
 */
float PedInstance::applyLoadPenalty(float speed) {
    int weight_max = getMaxWeight();
    int weight_inv = getInventoryWeight();

    if (weight_inv > weight_max) {
        if (weight_inv / weight_max > 1)
            return static_cast<float>(kAgentMaxSpeedWithOverweight);
        return speed / 2;
    }

    return speed;
}

/*!
 * Movement speed calculated from the (already Legs adjusted) max speed,
 * further modified dynamically by panic, ipa, persuasion and inventory weight.
 */
int PedInstance::applySpeedModifier(int speed) {
    if (isInPanic()) {
        return 256;
    }

    int speed_new = speed;

    if (type_ == kPedTypeAgent) {
        // Faithful get_person_*: an Adrenaline boost increases the speed.
        speed_new = applyIPA(speed_new, adrenaline_, true);
    }

    if (isPersuaded()) {
        speed_new = owner_->applyIPA(speed_new, owner_->adrenaline_, true);
    }

    return static_cast<int>(applyLoadPenalty(speed_new));
}

/*!
 * Adds a little imprecision to the aimed point. Precision depends
 * on the weapon used, the ped's mods and IPA levels.
 * \param pWeaponClass The type of weapon used to shoot
 * \param aimedPt Where the player has clicked on the map. This point
 * will be updated to reflect the influence of precision.
 */
void PedInstance::adjustAimedPtWithRangeAndAccuracy(Weapon *pWeaponClass, WorldPoint *pAimedLocW) {
    // 1- Adjust Range
    WorldPoint originLocW(pos_);
    if (originLocW.z > (pMap_->maxTz() - 1) * 128)
        return;

    if (pAimedLocW->z > (pMap_->maxTz() - 1) * 128)
        return;

    double d = distanceToPosition(*pAimedLocW);

    if (d == 0)
        return;

    double maxr =  pWeaponClass->range();
    if (d >= maxr) {
        // weapon's range is less than the distance to aimed point
        // so compute new aimed point that is clipped by the range
        double dist_k = maxr / d;
        pAimedLocW->x = originLocW.x + (int)((pAimedLocW->x - originLocW.x) * dist_k);
        pAimedLocW->y = originLocW.y + (int)((pAimedLocW->y - originLocW.y) * dist_k);
        pAimedLocW->z = originLocW.z + (int)((pAimedLocW->z - originLocW.z) * dist_k);
    }

    // 2- Adjust Accuracy
    // Multi-projectile weapons (shotgun, minigun) get their spread from
    // InstantImpactShot::diffuseImpact(), one deviation per projectile.
    // Applying the aim deviation again here would widen the pattern twice.
    if (pWeaponClass->impactsPerAmmo() <= 1) {
        // Original move_weapons (0x3a970): the heading is offset by the absolute
        // deviation `15 - get_person_perception(p, 15)` in 0..255 angle units.
        *pAimedLocW = computeHeadingDeviation(originLocW, *pAimedLocW,
            getAccuracyDeviation());
    }
}

int PedInstance::getAccuracyDeviation() const {
    // Original move_weapons (0x3a970): deviation = 15 - get_person_perception(p, 15).
    // A neutral Perception level gives the full deviation, a boost reduces it.
    int deviation = 15 - getPersonPerception(15);
    return deviation < 0 ? 0 : deviation;
}

int PedInstance::getPerceptionRange() const {
    const int weaponRange = bestShootingWeaponRange();
    if (type_ != kPedTypeAgent) {
        // Original fn_S_PERSON_GUARD_AREA (0x33120): the guard computes the
        // range in tiles (`data_5a6c2[sub_type] >> 8`), scales it by Perception
        // and converts back to world units (`<< 8`). This is lossier than
        // func_318fe (agents), which scales the full weapon range directly;
        // guards are not twice as far-seeing.
        const int range = getPersonPerception(weaponRange >> 8) << 8;
        return range < 0 ? 0 : range;
    }

    // Original func_318fe (person_intel): the range is the Perception-scaled
    // range of the best held shooting weapon (choose_best_weapon), not of the
    // currently selected weapon. It is 0 when the ped holds no shooting weapon.
    const int range = getPersonPerception(weaponRange);
    return range < 0 ? 0 : range;
}

int PedInstance::getNumberOfThreatsTracked() const {
    // The original has no per-agent threat limit: `person_intel` scans every
    // visible person on each tick. Return a value large enough to keep them all.
    return kUnlimitedThreatsTracked;
}

int PedInstance::getDetectionRange() {
    // The detection range is the Perception-scaled best held weapon range for
    // every ped (func_318fe for agents, GUARD_AREA 0x33120 for guards).
    return getPerceptionRange();
}

int PedInstance::getScanInterval() const {
    // The original's `person_intel` sensor runs every tick (there is no
    // per-agent scan interval). 0 means "scan on every update".
    return 0;
}

int PedInstance::getAutonomousReactionDelay() const {
    if (isPersuaded()) {
        // Original fn_S_PERSON_PERSUADED (0x33370): a persuaded ped does not
        // choose targets and has no timer of its own; it fires through its
        // owner's addActionShootAt recursion, so its cadence is the owner's.
        return owner_->getAutonomousReactionDelay();
    }

    if (type_ != kPedTypeAgent) {
        // Original GUARD_AREA (0x33120): there is no reaction timer, the delay
        // between shots is the weapon fire animation (the aim gate
        // `person[0x46] = weapons_time_in_use[sub_type]` is separate, see
        // doc 11).
        return 0;
    }

    // Original fn_S_PERSON_FOLLOW_AND_ATTACK (0x337b0): the shoot timer is
    // `person[0x2c] = 50 - get_person_adrenlin(50)` ticks (state 0xd,
    // WAIT_FOR_TIME). Convert to milliseconds for the port's action timers.
    int ticks = 50 - getPersonAdrenaline(50);
    if (ticks < 0) {
        ticks = 0;
    }
    return ticks * static_cast<int>(Mission::kSimulationTickMs);
}

bool PedInstance::reactsToThreats() const {
    // Original func_318fe: `if get_person_intelligence(p, 100) <= 0: return`.
    return getPersonIntelligence(100) > 0;
}

PedInstance *PedInstance::autonomousTarget() {
    // The autonomous target now lives on the ped (folded from the agent
    // component). The ped forgets its target at its next execution after an
    // order starts.
    if (isCarryingOutOrder()) {
        return nullptr;
    }
    return targetPerson();
}

bool PedInstance::hasAccessCard()
{
    WeaponInstance * wi = selectedWeapon();
    Mod *pMod = slots_[Mod::MOD_BRAIN];
    return wi && pMod && wi->isInstanceOf(Weapon::AccessCard)
        && pMod->getVersion() == Mod::MOD_V3 ? true : false;
}

/*!
 * Returns the number of points an agent must have to persuade
 * a ped of given type. Civilians or criminals are always persuaded.
 * \param aType The type of the ped to persuade.
 */
uint16_t PedInstance::getRequiredPointsToPersuade(PedType aType) {
    Mod *pMod = slots_[Mod::MOD_BRAIN];
    uint16_t points = 0;
    if (aType == kPedTypeGuard) {
        if (!pMod) {
            points = 4;
        } else if (pMod->getVersion() == Mod::MOD_V1) {
            points = 2;
        } else {
            points = 1;
        }
    } else if (aType == kPedTypePolice) {
        if (!pMod) {
            points = 8;
        } else if (pMod->getVersion() == Mod::MOD_V1) {
            points = 4;
        } else if (pMod->getVersion() == Mod::MOD_V2) {
            points = 3;
        } else if (pMod->getVersion() == Mod::MOD_V3) {
            points = 2;
        }
    } else if (aType == kPedTypeAgent) {
        if (!pMod) {
            points = 32;
        } else if (pMod->getVersion() == Mod::MOD_V1) {
            points = 16;
        } else if (pMod->getVersion() == Mod::MOD_V2) {
            points = 11;
        } else if (pMod->getVersion() == Mod::MOD_V3) {
            points = 8;
        }
    }

    return points;
}

/*!
 * Return true if this agent can persuade the given ped.
 * A ped can be persuaded if he's not already persuaded or
 * if its persuasion points are less or equal than the agent
 * total persuasion points.
 * \param pOtherPed Ped to persuade.
 * \param persuadotronRange Distance under which a ped can be persuaded
 */
bool PedInstance::canPersuade(PedInstance *pOtherPed, const int persuadotronRange) {
    Action *pAction = pOtherPed->currentAction();
    if (pAction != nullptr && pAction->type() == Action::kActTypeHit) {
        // cannot persuade a ped if he's currently being hit
        return false;
    }

    if (!pOtherPed->isPersuaded() && pOtherPed->isAlive() &&
            isCloseTo(pOtherPed, persuadotronRange)) {
        uint16_t points = getRequiredPointsToPersuade(pOtherPed->type());
        return points <= totalPersuasionPoints_;
    }

    return false;
}

/*!
 * Called when an agent tries to persuad this ped.
 * \param pAgent Agent trying to persuad
 */
void PedInstance::handlePersuadedBy(PedInstance *pAgent) {
    pAgent->addPersuaded(this);
    setObjGroupID(pAgent->objGroupID());
    owner_ = pAgent;
    setPanicImmuned();

    behaviour_.replaceAllcomponentsBy(new PersuadedBehaviourComponent());
}

void PedInstance::adoptOwnerStats() {
    if (owner_ == nullptr) {
        return;
    }
    // Original fn_S_PERSON_PERSUADED (0x33370): only the effect bytes
    // (0x49/0x4d/0x51) are copied; the persuaded keeps its own amounts and
    // dependencies. The copy runs every tick so the owner's drug changes follow.
    adrenaline_.setLevels256(adrenaline_.amount256(), adrenaline_.dependency256(),
        owner_->adrenaline_.effect256());
    intelligence_.setLevels256(intelligence_.amount256(), intelligence_.dependency256(),
        owner_->intelligence_.effect256());
    perception_.setLevels256(perception_.amount256(), perception_.dependency256(),
        owner_->perception_.effect256());
}

/*!
 * Adds given ped to the list of persuaded peds by this agent.
 * Increments the persuasion points of this ped depending on the type
 * of persuaded ped.
 * \param p Persuaded ped
 */
void PedInstance::addPersuaded(PedInstance *p) {
    persuadedSet_.insert(p);
    switch(p->type()) {
    case kPedTypeGuard:
        totalPersuasionPoints_ +=  3;
        break;
    case kPedTypePolice:
        totalPersuasionPoints_ +=  4;
        break;
    case kPedTypeAgent:
        totalPersuasionPoints_ +=  32;
        break;
    default:
        totalPersuasionPoints_ +=  1;
    }
}

/*!
 * Removes the given ped p from the list of persuaded peds
 * @param p The PedInstance to remove
 */
void PedInstance::removePersuaded(PedInstance *p) {
    auto it =  persuadedSet_.find(p);
    if (it != persuadedSet_.end())
        persuadedSet_.erase(it);
}

/*!
 * After a ped died (agent or other), updates the relation between the owner
 * and the peds he has persuaded.
 * If dead ped is a persuaded, just removed him from the list of his owner.
 * If dead ped is our agent, transfer all his persuaded to another living agent.
 * \param pSquad List of available agents
 */
void PedInstance::updatePersuadedRelations(Squad *pSquad) {
    if (isPersuaded()) {
        owner_->removePersuaded(this);
        owner_ = nullptr;
    } else if (isOurAgent()) {
        // our agent is dead, assign all persuaded to another living agent
        for (uint8_t i = 0; i < Squad::kMaxSlot; ++i) {
            PedInstance *pAgent = pSquad->member(i);
            if (pAgent && pAgent->isAlive()) {
                while(!persuadedSet_.empty()) {
                    auto it = persuadedSet_.begin();
                    PedInstance *pPed = *it;
                    persuadedSet_.erase(it);
                    pPed->setNewOwner(pAgent);
                }
                break;
            }
        }
    }
}

void PedInstance::informPersuadedToEnterVehicle(Vehicle *pVehicle) {
    ;
    for (auto it = persuadedSet_.begin();
        it != persuadedSet_.end(); ++it) {
            (*it)->behaviour().handleBehaviourEvent(Behaviour::kBehvEvtEnterVehicle, pVehicle);
    }
}

void PedInstance::dropPersuadedFromCar(Vehicle *pCar) {
    for (auto it = persuadedSet_.begin();
        it != persuadedSet_.end(); ++it) {
            pCar->dropPassenger(*it);
            // default action is to follow owner
            (*it)->setCurrentActionWithSource(Action::kActionDefault);
    }
}

/*!
 * @brief Tells whether the ped is a guard that has not been persuaded.
 * @param pPed The ped to check
 * @return true if pPed is a guard still in its original group
 */
static bool isUnpersuadedGuard(const PedInstance *pPed) {
    return pPed->type() == PedInstance::kPedTypeGuard && !pPed->isPersuaded();
}

void PedInstance::recordThreat(PedInstance *pPed) {
    recordedThreats_.insert(pPed);
}

bool PedInstance::isThreat(PedInstance *pPed) {
    if (pPed == this || pPed->isDead() || isPersuaded() || !isCombatant()) {
        return false;
    }
    if (pPed->objGroupID() == obj_group_id_) {
        return false;
    }
    if (!pPed->isCombatant()) {
        return pPed->isPersuaded() && recordedThreats_.contains(pPed);
    }
    // Guards take no part in the rivalry between syndicates: they fight only the player's group
    if (isUnpersuadedGuard(this)) {
        return pPed->objGroupID() == kPlayerGroupId;
    }
    if (isUnpersuadedGuard(pPed)) {
        return obj_group_id_ == kPlayerGroupId;
    }
    return true;
}

}