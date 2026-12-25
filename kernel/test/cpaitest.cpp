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
#include <catch2/catch_test_macros.hpp>

#include "fs-kernel/ia/cpai.h"
#include "fs-kernel/model/ped.h"
#include "fs-kernel/model/ipastim.h"

using fs_knl::CPAgent;
using fs_knl::CPObjective;
using fs_knl::CPObjectiveList;
using fs_knl::kCPObjNeedsWeapon;
using fs_knl::kCPObjTypeGoto;
using fs_knl::kCPObjectiveAnyOwner;

TEST_CASE( "CP objective list", "[kernel][cpai]" ) {
    SECTION( "firstObjectiveInList follows the next links to the end") {
        CPObjectiveList list;
        // 1 -> 2 -> 3 (3 has no next)
        list.objectiveAt(1).next = 2;
        list.objectiveAt(2).next = 3;
        list.objectiveAt(3).next = 0;

        REQUIRE( list.firstObjectiveInList(1) == 3 );
        // A step with no successor is its own first objective.
        REQUIRE( list.firstObjectiveInList(3) == 3 );
        // Out of range.
        REQUIRE( list.firstObjectiveInList(-1) == -1 );
        REQUIRE( list.firstObjectiveInList(200) == -1 );
    }

    SECTION( "firstObjectiveInList is robust against a cyclic list") {
        CPObjectiveList list;
        list.objectiveAt(1).next = 2;
        list.objectiveAt(2).next = 1;
        REQUIRE( list.firstObjectiveInList(1) == -1 );
    }

    SECTION( "canAgentDoMission checks team ownership") {
        CPObjectiveList list;
        CPAgent agent;
        agent.team = 2;

        CPObjective free = CPObjective();
        free.owner = kCPObjectiveAnyOwner;
        REQUIRE( list.canAgentDoMission(agent, free) );

        CPObjective mine = CPObjective();
        mine.owner = 2;
        REQUIRE( list.canAgentDoMission(agent, mine) );

        CPObjective other = CPObjective();
        other.owner = 3;
        REQUIRE_FALSE( list.canAgentDoMission(agent, other) );
    }

    SECTION( "canAgentDoMission checks the type-3 team binding") {
        CPObjectiveList list;
        CPAgent agent;
        agent.team = 4;

        CPObjective obj = CPObjective();
        obj.owner = kCPObjectiveAnyOwner;
        obj.type = fs_knl::kCPObjType3;
        obj.x = 4;
        REQUIRE( list.canAgentDoMission(agent, obj) );

        obj.x = 5;
        REQUIRE_FALSE( list.canAgentDoMission(agent, obj) );
    }

    SECTION( "getObjective returns a free objective of the agent's team") {
        CPObjectiveList list;

        // Objective 1 is bound to another team.
        list.objectiveAt(1).owner = 9;
        list.objectiveAt(1).type = kCPObjTypeGoto;

        // Objective 2 is skipped (flag 0x10).
        list.objectiveAt(2).flags = fs_knl::kCPObjFlag10;
        list.objectiveAt(2).type = kCPObjTypeGoto;

        // Objective 3 is a valid free objective for team 1.
        list.objectiveAt(3).owner = 1;
        list.objectiveAt(3).type = kCPObjTypeGoto;

        CPAgent agent;
        agent.team = 1;
        REQUIRE( list.getObjective(agent) == 3 );
    }

    SECTION( "getObjective skips objectives with a successor and prefers one") {
        CPObjectiveList list;
        // Objective 1 is a list head (has a successor), so not free.
        list.objectiveAt(1).owner = kCPObjectiveAnyOwner;
        list.objectiveAt(1).next = 2;
        list.objectiveAt(2).owner = kCPObjectiveAnyOwner;

        CPAgent agent;
        agent.team = 1;
        REQUIRE( list.getObjective(agent) == 2 );
    }

    SECTION( "getObjective returns -1 when nothing is available") {
        CPObjectiveList list;
        list.objectiveAt(1).owner = 9;   // other team only
        CPAgent agent;
        agent.team = 1;
        REQUIRE( list.getObjective(agent) == -1 );
    }
}

TEST_CASE( "CP turn manager", "[kernel][cpai]" ) {
    SECTION( "a turn runs every process_interval ticks") {
        fs_knl::CPManager mgr;
        mgr.setConfig(1, 1, 3, 0);
        CPAgent agent;
        agent.status = 2;
        agent.team = 1;
        mgr.setAgents({agent});

        // interval 3 -> turns at ticks 3 and 6.
        for (int i = 0; i < 8; ++i) {
            mgr.process();
        }
        REQUIRE( mgr.turnCount() == 2 );
        REQUIRE( mgr.processTimer() == 8 );
        REQUIRE( mgr.lastProcessTime() == 6 );
    }

    SECTION( "interval 0 runs a turn every tick") {
        fs_knl::CPManager mgr;
        mgr.setConfig(1, 1, 0, 0);
        CPAgent agent;
        agent.status = 2;
        mgr.setAgents({agent});
        for (int i = 0; i < 5; ++i) {
            mgr.process();
        }
        REQUIRE( mgr.turnCount() == 5 );
    }

    SECTION( "idle agents are skipped but the turn still counts") {
        fs_knl::CPManager mgr;
        mgr.setConfig(1, 1, 0, 0);
        CPAgent idle;
        idle.status = 0x0D;
        mgr.setAgents({idle});
        mgr.process();
        REQUIRE( mgr.turnCount() == 1 );
        // doTurn did not run, so the objective scratch is unchanged.
        REQUIRE( mgr.agents()[0].scratch == 0 );
    }

    SECTION( "setAgents resets the counters") {
        fs_knl::CPManager mgr;
        mgr.setConfig(1, 1, 0, 0);
        CPAgent agent;
        agent.status = 2;
        mgr.setAgents({agent});
        mgr.process();
        mgr.process();
        REQUIRE( mgr.turnCount() == 2 );
        mgr.setAgents({agent});
        REQUIRE( mgr.turnCount() == 0 );
        REQUIRE( mgr.processTimer() == 0 );
    }

    SECTION( "a turn boosts the agent's IPA levels to maximum") {
        fs_knl::CPManager mgr;
        mgr.setConfig(1, 1, 0, 0);

        fs_knl::PedInstance ped(1, nullptr, fs_knl::PedInstance::kPedTypeAgent, false, 128);
        ped.adrenaline().setAmount(50);
        ped.perception().setAmount(50);
        ped.intelligence().setAmount(50);

        CPAgent agent;
        agent.status = 2;
        agent.pPed = &ped;
        mgr.setAgents({agent});
        mgr.process();

        REQUIRE( ped.adrenaline().amount() == IPAStim::kMaxAmount );
        REQUIRE( ped.perception().amount() == IPAStim::kMaxAmount );
        REQUIRE( ped.intelligence().amount() == IPAStim::kMaxAmount );
    }

    SECTION( "a turn sets up the objective") {
        fs_knl::CPManager mgr;
        mgr.setConfig(1, 1, 0, 0);

        CPObjectiveList objs;
        objs.objectiveAt(1).owner = kCPObjectiveAnyOwner;
        objs.objectiveAt(1).type = fs_knl::kCPObjType8;
        objs.objectiveAt(1).x = 42;
        mgr.setObjectives(std::move(objs));

        fs_knl::PedInstance ped(1, nullptr, fs_knl::PedInstance::kPedTypeAgent, false, 128);
        CPAgent agent;
        agent.status = 2;
        agent.pPed = &ped;
        mgr.setAgents({agent});
        mgr.process();

        // CPSetupNewObjective: type 8 stores objective.x as the target thing.
        REQUIRE( mgr.agents()[0].targetThingIdx == 42 );
        REQUIRE( mgr.agents()[0].scratch == 1 );
    }

    SECTION( "a type-6 objective sets the agent status") {
        fs_knl::CPManager mgr;
        mgr.setConfig(1, 1, 0, 0);

        CPObjectiveList objs;
        objs.objectiveAt(1).owner = kCPObjectiveAnyOwner;
        objs.objectiveAt(1).type = fs_knl::kCPObjType6;
        mgr.setObjectives(std::move(objs));

        fs_knl::PedInstance ped(1, nullptr, fs_knl::PedInstance::kPedTypeAgent, false, 128);
        CPAgent agent;
        agent.status = 2;
        agent.pPed = &ped;
        mgr.setAgents({agent});
        mgr.process();

        // func_168be: agent[+3] = 4.
        REQUIRE( mgr.agents()[0].status == 4 );
    }
}
