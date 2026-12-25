/*
 *  FreeSynd - a remake of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2005  Stuart Binge  <skbinge@gmail.com>
 *   Copyright (C) 2005  Joost Peters  <joostp@users.sourceforge.net>
 *   Copyright (C) 2006  Trent Waddington <qg@biodome.org>
 *   Copyright (C) 2006  Tarjei Knapstad <tarjei.knapstad@gmail.com>
 *   Copyright (C) 2010  Bohdan Stelmakh <chamel@users.sourceforge.net>
 *   Copyright (C) 2014, 2024-2025  Benoit Blancard <benblan@users.sourceforge.net>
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

#include "fs-kernel/ia/behaviour.h"

#include <vector>

#include "fs-kernel/model/ped.h"
#include "fs-kernel/model/squad.h"
#include "fs-kernel/mgr/missionmanager.h"
#include "fs-kernel/mgr/weaponmanager.h"

namespace fs_knl {
//*************************************
// Constant definition
//*************************************
const int CommonAgentBehaviourComponent::kRegeratesHealthStep = 1;
const int PanicComponent::kScoutDistance = 1500;
const int PanicComponent::kDistanceToRun = 500;
const double PersuadedBehaviourComponent::kMaxRangeForSearchingWeapon = 500.0;
const int PoliceBehaviourComponent::kPoliceScoutDistance = 1500;
const int PoliceBehaviourComponent::kPolicePendingTime = 1500;

Behaviour::~Behaviour() {
    destroyComponents();
}

void Behaviour::destroyComponents() {
    while(compLst_.size() != 0) {
        BehaviourComponent *pComp = compLst_.front();
        compLst_.pop_front();
        delete pComp;
    }
}

void Behaviour::handleBehaviourEvent(BehaviourEventType evtType, void *pCtxt) {
    for (std::list < BehaviourComponent * >::iterator it = compLst_.begin();
            it != compLst_.end(); it++) {
        BehaviourEvent event {pThisPed_, evtType, pCtxt};
        (*it)->handleBehaviourEvent(event);
    }
}

void Behaviour::addComponent(BehaviourComponent *pComp) {
    compLst_.push_back(pComp);
}

/*!
 * Destroy existing components and set given one as new one
 */
void Behaviour::replaceAllcomponentsBy(BehaviourComponent *pComp) {
    destroyComponents();
    addComponent(pComp);
}

/*!
 * Run the execute method  of each component listed in the behaviour.
 * Component must be enabled.
 * \param elapsed Time elapsed since last frame
 * \param pMission Mission data
 */
void Behaviour::execute(uint32_t elapsed, Mission *pMission) {
    if (pThisPed_->isDead()) {
        return;
    }

    for (std::list < BehaviourComponent * >::iterator it = compLst_.begin();
            it != compLst_.end(); it++) {
        BehaviourComponent *pComp = *it;
        if (pComp->isEnabled()) {
            Behaviour::BehaviourParam param {elapsed, pMission, pThisPed_};
            pComp->execute(param);
        }
    }
}

CommonAgentBehaviourComponent::CommonAgentBehaviourComponent(PedInstance *pPed):
        BehaviourComponent(), healthTimer_(pPed->getHealthRegenerationPeriod()) {
    doRegenerates_ = false;
}

/*!
 *
 * \param elapsed Time elapsed since last frame
 * \param pMission Mission data
 * \param pPed The owner of the behaviour
 */
void CommonAgentBehaviourComponent::execute(const Behaviour::BehaviourParam &param) {
    // If Agent is equiped with right chest, his health periodically updates.
    // The period depends on the current Adrenaline level.
    if (doRegenerates_) {
        healthTimer_.setMax(param.pPed->getHealthRegenerationPeriod());
        if (healthTimer_.update(param.elapsed) &&
                param.pPed->increaseHealth(kRegeratesHealthStep)) {
            doRegenerates_ = false;
        }
    }
}

void CommonAgentBehaviourComponent::handleBehaviourEvent(const Behaviour::BehaviourEvent &event) {
    switch(event.evtType) {
    case Behaviour::kBehvEvtHit:
        if (event.pPed->hasHealthRegeneration()) {
            doRegenerates_ = true;
        }
        break;
    default:
        break;
    }
}

PersuaderBehaviourComponent::PersuaderBehaviourComponent():
        BehaviourComponent() {
    doUsePersuadotron_ = false;
    persuadotronRange_ = g_weaponMgr.getWeapon(Weapon::Persuadatron)->range();
}

void PersuaderBehaviourComponent::execute(const Behaviour::BehaviourParam &param) {
    // Check if Agent has selected his Persuadotron
    if (doUsePersuadotron_) {
        // iterate through all peds except our agents
        for (size_t i = param.pMission->getSquad()->size(); i < param.pMission->numPeds(); i++) {
            PedInstance *pOtherPed = param.pMission->ped(i);
            if (param.pPed->canPersuade(pOtherPed, persuadotronRange_)) {
                DamageToInflict dmg;
                dmg.dtype = kDmgTypePersuasion;
                dmg.d_owner = param.pPed;
                pOtherPed->insertHitAction(dmg);
            }
        }
    }
}

void PersuaderBehaviourComponent::handleBehaviourEvent(const Behaviour::BehaviourEvent &event) {
    switch(event.evtType) {
    case Behaviour::kBehvEvtPersuadotronActivated:
        doUsePersuadotron_ = true;
        break;
    case Behaviour::kBehvEvtPersuadotronDeactivated:
        doUsePersuadotron_ = false;
        break;
    default:
        break;
    }
}

PersuadedBehaviourComponent::PersuadedBehaviourComponent():
        BehaviourComponent(), checkWeaponTimer_(1000) {
    status_ = kPersuadStatusWaitForHitAction;
}

void PersuadedBehaviourComponent::execute(const Behaviour::BehaviourParam &param) {
    if (status_ == kPersuadStatusInitializing) {
        param.pPed->destroyAllActions(true);
        // set follow owner as new default action
        FollowAction *pAction = new FollowAction(param.pPed->owner());
        param.pPed->addToDefaultActions(pAction);
        param.pPed->addToDefaultActions(new ResetScriptedAction(Action::kActionDefault));
        param.pPed->addMovementAction(pAction, false);
        status_ = kPersuadStatusFollow;
    } else if (status_ == kPersuadStatusLookForWeapon) {
        if (checkWeaponTimer_.update(param.elapsed)) {
            WeaponInstance *pWeapon = findWeaponWithAmmo(param.pMission, param.pPed);
            if (pWeapon) {
                // a weapon is found
                // initiate alternative actions : go to weapon and take it
                status_ = kPersuadStatusTakeWeapon;
                if (param.pPed->altAction() == NULL) {
                    MovementAction * pActions = param.pPed->createActionPickup(pWeapon);
                    // set a warning after picking up weapon so we know we can select it
                    pActions->next()->setWarnBehaviour(true);
                    // add a reset action to automatically go back to follow owner after picking up weapon
                    pActions->next()->link(
                        new ResetScriptedAction(Action::kActionDefault));
                    param.pPed->addToAltActions(pActions);
                } else {
                    // just update weapon
                    changeTargetWeaponInAltActions(pWeapon, param.pPed);
                }
                // execute alternative actions
                param.pPed->setCurrentActionWithSource(Action::kActionAlt);
            }
        }
    }
}

void PersuadedBehaviourComponent::handleBehaviourEvent(const Behaviour::BehaviourEvent &event) {
    if (event.evtType == Behaviour::kBehvEvtWeaponOut) {
        PedInstance *pPedSource = static_cast<PedInstance *> (event.pCtxt);
        if (pPedSource == event.pPed->owner()) {
            // the ped who is armed is our owner so select weapon or look for one
            if (event.pPed->numWeapons() > 0) {
                event.pPed->selectWeapon((size_t) 0);
            } else {
                // ped has no weapon -> start looking for some
                status_ = kPersuadStatusLookForWeapon;
            }
        }
    } else if (event.evtType == Behaviour::kBehvEvtWeaponCleared) {
        PedInstance *pPedSource = static_cast<PedInstance *> (event.pCtxt);
        if (pPedSource == event.pPed->owner()) {
            // the ped who cleared his weapon is our owner so deselect weapon or
            // stop searching for one
            if (event.pPed->deselectWeapon() == NULL && status_ == kPersuadStatusLookForWeapon) {
                status_ = kPersuadStatusFollow;
            }
        }
    } else if (event.evtType == Behaviour::kBehvEvtActionEnded) {
        if (status_ == kPersuadStatusWaitForHitAction) {
            status_ = kPersuadStatusInitializing;
        } else {
            Action::ActionType *pType = static_cast<Action::ActionType *> (event.pCtxt);
            if (*pType == Action::kActTypePickUp) {
                if (event.pPed->owner()->isArmed()) {
                    event.pPed->selectWeapon((size_t) 0);
                }
                // weapon found so back to normal
                status_ = kPersuadStatusFollow;
            } else if (*pType == Action::kActTypeDrop) {
                // weapon dropped so look for another
                status_ = kPersuadStatusLookForWeapon;
            }
        }
    } else if (event.evtType == Behaviour::kBehvEvtEnterVehicle) {
        Vehicle *pVehicle = static_cast<Vehicle *> (event.pCtxt);
        MovementAction *pAction =
                event.pPed->createActionEnterVehicle(pVehicle);
        event.pPed->addMovementAction(pAction, false);
        status_ = kPersuadStatusFollow;
    }
}

/*!
 * Look for weapon on the ground with ammo.
 * The closest weapon within the given range will be return.
 * \param pMission Mission data
 * \param pPed The ped searching for the weapon
 * \return NULL if no weapon is found.
 */
WeaponInstance * PersuadedBehaviourComponent::findWeaponWithAmmo(Mission *pMission, PedInstance *pPed) {
   WeaponInstance *pWeaponFound = nullptr;
   double currentDistance = kMaxRangeForSearchingWeapon;

    size_t numweapons = pMission->numWeaponsOnGround();
    for (size_t i = 0; i < numweapons; ++i) {
        WeaponInstance *w = pMission->weaponOnGround(i);
        if (!w->hasOwner() && w->canShoot() && w->ammoRemaining() > 0) {
            double length = 0;
            if (pMission->getPathLengthBetween(pPed, w, kMaxRangeForSearchingWeapon, &length) == 0) {
                if (currentDistance > length) {
                    pWeaponFound = w;
                    currentDistance = length;
                }
            }
        }
    }
    return pWeaponFound;
}

void PersuadedBehaviourComponent::changeTargetWeaponInAltActions(WeaponInstance *pWeapon, PedInstance *pPed) {
    MovementAction *pAction = pPed->altAction();
    while (pAction != NULL) {
        if (pAction->type() == Action::kActTypeWalk) {
            WalkAction *pWalk = static_cast<WalkAction *> (pAction);
            pWalk->setDestination(pWeapon);
        } else if (pAction->type() == Action::kActTypePickUp) {
            PickupWeaponAction *pWalk = static_cast<PickupWeaponAction *> (pAction);
            pWalk->setWeapon(pWeapon);
        }
        pAction = pAction->next();
    }
}

PanicComponent::PanicComponent():
        BehaviourComponent(), scoutTimer_(500) {
    backFromPanic_ = false;
    status_ = kPanicStatusCalm;
    // this component will be activated by event to
    // lower CPU consumption
    setEnabled(false);
}

void PanicComponent::execute(const Behaviour::BehaviourParam &param) {
    if (status_ == kPanicStatusCalm && scoutTimer_.update(param.elapsed)) {
        pArmedPed_ = findNearbyArmedPed(param.pMission, param.pPed);
        if (pArmedPed_) {
            runAway(param.pPed);
            status_ = kPanicStatusInPanic;
        } else if (backFromPanic_) {
            backFromPanic_ = false;
            param.pPed->setCurrentActionWithSource(Action::kActionDefault);
            status_ = kPanicStatusCalm;
        }
    }
}

void PanicComponent::handleBehaviourEvent(const Behaviour::BehaviourEvent &event) {
    if (event.pPed->isImmunedToPanic()) {
        return;
    }

    switch(event.evtType) {
    case Behaviour::kBehvEvtWeaponOut:
        // Someone has shown a gun, so activate panic behaviour for peds
        if (!isEnabled()) {
            setEnabled(true);
            status_ = kPanicStatusCalm;
        }
        break;
    case Behaviour::kBehvEvtWeaponCleared:
        if (g_missionCtrl.mission()->numArmedPeds() == 0) {
            setEnabled(false);
            if (!event.pPed->isCurrentActionFromSource(Action::kActionDefault)) {
                event.pPed->setCurrentActionWithSource(Action::kActionDefault);
                status_ = kPanicStatusCalm;
            }
        }
        break;
    case Behaviour::kBehvEvtActionEnded:
        if (!event.pPed->isCloseTo(pArmedPed_, kScoutDistance)) {
            // Ped is far from armed guy,
            pArmedPed_ = NULL;
            // so next time check if there another enemy around
            status_ = kPanicStatusCalm;
            scoutTimer_.setToMax();
            backFromPanic_ = true;
        }
        break;
    default:
        break;
    }
}

/*!
 * Return the first armed ped that is close to the given ped.
 * \param pMission
 * \param pPed
 * \return NULL if no ped is found
 */
PedInstance * PanicComponent::findNearbyArmedPed(Mission *pMission, PedInstance *pPed) {
    for (size_t i = 0; i < pMission->numArmedPeds(); i++) {
        PedInstance *pOtherPed = pMission->armedPedAtIndex(i);
        if (pPed->isCloseTo(pOtherPed, kScoutDistance)) {
            return pOtherPed;
        }
    }
    return NULL;
}

/*!
 * Makes the ped runs in the opposite way of the armed ped.
 * \param pPed The panicking ped
 */
void  PanicComponent::runAway(PedInstance *pPed) {
    // setting opposite direction for movement
    WorldPoint thisPedLocW(pPed->position());
    WorldPoint otherLocW(pArmedPed_->position());

    pPed->setDirection(otherLocW.x - thisPedLocW.x,
        otherLocW.y - thisPedLocW.y);
    if (pPed->altAction() == NULL) {
        // Adds the action of running away
        WalkToDirectionAction *pAction =
            new WalkToDirectionAction();
        // walk for a certain distance
        pAction->setMaxDistanceToWalk(kDistanceToRun);
        pAction->setWarnBehaviour(true);
        pPed->addToAltActions(pAction);
        pPed->addToAltActions(new ResetScriptedAction(Action::kActionAlt));
    }

    pPed->setCurrentActionWithSource(Action::kActionAlt);
}

PoliceBehaviourComponent::PoliceBehaviourComponent():
        BehaviourComponent(), scoutTimer_(200) {
    status_ = kPoliceStatusDefault;
    pTarget_ = NULL;
}

void PoliceBehaviourComponent::execute(const Behaviour::BehaviourParam &param) {
    if (status_ == kPoliceStatusAlert && scoutTimer_.update(param.elapsed)) {
        findAndEngageNewTarget(param.pMission, param.pPed);
    } else if (status_ == kPoliceStatusCheckReengageOrDefault) {
        // check if there is a nearby enemy
        bool foundNewTarget = findAndEngageNewTarget(param.pMission, param.pPed);
        if ( !foundNewTarget && !param.pPed->isCurrentActionFromSource(Action::kActionDefault)) {
            // there is no one around so go back to patrol if it's not already the case
            param.pPed->deselectWeapon();
            param.pPed->setCurrentActionWithSource(Action::kActionDefault);
            if (param.pMission->numArmedPeds() != 0) {
                // There are still some armed peds so keep on alert
                status_ = kPoliceStatusAlert;
            } else {
                status_ = kPoliceStatusDefault;
            }
        }
    }
}

void PoliceBehaviourComponent::handleBehaviourEvent(const Behaviour::BehaviourEvent &event) {
    switch(event.evtType) {
    case Behaviour::kBehvEvtEjectedFromVehicle:
        handleEjectionFromVehicle(event.pPed, event.pCtxt);
        break;
    case Behaviour::kBehvEvtWeaponOut:
        if (status_ == kPoliceStatusDefault && !event.pPed->inVehicle()) {
            // When someone get his weapon out, police is on alert
            status_ = kPoliceStatusAlert;
        }
        break;
    case Behaviour::kBehvEvtWeaponCleared:
        // our target has dropped his weapon
        if (status_ == kPoliceStatusFollowAndShootTarget && pTarget_ == event.pCtxt) {
            status_ = kPoliceStatusPendingEndFollow;
            event.pPed->stopShooting();

            // just wait a few time before engaging another target or simply
            // continue with default behavior
            WaitAction *pWait = new WaitAction(WaitAction::kWaitWeapon, kPolicePendingTime);
            pWait->setWarnBehaviour(true);
            event.pPed->addMovementAction(pWait, false);
        } else if (status_ == kPoliceStatusAlert) {
            status_ = kPoliceStatusCheckReengageOrDefault;
        }
        break;
    case Behaviour::kBehvEvtActionEnded:
        {
            Action::ActionType *pType = static_cast<Action::ActionType *> (event.pCtxt);
            if (*pType == Action::kActTypeWait) {
                // We are at the end of waiting period so check if we need to engage right now
                // of if we can go back on patrol
                status_ = kPoliceStatusCheckReengageOrDefault;
            } else {
                status_ = kPoliceStatusAlert;
            }
        }

        break;
    default:
        break;
    }
}

void PoliceBehaviourComponent::handleEjectionFromVehicle(PedInstance *pPed, void *pCtxt) {
    pPed->destroyAllActions(true);
    pPed->addToDefaultActions(new WalkToDirectionAction());
    PedInstance *pShooter = static_cast<PedInstance *>(pCtxt);
    pPed->setDirectionTowardObject(*pShooter);
    // Add a walk action just to get away from the vehicle so that the ped can shoot
    // without being blocked by the vehicle
    WalkToDirectionAction *outOfCarAction = new WalkToDirectionAction();
    outOfCarAction->setMaxDistanceToWalk(20);
    outOfCarAction->setWarnBehaviour(true);
    pPed->addMovementAction(outOfCarAction, true);
    status_ = kPoliceStatusOutOfVehicle;
}

bool PoliceBehaviourComponent::findAndEngageNewTarget(Mission *pMission, PedInstance *pPed) {
    PedInstance *pArmedGuy = findArmedPedNotPolice(pMission, pPed);
    if (pArmedGuy != NULL) {
        followAndShootTarget(pPed, pArmedGuy);
    }
    return pArmedGuy != NULL;
}

/*!
 * Return a ped that has his weapon out and is not a police man and is close to this policeman.
 */
PedInstance * PoliceBehaviourComponent::findArmedPedNotPolice(Mission *pMission, PedInstance *pPed) {
    for (size_t i = 0; i < pMission->numArmedPeds(); i++) {
        PedInstance *pOtherPed = pMission->armedPedAtIndex(i);
        if (pPed != pOtherPed && pOtherPed->type() != PedInstance::kPedTypePolice && pPed->isCloseTo(pOtherPed, kPoliceScoutDistance)) {
            return pOtherPed;
        }
    }
    return NULL;
}

void PoliceBehaviourComponent::followAndShootTarget(PedInstance *pPed, PedInstance *pArmedGuy) {
    pTarget_ = pArmedGuy;
    status_ = kPoliceStatusFollowAndShootTarget;

    // Set new actions
    if (pPed->altAction() == NULL) { // the first time
        WaitBeforeShootingAction *pWarnAction = new WaitBeforeShootingAction(pArmedGuy);
        pPed->addToAltActions(pWarnAction);
        FollowToShootAction* pFollowAction = new FollowToShootAction(pArmedGuy);
        pPed->addToAltActions(pFollowAction);
        // Police officers keep their short delay between two shots
        pPed->addToAltActions(new FireWeaponAction(pArmedGuy, kShotOrdered));
        pPed->addToAltActions(new ResetScriptedAction(Action::kActionAlt));
    } else { // just update the target in the existing chain of actions
        MovementAction *pAction = pPed->altAction();
        while (pAction != NULL) {
            switch(pAction->type()) {
            case Action::kActTypeWaitShoot:
                {
                WaitBeforeShootingAction *pAct = dynamic_cast<WaitBeforeShootingAction *>(pAction);
                pAct->setTarget(pArmedGuy);
                }
                break;
            case Action::kActTypeFollowToShoot:
                {
                FollowToShootAction *pAct = dynamic_cast<FollowToShootAction *>(pAction);
                pAct->setTarget(pArmedGuy);
                }
                break;
            case Action::kActTypeFire:
                {
                FireWeaponAction *pAct = dynamic_cast<FireWeaponAction *>(pAction);
                pAct->setTarget(pArmedGuy);
                }
                break;
            default:
                break;
            }
            pAction = pAction->next();
        }
    }
    pPed->setCurrentActionWithSource(Action::kActionAlt);
}

/*!
 * @brief Returns the action of the given type among the ped's alternative actions.
 * @param pPed The ped
 * @param type Type of the action, which tells its class
 * @return The action, or nullptr if the ped has none of this type
 */
template <class A>
static A *findAltAction(PedInstance *pPed, Action::ActionType type) {
    for (MovementAction *pAction = pPed->altAction(); pAction != nullptr; pAction = pAction->next()) {
        if (pAction->type() == type) {
            return static_cast<A *>(pAction);
        }
    }
    return nullptr;
}

/*!
 * @brief Ends the burst of an automatic weapon that the ped fires on its own, if any.
 * @param pPed The ped
 */
static void stopAutonomousBurst(PedInstance *pPed) {
    FireWeaponAction *pFire = findAltAction<FireWeaponAction>(pPed, Action::kActTypeFire);
    if (pFire != nullptr) {
        pFire->stopBurst(pPed);
    }
}

/*!
 * @brief Makes a ped hit after taking its aim aim at its target again once the recoil is over.
 * An aim in progress is not restarted: it keeps running during the recoil.
 * @param pPed The ped that fires on its own and has just been hit
 */
static void loseAim(PedInstance *pPed) {
    AimAction *pAim = findAltAction<AimAction>(pPed, Action::kActTypeAim);
    if (pAim == nullptr || pAim->isAiming()) {
        return;
    }
    pAim->loseAim();
    stopAutonomousBurst(pPed);
    // The recoil cannot be interrupted: the cycle restarts with the aim once it is over
    pPed->setCurrentActionWithSource(Action::kActionAlt);
}

/*!
 * @brief Sets the given target in the ped's chain of alternative actions.
 * The aim on the new target must be taken again.
 * @param pPed The ped
 * @param pTarget The new target
 */
static void retargetAltActions(PedInstance *pPed, PedInstance *pTarget) {
    for (MovementAction *pAction = pPed->altAction(); pAction != nullptr; pAction = pAction->next()) {
        // The type of the action tells its class
        switch(pAction->type()) {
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

PlayerHostileBehaviourComponent::PlayerHostileBehaviourComponent():
        BehaviourComponent(), status_(kHostileStatusDefault), pTarget_(nullptr) {}

void PlayerHostileBehaviourComponent::execute(const Behaviour::BehaviourParam &param) {
    // The aim keeps running while a hit suspends it
    AimAction *pAim = findAltAction<AimAction>(param.pPed, Action::kActTypeAim);
    if (pAim != nullptr) {
        pAim->elapse(param.elapsed);
    }

    TrackedThreats &threats = param.pPed->trackedThreats();
    threats.update(param.elapsed, param.pMission, param.pPed);

    if (param.pPed->isInVehicle()) {
        // A ped in a vehicle does not fire on its own
        pTarget_ = nullptr;
        if (status_ != kHostileStatusDefault) {
            stopAutonomousBurst(param.pPed);
            resumeDefaultActions(param.pPed);
        }
        return;
    }

    if (pTarget_ != nullptr && threats.contains(pTarget_)) {
        // Keep the current target
        return;
    }

    pTarget_ = nullptr;
    if (!threats.isEmpty()) {
        engage(param.pPed, threats.first());
    } else if (status_ == kHostileStatusEngaging) {
        disengage(param.pPed);
    } else if (status_ == kHostileStatusShotFinished) {
        resumeDefaultActions(param.pPed);
    }
}

void PlayerHostileBehaviourComponent::resumeDefaultActions(PedInstance *pPed) {
    status_ = kHostileStatusDefault;
    pPed->deselectWeapon();
    pPed->setCurrentActionWithSource(Action::kActionDefault);
}

void PlayerHostileBehaviourComponent::handleBehaviourEvent(const Behaviour::BehaviourEvent &event) {
    if (event.evtType == Behaviour::kBehvEvtHit) {
        if (event.pPed->isDead() || event.pPed->isInVehicle()) {
            return;
        }
        PedInstance *pPreviousTarget = pTarget_;
        ShootableMapObject *pShooter = static_cast<ShootableMapObject *>(event.pCtxt);
        if (pShooter != nullptr && pShooter->nature() == MapObject::kNaturePed) {
            handleHitBy(event.pPed, static_cast<PedInstance *>(pShooter));
        }
        // A shot makes the ped lose its aim. A new target already restarts the
        // engagement cycle with an aim
        if (pShooter != nullptr && status_ == kHostileStatusEngaging && pTarget_ == pPreviousTarget) {
            loseAim(event.pPed);
        }
        return;
    }

    if (event.evtType == Behaviour::kBehvEvtActionEnded && status_ == kHostileStatusDisengaging) {
        // The last shot is over: actions are changed at the next execution, as the
        // ped is still processing the end of the current action
        status_ = kHostileStatusShotFinished;
    }
}

void PlayerHostileBehaviourComponent::handleHitBy(PedInstance *pPed, PedInstance *pShooter) {
    // A persuaded ped hitting from within the perception range becomes a threat for the rest of the mission
    if (pShooter->isPersuaded() && pPed->isCloseTo(pShooter, pPed->getPerceptionRange())) {
        pPed->recordThreat(pShooter);
    }
    if (!pPed->isThreat(pShooter)) {
        return;
    }

    TrackedThreats &threats = pPed->trackedThreats();
    threats.setAggressor(g_missionCtrl.mission(), pPed, pShooter);
    if (threats.first() != pTarget_) {
        engage(pPed, threats.first());
    }
}

void PlayerHostileBehaviourComponent::disengage(PedInstance *pPed) {
    status_ = kHostileStatusDisengaging;
    // The current shot cannot be interrupted: the wait starts once it is over
    WaitAction *pWait = new WaitAction(WaitAction::kWaitWeapon);
    pWait->setWarnBehaviour(true);
    pPed->addMovementAction(pWait, false);
}

void PlayerHostileBehaviourComponent::engage(PedInstance *pPed, PedInstance *pTarget) {
    status_ = kHostileStatusEngaging;
    pTarget_ = pTarget;
    // A burst at the previous target ends
    stopAutonomousBurst(pPed);

    // Set new actions
    if (pPed->altAction() == nullptr) { // the first time
        pPed->addToAltActions(new AimAction(pTarget));
        pPed->addToAltActions(new FollowToShootAction(pTarget));
        pPed->addToAltActions(new FireWeaponAction(pTarget, kShotAutonomous));
        pPed->addToAltActions(new ResetScriptedAction(Action::kActionAlt));
    } else { // just update the target in the existing chain of actions
        retargetAltActions(pPed, pTarget);
    }
    // Restart the chain with the aiming
    pPed->setCurrentActionWithSource(Action::kActionAlt);
}

/*!
 * @brief Tells whether a ped is one of the agent's tracked threats and within range of its weapon.
 * @param pAgent The agent
 * @param pThreat The ped, possibly nullptr
 * @param pWeapon The weapon in the agent's hand
 * @return true if pThreat is tracked and within the weapon's range
 */
static bool isTrackedWithinRange(PedInstance *pAgent, PedInstance *pThreat, WeaponInstance *pWeapon) {
    return pThreat != nullptr && pAgent->trackedThreats().contains(pThreat) &&
        pAgent->isCloseTo(pThreat, pWeapon->range());
}

/*!
 * @brief Returns the autonomous targets of the members of the tactical network other
 * than the given agent. A target that the agent itself already has is left out: it
 * keeps its target even if another member picks it later.
 * @param pMission Mission where the tactical network is looked for
 * @param pAgent A member of the tactical network
 * @return The threats engaged by the other members
 */
static std::vector<PedInstance *> targetsOfOtherMembers(Mission *pMission, PedInstance *pAgent) {
    PedInstance *pOwnTarget = pAgent->autonomousTarget();
    std::vector<PedInstance *> targets;
    for (PedInstance *pMember : pMission->tacticalNetwork()) {
        PedInstance *pTarget = pMember->autonomousTarget();
        if (pMember != pAgent && pTarget != nullptr && pTarget != pOwnTarget) {
            targets.push_back(pTarget);
        }
    }
    return targets;
}

PlayerAgentBehaviourComponent::PlayerAgentBehaviourComponent():
        BehaviourComponent(), pTarget_(nullptr) {}

void PlayerAgentBehaviourComponent::execute(const Behaviour::BehaviourParam &param) {
    PedInstance *pPed = param.pPed;
    if (pTarget_ != nullptr) {
        // The aim keeps running while a hit suspends it
        AimAction *pAim = findAltAction<AimAction>(pPed, Action::kActTypeAim);
        if (pAim != nullptr) {
            pAim->elapse(param.elapsed);
        }
    }

    pPed->trackedThreats().update(param.elapsed, param.pMission, pPed);

    if (pPed->isInVehicle()) {
        // An agent in a vehicle does not fire on its own
        if (pTarget_ != nullptr) {
            stopAutonomousBurst(pPed);
            disengage(pPed);
        }
        return;
    }

    if (pPed->isCarryingOutOrder()) {
        if (pTarget_ != nullptr) {
            // The order takes priority: an autonomous burst ends at once, and the order
            // starts once the delay before the next shot is over
            stopAutonomousBurst(pPed);
        }
        // Resuming autonomous fire after the order will need a new aim
        pTarget_ = nullptr;
        return;
    }

    updateTarget(pPed, true);
}

void PlayerAgentBehaviourComponent::handleBehaviourEvent(const Behaviour::BehaviourEvent &event) {
    if (event.evtType == Behaviour::kBehvEvtTeammateHit) {
        coverTeammate(event.pPed);
        return;
    }
    if (event.evtType != Behaviour::kBehvEvtHit || event.pPed->isDead() || event.pPed->isInVehicle()) {
        return;
    }

    PedInstance *pPed = event.pPed;
    ShootableMapObject *pShooter = static_cast<ShootableMapObject *>(event.pCtxt);
    if (pShooter == nullptr) {
        return;
    }
    if (pShooter->nature() == MapObject::kNaturePed) {
        PedInstance *pShooterPed = static_cast<PedInstance *>(pShooter);
        if (pPed->isThreat(pShooterPed)) {
            setAggressorAndWarnNetwork(pPed, pShooterPed);
        }
    }

    if (pPed->isCarryingOutOrder()) {
        // The agent does not engage on its own during an order
        return;
    }

    // Being hit, the agent chooses its target again
    if (!updateTarget(pPed, false) && pTarget_ != nullptr) {
        // A shot makes the agent lose its aim on the same target
        loseAim(pPed);
    }
}

void PlayerAgentBehaviourComponent::setAggressorAndWarnNetwork(PedInstance *pPed, PedInstance *pShooter) {
    Mission *pMission = g_missionCtrl.mission();
    pPed->trackedThreats().setAggressor(pMission, pPed, pShooter);

    if (!pMission->isTacticalNetworkMember(pPed)) {
        return;
    }
    for (PedInstance *pMember : pMission->tacticalNetwork()) {
        if (pMember != pPed) {
            pMember->behaviour().handleBehaviourEvent(Behaviour::kBehvEvtTeammateHit, pPed);
        }
    }
}

void PlayerAgentBehaviourComponent::coverTeammate(PedInstance *pPed) {
    pPed->trackedThreats().rank(g_missionCtrl.mission(), pPed);
    if (pPed->getAutonomyTier() >= 2 && !pPed->isCarryingOutOrder()) {
        // As when hit itself, but an unchanged target keeps its aim
        updateTarget(pPed, false);
    }
}

bool PlayerAgentBehaviourComponent::updateTarget(PedInstance *pPed, bool keepTarget) {
    PedInstance *pNewTarget = chooseTarget(pPed, keepTarget);
    if (pNewTarget == pTarget_) {
        return false;
    }
    if (pNewTarget != nullptr) {
        engage(pPed, pNewTarget);
    } else {
        disengage(pPed);
    }
    return true;
}

PedInstance *PlayerAgentBehaviourComponent::chooseTarget(PedInstance *pPed, bool keepTarget) {
    const int tier = pPed->getAutonomyTier();
    if (tier < 1) {
        return nullptr;
    }

    TrackedThreats &threats = pPed->trackedThreats();
    WeaponInstance *pWeapon = pPed->selectedWeapon();
    if (tier >= 2 && !threats.isEmpty()) {
        // The agent draws a loaded weapon when it holds nothing or an empty weapon,
        // but never swaps an item that does not shoot, such as a Persuadotron
        pPed->selectShootingWeaponWithAmmoIfEmptyHanded();
        pWeapon = pPed->selectedWeapon();
    }

    // The agent only fires with a loaded shooting weapon in hand
    if (pWeapon == nullptr || !pWeapon->canShoot() || pWeapon->ammoRemaining() == 0) {
        return nullptr;
    }

    if (tier >= 2) {
        // The rank-selected weapon may be too short-ranged for every tracked
        // threat: draw the best loaded weapon that can reach the nearest one.
        PedInstance *pNearest = threats.nearest(pPed);
        if (pNearest != nullptr) {
            int distance = static_cast<int>(pPed->distanceToPosition(
                    WorldPoint(pNearest->position())));
            if (distance > pWeapon->range()) {
                WeaponInstance *pBetter = pPed->selectBestShootingWeaponForDistance(distance);
                if (pBetter != nullptr) {
                    pWeapon = pBetter;
                }
            }
        }
        if (keepTarget && isTrackedWithinRange(pPed, pTarget_, pWeapon)) {
            return pTarget_;
        }
        Mission *pMission = g_missionCtrl.mission();
        if (pMission->isTacticalNetworkMember(pPed)) {
            // Members spread their fire over the threats that no other member engages
            return threats.firstNotEngagedWithin(pMission, pPed, pWeapon->range(),
                targetsOfOtherMembers(pMission, pPed));
        }
        // The first tracked threat within range: the aggressor within the perception
        // range, otherwise the nearest
        return threats.firstWithin(pPed, pWeapon->range());
    }

    // Tier 1: fires back only at its aggressor
    PedInstance *pAggressor = threats.aggressor();
    return isTrackedWithinRange(pPed, pAggressor, pWeapon) ? pAggressor : nullptr;
}

void PlayerAgentBehaviourComponent::engage(PedInstance *pPed, PedInstance *pTarget) {
    pTarget_ = pTarget;
    // A burst at the previous target ends
    stopAutonomousBurst(pPed);

    if (pPed->altAction() == nullptr) { // the first time
        // No approach: the agent fires from where it stands
        pPed->addToAltActions(new AimAction(pTarget));
        pPed->addToAltActions(new FireWeaponAction(pTarget, kShotAutonomous));
        pPed->addToAltActions(new ResetScriptedAction(Action::kActionAlt));
    } else {
        retargetAltActions(pPed, pTarget);
    }
    // Restart the chain with the aiming
    pPed->setCurrentActionWithSource(Action::kActionAlt);
}

void PlayerAgentBehaviourComponent::disengage(PedInstance *pPed) {
    pTarget_ = nullptr;
    // Player's agents have no default actions: the agent stands still once its
    // current shot, which cannot be interrupted, is over
    pPed->setCurrentActionWithSource(Action::kActionDefault);
}

}
