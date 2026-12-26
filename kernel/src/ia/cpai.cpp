/*
 *  Revolt - a remaster of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2027  Revolt contributors
 *
 *   This program is free software: you can redistribute it and/or
 *  modify it under the terms of the GNU General Public License as
 *  published by the Free Software Foundation, either version 3 of
 *  the License, or (at your option) any later version.
 *
 *   This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "fs-kernel/ia/cpai.h"

#include "fs-kernel/model/damage.h"
#include "fs-kernel/model/ipastim.h"
#include "fs-kernel/model/mission.h"
#include "fs-kernel/model/ped.h"
#include "fs-kernel/model/vehicle.h"
#include "fs-kernel/model/weapon.h"

namespace fs_knl {

/*!
 * Original `vtable_34568`: the combat-strength weight added for each loaded
 * weapon type (indexed by weapon type - 2). Types outside 2..9 contribute 0.
 */
//! Maps an original weapon type code to the Revolt WeaponType.
static Weapon::WeaponType cpWeaponFromOriginal(uint8_t originalType) {
    switch (originalType) {
        case 0x01: return Weapon::Persuadatron;
        case 0x02: return Weapon::Pistol;
        case 0x03: return Weapon::GaussGun;
        case 0x04: return Weapon::Shotgun;
        case 0x05: return Weapon::Uzi;
        case 0x06: return Weapon::Minigun;
        case 0x07: return Weapon::Laser;
        case 0x08: return Weapon::Flamer;
        case 0x09: return Weapon::LongRange;
        case 0x0A: return Weapon::Scanner;
        case 0x0B: return Weapon::MediKit;
        case 0x0C: return Weapon::TimeBomb;
        case 0x0D: return Weapon::AccessCard;
        case 0x11: return Weapon::EnergyShield;
        default: return Weapon::Unknown;
    }
}

//! Original `choose_best_weapon`: re-pick the best loaded shooting weapon.
static void cpSelectBestWeapon(PedInstance *pPed) {
    pPed->deselectWeapon();
    pPed->selectShootingWeaponWithAmmo();
}

static void cpSelectWeaponOfType(PedInstance *pPed, uint8_t originalType) {
    Weapon::WeaponType type = cpWeaponFromOriginal(originalType);
    if (type == Weapon::Unknown) {
        return;
    }
    for (size_t i = 0; i < pPed->numWeapons(); ++i) {
        WeaponInstance *pWeapon = pPed->weapon(i);
        if (pWeapon != nullptr && pWeapon->isInstanceOf(type)) {
            pPed->selectWeapon(pWeapon);
            return;
        }
    }
}

//! True for the process_action types that iterate the agent's team.
static bool cpIsGroupAction(uint8_t action) {
    return action == kCPActGroupGotoPoint || action == kCPActGroupGotoThing ||
           action == kCPActGroupSelectWeapon || action == kCPActGroupSetPlayerOffset ||
           action == kCPActGroupBestWeapon || action == kCPActGroupUseWeapon ||
           action == kCPActGroupFollowPerson || action == kCPActGroupUseThing ||
           action == kCPActGroupClearTarget || action == kCPActGroupSetAimX ||
           action == kCPActGroupSetAimY || action == kCPActGroupSetAimZ ||
           action == kCPActGroupState1C || action == kCPActGroupExplode ||
           action == kCPActGroupBestWeapon2 || action == kCPActGroupState1F ||
           action == kCPActGroupState20 || action == kCPActGroupSetAim ||
           action == kCPActGroupReloadWeapon || action == kCPActGroupNetworkInit ||
           action == kCPActGroupAim || action == kCPActGroupLeaveVehicle ||
           action == kCPActGroupFormation;
}

static int cpWeaponStrengthWeight(Weapon::WeaponType type) {
    switch (type) {
        case Weapon::Pistol: return 1;
        case Weapon::GaussGun: return 1000;
        case Weapon::Shotgun: return 7;
        case Weapon::Uzi: return 3;
        case Weapon::Minigun: return 14;
        case Weapon::Laser: return 112;
        case Weapon::Flamer: return 2;
        case Weapon::LongRange: return 5;
        default: return 0;
    }
}

CPObjectiveList::CPObjectiveList() {
    objectives_.resize(kMaxObjectives);
}

CPObjectiveList::CPObjectiveList(std::vector<CPObjective> objectives)
        : objectives_(std::move(objectives)) {}

int CPObjectiveList::firstObjectiveInList(int index) const {
    if (index < 0 || index >= count()) {
        return -1;
    }
    int current = index;
    // Bounded to avoid an infinite loop on a corrupt (cyclic) list.
    for (int guard = 0; guard < kMaxObjectives; ++guard) {
        int16_t next = objectives_[current].next;
        if (next == 0) {
            return current;
        }
        if (next < 0 || next >= count()) {
            return -1;
        }
        current = next;
    }
    return -1;
}

bool CPObjectiveList::canAgentDoMission(const CPAgent &agent,
        const CPObjective &objective) const {
    // The objective belongs to a specific team, unless marked "any".
    if (objective.owner != kCPObjectiveAnyOwner && agent.team != objective.owner) {
        return false;
    }
    // Type 3 objectives are bound to a team stored in the x field.
    if (objective.type == kCPObjType3 && objective.x != agent.team) {
        return false;
    }
    // Some objectives require the agent to own equipment (the original asks
    // for a weapon, checked here as the AccessCard).
    if ((objective.flags & kCPObjNeedsWeapon) != 0) {
        if (agent.pPed == nullptr || !agent.pPed->hasWeapon(Weapon::AccessCard)) {
            return false;
        }
    }
    return true;
}

int CPObjectiveList::getObjective(const CPAgent &agent) const {
    // First pass: a free objective that is explicitly marked (flag4).
    for (int i = 1; i < count(); ++i) {
        const CPObjective &o = objectives_[i];
        if ((o.flags & (kCPObjFlag10 | kCPObjFlag40)) != 0) {
            continue;
        }
        if (o.next != 0) {
            continue;
        }
        if (!canAgentDoMission(agent, o)) {
            continue;
        }
        if (o.flag4 != 0) {
            return i;
        }
    }

    // Second pass: any free objective the agent can do.
    for (int i = 1; i < count(); ++i) {
        const CPObjective &o = objectives_[i];
        if ((o.flags & (kCPObjFlag10 | kCPObjFlag40)) != 0) {
            continue;
        }
        if (o.next != 0) {
            continue;
        }
        if (!canAgentDoMission(agent, o)) {
            continue;
        }
        return i;
    }

    return -1;
}

void CPManager::setConfig(uint8_t teamsCount, uint8_t teamSize, uint8_t processInterval, uint8_t levelInit) {
    teamsCount_ = teamsCount;
    teamSize_ = teamSize;
    processInterval_ = processInterval;
    levelInit_ = levelInit;
}

void CPManager::setAgents(std::vector<CPAgent> agents) {
    agents_ = std::move(agents);
    processTimer_ = 0;
    lastProcessTime_ = 0;
    turnCount_ = 0;
}

void CPManager::process() {
    ++processTimer_;
    // Original process_computer_players: a turn runs once the timer has
    // advanced by process_interval since the last turn.
    if (processTimer_ - lastProcessTime_ < processInterval_) {
        return;
    }
    lastProcessTime_ = processTimer_;

    for (CPAgent &agent : agents_) {
        // 0x0d = freshly initialised, 0x05 = idle: skip (original CPDoTurn gate).
        if (agent.status == 0x0D || agent.status == 0x05) {
            continue;
        }
        doTurn(agent);
    }
    ++turnCount_;
}

void CPManager::doTurn(CPAgent &agent) {
    if (agent.pPed == nullptr) {
        return;
    }

    // Original CPDoTurn: the wielded weapon is refilled to a quarter of its
    // magazine (weapon_max_ammo / 4) at the start of every turn.
    if (WeaponInstance *pWeapon = agent.pPed->selectedWeapon()) {
        if (pWeapon->usesAmmo()) {
            pWeapon->setAmmoRemaining(pWeapon->ammoCapacity() / 4);
        }
    }

    // Pick the objective the agent's team may perform (CPGetObjective) and run
    // its setup (CPSetupNewObjective).
    int objIndex = objectives_.getObjective(agent);
    agent.scratch = static_cast<uint32_t>(objIndex);
    if (objIndex >= 0) {
        configureObjective(agent, objectives_.objectiveAt(objIndex));
        executeObjective(agent, objectives_.objectiveAt(objIndex));
    }

    // There is no per-turn IPA boost: the original's `func_26c98` is the
    // process_action 0x11 handler (`choose_best_weapon`), not an alertness
    // boost. CP agents' capabilities come from their mods, which
    // `init_computer_players` sets from `level__CPLvlInit` (see
    // `initEnemyAgent` / `CPManager::setConfig`).
}

void CPManager::executeObjective(CPAgent &agent, const CPObjective &objective) {
    // Original CPDoObjectiveStep (0x16550). Type 1 feeds its step to the
    // process_action command engine; the other types run the behaviours.
    switch (objective.type) {
        case kCPObjTypeGoto:
            // func_166xx type 1: the step type + coordinates are a command.
            processAction(agent, objective.stepType, objective.x, objective.y, objective.z);
            break;
        case kCPObjType3: {
            // func_1667a: if a target was set, follow and attack it; otherwise
            // the original picks the weakest player (`weakest_player`). The
            // fallback only reacts once the player is within detection range,
            // so an agent does not chase the player across the map from the
            // start (it stands guard instead).
            PedInstance *pTarget = resolvePed(agent.targetThingIdx);
            if (pTarget == nullptr) {
                PedInstance *pWeakest = weakestPlayerAgent();
                if (pWeakest != nullptr
                        && agent.pPed->isCloseTo(pWeakest, agent.pPed->getDetectionRange())) {
                    pTarget = pWeakest;
                }
            }
            if (pTarget != nullptr) {
                followAndAttack(agent, pTarget, false);
            }
            break;
        }
        case kCPObjType5:
            // func_168aa: data_5c358[team] = objective.x (the team's list start).
            if (agent.team < teamObjectives_.size()) {
                teamObjectives_[agent.team] = static_cast<uint8_t>(objective.x);
            }
            break;
        case kCPObjType2: {
            // func_16612: pick the access-card weapon and use it. Revolt has
            // no access-card/door use, so selecting it is the closest state.
            if (agent.pPed != nullptr) {
                for (size_t i = 0; i < agent.pPed->numWeapons(); ++i) {
                    WeaponInstance *pWeapon = agent.pPed->weapon(i);
                    if (pWeapon != nullptr && pWeapon->isInstanceOf(Weapon::AccessCard)) {
                        agent.pPed->selectWeapon(pWeapon);
                        break;
                    }
                }
            }
            break;
        }
        case kCPObjType4:
            // func_166bf / CPSetupDoMissionObjective + CPDoObjectiveStep type 4.
            executeMissionObjective(agent);
            break;
        case kCPObjType6:
            // func_168be: mark the agent's status.
            agent.status = 4;
            break;
        case kCPObjType7: {
            // func_168c7: steer toward the nearest player, but only once the
            // player is within 0xf00 (3840); otherwise the agent stands guard.
            // Gating on the agent's detection range keeps unmodded agents idle
            // until the player is actually close.
            PedInstance *pTarget = closestPlayerAgent(agent.pPed);
            if (pTarget != nullptr
                    && agent.pPed->isCloseTo(pTarget, agent.pPed->getDetectionRange())) {
                followAndAttack(agent, pTarget, false);
            }
            break;
        }
        case kCPObjType8:
            // func_166f0: CPFollowAndAttackTarget(..., 0).
            if (PedInstance *pTarget = resolvePed(agent.targetThingIdx)) {
                followAndAttack(agent, pTarget, false);
            }
            break;
        case kCPObjType9:
            // func_16709: CPFollowAndAttackTarget(..., 1) - persuade the target.
            if (PedInstance *pTarget = resolvePed(agent.targetThingIdx)) {
                followAndAttack(agent, pTarget, true);
            }
            break;
        case kCPObjType10:
            // func_1681a: CPDestroyVehicle.
            if (Vehicle *pVehicle = resolveVehicle(agent.targetThingIdx)) {
                destroyVehicle(agent, pVehicle);
            }
            break;
        default:
            break;
    }
}

PedInstance *CPManager::resolvePed(int16_t thingIdx) const {
    auto it = pedTargets_.find(thingIdx);
    return it == pedTargets_.end() ? nullptr : it->second;
}

Vehicle *CPManager::resolveVehicle(int16_t thingIdx) const {
    auto it = vehicleTargets_.find(thingIdx);
    return it == vehicleTargets_.end() ? nullptr : it->second;
}

WeaponInstance *CPManager::resolveWeapon(int16_t thingIdx) const {
    auto it = weaponTargets_.find(thingIdx);
    return it == weaponTargets_.end() ? nullptr : it->second;
}

bool CPManager::agentOwnsWeapon(const CPAgent &agent, int16_t thingIdx) const {
    // Original CPDoIOwnWeapon walks the ped's weapon chain for the target
    // weapon; the port resolves the weapon instance and compares its owner.
    WeaponInstance *pWeapon = resolveWeapon(thingIdx);
    return pWeapon != nullptr && pWeapon->owner() == agent.pPed;
}

void CPManager::executeMissionObjective(CPAgent &agent) {
    // Original CPSetupDoMissionObjective (0x170e0): scan `level__Objectives`
    // for a slot the agent may work on, then CPDoObjectiveStep type 4
    // dispatches on the objective state (func_166bf / jpt_166E8).
    if (agent.pPed == nullptr) {
        return;
    }

    const CPMissionObjective *pChosen = nullptr;
    int chosenIndex = -1;
    for (size_t i = 0; i < missionObjectives_.size(); ++i) {
        const CPMissionObjective &o = missionObjectives_[i];
        if (!o.active) {
            continue;
        }
        // Only these states have a behaviour in jpt_166E8.
        if (o.state != 0x01 && o.state != 0x02 && o.state != 0x05 && o.state != 0x0E) {
            continue;
        }
        // Equipment objectives are skipped once the agent owns the weapon.
        if (o.state == 0x05 && agentOwnsWeapon(agent, o.target)) {
            continue;
        }
        pChosen = &o;
        chosenIndex = static_cast<int>(i);
        break;
    }

    if (pChosen == nullptr) {
        agent.field6 = 0;
        agent.field5 = 0;
        agent.targetThingIdx = 0;
        return;
    }

    agent.field6 = static_cast<uint8_t>(chosenIndex);
    agent.targetThingIdx = pChosen->target;

    switch (pChosen->state) {
        case 0x01:
            // func_16709: CPFollowAndAttackTarget(..., persuade = 1).
            followAndAttack(agent, resolvePed(pChosen->target), true);
            break;
        case 0x02:
            // func_166f0: CPFollowAndAttackTarget(..., persuade = 0).
            followAndAttack(agent, resolvePed(pChosen->target), false);
            break;
        case 0x05: {
            // func_16722: go to and pick up the equipment.
            if (!agentOwnsWeapon(agent, pChosen->target)) {
                if (WeaponInstance *pWeapon = resolveWeapon(pChosen->target)) {
                    MovementAction *pAction = agent.pPed->createActionPickup(pWeapon);
                    if (pAction != nullptr) {
                        agent.field5 = 1;
                        agent.pPed->addMovementAction(pAction, false);
                    }
                }
            }
            break;
        }
        case 0x0E:
            // func_1681a: CPDestroyVehicle.
            destroyVehicle(agent, resolveVehicle(pChosen->target));
            break;
        default:
            break;
    }
}

PedInstance *CPManager::closestPlayerAgent(const PedInstance *pFrom) const {
    if (pMission_ == nullptr || pFrom == nullptr) {
        return nullptr;
    }
    WorldPoint fromPos(pFrom->position());
    PedInstance *pClosest = nullptr;
    double bestDistance = 0.0;
    for (size_t i = 0; i < pMission_->numPeds(); ++i) {
        PedInstance *p = pMission_->ped(i);
        if (p == nullptr || !p->isOurAgent() || p->isDead()) {
            continue;
        }
        double distance = p->distanceToPosition(fromPos);
        if (pClosest == nullptr || distance < bestDistance) {
            pClosest = p;
            bestDistance = distance;
        }
    }
    return pClosest;
}

void CPManager::followAndAttack(CPAgent &agent, PedInstance *pTarget, bool persuade) {
    // Original CPFollowAndAttackTarget (0x17300) / CPShootPerson (0x163f0).
    if (agent.pPed == nullptr || pTarget == nullptr) {
        return;
    }
    if (pTarget->isDead()) {
        // CPTargetAlive: a dead target makes the agent relax and go back to
        // its old state (CPGotoOldStateAndRelax).
        gotoOldStateAndRelax(agent, 0x7f);
        return;
    }
    PedInstance *pPed = agent.pPed;
    if (pPed->isInVehicle()) {
        return;
    }

    if (persuade) {
        persuadePerson(agent, pTarget);
        return;
    }

    // CPShootPerson: with a weapon that reaches the visible target, shoot at
    // its body centre; otherwise CPFollowAndAttackTarget walks up to the thing.
    // cp_i_can_see_and_shoot_person requires a clear shooting line first.
    WeaponInstance *pWeapon = pPed->selectedWeapon();
    bool canShoot = pWeapon != nullptr && shouldShootTarget(agent, pTarget)
        && pPed->isCloseTo(pTarget, pWeapon->range())
        && pMission_ != nullptr
        && pMission_->isLineOfSightClear(pPed, pTarget, pWeapon->range());
    if (canShoot) {
        if (pPed->isUsingWeapon()) {
            // Keep tracking the moving target while a burst is in progress.
            pPed->retargetShooting(pTarget);
        } else {
            WorldPoint aim(pTarget->position());
            aim.z += pTarget->sizeZ() / 2;
            pPed->addActionShootAt(aim, kShotAutonomous);
        }
    } else if (!pPed->isCurrentActionOfType(Action::kActTypeFollow)
            && !pPed->isCurrentActionOfType(Action::kActTypeFollowToShoot)
            && !pPed->isCurrentActionFromSource(Action::kActionAlt)) {
        // Do not replace an engage chain already installed by the hostile
        // behaviour (aim, follow-to-shoot, fire) with a plain follow: the two
        // would fight every turn and the ped would restart its walk in place.
        pPed->addActionFollowPed(pTarget);
    }
}

void CPManager::destroyVehicle(CPAgent &agent, Vehicle *pVehicle) {
    // Original CPDestroyVehicle (0x16930).
    if (agent.pPed == nullptr || pVehicle == nullptr) {
        return;
    }
    PedInstance *pPed = agent.pPed;
    if (pPed->isInVehicle()) {
        return;
    }
    WeaponInstance *pWeapon = pPed->selectedWeapon();
    bool canShoot = pWeapon != nullptr
        && pPed->isCloseTo(pVehicle, pWeapon->range())
        && pMission_ != nullptr
        && pMission_->isLineOfSightClear(pPed, pVehicle, pWeapon->range());
    if (canShoot) {
        WorldPoint aim(pVehicle->position());
        aim.z += pVehicle->sizeZ() / 2;
        pPed->addActionShootAt(aim, kShotAutonomous);
    } else if (!pPed->isCurrentActionOfType(Action::kActTypeWalk)) {
        pPed->addActionWalk(pVehicle->position(), false);
    }
}

PedInstance *CPManager::weakestPlayerAgent() const {
    if (pMission_ == nullptr) {
        return nullptr;
    }
    PedInstance *pWeakest = nullptr;
    long bestStrength = 0;
    for (size_t i = 0; i < pMission_->numPeds(); ++i) {
        PedInstance *p = pMission_->ped(i);
        if (p == nullptr || !p->isOurAgent() || p->isDead()) {
            continue;
        }
        long strength = 0;
        for (size_t w = 0; w < p->numWeapons(); ++w) {
            WeaponInstance *pWeapon = p->weapon(w);
            if (pWeapon == nullptr || pWeapon->ammoRemaining() <= 0) {
                continue;
            }
            strength += cpWeaponStrengthWeight(pWeapon->getClass()->getType());
        }
        // Original weakest_player (0x34590): multiply by the Chest mod
        // version + 1 (`(person[0x3c] & 0x60) >> 5) + 1`) and double the score
        // of a healthy agent (`person[0x14] > 4`).
        strength *= p->getChestArmourLevel() + 1;
        if (p->health() > 4) {
            strength *= 2;
        }
        if (pWeakest == nullptr || strength < bestStrength) {
            pWeakest = p;
            bestStrength = strength;
        }
    }
    return pWeakest;
}

bool CPManager::livingPlayerAgents() const {
    if (pMission_ == nullptr) {
        return false;
    }
    for (size_t i = 0; i < pMission_->numPeds(); ++i) {
        PedInstance *p = pMission_->ped(i);
        if (p != nullptr && p->isOurAgent() && !p->isDead()) {
            return true;
        }
    }
    return false;
}

uint8_t CPManager::teamObjective(uint8_t team) const {
    return team < teamObjectives_.size() ? teamObjectives_[team] : 0;
}

bool CPManager::shouldShootTarget(const CPAgent &agent, const PedInstance *pTarget) const {
    if (agent.pPed == nullptr || pTarget == nullptr) {
        return false;
    }
    // Original CPShouldIShootMyTarget (0x16260): the target's kind bits select
    // which bit of the agent's "can shoot" mask (`agent+1`, copied from
    // `level__CPFlags`) must be set.
    if (pTarget->type() != PedInstance::kPedTypeAgent) {
        // Other target kinds use the vehicle/other branches; the port only
        // calls this for peds, so keep the group test.
        return pTarget->objGroupID() != agent.pPed->objGroupID();
    }
    // An agent target: find its team among the computer-controlled agents.
    // A ped that is not one of them belongs to the human player's team.
    for (const CPAgent &targetAgent : agents_) {
        if (targetAgent.pPed == pTarget) {
            if (targetAgent.team == agent.team) {
                return false;  // own team: never shoot
            }
            return (agent.flags & 0x04) != 0;  // rival CPU team
        }
    }
    if (pTarget->objGroupID() == agent.pPed->objGroupID()) {
        return false;  // teammate of a synthetic/unregistered agent
    }
    return (agent.flags & 0x02) != 0;  // human player's agent
}

void CPManager::persuadePerson(CPAgent &agent, PedInstance *pTarget) {
    // Original CPPersuadePerson (0x16480): find the Persuadatron in the
    // inventory, make it the target thing and issue the use command. The port
    // selects it and applies the persuasion directly when in range; otherwise
    // the agent walks in.
    if (agent.pPed == nullptr || pTarget == nullptr || pTarget->isDead()) {
        return;
    }
    PedInstance *pPed = agent.pPed;
    WeaponInstance *pWeapon = pPed->selectedWeapon();
    if (pWeapon == nullptr || !pWeapon->isInstanceOf(Weapon::Persuadatron)) {
        cpSelectWeaponOfType(pPed, 0x01);  // original type code for the Persuadatron
        pWeapon = pPed->selectedWeapon();
    }
    if (pWeapon != nullptr && pWeapon->isInstanceOf(Weapon::Persuadatron)
            && pPed->canPersuade(pTarget, pWeapon->range())) {
        DamageToInflict dmg;
        dmg.dtype = kDmgTypePersuasion;
        dmg.d_owner = pPed;
        pTarget->insertHitAction(dmg);
    } else if (!pPed->isCurrentActionOfType(Action::kActTypeFollow)) {
        pPed->addActionFollowPed(pTarget);
    }
}

void CPManager::gotoOldStateAndRelax(CPAgent &agent, uint8_t action) {
    // Original CPGotoOldStateAndRelax (0x16380): clear the objective state and
    // issue an aim-reset followed by a target clear.
    agent.field5 = 0;
    agent.status = 0;
    processAction(agent, kCPActSetAim, 0x7f, 0x7f, 0x7f);
    processAction(agent, kCPActClearTarget, static_cast<int16_t>(action), 0, 0);
}

void CPManager::processAction(CPAgent &agent, uint8_t action,
        int16_t x, int16_t y, int16_t z) {
    // Original process_action (0x25a10): apply the command packet to the
    // agent's ped. The "group" variants iterate the four people of the
    // player's group; the port applies them to every agent of the same CP
    // team. The bridge reuses the same Revolt actions as
    // MissionManager::createScriptedActionsForPed.
    if (agent.pPed == nullptr) {
        return;
    }
    if (cpIsGroupAction(action)) {
        int memberIndex = 0;
        for (CPAgent &member : agents_) {
            if (member.team == agent.team && member.pPed != nullptr) {
                applyAction(member, action, x, y, z, memberIndex);
                ++memberIndex;
            }
        }
    } else {
        applyAction(agent, action, x, y, z, 0);
    }
}

namespace {
//! Converts an original 16-bit world coordinate to a `TilePoint`
//! (`WorldPoint(tile)` reconstructs it exactly, including negatives).
TilePoint cpWorldToTile(int wx, int wy, int wz) {
    return TilePoint(wx / 256, wy / 256, wz / 128, wx % 256, wy % 256, wz % 128);
}
}

void CPManager::applyAction(CPAgent &agent, uint8_t action,
        int16_t x, int16_t y, int16_t z, int memberIndex) {
    PedInstance *pPed = agent.pPed;
    if (pPed == nullptr) {
        return;
    }
    switch (action) {
        // ---- Movement -------------------------------------------------
        case kCPActGotoPoint:
        case kCPActGroupGotoPoint:
        case kCPActGroupFormation: {
            // The command packet coordinates are world units. The group variants
            // place the agents on a 2x2 grid around the packet tile: a 128-unit
            // spacing for kCPActGroupGotoPoint (func_25c58), a wider 512+128
            // spacing for kCPActGroupFormation (func_25cd6).
            int wx = x;
            int wy = y;
            if (action == kCPActGroupGotoPoint) {
                wx = (x & 0xff00) + ((memberIndex >> 1) << 7) + 0x40;
                wy = (y & 0xff00) + ((memberIndex & 1) << 7) + 0x40;
            } else if (action == kCPActGroupFormation) {
                wx = (x & 0xff00) + (((memberIndex >> 1) * 2 - 1) << 9)
                    + ((memberIndex >> 1) << 7) + 0x40;
                wy = (y & 0xff00) + (((memberIndex & 1) * 2 - 1) << 9)
                    + ((memberIndex & 1) << 7) + 0x40;
            }
            pPed->addActionWalk(cpWorldToTile(wx, wy, z), false);
            break;
        }
        case kCPActGotoThing:
        case kCPActGroupGotoThing:
            if (PedInstance *pTarget = resolvePed(x)) {
                pPed->addActionFollowPed(pTarget);
            } else if (Vehicle *pVehicle = resolveVehicle(x)) {
                pPed->addActionWalk(pVehicle->position(), false);
            }
            break;
        case kCPActFollowPerson:
        case kCPActGroupFollowPerson:
            if (PedInstance *pTarget = resolvePed(x)) {
                pPed->addActionFollowPed(pTarget);
            }
            break;

        // ---- Weapon ---------------------------------------------------
        case kCPActSelectWeapon:
        case kCPActGroupSelectWeapon:
            pPed->selectShootingWeaponWithAmmoIfEmptyHanded();
            break;
        case kCPActBestWeapon:
        case kCPActGroupBestWeapon:
        case kCPActGroupBestWeapon2:
            cpSelectBestWeapon(pPed);
            break;
        case kCPActGroupReloadWeapon:
            pPed->selectShootingWeaponWithAmmoIfEmptyHanded();
            break;
        case kCPActWeaponOfType:
            cpSelectWeaponOfType(pPed, static_cast<uint8_t>(x));
            break;

        // ---- Targeting ------------------------------------------------
        case kCPActSetTargetThing:
        case kCPActUseThing:
        case kCPActGroupUseThing:
            agent.targetThingIdx = x;
            break;
        case kCPActClearTarget:
        case kCPActGroupClearTarget:
            agent.targetThingIdx = 0;
            pPed->stopShooting();
            break;
        case kCPActUseWeapon:
        case kCPActGroupUseWeapon: {
            WorldPoint aim;
            aim.x = x;
            aim.y = y;
            aim.z = z;
            pPed->addActionShootAt(aim, kShotAutonomous);
            break;
        }

        // ---- State ----------------------------------------------------
        case kCPActAim:
        case kCPActGroupAim:
            // func_25bbb: stand and clear the command.
            pPed->stopShooting();
            break;
        case kCPActExplode:
        case kCPActGroupExplode:
            // func_267be/func_26a18 set health to a negative value directly.
            pPed->setHealth(-1);
            break;

        // ---- Outliers / no Revolt equivalent ------------------------
        case kCPActNetworkReload:
        case kCPActNetworkStop:
        case kCPActNetworkInit:
        case kCPActGroupNetworkInit:
        case kCPActSetPlayerOffset:
        case kCPActGroupSetPlayerOffset:
        case kCPActSetAimX:
        case kCPActSetAimY:
        case kCPActSetAimZ:
        case kCPActSetAim:
        case kCPActGroupSetAimX:
        case kCPActGroupSetAimY:
        case kCPActGroupSetAimZ:
        case kCPActGroupSetAim:
        case kCPActState1C:
        case kCPActGroupState1C:
        case kCPActState1F:
        case kCPActState20:
        case kCPActGroupState1F:
        case kCPActGroupState20:
        case kCPActLeaveVehicle:
        case kCPActGroupLeaveVehicle:
            // func_26362 / func_2640e: order the ped (or group) out of its
            // vehicle. The original sets person[0x19]/[0x58] = 7
            // (fn_S_PERSON_MOVE_OUT_OF_VEHICLE). The port drops the passenger.
            if (pPed->inVehicle() != nullptr) {
                Vehicle *pVehicle = pPed->inVehicle();
                pVehicle->dropPassenger(pPed);
                pPed->dropPersuadedFromCar(pVehicle);
            }
            break;
        default:
            break;
    }
}

void CPManager::configureObjective(CPAgent &agent, const CPObjective &objective) {
    // Original CPSetupNewObjective. Only the recoverable cases are handled;
    // type 4 (CPSetupDoMissionObjective) is deferred.
    switch (objective.type) {
        case kCPObjType3:
            agent.field5 = 0;
            agent.field6 = 0xFF;
            agent.targetThingIdx = 0;
            break;
        case kCPObjType4:
            // CPSetupDoMissionObjective(agent): sets up the mission objective.
            break;
        case kCPObjType7:
            agent.field6 = static_cast<uint8_t>(objective.x);
            break;
        case kCPObjType8:
        case kCPObjType9:
        case kCPObjType10:
            agent.targetThingIdx = objective.x;
            break;
        default:
            break;
    }
}

}  // namespace fs_knl
