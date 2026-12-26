/*
 *  Revolt - a remaster of the classic Bullfrog game "Syndicate".
 *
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
#include <catch2/catch_test_macros.hpp>

#include "fs-engine/appcontext.h"
#include "fs-engine/events/event.h"
#include "fs-kernel/model/objectivedesc.h"
#include "fs-kernel/model/mission.h"
#include "fs-kernel/model/squad.h"

#include "testcase.h"

class ObjectiveDescImpl : public fs_knl::ObjectiveDesc {
public:
    ObjectiveDescImpl() {
        handleStartCalled_ = false;
        objectiveEndedCalled_ = false;
    }

    bool handleStartCalled() { return handleStartCalled_; }
    bool objectiveEndedCalled() { return objectiveEndedCalled_; }
    void onObjectiveEndedEvent(fs_knl::ObjectiveEndedEvent *pEvt) { objectiveEndedCalled_ = true; }
protected:
    void handleStart() override {
        handleStartCalled_ = true;
    }

    void doEvaluate(fs_knl::Mission *pMission) override { endObjective(true); }

private:
    bool handleStartCalled_;
    bool objectiveEndedCalled_;
};

//! Objective that always fails when evaluated.
class FailingObjective : public fs_knl::ObjectiveDesc {
protected:
    void doEvaluate(fs_knl::Mission *) override { endObjective(false); }
};

//! Objective that stays active forever (never completes).
class PendingObjective : public fs_knl::ObjectiveDesc {
protected:
    void doEvaluate(fs_knl::Mission *) override {}
};

//! Completes on the given evaluation, and records whether handleStart() ran.
class DelayedObjective : public fs_knl::ObjectiveDesc {
public:
    explicit DelayedObjective(int succeedsOnEvaluation) : threshold_(succeedsOnEvaluation) {}
    bool startNotified = false;
protected:
    void handleStart() override { startNotified = true; }
    void doEvaluate(fs_knl::Mission *) override {
        if (++evaluations_ >= threshold_) {
            endObjective(true);
        }
    }
private:
    int threshold_;
    int evaluations_ = 0;
};

TEST_CASE( "ObjectiveDesc", "[kernel][objectivedesc]" ) {

    fs_eng::AppContext appCtx;
    fs_knl::PedInstance agent1(3, nullptr, fs_knl::PedInstance::kPedTypeAgent, true, 128);
    fs_knl::PedInstance agent2(4, nullptr, fs_knl::PedInstance::kPedTypeAgent, true, 128);
    fs_knl::PedInstance agent3(5, nullptr, fs_knl::PedInstance::kPedTypeAgent, true, 128);
    agent1.setHealth(10);
    agent2.setHealth(10);
    agent3.setHealth(10);
    LevelData::MapInfos infos;
    fs_knl::Mission mission;
    mission.getSquad()->setMember(0, &agent1);
    mission.getSquad()->setMember(1, &agent2);
    mission.getSquad()->setMember(2, &agent3);

    SECTION( "ObjectiveDesc basic") {
        ObjectiveDescImpl cut;

        SECTION( "Should not evaluate when not started") {
            REQUIRE( cut.status == fs_knl::kNotStarted);

            cut.evaluate(&mission);
            REQUIRE_FALSE( cut.isTerminated() );
        }

        SECTION( "Should evaluate when started") {
            EventManager::listen<fs_knl::ObjectiveEndedEvent>(&cut, &ObjectiveDescImpl::onObjectiveEndedEvent);

            cut.start();
            REQUIRE( cut.status == fs_knl::kStarted);
            REQUIRE( cut.handleStartCalled());

            cut.evaluate(&mission);
            REQUIRE( cut.isTerminated() );
            REQUIRE( cut.status == fs_knl::kCompleted );
            REQUIRE( cut.objectiveEndedCalled() );
        }

        SECTION( "Should not end in failed with forceEnd if not started") {
            cut.forceEnd();
            
            REQUIRE( cut.status == fs_knl::kNotStarted );
        }

        SECTION( "Should end in failed with forceEnd") {
            cut.start();
            cut.forceEnd();

            REQUIRE( cut.status == fs_knl::kFailed );
        }
        
        SECTION( "Should end in failed if all agents have died") {
            agent1.setHealth(0);
            agent2.setHealth(0);
            agent3.setHealth(0);

            cut.start();
            cut.evaluate(&mission);

            REQUIRE( cut.status == fs_knl::kFailed );
        }
    }

    SECTION( "Mission::checkObjectives evaluates every objective slot") {
        mission.addObjective(new ObjectiveDescImpl());
        mission.addObjective(new ObjectiveDescImpl());

        mission.checkObjectives();

        // Both objectives complete -> mission succeeds.
        REQUIRE( mission.completed() );
    }

    SECTION( "Mission::checkObjectives fails on a non-current objective") {
        // Objective 0 is the current one and succeeds; objective 1 (started
        // silently) fails. The original fails the mission on any failing slot.
        mission.addObjective(new ObjectiveDescImpl());
        mission.addObjective(new FailingObjective());

        mission.checkObjectives();

        REQUIRE( mission.failed() );
    }

    SECTION( "Mission::checkObjectives stays running while an objective is active") {
        mission.addObjective(new PendingObjective());
        mission.addObjective(new ObjectiveDescImpl());

        mission.checkObjectives();

        REQUIRE( mission.isRunning() );
    }

    SECTION( "A silently armed objective signals when it becomes current") {
        auto *first = new DelayedObjective(2);
        auto *second = new DelayedObjective(3);
        mission.addObjective(first);
        mission.addObjective(second);

        // First tick: objective 1 is armed silently, no HUD signal.
        mission.checkObjectives();
        REQUIRE_FALSE( second->startNotified );

        // Second tick: objective 0 completes, objective 1 is still not current.
        mission.checkObjectives();
        REQUIRE_FALSE( second->startNotified );

        // Third tick: objective 1 becomes current -> its start event fires.
        mission.checkObjectives();
        REQUIRE( second->startNotified );
        REQUIRE( mission.completed() );
    }

    SECTION( "Mission fails when the whole squad is dead, with no objective") {
        agent1.setHealth(0);
        agent2.setHealth(0);
        agent3.setHealth(0);

        mission.checkObjectives();

        REQUIRE( mission.failed() );
    }

    SECTION( "ObjTakeWeapon without a target stays active") {
        // Original type 0x05 (`func_108b8`) has no death check: a destroyed or
        // missing target just leaves the objective active.
        mission.addObjective(new fs_knl::ObjTakeWeapon(nullptr));

        mission.checkObjectives();

        REQUIRE( mission.isRunning() );
    }

    SECTION( "ObjProtect is a fail-only constraint") {
        // Original type 0x03 (`func_10889`) never completes the slot; the win
        // comes from the scripted mission-complete command. It only fails when
        // the protected ped dies.
        fs_knl::PedInstance target(7, nullptr, fs_knl::PedInstance::kPedTypeCivilian, false, 128);
        target.setHealth(10);
        auto *pObj = new fs_knl::ObjProtect(&target);
        mission.addObjective(pObj);

        mission.checkObjectives();
        REQUIRE( pObj->status == fs_knl::kStarted );
        REQUIRE( mission.isRunning() );

        target.setHealth(0);
        mission.checkObjectives();
        REQUIRE( mission.failed() );
    }

    SECTION( "ObjEvacuate") {
        fs_knl::PedInstance ped1(1, nullptr, fs_knl::PedInstance::kPedTypeCivilian, false, 128);
        fs_knl::PedInstance ped2(2, nullptr, fs_knl::PedInstance::kPedTypeCivilian, false, 128);
        std::vector<fs_knl::PedInstance *> pedsToEvacuate = {&ped1, &ped2};
        fs_knl::ObjEvacuate cut(5200, 6400, 128, pedsToEvacuate);

        ped1.setHealth(10);
        ped2.setHealth(10);
        // By default, all peds and agents are in the zone
        ped1.setPosition(20, 25, 1);
        ped2.setPosition(20, 25, 1);
        agent1.setPosition(20, 25, 1);
        agent2.setPosition(21, 24, 1);
        agent3.setPosition(20, 24, 1, 15, 110);

        SECTION( "Should fail due to ped to evacuate is dead") {
            // Ped1 is dead
            ped1.setHealth(0);
            cut.start();
            cut.evaluate(&mission);
            REQUIRE( cut.status == fs_knl::kFailed );
        }

        SECTION( "Should not be terminated due to ped not in zone") {
            // ped 2 is out of zone
            ped2.setPosition(30, 24, 1);
            cut.start();
            cut.evaluate(&mission);
            REQUIRE( cut.status == fs_knl::kStarted );
        }

        SECTION( "Should not be terminated due to agent not in zone") {
            // agent2 is out of the zone
            agent2.setPosition(31, 24, 1);
            cut.start();
            cut.evaluate(&mission);
            REQUIRE( cut.status == fs_knl::kStarted );
        }

        SECTION( "Should be completed") {
            cut.start();
            cut.evaluate(&mission);
            REQUIRE( cut.status == fs_knl::kCompleted );
        }
    }
}