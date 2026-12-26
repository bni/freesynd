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
#include <catch2/catch_test_macros.hpp>

#include "fs-kernel/ia/cpai.h"
#include "fs-kernel/model/ped.h"
#include "fs-kernel/model/ipastim.h"
#include "testcase.h"

using fs_knl::CPAgent;
using fs_knl::CPManager;
using fs_knl::CPObjective;
using fs_knl::CPObjectiveList;
using fs_knl::kCPObjNeedsWeapon;
using fs_knl::kCPObjTypeGoto;
using fs_knl::kCPObjectiveAnyOwner;
using fs_knl::PedInstance;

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

    SECTION( "a turn leaves the agent's IPA levels unchanged") {
        // The original has no per-turn IPA boost: func_26c98 is
        // choose_best_weapon, and the CP agents' capabilities come from their
        // mods (level__CPLvlInit).
        fs_knl::CPManager mgr;
        mgr.setConfig(1, 1, 0, 0);

        fs_knl::PedInstance ped(1, nullptr, fs_knl::PedInstance::kPedTypeAgent, false, 128);
        ped.adrenaline().setAmount(50);
        ped.perception().setAmount(50);
        ped.intelligence().setAmount(50);
        const uint8_t adrenalineAmount = ped.adrenaline().amount256();
        const uint8_t perceptionAmount = ped.perception().amount256();
        const uint8_t intelligenceAmount = ped.intelligence().amount256();

        CPAgent agent;
        agent.status = 2;
        agent.pPed = &ped;
        mgr.setAgents({agent});
        mgr.process();

        REQUIRE( ped.adrenaline().amount256() == adrenalineAmount );
        REQUIRE( ped.perception().amount256() == perceptionAmount );
        REQUIRE( ped.intelligence().amount256() == intelligenceAmount );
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

/*!
 * Builds a CP agent slot that drives the given ped and runs a single turn.
 */
static void runCPTurn(MissionScenario &scenario, PedInstance *pPed, CPObjective objective,
        std::unordered_map<int16_t, PedInstance *> pedTargets = {},
        std::unordered_map<int16_t, fs_knl::Vehicle *> vehicleTargets = {}) {
    CPManager &mgr = scenario.mission().cpManager();
    mgr.setMission(&scenario.mission());
    mgr.setConfig(1, 1, 0, 0);

    CPObjectiveList objs;
    objs.objectiveAt(1) = objective;
    mgr.setObjectives(std::move(objs));
    mgr.setTargets(std::move(pedTargets), std::move(vehicleTargets));

    CPAgent agent;
    agent.status = 2;
    agent.team = 0;
    // Can-shoot mask (original `level__CPFlags`): shoot the human player's
    // agents (0x02) and rival CPU teams (0x04).
    agent.flags = 0x06;
    agent.pPed = pPed;
    mgr.setAgents({agent});
    mgr.process();
}

TEST_CASE( "CP objective behaviours", "[kernel][cpai]" ) {
    SECTION( "closestPlayerAgent returns the nearest player agent") {
        MissionScenario scenario;
        PedInstance *pFar = scenario.addPlayerAgent(20, 10);
        PedInstance *pNear = scenario.addPlayerAgent(8, 10);
        PedInstance *pEnemy = scenario.addPed(PedInstance::kPedTypeAgent, 10, 10);

        CPManager mgr;
        mgr.setMission(&scenario.mission());
        REQUIRE( mgr.closestPlayerAgent(pEnemy) == pNear );
        REQUIRE( mgr.closestPlayerAgent(pEnemy) != pFar );
    }

    SECTION( "a type-8 objective without a weapon follows the target ped") {
        MissionScenario scenario;
        PedInstance *pTarget = scenario.addPlayerAgent(20, 10);
        PedInstance *pEnemy = scenario.addPed(PedInstance::kPedTypeAgent, 10, 10);

        CPObjective obj;
        obj.owner = kCPObjectiveAnyOwner;
        obj.type = fs_knl::kCPObjType8;
        obj.x = 42;
        runCPTurn(scenario, pEnemy, obj, {{42, pTarget}}, {});

        // configureObjective stored the thing index; executeObjective resolved it.
        REQUIRE( pEnemy->isCurrentActionOfType(fs_knl::Action::kActTypeFollow) );
    }

    SECTION( "a type-10 objective walks toward the target vehicle when out of range") {
        MissionScenario scenario;
        PedInstance *pEnemy = scenario.addPed(PedInstance::kPedTypeAgent, 10, 10);
        fs_knl::GenericCar *pCar = scenario.addCar(20, 20);

        CPObjective obj;
        obj.owner = kCPObjectiveAnyOwner;
        obj.type = fs_knl::kCPObjType10;
        obj.x = 7;
        runCPTurn(scenario, pEnemy, obj, {}, {{7, pCar}});

        REQUIRE( pEnemy->isCurrentActionOfType(fs_knl::Action::kActTypeWalk) );
    }

    SECTION( "a type-1 objective runs its step through process_action") {
        MissionScenario scenario;
        PedInstance *pEnemy = scenario.addPed(PedInstance::kPedTypeAgent, 10, 10);

        CPObjective obj;
        obj.owner = kCPObjectiveAnyOwner;
        obj.type = kCPObjTypeGoto;
        obj.stepType = fs_knl::kCPActSetTargetThing;
        obj.x = 99;
        runCPTurn(scenario, pEnemy, obj);

        REQUIRE( scenario.mission().cpManager().agents()[0].targetThingIdx == 99 );
    }

    SECTION( "process_action clears the target ped") {
        MissionScenario scenario;
        PedInstance *pEnemy = scenario.addPed(PedInstance::kPedTypeAgent, 10, 10);

        CPObjective obj;
        obj.owner = kCPObjectiveAnyOwner;
        obj.type = kCPObjTypeGoto;
        obj.stepType = fs_knl::kCPActClearTarget;
        runCPTurn(scenario, pEnemy, obj);

        REQUIRE( scenario.mission().cpManager().agents()[0].targetThingIdx == 0 );
    }

    SECTION( "a leave-vehicle step ejects the agent from its car") {
        MissionScenario scenario;
        PedInstance *pEnemy = scenario.addPed(PedInstance::kPedTypeAgent, 10, 10);
        fs_knl::GenericCar *pCar = scenario.addCar(10, 10);
        pCar->setDriver(pEnemy);
        REQUIRE( pEnemy->inVehicle() == pCar );

        // Original process_action 0x19 (func_26362) sets state 7
        // MOVE_OUT_OF_VEHICLE; the port drops the passenger.
        CPObjective obj;
        obj.owner = kCPObjectiveAnyOwner;
        obj.type = kCPObjTypeGoto;
        obj.stepType = fs_knl::kCPActLeaveVehicle;
        runCPTurn(scenario, pEnemy, obj);

        REQUIRE( pEnemy->inVehicle() == nullptr );
    }
}

TEST_CASE( "CP player helpers", "[kernel][cpai]" ) {
    SECTION( "weakestPlayerAgent picks the lowest combat strength") {
        MissionScenario scenario;
        PedInstance *pHeavy = scenario.addPlayerAgent(10, 10);
        PedInstance *pLight = scenario.addPlayerAgent(12, 10);
        scenario.giveWeapon(pHeavy, fs_knl::Weapon::Laser);
        scenario.giveWeapon(pLight, fs_knl::Weapon::Pistol);

        CPManager mgr;
        mgr.setMission(&scenario.mission());
        // Laser weighs 112, Pistol 1: the pistol carrier is the weakest.
        REQUIRE( mgr.weakestPlayerAgent() == pLight );
    }

    SECTION( "the chest mod and health weight the combat strength") {
        // Both carry a pistol, so the weapon sum treats them as equal. The
        // original multiplies by (Chest version + 1) and doubles a healthy
        // agent: the unarmoured, low-health one must win.
        MissionScenario scenario;
        PedInstance *pStrong = scenario.addPlayerAgent(10, 10);
        PedInstance *pWeak = scenario.addPlayerAgent(12, 10);
        scenario.giveWeapon(pStrong, fs_knl::Weapon::Pistol);
        scenario.giveWeapon(pWeak, fs_knl::Weapon::Pistol);
        pStrong->addMod(scenario.mod(fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_V3));
        pStrong->setStartHealth(20, true);  // healthy -> x2
        pWeak->setStartHealth(4, true);     // not > 4 -> x1

        CPManager mgr;
        mgr.setMission(&scenario.mission());
        REQUIRE( mgr.weakestPlayerAgent() == pWeak );
    }

    SECTION( "a type-3 objective with no target engages the weakest player in range") {
        MissionScenario scenario;
        // The strongest player is far, the weakest is within detection range:
        // the fallback only reacts when the player is close.
        PedInstance *pHeavy = scenario.addPlayerAgent(25, 25);
        PedInstance *pLight = scenario.addPlayerAgent(4, 2);
        scenario.giveWeapon(pHeavy, fs_knl::Weapon::Laser);
        scenario.giveWeapon(pLight, fs_knl::Weapon::Pistol);
        PedInstance *pEnemy = scenario.addPed(PedInstance::kPedTypeAgent, 2, 2);
        // The faithful detection range comes from the best held weapon; without
        // one it is 0 and the objective never picks a target.
        scenario.giveWeapon(pEnemy, fs_knl::Weapon::Pistol);

        CPObjective obj;
        obj.owner = kCPObjectiveAnyOwner;
        obj.type = fs_knl::kCPObjType3;
        runCPTurn(scenario, pEnemy, obj);

        // The close, weak player is in weapon range, so the agent fires.
        REQUIRE( pEnemy->isUsingWeapon() );
    }

    SECTION( "a type-5 objective stores the team's list start") {
        MissionScenario scenario;
        PedInstance *pEnemy = scenario.addPed(PedInstance::kPedTypeAgent, 10, 10);

        CPObjective obj;
        obj.owner = kCPObjectiveAnyOwner;
        obj.type = fs_knl::kCPObjType5;
        obj.x = 7;
        runCPTurn(scenario, pEnemy, obj);

        REQUIRE( scenario.mission().cpManager().teamObjective(0) == 7 );
    }

    SECTION( "a turn refills the wielded weapon to a quarter magazine") {
        MissionScenario scenario;
        PedInstance *pEnemy = scenario.addPed(PedInstance::kPedTypeAgent, 10, 10);
        fs_knl::WeaponInstance *pWeapon =
            scenario.giveWeapon(pEnemy, fs_knl::Weapon::Uzi);
        pWeapon->setAmmoRemaining(1);
        int expected = pWeapon->ammoCapacity() / 4;

        CPManager mgr;
        mgr.setConfig(1, 1, 0, 0);
        CPAgent agent;
        agent.status = 2;
        agent.team = 0;
        agent.pPed = pEnemy;
        mgr.setAgents({agent});
        mgr.process();

        REQUIRE( pWeapon->ammoRemaining() == expected );
    }

    SECTION( "livingPlayerAgents is true while a player agent lives") {
        MissionScenario scenario;
        scenario.addPlayerAgent(10, 10);
        scenario.addPed(PedInstance::kPedTypeAgent, 5, 5);

        CPManager mgr;
        mgr.setMission(&scenario.mission());
        REQUIRE( mgr.livingPlayerAgents() );
    }

    SECTION( "an agent shoots a visible target in range") {
        MissionScenario scenario;
        PedInstance *pTarget = scenario.addPlayerAgent(25, 10);
        PedInstance *pEnemy = scenario.addPed(PedInstance::kPedTypeAgent, 10, 10);
        scenario.giveWeapon(pEnemy, fs_knl::Weapon::LongRange);

        CPObjective obj;
        obj.owner = kCPObjectiveAnyOwner;
        obj.type = fs_knl::kCPObjType8;
        obj.x = 5;
        runCPTurn(scenario, pEnemy, obj, {{5, pTarget}}, {});

        REQUIRE( pEnemy->isUsingWeapon() );
    }

    SECTION( "an agent with a wall in the way walks instead of shooting") {
        MissionScenario scenario;
        PedInstance *pTarget = scenario.addPlayerAgent(25, 10);
        PedInstance *pEnemy = scenario.addPed(PedInstance::kPedTypeAgent, 10, 10);
        scenario.giveWeapon(pEnemy, fs_knl::Weapon::LongRange);
        scenario.addWall(17, 10, MissionScenario::kWalkLevel);
        scenario.addWall(18, 10, MissionScenario::kWalkLevel);

        CPObjective obj;
        obj.owner = kCPObjectiveAnyOwner;
        obj.type = fs_knl::kCPObjType8;
        obj.x = 5;
        runCPTurn(scenario, pEnemy, obj, {{5, pTarget}}, {});

        REQUIRE_FALSE( pEnemy->isUsingWeapon() );
        REQUIRE( pEnemy->isCurrentActionOfType(fs_knl::Action::kActTypeFollow) );
    }

    SECTION( "an agent follows rather than shoots a member of its own group") {
        MissionScenario scenario;
        PedInstance *pBuddy = scenario.addPed(PedInstance::kPedTypeAgent, 12, 10);
        PedInstance *pEnemy = scenario.addPed(PedInstance::kPedTypeAgent, 10, 10);
        // In pistol range of the buddy, but both are enemy agents.
        scenario.giveWeapon(pEnemy, fs_knl::Weapon::Pistol);

        CPObjective obj;
        obj.owner = kCPObjectiveAnyOwner;
        obj.type = fs_knl::kCPObjType8;
        obj.x = 5;
        runCPTurn(scenario, pEnemy, obj, {{5, pBuddy}}, {});

        REQUIRE( pEnemy->isCurrentActionOfType(fs_knl::Action::kActTypeFollow) );
    }
}

TEST_CASE( "CP nearest-player objective stays idle until close", "[kernel][cpai]" ) {
    auto runType7 = [](MissionScenario &scenario, PedInstance *pEnemy) {
        CPManager &mgr = scenario.mission().cpManager();
        mgr.setMission(&scenario.mission());
        mgr.setConfig(1, 1, 0, 0);
        CPObjectiveList objs;
        objs.objectiveAt(1).owner = kCPObjectiveAnyOwner;
        objs.objectiveAt(1).type = fs_knl::kCPObjType7;
        mgr.setObjectives(std::move(objs));
        CPAgent agent;
        agent.status = 2;
        agent.team = 0;
        agent.flags = 0x06;  // shoot the human player's agents
        agent.pPed = pEnemy;
        mgr.setAgents({agent});
        mgr.process();
    };

    SECTION( "a distant player is ignored") {
        MissionScenario scenario;
        scenario.addPlayerAgent(35, 35);
        PedInstance *pEnemy = scenario.addPed(PedInstance::kPedTypeAgent, 2, 2);
        scenario.giveWeapon(pEnemy, fs_knl::Weapon::Minigun);

        runType7(scenario, pEnemy);

        // No order and no shot: the agent stands guard.
        REQUIRE( pEnemy->currentAction() == nullptr );
        REQUIRE_FALSE( pEnemy->isUsingWeapon() );
    }

    SECTION( "a close player is engaged") {
        MissionScenario scenario;
        scenario.addPlayerAgent(5, 2);
        PedInstance *pEnemy = scenario.addPed(PedInstance::kPedTypeAgent, 2, 2);
        scenario.giveWeapon(pEnemy, fs_knl::Weapon::Pistol);

        runType7(scenario, pEnemy);

        REQUIRE( pEnemy->isUsingWeapon() );
    }
}

TEST_CASE( "CP process_action bridge", "[kernel][cpai]" ) {
    SECTION( "a group command reaches every agent of the team") {
        MissionScenario scenario;
        PedInstance *pOne = scenario.addPed(PedInstance::kPedTypeAgent, 10, 10);
        PedInstance *pTwo = scenario.addPed(PedInstance::kPedTypeAgent, 12, 10);

        CPManager &mgr = scenario.mission().cpManager();
        mgr.setConfig(1, 2, 0, 0);

        CPObjectiveList objs;
        objs.objectiveAt(1).owner = kCPObjectiveAnyOwner;
        objs.objectiveAt(1).type = kCPObjTypeGoto;
        objs.objectiveAt(1).stepType = fs_knl::kCPActGroupGotoPoint;
        // The command packet coordinates are world units (the original
        // process_action stores packet[0] directly in person[0x2e]).
        objs.objectiveAt(1).x = 5 * 256;
        objs.objectiveAt(1).y = 10 * 256;
        objs.objectiveAt(1).z = 1 * 128;
        mgr.setObjectives(std::move(objs));

        CPAgent a1;
        a1.status = 2; a1.team = 0; a1.pPed = pOne;
        CPAgent a2;
        a2.status = 2; a2.team = 0; a2.pPed = pTwo;
        mgr.setAgents({a1, a2});
        mgr.process();

        REQUIRE( pOne->isCurrentActionOfType(fs_knl::Action::kActTypeWalk) );
        REQUIRE( pTwo->isCurrentActionOfType(fs_knl::Action::kActTypeWalk) );
        // kCPActGroupGotoPoint (func_25c58) places the team on a 2x2 grid around
        // the packet tile: member 0 -> +(0x40, 0x40), member 1 -> +(0x40, 0xc0).
        auto *pWalkOne = static_cast<fs_knl::WalkAction *>(pOne->currentAction());
        auto *pWalkTwo = static_cast<fs_knl::WalkAction *>(pTwo->currentAction());
        REQUIRE( pWalkOne->destination().tx == 5 );
        REQUIRE( pWalkOne->destination().ox == 0x40 );
        REQUIRE( pWalkOne->destination().ty == 10 );
        REQUIRE( pWalkOne->destination().oy == 0x40 );
        REQUIRE( pWalkTwo->destination().tx == 5 );
        REQUIRE( pWalkTwo->destination().ox == 0x40 );
        REQUIRE( pWalkTwo->destination().ty == 10 );
        REQUIRE( pWalkTwo->destination().oy == 0xc0 );
    }

    SECTION( "best-weapon selects the highest-ranked loaded weapon") {
        MissionScenario scenario;
        PedInstance *pEnemy = scenario.addPed(PedInstance::kPedTypeAgent, 10, 10);
        scenario.giveWeapon(pEnemy, fs_knl::Weapon::Pistol);
        fs_knl::WeaponInstance *pLaser = scenario.giveWeapon(pEnemy, fs_knl::Weapon::Laser);
        pEnemy->selectWeapon(static_cast<size_t>(0));  // start on the pistol

        CPObjective obj;
        obj.owner = kCPObjectiveAnyOwner;
        obj.type = kCPObjTypeGoto;
        obj.stepType = fs_knl::kCPActBestWeapon;
        runCPTurn(scenario, pEnemy, obj);

        REQUIRE( pEnemy->selectedWeapon() == pLaser );
    }

    SECTION( "weapon-of-type selects that weapon") {
        MissionScenario scenario;
        PedInstance *pEnemy = scenario.addPed(PedInstance::kPedTypeAgent, 10, 10);
        fs_knl::WeaponInstance *pLaser = scenario.giveWeapon(pEnemy, fs_knl::Weapon::Laser);
        // Giving the pistol last leaves it selected.
        scenario.giveWeapon(pEnemy, fs_knl::Weapon::Pistol);

        CPObjective obj;
        obj.owner = kCPObjectiveAnyOwner;
        obj.type = kCPObjTypeGoto;
        obj.stepType = fs_knl::kCPActWeaponOfType;
        obj.x = 0x07;  // original type code for the Laser
        runCPTurn(scenario, pEnemy, obj);

        REQUIRE( pEnemy->selectedWeapon() == pLaser );
    }

    SECTION( "an explode command kills the agent") {
        MissionScenario scenario;
        PedInstance *pEnemy = scenario.addPed(PedInstance::kPedTypeAgent, 10, 10);

        CPObjective obj;
        obj.owner = kCPObjectiveAnyOwner;
        obj.type = kCPObjTypeGoto;
        obj.stepType = fs_knl::kCPActExplode;
        runCPTurn(scenario, pEnemy, obj);

        REQUIRE( pEnemy->isDead() );
    }
}

TEST_CASE( "autonomous automatic burst is time-bounded", "[kernel][cpai]" ) {
    MissionScenario scenario;
    PedInstance *pShooter = scenario.addPed(PedInstance::kPedTypeAgent, 10, 10);
    scenario.giveWeapon(pShooter, fs_knl::Weapon::Minigun);

    fs_knl::TilePoint pos = pShooter->position();
    fs_knl::WorldPoint aim;
    aim.x = pos.tx * 256 + pos.ox + 256;
    aim.y = pos.ty * 256 + pos.oy;
    aim.z = pos.tz * 128 + pos.oz;
    pShooter->addActionShootAt(aim, fs_knl::kShotAutonomous);
    REQUIRE( pShooter->isUsingWeapon() );

    // Run the use-weapon action directly, without the behaviour re-engaging.
    // The burst lasts at most 2 s; the reaction wait that follows adds to it.
    int steps = 10000 / MissionScenario::kTickDuration;
    for (int i = 0; i < steps && pShooter->isUsingWeapon(); ++i) {
        pShooter->executeUseWeaponAction(MissionScenario::kTickDuration, &scenario.mission());
    }
    // The autonomous burst must end on its own, before the magazine is empty.
    REQUIRE_FALSE( pShooter->isUsingWeapon() );
    REQUIRE( pShooter->selectedWeapon() != nullptr );
    REQUIRE( pShooter->selectedWeapon()->ammoRemaining() > 0 );
}

TEST_CASE( "CP access card and persuasion", "[kernel][cpai]" ) {
    SECTION( "a type-2 objective selects the access card") {
        MissionScenario scenario;
        PedInstance *pEnemy = scenario.addPed(PedInstance::kPedTypeAgent, 10, 10);
        scenario.giveWeapon(pEnemy, fs_knl::Weapon::Pistol);
        fs_knl::WeaponInstance *pCard = scenario.giveWeapon(pEnemy, fs_knl::Weapon::AccessCard);
        // Leave the pistol in hand so the objective has to switch.
        pEnemy->selectWeapon(static_cast<size_t>(0));

        CPObjective obj;
        obj.owner = kCPObjectiveAnyOwner;
        obj.type = fs_knl::kCPObjType2;
        runCPTurn(scenario, pEnemy, obj);

        REQUIRE( pEnemy->selectedWeapon() == pCard );
    }

    SECTION( "a type-9 objective selects the Persuadatron") {
        MissionScenario scenario;
        PedInstance *pTarget = scenario.addPlayerAgent(30, 30);
        PedInstance *pEnemy = scenario.addPed(PedInstance::kPedTypeAgent, 10, 10);
        fs_knl::WeaponInstance *pPersuadatron =
            scenario.giveWeapon(pEnemy, fs_knl::Weapon::Persuadatron);

        CPObjective obj;
        obj.owner = kCPObjectiveAnyOwner;
        obj.type = fs_knl::kCPObjType9;
        obj.x = 3;
        runCPTurn(scenario, pEnemy, obj, {{3, pTarget}}, {});

        REQUIRE( pEnemy->selectedWeapon() == pPersuadatron );
    }
}

/*!
 * Runs a single CP turn for a type-4 objective with the given mission objective.
 */
static void runMissionObjectiveTurn(MissionScenario &scenario, PedInstance *pEnemy,
        const fs_knl::CPMissionObjective &missionObjective,
        std::unordered_map<int16_t, PedInstance *> pedTargets = {},
        std::unordered_map<int16_t, fs_knl::Vehicle *> vehicleTargets = {},
        std::unordered_map<int16_t, fs_knl::WeaponInstance *> weaponTargets = {}) {
    CPManager &mgr = scenario.mission().cpManager();
    mgr.setConfig(1, 1, 0, 0);
    mgr.setMissionObjectives({missionObjective});
    mgr.setTargets(std::move(pedTargets), std::move(vehicleTargets));
    mgr.setWeaponTargets(std::move(weaponTargets));

    CPObjectiveList objs;
    objs.objectiveAt(1).owner = kCPObjectiveAnyOwner;
    objs.objectiveAt(1).type = fs_knl::kCPObjType4;
    mgr.setObjectives(std::move(objs));

    CPAgent agent;
    agent.status = 2;
    agent.team = 0;
    agent.flags = 0x06;  // shoot the human player's agents
    agent.pPed = pEnemy;
    mgr.setAgents({agent});
    mgr.process();
}

TEST_CASE( "CP mission objective type 4", "[kernel][cpai]" ) {
    SECTION( "an assassinate objective follows the target ped") {
        MissionScenario scenario;
        PedInstance *pTarget = scenario.addPlayerAgent(30, 30);
        PedInstance *pEnemy = scenario.addPed(PedInstance::kPedTypeAgent, 10, 10);

        fs_knl::CPMissionObjective mo;
        mo.active = true;
        mo.state = 0x02;  // assassinate
        mo.target = 9;
        runMissionObjectiveTurn(scenario, pEnemy, mo, {{9, pTarget}}, {});

        REQUIRE( pEnemy->isCurrentActionOfType(fs_knl::Action::kActTypeFollow) );
    }

    SECTION( "a destroy-vehicle objective walks toward the vehicle") {
        MissionScenario scenario;
        PedInstance *pEnemy = scenario.addPed(PedInstance::kPedTypeAgent, 10, 10);
        fs_knl::GenericCar *pCar = scenario.addCar(20, 20);

        fs_knl::CPMissionObjective mo;
        mo.active = true;
        mo.state = 0x0E;  // destroy vehicle
        mo.target = 7;
        runMissionObjectiveTurn(scenario, pEnemy, mo, {}, {{7, pCar}});

        REQUIRE( pEnemy->isCurrentActionOfType(fs_knl::Action::kActTypeWalk) );
    }

    SECTION( "an equipment objective is skipped when the weapon is already owned") {
        MissionScenario scenario;
        PedInstance *pEnemy = scenario.addPed(PedInstance::kPedTypeAgent, 10, 10);
        fs_knl::WeaponInstance *pOwned =
            scenario.giveWeapon(pEnemy, fs_knl::Weapon::AccessCard);

        fs_knl::CPMissionObjective mo;
        mo.active = true;
        mo.state = 0x05;  // equipment acquisition
        mo.target = 5;
        runMissionObjectiveTurn(scenario, pEnemy, mo, {}, {}, {{5, pOwned}});

        // The only objective is skipped: no pickup action is started.
        REQUIRE( pEnemy->currentAction() == nullptr );
    }

    SECTION( "an equipment objective picks up a weapon the agent does not own") {
        MissionScenario scenario;
        PedInstance *pOwner = scenario.addPlayerAgent(12, 10);
        PedInstance *pEnemy = scenario.addPed(PedInstance::kPedTypeAgent, 10, 10);
        fs_knl::WeaponInstance *pWeapon =
            scenario.giveWeapon(pOwner, fs_knl::Weapon::Pistol);

        fs_knl::CPMissionObjective mo;
        mo.active = true;
        mo.state = 0x05;  // equipment acquisition
        mo.target = 5;
        runMissionObjectiveTurn(scenario, pEnemy, mo, {}, {}, {{5, pWeapon}});

        // createActionPickup starts with a walk to the weapon.
        REQUIRE( pEnemy->isCurrentActionOfType(fs_knl::Action::kActTypeWalk) );
    }
}

/*!
 * `CPShouldIShootMyTarget` (0x16260) compares the target's kind bits with the
 * agent's "can shoot" mask (`level__CPFlags`, carried in `CPAgent::flags`).
 * For an agent target the team decides: the agent's own team is never shot, a
 * rival CPU team needs bit 0x04 and the human player's agents need bit 0x02.
 */
TEST_CASE( "CP can-shoot mask", "[kernel][cpai]" ) {
    MissionScenario scenario;
    PedInstance *pPlayer = scenario.addPlayerAgent(5, 5);
    PedInstance *pRival = scenario.addPed(PedInstance::kPedTypeAgent, 10, 10);
    PedInstance *pOwn = scenario.addPed(PedInstance::kPedTypeAgent, 11, 10);

    CPManager mgr;
    mgr.setMission(&scenario.mission());
    CPAgent shooter;
    shooter.status = 2;
    shooter.team = 0;
    shooter.pPed = pOwn;
    CPAgent rival;
    rival.status = 2;
    rival.team = 1;
    rival.pPed = pRival;
    mgr.setAgents({shooter, rival});

    SECTION( "a human player's agent needs bit 0x02") {
        shooter.flags = 0x02;
        REQUIRE( mgr.shouldShootTarget(shooter, pPlayer) );
        shooter.flags = 0x04;
        REQUIRE_FALSE( mgr.shouldShootTarget(shooter, pPlayer) );
    }

    SECTION( "a rival CPU team needs bit 0x04") {
        shooter.flags = 0x04;
        REQUIRE( mgr.shouldShootTarget(shooter, pRival) );
        shooter.flags = 0x02;
        REQUIRE_FALSE( mgr.shouldShootTarget(shooter, pRival) );
    }

    SECTION( "the agent's own team is never shot") {
        shooter.flags = 0x06;
        REQUIRE_FALSE( mgr.shouldShootTarget(shooter, pOwn) );
    }
}
