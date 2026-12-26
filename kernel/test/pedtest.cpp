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
#include <catch2/catch_approx.hpp>

#include <cstdlib>

#include "fs-kernel/model/movement.h"
#include "fs-kernel/model/ped.h"
#include "fs-kernel/model/shot.h"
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
 * @brief Sets an IPA level to its lowest (amount 0, dependency 255, effect 0).
 * Under the faithful get_person_* scaling the capability follows the *effect*,
 * so the effect must be moved to the extreme, not just the amount.
 */
static void setLowestIPA(fs_knl::PedInstance &ped, IPAStim::IPAType ipaType) {
    ped.initAllLevelsForIPAType(ipaType, 0, 255, 0);
}

/*!
 * @brief Sets the ped's Adrenaline level to its lowest (effect 0, dependency 100).
 */
static void setLowestAdrenaline(fs_knl::PedInstance &ped) {
    setLowestIPA(ped, IPAStim::Adrenaline);
}

/*!
 * @brief Sets an IPA level to its highest (amount 100, dependency 0, effect 100).
 */
static void setHighestIPA(fs_knl::PedInstance &ped, IPAStim::IPAType ipaType) {
    ped.initAllLevelsForIPAType(ipaType, 255, 0, 255);
}

/*!
 * @brief Sets the ped's Adrenaline level to its highest (effect 100, dependency 0).
 */
static void setHighestAdrenaline(fs_knl::PedInstance &ped) {
    setHighestIPA(ped, IPAStim::Adrenaline);
}

/*!
 * @brief The faithful get_person_* scaling of a capability baseline.
 * @param largerIsBetter true for capabilities that improve when boosted
 *     (speed, range...), false for delays.
 */
static int scaledIPA(int base, const IPAStim &ipa, bool largerIsBetter) {
    int delta = fs_knl::PedInstance::getPersonStat(base, ipa.dependency256(),
        ipa.effect256());
    return largerIsBetter ? base + delta : base - delta;
}

/*!
 * @brief Returns the faithful perception range of a ped holding a weapon of
 * the given range: `get_person_perception(p, weaponRange)` (original func_318fe).
 */
static int perceptionRangeOf(fs_knl::PedInstance &ped, int weaponRange) {
    int range = ped.getPersonPerception(weaponRange);
    return range < 0 ? 0 : range;
}

/*!
 * @brief Returns the absolute shot deviation of a ped (original move_weapons).
 */
static int accuracyDeviation(fs_knl::PedInstance &ped) {
    return ped.getAccuracyDeviation();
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

        SECTION ("IPA intensity depends on the gap between amount and dependency") {
            // Amount equals dependency: neutral intensity
            REQUIRE( cut.adrenaline().intensity() == Catch::Approx(0.0) );

            // Full amount with a neutral dependency gives only +0.5
            cut.setIPAAmount(IPAStim::Adrenaline, 100);
            REQUIRE( cut.adrenaline().intensity() == Catch::Approx(0.5).margin(0.01) );

            // +1 needs the dependency to be at its lowest
            cut.initAllLevelsForIPAType(IPAStim::Adrenaline, 0, 0, 0);
            cut.setIPAAmount(IPAStim::Adrenaline, 100);
            REQUIRE( cut.adrenaline().intensity() == Catch::Approx(1.0) );

            // An amount below dependency gives a negative intensity
            cut.initAllLevelsForIPAType(IPAStim::Adrenaline, 128, 128, 128);
            cut.setIPAAmount(IPAStim::Adrenaline, 0);
            REQUIRE( cut.adrenaline().intensity() == Catch::Approx(-0.5).margin(0.01) );

            // Equal amount and dependency away from neutral is still 0
            cut.initAllLevelsForIPAType(IPAStim::Adrenaline, 192, 192, 192);
            REQUIRE( cut.adrenaline().intensity() == Catch::Approx(0.0) );

            // The same computation applies to all three IPA levels
            cut.setIPAAmount(IPAStim::Perception, 100);
            cut.setIPAAmount(IPAStim::Intelligence, 0);
            REQUIRE( cut.perception().intensity() == Catch::Approx(0.5).margin(0.01) );
            REQUIRE( cut.intelligence().intensity() == Catch::Approx(-0.5).margin(0.01) );
        }

        SECTION ("Lowest Adrenaline gives an intensity of -1") {
            setLowestAdrenaline(cut);
            // amount 0, dependency 255 -> -1.
            REQUIRE( cut.adrenaline().intensity() == Catch::Approx(-1.0) );
        }

        SECTION ("The amount chases the effect and the dependency follows it") {
            // No linked mod: V0 periods are 4 ticks (amount) and 20 ticks (dependency).
            cut.initAllLevelsForIPAType(IPAStim::Adrenaline, 128, 128, 128);
            cut.setIPAAmount(IPAStim::Adrenaline, 100);   // effect 255

            elapseIPATime(cut, 3 * MissionScenario::kTickDuration);
            REQUIRE( cut.adrenaline().amount256() == 128 );
            elapseIPATime(cut, MissionScenario::kTickDuration);
            REQUIRE( cut.adrenaline().amount256() == 129 );
            REQUIRE( cut.adrenaline().effect256() == 255 );

            // 20 ticks in, the dependency has moved once.
            elapseIPATime(cut, 16 * MissionScenario::kTickDuration);
            REQUIRE( cut.adrenaline().dependency256() == 129 );
            REQUIRE( cut.adrenaline().amount256() == 133 );
        }

        SECTION ("Amount and dependency drift back to neutral once equal") {
            // Above neutral: both drift down to 0x80, one step per 20 ticks (V0 dep).
            cut.initAllLevelsForIPAType(IPAStim::Adrenaline, 200, 200, 200);
            elapseIPATime(cut, 20 * MissionScenario::kTickDuration);
            REQUIRE( cut.adrenaline().amount256() == 199 );
            REQUIRE( cut.adrenaline().dependency256() == 199 );
            REQUIRE( cut.adrenaline().effect256() == 199 );
            elapseIPATime(cut, 20 * MissionScenario::kTickDuration);
            REQUIRE( cut.adrenaline().amount256() == 198 );

            // Below neutral: both drift up to 0x80.
            cut.initAllLevelsForIPAType(IPAStim::Perception, 50, 50, 50);
            elapseIPATime(cut, 20 * MissionScenario::kTickDuration);
            REQUIRE( cut.perception().amount256() == 51 );
            REQUIRE( cut.perception().dependency256() == 51 );
            REQUIRE( cut.perception().effect256() == 51 );
        }

        SECTION ("The reaction gate follows the Intelligence level") {
            // Original func_318fe: get_person_intelligence(p, 100) > 0.
            REQUIRE_FALSE( cut.reactsToThreats() );

            setHighestIPA(cut, IPAStim::Intelligence);
            REQUIRE( cut.getPersonIntelligence(100) > 0 );
            REQUIRE( cut.reactsToThreats() );

            setLowestIPA(cut, IPAStim::Intelligence);
            REQUIRE_FALSE( cut.reactsToThreats() );
        }

        SECTION ("Neutral IPA keeps the mod baselines") {
            cut.setSpeedToMax();
            REQUIRE( cut.speed() == 50 );
            // A neutral Perception level gives the full shot deviation and no range.
            REQUIRE( accuracyDeviation(cut) == 15 );
            REQUIRE( cut.getPerceptionRange() == 0 );
            REQUIRE( cut.getNumberOfThreatsTracked() == fs_knl::PedInstance::kUnlimitedThreatsTracked );
            REQUIRE_FALSE( cut.reactsToThreats() );
            REQUIRE( cut.getTimeBetweenShoots(&pistol)
                == 50 * static_cast<int>(MissionScenario::kTickDuration) );
            REQUIRE( cut.getScanInterval() == 0 );
            // Original: 50 - get_person_adrenlin(50) ticks, ~14 ms each.
            REQUIRE( cut.getAutonomousReactionDelay()
                == 50 * static_cast<int>(MissionScenario::kTickDuration) );
        }

        SECTION ("The mod versions set the baselines") {
            fs_knl::Mod legsV3("LegsV3", fs_knl::Mod::MOD_LEGS, fs_knl::Mod::MOD_V3, 0, "", 0);
            fs_knl::Mod eyesV3("EyesV3", fs_knl::Mod::MOD_EYES, fs_knl::Mod::MOD_V3, 0, "", 0);
            fs_knl::Mod armsV3("ArmsV3", fs_knl::Mod::MOD_ARMS, fs_knl::Mod::MOD_V3, 0, "", 0);
            fs_knl::Mod brainV3("BrainV3", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&legsV3);
            cut.addMod(&eyesV3);
            cut.addMod(&armsV3);
            cut.addMod(&brainV3);
            cut.setSpeedToMax();
            REQUIRE( cut.speed() == 87 );
            REQUIRE( accuracyDeviation(cut) == 15 );
            // Holds no weapon: the faithful detection range is 0.
            REQUIRE( cut.getPerceptionRange() == 0 );
            REQUIRE( cut.getNumberOfThreatsTracked() == fs_knl::PedInstance::kUnlimitedThreatsTracked );
            REQUIRE_FALSE( cut.reactsToThreats() );
            REQUIRE( cut.getTimeBetweenShoots(&pistol)
                == 50 * static_cast<int>(MissionScenario::kTickDuration) );
            REQUIRE( cut.getScanInterval() == 0 );
            // The autonomous reaction no longer depends on the Brain mod.
            REQUIRE( cut.getAutonomousReactionDelay()
                == 50 * static_cast<int>(MissionScenario::kTickDuration) );
        }

        SECTION ("A full boost doubles larger-is-better capabilities") {
            setHighestAdrenaline(cut);
            setHighestIPA(cut, IPAStim::Perception);
            setHighestIPA(cut, IPAStim::Intelligence);
            cut.setSpeedToMax();
            // 255 maps to 99%, so the x2 is 100 -> 99 for a base of 50.
            REQUIRE( cut.speed() == scaledIPA(50, cut.adrenaline(), true) );
            // The detection range scales the held weapon's range (func_318fe).
            cut.addWeapon(&pistol);
            REQUIRE( cut.getPerceptionRange()
                == perceptionRangeOf(cut, pistolClass.range()) );
            REQUIRE( cut.getNumberOfThreatsTracked()
                == fs_knl::PedInstance::kUnlimitedThreatsTracked );
        }

        SECTION ("A full boost removes the delays") {
            setHighestAdrenaline(cut);
            setHighestIPA(cut, IPAStim::Intelligence);
            REQUIRE( cut.getTimeBetweenShoots(&pistol)
                == std::max(0, 50 - cut.getPersonAdrenaline(50))
                    * static_cast<int>(MissionScenario::kTickDuration) );
            REQUIRE( cut.getScanInterval() == 0 );
            REQUIRE( cut.getAutonomousReactionDelay()
                == std::max(0, 50 - cut.getPersonAdrenaline(50))
                    * static_cast<int>(MissionScenario::kTickDuration) );
        }

        SECTION ("A full drop zeroes larger-is-better capabilities") {
            setLowestAdrenaline(cut);
            setLowestIPA(cut, IPAStim::Perception);
            cut.setSpeedToMax();
            cut.addWeapon(&pistol);
            REQUIRE( cut.speed() == 0 );
            // A perception below the dependency is clamped to 0.
            REQUIRE( cut.getPerceptionRange() == 0 );
        }

        SECTION ("A full drop doubles the delays") {
            setLowestAdrenaline(cut);
            setLowestIPA(cut, IPAStim::Intelligence);
            REQUIRE( cut.getTimeBetweenShoots(&pistol)
                == std::max(0, 50 - cut.getPersonAdrenaline(50))
                    * static_cast<int>(MissionScenario::kTickDuration) );
            REQUIRE( cut.getScanInterval() == 0 );
            REQUIRE( cut.getAutonomousReactionDelay()
                == std::max(0, 50 - cut.getPersonAdrenaline(50))
                    * static_cast<int>(MissionScenario::kTickDuration) );
        }

        SECTION ("A partial boost scales the baseline by the IPA gap") {
            cut.initAllLevelsForIPAType(IPAStim::Perception, 128, 0, 128);
            cut.addWeapon(&pistol);
            REQUIRE( cut.getPerceptionRange()
                == perceptionRangeOf(cut, pistolClass.range()) );
            cut.initAllLevelsForIPAType(IPAStim::Adrenaline, 128, 0, 128);
            cut.setSpeedToMax();
            REQUIRE( cut.speed() == scaledIPA(50, cut.adrenaline(), true) );
        }

        SECTION ("A guard has no perception range and no reaction timer") {
            fs_knl::PedInstance guard(3, nullptr, fs_knl::PedInstance::kPedTypeGuard, false, 50);
            // fn_S_PERSON_GUARD_AREA (0x33120) only scans when a weapon is held,
            // so an unarmed guard detects nothing (the range is 0), and it fires
            // through person_use_weapon without an aim or reaction delay.
            REQUIRE( guard.getPerceptionRange() == 0 );
            REQUIRE( guard.getNumberOfThreatsTracked() == fs_knl::PedInstance::kUnlimitedThreatsTracked );
            REQUIRE( guard.getScanInterval() == 0 );
            REQUIRE( guard.getAutonomousReactionDelay() == 0 );
            setHighestIPA(guard, IPAStim::Intelligence);
            setHighestAdrenaline(guard);
            REQUIRE( guard.getPerceptionRange() == 0 );
            REQUIRE( guard.getNumberOfThreatsTracked() == fs_knl::PedInstance::kUnlimitedThreatsTracked );

            // A civilian's speed does not depend on IPA; its shot deviation does,
            // driven by the Perception level like any other ped.
            civilian.setSpeedToMax();
            REQUIRE( civilian.speed() == 50 );
            REQUIRE( accuracyDeviation(civilian) == 15 );
            setHighestAdrenaline(civilian);
            setHighestIPA(civilian, IPAStim::Perception);
            civilian.setSpeedToMax();
            REQUIRE( civilian.speed() == 50 );
            REQUIRE( accuracyDeviation(civilian) == 15 - civilian.getPersonPerception(15) );
        }

        SECTION ("Detection range is the perception-scaled range of the best held weapon") {
            fs_knl::Weapon uziClass(fs_knl::Weapon::Uzi, config);
            fs_knl::WeaponInstance uzi(&uziClass, 1, nullptr);
            cut.addWeapon(&pistol);
            cut.addWeapon(&uzi);
            cut.selectWeapon(&pistol);
            // Neutral Perception: the range is 0 whatever the weapon and the selection.
            REQUIRE( cut.getDetectionRange() == 0 );

            // With a positive Perception effect, the range comes from the *best*
            // held weapon (choose_best_weapon: Uzi > Pistol), not the selected one.
            cut.initAllLevelsForIPAType(IPAStim::Perception, 255, 0, 255);
            REQUIRE( cut.getDetectionRange() == perceptionRangeOf(cut, uziClass.range()) );
        }

        SECTION ("Enemy agent mission-data IPA scales the held weapon range") {
            fs_knl::PedInstance enemy(3, nullptr, fs_knl::PedInstance::kPedTypeAgent, false, 50);
            enemy.addWeapon(&pistol);
            enemy.initAllLevelsForIPAType(IPAStim::Perception, 192, 0, 192);
            REQUIRE( enemy.getPerceptionRange()
                == perceptionRangeOf(enemy, pistolClass.range()) );
        }

        SECTION ("Chest V1/V2/V3 heal an agent every 128/64/32 ticks") {
            auto tick = [](fs_knl::PedInstance &ped, int n) {
                for (int i = 0; i < n; i++) {
                    ped.updateAllIPA(MissionScenario::kTickDuration);
                }
            };
            auto setup = [](fs_knl::PedInstance &ped, fs_knl::Mod *pChest) {
                // Start health is full so increaseHealth() can raise the current
                // health; the ped is then put below full to observe the tick.
                ped.setStartHealth(fs_knl::PedInstance::kAgentMaxHealth, true);
                ped.setHealth(10);
                // A neutral adrenaline effect keeps the shared counter from wrapping
                // every 8 ticks (adjust_bar_levels).
                ped.initAllLevelsForIPAType(IPAStim::Adrenaline, 128, 128, 128);
                if (pChest != nullptr) {
                    ped.addMod(pChest);
                }
            };
            fs_knl::Mod chestV1("ChestV1", fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_V1, 0, "", 0);
            fs_knl::Mod chestV2("ChestV2", fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_V2, 0, "", 0);
            fs_knl::Mod chestV3("ChestV3", fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_V3, 0, "", 0);

            // No chest: no regeneration.
            fs_knl::PedInstance none(11, nullptr, fs_knl::PedInstance::kPedTypeAgent, true, 50);
            setup(none, nullptr);
            tick(none, 200);
            REQUIRE( none.health() == 10 );

            // Chest V1 heals on the 128th tick.
            fs_knl::PedInstance v1(12, nullptr, fs_knl::PedInstance::kPedTypeAgent, true, 50);
            setup(v1, &chestV1);
            tick(v1, 127);
            REQUIRE( v1.health() == 10 );
            tick(v1, 1);
            REQUIRE( v1.health() == 11 );

            // Chest V2 heals on the 64th tick.
            fs_knl::PedInstance v2(13, nullptr, fs_knl::PedInstance::kPedTypeAgent, true, 50);
            setup(v2, &chestV2);
            tick(v2, 63);
            REQUIRE( v2.health() == 10 );
            tick(v2, 1);
            REQUIRE( v2.health() == 11 );

            // Chest V3 heals on the 32nd tick.
            fs_knl::PedInstance v3(14, nullptr, fs_knl::PedInstance::kPedTypeAgent, true, 50);
            setup(v3, &chestV3);
            tick(v3, 31);
            REQUIRE( v3.health() == 10 );
            tick(v3, 1);
            REQUIRE( v3.health() == 11 );
        }
        SECTION ("Panic Mode pushes all IPA effects to 100") {
            cut.initAllLevelsForIPAType(IPAStim::Adrenaline, 128, 128, 128);
            cut.initAllLevelsForIPAType(IPAStim::Perception, 0, 0, 0);
            cut.initAllLevelsForIPAType(IPAStim::Intelligence, 192, 64, 192);

            cut.triggerPanicMode();

            REQUIRE( cut.adrenaline().effect() == 100 );
            REQUIRE( cut.perception().effect() == 100 );
            REQUIRE( cut.intelligence().effect() == 100 );
            // Amount and dependency are left unchanged
            REQUIRE( cut.adrenaline().amount() == 50 );
            REQUIRE( cut.adrenaline().dependency() == 50 );
            REQUIRE( cut.perception().amount() == 0 );
            REQUIRE( cut.perception().dependency() == 0 );
            REQUIRE( cut.intelligence().amount() == 75 );
            REQUIRE( cut.intelligence().dependency() == 25 );
        }

        SECTION ("IPA levels evolve normally after Panic Mode") {
            cut.initAllLevelsForIPAType(IPAStim::Adrenaline, 128, 128, 128);
            cut.triggerPanicMode();
            REQUIRE( cut.adrenaline().effect256() == 255 );

            // The amount chases the effect on the V0 amount period (4 ticks).
            elapseIPATime(cut, 8 * MissionScenario::kTickDuration);
            REQUIRE( cut.adrenaline().amount256() == 130 );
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

        SECTION ("Shot deviation follows the Perception level, not the mods") {
            // A neutral Perception level gives the full shot deviation.
            REQUIRE( accuracyDeviation(cut) == 15 );

            // The Eyes mod does not change the deviation: the original
            // move_weapons only scales get_person_perception.
            fs_knl::Mod eyesV3("EyesV3", fs_knl::Mod::MOD_EYES, fs_knl::Mod::MOD_V3, 0, "", 0);
            cut.addMod(&eyesV3);
            REQUIRE( accuracyDeviation(cut) == 15 );

            // A positive Perception effect reduces the deviation.
            setHighestIPA(cut, IPAStim::Perception);
            REQUIRE( accuracyDeviation(cut) == 15 - cut.getPersonPerception(15) );
            REQUIRE( accuracyDeviation(cut) < 15 );
        }

        SECTION ("Eyes do not change the deviation of non-agent peds") {

            fs_knl::Mod eyesV3("EyesV3", fs_knl::Mod::MOD_EYES, fs_knl::Mod::MOD_V3, 0, "", 0);
            civilian.addMod(&eyesV3);

            // A neutral Perception level gives the full deviation whatever the type
            REQUIRE( accuracyDeviation(civilian) == 15 );
        }

        SECTION ("The linked mod sets each bar's adjust_bar rate") {
            // No linked mod: V0 periods are 4 ticks (amount) and 20 ticks (dependency).
            fs_knl::PedInstance v0(20, nullptr, fs_knl::PedInstance::kPedTypeAgent, true, 50);
            v0.initAllLevelsForIPAType(IPAStim::Adrenaline, 128, 128, 128);
            v0.setIPAAmount(IPAStim::Adrenaline, 100);   // effect 255
            elapseIPATime(v0, 3 * MissionScenario::kTickDuration);
            REQUIRE( v0.adrenaline().amount256() == 128 );
            elapseIPATime(v0, MissionScenario::kTickDuration);
            REQUIRE( v0.adrenaline().amount256() == 129 );
            REQUIRE( v0.adrenaline().effect256() == 255 );
            elapseIPATime(v0, 16 * MissionScenario::kTickDuration);
            REQUIRE( v0.adrenaline().dependency256() == 129 );

            // The Heart mod drives the adrenaline bar, the Brain mod intelligence and
            // the Eyes mod perception: V3 periods are 40 (amount) and 128 (dependency).
            fs_knl::Mod heartV3("HeartV3", fs_knl::Mod::MOD_HEART, fs_knl::Mod::MOD_V3, 0, "", 0);
            fs_knl::Mod brainV3("BrainV3", fs_knl::Mod::MOD_BRAIN, fs_knl::Mod::MOD_V3, 0, "", 0);
            fs_knl::Mod eyesV3("EyesV3", fs_knl::Mod::MOD_EYES, fs_knl::Mod::MOD_V3, 0, "", 0);
            fs_knl::PedInstance v3(21, nullptr, fs_knl::PedInstance::kPedTypeAgent, true, 50);
            v3.addMod(&heartV3);
            v3.addMod(&brainV3);
            v3.addMod(&eyesV3);
            v3.initAllLevelsForIPAType(IPAStim::Adrenaline, 128, 128, 128);
            v3.initAllLevelsForIPAType(IPAStim::Intelligence, 128, 128, 128);
            v3.initAllLevelsForIPAType(IPAStim::Perception, 128, 128, 128);
            v3.setIPAAmount(IPAStim::Adrenaline, 100);
            v3.setIPAAmount(IPAStim::Intelligence, 100);
            v3.setIPAAmount(IPAStim::Perception, 100);
            elapseIPATime(v3, 39 * MissionScenario::kTickDuration);
            REQUIRE( v3.adrenaline().amount256() == 128 );
            REQUIRE( v3.intelligence().amount256() == 128 );
            REQUIRE( v3.perception().amount256() == 128 );
            elapseIPATime(v3, MissionScenario::kTickDuration);
            REQUIRE( v3.adrenaline().amount256() == 129 );
            REQUIRE( v3.intelligence().amount256() == 129 );
            REQUIRE( v3.perception().amount256() == 129 );
            elapseIPATime(v3, 88 * MissionScenario::kTickDuration);
            REQUIRE( v3.adrenaline().dependency256() == 129 );
            REQUIRE( v3.intelligence().dependency256() == 129 );
            REQUIRE( v3.perception().dependency256() == 129 );
        }
    }
}

TEST_CASE( "Original person stats and state dispatch", "[kernel][ped]" ) {
    SECTION( "get_person_* scales a capability by the level gap" ) {
        // diff == 0 -> no change.
        REQUIRE( fs_knl::PedInstance::getPersonStat(100, 100, 100) == 0 );
        // cur > base -> v * diff / (255 - base).
        REQUIRE( fs_knl::PedInstance::getPersonStat(100, 100, 150) == 32 );
        // cur < base -> v * diff / base.
        REQUIRE( fs_knl::PedInstance::getPersonStat(100, 100, 50) == -50 );
        // base 0 still scales against 255.
        REQUIRE( fs_knl::PedInstance::getPersonStat(100, 0, 50) == 19 );
    }

    SECTION( "the three stat getters use the raw 0..255 levels" ) {
        fs_knl::PedInstance ped(1, nullptr,
            fs_knl::PedInstance::kPedTypeAgent, true, 50);
        ped.initAllLevelsForIPAType(IPAStim::Adrenaline, 255, 128, 255);
        // The raw levels are stored as given (no percentage round-trip).
        REQUIRE( ped.adrenaline().amount256() == 255 );
        REQUIRE( ped.adrenaline().dependency256() == 128 );
        REQUIRE( ped.adrenaline().effect256() == 255 );
        // get_person_* scales by (dependency, effect), not the set amount.
        REQUIRE( ped.getPersonAdrenaline(100)
            == fs_knl::PedInstance::getPersonStat(100, 128, 255) );
        REQUIRE( ped.getPersonIntelligence(100)
            == fs_knl::PedInstance::getPersonStat(100,
                ped.intelligence().dependency256(),
                ped.intelligence().effect256()) );
        REQUIRE( ped.getPersonPerception(100)
            == fs_knl::PedInstance::getPersonStat(100,
                ped.perception().dependency256(),
                ped.perception().effect256()) );
    }

    SECTION( "new_state_person picks the default state" ) {
        fs_knl::PedInstance ped(1, nullptr,
            fs_knl::PedInstance::kPedTypeCivilian, false, 50);
        // No requested state and no persuader/script/walk -> STAND (0x00).
        REQUIRE( ped.newStatePerson() == 0x00 );
        // A requested state different from the current one is kept.
        ped.setNextStatePerson(0x1d);
        REQUIRE( ped.newStatePerson() == 0x1d );
        REQUIRE( ped.currentStatePerson() == 0x1d );
        // Requesting 0 falls back to the default selection (STAND).
        ped.setNextStatePerson(0x00);
        REQUIRE( ped.newStatePerson() == 0x00 );
    }

    SECTION( "get_person_speed takes the legs/weight or the adrenaline path" ) {
        // Agent path with no overload: the speed stat is scaled by Adrenaline.
        REQUIRE( fs_knl::PedInstance::getPersonSpeed(
                0x55, 0x1002, 0, 0, 0, 255) == 0x55 );
        // Agent path with no Adrenaline boost: the delta clamps to 0x10.
        REQUIRE( fs_knl::PedInstance::getPersonSpeed(
                0x55, 0x1002, 0, 0, 128, 128) == 0x10 );
        // Overload reduces the stat before scaling: base = 10000*3 + 1000 - 40000.
        REQUIRE( fs_knl::PedInstance::getPersonSpeed(
                100, 0x1002, 0x18, 40000, 128, 255) == 0x10 );
        // Non-agent path: the adrenaline-scaled arg, clamped to 0x0c.
        REQUIRE( fs_knl::PedInstance::getPersonSpeed(
                0x55, 0, 0, 0, 128, 128) == 0x0c );
        REQUIRE( fs_knl::PedInstance::getPersonSpeed(
                0x55, 0, 0, 0, 0, 255) == 0x55 );
    }

    SECTION( "movementStep applies get_person_speed to the ped" ) {
        fs_knl::PedInstance civilian(1, nullptr,
            fs_knl::PedInstance::kPedTypeCivilian, false, 50);
        // Default speed stat 0x20 with neutral Adrenaline: the delta is 0 and
        // the non-agent floor applies.
        REQUIRE( civilian.movementStep() == 0x0c );
        // A boosted Adrenaline (effect above dependency) scales the speed stat.
        civilian.initAllLevelsForIPAType(IPAStim::Adrenaline, 255, 128, 255);
        REQUIRE( civilian.movementStep()
            == fs_knl::PedInstance::getPersonSpeed(civilian.speedStat(), 0,
                civilian.getLegsModBits(), civilian.weaponsInWeight(),
                civilian.adrenaline().dependency256(),
                civilian.adrenaline().effect256()) );
        REQUIRE( civilian.movementStep() > 0x0c );

        fs_knl::PedInstance agent(2, nullptr,
            fs_knl::PedInstance::kPedTypeAgent, true, 50);
        // Neutral agent with no Legs: the agent floor applies.
        REQUIRE( agent.movementStep() == 0x10 );
    }
}

TEST_CASE( "Shot deviation is the original absolute heading offset", "[kernel][ped][shot]" ) {
    // Original move_weapons (0x3a970): the effect heading is
    // `person[0x1a] + random(dev) - dev/2` in 0..255 angle units, horizontal
    // only, with dev = 15 - get_person_perception(p, 15).
    fs_knl::WorldPoint origin;
    origin.x = 1000; origin.y = 1000; origin.z = 128;
    fs_knl::WorldPoint target;
    target.x = 1512; target.y = 1000; target.z = 128;  // 512 units east (+x)

    // No deviation leaves the aimed point untouched.
    REQUIRE( fs_knl::computeHeadingDeviation(origin, target, 0).equals(target) );

    const int refDist = fs_knl::movement::getRDist(
        target.x - origin.x, target.y - origin.y);
    const int refHeading = fs_knl::movement::getAngle(
        target.x - origin.x, target.y - origin.y);

    for (int dev = 1; dev <= 15; ++dev) {
        for (int i = 0; i < 64; ++i) {
            fs_knl::WorldPoint p = fs_knl::computeHeadingDeviation(origin, target, dev);
            // Horizontal-only deviation: the height is preserved.
            REQUIRE( p.z == target.z );
            // Same distance from the shooter (8.8 fixed-point rotation rounding).
            const int d = fs_knl::movement::getRDist(p.x - origin.x, p.y - origin.y);
            REQUIRE( d <= refDist + 3 );
            REQUIRE( d >= refDist - 3 );
            // The heading moves by at most dev/2 angle units.
            int diff = (fs_knl::movement::getAngle(p.x - origin.x, p.y - origin.y)
                - refHeading + 256) % 256;
            if (diff > 128) {
                diff -= 256;
            }
            REQUIRE( std::abs(diff) <= dev / 2 + 1 );
        }
    }
}

TEST_CASE( "Police GIVE_WARNING uses the original person[0x2c] timer",
        "[kernel][ped]" ) {
    fs_eng::AppContext appCtx;

    fs_knl::PedInstance police(1, nullptr,
        fs_knl::PedInstance::kPedTypePolice, false, 50);
    police.setStartHealth(10, true);

    // Original set_who_shot_me: person[0x2c] = 30 - get_person_adrenlin(30).
    const int expected = 30 - police.getPersonAdrenaline(30);
    REQUIRE( police.getWarningDelayTicks() == expected );

    // The GIVE_WARNING handler counts it down one tick at a time.
    police.setStateTimer(police.getWarningDelayTicks());
    REQUIRE( police.stateTimer() == expected );
    for (int i = 0; i < expected; ++i) {
        police.decrStateTimer();
    }
    REQUIRE( police.stateTimer() == 0 );
}
