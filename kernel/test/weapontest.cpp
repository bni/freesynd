/*
 *  FreeSynd - a remake of the classic Bullfrog game "Syndicate".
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

#include "fs-kernel/model/weapon.h"
#include "fs-engine/appcontext.h"

#include "testcase.h"

TEST_CASE( "WeaponInstance", "[kernel][weapon]" ) {
    fs_eng::AppContext appCtx;
    ConfigFile config;
    initWeaponConfigFile(config);
    fs_knl::Weapon energyClass(fs_knl::Weapon::EnergyShield, config);

    // weapon.13.auto.fire_rate=75, weapon.13.ammopershot=1, weapon.13.ammo.nb=200
    REQUIRE( energyClass.fireRate() == 75 );
    REQUIRE( energyClass.ammoPerShot() == 1 );

    SECTION( "consumeAmmoForEnergyShield" ) {
        SECTION( "Should not consume ammo before fireRate is elapsed" ) {
            fs_knl::WeaponInstance shield(&energyClass, 0, nullptr);

            REQUIRE_FALSE( shield.consumeAmmoForEnergyShield(50) );

            REQUIRE( shield.ammoRemaining() == 200 );
        }

        SECTION( "Should consume one shot of ammo once fireRate is elapsed" ) {
            fs_knl::WeaponInstance shield(&energyClass, 0, nullptr);

            shield.consumeAmmoForEnergyShield(50);
            REQUIRE_FALSE( shield.consumeAmmoForEnergyShield(30) );

            REQUIRE( shield.ammoRemaining() == 199 );
        }

        SECTION( "Should consume at most one shot of ammo per call, however large elapsed is" ) {
            fs_knl::WeaponInstance shield(&energyClass, 0, nullptr);

            REQUIRE_FALSE( shield.consumeAmmoForEnergyShield(1000) );

            REQUIRE( shield.ammoRemaining() == 199 );
        }

        SECTION( "Should return true once ammo is depleted" ) {
            fs_knl::WeaponInstance shield(&energyClass, 0, nullptr, 1);

            REQUIRE( shield.consumeAmmoForEnergyShield(80) );

            REQUIRE( shield.ammoRemaining() == 0 );
        }

        SECTION( "Should keep returning true and not go negative once ammo is depleted" ) {
            fs_knl::WeaponInstance shield(&energyClass, 0, nullptr, 1);
            shield.consumeAmmoForEnergyShield(80);

            REQUIRE( shield.consumeAmmoForEnergyShield(80) );

            REQUIRE( shield.ammoRemaining() == 0 );
        }
    }
}

TEST_CASE( "WeaponInstance::handleHit", "[kernel][weapon]" ) {
    fs_eng::AppContext appCtx;
    ConfigFile config;
    initWeaponConfigFile(config);
    fs_knl::Weapon pistolClass(fs_knl::Weapon::Pistol, config);

    SECTION( "combat damage destroys a weapon on the ground" ) {
        fs_knl::WeaponInstance pistol(&pistolClass, 0, nullptr);
        REQUIRE( pistol.health() > 0 );

        fs_knl::DamageToInflict dmg;
        dmg.dtype = fs_knl::kDmgTypeBullet;
        dmg.d_owner = nullptr;
        dmg.pWeapon = nullptr;

        pistol.handleHit(dmg);
        REQUIRE( pistol.health() <= 0 );
    }

    SECTION( "persuasion does not destroy a weapon on the ground" ) {
        fs_knl::WeaponInstance pistol(&pistolClass, 0, nullptr);

        fs_knl::DamageToInflict dmg;
        dmg.dtype = fs_knl::kDmgTypePersuasion;
        dmg.d_owner = nullptr;
        dmg.pWeapon = nullptr;

        pistol.handleHit(dmg);
        REQUIRE( pistol.health() > 0 );
    }
}

TEST_CASE( "Weapon handling class", "[kernel][weapon]" ) {
    fs_eng::AppContext appCtx;
    ConfigFile refConfig(TEST_REF_DIR "/weapons.dat");

    SECTION( "Should read the handling class of each shooting weapon from the reference data" ) {
        REQUIRE( fs_knl::Weapon(fs_knl::Weapon::Pistol, refConfig).handlingClass() == fs_knl::Weapon::kHandlingLight );
        REQUIRE( fs_knl::Weapon(fs_knl::Weapon::Uzi, refConfig).handlingClass() == fs_knl::Weapon::kHandlingLight );
        REQUIRE( fs_knl::Weapon(fs_knl::Weapon::Shotgun, refConfig).handlingClass() == fs_knl::Weapon::kHandlingMedium );
        REQUIRE( fs_knl::Weapon(fs_knl::Weapon::Flamer, refConfig).handlingClass() == fs_knl::Weapon::kHandlingMedium );
        REQUIRE( fs_knl::Weapon(fs_knl::Weapon::LongRange, refConfig).handlingClass() == fs_knl::Weapon::kHandlingMedium );
        REQUIRE( fs_knl::Weapon(fs_knl::Weapon::Minigun, refConfig).handlingClass() == fs_knl::Weapon::kHandlingHeavy );
        REQUIRE( fs_knl::Weapon(fs_knl::Weapon::Laser, refConfig).handlingClass() == fs_knl::Weapon::kHandlingHeavy );
        REQUIRE( fs_knl::Weapon(fs_knl::Weapon::GaussGun, refConfig).handlingClass() == fs_knl::Weapon::kHandlingHeavy );
    }

    SECTION( "Should give no handling class to a weapon that does not shoot" ) {
        REQUIRE( fs_knl::Weapon(fs_knl::Weapon::Scanner, refConfig).handlingClass() == fs_knl::Weapon::kHandlingNone );
        REQUIRE( fs_knl::Weapon(fs_knl::Weapon::Persuadatron, refConfig).handlingClass() == fs_knl::Weapon::kHandlingNone );
    }

    SECTION( "Should give the aiming factor of each handling class" ) {
        REQUIRE( fs_knl::Weapon(fs_knl::Weapon::Pistol, refConfig).aimingFactor() == 1.0f );
        REQUIRE( fs_knl::Weapon(fs_knl::Weapon::Shotgun, refConfig).aimingFactor() == 1.5f );
        REQUIRE( fs_knl::Weapon(fs_knl::Weapon::Minigun, refConfig).aimingFactor() == 2.0f );
    }

    SECTION( "Should take the handling class from the weapon data, whatever the weapon type" ) {
        ConfigFile config;
        initWeaponConfigFile(config);
        config.add("weapon.1.handling", "heavy");

        fs_knl::Weapon pistol(fs_knl::Weapon::Pistol, config);

        REQUIRE( pistol.handlingClass() == fs_knl::Weapon::kHandlingHeavy );
        REQUIRE( pistol.aimingFactor() == 2.0f );
    }
}
