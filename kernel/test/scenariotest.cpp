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
#include <catch2/catch_test_macros.hpp>

#include "fs-kernel/ia/behaviour.h"
#include "testcase.h"

namespace {

/*! Test-only behaviour component that records what it receives.*/
class SpyBehaviourComponent : public fs_knl::BehaviourComponent {
public:
    //! Total time the component has been executed
    uint32_t timeExecuted = 0;
    //! Number of hit events received
    int nbHits = 0;
    //! The shooter named by the last hit event
    fs_knl::ShootableMapObject *pLastShooter = nullptr;

    void execute(const fs_knl::Behaviour::BehaviourParam &param) override {
        timeExecuted += param.elapsed;
    }

    void handleBehaviourEvent(const fs_knl::Behaviour::BehaviourEvent &event) override {
        if (event.evtType == fs_knl::Behaviour::kBehvEvtHit) {
            nbHits++;
            pLastShooter = static_cast<fs_knl::ShootableMapObject *>(event.pCtxt);
        }
    }
};

}  // namespace

TEST_CASE( "Mission scenario", "[kernel][scenario]" ) {
    MissionScenario scenario;

    SECTION( "a hit event names the shooter") {
        fs_knl::PedInstance *pAgent = scenario.addPlayerAgent(5, 5);
        scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        fs_knl::PedInstance *pGuard = scenario.addPed(fs_knl::PedInstance::kPedTypeGuard, 10, 5);
        SpyBehaviourComponent *pSpy = new SpyBehaviourComponent();
        pGuard->behaviour().addComponent(pSpy);

        scenario.hit(pGuard, pAgent);

        REQUIRE( pSpy->nbHits == 1 );
        REQUIRE( pSpy->pLastShooter == pAgent );
    }

    SECTION( "a hit damages the target as a shot from the shooter's weapon") {
        fs_knl::PedInstance *pAgent = scenario.addPlayerAgent(5, 5);
        fs_knl::PedInstance *pProtectedAgent = scenario.addPlayerAgent(6, 5);
        pProtectedAgent->addMod(scenario.mod(fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_V3));
        fs_knl::PedInstance *pGuard = scenario.addPed(fs_knl::PedInstance::kPedTypeGuard, 10, 5);
        scenario.giveWeapon(pGuard, fs_knl::Weapon::Pistol);
        REQUIRE( pAgent->health() == 16 );

        // A pistol shot pushes the agent back
        scenario.hit(pAgent, pGuard);
        scenario.hit(pProtectedAgent, pGuard);
        scenario.advance(scenario.kTickDuration);
        REQUIRE( pAgent->isHitByBullet() );

        // then inflicts one point, which a Chest V3 may absorb entirely
        scenario.advance(2000);
        REQUIRE( pAgent->health() == 15 );
        REQUIRE( pProtectedAgent->health() >= 15 );
        REQUIRE( pProtectedAgent->health() <= 16 );
        REQUIRE( pAgent->isState(fs_knl::kPedActionStateStanding) );
    }

    SECTION( "a lethal hit kills the target, who drops its weapon") {
        fs_knl::PedInstance *pAgent = scenario.addPlayerAgent(5, 5);
        scenario.giveWeapon(pAgent, fs_knl::Weapon::Pistol);
        fs_knl::PedInstance *pGuard = scenario.addPed(fs_knl::PedInstance::kPedTypeGuard, 10, 5);
        scenario.giveWeapon(pGuard, fs_knl::Weapon::Uzi);
        pGuard->setStartHealth(1, true);

        scenario.hit(pGuard, pAgent);
        scenario.advance(2000);

        REQUIRE( pGuard->isDead() );
        REQUIRE( pGuard->numWeapons() == 0 );
        REQUIRE( scenario.mission().numWeaponsOnGround() == 1 );
    }

    SECTION( "advancing time runs the behaviour of every type of ped") {
        fs_knl::PedInstance *pAgent = scenario.addPlayerAgent(5, 5);
        std::vector<fs_knl::PedInstance *> peds {
            pAgent,
            scenario.addPed(fs_knl::PedInstance::kPedTypeAgent, 20, 20),
            scenario.addPed(fs_knl::PedInstance::kPedTypeGuard, 22, 20),
            scenario.addPed(fs_knl::PedInstance::kPedTypePolice, 24, 20),
            scenario.addPed(fs_knl::PedInstance::kPedTypeCivilian, 26, 20),
            scenario.addPed(fs_knl::PedInstance::kPedTypeCriminal, 28, 20),
            scenario.addPersuadedPed(fs_knl::PedInstance::kPedTypeGuard, 6, 5, pAgent)
        };
        REQUIRE( peds.back()->owner() == pAgent );

        std::vector<SpyBehaviourComponent *> spies;
        for (fs_knl::PedInstance *pPed : peds) {
            spies.push_back(new SpyBehaviourComponent());
            pPed->behaviour().addComponent(spies.back());
        }

        scenario.advance(1000);

        // advance() runs whole fixed steps, so it may advance slightly more
        // than the requested 1000 ms (up to one step).
        for (SpyBehaviourComponent *pSpy : spies) {
            REQUIRE( pSpy->timeExecuted >= 1000 );
            REQUIRE( pSpy->timeExecuted <= 1000 + MissionScenario::kTickDuration );
        }
    }
}
