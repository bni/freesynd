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
#include <algorithm>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "fs-kernel/ia/behaviour.h"
#include "testcase.h"

using fs_knl::PedInstance;
using fs_knl::TilePoint;

/*!
 * @brief Returns the ped that a guard or an enemy agent engages.
 * @param pPed A guard or an enemy agent
 * @return Its target, or nullptr if it engages no one
 */
static PedInstance *targetOf(PedInstance *pPed) {
    // The target now lives on the ped (person[0x2a]), set by the state-driven
    // hostile component; the component is only the selection service.
    return pPed->targetPerson();
}

TEST_CASE( "Enemy scans and tracked threats", "[kernel][scenario][engagement]" ) {
    MissionScenario scenario;

    SECTION( "a guard notices a player agent on the next scan (every tick)") {
        // The agent starts far from the guard
        PedInstance *pAgent = scenario.addPlayerAgent(30, 30);
        PedInstance *pGuard = scenario.addPed(PedInstance::kPedTypeGuard, 10, 10);
        scenario.advance(400);

        // The original person_intel sensor runs every tick, so the guard notices
        // the agent as soon as it is inside its detection range.
        pAgent->setPosition(TilePoint(13, 10, MissionScenario::kWalkLevel));
        REQUIRE_FALSE( pGuard->trackedThreats().contains(pAgent) );

        scenario.advance(MissionScenario::kTickDuration);
        REQUIRE( pGuard->trackedThreats().contains(pAgent) );
    }

    SECTION( "guards and enemy agents scan every tick") {
        PedInstance *pAgent = scenario.addPlayerAgent(10, 10);
        PedInstance *pGuard = scenario.addPed(PedInstance::kPedTypeGuard, 13, 10);
        PedInstance *pEnemyAgent = scenario.addPed(PedInstance::kPedTypeAgent, 7, 10);
        // The faithful detection range comes from the best held weapon.
        scenario.giveWeapon(pEnemyAgent, fs_knl::Weapon::Pistol);

        scenario.advance(MissionScenario::kTickDuration);
        REQUIRE( pEnemyAgent->trackedThreats().contains(pAgent) );
        REQUIRE( pGuard->trackedThreats().contains(pAgent) );
    }

    SECTION( "a guard tracks every threat in range") {
        PedInstance *pFarAgent = scenario.addPlayerAgent(14, 14);
        PedInstance *pNearAgent = scenario.addPlayerAgent(12, 10);
        PedInstance *pMiddleAgent = scenario.addPlayerAgent(10, 13);
        PedInstance *pGuard = scenario.addPed(PedInstance::kPedTypeGuard, 10, 10);

        scenario.advance(MissionScenario::kTickDuration);

        // The original has no per-agent threat limit: all three are tracked.
        REQUIRE( pGuard->trackedThreats().size() == 3 );
        REQUIRE( pGuard->trackedThreats().first() == pNearAgent );
        REQUIRE( pGuard->trackedThreats().contains(pMiddleAgent) );
        REQUIRE( pGuard->trackedThreats().contains(pFarAgent) );
    }
    SECTION( "a long-range weapon in hand lets a ped track a threat beyond its perception range") {
        PedInstance *pAgent = scenario.addPlayerAgent(25, 10);
        PedInstance *pGuard = scenario.addPed(PedInstance::kPedTypeGuard, 5, 10);
        scenario.giveWeapon(pGuard, fs_knl::Weapon::LongRange);
        PedInstance *pOtherGuard = scenario.addPed(PedInstance::kPedTypeGuard, 5, 11);
        scenario.giveWeapon(pOtherGuard, fs_knl::Weapon::Pistol);

        scenario.advance(320);

        // The agent is 5120 units away: within the 6144 of the long-range rifle,
        // beyond the 1500 of a guard's perception and the 1280 of the pistol
        REQUIRE( pGuard->trackedThreats().contains(pAgent) );
        REQUIRE_FALSE( pOtherGuard->trackedThreats().contains(pAgent) );
    }

    SECTION( "detection ignores floors and counts height in the distance") {
        // An enemy agent holding a Uzi has a faithful detection range of
        // get_person_perception(1792) = 1537 units (the level-data IPA).
        PedInstance *pUpstairsAgent = scenario.addPlayerAgent(15, 10);
        PedInstance *pFarUpstairsAgent = scenario.addPlayerAgent(10, 4);
        PedInstance *pFarAgent = scenario.addPlayerAgent(10, 4);
        PedInstance *pEnemyAgent = scenario.addPed(PedInstance::kPedTypeAgent, 10, 10);
        scenario.giveWeapon(pEnemyAgent, fs_knl::Weapon::Uzi);
        // 1286 units away on the flat, one level higher
        pUpstairsAgent->setPosition(TilePoint(15, 10, MissionScenario::kWalkLevel + 1, 128, 128, 0));
        // 1520 units away on the flat, one level higher: 1541 units away
        pFarUpstairsAgent->setPosition(TilePoint(10, 4, MissionScenario::kWalkLevel + 1, 128, 144, 127));
        // 1520 units away on the flat, on the same level
        pFarAgent->setPosition(TilePoint(10, 4, MissionScenario::kWalkLevel, 128, 144, 0));

        scenario.advance(240);

        REQUIRE( pEnemyAgent->trackedThreats().contains(pUpstairsAgent) );
        REQUIRE( pEnemyAgent->trackedThreats().contains(pFarAgent) );
        REQUIRE_FALSE( pEnemyAgent->trackedThreats().contains(pFarUpstairsAgent) );
    }
    SECTION( "a solid wall hides a threat") {
        PedInstance *pAgent = scenario.addPlayerAgent(5, 5);
        PedInstance *pGuard = scenario.addPed(PedInstance::kPedTypeGuard, 8, 5);

        // Without a wall, the guard sees the nearby agent.
        scenario.advance(320);
        REQUIRE( pGuard->trackedThreats().contains(pAgent) );

        // A wall between them blocks the line of sight at the next scan.
        scenario.addWall(6, 5, MissionScenario::kWalkLevel);
        scenario.addWall(7, 5, MissionScenario::kWalkLevel);
        scenario.advance(320);
        REQUIRE_FALSE( pGuard->trackedThreats().contains(pAgent) );
    }
    SECTION( "a ped between two peds blocks the line of sight") {
        PedInstance *pAgent = scenario.addPlayerAgent(5, 5);
        PedInstance *pGuard = scenario.addPed(PedInstance::kPedTypeGuard, 9, 5);

        // Without anyone between, the guard sees the agent.
        scenario.advance(320);
        REQUIRE( pGuard->trackedThreats().contains(pAgent) );

        // A neutral guard standing between them blocks the line of sight.
        scenario.addPed(PedInstance::kPedTypeGuard, 7, 5);
        scenario.advance(320);
        REQUIRE_FALSE( pGuard->trackedThreats().contains(pAgent) );
    }
    SECTION( "a tracked threat that dies is removed at once, without waiting for a scan") {
        PedInstance *pAgent = scenario.addPlayerAgent(12, 10);
        PedInstance *pGuard = scenario.addPed(PedInstance::kPedTypeGuard, 10, 10);
        scenario.giveWeapon(pGuard, fs_knl::Weapon::Pistol);
        pAgent->setStartHealth(1, true);
        scenario.advance(320);
        REQUIRE( pGuard->trackedThreats().contains(pAgent) );

        // The agent dies at 560 ms, the next scan comes at 600 ms
        scenario.hit(pAgent, pGuard);
        scenario.advance(240);

        REQUIRE( pAgent->isDead() );
        REQUIRE( pGuard->trackedThreats().isEmpty() );
    }

    SECTION( "a tracked threat that is persuaded is removed at once, without waiting for a scan") {
        PedInstance *pAgent = scenario.addPlayerAgent(10, 10);
        scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        PedInstance *pGuard = scenario.addPed(PedInstance::kPedTypeGuard, 11, 10);
        // The original person_intel sensor runs every tick
        fs_knl::TrackedThreats &threats = pAgent->trackedThreats();
        threats.update(520, &scenario.mission(), pAgent);
        REQUIRE( threats.contains(pGuard) );

        scenario.persuade(pGuard, pAgent);
        threats.update(0, &scenario.mission(), pAgent);

        REQUIRE( threats.isEmpty() );
    }
}

TEST_CASE( "Enemy target choice", "[kernel][scenario][engagement]" ) {
    MissionScenario scenario;

    SECTION( "a guard engages the nearest player agent, not the first in squad order") {
        PedInstance *pFarAgent = scenario.addPlayerAgent(15, 12);
        PedInstance *pNearAgent = scenario.addPlayerAgent(12, 10);
        PedInstance *pGuard = scenario.addPed(PedInstance::kPedTypeGuard, 10, 10);
        scenario.giveWeapon(pGuard, fs_knl::Weapon::Pistol);

        scenario.advance(200);
        // The scan runs every tick, so the guard already engages the nearest agent.
        REQUIRE( targetOf(pGuard) == pNearAgent );
        REQUIRE( pGuard->trackedThreats().contains(pFarAgent) );
    }
    SECTION( "a guard keeps its target while it is tracked, even when another threat comes closer") {
        PedInstance *pAgent = scenario.addPlayerAgent(13, 10);
        PedInstance *pOtherAgent = scenario.addPlayerAgent(10, 15);
        PedInstance *pGuard = scenario.addPed(PedInstance::kPedTypeGuard, 10, 10);
        scenario.giveWeapon(pGuard, fs_knl::Weapon::Pistol);
        scenario.advance(320);
        REQUIRE( targetOf(pGuard) == pAgent );

        pOtherAgent->setPosition(TilePoint(10, 11, MissionScenario::kWalkLevel));
        scenario.advance(320);

        REQUIRE( pGuard->trackedThreats().first() == pOtherAgent );
        REQUIRE( pGuard->trackedThreats().contains(pAgent) );
        REQUIRE( targetOf(pGuard) == pAgent );
    }

    SECTION( "a guard whose target leaves the tracked threats engages the first remaining tracked threat") {
        PedInstance *pAgent = scenario.addPlayerAgent(12, 10);
        PedInstance *pOtherAgent = scenario.addPlayerAgent(10, 15);
        PedInstance *pGuard = scenario.addPed(PedInstance::kPedTypeGuard, 10, 10);
        scenario.giveWeapon(pGuard, fs_knl::Weapon::Pistol);
        scenario.advance(320);
        REQUIRE( targetOf(pGuard) == pAgent );

        // The target goes out of range
        pAgent->setPosition(TilePoint(30, 30, MissionScenario::kWalkLevel));
        scenario.advance(320);

        REQUIRE( targetOf(pGuard) == pOtherAgent );
    }

    SECTION( "a guard keeps its target while it is tracked") {
        PedInstance *pAgent = scenario.addPlayerAgent(15, 10);
        PedInstance *pSecondAgent = scenario.addPlayerAgent(30, 30);
        PedInstance *pThirdAgent = scenario.addPlayerAgent(30, 32);
        PedInstance *pGuard = scenario.addPed(PedInstance::kPedTypeGuard, 10, 10);
        scenario.giveWeapon(pGuard, fs_knl::Weapon::Pistol);
        scenario.advance(320);
        REQUIRE( targetOf(pGuard) == pAgent );

        // All threats are tracked, so the guard keeps its current target even
        // when another threat comes closer.
        pSecondAgent->setPosition(TilePoint(12, 12, MissionScenario::kWalkLevel));
        pThirdAgent->setPosition(TilePoint(10, 11, MissionScenario::kWalkLevel));
        scenario.advance(320);

        REQUIRE( pGuard->trackedThreats().contains(pAgent) );
        REQUIRE( targetOf(pGuard) == pAgent );
    }

    SECTION( "a guard with no tracked threat left finishes its shot, puts its weapon away and resumes its default actions") {
        PedInstance *pAgent = scenario.addPlayerAgent(12, 10);
        PedInstance *pGuard = scenario.addPed(PedInstance::kPedTypeGuard, 10, 10);
        pGuard->addToDefaultActions(new fs_knl::WaitAction(fs_knl::WaitAction::kWaitTime, 100000));
        pGuard->setCurrentActionWithSource(fs_knl::Action::kActionDefault);
        scenario.giveWeapon(pGuard, fs_knl::Weapon::Uzi);

        // The guard spots the agent at 320 ms, aims for 2 s, then fires a burst of at least 500 ms
        scenario.advance(2400);
        REQUIRE( targetOf(pGuard) == pAgent );
        REQUIRE( pGuard->isUsingWeapon() );

        // The agent leaves before the next scan, at 2700 ms
        pAgent->setPosition(TilePoint(30, 30, MissionScenario::kWalkLevel));
        scenario.advance(320);
        REQUIRE( targetOf(pGuard) == nullptr );
        REQUIRE( pGuard->isUsingWeapon() );

        // The burst lasts at most 2 s, then the guard waits its autonomous reaction
        // delay of 800 ms plus the Uzi reload time of 100 ms
        scenario.advance(2800);
        REQUIRE_FALSE( pGuard->isUsingWeapon() );
        REQUIRE_FALSE( pGuard->isArmed() );
        REQUIRE( pGuard->isCurrentActionFromSource(fs_knl::Action::kActionDefault) );
    }

    SECTION( "persuaded enemy agents are engaged by guards and enemy agents; unpersuaded police and civilians are not") {
        PedInstance *pAgent = scenario.addPlayerAgent(2, 30);
        PedInstance *pPersuadedAgent = scenario.addPersuadedPed(PedInstance::kPedTypeAgent, 3, 30, pAgent);
        PedInstance *pGuard = scenario.addPed(PedInstance::kPedTypeGuard, 20, 10);
        scenario.giveWeapon(pGuard, fs_knl::Weapon::Pistol);
        PedInstance *pEnemyAgent = scenario.addPed(PedInstance::kPedTypeAgent, 20, 13);
        // The Uzi's faithful detection range (1537) covers the 1145 to the threat.
        scenario.giveWeapon(pEnemyAgent, fs_knl::Weapon::Uzi);
        scenario.addPed(PedInstance::kPedTypePolice, 21, 11);
        scenario.addPed(PedInstance::kPedTypeCivilian, 21, 12);
        pPersuadedAgent->setPosition(TilePoint(24, 11, MissionScenario::kWalkLevel));

        scenario.advance(320);

        REQUIRE( pGuard->trackedThreats().size() == 1 );
        REQUIRE( targetOf(pGuard) == pPersuadedAgent );
        REQUIRE( pEnemyAgent->trackedThreats().size() == 1 );
        REQUIRE( targetOf(pEnemyAgent) == pPersuadedAgent );
    }
}

/*!
 * @brief Places a guard with a pistol in hand, that survives the shots it receives.
 * @param scenario The scenario where the guard is placed
 * @param tx Tile coordinate on the X axis
 * @param ty Tile coordinate on the Y axis
 * @return The new guard
 */
static PedInstance *addArmedGuard(MissionScenario &scenario, int tx, int ty) {
    PedInstance *pGuard = scenario.addPed(PedInstance::kPedTypeGuard, tx, ty);
    scenario.giveWeapon(pGuard, fs_knl::Weapon::Pistol);
    pGuard->setStartHealth(255, true);
    return pGuard;
}

TEST_CASE( "Being hit: the aggressor", "[kernel][scenario][engagement]" ) {
    MissionScenario scenario;

    SECTION( "a guard hit by a player agent beyond its detection range tracks that agent and engages it") {
        // 2560 units away: beyond the 1500 of a guard's perception and the 1280 of its pistol
        PedInstance *pAgent = scenario.addPlayerAgent(20, 10);
        scenario.giveWeapon(pAgent, fs_knl::Weapon::LongRange);
        PedInstance *pGuard = addArmedGuard(scenario, 10, 10);
        scenario.advance(320);
        REQUIRE( pGuard->trackedThreats().isEmpty() );

        scenario.hit(pGuard, pAgent);
        scenario.advance(320);

        REQUIRE( pGuard->trackedThreats().aggressor() == pAgent );
        REQUIRE( pGuard->trackedThreats().contains(pAgent) );
        REQUIRE( targetOf(pGuard) == pAgent );
    }

    SECTION( "an aggressor within the perception range leads the tracked threats and is engaged first") {
        PedInstance *pNearAgent = scenario.addPlayerAgent(12, 10);
        // 1280 units away: within the 1500 of a guard's perception
        PedInstance *pAgent = scenario.addPlayerAgent(15, 10);
        scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        PedInstance *pGuard = addArmedGuard(scenario, 10, 10);
        scenario.advance(320);
        REQUIRE( targetOf(pGuard) == pNearAgent );

        scenario.hit(pGuard, pAgent);

        REQUIRE( pGuard->trackedThreats().first() == pAgent );
        REQUIRE( pGuard->trackedThreats().contains(pNearAgent) );
        REQUIRE( targetOf(pGuard) == pAgent );
    }

    SECTION( "an aggressor is kept even when the list is full of closer threats, replacing the farthest one") {
        PedInstance *pNearAgent = scenario.addPlayerAgent(12, 10);
        PedInstance *pMiddleAgent = scenario.addPlayerAgent(10, 13);
        // Beyond the guard's detection range
        PedInstance *pAgent = scenario.addPlayerAgent(20, 10);
        scenario.giveWeapon(pAgent, fs_knl::Weapon::LongRange);
        PedInstance *pGuard = addArmedGuard(scenario, 10, 10);
        scenario.advance(320);

        scenario.hit(pGuard, pAgent);
        scenario.advance(320);

        // A guard tracks every threat in range (the aggressor and the others).
        REQUIRE( pGuard->trackedThreats().contains(pAgent) );
        REQUIRE( pGuard->trackedThreats().contains(pNearAgent) );
        REQUIRE( pGuard->trackedThreats().contains(pMiddleAgent) );
    }

    SECTION( "being hit updates the tracked threats without waiting for the next scan") {
        PedInstance *pAgent = scenario.addPlayerAgent(20, 10);
        scenario.giveWeapon(pAgent, fs_knl::Weapon::LongRange);
        PedInstance *pGuard = addArmedGuard(scenario, 10, 10);
        scenario.advance(320);

        scenario.hit(pGuard, pAgent);

        REQUIRE( pGuard->trackedThreats().contains(pAgent) );
        REQUIRE( targetOf(pGuard) == pAgent );
    }

    SECTION( "when a second threat hits the ped, it becomes the aggressor and the first one becomes an ordinary threat") {
        // Both agents are beyond the guard's detection range
        PedInstance *pFirstAgent = scenario.addPlayerAgent(20, 10);
        scenario.giveWeapon(pFirstAgent, fs_knl::Weapon::LongRange);
        PedInstance *pSecondAgent = scenario.addPlayerAgent(10, 22);
        scenario.giveWeapon(pSecondAgent, fs_knl::Weapon::LongRange);
        PedInstance *pGuard = addArmedGuard(scenario, 10, 10);
        scenario.advance(320);
        scenario.hit(pGuard, pFirstAgent);
        scenario.advance(320);
        REQUIRE( pGuard->trackedThreats().aggressor() == pFirstAgent );

        scenario.hit(pGuard, pSecondAgent);
        REQUIRE( pGuard->trackedThreats().aggressor() == pSecondAgent );

        // At the next scan, the first agent is no longer kept beyond the detection range
        scenario.advance(320);
        REQUIRE( pGuard->trackedThreats().contains(pSecondAgent) );
        REQUIRE_FALSE( pGuard->trackedThreats().contains(pFirstAgent) );
        REQUIRE( targetOf(pGuard) == pSecondAgent );
    }

    SECTION( "5 s without a new hit, the aggressor becomes an ordinary threat, and is dropped if beyond the detection range") {
        PedInstance *pAgent = scenario.addPlayerAgent(20, 10);
        scenario.giveWeapon(pAgent, fs_knl::Weapon::LongRange);
        PedInstance *pGuard = addArmedGuard(scenario, 10, 10);
        scenario.advance(320);
        scenario.hit(pGuard, pAgent);
        scenario.advance(4000);

        // A new hit restarts the forget delay
        scenario.hit(pGuard, pAgent);
        scenario.advance(4800);
        REQUIRE( pGuard->trackedThreats().aggressor() == pAgent );
        REQUIRE( pGuard->trackedThreats().contains(pAgent) );

        scenario.advance(520);
        REQUIRE( pGuard->trackedThreats().aggressor() == nullptr );
        REQUIRE_FALSE( pGuard->trackedThreats().contains(pAgent) );
        REQUIRE( targetOf(pGuard) == nullptr );
    }

    SECTION( "a forgotten aggressor within the detection range stays tracked as an ordinary threat") {
        PedInstance *pNearAgent = scenario.addPlayerAgent(12, 10);
        PedInstance *pAgent = scenario.addPlayerAgent(15, 12);
        scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        PedInstance *pGuard = addArmedGuard(scenario, 10, 10);
        scenario.advance(320);
        scenario.hit(pGuard, pAgent);
        REQUIRE( pGuard->trackedThreats().first() == pAgent );

        scenario.advance(5320);

        REQUIRE( pGuard->trackedThreats().aggressor() == nullptr );
        REQUIRE( pGuard->trackedThreats().first() == pNearAgent );
        REQUIRE( pGuard->trackedThreats().contains(pAgent) );
    }

    SECTION( "a persuaded civilian that hits a guard from within its perception range becomes its threat and aggressor for the rest of the mission") {
        PedInstance *pAgent = scenario.addPlayerAgent(2, 30);
        PedInstance *pCivilian = scenario.addPersuadedPed(PedInstance::kPedTypeCivilian, 3, 30, pAgent);
        scenario.giveWeapon(pCivilian, fs_knl::Weapon::Pistol);
        // The civilian survives the guard's shots
        pCivilian->setStartHealth(255, true);
        PedInstance *pGuard = addArmedGuard(scenario, 10, 10);
        PedInstance *pOtherGuard = addArmedGuard(scenario, 10, 9);
        // 768 units away: within the 1500 of a guard's perception
        pCivilian->setPosition(TilePoint(13, 10, MissionScenario::kWalkLevel));
        scenario.advance(320);
        REQUIRE( pGuard->trackedThreats().isEmpty() );

        scenario.hit(pGuard, pCivilian);
        REQUIRE( pGuard->isThreat(pCivilian) );
        REQUIRE( pGuard->trackedThreats().aggressor() == pCivilian );
        REQUIRE( targetOf(pGuard) == pCivilian );

        // Once forgotten as aggressor, it is still a threat to the guard, and only to it
        scenario.advance(5320);
        REQUIRE( pGuard->trackedThreats().aggressor() == nullptr );
        REQUIRE( pGuard->isThreat(pCivilian) );
        REQUIRE_FALSE( pOtherGuard->isThreat(pCivilian) );

        // The civilian follows its persuader: back near the guard, it is tracked at the next scan
        pCivilian->setPosition(TilePoint(13, 10, MissionScenario::kWalkLevel));
        scenario.advance(320);
        REQUIRE( pGuard->trackedThreats().contains(pCivilian) );
        REQUIRE_FALSE( pOtherGuard->trackedThreats().contains(pCivilian) );
    }

    SECTION( "a persuaded civilian that hits a guard from beyond its perception range does not become a threat") {
        PedInstance *pAgent = scenario.addPlayerAgent(2, 30);
        PedInstance *pCivilian = scenario.addPersuadedPed(PedInstance::kPedTypeCivilian, 3, 30, pAgent);
        scenario.giveWeapon(pCivilian, fs_knl::Weapon::LongRange);
        PedInstance *pGuard = addArmedGuard(scenario, 10, 10);
        // 2560 units away: beyond the 1500 of a guard's perception
        pCivilian->setPosition(TilePoint(20, 10, MissionScenario::kWalkLevel));
        scenario.advance(320);

        scenario.hit(pGuard, pCivilian);
        scenario.advance(320);

        REQUIRE_FALSE( pGuard->isThreat(pCivilian) );
        REQUIRE( pGuard->trackedThreats().aggressor() == nullptr );
        REQUIRE( pGuard->trackedThreats().isEmpty() );
        REQUIRE( targetOf(pGuard) == nullptr );
    }

    SECTION( "a hit from a police officer or an unpersuaded civilian creates no aggressor") {
        PedInstance *pPolice = scenario.addPed(PedInstance::kPedTypePolice, 12, 10);
        scenario.giveWeapon(pPolice, fs_knl::Weapon::Pistol);
        PedInstance *pCivilian = scenario.addPed(PedInstance::kPedTypeCivilian, 10, 12);
        scenario.giveWeapon(pCivilian, fs_knl::Weapon::Pistol);
        PedInstance *pGuard = addArmedGuard(scenario, 10, 10);
        scenario.advance(320);

        scenario.hit(pGuard, pPolice);
        scenario.advance(320);
        scenario.hit(pGuard, pCivilian);
        scenario.advance(320);

        REQUIRE( pGuard->trackedThreats().aggressor() == nullptr );
        REQUIRE( pGuard->trackedThreats().isEmpty() );
        REQUIRE_FALSE( pGuard->isThreat(pPolice) );
        REQUIRE_FALSE( pGuard->isThreat(pCivilian) );
        REQUIRE( targetOf(pGuard) == nullptr );
    }

    SECTION( "a guard persuaded with the Persuadotron does not take the persuader as its aggressor") {
        PedInstance *pAgent = scenario.addPlayerAgent(10, 10);
        PedInstance *pGuard = addArmedGuard(scenario, 11, 10);

        scenario.persuade(pGuard, pAgent);

        REQUIRE( pGuard->trackedThreats().aggressor() == nullptr );
    }
}

/*!
 * @brief Advances time, one game loop at a time, until the ped engages the given target.
 * @param scenario The scenario where the ped is placed
 * @param pPed A guard or an enemy agent
 * @param pTarget The ped it must engage
 */
static void advanceUntilEngaged(MissionScenario &scenario, PedInstance *pPed, PedInstance *pTarget) {
    for (uint32_t elapsed = 0; elapsed < 2000; elapsed += MissionScenario::kTickDuration) {
        if (targetOf(pPed) == pTarget) {
            return;
        }
        scenario.advance(MissionScenario::kTickDuration);
    }
    FAIL( "The ped does not engage its target" );
}

/*!
 * @brief Advances time, one game loop at a time, until the ped fires a shot.
 * A shot is seen as a drop in the ammo of the weapon in its hand.
 * @param scenario The scenario where the ped is placed
 * @param pShooter The ped that must fire, with a weapon in hand
 * @return Time in milliseconds until the shot
 */
static uint32_t advanceUntilShot(MissionScenario &scenario, PedInstance *pShooter) {
    fs_knl::WeaponInstance *pWeapon = pShooter->selectedWeapon();
    REQUIRE( pWeapon != nullptr );
    const int ammo = pWeapon->ammoRemaining();
    uint32_t elapsed = 0;
    while (pWeapon->ammoRemaining() == ammo) {
        if (elapsed > 10000) {
            FAIL( "The ped does not fire" );
        }
        scenario.advance(MissionScenario::kTickDuration);
        elapsed += MissionScenario::kTickDuration;
    }
    return elapsed;
}

/*!
 * Absolute timing slack. The action chain that starts the next step takes a few
 * simulation ticks, so the tolerances are expressed in ticks (the historical 3-
 * and 7-tick margins) scaled by the current simulation step.
 */
static constexpr uint32_t kDelaySlackMs = 3 * MissionScenario::kTickDuration;
static constexpr uint32_t kShotSlackMs = 7 * MissionScenario::kTickDuration;

/*!
 * @brief Checks that a measured delay is the expected one, give or take the game loops
 * that the chain of actions takes to start the next step.
 * @param measured Measured delay in milliseconds
 * @param expected Expected delay in milliseconds
 */
static void requireDelay(uint32_t measured, uint32_t expected) {
    INFO( "measured " << measured << " ms, expected " << expected << " ms" );
    // Allow up to one tick of undershoot: an event is only observed at the next
    // sample, so a step finer than the expected delay can measure just below it.
    REQUIRE( measured + MissionScenario::kTickDuration >= expected );
    REQUIRE( measured <= expected + kDelaySlackMs );
}

/*!
 * @brief Checks that the time between two shots on the same target is the expected
 * delay between two shots. The time also covers the firing animation, that plays
 * before the delay starts, and the game loops that the chain of actions takes to
 * come back to the shot.
 * @param measured Measured time between the two shots in milliseconds
 * @param expected Expected delay between two shots in milliseconds
 */
static void requireTimeBetweenShots(uint32_t measured, uint32_t expected) {
    INFO( "measured " << measured << " ms, expected " << expected << " ms" );
    REQUIRE( measured >= expected );
    REQUIRE( measured <= expected + kShotSlackMs );
}

/*!
 * @brief Places one of the player's agents that survives the shots it receives.
 * @param scenario The scenario where the agent is placed
 * @param tx Tile coordinate on the X axis
 * @param ty Tile coordinate on the Y axis
 * @return The new agent
 */
static PedInstance *addSturdyPlayerAgent(MissionScenario &scenario, int tx, int ty) {
    PedInstance *pAgent = scenario.addPlayerAgent(tx, ty);
    // Enough health for several Gauss gun shots
    pAgent->setStartHealth(100000, true);
    return pAgent;
}

/*!
 * @brief Advances time, one game loop at a time, and records when each ped fires.
 * A shot is seen as a drop in the ammo of the weapon in the ped's hand.
 * @param scenario The scenario where the peds are placed
 * @param peds The peds that fire, each with a weapon in hand
 * @param duration Time in milliseconds to advance
 * @return For each ped, in the same order, the times of its shots since the call
 */
static std::vector<std::vector<uint32_t>> recordShots(MissionScenario &scenario,
        const std::vector<PedInstance *> &peds, uint32_t duration) {
    std::vector<std::vector<uint32_t>> shots(peds.size());
    std::vector<int> ammo;
    for (PedInstance *pPed : peds) {
        REQUIRE( pPed->selectedWeapon() != nullptr );
        ammo.push_back(pPed->selectedWeapon()->ammoRemaining());
    }
    for (uint32_t elapsed = MissionScenario::kTickDuration; elapsed <= duration;
            elapsed += MissionScenario::kTickDuration) {
        scenario.advance(MissionScenario::kTickDuration);
        for (size_t i = 0; i < peds.size(); i++) {
            const int remaining = peds[i]->selectedWeapon()->ammoRemaining();
            if (remaining < ammo[i]) {
                shots[i].push_back(elapsed);
            }
            ammo[i] = remaining;
        }
    }
    return shots;
}

TEST_CASE( "A dead ped stays down", "[kernel][scenario][engagement]" ) {
    MissionScenario scenario;
    PedInstance *pPed = scenario.addPed(PedInstance::kPedTypeCivilian, 5, 5);
    pPed->setStartHealth(1, true);
    PedInstance *pShooter = scenario.addPed(PedInstance::kPedTypeAgent, 10, 5);
    scenario.giveWeapon(pShooter, fs_knl::Weapon::Pistol);

    scenario.hit(pPed, pShooter);
    scenario.advance(5000);

    // The state dispatcher must not re-install a movement action once the fall
    // animation is over, otherwise the corpse stands up again.
    REQUIRE( pPed->isDead() );
    REQUIRE_FALSE( pPed->isState(fs_knl::kPedActionStateWalking) );
    REQUIRE_FALSE( pPed->isState(fs_knl::kPedActionStateStanding) );
}

TEST_CASE( "Aiming delay and autonomous fire rate", "[kernel][scenario][engagement]" ) {
    MissionScenario scenario;

    SECTION( "an enemy agent with Arms V3 and no drug aims for 800 ms with a pistol") {
        PedInstance *pAgent = addSturdyPlayerAgent(scenario, 12, 10);
        PedInstance *pEnemyAgent = scenario.addPed(PedInstance::kPedTypeAgent, 10, 10);
        scenario.giveWeapon(pEnemyAgent, fs_knl::Weapon::Pistol);

        advanceUntilEngaged(scenario, pEnemyAgent, pAgent);

        requireDelay(advanceUntilShot(scenario, pEnemyAgent), 800);
    }

    SECTION( "an enemy agent with Arms V3 and no drug aims for 1600 ms with a Gauss gun") {
        PedInstance *pAgent = addSturdyPlayerAgent(scenario, 14, 10);
        PedInstance *pEnemyAgent = scenario.addPed(PedInstance::kPedTypeAgent, 10, 10);
        scenario.giveWeapon(pEnemyAgent, fs_knl::Weapon::GaussGun);

        advanceUntilEngaged(scenario, pEnemyAgent, pAgent);

        // A heavy weapon doubles the aiming delay
        requireDelay(advanceUntilShot(scenario, pEnemyAgent), 1600);
    }

    SECTION( "a guard with a pistol aims for 2000 ms before its first shot") {
        PedInstance *pAgent = addSturdyPlayerAgent(scenario, 12, 10);
        PedInstance *pGuard = addArmedGuard(scenario, 10, 10);

        advanceUntilEngaged(scenario, pGuard, pAgent);

        requireDelay(advanceUntilShot(scenario, pGuard), 2000);
    }

    SECTION( "an enemy agent with Brain V3 and no drug fires a pistol every 1100 ms on the same target, without aiming again") {
        PedInstance *pAgent = addSturdyPlayerAgent(scenario, 12, 10);
        PedInstance *pEnemyAgent = scenario.addPed(PedInstance::kPedTypeAgent, 10, 10);
        scenario.giveWeapon(pEnemyAgent, fs_knl::Weapon::Pistol);
        advanceUntilEngaged(scenario, pEnemyAgent, pAgent);
        advanceUntilShot(scenario, pEnemyAgent);

        // The state timer `50 - get_person_adrenlin(50)` ticks, no reload
        const uint32_t autonomousDelay =
            static_cast<uint32_t>(pEnemyAgent->getAutonomousReactionDelay());
        requireTimeBetweenShots(advanceUntilShot(scenario, pEnemyAgent), autonomousDelay);
        requireTimeBetweenShots(advanceUntilShot(scenario, pEnemyAgent), autonomousDelay);
    }

    SECTION( "an enemy agent with Brain V3 and a Gauss gun fires on the autonomous reaction timer without drugs, and at once at the Intelligence ceiling") {
        PedInstance *pAgent = addSturdyPlayerAgent(scenario, 14, 10);
        // An explosion is lethal without chest armour: give the target a Chest V3
        // so it survives several Gauss blasts and the fire cadence can be measured.
        pAgent->addMod(scenario.mod(fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_V3));
        // Both enemy agents stand beyond the blast of the Gauss gun shots
        PedInstance *pCalmEnemyAgent = scenario.addPed(PedInstance::kPedTypeAgent, 10, 10);
        scenario.giveWeapon(pCalmEnemyAgent, fs_knl::Weapon::GaussGun, 99);
        PedInstance *pStimulatedEnemyAgent = scenario.addPed(PedInstance::kPedTypeAgent, 14, 14);
        scenario.giveWeapon(pStimulatedEnemyAgent, fs_knl::Weapon::GaussGun, 99);
        pStimulatedEnemyAgent->initAllLevelsForIPAType(IPAStim::Adrenaline, 255, 0, 255);
        advanceUntilEngaged(scenario, pCalmEnemyAgent, pAgent);
        advanceUntilEngaged(scenario, pStimulatedEnemyAgent, pAgent);

        const uint32_t calmDelay =
            static_cast<uint32_t>(pCalmEnemyAgent->getAutonomousReactionDelay());
        // Long enough to record at least two shots at the baseline reaction delay
        std::vector<std::vector<uint32_t>> shots =
            recordShots(scenario, {pCalmEnemyAgent, pStimulatedEnemyAgent}, 3 * calmDelay);

        // The original autonomous reaction `50 - get_person_adrenlin(50)` ticks:
        // the baseline at the Adrenaline floor, ~0 at the ceiling. No reload term.
        REQUIRE( shots[0].size() >= 2 );
        REQUIRE( shots[1].size() >= 2 );
        const uint32_t calmTime = shots[0][1] - shots[0][0];
        const uint32_t stimulatedTime = shots[1][1] - shots[1][0];
        requireTimeBetweenShots(calmTime, calmDelay);
        requireTimeBetweenShots(stimulatedTime,
            static_cast<uint32_t>(pStimulatedEnemyAgent->getAutonomousReactionDelay()));
        REQUIRE( calmTime - stimulatedTime >= calmDelay - MissionScenario::kTickDuration );
        REQUIRE( calmTime - stimulatedTime <= calmDelay + MissionScenario::kTickDuration );
    }

    SECTION( "a hit after the aim starts a new aim once the recoil is over") {
        PedInstance *pAgent = addSturdyPlayerAgent(scenario, 12, 10);
        scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        PedInstance *pGuard = addArmedGuard(scenario, 10, 10);
        advanceUntilEngaged(scenario, pGuard, pAgent);
        advanceUntilShot(scenario, pGuard);

        // Without the hit, the guard would fire again 1400 ms after its shot
        scenario.hit(pGuard, pAgent);
        uint32_t recoilTime = 0;
        while (pGuard->isState(fs_knl::kPedActionStateHit) || recoilTime == 0) {
            scenario.advance(MissionScenario::kTickDuration);
            recoilTime += MissionScenario::kTickDuration;
        }

        requireDelay(advanceUntilShot(scenario, pGuard), 2000);
    }

    SECTION( "a hit during an automatic burst ends it and starts a new aim once the recoil is over") {
        PedInstance *pAgent = addSturdyPlayerAgent(scenario, 12, 10);
        scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        PedInstance *pGuard = addArmedGuard(scenario, 10, 10);
        scenario.giveWeapon(pGuard, fs_knl::Weapon::Uzi);
        advanceUntilEngaged(scenario, pGuard, pAgent);
        advanceUntilShot(scenario, pGuard);

        // Without the hit, the burst would go on with a shot every 280 ms for at least 500 ms
        scenario.hit(pGuard, pAgent);
        uint32_t elapsed = 0;
        while (pGuard->isState(fs_knl::kPedActionStateHit) || elapsed == 0) {
            scenario.advance(MissionScenario::kTickDuration);
            elapsed += MissionScenario::kTickDuration;
        }

        requireDelay(advanceUntilShot(scenario, pGuard), 2000);
    }

    SECTION( "a hit during an aim neither restarts nor pauses it") {
        PedInstance *pAgent = addSturdyPlayerAgent(scenario, 12, 10);
        scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        PedInstance *pGuard = addArmedGuard(scenario, 10, 10);
        advanceUntilEngaged(scenario, pGuard, pAgent);
        scenario.advance(1000);

        scenario.hit(pGuard, pAgent);

        // The guard fires at the end of its 2000 ms aim, the recoil included
        requireDelay(advanceUntilShot(scenario, pGuard), 1000);
    }

    SECTION( "a guard under sustained Uzi fire still gets to fire") {
        PedInstance *pAgent = addSturdyPlayerAgent(scenario, 12, 10);
        scenario.giveWeapon(pAgent, fs_knl::Weapon::Uzi);
        PedInstance *pGuard = addArmedGuard(scenario, 10, 10);
        advanceUntilEngaged(scenario, pGuard, pAgent);
        // The aim starts at the next game loop
        scenario.advance(MissionScenario::kTickDuration);
        fs_knl::WeaponInstance *pPistol = pGuard->selectedWeapon();
        const int ammo = pPistol->ammoRemaining();

        // A hit every 280 ms, the fire rate of the Uzi: the guard spends a large
        // part of its aim in recoil
        uint32_t elapsed = MissionScenario::kTickDuration;
        while (pPistol->ammoRemaining() == ammo && elapsed < 5000) {
            if (elapsed % 280 == 0) {
                scenario.hit(pGuard, pAgent);
            }
            scenario.advance(MissionScenario::kTickDuration);
            elapsed += MissionScenario::kTickDuration;
        }

        // The aim ends 2000 ms after it started: the guard fires then, or at the
        // end of the recoil in progress, before the next hit
        REQUIRE( elapsed >= 2000 );
        REQUIRE( elapsed <= 2000 + 280 );
    }

    SECTION( "an autonomous burst lasts between 0.5 and 2 s, fires at the weapon's fire rate, and is followed by the delay between two shots") {
        PedInstance *pAgent = addSturdyPlayerAgent(scenario, 12, 10);
        PedInstance *pEnemyAgent = scenario.addPed(PedInstance::kPedTypeAgent, 10, 10);
        scenario.giveWeapon(pEnemyAgent, fs_knl::Weapon::Uzi);
        advanceUntilEngaged(scenario, pEnemyAgent, pAgent);

        const uint32_t autonomousDelay =
            static_cast<uint32_t>(pEnemyAgent->getAutonomousReactionDelay());
        // Long enough for at least three bursts separated by the reaction delay
        std::vector<uint32_t> shots =
            recordShots(scenario, {pEnemyAgent}, 4 * autonomousDelay)[0];

        // The Uzi fires every 250 ms, i.e. every whole simulation tick above that:
        // a longer time between two shots separates two bursts
        const uint32_t fireInterval = 250 + MissionScenario::kTickDuration;
        std::vector<std::vector<uint32_t>> bursts;
        for (size_t i = 0; i < shots.size(); i++) {
            if (i == 0 || shots[i] - shots[i - 1] > fireInterval) {
                bursts.emplace_back();
            }
            bursts.back().push_back(shots[i]);
        }
        // The last burst may be cut by the end of the recording
        REQUIRE( bursts.size() >= 3 );
        bursts.pop_back();

        for (size_t b = 0; b < bursts.size(); b++) {
            const std::vector<uint32_t> &burst = bursts[b];
            INFO( "burst " << b << " of " << burst.size() << " shots from " << burst.front() << " ms" );
            for (size_t i = 1; i < burst.size(); i++) {
                REQUIRE( burst[i] - burst[i - 1] >= 250 );
            }
            // The burst stops between 500 and 2000 ms after its first shot
            REQUIRE( burst.back() - burst.front() + fireInterval >= 500 );
            REQUIRE( burst.back() - burst.front() <= 2000 );
            if (b > 0) {
                // State timer counted from the end of the previous burst
                const uint32_t timeBetweenBursts = burst.front() - bursts[b - 1].back();
                REQUIRE( timeBetweenBursts >= autonomousDelay );
                REQUIRE( timeBetweenBursts <= autonomousDelay + fireInterval + 7 * MissionScenario::kTickDuration );
            }
        }
    }

    SECTION( "a change of target starts a new aim") {
        PedInstance *pFirstAgent = addSturdyPlayerAgent(scenario, 12, 10);
        PedInstance *pSecondAgent = addSturdyPlayerAgent(scenario, 10, 13);
        PedInstance *pGuard = addArmedGuard(scenario, 10, 10);
        advanceUntilEngaged(scenario, pGuard, pFirstAgent);
        advanceUntilShot(scenario, pGuard);

        // Without a new aim, the guard would fire again 1400 ms after its shot
        pFirstAgent->setPosition(TilePoint(30, 30, MissionScenario::kWalkLevel));
        advanceUntilEngaged(scenario, pGuard, pSecondAgent);

        requireDelay(advanceUntilShot(scenario, pGuard), 2000);
    }
}

/*!
 * @brief Places one of the player's agents with Arms V3, that survives the shots it receives.
 * Its aiming delay is 800 ms with a pistol.
 * @param scenario The scenario where the agent is placed
 * @param tx Tile coordinate on the X axis
 * @param ty Tile coordinate on the Y axis
 * @param brain Version of its Brain mod
 * @return The new agent
 */
static PedInstance *addAgentWithBrain(MissionScenario &scenario, int tx, int ty,
        fs_knl::Mod::EModVersion brain) {
    PedInstance *pAgent = addSturdyPlayerAgent(scenario, tx, ty);
    pAgent->addMod(scenario.mod(fs_knl::Mod::MOD_ARMS, fs_knl::Mod::MOD_V3));
    pAgent->addMod(scenario.mod(fs_knl::Mod::MOD_BRAIN, brain));
    // The faithful reaction gate is get_person_intelligence(p, 100) > 0; a plain
    // player agent (a passive target in most tests) keeps a neutral Intelligence.
    pAgent->initAllLevelsForIPAType(IPAStim::Intelligence,
        MissionScenario::kTestIPAAmount, MissionScenario::kTestIPADependency,
        MissionScenario::kTestIPAEffect);
    return pAgent;
}

/*!
 * @brief Advances time, one game loop at a time, until the ped has recovered from a hit.
 * @param scenario The scenario where the ped is placed
 * @param pPed The ped that has just been hit
 * @return Time in milliseconds until the end of the recoil
 */
static uint32_t advanceThroughRecoil(MissionScenario &scenario, PedInstance *pPed) {
    uint32_t elapsed = 0;
    while (pPed->isState(fs_knl::kPedActionStateHit) || elapsed == 0) {
        scenario.advance(MissionScenario::kTickDuration);
        elapsed += MissionScenario::kTickDuration;
    }
    return elapsed;
}

/*!
 * @brief Hits the target with a shot from the shooter, then takes all the shooter's
 * weapons away so that it fires no real shot afterwards.
 * @param scenario The scenario where the peds are placed
 * @param pTarget The ped that is hit
 * @param pShooter The ped that shot, with a weapon in hand
 */
static void hitThenDisarm(MissionScenario &scenario, PedInstance *pTarget, PedInstance *pShooter) {
    scenario.hit(pTarget, pShooter);
    while (pShooter->numWeapons() > 0) {
        delete pShooter->removeWeaponAtIndex(0);
    }
}

/*!
 * @brief Returns the threat that a player agent fires at on its own.
 * @param pAgent One of the player's agents
 * @return Its target, or nullptr if it fires at no one
 */
static PedInstance *agentTargetOf(PedInstance *pAgent) {
    // The target now lives on the ped (person[0x2a]).
    return pAgent->targetPerson();
}

TEST_CASE( "Player agent autonomy", "[kernel][scenario][engagement]" ) {
    MissionScenario scenario;

    SECTION( "an agent holding a loaded pistol fires back at a guard that hit it within pistol range, after its aiming delay") {
        PedInstance *pAgent = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V1);
        REQUIRE( pAgent->reactsToThreats() );
        scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        PedInstance *pGuard = addArmedGuard(scenario, 10, 10);

        scenario.hit(pAgent, pGuard);
        advanceThroughRecoil(scenario, pAgent);

        // The aim starts once the recoil is over: 800 ms with Arms V3 and a pistol
        requireDelay(advanceUntilShot(scenario, pAgent), 800);
    }

    SECTION( "an agent with no Intelligence boost hit by a guard never fires back on its own") {
        PedInstance *pAgent = addSturdyPlayerAgent(scenario, 12, 10);
        // func_318fe gates on get_person_intelligence(p, 100) > 0.
        pAgent->initAllLevelsForIPAType(IPAStim::Intelligence, 0, 255, 0);
        REQUIRE_FALSE( pAgent->reactsToThreats() );
        fs_knl::WeaponInstance *pPistol = scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        const int ammo = pPistol->ammoRemaining();
        PedInstance *pGuard = addArmedGuard(scenario, 10, 10);

        scenario.hit(pAgent, pGuard);
        scenario.advance(4000);

        // The guard is its aggressor, but the agent does nothing about it
        REQUIRE( pAgent->trackedThreats().aggressor() == pGuard );
        REQUIRE( pPistol->ammoRemaining() == ammo );
    }

    SECTION( "an agent with no weapon in hand draws a loaded weapon and fires back") {
        PedInstance *pAgent = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V1);
        fs_knl::WeaponInstance *pPistol = scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        pAgent->deselectWeapon();
        PedInstance *pGuard = addArmedGuard(scenario, 10, 10);

        scenario.hit(pAgent, pGuard);
        scenario.advance(4000);

        // Without an autonomy tier, the agent draws its loaded weapon like any
        // other reacting agent.
        REQUIRE( pAgent->selectedWeapon() == pPistol );
    }

    SECTION( "an agent whose aggressor is beyond its weapon's range waits and does not move") {
        // 2560 units away: beyond the 1280 of the agent's pistol, within the guard's long-range rifle
        PedInstance *pAgent = addAgentWithBrain(scenario, 20, 10, fs_knl::Mod::MOD_V1);
        fs_knl::WeaponInstance *pPistol = scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        const int ammo = pPistol->ammoRemaining();
        PedInstance *pGuard = addArmedGuard(scenario, 10, 10);
        scenario.giveWeapon(pGuard, fs_knl::Weapon::LongRange);
        const TilePoint position = pAgent->position();

        scenario.hit(pAgent, pGuard);
        scenario.advance(4000);

        REQUIRE( pAgent->trackedThreats().aggressor() == pGuard );
        REQUIRE( pPistol->ammoRemaining() == ammo );
        REQUIRE( pAgent->position().tx == position.tx );
        REQUIRE( pAgent->position().ty == position.ty );
    }

    SECTION( "an agent fires at a tracked threat that has not hit it") {
        PedInstance *pAgent = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V1);
        scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        // An unarmed guard within pistol range never hits the agent
        PedInstance *pGuard = scenario.addPed(PedInstance::kPedTypeGuard, 10, 10);
        pGuard->setStartHealth(100000, true);

        advanceUntilShot(scenario, pAgent);

        // Without an autonomy tier, any tracked threat is engaged.
        REQUIRE( pAgent->trackedThreats().contains(pGuard) );
        REQUIRE( agentTargetOf(pAgent) == pGuard );
    }

    SECTION( "an agent under a move order does not stop to fire back, but still tracks threats; once it arrives, it fires back after an aiming delay") {
        PedInstance *pAgent = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V1);
        fs_knl::WeaponInstance *pPistol = scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        const int ammo = pPistol->ammoRemaining();
        PedInstance *pGuard = addArmedGuard(scenario, 10, 10);
        // Peds walk on the tiles reachable from where they stood when the graph was built
        scenario.mission().buildNavigationGraph();
        // The destination stays within pistol range of the guard
        pAgent->addActionWalk(TilePoint(14, 10, MissionScenario::kWalkLevel), false);
        scenario.advance(MissionScenario::kTickDuration);

        hitThenDisarm(scenario, pAgent, pGuard);
        REQUIRE( pAgent->trackedThreats().aggressor() == pGuard );

        // The agent walks to its destination without firing
        uint32_t walkTime = 0;
        while (pAgent->currentAction() != nullptr) {
            REQUIRE( walkTime < 4000 );
            REQUIRE( pPistol->ammoRemaining() == ammo );
            scenario.advance(MissionScenario::kTickDuration);
            walkTime += MissionScenario::kTickDuration;
        }
        REQUIRE( pAgent->position().tx == 14 );
        REQUIRE( pAgent->trackedThreats().contains(pGuard) );

        requireDelay(advanceUntilShot(scenario, pAgent), 800);
    }

    SECTION( "a player's order to fire interrupts the agent's autonomous fire immediately") {
        PedInstance *pAgent = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V1);
        fs_knl::WeaponInstance *pPistol = scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        PedInstance *pGuard = addArmedGuard(scenario, 10, 10);
        hitThenDisarm(scenario, pAgent, pGuard);
        advanceUntilShot(scenario, pAgent);
        const fs_knl::WorldPoint guardLocW(pGuard->position());

        const uint32_t autonomousDelay =
            static_cast<uint32_t>(pAgent->getAutonomousReactionDelay());
        // 200 ms after the autonomous shot, the player starts ordering the agent to fire
        scenario.advance(200);
        uint32_t elapsed = 200;
        const int ammo = pPistol->ammoRemaining();
        while (pPistol->ammoRemaining() == ammo) {
            REQUIRE( elapsed < 2 * autonomousDelay );
            pAgent->addActionShootAt(guardLocW);
            scenario.advance(MissionScenario::kTickDuration);
            elapsed += MissionScenario::kTickDuration;
        }

        // The shot fired on its own becomes an ordered one: the next shot comes after the
        // ordered state timer, not a reload term
        requireTimeBetweenShots(elapsed, autonomousDelay);
        // Once the player stops, resuming autonomous fire needs a new aim
        requireTimeBetweenShots(advanceUntilShot(scenario, pAgent), autonomousDelay + 800);
    }

    SECTION( "ordered shots keep firing with no aim and the ordered reaction delay") {
        PedInstance *pAgent = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V1);
        fs_knl::WeaponInstance *pPistol = scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        PedInstance *pGuard = addArmedGuard(scenario, 10, 10);
        hitThenDisarm(scenario, pAgent, pGuard);
        advanceThroughRecoil(scenario, pAgent);
        const fs_knl::WorldPoint guardLocW(pGuard->position());

        const uint32_t autonomousDelay =
            static_cast<uint32_t>(pAgent->getAutonomousReactionDelay());
        // The player keeps ordering the agent to fire at the guard
        std::vector<uint32_t> shots;
        int ammo = pPistol->ammoRemaining();
        for (uint32_t elapsed = 0; elapsed < 3 * autonomousDelay; elapsed += MissionScenario::kTickDuration) {
            pAgent->addActionShootAt(guardLocW);
            scenario.advance(MissionScenario::kTickDuration);
            if (pPistol->ammoRemaining() < ammo) {
                shots.push_back(elapsed);
            }
            ammo = pPistol->ammoRemaining();
        }

        // No aim before the first shot, then the ordered state timer
        REQUIRE( shots.size() >= 3 );
        REQUIRE( shots[0] == 0 );
        for (size_t i = 1; i < shots.size(); i++) {
            requireTimeBetweenShots(shots[i] - shots[i - 1], autonomousDelay);
        }
    }

    SECTION( "a move order given during an autonomous burst is carried out") {
        PedInstance *pAgent = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V1);
        scenario.giveWeapon(pAgent, fs_knl::Weapon::Uzi);
        PedInstance *pGuard = addArmedGuard(scenario, 10, 10);
        scenario.mission().buildNavigationGraph();
        hitThenDisarm(scenario, pAgent, pGuard);
        advanceUntilShot(scenario, pAgent);

        pAgent->addActionWalk(TilePoint(14, 12, MissionScenario::kWalkLevel), false);

        uint32_t elapsed = 0;
        while (pAgent->position().tx != 14 || pAgent->position().ty != 12) {
            REQUIRE( elapsed < 20000 );
            scenario.advance(MissionScenario::kTickDuration);
            elapsed += MissionScenario::kTickDuration;
        }
    }

    SECTION( "an agent with no weapon in hand draws its best loaded weapon when it tracks a threat") {
        PedInstance *pAgent = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V3);
        REQUIRE( pAgent->reactsToThreats() );
        scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        fs_knl::WeaponInstance *pUzi = scenario.giveWeapon(pAgent, fs_knl::Weapon::Uzi);
        pAgent->deselectWeapon();
        scenario.advance(1000);
        REQUIRE( pAgent->selectedWeapon() == nullptr );

        // An unarmed guard within the agent's perception range
        scenario.addPed(PedInstance::kPedTypeGuard, 10, 10);
        scenario.advance(1000);

        REQUIRE( pAgent->selectedWeapon() == pUzi );
    }

    SECTION( "an agent holding an empty weapon draws a loaded one when it tracks a threat") {
        PedInstance *pAgent = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V3);
        fs_knl::WeaponInstance *pPistol = scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        fs_knl::WeaponInstance *pEmptyUzi = scenario.giveWeapon(pAgent, fs_knl::Weapon::Uzi, 0);
        REQUIRE( pAgent->selectedWeapon() == pEmptyUzi );

        // An unarmed guard never hits the agent
        scenario.addPed(PedInstance::kPedTypeGuard, 10, 10);
        uint32_t elapsed = 0;
        while (pAgent->selectedWeapon() != pPistol) {
            REQUIRE( elapsed < 2000 );
            scenario.advance(MissionScenario::kTickDuration);
            elapsed += MissionScenario::kTickDuration;
        }

        advanceUntilShot(scenario, pAgent);
        REQUIRE( pEmptyUzi->ammoRemaining() == 0 );
    }

    SECTION( "an agent holding a weapon keeps it, even if a better one is in its inventory") {
        PedInstance *pAgent = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pAgent, fs_knl::Weapon::Minigun);
        fs_knl::WeaponInstance *pPistol = scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        // An unarmed guard never hits the agent
        scenario.addPed(PedInstance::kPedTypeGuard, 10, 10);

        advanceUntilShot(scenario, pAgent);

        REQUIRE( pAgent->selectedWeapon() == pPistol );
    }

    SECTION( "an agent draws a longer-range weapon when the selected one cannot reach the threat") {
        PedInstance *pAgent = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V3);
        // Eyes V3 so the agent tracks a guard beyond the pistol range
        pAgent->addMod(scenario.mod(fs_knl::Mod::MOD_EYES, fs_knl::Mod::MOD_V3));
        fs_knl::WeaponInstance *pPistol = scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        fs_knl::WeaponInstance *pRifle = scenario.giveWeapon(pAgent, fs_knl::Weapon::LongRange);
        pAgent->deselectWeapon();
        pAgent->selectWeapon(pPistol);

        // A guard 1792 units away: beyond the pistol (1280) but within the
        // long-range rifle (6144) and the agent's Eyes V3 perception (2048).
        scenario.addPed(PedInstance::kPedTypeGuard, 19, 10);

        uint32_t elapsed = 0;
        while (pAgent->selectedWeapon() != pRifle) {
            REQUIRE( elapsed < 3000 );
            scenario.advance(MissionScenario::kTickDuration);
            elapsed += MissionScenario::kTickDuration;
        }
    }

    SECTION( "an agent holding a Persuadotron keeps it and does not fire") {
        PedInstance *pAgent = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        fs_knl::WeaponInstance *pPersuadotron = scenario.giveWeapon(pAgent, fs_knl::Weapon::Persuadatron);
        PedInstance *pGuard = scenario.addPed(PedInstance::kPedTypeGuard, 10, 10);

        scenario.advance(4000);

        REQUIRE( pAgent->trackedThreats().contains(pGuard) );
        REQUIRE( pAgent->selectedWeapon() == pPersuadotron );
        REQUIRE( agentTargetOf(pAgent) == nullptr );
    }

    SECTION( "an agent whose target dies fires at another tracked threat in range") {
        PedInstance *pAgent = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V3);
        // Eyes V1 track 2 threats
        pAgent->addMod(scenario.mod(fs_knl::Mod::MOD_EYES, fs_knl::Mod::MOD_V1));
        scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        PedInstance *pTarget = scenario.addPed(PedInstance::kPedTypeGuard, 11, 10);
        PedInstance *pOther = scenario.addPed(PedInstance::kPedTypeGuard, 15, 10);
        pOther->setStartHealth(100000, true);
        advanceUntilShot(scenario, pAgent);
        REQUIRE( agentTargetOf(pAgent) == pTarget );

        pTarget->setHealth(0);
        scenario.advance(MissionScenario::kTickDuration);
        REQUIRE( pTarget->isDead() );
        advanceUntilShot(scenario, pAgent);

        REQUIRE( agentTargetOf(pAgent) == pOther );
    }

    SECTION( "an agent fires at the nearest threat within its weapon's range without having been hit") {
        PedInstance *pAgent = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        // Unarmed guards never hit the agent
        scenario.addPed(PedInstance::kPedTypeGuard, 16, 10);
        PedInstance *pNearest = scenario.addPed(PedInstance::kPedTypeGuard, 10, 10);

        advanceUntilShot(scenario, pAgent);

        REQUIRE( agentTargetOf(pAgent) == pNearest );
        REQUIRE( pAgent->trackedThreats().aggressor() == nullptr );
    }

    SECTION( "an agent keeps its target while it is tracked and in range, even when another threat comes closer") {
        PedInstance *pAgent = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V3);
        // Eyes V1 track 2 threats
        pAgent->addMod(scenario.mod(fs_knl::Mod::MOD_EYES, fs_knl::Mod::MOD_V1));
        fs_knl::WeaponInstance *pPistol = scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        PedInstance *pTarget = scenario.addPed(PedInstance::kPedTypeGuard, 10, 10);
        pTarget->setStartHealth(100000, true);
        advanceUntilShot(scenario, pAgent);
        REQUIRE( agentTargetOf(pAgent) == pTarget );

        PedInstance *pCloser = scenario.addPed(PedInstance::kPedTypeGuard, 13, 10);
        pCloser->setStartHealth(100000, true);
        const uint32_t autonomousDelay =
            static_cast<uint32_t>(pAgent->getAutonomousReactionDelay());
        const int ammo = pPistol->ammoRemaining();
        scenario.advance(2 * autonomousDelay);

        REQUIRE( pAgent->trackedThreats().first() == pCloser );
        REQUIRE( pPistol->ammoRemaining() < ammo );
        REQUIRE( agentTargetOf(pAgent) == pTarget );
    }

    SECTION( "an agent with a shotgun ignores a tracked threat beyond 1024 units and fires at a closer one") {
        PedInstance *pAgent = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V3);
        // Eyes V1 track 2 threats within 1536 units
        pAgent->addMod(scenario.mod(fs_knl::Mod::MOD_EYES, fs_knl::Mod::MOD_V1));
        scenario.giveWeapon(pAgent, fs_knl::Weapon::Shotgun);
        // 1280 units away, the aggressor leads the tracked threats but is beyond shotgun range
        PedInstance *pAggressor = addArmedGuard(scenario, 7, 10);
        PedInstance *pCloser = scenario.addPed(PedInstance::kPedTypeGuard, 14, 10);
        pCloser->setStartHealth(100000, true);
        hitThenDisarm(scenario, pAgent, pAggressor);
        REQUIRE( pAgent->trackedThreats().first() == pAggressor );

        advanceUntilShot(scenario, pAgent);

        REQUIRE( agentTargetOf(pAgent) == pCloser );
    }

    SECTION( "an agent with no tracked threat in range waits and does not move") {
        PedInstance *pAgent = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V3);
        // Eyes V2 perceive threats within 1792 units
        pAgent->addMod(scenario.mod(fs_knl::Mod::MOD_EYES, fs_knl::Mod::MOD_V2));
        fs_knl::WeaponInstance *pPistol = scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        const int ammo = pPistol->ammoRemaining();
        // 1536 units away: beyond the faithful pistol detection range (1098)
        PedInstance *pGuard = scenario.addPed(PedInstance::kPedTypeGuard, 6, 10);
        const TilePoint position = pAgent->position();

        scenario.advance(4000);

        REQUIRE_FALSE( pAgent->trackedThreats().contains(pGuard) );
        REQUIRE( agentTargetOf(pAgent) == nullptr );
        REQUIRE( pPistol->ammoRemaining() == ammo );
        REQUIRE( pAgent->position().tx == position.tx );
        REQUIRE( pAgent->position().ty == position.ty );
    }

    SECTION( "an agent engaging a threat switches to its aggressor when hit by another threat within its perception range") {
        PedInstance *pAgent = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V3);
        // Eyes V1 track 2 threats within 1536 units
        pAgent->addMod(scenario.mod(fs_knl::Mod::MOD_EYES, fs_knl::Mod::MOD_V1));
        scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        PedInstance *pNearest = scenario.addPed(PedInstance::kPedTypeGuard, 11, 10);
        pNearest->setStartHealth(100000, true);
        advanceUntilShot(scenario, pAgent);
        REQUIRE( agentTargetOf(pAgent) == pNearest );

        // 1024 units away: within the perception range and pistol range
        PedInstance *pAggressor = addArmedGuard(scenario, 16, 10);
        hitThenDisarm(scenario, pAgent, pAggressor);

        REQUIRE( agentTargetOf(pAgent) == pAggressor );
        advanceThroughRecoil(scenario, pAgent);
        advanceUntilShot(scenario, pAgent);
        REQUIRE( agentTargetOf(pAgent) == pAggressor );
    }

    SECTION( "a strongly stimulated agent behaves like any other reacting agent") {
        PedInstance *pAgent = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V3);
        pAgent->initAllLevelsForIPAType(IPAStim::Intelligence, 255, 0, 255);
        REQUIRE( pAgent->reactsToThreats() );
        scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        fs_knl::WeaponInstance *pUzi = scenario.giveWeapon(pAgent, fs_knl::Weapon::Uzi);
        pAgent->deselectWeapon();
        scenario.addPed(PedInstance::kPedTypeGuard, 16, 10);
        PedInstance *pNearest = scenario.addPed(PedInstance::kPedTypeGuard, 10, 10);
        pNearest->setStartHealth(100000, true);

        // The agent draws its weapon at its first scan
        scenario.advance(1000);
        advanceUntilShot(scenario, pAgent);

        // It draws its best weapon and fires at the nearest threat without having been hit
        REQUIRE( pAgent->selectedWeapon() == pUzi );
        REQUIRE( agentTargetOf(pAgent) == pNearest );
    }
}

/*!
 * @brief Places a ped persuaded by the given agent, with a weapon in hand, that survives
 * the shots it receives.
 * @param scenario The scenario where the ped is placed
 * @param type Type of ped
 * @param tx Tile coordinate on the X axis
 * @param ty Tile coordinate on the Y axis
 * @param pPersuader The player's agent that persuades the ped
 * @param weapon Type of the weapon in its hand
 * @return The new persuaded ped
 */
static PedInstance *addArmedPersuadedPed(MissionScenario &scenario, PedInstance::PedType type,
        int tx, int ty, PedInstance *pPersuader, fs_knl::Weapon::WeaponType weapon) {
    PedInstance *pPed = scenario.addPersuadedPed(type, tx, ty, pPersuader);
    pPed->setStartHealth(100000, true);
    scenario.giveWeapon(pPed, weapon);
    return pPed;
}

TEST_CASE( "Persuaded peds firing", "[kernel][scenario][engagement]" ) {
    MissionScenario scenario;

    SECTION( "when an agent fires back on its own, its persuaded peds fire with it, without aiming") {
        PedInstance *pAgent = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V1);
        PedInstance *pCivilian = addArmedPersuadedPed(scenario, PedInstance::kPedTypeCivilian,
            12, 11, pAgent, fs_knl::Weapon::Pistol);
        scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        PedInstance *pGuard = addArmedGuard(scenario, 10, 10);
        hitThenDisarm(scenario, pAgent, pGuard);

        const uint32_t autonomousDelay =
            static_cast<uint32_t>(pAgent->getAutonomousReactionDelay());
        // Long enough for at least two autonomous shots of the agent
        std::vector<std::vector<uint32_t>> shots =
            recordShots(scenario, {pAgent, pCivilian}, 2 * autonomousDelay);

        // The agent aims then fires on the reaction timer; the civilian fires with each shot
        REQUIRE( shots[0].size() >= 2 );
        REQUIRE( shots[1].size() == shots[0].size() );
        for (size_t i = 0; i < shots[0].size(); i++) {
            REQUIRE( shots[1][i] <= shots[0][i] + MissionScenario::kTickDuration );
        }
    }

    SECTION( "persuaded peds still fire with an ordered shot, at the same point as their persuader") {
        PedInstance *pAgent = addSturdyPlayerAgent(scenario, 12, 10);
        scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        PedInstance *pCivilian = addArmedPersuadedPed(scenario, PedInstance::kPedTypeCivilian,
            12, 11, pAgent, fs_knl::Weapon::Pistol);
        const int ammo = pCivilian->selectedWeapon()->ammoRemaining();

        pAgent->addActionShootAt(fs_knl::WorldPoint(TilePoint(10, 10, MissionScenario::kWalkLevel)));
        scenario.advance(MissionScenario::kTickDuration);

        REQUIRE( pCivilian->selectedWeapon()->ammoRemaining() == ammo - 1 );
    }

    SECTION( "a persuaded ped with a pistol fires at most every 800 ms, whatever its own Reactivity") {
        PedInstance *pAgent = addSturdyPlayerAgent(scenario, 12, 10);
        PedInstance *pCivilian = addArmedPersuadedPed(scenario, PedInstance::kPedTypeCivilian,
            12, 11, pAgent, fs_knl::Weapon::Pistol);
        // Unpersuaded, an enemy agent with Arms V3 would fire again after 125 + 600 ms
        PedInstance *pEnemyAgent = scenario.addPed(PedInstance::kPedTypeAgent, 13, 11);
        pEnemyAgent->addMod(scenario.mod(fs_knl::Mod::MOD_ARMS, fs_knl::Mod::MOD_V3));
        pEnemyAgent->setStartHealth(100000, true);
        scenario.persuade(pEnemyAgent, pAgent);
        scenario.giveWeapon(pEnemyAgent, fs_knl::Weapon::Pistol);
        const fs_knl::WorldPoint aimedLocW(TilePoint(10, 10, MissionScenario::kWalkLevel));

        // Each persuaded ped is told to fire at every game loop, as its persuader would
        const std::vector<PedInstance *> persuaded = {pCivilian, pEnemyAgent};
        std::vector<std::vector<uint32_t>> shots(persuaded.size());
        for (uint32_t elapsed = 0; elapsed < 4000; elapsed += MissionScenario::kTickDuration) {
            std::vector<int> ammo;
            for (PedInstance *pPed : persuaded) {
                ammo.push_back(pPed->selectedWeapon()->ammoRemaining());
                pPed->addActionShootAt(aimedLocW);
            }
            scenario.advance(MissionScenario::kTickDuration);
            for (size_t p = 0; p < persuaded.size(); p++) {
                if (persuaded[p]->selectedWeapon()->ammoRemaining() < ammo[p]) {
                    shots[p].push_back(elapsed);
                }
            }
        }

        // Persuaded reaction delay of 200 ms for both, with no reload term
        REQUIRE( shots[0].size() >= 3 );
        REQUIRE( shots[1] == shots[0] );
        for (size_t i = 1; i < shots[0].size(); i++) {
            requireTimeBetweenShots(shots[0][i] - shots[0][i - 1], 200);
        }
    }
    SECTION( "a persuaded ped with an automatic weapon fires at its fire rate during its persuader's bursts") {
        PedInstance *pAgent = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V1);
        PedInstance *pCivilian = addArmedPersuadedPed(scenario, PedInstance::kPedTypeCivilian,
            12, 11, pAgent, fs_knl::Weapon::Uzi);
        scenario.giveWeapon(pAgent, fs_knl::Weapon::Uzi);
        PedInstance *pGuard = addArmedGuard(scenario, 10, 10);
        hitThenDisarm(scenario, pAgent, pGuard);

        const uint32_t autonomousDelay =
            static_cast<uint32_t>(pAgent->getAutonomousReactionDelay());
        // The agent fires on its own until the guard stops being its aggressor;
        // record several of its bursts to collect the civilian's bursts too
        const std::vector<uint32_t> shots =
            recordShots(scenario, {pCivilian}, 3 * autonomousDelay)[0];

        // The Uzi fires every 250 ms, i.e. every whole simulation tick above that:
        // a longer time between two shots separates two bursts
        const uint32_t fireInterval = 250 + MissionScenario::kTickDuration;
        std::vector<std::vector<uint32_t>> bursts;
        for (size_t i = 0; i < shots.size(); i++) {
            if (i == 0 || shots[i] - shots[i - 1] > fireInterval) {
                bursts.emplace_back();
            }
            bursts.back().push_back(shots[i]);
        }
        // Each autonomous burst of the agent lasts 2 s at most: the civilian's bursts end with it
        REQUIRE( bursts.size() >= 2 );
        for (size_t b = 0; b < bursts.size(); b++) {
            const std::vector<uint32_t> &burst = bursts[b];
            INFO( "burst " << b << " of " << burst.size() << " shots from " << burst.front() << " ms" );
            for (size_t i = 1; i < burst.size(); i++) {
                REQUIRE( burst[i] - burst[i - 1] >= 250 );
            }
            REQUIRE( burst.back() - burst.front() <= 2000 + fireInterval );
            if (b > 0) {
                // Reaction delay of 200 ms and Uzi reload time of 100 ms, at least
                REQUIRE( burst.front() - bursts[b - 1].back() >= 300 );
            }
        }
    }
    SECTION( "a persuaded ped with an automatic weapon ends its burst with its persuader's single shot") {
        PedInstance *pAgent = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V1);
        PedInstance *pCivilian = addArmedPersuadedPed(scenario, PedInstance::kPedTypeCivilian,
            12, 11, pAgent, fs_knl::Weapon::Uzi);
        scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        PedInstance *pGuard = addArmedGuard(scenario, 10, 10);
        hitThenDisarm(scenario, pAgent, pGuard);

        const uint32_t autonomousDelay =
            static_cast<uint32_t>(pAgent->getAutonomousReactionDelay());
        // The agent aims for 800 ms, then fires its pistol on the reaction timer
        const std::vector<std::vector<uint32_t>> shots =
            recordShots(scenario, {pAgent, pCivilian}, 2 * autonomousDelay);

        // Each burst of the civilian starts with a shot of the agent and is over before the next one
        REQUIRE( shots[0].size() >= 2 );
        size_t next = 0;
        for (size_t a = 0; a < shots[0].size(); a++) {
            const uint32_t end = a + 1 < shots[0].size() ? shots[0][a + 1] : 2 * autonomousDelay;
            INFO( "agent shot " << a << " at " << shots[0][a] << " ms" );
            REQUIRE( next < shots[1].size() );
            REQUIRE( shots[1][next] <= shots[0][a] + MissionScenario::kTickDuration );
            while (next < shots[1].size() && shots[1][next] < end) {
                next++;
            }
        }
        REQUIRE( next == shots[1].size() );
    }

    SECTION( "a threat near a persuaded ped but outside its persuader's tracked threats triggers no fire") {
        // Far from the guard, the agent does not track it, and would fire at it if it did
        PedInstance *pAgent = addAgentWithBrain(scenario, 2, 30, fs_knl::Mod::MOD_V3);
        REQUIRE( pAgent->reactsToThreats() );
        fs_knl::WeaponInstance *pAgentPistol = scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        PedInstance *pCivilian = addArmedPersuadedPed(scenario, PedInstance::kPedTypeCivilian,
            3, 30, pAgent, fs_knl::Weapon::Pistol);
        // An unarmed guard within pistol range of the civilian never hits it
        PedInstance *pGuard = scenario.addPed(PedInstance::kPedTypeGuard, 10, 10);
        pCivilian->setPosition(TilePoint(12, 10, MissionScenario::kWalkLevel));
        const int agentAmmo = pAgentPistol->ammoRemaining();
        const int civilianAmmo = pCivilian->selectedWeapon()->ammoRemaining();

        scenario.advance(4000);

        REQUIRE_FALSE( pAgent->trackedThreats().contains(pGuard) );
        REQUIRE( pAgentPistol->ammoRemaining() == agentAmmo );
        REQUIRE( pCivilian->selectedWeapon()->ammoRemaining() == civilianAmmo );
    }
}

TEST_CASE( "Peds in vehicles", "[kernel][scenario][engagement]" ) {
    MissionScenario scenario;

    SECTION( "a guard tracks and engages a player agent driving a car within its detection range") {
        PedInstance *pAgent = scenario.addPlayerAgent(12, 10);
        fs_knl::GenericCar *pCar = scenario.addCar(12, 10);
        pCar->setDriver(pAgent);
        REQUIRE( pAgent->isInVehicle() );
        PedInstance *pGuard = addArmedGuard(scenario, 10, 10);

        scenario.advance(320);

        REQUIRE( pGuard->trackedThreats().contains(pAgent) );
        REQUIRE( targetOf(pGuard) == pAgent );
    }

    SECTION( "an enemy agent in a vehicle neither scans nor fires on its own") {
        PedInstance *pAgent = addSturdyPlayerAgent(scenario, 12, 10);
        PedInstance *pEnemyAgent = scenario.addPed(PedInstance::kPedTypeAgent, 10, 10);
        fs_knl::WeaponInstance *pPistol = scenario.giveWeapon(pEnemyAgent, fs_knl::Weapon::Pistol);
        const int ammo = pPistol->ammoRemaining();
        fs_knl::GenericCar *pCar = scenario.addCar(10, 10);
        pCar->setDriver(pEnemyAgent);

        scenario.advance(4000);

        REQUIRE( pEnemyAgent->trackedThreats().isEmpty() );
        REQUIRE( targetOf(pEnemyAgent) == nullptr );
        REQUIRE( pPistol->ammoRemaining() == ammo );
        REQUIRE( pAgent->health() == pAgent->startHealth() );
    }

    SECTION( "a player agent in a vehicle does not fire on its own") {
        PedInstance *pAgent = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V3);
        REQUIRE( pAgent->reactsToThreats() );
        fs_knl::WeaponInstance *pPistol = scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        const int ammo = pPistol->ammoRemaining();
        fs_knl::GenericCar *pCar = scenario.addCar(12, 10);
        pCar->setDriver(pAgent);
        // An unarmed guard within pistol range never hits the agent
        scenario.addPed(PedInstance::kPedTypeGuard, 10, 10);

        scenario.advance(4000);

        REQUIRE( pAgent->trackedThreats().isEmpty() );
        REQUIRE( agentTargetOf(pAgent) == nullptr );
        REQUIRE( pPistol->ammoRemaining() == ammo );
    }

    SECTION( "after leaving the vehicle, a guard tracks threats again from its next scan") {
        PedInstance *pAgent = scenario.addPlayerAgent(12, 10);
        PedInstance *pGuard = scenario.addPed(PedInstance::kPedTypeGuard, 10, 10);
        fs_knl::GenericCar *pCar = scenario.addCar(10, 10);
        pCar->setDriver(pGuard);
        scenario.advance(1000);
        REQUIRE( pGuard->trackedThreats().isEmpty() );

        pCar->dropPassenger(pGuard);
        REQUIRE_FALSE( pGuard->isInVehicle() );

        // The sensor runs every tick: the guard scans as soon as it leaves the car.
        scenario.advance(MissionScenario::kTickDuration);
        REQUIRE( pGuard->trackedThreats().contains(pAgent) );
    }

    SECTION( "a guard put in a vehicle while engaging puts its weapon away and resumes its default actions") {
        PedInstance *pAgent = scenario.addPlayerAgent(12, 10);
        PedInstance *pGuard = scenario.addPed(PedInstance::kPedTypeGuard, 10, 10);
        pGuard->addToDefaultActions(new fs_knl::WaitAction(fs_knl::WaitAction::kWaitTime, 100000));
        pGuard->setCurrentActionWithSource(fs_knl::Action::kActionDefault);
        scenario.giveWeapon(pGuard, fs_knl::Weapon::Pistol);
        scenario.advance(1000);
        REQUIRE( targetOf(pGuard) == pAgent );

        fs_knl::GenericCar *pCar = scenario.addCar(10, 10);
        pCar->setDriver(pGuard);
        scenario.advance(2000);

        REQUIRE( targetOf(pGuard) == nullptr );
        REQUIRE_FALSE( pGuard->isArmed() );
        REQUIRE( pGuard->isCurrentActionFromSource(fs_knl::Action::kActionDefault) );
    }
}

/*!
 * @brief Tells whether a ped is one of the members of the mission's tactical network.
 * @param scenario The scenario where the ped is placed
 * @param pPed The ped
 * @return true if the network query returns pPed
 */
static bool isNetworkMember(MissionScenario &scenario, PedInstance *pPed) {
    std::vector<PedInstance *> members = scenario.mission().tacticalNetwork();
    return std::ranges::find(members, pPed) != members.end();
}

/*!
 * @brief Adds a guard that never fires and survives many shots.
 * @param scenario The scenario where the guard is placed
 * @param tx Tile coordinate on the X axis
 * @param ty Tile coordinate on the Y axis
 * @return The new guard
 */
static PedInstance *addUnarmedSturdyGuard(MissionScenario &scenario, int tx, int ty) {
    PedInstance *pGuard = scenario.addPed(PedInstance::kPedTypeGuard, tx, ty);
    pGuard->setStartHealth(100000, true);
    return pGuard;
}

/*!
 * @brief Adds a guard with a pistol that survives many shots.
 * @param scenario The scenario where the guard is placed
 * @param tx Tile coordinate on the X axis
 * @param ty Tile coordinate on the Y axis
 * @return The new guard
 */
static PedInstance *addArmedSturdyGuard(MissionScenario &scenario, int tx, int ty) {
    PedInstance *pGuard = addArmedGuard(scenario, tx, ty);
    pGuard->setStartHealth(100000, true);
    return pGuard;
}

TEST_CASE( "Tactical network", "[kernel][scenario][engagement]" ) {
    MissionScenario scenario;

    SECTION( "a player's agent with a Brain V3 is a member; with a Brain V2 or dead, it is not") {
        PedInstance *pMember = addAgentWithBrain(scenario, 10, 10, fs_knl::Mod::MOD_V3);
        PedInstance *pBrainV2 = addAgentWithBrain(scenario, 10, 12, fs_knl::Mod::MOD_V2);
        PedInstance *pDead = addAgentWithBrain(scenario, 10, 14, fs_knl::Mod::MOD_V3);

        pDead->setHealth(0);

        REQUIRE( isNetworkMember(scenario, pMember) );
        REQUIRE_FALSE( isNetworkMember(scenario, pBrainV2) );
        REQUIRE_FALSE( isNetworkMember(scenario, pDead) );
    }

    SECTION( "a persuaded player's agent, one in a vehicle and an enemy agent with a Brain V3 are not members") {
        PedInstance *pPersuaded = addAgentWithBrain(scenario, 20, 20, fs_knl::Mod::MOD_V3);
        PedInstance *pDriver = addAgentWithBrain(scenario, 10, 18, fs_knl::Mod::MOD_V3);
        // An enemy agent has a Brain V3
        PedInstance *pEnemyAgent = scenario.addPed(PedInstance::kPedTypeAgent, 21, 20);
        REQUIRE( pEnemyAgent->hasMinimumVersionOfMod(fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V3) );
        REQUIRE( isNetworkMember(scenario, pPersuaded) );
        REQUIRE( isNetworkMember(scenario, pDriver) );

        scenario.persuade(pPersuaded, pEnemyAgent);
        fs_knl::GenericCar *pCar = scenario.addCar(10, 18);
        pCar->setDriver(pDriver);

        REQUIRE_FALSE( isNetworkMember(scenario, pPersuaded) );
        REQUIRE_FALSE( isNetworkMember(scenario, pDriver) );
        REQUIRE_FALSE( isNetworkMember(scenario, pEnemyAgent) );
    }

    SECTION( "when a member is hit, another member targets the aggressor at once, without waiting for its scan, and fires after its aiming delay") {
        PedInstance *pHitMember = addAgentWithBrain(scenario, 20, 10, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pHitMember, fs_knl::Weapon::Pistol);
        PedInstance *pMember = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pMember, fs_knl::Weapon::Pistol);
        // With a Brain V3, the member scans every 200 ms: at 200 and 400 ms
        scenario.advance(240);

        // About 1145 units from the member: within its detection range and pistol range
        PedInstance *pAggressor = addArmedGuard(scenario, 10, 13);
        hitThenDisarm(scenario, pHitMember, pAggressor);

        REQUIRE( pMember->trackedThreats().first() == pAggressor );
        REQUIRE( agentTargetOf(pMember) == pAggressor );
        requireDelay(advanceUntilShot(scenario, pMember), 800);
        REQUIRE( agentTargetOf(pMember) == pAggressor );
    }

    SECTION( "a member engaging a closer threat switches to the aggressor of a member that is hit") {
        PedInstance *pHitMember = addAgentWithBrain(scenario, 20, 10, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pHitMember, fs_knl::Weapon::Pistol);
        PedInstance *pMember = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pMember, fs_knl::Weapon::Pistol);
        // An unarmed guard next to the member never hits it
        PedInstance *pNearest = scenario.addPed(PedInstance::kPedTypeGuard, 13, 10);
        pNearest->setStartHealth(100000, true);
        PedInstance *pAggressor = addArmedGuard(scenario, 10, 13);
        advanceUntilShot(scenario, pMember);
        REQUIRE( agentTargetOf(pMember) == pNearest );

        hitThenDisarm(scenario, pHitMember, pAggressor);

        REQUIRE( pMember->trackedThreats().first() == pAggressor );
        REQUIRE( agentTargetOf(pMember) == pAggressor );
        advanceUntilShot(scenario, pMember);
        REQUIRE( agentTargetOf(pMember) == pAggressor );
    }

    SECTION( "a member that already targets the aggressor of a member that is hit keeps its aim") {
        PedInstance *pHitMember = addAgentWithBrain(scenario, 20, 10, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pHitMember, fs_knl::Weapon::Pistol);
        PedInstance *pMember = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pMember, fs_knl::Weapon::Pistol);
        PedInstance *pAggressor = addArmedGuard(scenario, 10, 13);
        pAggressor->setStartHealth(100000, true);
        advanceUntilShot(scenario, pMember);
        REQUIRE( agentTargetOf(pMember) == pAggressor );

        hitThenDisarm(scenario, pHitMember, pAggressor);

        // State timer (50 - adrenaline ticks) and no reload, without a new aim
        REQUIRE( agentTargetOf(pMember) == pAggressor );
        requireTimeBetweenShots(advanceUntilShot(scenario, pMember),
            static_cast<uint32_t>(pMember->getAutonomousReactionDelay()));
    }

    SECTION( "a member's own aggressor within its perception range comes before the aggressor of a member that is hit") {
        PedInstance *pHitMember = addAgentWithBrain(scenario, 20, 10, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pHitMember, fs_knl::Weapon::Pistol);
        PedInstance *pMember = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pMember, fs_knl::Weapon::Pistol);
        // 1024 units from the member: within its perception range
        PedInstance *pOwnAggressor = addArmedGuard(scenario, 16, 10);
        // 512 units from the member: closer than its own aggressor
        PedInstance *pTeammateAggressor = addArmedGuard(scenario, 12, 12);
        hitThenDisarm(scenario, pMember, pOwnAggressor);
        REQUIRE( agentTargetOf(pMember) == pOwnAggressor );

        hitThenDisarm(scenario, pHitMember, pTeammateAggressor);

        REQUIRE( pMember->trackedThreats().first() == pOwnAggressor );
        REQUIRE( pMember->trackedThreats().contains(pTeammateAggressor) );
        REQUIRE( agentTargetOf(pMember) == pOwnAggressor );
    }

    SECTION( "the aggressor of a member that is hit is ignored beyond another member's detection range") {
        PedInstance *pHitMember = addAgentWithBrain(scenario, 25, 10, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pHitMember, fs_knl::Weapon::Pistol);
        PedInstance *pMember = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pMember, fs_knl::Weapon::Pistol);
        scenario.advance(240);

        // 4608 units from the member: beyond the 1280 of its perception and its pistol
        PedInstance *pAggressor = addArmedGuard(scenario, 30, 10);
        hitThenDisarm(scenario, pHitMember, pAggressor);

        REQUIRE_FALSE( pMember->trackedThreats().contains(pAggressor) );
        REQUIRE( agentTargetOf(pMember) == nullptr );
    }

    SECTION( "the priority on the aggressor of a member that is hit ends with that member's forget delay") {
        PedInstance *pHitMember = addAgentWithBrain(scenario, 20, 10, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pHitMember, fs_knl::Weapon::Pistol);
        PedInstance *pMember = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pMember, fs_knl::Weapon::Pistol);
        PedInstance *pNearest = scenario.addPed(PedInstance::kPedTypeGuard, 13, 10);
        pNearest->setStartHealth(100000, true);
        PedInstance *pAggressor = addArmedGuard(scenario, 10, 13);
        pAggressor->setStartHealth(100000, true);
        scenario.advance(240);
        REQUIRE( pMember->trackedThreats().first() == pNearest );

        hitThenDisarm(scenario, pHitMember, pAggressor);
        // The member scans several times before the 5 s forget delay is over
        scenario.advance(4800);
        REQUIRE( pMember->trackedThreats().first() == pAggressor );

        // At the first scan after the forget delay, the nearest threat comes first again
        scenario.advance(440);
        REQUIRE( pHitMember->trackedThreats().aggressor() == nullptr );
        REQUIRE( pMember->trackedThreats().first() == pNearest );
    }

    SECTION( "the aggressor of a hit agent without a Brain V3 gets no priority from the members") {
        PedInstance *pHitAgent = addAgentWithBrain(scenario, 20, 10, fs_knl::Mod::MOD_V2);
        scenario.giveWeapon(pHitAgent, fs_knl::Weapon::Pistol);
        PedInstance *pMember = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pMember, fs_knl::Weapon::Pistol);
        PedInstance *pNearest = scenario.addPed(PedInstance::kPedTypeGuard, 13, 10);
        pNearest->setStartHealth(100000, true);
        PedInstance *pAggressor = addArmedGuard(scenario, 10, 13);
        advanceUntilShot(scenario, pMember);
        REQUIRE( agentTargetOf(pMember) == pNearest );

        hitThenDisarm(scenario, pHitAgent, pAggressor);
        scenario.advance(400);

        REQUIRE( pMember->trackedThreats().first() == pNearest );
        REQUIRE( agentTargetOf(pMember) == pNearest );
    }

    SECTION( "an agent without a Brain V3 gives no priority to the aggressor of a member that is hit") {
        PedInstance *pHitMember = addAgentWithBrain(scenario, 20, 10, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pHitMember, fs_knl::Weapon::Pistol);
        PedInstance *pAgent = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V2);
        REQUIRE( pAgent->reactsToThreats() );
        scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        PedInstance *pNearest = scenario.addPed(PedInstance::kPedTypeGuard, 13, 10);
        pNearest->setStartHealth(100000, true);
        PedInstance *pAggressor = addArmedGuard(scenario, 10, 13);
        advanceUntilShot(scenario, pAgent);
        REQUIRE( agentTargetOf(pAgent) == pNearest );

        hitThenDisarm(scenario, pHitMember, pAggressor);
        scenario.advance(400);

        REQUIRE( pAgent->trackedThreats().first() == pNearest );
        REQUIRE( agentTargetOf(pAgent) == pNearest );
    }

    SECTION( "a non-reacting member still ranks the aggressor of a member that is hit, but never fires") {
        PedInstance *pHitMember = addAgentWithBrain(scenario, 20, 10, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pHitMember, fs_knl::Weapon::Pistol);
        PedInstance *pMember = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V3);
        fs_knl::WeaponInstance *pPistol = scenario.giveWeapon(pMember, fs_knl::Weapon::Pistol);
        const int ammo = pPistol->ammoRemaining();
        // A negative Intelligence effect disables the func_318fe reaction gate
        pMember->initAllLevelsForIPAType(IPAStim::Intelligence, 0, 255, 0);
        PedInstance *pNearest = scenario.addPed(PedInstance::kPedTypeGuard, 13, 10);
        pNearest->setStartHealth(100000, true);
        PedInstance *pAggressor = addArmedGuard(scenario, 10, 13);
        // Calmed, the member scans every 400 ms
        scenario.advance(440);
        REQUIRE( !pMember->reactsToThreats() );
        REQUIRE( pMember->trackedThreats().first() == pNearest );

        hitThenDisarm(scenario, pHitMember, pAggressor);
        REQUIRE( pMember->trackedThreats().first() == pAggressor );
        scenario.advance(1000);

        REQUIRE( !pMember->reactsToThreats() );
        REQUIRE( agentTargetOf(pMember) == nullptr );
        REQUIRE( pPistol->ammoRemaining() == ammo );
    }

    SECTION( "the priority on the aggressor of a member that is hit ends when that member leaves the network") {
        PedInstance *pHitMember = addAgentWithBrain(scenario, 20, 10, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pHitMember, fs_knl::Weapon::Pistol);
        PedInstance *pMember = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pMember, fs_knl::Weapon::Pistol);
        PedInstance *pNearest = scenario.addPed(PedInstance::kPedTypeGuard, 13, 10);
        pNearest->setStartHealth(100000, true);
        PedInstance *pAggressor = addArmedGuard(scenario, 10, 13);
        pAggressor->setStartHealth(100000, true);
        scenario.advance(240);
        hitThenDisarm(scenario, pHitMember, pAggressor);
        REQUIRE( pMember->trackedThreats().first() == pAggressor );

        fs_knl::GenericCar *pCar = scenario.addCar(20, 10);
        pCar->setDriver(pHitMember);
        scenario.advance(240);

        REQUIRE( pMember->trackedThreats().first() == pNearest );
    }

    SECTION( "the priority on the aggressor of a member that is hit ends when another threat hits that member") {
        PedInstance *pHitMember = addAgentWithBrain(scenario, 20, 10, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pHitMember, fs_knl::Weapon::Pistol);
        PedInstance *pMember = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pMember, fs_knl::Weapon::Pistol);
        PedInstance *pNearest = scenario.addPed(PedInstance::kPedTypeGuard, 13, 10);
        pNearest->setStartHealth(100000, true);
        PedInstance *pAggressor = addArmedGuard(scenario, 10, 13);
        pAggressor->setStartHealth(100000, true);
        // 4608 units from the member: beyond its detection range
        PedInstance *pNewAggressor = addArmedGuard(scenario, 30, 10);
        scenario.advance(240);
        hitThenDisarm(scenario, pHitMember, pAggressor);
        REQUIRE( pMember->trackedThreats().first() == pAggressor );

        hitThenDisarm(scenario, pHitMember, pNewAggressor);

        REQUIRE( pMember->trackedThreats().first() == pNearest );
        REQUIRE( pMember->trackedThreats().contains(pAggressor) );
    }

    SECTION( "two members facing two guards in range engage different guards") {
        PedInstance *pMember1 = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pMember1, fs_knl::Weapon::Pistol);
        PedInstance *pMember2 = addAgentWithBrain(scenario, 12, 12, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pMember2, fs_knl::Weapon::Pistol);
        // Unarmed guards, at the same distance from both members: the nearest is the same for both
        PedInstance *pNearGuard = addUnarmedSturdyGuard(scenario, 13, 11);
        PedInstance *pFarGuard = addUnarmedSturdyGuard(scenario, 15, 11);

        scenario.advance(240);

        std::vector<PedInstance *> targets{agentTargetOf(pMember1), agentTargetOf(pMember2)};
        REQUIRE( std::ranges::find(targets, pNearGuard) != targets.end() );
        REQUIRE( std::ranges::find(targets, pFarGuard) != targets.end() );
    }

    SECTION( "two members facing a single guard in range both engage it") {
        PedInstance *pMember1 = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pMember1, fs_knl::Weapon::Pistol);
        PedInstance *pMember2 = addAgentWithBrain(scenario, 12, 12, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pMember2, fs_knl::Weapon::Pistol);
        PedInstance *pGuard = addUnarmedSturdyGuard(scenario, 13, 11);

        scenario.advance(240);

        REQUIRE( agentTargetOf(pMember1) == pGuard );
        REQUIRE( agentTargetOf(pMember2) == pGuard );
    }

    SECTION( "a member keeps its target when another member picks it later, even when hit") {
        PedInstance *pMember1 = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pMember1, fs_knl::Weapon::Pistol);
        // Unarmed for now, so that it engages no one
        PedInstance *pMember2 = addAgentWithBrain(scenario, 14, 10, fs_knl::Mod::MOD_V3);
        PedInstance *pGuard = addUnarmedSturdyGuard(scenario, 13, 10);
        scenario.advance(240);
        REQUIRE( agentTargetOf(pMember1) == pGuard );
        REQUIRE( agentTargetOf(pMember2) == nullptr );
        // The guard is the only threat in range: once armed, the other member picks it too
        scenario.giveWeapon(pMember2, fs_knl::Weapon::Pistol);
        scenario.advance(240);
        REQUIRE( agentTargetOf(pMember2) == pGuard );
        // Another guard, in range of both members but farther than the first one
        PedInstance *pOtherGuard = addUnarmedSturdyGuard(scenario, 12, 12);
        scenario.advance(240);
        REQUIRE( pMember1->trackedThreats().contains(pOtherGuard) );
        REQUIRE( pMember2->trackedThreats().contains(pOtherGuard) );

        // Hit from 4608 units away: the aggressor is beyond the range of every member,
        // so both members choose their target again among the guards
        PedInstance *pFarAggressor = addArmedGuard(scenario, 30, 10);
        hitThenDisarm(scenario, pMember1, pFarAggressor);

        REQUIRE( agentTargetOf(pMember1) == pGuard );
        REQUIRE( agentTargetOf(pMember2) == pGuard );
    }

    SECTION( "a member takes its own aggressor even when another member engages it") {
        PedInstance *pMember1 = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pMember1, fs_knl::Weapon::Pistol);
        PedInstance *pMember2 = addAgentWithBrain(scenario, 12, 12, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pMember2, fs_knl::Weapon::Pistol);
        PedInstance *pNearGuard = addArmedSturdyGuard(scenario, 13, 11);
        PedInstance *pFarGuard = addUnarmedSturdyGuard(scenario, 15, 11);
        scenario.advance(240);
        PedInstance *pEngagingNear = agentTargetOf(pMember1) == pNearGuard ? pMember1 : pMember2;
        PedInstance *pEngagingFar = pEngagingNear == pMember1 ? pMember2 : pMember1;
        REQUIRE( agentTargetOf(pEngagingNear) == pNearGuard );
        REQUIRE( agentTargetOf(pEngagingFar) == pFarGuard );

        hitThenDisarm(scenario, pEngagingFar, pNearGuard);

        REQUIRE( agentTargetOf(pEngagingFar) == pNearGuard );
        REQUIRE( agentTargetOf(pEngagingNear) == pNearGuard );
    }

    SECTION( "a member covers a member that is hit even when another member engages the aggressor") {
        // Unarmed, so that it engages no one
        PedInstance *pHitMember = addAgentWithBrain(scenario, 20, 10, fs_knl::Mod::MOD_V3);
        PedInstance *pMember1 = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pMember1, fs_knl::Weapon::Pistol);
        PedInstance *pMember2 = addAgentWithBrain(scenario, 12, 12, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pMember2, fs_knl::Weapon::Pistol);
        PedInstance *pNearGuard = addArmedSturdyGuard(scenario, 13, 11);
        PedInstance *pFarGuard = addUnarmedSturdyGuard(scenario, 15, 11);
        scenario.advance(240);
        PedInstance *pEngagingNear = agentTargetOf(pMember1) == pNearGuard ? pMember1 : pMember2;
        PedInstance *pEngagingFar = pEngagingNear == pMember1 ? pMember2 : pMember1;
        REQUIRE( agentTargetOf(pEngagingFar) == pFarGuard );

        hitThenDisarm(scenario, pHitMember, pNearGuard);

        REQUIRE( agentTargetOf(pEngagingFar) == pNearGuard );
        REQUIRE( agentTargetOf(pEngagingNear) == pNearGuard );
    }

    SECTION( "a member engages the threat that another member is ordered to shoot at") {
        PedInstance *pOrderedMember = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pOrderedMember, fs_knl::Weapon::Pistol);
        PedInstance *pMember = addAgentWithBrain(scenario, 12, 12, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pMember, fs_knl::Weapon::Pistol);
        PedInstance *pNearGuard = addUnarmedSturdyGuard(scenario, 13, 11);
        addUnarmedSturdyGuard(scenario, 15, 11);
        const fs_knl::WorldPoint nearGuardLocW(pNearGuard->position());

        for (uint32_t elapsed = 0; elapsed < 240; elapsed += MissionScenario::kTickDuration) {
            pOrderedMember->addActionShootAt(nearGuardLocW);
            scenario.advance(MissionScenario::kTickDuration);
        }

        REQUIRE( pOrderedMember->isCarryingOutOrder() );
        REQUIRE( pOrderedMember->autonomousTarget() == nullptr );
        REQUIRE( agentTargetOf(pMember) == pNearGuard );
    }

    SECTION( "an agent without a Brain V3 and a member ignore each other's target") {
        PedInstance *pAgent = addAgentWithBrain(scenario, 12, 10, fs_knl::Mod::MOD_V2);
        REQUIRE( pAgent->reactsToThreats() );
        scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        PedInstance *pMember = addAgentWithBrain(scenario, 12, 12, fs_knl::Mod::MOD_V3);
        scenario.giveWeapon(pMember, fs_knl::Weapon::Pistol);
        PedInstance *pNearGuard = addUnarmedSturdyGuard(scenario, 13, 11);
        addUnarmedSturdyGuard(scenario, 15, 11);

        // With a Brain V2, the agent scans every 300 ms
        scenario.advance(340);

        REQUIRE( agentTargetOf(pAgent) == pNearGuard );
        REQUIRE( agentTargetOf(pMember) == pNearGuard );
    }
}
