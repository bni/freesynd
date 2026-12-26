/*
 *  Revolt - a remaster of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2026  Benoit Blancard <benblan@users.sourceforge.net>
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
#include <initializer_list>

#include <catch2/catch_test_macros.hpp>

#include "testcase.h"

using fs_knl::PedInstance;

TEST_CASE( "Who is a threat to whom", "[kernel][scenario][threat]" ) {
    MissionScenario scenario;

    SECTION( "a player agent sees enemy agents and guards as threats") {
        PedInstance *pAgent = scenario.addPlayerAgent(5, 5);
        PedInstance *pEnemyAgent = scenario.addPed(PedInstance::kPedTypeAgent, 20, 20);
        PedInstance *pGuard = scenario.addPed(PedInstance::kPedTypeGuard, 22, 20);

        REQUIRE( pAgent->isThreat(pEnemyAgent) );
        REQUIRE( pAgent->isThreat(pGuard) );
    }

    SECTION( "a player agent does not see enemy agents and guards persuaded by the player as threats") {
        PedInstance *pAgent = scenario.addPlayerAgent(5, 5);
        PedInstance *pOtherAgent = scenario.addPlayerAgent(6, 5);
        PedInstance *pPersuadedAgent = scenario.addPersuadedPed(PedInstance::kPedTypeAgent, 7, 5, pAgent);
        PedInstance *pPersuadedGuard = scenario.addPersuadedPed(PedInstance::kPedTypeGuard, 8, 5, pAgent);

        REQUIRE_FALSE( pAgent->isThreat(pPersuadedAgent) );
        REQUIRE_FALSE( pAgent->isThreat(pPersuadedGuard) );
        // nor when another agent of the player persuaded them
        REQUIRE_FALSE( pOtherAgent->isThreat(pPersuadedAgent) );
        REQUIRE_FALSE( pOtherAgent->isThreat(pPersuadedGuard) );
    }

    SECTION( "a player agent never sees police, civilians, criminals or other player agents as threats") {
        PedInstance *pAgent = scenario.addPlayerAgent(5, 5);
        PedInstance *pOtherAgent = scenario.addPlayerAgent(6, 5);
        PedInstance *pPolice = scenario.addPed(PedInstance::kPedTypePolice, 20, 20);
        PedInstance *pCivilian = scenario.addPed(PedInstance::kPedTypeCivilian, 22, 20);
        PedInstance *pCriminal = scenario.addPed(PedInstance::kPedTypeCriminal, 24, 20);

        REQUIRE_FALSE( pAgent->isThreat(pOtherAgent) );
        REQUIRE_FALSE( pAgent->isThreat(pPolice) );
        REQUIRE_FALSE( pAgent->isThreat(pCivilian) );
        REQUIRE_FALSE( pAgent->isThreat(pCriminal) );
    }

    SECTION( "guards and enemy agents see player agents and agents and guards persuaded by the player as threats") {
        PedInstance *pAgent = scenario.addPlayerAgent(5, 5);
        PedInstance *pPersuadedAgent = scenario.addPersuadedPed(PedInstance::kPedTypeAgent, 6, 5, pAgent);
        PedInstance *pPersuadedGuard = scenario.addPersuadedPed(PedInstance::kPedTypeGuard, 7, 5, pAgent);
        PedInstance *pGuard = scenario.addPed(PedInstance::kPedTypeGuard, 20, 20);
        PedInstance *pEnemyAgent = scenario.addPed(PedInstance::kPedTypeAgent, 22, 20);

        for (PedInstance *pObserver : {pGuard, pEnemyAgent}) {
            REQUIRE( pObserver->isThreat(pAgent) );
            REQUIRE( pObserver->isThreat(pPersuadedAgent) );
            REQUIRE( pObserver->isThreat(pPersuadedGuard) );
        }
    }

    SECTION( "enemy agents of rival syndicates see each other as threats but guards stay out of their rivalry") {
        PedInstance *pEnemyAgent = scenario.addPed(PedInstance::kPedTypeAgent, 20, 20);
        PedInstance *pRivalAgent = scenario.addPed(PedInstance::kPedTypeAgent, 22, 20);
        pRivalAgent->setObjGroupID(7);
        PedInstance *pGuard = scenario.addPed(PedInstance::kPedTypeGuard, 24, 20);

        REQUIRE( pEnemyAgent->isThreat(pRivalAgent) );
        REQUIRE( pRivalAgent->isThreat(pEnemyAgent) );
        for (PedInstance *pAgent : {pEnemyAgent, pRivalAgent}) {
            REQUIRE_FALSE( pGuard->isThreat(pAgent) );
            REQUIRE_FALSE( pAgent->isThreat(pGuard) );
        }
    }

    SECTION( "a rival syndicate sees the player agents and the peds they persuaded as threats") {
        PedInstance *pAgent = scenario.addPlayerAgent(5, 5);
        PedInstance *pPersuadedGuard = scenario.addPersuadedPed(PedInstance::kPedTypeGuard, 6, 5, pAgent);
        PedInstance *pRivalAgent = scenario.addPed(PedInstance::kPedTypeAgent, 22, 20);
        pRivalAgent->setObjGroupID(7);

        REQUIRE( pRivalAgent->isThreat(pAgent) );
        REQUIRE( pRivalAgent->isThreat(pPersuadedGuard) );
        REQUIRE( pAgent->isThreat(pRivalAgent) );
    }

    SECTION( "persuaded peds, police, civilians and criminals see no threats") {
        PedInstance *pAgent = scenario.addPlayerAgent(5, 5);
        PedInstance *pPersuadedAgent = scenario.addPersuadedPed(PedInstance::kPedTypeAgent, 6, 5, pAgent);
        PedInstance *pPersuadedGuard = scenario.addPersuadedPed(PedInstance::kPedTypeGuard, 7, 5, pAgent);
        PedInstance *pPolice = scenario.addPed(PedInstance::kPedTypePolice, 20, 20);
        PedInstance *pCivilian = scenario.addPed(PedInstance::kPedTypeCivilian, 22, 20);
        PedInstance *pCriminal = scenario.addPed(PedInstance::kPedTypeCriminal, 24, 20);
        PedInstance *pGuard = scenario.addPed(PedInstance::kPedTypeGuard, 26, 20);
        PedInstance *pEnemyAgent = scenario.addPed(PedInstance::kPedTypeAgent, 28, 20);

        for (PedInstance *pObserver : {pPersuadedAgent, pPersuadedGuard, pPolice, pCivilian, pCriminal}) {
            REQUIRE_FALSE( pObserver->isThreat(pAgent) );
            REQUIRE_FALSE( pObserver->isThreat(pGuard) );
            REQUIRE_FALSE( pObserver->isThreat(pEnemyAgent) );
        }
    }

    SECTION( "guards and enemy agents do not see each other, police, civilians or criminals as threats") {
        PedInstance *pGuard = scenario.addPed(PedInstance::kPedTypeGuard, 20, 20);
        PedInstance *pEnemyAgent = scenario.addPed(PedInstance::kPedTypeAgent, 22, 20);
        PedInstance *pPolice = scenario.addPed(PedInstance::kPedTypePolice, 24, 20);
        PedInstance *pCivilian = scenario.addPed(PedInstance::kPedTypeCivilian, 26, 20);
        PedInstance *pCriminal = scenario.addPed(PedInstance::kPedTypeCriminal, 28, 20);

        for (PedInstance *pObserver : {pGuard, pEnemyAgent}) {
            REQUIRE_FALSE( pObserver->isThreat(pGuard) );
            REQUIRE_FALSE( pObserver->isThreat(pEnemyAgent) );
            REQUIRE_FALSE( pObserver->isThreat(pPolice) );
            REQUIRE_FALSE( pObserver->isThreat(pCivilian) );
            REQUIRE_FALSE( pObserver->isThreat(pCriminal) );
        }
    }

    SECTION( "a persuaded civilian, police officer or criminal is a threat only to the observers that recorded it") {
        PedInstance *pAgent = scenario.addPlayerAgent(5, 5);
        PedInstance *pPersuadedCivilian = scenario.addPersuadedPed(PedInstance::kPedTypeCivilian, 6, 5, pAgent);
        PedInstance *pPersuadedPolice = scenario.addPersuadedPed(PedInstance::kPedTypePolice, 7, 5, pAgent);
        PedInstance *pPersuadedCriminal = scenario.addPersuadedPed(PedInstance::kPedTypeCriminal, 8, 5, pAgent);
        PedInstance *pGuard = scenario.addPed(PedInstance::kPedTypeGuard, 20, 20);
        PedInstance *pEnemyAgent = scenario.addPed(PedInstance::kPedTypeAgent, 22, 20);
        std::initializer_list<PedInstance *> persuadedPeds {pPersuadedCivilian, pPersuadedPolice, pPersuadedCriminal};

        for (PedInstance *pPersuaded : persuadedPeds) {
            REQUIRE_FALSE( pGuard->isThreat(pPersuaded) );
            REQUIRE_FALSE( pEnemyAgent->isThreat(pPersuaded) );
            // they joined the player's group
            REQUIRE_FALSE( pAgent->isThreat(pPersuaded) );
        }

        for (PedInstance *pPersuaded : persuadedPeds) {
            pGuard->recordThreat(pPersuaded);
        }

        for (PedInstance *pPersuaded : persuadedPeds) {
            REQUIRE( pGuard->isThreat(pPersuaded) );
            REQUIRE_FALSE( pEnemyAgent->isThreat(pPersuaded) );
        }

        // it stays a threat for the rest of the mission
        scenario.advance(10000);
        for (PedInstance *pPersuaded : persuadedPeds) {
            REQUIRE( pGuard->isThreat(pPersuaded) );
        }
    }

    SECTION( "dead peds are never threats") {
        PedInstance *pAgent = scenario.addPlayerAgent(5, 5);
        PedInstance *pOtherAgent = scenario.addPlayerAgent(6, 5);
        scenario.giveWeapon(pOtherAgent, fs_knl::Weapon::Minigun);
        PedInstance *pPersuadedCivilian = scenario.addPersuadedPed(PedInstance::kPedTypeCivilian, 7, 5, pOtherAgent);
        PedInstance *pGuard = scenario.addPed(PedInstance::kPedTypeGuard, 20, 20);
        scenario.giveWeapon(pGuard, fs_knl::Weapon::Minigun);
        PedInstance *pEnemyAgent = scenario.addPed(PedInstance::kPedTypeAgent, 22, 20);
        pEnemyAgent->recordThreat(pPersuadedCivilian);
        // let the civilian start following its persuader, which clears its actions
        scenario.advance(scenario.kTickDuration);

        for (PedInstance *pPed : {pAgent, pPersuadedCivilian}) {
            pPed->setStartHealth(1, true);
            scenario.hit(pPed, pGuard);
        }
        pGuard->setStartHealth(1, true);
        scenario.hit(pGuard, pOtherAgent);
        scenario.advance(2000);
        REQUIRE( pAgent->isDead() );
        REQUIRE( pPersuadedCivilian->isDead() );
        REQUIRE( pGuard->isDead() );

        REQUIRE_FALSE( pOtherAgent->isThreat(pGuard) );
        REQUIRE_FALSE( pEnemyAgent->isThreat(pAgent) );
        REQUIRE_FALSE( pEnemyAgent->isThreat(pPersuadedCivilian) );
    }
}
