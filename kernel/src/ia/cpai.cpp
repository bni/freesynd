/*
 *  FreeSynd - a remake of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2026  FreeSynd contributors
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

#include "fs-kernel/model/ipastim.h"
#include "fs-kernel/model/ped.h"
#include "fs-kernel/model/weapon.h"

namespace fs_knl {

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

    // Pick the objective the agent's team may perform (CPGetObjective) and run
    // its setup (CPSetupNewObjective).
    int objIndex = objectives_.getObjective(agent);
    agent.scratch = static_cast<uint32_t>(objIndex);
    if (objIndex >= 0) {
        configureObjective(agent, objectives_.objectiveAt(objIndex));
        executeObjective(agent, objectives_.objectiveAt(objIndex));
    }

    // Computer-controlled agents run at maximum alertness: the original boosts
    // their current IPA levels to the maximum (func_26c98). With FreeSynd's
    // capability model this raises perception, accuracy and reaction speed.
    agent.pPed->setIPAAmount(IPAStim::Adrenaline, IPAStim::kMaxAmount);
    agent.pPed->setIPAAmount(IPAStim::Perception, IPAStim::kMaxAmount);
    agent.pPed->setIPAAmount(IPAStim::Intelligence, IPAStim::kMaxAmount);
}

void CPManager::executeObjective(CPAgent &agent, const CPObjective &objective) {
    // Original CPDoObjectiveStep. The behaviour-driven cases are delegated to
    // the ped's behaviour components for now; handle the bridge-free ones.
    switch (objective.type) {
        case kCPObjType6:
            // func_168be: mark the agent's status.
            agent.status = 4;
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
