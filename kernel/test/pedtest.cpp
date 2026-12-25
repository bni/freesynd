/*
 *  FreeSynd - a remake of the classic Bullfrog game "Syndicate".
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
#include <catch2/catch_approx.hpp>

#include "fs-kernel/model/ped.h"
#include "testcase.h"
#include "fs-engine/appcontext.h"

/*!
 * @brief Advances the IPA levels of a ped by the given duration.
 * Time is fed one millisecond at a time, like a sequence of very short frames.
 * @param ped The ped whose IPA levels are updated
 * @param durationMs The duration in milliseconds
 */
static void elapseIPATime(fs_knl::PedInstance &ped, uint32_t durationMs) {
    for (uint32_t i = 0; i < durationMs; ++i) {
        ped.updateAllIPA(1);
    }
}

/*!
 * @brief Sets an IPA level of the ped to intensity -1 (amount 0, dependency 100).
 * Dependency 100 cannot be loaded from the 0-255 data range, so the amount
 * is held at 100 until the dependency creeps up to it.
 * @param ped The ped whose IPA level is set
 * @param ipaType The IPA level to set
 */
static void setLowestIPA(fs_knl::PedInstance &ped, IPAStim::IPAType ipaType) {
    const IPAStim &level = ipaType == IPAStim::Adrenaline ? ped.adrenaline()
        : (ipaType == IPAStim::Perception ? ped.perception() : ped.intelligence());
    ped.initAllLevelsForIPAType(ipaType, 255, 255, 255);
    for (int i = 0; i < 200 && level.dependency() < 100; ++i) {
        ped.setIPAAmount(ipaType, 100);
        elapseIPATime(ped, 100);
    }
    REQUIRE( level.dependency() == 100 );
    ped.setIPAAmount(ipaType, 0);
}

/*!
 * @brief Sets the ped's Adrenaline intensity to -1 (amount 0, dependency 100).
 * @param ped The ped whose Adrenaline is set
 */
static void setLowestAdrenaline(fs_knl::PedInstance &ped) {
    setLowestIPA(ped, IPAStim::Adrenaline);
}

/*!
 * @brief Sets the ped's Adrenaline intensity to +1 (amount 100, dependency 0).
 * @param ped The ped whose Adrenaline is set
 */
static void setHighestAdrenaline(fs_knl::PedInstance &ped) {
    ped.initAllLevelsForIPAType(IPAStim::Adrenaline, 0, 0, 0);
    ped.setIPAAmount(IPAStim::Adrenaline, 100);
}

/*!
 * @brief Returns the accuracy modifier of a ped.
 * With a weapon accuracy of 1, getAccuracy() gives 1 - modifier.
 * @param ped The ped whose accuracy is read
 * @return The accuracy modifier, larger is more precise
 */
static double accuracyModifier(fs_knl::PedInstance &ped) {
    double acc = 1.0;
    ped.getAccuracy(acc);
    return 1.0 - acc;
}

TEST_CASE( "Ped", "[kernel][ped]" ) {
    fs_eng::AppContext appCtx;
    ConfigFile config;
    initWeaponConfigFile(config);

    fs_knl::PedInstance cut(1, nullptr, fs_knl::PedInstance::kPedTypeAgent, true, 50);
    cut.setStartHealth(10, true);

    fs_knl::PedInstance civilian(2, nullptr, fs_knl::PedInstance::kPedTypeCivilian, false, 50);
    cut.setStartHealth(10, true);

    SECTION( "State management") {
        cut.goToState(fs_knl::kPedActionStateWalking);
        REQUIRE( cut.isState(fs_knl::kPedActionStateWalking) );
    }

    SECTION( "Firing state combines with current standing/walking state") {
        cut.goToState(fs_knl::kPedActionStateWalking);
        cut.goToState(fs_knl::kPedActionStateFiring);
        REQUIRE( cut.isState(fs_knl::kPedActionStateWalkingFiring) );

        // Stopping while firing keeps firing active
        cut.leaveState(fs_knl::kPedActionStateWalking);
        REQUIRE( cut.isState(fs_knl::kPedActionStateStandingFiring) );

        cut.leaveState(fs_knl::kPedActionStateFiring);
        REQUIRE( cut.isState(fs_knl::kPedActionStateStanding) );
    }

    SECTION("IPA levels") {
        // A new ped starts with amount and dependency at 50 (neutral), but
        // effect at 0; in game, levels are always loaded from mission data.
        // Levels given to initAllLevelsForIPAType use the 0-255 range of the
        // original data files: 0 -> 0, 128 -> 50, 192 -> 75.

        // Weapon used to check the time between shots
        fs_knl::Weapon pistolClass(fs_knl::Weapon::Pistol, config);
        fs_knl::WeaponInstance pistol(&pistolClass, 0, nullptr);
        const int reloadTime = pistolClass.reloadTime();

        SECTION ("IPA intensity depends on the gap between amount and dependency") {
            // Amount equals dependency: neutral intensity
            REQUIRE( cut.adrenaline().intensity() == Catch::Approx(0.0) );

            // Full amount with a neutral dependency gives only +0.5
            cut.setIPAAmount(IPAStim::Adrenaline, 100);
            REQUIRE( cut.adrenaline().intensity() == Catch::Approx(0.5) );

            // +1 needs the dependency to be at its lowest
            cut.initAllLevelsForIPAType(IPAStim::Adrenaline, 0, 0, 0);
            cut.setIPAAmount(IPAStim::Adrenaline, 100);
            REQUIRE( cut.adrenaline().intensity() == Catch::Approx(1.0) );

            // An amount below dependency gives a negative intensity
            cut.initAllLevelsForIPAType(IPAStim::Adrenaline, 128, 128, 128);
            cut.setIPAAmount(IPAStim::Adrenaline, 0);
            REQUIRE( cut.adrenaline().intensity() == Catch::Approx(-0.5) );

            // Equal amount and dependency away from neutral is still 0
            cut.initAllLevelsForIPAType(IPAStim::Adrenaline, 192, 192, 192);
            REQUIRE( cut.adrenaline().intensity() == Catch::Approx(0.0) );

            // The same computation applies to all three IPA levels
            cut.setIPAAmount(IPAStim::Perception, 100);
            cut.setIPAAmount(IPAStim::Intelligence, 0);
            REQUIRE( cut.perception().intensity() == Catch::Approx(0.5) );
            REQUIRE( cut.intelligence().intensity() == Catch::Approx(-0.5) );
        }

        SECTION ("Lowest Adrenaline gives an intensity of -1") {
            setLowestAdrenaline(cut);
            REQUIRE( cut.adrenaline().intensity() == Catch::Approx(-1.0) );
        }

        SECTION ("Effect catches up with amount, then amount drifts toward dependency") {
            cut.initAllLevelsForIPAType(IPAStim::Adrenaline, 128, 128, 128);
            cut.setIPAAmount(IPAStim::Adrenaline, 60);

            // The effect timer fires once more than 1 s has elapsed
            elapseIPATime(cut, 1000);
            REQUIRE( cut.adrenaline().effect() == 50 );
            elapseIPATime(cut, 1);
            REQUIRE( cut.adrenaline().effect() == 51 );
            REQUIRE( cut.adrenaline().amount() == 60 );

            // After 10 effect ticks, effect has reached the amount.
            // Meanwhile dependency has moved twice (at 4.5 s and 9 s)
            elapseIPATime(cut, 9 * 1001);
            REQUIRE( cut.adrenaline().effect() == 60 );
            REQUIRE( cut.adrenaline().amount() == 60 );
            REQUIRE( cut.adrenaline().dependency() == 52 );

            // Then amount goes down toward dependency, effect stuck to it
            elapseIPATime(cut, 1001);
            REQUIRE( cut.adrenaline().amount() == 59 );
            REQUIRE( cut.adrenaline().effect() == 59 );
            elapseIPATime(cut, 1001);
            REQUIRE( cut.adrenaline().amount() == 58 );
            REQUIRE( cut.adrenaline().effect() == 58 );
            REQUIRE( cut.adrenaline().dependency() == 52 );
        }

        SECTION ("Dependency moves toward amount every 4.5 s") {
            cut.setIPAAmount(IPAStim::Adrenaline, 100);

            elapseIPATime(cut, 4500);
            REQUIRE( cut.adrenaline().dependency() == 50 );
            elapseIPATime(cut, 1);
            REQUIRE( cut.adrenaline().dependency() == 51 );
            elapseIPATime(cut, 4501);
            REQUIRE( cut.adrenaline().dependency() == 52 );
        }

        SECTION ("Amount and dependency drift together back to neutral once equal") {
            // Below neutral (Adrenaline): both go up
            cut.initAllLevelsForIPAType(IPAStim::Adrenaline, 0, 0, 0);
            // Above neutral (Perception): both go down
            cut.initAllLevelsForIPAType(IPAStim::Perception, 192, 192, 192);
            REQUIRE( cut.perception().amount() == 75 );

            elapseIPATime(cut, 4501);
            REQUIRE( cut.adrenaline().amount() == 1 );
            REQUIRE( cut.adrenaline().dependency() == 1 );
            REQUIRE( cut.perception().amount() == 74 );
            REQUIRE( cut.perception().dependency() == 74 );

            elapseIPATime(cut, 4501);
            REQUIRE( cut.adrenaline().amount() == 2 );
            REQUIRE( cut.adrenaline().dependency() == 2 );
            REQUIRE( cut.perception().amount() == 73 );
            REQUIRE( cut.perception().dependency() == 73 );
        }

        SECTION ("Neutral Adrenaline keeps the Legs speed baseline") {
            // IPA effects apply only to peds in the agent group
            fs_knl::Mod legV1("LegV1", fs_knl::Mod::MOD_LEGS, fs_knl::Mod::MOD_V1, 0, "", 0);
            fs_knl::Mod legV2("LegV2", fs_knl::Mod::MOD_LEGS, fs_knl::Mod::MOD_V2, 0, "", 0);
            fs_knl::Mod legV3("LegV3", fs_knl::Mod::MOD_LEGS, fs_knl::Mod::MOD_V3, 0, "", 0);

            cut.setSpeedToMax();
            REQUIRE( cut.speed() == 50 );

            cut.addMod(&legV1);
            cut.setSpeedToMax();
            REQUIRE( cut.speed() == 62 );

            cut.addMod(&legV2);
            cut.setSpeedToMax();
            REQUIRE( cut.speed() == 75 );

            cut.addMod(&legV3);
            cut.setSpeedToMax();
            REQUIRE( cut.speed() == 87 );
        }

        SECTION ("Full Adrenaline brings any agent to the common speed ceiling") {
            setHighestAdrenaline(cut);

            // Ceiling is x2 the agent base max speed
            cut.setSpeedToMax();
            REQUIRE( cut.speed() == 100 );

            fs_knl::Mod legV3("LegV3", fs_knl::Mod::MOD_LEGS, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&legV3);
            cut.setSpeedToMax();
            REQUIRE( cut.speed() == 100 );
        }

        SECTION ("The same Adrenaline boost brings less speed to a Legs V3 agent") {
            // Intensity +0.5
            cut.setIPAAmount(IPAStim::Adrenaline, 100);

            // Unmodded: 50 + 0.5 x (100 - 50)
            cut.setSpeedToMax();
            REQUIRE( cut.speed() == 75 );

            // Legs V3: baseline 87 (50 x 1.75 truncated), 87 + 0.5 x (100 - 87)
            fs_knl::Mod legV3("LegV3", fs_knl::Mod::MOD_LEGS, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&legV3);
            cut.setSpeedToMax();
            REQUIRE( cut.speed() == 93 );
        }

        SECTION ("Lowest Adrenaline halves the Legs speed baseline") {
            setLowestAdrenaline(cut);

            cut.setSpeedToMax();
            REQUIRE( cut.speed() == 25 );

            fs_knl::Mod legV3("LegV3", fs_knl::Mod::MOD_LEGS, fs_knl::Mod::MOD_V3, 0, "", 0);
            // Legs V3: half of the baseline 87
            cut.addMod(&legV3);
            cut.setSpeedToMax();
            REQUIRE( cut.speed() == 43 );
        }

        SECTION ("Load penalty applies after Adrenaline") {
            setHighestAdrenaline(cut);

            fs_knl::Weapon shieldClass(fs_knl::Weapon::EnergyShield, config);
            fs_knl::Weapon gaussClass(fs_knl::Weapon::GaussGun, config);
            fs_knl::WeaponInstance energyShield(&shieldClass, 0, nullptr);
            fs_knl::WeaponInstance gauss(&gaussClass, 1, nullptr);

            // Overloaded: the boosted speed is halved
            cut.addWeapon(&energyShield);
            cut.setSpeedToMax();
            REQUIRE( cut.speed() == 50 );

            // Heavily overloaded: fixed speed whatever the Adrenaline
            cut.addWeapon(&gauss);
            cut.setSpeedToMax();
            REQUIRE( cut.speed() == fs_knl::PedInstance::kAgentMaxSpeedWithOverweight );
        }

        SECTION ("Load penalty also applies to a calmed agent") {
            setLowestAdrenaline(cut);

            fs_knl::Weapon shieldClass(fs_knl::Weapon::EnergyShield, config);
            fs_knl::WeaponInstance energyShield(&shieldClass, 0, nullptr);

            // Overloaded: the calmed speed is halved again
            cut.addWeapon(&energyShield);
            cut.setSpeedToMax();
            REQUIRE( cut.speed() == 12 );
        }

        SECTION ("Adrenaline does not change the speed of a non-agent ped") {
            civilian.setIPAAmount(IPAStim::Adrenaline, 100);
            civilian.setSpeedToMax();
            REQUIRE( civilian.speed() == 50 );
        }

        SECTION ("Neutral Perception keeps the Eyes accuracy baseline") {
            fs_knl::Mod eyesV1("EyesV1", fs_knl::Mod::MOD_EYES, fs_knl::Mod::MOD_V1, 0, "", 0);
            fs_knl::Mod eyesV2("EyesV2", fs_knl::Mod::MOD_EYES, fs_knl::Mod::MOD_V2, 0, "", 0);
            fs_knl::Mod eyesV3("EyesV3", fs_knl::Mod::MOD_EYES, fs_knl::Mod::MOD_V3, 0, "", 0);

            REQUIRE( accuracyModifier(cut) == Catch::Approx(0.5) );

            cut.addMod(&eyesV1);
            REQUIRE( accuracyModifier(cut) == Catch::Approx(0.6) );

            cut.addMod(&eyesV2);
            REQUIRE( accuracyModifier(cut) == Catch::Approx(0.7) );

            cut.addMod(&eyesV3);
            REQUIRE( accuracyModifier(cut) == Catch::Approx(0.8) );
        }

        SECTION ("Full Perception brings any agent to the common accuracy ceiling") {
            cut.initAllLevelsForIPAType(IPAStim::Perception, 0, 0, 0);
            cut.setIPAAmount(IPAStim::Perception, 100);

            REQUIRE( accuracyModifier(cut) == Catch::Approx(0.9) );

            fs_knl::Mod eyesV3("EyesV3", fs_knl::Mod::MOD_EYES, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&eyesV3);
            REQUIRE( accuracyModifier(cut) == Catch::Approx(0.9) );
        }

        SECTION ("The same Perception boost brings less accuracy to an Eyes V3 agent") {
            // Intensity +0.5
            cut.setIPAAmount(IPAStim::Perception, 100);

            // Unmodded: 0.5 + 0.5 x (0.9 - 0.5)
            REQUIRE( accuracyModifier(cut) == Catch::Approx(0.7) );

            // Eyes V3: 0.8 + 0.5 x (0.9 - 0.8)
            fs_knl::Mod eyesV3("EyesV3", fs_knl::Mod::MOD_EYES, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&eyesV3);
            REQUIRE( accuracyModifier(cut) == Catch::Approx(0.85) );
        }

        SECTION ("Lowest Perception halves the Eyes accuracy baseline") {
            setLowestIPA(cut, IPAStim::Perception);

            REQUIRE( accuracyModifier(cut) == Catch::Approx(0.25) );

            fs_knl::Mod eyesV3("EyesV3", fs_knl::Mod::MOD_EYES, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&eyesV3);
            REQUIRE( accuracyModifier(cut) == Catch::Approx(0.4) );
        }

        SECTION ("Adrenaline and Arms do not change accuracy") {
            fs_knl::Mod eyesV2("EyesV2", fs_knl::Mod::MOD_EYES, fs_knl::Mod::MOD_V2, 0, "", 0);
            fs_knl::Mod armsV3("ArmsV3", fs_knl::Mod::MOD_ARMS, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&eyesV2);

            setHighestAdrenaline(cut);
            REQUIRE( accuracyModifier(cut) == Catch::Approx(0.7) );

            setLowestAdrenaline(cut);
            REQUIRE( accuracyModifier(cut) == Catch::Approx(0.7) );

            cut.addMod(&armsV3);
            REQUIRE( accuracyModifier(cut) == Catch::Approx(0.7) );
        }

        SECTION ("Weapon accuracy still scales the shot randomization") {
            // Modifier 0.5: 0.7 x (1 - 0.5) + (1 - 0.7)
            double base_acc = 0.7;
            cut.getAccuracy(base_acc);
            REQUIRE( base_acc == Catch::Approx(0.65) );
        }

        SECTION ("Non-agent peds keep their base accuracy whatever the Perception") {

            // Civilian base accuracy is 0.2
            civilian.initAllLevelsForIPAType(IPAStim::Perception, 0, 0, 0);
            civilian.setIPAAmount(IPAStim::Perception, 100);
            REQUIRE( accuracyModifier(civilian) == Catch::Approx(0.2) );
        }

        SECTION ("Neutral Perception keeps the Eyes perception range baseline") {
            fs_knl::Mod eyesV1("EyesV1", fs_knl::Mod::MOD_EYES, fs_knl::Mod::MOD_V1, 0, "", 0);
            fs_knl::Mod eyesV2("EyesV2", fs_knl::Mod::MOD_EYES, fs_knl::Mod::MOD_V2, 0, "", 0);
            fs_knl::Mod eyesV3("EyesV3", fs_knl::Mod::MOD_EYES, fs_knl::Mod::MOD_V3, 0, "", 0);

            REQUIRE( cut.getPerceptionRange() == 1280 );

            cut.addMod(&eyesV1);
            REQUIRE( cut.getPerceptionRange() == 1536 );

            cut.addMod(&eyesV2);
            REQUIRE( cut.getPerceptionRange() == 1792 );

            cut.addMod(&eyesV3);
            REQUIRE( cut.getPerceptionRange() == 2048 );
        }

        SECTION ("Full Perception brings any agent to the common perception range ceiling") {
            cut.initAllLevelsForIPAType(IPAStim::Perception, 0, 0, 0);
            cut.setIPAAmount(IPAStim::Perception, 100);

            REQUIRE( cut.getPerceptionRange() == 2560 );

            fs_knl::Mod eyesV3("EyesV3", fs_knl::Mod::MOD_EYES, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&eyesV3);
            REQUIRE( cut.getPerceptionRange() == 2560 );
        }

        SECTION ("The same Perception boost brings less perception range to an Eyes V3 agent") {
            // Intensity +0.5
            cut.setIPAAmount(IPAStim::Perception, 100);

            // Unmodded: 1280 + 0.5 x (2560 - 1280)
            REQUIRE( cut.getPerceptionRange() == 1920 );

            // Eyes V3: 2048 + 0.5 x (2560 - 2048)
            fs_knl::Mod eyesV3("EyesV3", fs_knl::Mod::MOD_EYES, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&eyesV3);
            REQUIRE( cut.getPerceptionRange() == 2304 );
        }

        SECTION ("Lowest Perception halves the Eyes perception range baseline") {
            setLowestIPA(cut, IPAStim::Perception);

            REQUIRE( cut.getPerceptionRange() == 640 );

            fs_knl::Mod eyesV3("EyesV3", fs_knl::Mod::MOD_EYES, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&eyesV3);
            REQUIRE( cut.getPerceptionRange() == 1024 );
        }

        SECTION ("Neutral Intelligence keeps the Brain number of threats tracked") {
            fs_knl::Mod brainV1("BrainV1", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V1, 0, "", 0);
            fs_knl::Mod brainV2("BrainV2", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V2, 0, "", 0);
            fs_knl::Mod brainV3("BrainV3", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V3, 0, "", 0);

            REQUIRE( cut.getNumberOfThreatsTracked() == 1 );

            cut.addMod(&brainV1);
            REQUIRE( cut.getNumberOfThreatsTracked() == 2 );

            cut.addMod(&brainV2);
            REQUIRE( cut.getNumberOfThreatsTracked() == 3 );

            cut.addMod(&brainV3);
            REQUIRE( cut.getNumberOfThreatsTracked() == 4 );
        }

        SECTION ("Full Intelligence brings any agent to the common number of threats tracked") {
            cut.initAllLevelsForIPAType(IPAStim::Intelligence, 0, 0, 0);
            cut.setIPAAmount(IPAStim::Intelligence, 100);

            REQUIRE( cut.getNumberOfThreatsTracked() == 6 );

            fs_knl::Mod brainV1("BrainV1", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V1, 0, "", 0);
            cut.addMod(&brainV1);
            REQUIRE( cut.getNumberOfThreatsTracked() == 6 );

            fs_knl::Mod brainV2("BrainV2", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V2, 0, "", 0);
            cut.addMod(&brainV2);
            REQUIRE( cut.getNumberOfThreatsTracked() == 6 );

            fs_knl::Mod brainV3("BrainV3", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&brainV3);
            REQUIRE( cut.getNumberOfThreatsTracked() == 6 );
        }

        SECTION ("The same Intelligence boost adds fewer threats tracked to a Brain V3 agent") {
            // Intensity +0.5
            cut.setIPAAmount(IPAStim::Intelligence, 100);

            // Unmodded: 1 + 0.5 x (6 - 1) = 3.5, rounded down
            REQUIRE( cut.getNumberOfThreatsTracked() == 3 );

            // Brain V3: 4 + 0.5 x (6 - 4)
            fs_knl::Mod brainV3("BrainV3", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&brainV3);
            REQUIRE( cut.getNumberOfThreatsTracked() == 5 );
        }

        SECTION ("Lowest Intelligence halves the threats tracked, rounded down but never below 1") {
            fs_knl::Mod brainV1("BrainV1", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V1, 0, "", 0);
            fs_knl::Mod brainV2("BrainV2", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V2, 0, "", 0);
            fs_knl::Mod brainV3("BrainV3", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V3, 0, "", 0);
            setLowestIPA(cut, IPAStim::Intelligence);

            // Half of 1 is 0.5, kept at 1
            REQUIRE( cut.getNumberOfThreatsTracked() == 1 );

            cut.addMod(&brainV1);
            REQUIRE( cut.getNumberOfThreatsTracked() == 1 );

            // Half of 3 is 1.5, rounded down
            cut.addMod(&brainV2);
            REQUIRE( cut.getNumberOfThreatsTracked() == 1 );

            cut.addMod(&brainV3);
            REQUIRE( cut.getNumberOfThreatsTracked() == 2 );
        }

        SECTION ("Eyes and Perception do not change the number of threats tracked") {
            fs_knl::Mod eyesV3("EyesV3", fs_knl::Mod::MOD_EYES, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&eyesV3);
            REQUIRE( cut.getNumberOfThreatsTracked() == 1 );

            cut.initAllLevelsForIPAType(IPAStim::Perception, 0, 0, 0);
            cut.setIPAAmount(IPAStim::Perception, 100);
            REQUIRE( cut.getNumberOfThreatsTracked() == 1 );

            // Under the lowest Perception, only the Brain baseline counts
            setLowestIPA(cut, IPAStim::Perception);
            fs_knl::Mod brainV2("BrainV2", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V2, 0, "", 0);
            cut.addMod(&brainV2);
            REQUIRE( cut.getNumberOfThreatsTracked() == 3 );
        }

        SECTION ("Guards track a fixed number of threats whatever their Intelligence") {
            fs_knl::PedInstance guard(3, nullptr, fs_knl::PedInstance::kPedTypeGuard, false, 50);
            REQUIRE( guard.getNumberOfThreatsTracked() == 2 );

            guard.initAllLevelsForIPAType(IPAStim::Intelligence, 0, 0, 0);
            guard.setIPAAmount(IPAStim::Intelligence, 100);
            REQUIRE( guard.getNumberOfThreatsTracked() == 2 );

            setLowestIPA(guard, IPAStim::Intelligence);
            REQUIRE( guard.getNumberOfThreatsTracked() == 2 );
        }

        SECTION ("Neutral Intelligence keeps the Brain autonomy tier") {
            fs_knl::Mod brainV1("BrainV1", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V1, 0, "", 0);
            fs_knl::Mod brainV2("BrainV2", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V2, 0, "", 0);
            fs_knl::Mod brainV3("BrainV3", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V3, 0, "", 0);

            REQUIRE( cut.getAutonomyTier() == 0 );

            cut.addMod(&brainV1);
            REQUIRE( cut.getAutonomyTier() == 1 );

            cut.addMod(&brainV2);
            REQUIRE( cut.getAutonomyTier() == 2 );

            // Baseline 2.5, rounded down
            cut.addMod(&brainV3);
            REQUIRE( cut.getAutonomyTier() == 2 );
        }

        SECTION ("Full Intelligence brings any agent to tier 3, never beyond") {
            fs_knl::Mod brainV1("BrainV1", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V1, 0, "", 0);
            fs_knl::Mod brainV2("BrainV2", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V2, 0, "", 0);
            fs_knl::Mod brainV3("BrainV3", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.initAllLevelsForIPAType(IPAStim::Intelligence, 0, 0, 0);
            cut.setIPAAmount(IPAStim::Intelligence, 100);

            // The computation reaches 4, capped at 3
            REQUIRE( cut.getAutonomyTier() == 3 );

            cut.addMod(&brainV1);
            REQUIRE( cut.getAutonomyTier() == 3 );

            cut.addMod(&brainV2);
            REQUIRE( cut.getAutonomyTier() == 3 );

            cut.addMod(&brainV3);
            REQUIRE( cut.getAutonomyTier() == 3 );
        }

        SECTION ("A Brain V1 agent reaches tier 2 at intensity 0.34 and tier 3 at 0.67") {
            fs_knl::Mod brainV1("BrainV1", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V1, 0, "", 0);
            cut.addMod(&brainV1);
            cut.initAllLevelsForIPAType(IPAStim::Intelligence, 0, 0, 0);

            // Intensity +0.33: 1 + 0.33 x 3 = 1.99, rounded down
            cut.setIPAAmount(IPAStim::Intelligence, 33);
            REQUIRE( cut.getAutonomyTier() == 1 );

            // Intensity +0.34: 1 + 0.34 x 3 = 2.02, rounded down
            cut.setIPAAmount(IPAStim::Intelligence, 34);
            REQUIRE( cut.getAutonomyTier() == 2 );

            // Intensity +0.66: 1 + 0.66 x 3 = 2.98, rounded down
            cut.setIPAAmount(IPAStim::Intelligence, 66);
            REQUIRE( cut.getAutonomyTier() == 2 );

            // Intensity +0.67: 1 + 0.67 x 3 = 3.01, rounded down
            cut.setIPAAmount(IPAStim::Intelligence, 67);
            REQUIRE( cut.getAutonomyTier() == 3 );
        }

        SECTION ("A Brain V2 agent reaches tier 3 at intensity 0.50") {
            fs_knl::Mod brainV2("BrainV2", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V2, 0, "", 0);
            cut.addMod(&brainV2);
            cut.initAllLevelsForIPAType(IPAStim::Intelligence, 0, 0, 0);

            // Intensity +0.49: 2 + 0.49 x 2 = 2.98, rounded down
            cut.setIPAAmount(IPAStim::Intelligence, 49);
            REQUIRE( cut.getAutonomyTier() == 2 );

            // Intensity +0.50: 2 + 0.50 x 2 = 3
            cut.setIPAAmount(IPAStim::Intelligence, 50);
            REQUIRE( cut.getAutonomyTier() == 3 );
        }

        SECTION ("A Brain V3 agent reaches tier 3 at intensity 0.34") {
            fs_knl::Mod brainV3("BrainV3", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&brainV3);
            cut.initAllLevelsForIPAType(IPAStim::Intelligence, 0, 0, 0);

            // Intensity +0.33: 2.5 + 0.33 x 1.5 = 2.995, rounded down
            cut.setIPAAmount(IPAStim::Intelligence, 33);
            REQUIRE( cut.getAutonomyTier() == 2 );

            // Intensity +0.34: 2.5 + 0.34 x 1.5 = 3.01, rounded down
            cut.setIPAAmount(IPAStim::Intelligence, 34);
            REQUIRE( cut.getAutonomyTier() == 3 );
        }

        SECTION ("An agent without a Brain reaches tier 2 at intensity 0.50 and tier 3 at 0.75") {
            cut.initAllLevelsForIPAType(IPAStim::Intelligence, 0, 0, 0);

            // Intensity +0.49: 0 + 0.49 x 4 = 1.96, rounded down
            cut.setIPAAmount(IPAStim::Intelligence, 49);
            REQUIRE( cut.getAutonomyTier() == 1 );

            // Intensity +0.50: 0 + 0.50 x 4 = 2
            cut.setIPAAmount(IPAStim::Intelligence, 50);
            REQUIRE( cut.getAutonomyTier() == 2 );

            // Intensity +0.74: 0 + 0.74 x 4 = 2.96, rounded down
            cut.setIPAAmount(IPAStim::Intelligence, 74);
            REQUIRE( cut.getAutonomyTier() == 2 );

            // Intensity +0.75: 0 + 0.75 x 4 = 3
            cut.setIPAAmount(IPAStim::Intelligence, 75);
            REQUIRE( cut.getAutonomyTier() == 3 );
        }

        SECTION ("Lowest Intelligence halves the Brain autonomy tier, rounded down") {
            fs_knl::Mod brainV1("BrainV1", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V1, 0, "", 0);
            fs_knl::Mod brainV2("BrainV2", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V2, 0, "", 0);
            fs_knl::Mod brainV3("BrainV3", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V3, 0, "", 0);
            setLowestIPA(cut, IPAStim::Intelligence);

            REQUIRE( cut.getAutonomyTier() == 0 );

            // Half of 1 is 0.5, rounded down
            cut.addMod(&brainV1);
            REQUIRE( cut.getAutonomyTier() == 0 );

            // A Brain V2 or V3 never drops below tier 1
            cut.addMod(&brainV2);
            REQUIRE( cut.getAutonomyTier() == 1 );

            // Half of 2.5 is 1.25, rounded down
            cut.addMod(&brainV3);
            REQUIRE( cut.getAutonomyTier() == 1 );
        }

        SECTION ("Detection range is the larger of the perception range and the shooting weapon range") {
            // Pistol range is 1280, Uzi range is 1792
            fs_knl::Weapon uziClass(fs_knl::Weapon::Uzi, config);
            fs_knl::WeaponInstance uzi(&uziClass, 1, nullptr);
            cut.addWeapon(&pistol);
            cut.addWeapon(&uzi);

            // No weapon in hand: unmodded perception range
            REQUIRE( cut.getDetectionRange() == 1280 );

            // A weapon with a longer range extends the detection range
            cut.selectWeapon(&uzi);
            REQUIRE( cut.getDetectionRange() == 1792 );

            // A weapon with a range no longer than the perception range changes nothing
            fs_knl::Mod eyesV3("EyesV3", fs_knl::Mod::MOD_EYES, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&eyesV3);
            REQUIRE( cut.getDetectionRange() == 2048 );

            cut.selectWeapon(&pistol);
            REQUIRE( cut.getDetectionRange() == 2048 );
        }

        SECTION ("A weapon that cannot shoot does not extend the detection range") {
            // Scanner range is 4096
            fs_knl::Weapon scannerClass(fs_knl::Weapon::Scanner, config);
            fs_knl::WeaponInstance scanner(&scannerClass, 0, nullptr);
            cut.addWeapon(&scanner);
            cut.selectWeapon(&scanner);

            REQUIRE( cut.getDetectionRange() == 1280 );
        }

        SECTION ("Enemy agent Eyes and Perception from mission data change its perception") {
            fs_knl::PedInstance enemy(3, nullptr, fs_knl::PedInstance::kPedTypeAgent, false, 50);
            fs_knl::Mod eyesV3("EyesV3", fs_knl::Mod::MOD_EYES, fs_knl::Mod::MOD_V3, 0, "", 0);
            enemy.addMod(&eyesV3);

            // Amount 75 / dependency 0 gives intensity +0.75
            enemy.initAllLevelsForIPAType(IPAStim::Perception, 192, 0, 192);

            // 2048 + 0.75 x (2560 - 2048)
            REQUIRE( enemy.getPerceptionRange() == 2432 );
        }

        SECTION ("Enemy agent Brain and Intelligence from mission data change its threats tracked") {
            fs_knl::PedInstance enemy(3, nullptr, fs_knl::PedInstance::kPedTypeAgent, false, 50);
            fs_knl::Mod brainV3("BrainV3", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V3, 0, "", 0);
            enemy.addMod(&brainV3);

            // Amount 75 / dependency 0 gives intensity +0.75
            enemy.initAllLevelsForIPAType(IPAStim::Intelligence, 192, 0, 192);

            // 4 + 0.75 x (6 - 4) = 5.5, rounded down
            REQUIRE( enemy.getNumberOfThreatsTracked() == 5 );
        }

        SECTION ("A guard's shooting weapon extends its fixed perception range") {
            fs_knl::Weapon uziClass(fs_knl::Weapon::Uzi, config);
            fs_knl::WeaponInstance uzi(&uziClass, 0, nullptr);
            fs_knl::PedInstance guard(3, nullptr, fs_knl::PedInstance::kPedTypeGuard, false, 50);

            REQUIRE( guard.getDetectionRange() == 1500 );

            guard.addWeapon(&uzi);
            guard.selectWeapon(&uzi);
            REQUIRE( guard.getDetectionRange() == 1792 );
        }

        SECTION ("Guards have a fixed perception range whatever their Perception") {
            fs_knl::PedInstance guard(3, nullptr, fs_knl::PedInstance::kPedTypeGuard, false, 50);
            REQUIRE( guard.getPerceptionRange() == 1500 );

            guard.initAllLevelsForIPAType(IPAStim::Perception, 0, 0, 0);
            guard.setIPAAmount(IPAStim::Perception, 100);
            REQUIRE( guard.getPerceptionRange() == 1500 );

            setLowestIPA(guard, IPAStim::Perception);
            REQUIRE( guard.getPerceptionRange() == 1500 );
        }

        SECTION ("Neutral Adrenaline keeps the Arms delay between shots, plus reload time") {
            fs_knl::Mod armsV1("ArmsV1", fs_knl::Mod::MOD_ARMS, fs_knl::Mod::MOD_V1, 0, "", 0);
            fs_knl::Mod armsV2("ArmsV2", fs_knl::Mod::MOD_ARMS, fs_knl::Mod::MOD_V2, 0, "", 0);
            fs_knl::Mod armsV3("ArmsV3", fs_knl::Mod::MOD_ARMS, fs_knl::Mod::MOD_V3, 0, "", 0);

            REQUIRE( cut.getTimeBetweenShoots(&pistol) == 200 + reloadTime );

            cut.addMod(&armsV1);
            REQUIRE( cut.getTimeBetweenShoots(&pistol) == 175 + reloadTime );

            cut.addMod(&armsV2);
            REQUIRE( cut.getTimeBetweenShoots(&pistol) == 150 + reloadTime );

            cut.addMod(&armsV3);
            REQUIRE( cut.getTimeBetweenShoots(&pistol) == 125 + reloadTime );
        }

        SECTION ("Full Adrenaline brings any agent to the common delay ceiling") {
            setHighestAdrenaline(cut);

            REQUIRE( cut.getTimeBetweenShoots(&pistol) == 100 + reloadTime );

            fs_knl::Mod armsV3("ArmsV3", fs_knl::Mod::MOD_ARMS, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&armsV3);
            REQUIRE( cut.getTimeBetweenShoots(&pistol) == 100 + reloadTime );
        }

        SECTION ("The same Adrenaline boost shortens the delay less for an Arms V3 agent") {
            // Intensity +0.5
            cut.setIPAAmount(IPAStim::Adrenaline, 100);

            // Unmodded: 200 + 0.5 x (100 - 200)
            REQUIRE( cut.getTimeBetweenShoots(&pistol) == 150 + reloadTime );

            // Arms V3: 125 + 0.5 x (100 - 125), rounded
            fs_knl::Mod armsV3("ArmsV3", fs_knl::Mod::MOD_ARMS, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&armsV3);
            REQUIRE( cut.getTimeBetweenShoots(&pistol) == 113 + reloadTime );
        }

        SECTION ("Lowest Adrenaline doubles the Arms delay between shots") {
            setLowestAdrenaline(cut);

            REQUIRE( cut.getTimeBetweenShoots(&pistol) == 400 + reloadTime );

            fs_knl::Mod armsV3("ArmsV3", fs_knl::Mod::MOD_ARMS, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&armsV3);
            REQUIRE( cut.getTimeBetweenShoots(&pistol) == 250 + reloadTime );
        }

        SECTION ("Neutral Intelligence keeps the Brain scan interval baseline") {
            fs_knl::Mod brainV1("BrainV1", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V1, 0, "", 0);
            fs_knl::Mod brainV2("BrainV2", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V2, 0, "", 0);
            fs_knl::Mod brainV3("BrainV3", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V3, 0, "", 0);

            REQUIRE( cut.getScanInterval() == 500 );

            cut.addMod(&brainV1);
            REQUIRE( cut.getScanInterval() == 400 );

            cut.addMod(&brainV2);
            REQUIRE( cut.getScanInterval() == 300 );

            cut.addMod(&brainV3);
            REQUIRE( cut.getScanInterval() == 200 );
        }

        SECTION ("Full Intelligence brings any agent to the common scan interval ceiling") {
            cut.initAllLevelsForIPAType(IPAStim::Intelligence, 0, 0, 0);
            cut.setIPAAmount(IPAStim::Intelligence, 100);

            REQUIRE( cut.getScanInterval() == 100 );

            fs_knl::Mod brainV3("BrainV3", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&brainV3);
            REQUIRE( cut.getScanInterval() == 100 );
        }

        SECTION ("The same Intelligence boost shortens the scan interval less for a Brain V3 agent") {
            // Intensity +0.5
            cut.setIPAAmount(IPAStim::Intelligence, 100);

            // Unmodded: 500 + 0.5 x (100 - 500)
            REQUIRE( cut.getScanInterval() == 300 );

            // Brain V3: 200 + 0.5 x (100 - 200)
            fs_knl::Mod brainV3("BrainV3", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&brainV3);
            REQUIRE( cut.getScanInterval() == 150 );
        }

        SECTION ("Lowest Intelligence doubles the Brain scan interval") {
            setLowestIPA(cut, IPAStim::Intelligence);

            REQUIRE( cut.getScanInterval() == 1000 );

            fs_knl::Mod brainV3("BrainV3", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&brainV3);
            REQUIRE( cut.getScanInterval() == 400 );
        }

        SECTION ("Arms and Adrenaline do not change the scan interval") {
            fs_knl::Mod armsV3("ArmsV3", fs_knl::Mod::MOD_ARMS, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&armsV3);
            REQUIRE( cut.getScanInterval() == 500 );

            setHighestAdrenaline(cut);
            REQUIRE( cut.getScanInterval() == 500 );

            // Under the lowest Adrenaline, only the Brain baseline counts
            setLowestAdrenaline(cut);
            fs_knl::Mod brainV2("BrainV2", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V2, 0, "", 0);
            cut.addMod(&brainV2);
            REQUIRE( cut.getScanInterval() == 300 );
        }

        SECTION ("Neutral Adrenaline keeps the Arms aiming delay baseline") {
            fs_knl::Mod armsV1("ArmsV1", fs_knl::Mod::MOD_ARMS, fs_knl::Mod::MOD_V1, 0, "", 0);
            fs_knl::Mod armsV2("ArmsV2", fs_knl::Mod::MOD_ARMS, fs_knl::Mod::MOD_V2, 0, "", 0);
            fs_knl::Mod armsV3("ArmsV3", fs_knl::Mod::MOD_ARMS, fs_knl::Mod::MOD_V3, 0, "", 0);

            REQUIRE( cut.getAimingDelay() == 2000 );

            cut.addMod(&armsV1);
            REQUIRE( cut.getAimingDelay() == 1600 );

            cut.addMod(&armsV2);
            REQUIRE( cut.getAimingDelay() == 1200 );

            cut.addMod(&armsV3);
            REQUIRE( cut.getAimingDelay() == 800 );
        }

        SECTION ("Full Adrenaline brings any agent to the common aiming delay ceiling") {
            setHighestAdrenaline(cut);

            REQUIRE( cut.getAimingDelay() == 500 );

            fs_knl::Mod armsV3("ArmsV3", fs_knl::Mod::MOD_ARMS, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&armsV3);
            REQUIRE( cut.getAimingDelay() == 500 );
        }

        SECTION ("The same Adrenaline boost shortens the aiming delay less for an Arms V3 agent") {
            // Intensity +0.5
            cut.setIPAAmount(IPAStim::Adrenaline, 100);

            // Unmodded: 2000 + 0.5 x (500 - 2000)
            REQUIRE( cut.getAimingDelay() == 1250 );

            // Arms V3: 800 + 0.5 x (500 - 800)
            fs_knl::Mod armsV3("ArmsV3", fs_knl::Mod::MOD_ARMS, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&armsV3);
            REQUIRE( cut.getAimingDelay() == 650 );
        }

        SECTION ("Lowest Adrenaline doubles the Arms aiming delay") {
            setLowestAdrenaline(cut);

            REQUIRE( cut.getAimingDelay() == 4000 );

            fs_knl::Mod armsV3("ArmsV3", fs_knl::Mod::MOD_ARMS, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&armsV3);
            REQUIRE( cut.getAimingDelay() == 1600 );
        }

        SECTION ("Neutral Intelligence keeps the Brain autonomous reaction delay baseline") {
            fs_knl::Mod brainV1("BrainV1", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V1, 0, "", 0);
            fs_knl::Mod brainV2("BrainV2", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V2, 0, "", 0);
            fs_knl::Mod brainV3("BrainV3", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V3, 0, "", 0);

            REQUIRE( cut.getAutonomousReactionDelay() == 800 );

            cut.addMod(&brainV1);
            REQUIRE( cut.getAutonomousReactionDelay() == 700 );

            cut.addMod(&brainV2);
            REQUIRE( cut.getAutonomousReactionDelay() == 600 );

            cut.addMod(&brainV3);
            REQUIRE( cut.getAutonomousReactionDelay() == 500 );
        }

        SECTION ("Full Intelligence brings any agent to the common autonomous reaction delay ceiling") {
            cut.initAllLevelsForIPAType(IPAStim::Intelligence, 0, 0, 0);
            cut.setIPAAmount(IPAStim::Intelligence, 100);

            REQUIRE( cut.getAutonomousReactionDelay() == 400 );

            fs_knl::Mod brainV3("BrainV3", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&brainV3);
            REQUIRE( cut.getAutonomousReactionDelay() == 400 );
        }

        SECTION ("The same Intelligence boost shortens the autonomous reaction delay less for a Brain V3 agent") {
            // Intensity +0.5
            cut.setIPAAmount(IPAStim::Intelligence, 100);

            // Unmodded: 800 + 0.5 x (400 - 800)
            REQUIRE( cut.getAutonomousReactionDelay() == 600 );

            // Brain V3: 500 + 0.5 x (400 - 500)
            fs_knl::Mod brainV3("BrainV3", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&brainV3);
            REQUIRE( cut.getAutonomousReactionDelay() == 450 );
        }

        SECTION ("Lowest Intelligence doubles the Brain autonomous reaction delay") {
            setLowestIPA(cut, IPAStim::Intelligence);

            REQUIRE( cut.getAutonomousReactionDelay() == 1600 );

            fs_knl::Mod brainV3("BrainV3", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&brainV3);
            REQUIRE( cut.getAutonomousReactionDelay() == 1000 );
        }

        SECTION ("Arms and Adrenaline do not change the autonomous reaction delay") {
            fs_knl::Mod armsV3("ArmsV3", fs_knl::Mod::MOD_ARMS, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&armsV3);
            REQUIRE( cut.getAutonomousReactionDelay() == 800 );

            setHighestAdrenaline(cut);
            REQUIRE( cut.getAutonomousReactionDelay() == 800 );

            // Under the lowest Adrenaline, only the Brain baseline counts
            setLowestAdrenaline(cut);
            fs_knl::Mod brainV2("BrainV2", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V2, 0, "", 0);
            cut.addMod(&brainV2);
            REQUIRE( cut.getAutonomousReactionDelay() == 600 );
        }

        SECTION ("Brain and Intelligence do not change the ordered delay between shots nor the aiming delay") {
            fs_knl::Mod brainV3("BrainV3", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&brainV3);
            cut.initAllLevelsForIPAType(IPAStim::Intelligence, 0, 0, 0);
            cut.setIPAAmount(IPAStim::Intelligence, 100);

            REQUIRE( cut.getTimeBetweenShoots(&pistol) == 200 + reloadTime );
            REQUIRE( cut.getAimingDelay() == 2000 );
        }

        SECTION ("Guards have fixed delays whatever their Adrenaline and Intelligence") {
            fs_knl::PedInstance guard(3, nullptr, fs_knl::PedInstance::kPedTypeGuard, false, 50);
            REQUIRE( guard.getScanInterval() == 300 );
            REQUIRE( guard.getAimingDelay() == 2000 );
            REQUIRE( guard.getAutonomousReactionDelay() == 800 );

            setHighestAdrenaline(guard);
            guard.initAllLevelsForIPAType(IPAStim::Intelligence, 0, 0, 0);
            guard.setIPAAmount(IPAStim::Intelligence, 100);
            REQUIRE( guard.getScanInterval() == 300 );
            REQUIRE( guard.getAimingDelay() == 2000 );
            REQUIRE( guard.getAutonomousReactionDelay() == 800 );

            setLowestAdrenaline(guard);
            setLowestIPA(guard, IPAStim::Intelligence);
            REQUIRE( guard.getScanInterval() == 300 );
            REQUIRE( guard.getAimingDelay() == 2000 );
            REQUIRE( guard.getAutonomousReactionDelay() == 800 );
        }

        SECTION ("Persuaded peds have a fixed reaction delay") {
            fs_knl::PedInstance guard(3, nullptr, fs_knl::PedInstance::kPedTypeGuard, false, 50);
            guard.handlePersuadedBy(&cut);
            REQUIRE( guard.getAutonomousReactionDelay() == 200 );

            // A persuaded enemy agent loses its own Brain and Intelligence reaction delay
            fs_knl::PedInstance enemy(4, nullptr, fs_knl::PedInstance::kPedTypeAgent, false, 50);
            setLowestIPA(enemy, IPAStim::Intelligence);
            enemy.handlePersuadedBy(&cut);
            REQUIRE( enemy.getAutonomousReactionDelay() == 200 );
        }

        SECTION ("Arms keep their carrying capacity") {
            fs_knl::Mod armsV1("ArmsV1", fs_knl::Mod::MOD_ARMS, fs_knl::Mod::MOD_V1, 0, "", 0);
            fs_knl::Mod armsV2("ArmsV2", fs_knl::Mod::MOD_ARMS, fs_knl::Mod::MOD_V2, 0, "", 0);
            fs_knl::Mod armsV3("ArmsV3", fs_knl::Mod::MOD_ARMS, fs_knl::Mod::MOD_V3, 0, "", 0);

            REQUIRE( cut.getMaxWeight() == 5 );

            cut.addMod(&armsV1);
            REQUIRE( cut.getMaxWeight() == 10 );

            cut.addMod(&armsV2);
            REQUIRE( cut.getMaxWeight() == 20 );

            cut.addMod(&armsV3);
            REQUIRE( cut.getMaxWeight() == 200 );
        }

        SECTION ("Enemy agent Adrenaline from mission data changes time between shots") {
            fs_knl::PedInstance enemy(3, nullptr, fs_knl::PedInstance::kPedTypeAgent, false, 50);

            // Amount 75 / dependency 0 gives intensity +0.75: 200 + 0.75 x (100 - 200)
            enemy.initAllLevelsForIPAType(IPAStim::Adrenaline, 192, 0, 192);
            REQUIRE( enemy.getTimeBetweenShoots(&pistol) == 125 + reloadTime );
        }

        SECTION ("Non-agent peds keep the default time between shots") {

            civilian.initAllLevelsForIPAType(IPAStim::Adrenaline, 0, 0, 0);
            civilian.setIPAAmount(IPAStim::Adrenaline, 100);
            REQUIRE( civilian.getTimeBetweenShoots(&pistol) ==
                fs_knl::PedInstance::kDefaultShootReactionTime + reloadTime );

            // Arms do not change the delay of a non-agent ped either
            fs_knl::Mod armsV3("ArmsV3", fs_knl::Mod::MOD_ARMS, fs_knl::Mod::MOD_V3, 0, "", 0);
            civilian.addMod(&armsV3);
            REQUIRE( civilian.getTimeBetweenShoots(&pistol) ==
                fs_knl::PedInstance::kDefaultShootReactionTime + reloadTime );
        }

        SECTION ("Neutral Adrenaline keeps the Chest regeneration period") {
            fs_knl::Mod chestV2("ChestV2", fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_V2, 0, "", 0);
            fs_knl::Mod chestV3("ChestV3", fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_V3, 0, "", 0);

            cut.addMod(&chestV2);
            REQUIRE( cut.hasHealthRegeneration() );
            REQUIRE( cut.getHealthRegenerationPeriod() == 10000 );

            cut.addMod(&chestV3);
            REQUIRE( cut.hasHealthRegeneration() );
            REQUIRE( cut.getHealthRegenerationPeriod() == 4000 );
        }

        SECTION ("Lowest Adrenaline brings any Chest to the common regeneration ceiling") {
            fs_knl::Mod chestV2("ChestV2", fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_V2, 0, "", 0);
            fs_knl::Mod chestV3("ChestV3", fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_V3, 0, "", 0);
            setLowestAdrenaline(cut);

            cut.addMod(&chestV2);
            REQUIRE( cut.getHealthRegenerationPeriod() == 2000 );

            cut.addMod(&chestV3);
            REQUIRE( cut.getHealthRegenerationPeriod() == 2000 );
        }

        SECTION ("The same calming shortens the period less for a Chest V3 agent") {
            fs_knl::Mod chestV2("ChestV2", fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_V2, 0, "", 0);
            fs_knl::Mod chestV3("ChestV3", fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_V3, 0, "", 0);
            // Intensity -0.5
            setLowestAdrenaline(cut);
            cut.setIPAAmount(IPAStim::Adrenaline, 50);

            // Chest V2: 10000 + 0.5 x (2000 - 10000)
            cut.addMod(&chestV2);
            REQUIRE( cut.getHealthRegenerationPeriod() == 6000 );

            // Chest V3: 4000 + 0.5 x (2000 - 4000)
            cut.addMod(&chestV3);
            REQUIRE( cut.getHealthRegenerationPeriod() == 3000 );
        }

        SECTION ("Highest Adrenaline doubles the Chest regeneration period") {
            fs_knl::Mod chestV2("ChestV2", fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_V2, 0, "", 0);
            fs_knl::Mod chestV3("ChestV3", fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_V3, 0, "", 0);
            setHighestAdrenaline(cut);

            cut.addMod(&chestV2);
            REQUIRE( cut.getHealthRegenerationPeriod() == 20000 );

            cut.addMod(&chestV3);
            REQUIRE( cut.getHealthRegenerationPeriod() == 8000 );
        }

        SECTION ("Agent without Chest V2+ does not regenerate whatever the Adrenaline level") {
            fs_knl::Mod chestV1("ChestV1", fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_V1, 0, "", 0);

            REQUIRE_FALSE( cut.hasHealthRegeneration() );
            REQUIRE( cut.getHealthRegenerationPeriod() == 0 );

            setLowestAdrenaline(cut);
            REQUIRE_FALSE( cut.hasHealthRegeneration() );
            REQUIRE( cut.getHealthRegenerationPeriod() == 0 );

            cut.addMod(&chestV1);
            REQUIRE_FALSE( cut.hasHealthRegeneration() );
            REQUIRE( cut.getHealthRegenerationPeriod() == 0 );

            setHighestAdrenaline(cut);
            REQUIRE_FALSE( cut.hasHealthRegeneration() );
            REQUIRE( cut.getHealthRegenerationPeriod() == 0 );
        }

        SECTION ("Chest armour levels") {
            fs_knl::Mod chestV1("ChestV1", fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_V1, 0, "", 0);
            fs_knl::Mod chestV2("ChestV2", fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_V2, 0, "", 0);
            fs_knl::Mod chestV3("ChestV3", fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_V3, 0, "", 0);

            REQUIRE( cut.getChestArmourLevel() == 0 );
            REQUIRE( cut.getBulletArmourDivisor() == 1 );

            cut.addMod(&chestV1);
            REQUIRE( cut.getChestArmourLevel() == 1 );
            REQUIRE( cut.getBulletArmourDivisor() == 2 );

            cut.addMod(&chestV2);
            REQUIRE( cut.getChestArmourLevel() == 2 );
            REQUIRE( cut.getBulletArmourDivisor() == 4 );

            cut.addMod(&chestV3);
            REQUIRE( cut.getChestArmourLevel() == 3 );
            REQUIRE( cut.getBulletArmourDivisor() == 6 );
        }

        SECTION ("Regeneration follows the current Adrenaline level") {
            fs_knl::Mod chestV2("ChestV2", fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_V2, 0, "", 0);
            cut.addMod(&chestV2);
            cut.behaviour().addComponent(new fs_knl::CommonAgentBehaviourComponent(&cut));

            cut.setStartHealth(200, true);
            cut.decreaseHealth(50);
            cut.behaviour().handleBehaviourEvent(fs_knl::Behaviour::kBehvEvtHit);

            // Neutral Adrenaline: one point every 10 s
            cut.behaviour().execute(10000, nullptr);
            REQUIRE( cut.health() == 150 );
            cut.behaviour().execute(1, nullptr);
            REQUIRE( cut.health() == 151 );

            // Calming the agent after the component was created heals every 2 s
            setLowestAdrenaline(cut);
            cut.behaviour().execute(2000, nullptr);
            REQUIRE( cut.health() == 151 );
            cut.behaviour().execute(1, nullptr);
            REQUIRE( cut.health() == 152 );

            // Boosting the agent heals every 20 s
            setHighestAdrenaline(cut);
            cut.behaviour().execute(10001, nullptr);
            REQUIRE( cut.health() == 152 );
            cut.behaviour().execute(10000, nullptr);
            REQUIRE( cut.health() == 153 );
        }

        SECTION ("Neutral persuader leaves the persuaded ped speed unchanged") {
            civilian.handlePersuadedBy(&cut);

            REQUIRE( cut.getPersuadedSpeedIntensity() == Catch::Approx(0.0) );
            civilian.setSpeedToMax();
            REQUIRE( civilian.speed() == 50 );
        }

        SECTION ("Boosted persuader moves the persuaded ped speed toward its speed ceiling") {
            fs_knl::Mod legsV3("LegsV3", fs_knl::Mod::MOD_LEGS, fs_knl::Mod::MOD_V3, 0, "", 0);
            civilian.handlePersuadedBy(&cut);

            // Persuader ceiling is x2 its base max speed, whatever its Legs
            REQUIRE( cut.getSpeedCeiling() == Catch::Approx(100.0) );
            cut.addMod(&legsV3);
            REQUIRE( cut.getSpeedCeiling() == Catch::Approx(100.0) );

            // Persuader intensity +0.5 -> +0.25: 50 + 0.25 x (100 - 50)
            cut.initAllLevelsForIPAType(IPAStim::Adrenaline, 128, 128, 128);
            cut.setIPAAmount(IPAStim::Adrenaline, 100);
            REQUIRE( cut.getPersuadedSpeedIntensity() == Catch::Approx(0.25) );
            civilian.setSpeedToMax();
            REQUIRE( civilian.speed() == 62 );

            // Persuader intensity +1 -> +0.5: 50 + 0.5 x (100 - 50)
            setHighestAdrenaline(cut);
            REQUIRE( cut.getPersuadedSpeedIntensity() == Catch::Approx(0.5) );
            civilian.setSpeedToMax();
            REQUIRE( civilian.speed() == 75 );
        }

        SECTION ("Calmed persuader moves the persuaded ped speed toward half its own speed") {
            civilian.handlePersuadedBy(&cut);

            // Persuader intensity -1 -> -0.5: 50 + 0.5 x (25 - 50)
            setLowestAdrenaline(cut);
            REQUIRE( cut.getPersuadedSpeedIntensity() == Catch::Approx(-0.5) );
            civilian.setSpeedToMax();
            REQUIRE( civilian.speed() == 37 );
        }

        SECTION ("A non-agent persuader gives no speed change") {
            fs_knl::PedInstance owner(3, nullptr, fs_knl::PedInstance::kPedTypeCivilian, false, 50);
            setHighestAdrenaline(owner);
            REQUIRE( owner.getPersuadedSpeedIntensity() == Catch::Approx(0.0) );

            civilian.handlePersuadedBy(&owner);
            civilian.setSpeedToMax();
            REQUIRE( civilian.speed() == 50 );
        }

        SECTION ("Panic Mode pushes all IPA amounts to 100") {
            cut.initAllLevelsForIPAType(IPAStim::Adrenaline, 128, 128, 128);
            cut.initAllLevelsForIPAType(IPAStim::Perception, 0, 0, 0);
            cut.initAllLevelsForIPAType(IPAStim::Intelligence, 192, 64, 192);

            cut.triggerPanicMode();

            REQUIRE( cut.adrenaline().amount() == 100 );
            REQUIRE( cut.perception().amount() == 100 );
            REQUIRE( cut.intelligence().amount() == 100 );
            // Effect and dependency are left unchanged
            REQUIRE( cut.adrenaline().effect() == 50 );
            REQUIRE( cut.adrenaline().dependency() == 50 );
            REQUIRE( cut.perception().effect() == 0 );
            REQUIRE( cut.perception().dependency() == 0 );
            REQUIRE( cut.intelligence().effect() == 75 );
            REQUIRE( cut.intelligence().dependency() == 25 );
        }

        SECTION ("IPA levels evolve normally after Panic Mode") {
            cut.initAllLevelsForIPAType(IPAStim::Adrenaline, 128, 128, 128);
            cut.triggerPanicMode();

            elapseIPATime(cut, 1001);
            REQUIRE( cut.adrenaline().effect() == 51 );
            REQUIRE( cut.adrenaline().amount() == 100 );

            elapseIPATime(cut, 4500 - 1001 + 1);
            REQUIRE( cut.adrenaline().dependency() == 51 );
        }

        SECTION ("Panic Mode does nothing on a dead ped") {
            cut.initAllLevelsForIPAType(IPAStim::Adrenaline, 128, 128, 128);
            cut.initAllLevelsForIPAType(IPAStim::Perception, 128, 128, 128);
            cut.initAllLevelsForIPAType(IPAStim::Intelligence, 128, 128, 128);
            cut.setHealth(0);

            cut.triggerPanicMode();

            REQUIRE( cut.adrenaline().amount() == 50 );
            REQUIRE( cut.perception().amount() == 50 );
            REQUIRE( cut.intelligence().amount() == 50 );
        }
    }

    SECTION("Mods") {
        SECTION ("Speed should be default with no mods and no load") {
            cut.setSpeedToMax();
            REQUIRE( cut.speed() == 50 );
        }

        SECTION ("Speed should be modified with no mods and overload") {
            fs_knl::Weapon shieldClass(fs_knl::Weapon::EnergyShield, config);
            fs_knl::Weapon gaussClass(fs_knl::Weapon::GaussGun, config);
            fs_knl::WeaponInstance energyShield(&shieldClass, 0, nullptr);
            fs_knl::WeaponInstance gauss(&gaussClass, 1, nullptr);

            // inventory is only above max weight
            cut.addWeapon(&energyShield);
            cut.setSpeedToMax();
            REQUIRE( cut.speed() == (50 / 2) );

            // Inventory is now more than double max weight
            cut.addWeapon(&gauss);
            cut.setSpeedToMax();
            REQUIRE( cut.speed() == fs_knl::PedInstance::kAgentMaxSpeedWithOverweight );
        }

        SECTION ("Speed should be higher with Leg Mod and no load") {
            fs_knl::Mod legV1("LegV1", fs_knl::Mod::MOD_LEGS, fs_knl::Mod::MOD_V1, 0, "", 0);
            fs_knl::Mod legV2("LegV2", fs_knl::Mod::MOD_LEGS, fs_knl::Mod::MOD_V2, 0, "", 0);
            fs_knl::Mod legV3("LegV3", fs_knl::Mod::MOD_LEGS, fs_knl::Mod::MOD_V3, 0, "", 0);

            cut.addMod(&legV1);
            cut.setSpeedToMax();
            REQUIRE( cut.speed() == 62 );

            cut.addMod(&legV2);
            cut.setSpeedToMax();
            REQUIRE( cut.speed() == 75 );

            cut.addMod(&legV3);
            cut.setSpeedToMax();
            REQUIRE( cut.speed() == 87 );
        }

        SECTION ("Lasers and vehicle collisions use the same lethal model as explosions") {
            cut.setStartHealth(200, true);

            fs_knl::DamageToInflict damage;
            damage.dvalue = 40;
            damage.d_owner = nullptr;
            damage.pWeapon = nullptr;

            fs_knl::Mod chestV2("ChestV2", fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_V2, 0, "", 0);
            fs_knl::Mod chestV3("ChestV3", fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_V3, 0, "", 0);

            const fs_knl::DamageType dtypes[2] = { fs_knl::kDmgTypeLaser, fs_knl::kDmgTypeCollision };
            for (fs_knl::DamageType dtype : dtypes) {
                cut.clearSlots();
                damage.dtype = dtype;

                // No armour: instantly lethal.
                cut.resetHealth();
                cut.takeDamage(damage);
                REQUIRE( cut.health() == 0 );

                // Chest V2 loses 8 points, V3 loses 4.
                cut.resetHealth();
                cut.addMod(&chestV2);
                cut.takeDamage(damage);
                REQUIRE( cut.health() == 192 );

                cut.resetHealth();
                cut.addMod(&chestV3);
                cut.takeDamage(damage);
                REQUIRE( cut.health() == 196 );
            }

            // Persuasion is not a health loss: persuasion is applied by
            // PersuadedHitAction, and takeDamage does nothing for it.
            cut.clearSlots();
            cut.resetHealth();
            damage.dtype = fs_knl::kDmgTypePersuasion;
            damage.dvalue = 40;
            cut.takeDamage(damage);
            REQUIRE( cut.health() == 200 );
        }

        SECTION ("A bullet costs one health point, chest armour only absorbs it") {
            cut.setStartHealth(200, true);

            fs_knl::DamageToInflict damage;
            damage.dtype = fs_knl::kDmgTypeBullet;
            // The bullet damage value is ignored: one bullet is always one point.
            damage.dvalue = 40;
            damage.d_owner = nullptr;
            damage.pWeapon = nullptr;

            // No chest mod: every bullet penetrates and costs exactly one point.
            REQUIRE( cut.getBulletArmourDivisor() == 1 );
            cut.takeDamage(damage);
            REQUIRE( cut.health() == 199 );

            // Chest versions only lower the penetration probability.
            fs_knl::Mod chestV1("ChestV1", fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_V1, 0, "", 0);
            cut.addMod(&chestV1);
            REQUIRE( cut.getBulletArmourDivisor() == 2 );

            fs_knl::Mod chestV2("ChestV2", fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_V2, 0, "", 0);
            cut.addMod(&chestV2);
            REQUIRE( cut.getBulletArmourDivisor() == 4 );

            fs_knl::Mod chestV3("ChestV3", fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&chestV3);
            REQUIRE( cut.getBulletArmourDivisor() == 6 );

            // Each hit removes at most one point, whether it penetrates or not.
            int healthBefore = cut.health();
            cut.takeDamage(damage);
            REQUIRE( cut.health() >= healthBefore - 1 );
            REQUIRE( cut.health() <= healthBefore );
        }

        SECTION ("An explosion is lethal unless chest armour absorbs it") {
            cut.setStartHealth(200, true);

            fs_knl::DamageToInflict damage;
            damage.dtype = fs_knl::kDmgTypeExplosion;
            // The explosion damage value is ignored.
            damage.dvalue = 40;
            damage.d_owner = nullptr;
            damage.pWeapon = nullptr;

            // No chest mod: an explosion is instantly lethal.
            cut.takeDamage(damage);
            REQUIRE( cut.health() == 0 );

            // Chest V1 does not protect against explosions either.
            cut.resetHealth();
            fs_knl::Mod chestV1("ChestV1", fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_V1, 0, "", 0);
            cut.addMod(&chestV1);
            cut.takeDamage(damage);
            REQUIRE( cut.health() == 0 );

            // Chest V2 leaves 8 points of damage.
            cut.resetHealth();
            fs_knl::Mod chestV2("ChestV2", fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_V2, 0, "", 0);
            cut.addMod(&chestV2);
            cut.takeDamage(damage);
            REQUIRE( cut.health() == 192 );

            // Chest V3 leaves 4 points of damage.
            cut.resetHealth();
            fs_knl::Mod chestV3("ChestV3", fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&chestV3);
            cut.takeDamage(damage);
            REQUIRE( cut.health() == 196 );
        }

        SECTION ("Fire is lethal without chest armour and weaker with it") {
            cut.setStartHealth(200, true);

            fs_knl::DamageToInflict damage;
            damage.dtype = fs_knl::kDmgTypeBurn;
            damage.dvalue = 40;
            damage.d_owner = nullptr;
            damage.pWeapon = nullptr;

            // No chest mod: fire is instantly lethal.
            cut.takeDamage(damage);
            REQUIRE( cut.health() == 0 );

            // Chest V1, V2 and V3 lose 8, 4 and 2 points respectively.
            cut.resetHealth();
            fs_knl::Mod chestV1("ChestV1", fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_V1, 0, "", 0);
            cut.addMod(&chestV1);
            cut.takeDamage(damage);
            REQUIRE( cut.health() == 192 );

            cut.resetHealth();
            fs_knl::Mod chestV2("ChestV2", fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_V2, 0, "", 0);
            cut.addMod(&chestV2);
            cut.takeDamage(damage);
            REQUIRE( cut.health() == 196 );

            cut.resetHealth();
            fs_knl::Mod chestV3("ChestV3", fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&chestV3);
            cut.takeDamage(damage);
            REQUIRE( cut.health() == 198 );
        }

        SECTION ("Accuracy should improve with Eyes Mod only") {

            fs_knl::Mod eyesV1("EyesV1", fs_knl::Mod::MOD_EYES, fs_knl::Mod::MOD_V1, 0, "", 0);
            fs_knl::Mod legsV3("LegsV3", fs_knl::Mod::MOD_LEGS, fs_knl::Mod::MOD_V3, 0, "", 0);

            REQUIRE( accuracyModifier(cut) == Catch::Approx(0.5) );

            cut.addMod(&eyesV1);
            REQUIRE( accuracyModifier(cut) == Catch::Approx(0.6) );

            // Other mods (Legs here) do not affect accuracy
            cut.addMod(&legsV3);
            REQUIRE( accuracyModifier(cut) == Catch::Approx(0.6) );

            // Removing mods restores the unmodded baseline
            cut.clearSlots();
            REQUIRE( accuracyModifier(cut) == Catch::Approx(0.5) );
        }

        SECTION ("Eyes do not change the accuracy of non-agent peds") {

            fs_knl::Mod eyesV3("EyesV3", fs_knl::Mod::MOD_EYES, fs_knl::Mod::MOD_V3, 0, "", 0);
            civilian.addMod(&eyesV3);

            // Civilian base accuracy is 0.2
            REQUIRE( accuracyModifier(civilian) == Catch::Approx(0.2) );
        }

        SECTION ("Heart makes all three IPA levels hold longer") {
            // All levels start neutral (amount, dependency and effect at 50).
            // Timers fire once more than their period has elapsed.
            cut.initAllLevelsForIPAType(IPAStim::Adrenaline, 128, 128, 128);
            cut.initAllLevelsForIPAType(IPAStim::Perception, 128, 128, 128);
            cut.initAllLevelsForIPAType(IPAStim::Intelligence, 128, 128, 128);

            fs_knl::Mod heartV1("HeartV1", fs_knl::Mod::MOD_HEART, fs_knl::Mod::MOD_V1, 0, "", 0);
            fs_knl::Mod heartV2("HeartV2", fs_knl::Mod::MOD_HEART, fs_knl::Mod::MOD_V2, 0, "", 0);
            fs_knl::Mod heartV3("HeartV3", fs_knl::Mod::MOD_HEART, fs_knl::Mod::MOD_V3, 0, "", 0);
            fs_knl::Mod eyesV3("EyesV3", fs_knl::Mod::MOD_EYES, fs_knl::Mod::MOD_V3, 0, "", 0);
            fs_knl::Mod brainV3("BrainV3", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V3, 0, "", 0);

            const IPAStim::IPAType allTypes[] = { IPAStim::Adrenaline, IPAStim::Perception, IPAStim::Intelligence };

            auto setAllAmounts = [&](uint8_t amount) {
                for (IPAStim::IPAType type : allTypes) {
                    cut.setIPAAmount(type, amount);
                }
            };
            auto requireAllEffects = [&](int expected) {
                REQUIRE( cut.adrenaline().effect() == expected );
                REQUIRE( cut.perception().effect() == expected );
                REQUIRE( cut.intelligence().effect() == expected );
            };
            auto requireAllDependencies = [&](int expected) {
                REQUIRE( cut.adrenaline().dependency() == expected );
                REQUIRE( cut.perception().dependency() == expected );
                REQUIRE( cut.intelligence().dependency() == expected );
            };
            // Checks that effect and dependency timers fire after the given periods
            auto requireBoostPeriods = [&](uint32_t effectPeriod, uint32_t dependencyPeriod) {
                elapseIPATime(cut, effectPeriod);
                requireAllEffects(50);
                elapseIPATime(cut, 1);
                requireAllEffects(51);

                elapseIPATime(cut, dependencyPeriod - effectPeriod - 1);
                requireAllDependencies(50);
                elapseIPATime(cut, 1);
                requireAllDependencies(51);
            };

            SECTION ("V1 Heart gives x1.25") {
                cut.addMod(&heartV1);
                setAllAmounts(100);

                requireBoostPeriods(1250, 5625);
            }

            SECTION ("V2 Heart gives x1.5") {
                cut.addMod(&heartV2);
                setAllAmounts(100);

                requireBoostPeriods(1500, 6750);
            }

            SECTION ("V3 Heart gives x2") {
                cut.addMod(&heartV3);
                setAllAmounts(100);

                requireBoostPeriods(2000, 9000);
            }

            SECTION ("Eyes and Brain alone keep the base periods") {
                cut.addMod(&eyesV3);
                cut.addMod(&brainV3);
                setAllAmounts(100);

                requireBoostPeriods(1000, 4500);
            }

            SECTION ("Base periods apply when amount is below dependency") {
                cut.addMod(&heartV3);
                setAllAmounts(0);

                elapseIPATime(cut, 1001);
                requireAllEffects(49);

                elapseIPATime(cut, 4501 - 1001);
                requireAllDependencies(49);
            }

            SECTION ("Base period applies when amount equals dependency") {
                cut.addMod(&heartV3);
                for (IPAStim::IPAType type : allTypes) {
                    cut.initAllLevelsForIPAType(type, 192, 192, 192);
                }

                elapseIPATime(cut, 4501);
                REQUIRE( cut.adrenaline().amount() == 74 );
                REQUIRE( cut.perception().amount() == 74 );
                REQUIRE( cut.intelligence().amount() == 74 );
                requireAllDependencies(74);
            }

            SECTION ("The maximum IPA intensity is unchanged by mods") {
                cut.addMod(&heartV3);
                cut.addMod(&eyesV3);
                cut.addMod(&brainV3);
                cut.initAllLevelsForIPAType(IPAStim::Adrenaline, 0, 0, 0);
                cut.setIPAAmount(IPAStim::Adrenaline, 100);
                REQUIRE( cut.adrenaline().intensity() == Catch::Approx(1.0) );
            }

            SECTION ("Removing mods restores the base periods") {
                cut.addMod(&heartV3);
                cut.clearSlots();
                setAllAmounts(100);

                requireBoostPeriods(1000, 4500);
            }
        }
    }
}
