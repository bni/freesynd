/*
 *  Revolt - a remaster of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2013, 2024-2026  Benoit Blancard <benblan@users.sourceforge.net>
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
#include <fstream>
#include <sstream>

#include "fs-kernel/model/agent.h"
#include "fs-kernel/model/damage.h"
#include "testcase.h"

void initWeaponConfigFile( ConfigFile &config ) {
    config.add("weapon.1.name", "WEAPON_PISTOL");
    config.add("weapon.1.icon.small", 15);
    config.add("weapon.1.icon.big", 65);
    config.add("weapon.1.cost", 0);
    config.add("weapon.1.ammo.nb", 13);
    config.add("weapon.1.ammo.price", 0);
    config.add("weapon.1.range", 1280);
    config.add("weapon.1.rank", 1);
    config.add("weapon.1.anim", 368);
    config.add("weapon.1.ammopershot", 1);
    config.add("weapon.1.reloadtime", 600);
    config.add("weapon.1.damagerange", 0);
    config.add("weapon.1.shotangle", 5.0);
    config.add("weapon.1.shotaccuracy", 0.9);
    config.add("weapon.1.shotspeed", 0);
    config.add("weapon.1.dmg_per_shot", 2);
    config.add("weapon.1.ammo.impactNb", 1);
    config.add("weapon.1.weight", 1);

    config.add("weapon.2.name", "GAUSS_GUN");
    config.add("weapon.2.icon.small", 15);
    config.add("weapon.2.icon.big", 65);
    config.add("weapon.2.cost", 0);
    config.add("weapon.2.ammo.nb", 13);
    config.add("weapon.2.ammo.price", 0);
    config.add("weapon.2.range", 1280);
    config.add("weapon.2.rank", 1);
    config.add("weapon.2.anim", 368);
    config.add("weapon.2.ammopershot", 1);
    config.add("weapon.2.reloadtime", 600);
    config.add("weapon.2.damagerange", 0);
    config.add("weapon.2.shotangle", 5.0);
    config.add("weapon.2.shotaccuracy", 0.9);
    config.add("weapon.2.shotspeed", 0);
    config.add("weapon.2.dmg_per_shot", 2);
    config.add("weapon.2.ammo.impactNb", 1);
    config.add("weapon.2.weight", 15);

    config.add("weapon.4.name", "WEAPON_UZI");
    config.add("weapon.4.icon.small", 18);
    config.add("weapon.4.icon.big", 68);
    config.add("weapon.4.cost", 750);
    config.add("weapon.4.ammo.nb", 50);
    config.add("weapon.4.ammo.price", 2);
    config.add("weapon.4.range", 1792);
    config.add("weapon.4.rank", 2);
    config.add("weapon.4.anim", 371);
    config.add("weapon.4.ammopershot", 1);
    config.add("weapon.4.reloadtime", 100);
    config.add("weapon.4.damagerange", 0);
    config.add("weapon.4.shotangle", 0.0);
    config.add("weapon.4.shotaccuracy", 0.0);
    config.add("weapon.4.shotspeed", 0);
    config.add("weapon.4.dmg_per_shot", 2);
    config.add("weapon.4.ammo.impactNb", 1);
    config.add("weapon.4.auto.fire_rate", 50);
    config.add("weapon.4.weight", 2);

    config.add("weapon.12.name", "scanner");
    config.add("weapon.12.icon.small", 26);
    config.add("weapon.12.icon.big", 76);
    config.add("weapon.12.cost", 1000);
    config.add("weapon.12.range", 256);
    config.add("weapon.12.anim", 379);
    config.add("weapon.12.reloadtime", 1);
    config.add("weapon.12.weight", 1);

    config.add("weapon.9.name", "WEAPON_SCANNER");
    config.add("weapon.9.icon.small", 23);
    config.add("weapon.9.icon.big", 73);
    config.add("weapon.9.cost", 500);
    config.add("weapon.9.range", 4096);
    config.add("weapon.9.anim", 376);
    config.add("weapon.9.weight", 1);

    config.add("weapon.13.name", "WEAPON_ENERGY_SHIELD");
    config.add("weapon.13.icon.small", 28);
    config.add("weapon.13.icon.big", 78);
    config.add("weapon.13.cost", 8000);
    config.add("weapon.13.ammo.nb", 200);
    config.add("weapon.13.ammo.price", 15);
    config.add("weapon.13.range", 768);
    config.add("weapon.13.anim", 381);
    config.add("weapon.13.ammopershot", 1);
    config.add("weapon.13.auto.fire_rate", 75);
    config.add("weapon.13.ammo.impactNb", 1);
    config.add("weapon.13.weight", 8);
}

bool loadMapFromCsv(const std::string &filepath,
                    fs_eng::TileManager &tileMgr,
                    fs_knl::Map &map) {
    std::ifstream file(filepath);
    if (!file.is_open()) return false;

    int maxX = 0, maxY = 0, maxZ = 0;
    std::string line;

    // Read dimensions from the first non-comment line
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ss(line);
        char sep;
        ss >> maxX >> sep >> maxY >> sep >> maxZ;
        break;
    }
    if (maxX <= 0 || maxY <= 0 || maxZ <= 0) return false;

    int total = maxX * maxY * maxZ;
    fs_eng::Tile **tiles = new fs_eng::Tile*[total];
    // Default every slot to the transparent tile
    for (int i = 0; i < total; i++) {
        tiles[i] = tileMgr.getTile(
            static_cast<uint8_t>(fs_eng::TileManager::kIndexTransparentTile));
    }

    int previousZ = -1;
    int y = 0;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ss(line);
        char sep;
        int z;
        ss >> z >> sep;
        y++;
        if (y < maxY) {
            if (z != previousZ) {
                previousZ = z;
                y = 0;
            }
            for (int x = 0; x < maxX; x++) {
                int tileId;
                ss >> tileId;
                if (x + 1 < maxX || y + 1 < maxY) ss >> sep; // consume comma
                tiles[(y * maxX + x) * maxZ + z] =
                    tileMgr.getTile(static_cast<uint8_t>(tileId));
            }
        }
    }

    map.setTiles(maxX, maxY, maxZ, tiles);
    delete[] tiles;
    return true;
}

MemoryTileManager::MemoryTileManager() : fs_eng::TileManager() {
    // Default transparent tile (kNone — not road, not ped crossing, not road mark)
    tiles_[0]   = new fs_eng::Tile(0,   false, fs_eng::Tile::kNone,        {0, 0});
    // Flat walkable tile
    tiles_[kTileIdGround] = new fs_eng::Tile(kTileIdGround, false, fs_eng::Tile::kGround, {0, 0});
    // Solid wall tile
    tiles_[kTileIdWall] = new fs_eng::Tile(kTileIdWall, false, fs_eng::Tile::kWall, {0, 0});
    // Isometric slope (stairs) tiles
    tiles_[kTileIdSlopeSN] = new fs_eng::Tile(kTileIdSlopeSN, false, fs_eng::Tile::kSlopeSN, {0, 0});
    tiles_[kTileIdSlopeNS] = new fs_eng::Tile(kTileIdSlopeNS, false, fs_eng::Tile::kSlopeNS, {0, 0});
    tiles_[kTileIdSlopeEW] = new fs_eng::Tile(kTileIdSlopeEW, false, fs_eng::Tile::kSlopeEW, {0, 0});
    tiles_[kTileIdSlopeWE] = new fs_eng::Tile(kTileIdSlopeWE, false, fs_eng::Tile::kSlopeWE, {0, 0});
    // Roof tile
    tiles_[kTileIdRoof] = new fs_eng::Tile(kTileIdRoof, false, fs_eng::Tile::kRoof, {0, 0});
    // Train-stop tile
    tiles_[kTileIdTrainStop] = new fs_eng::Tile(kTileIdTrainStop, false, fs_eng::Tile::kTrainStop, {0, 0});
    // Train platform tiles (the raw id is what fn_S_PERSON_WANDER compares)
    tiles_[kTileIdTrainPlatformNS] = new fs_eng::Tile(kTileIdTrainPlatformNS, false, fs_eng::Tile::kGround, {0, 0});
    tiles_[kTileIdTrainPlatformEW] = new fs_eng::Tile(kTileIdTrainPlatformEW, false, fs_eng::Tile::kGround, {0, 0});
    // Road tile (kRoadNtoS id, kRoadSideEW type — isRoad() == true)
    tiles_[kTileIdRoadSideEW] = new fs_eng::Tile(kTileIdRoadSideEW, false, fs_eng::Tile::kRoadSideEW,  {0, 0});
    tiles_[kTileIdRoadSideWE] = new fs_eng::Tile(kTileIdRoadSideWE, false, fs_eng::Tile::kRoadSideWE,  {0, 0});
    tiles_[kTileIdRoadSideSN] = new fs_eng::Tile(kTileIdRoadSideSN, false, fs_eng::Tile::kRoadSideSN,  {0, 0});
    tiles_[kTileIdRoadSideNS] = new fs_eng::Tile(kTileIdRoadSideNS, false, fs_eng::Tile::kRoadSideNS,  {0, 0});
    // Road curve tile (isRoad() == true)
    tiles_[kTileIdRoadCurve] = new fs_eng::Tile(kTileIdRoadCurve, false, fs_eng::Tile::kRoadCurve, {0, 0});
    // Pedestrian crossing tiles (kRoadPedCross type — isRoad() and isPedCrossing() both true)
    tiles_[225] = new fs_eng::Tile(225, false, fs_eng::Tile::kRoadPedCross, {0, 0});
    tiles_[226] = new fs_eng::Tile(226, false, fs_eng::Tile::kRoadPedCross, {0, 0});
    // Road mark separator tiles (kRoadMark type — isRoadMark() == true, isRoad() == false)
    tiles_[100] = new fs_eng::Tile(100, false, fs_eng::Tile::kRoadMark,    {0, 0});
    tiles_[101] = new fs_eng::Tile(101, false, fs_eng::Tile::kRoadMark,    {0, 0});
    tiles_[114] = new fs_eng::Tile(114, false, fs_eng::Tile::kRoadMark,    {0, 0});
    tiles_[115] = new fs_eng::Tile(115, false, fs_eng::Tile::kRoadMark,    {0, 0});
    tiles_[116] = new fs_eng::Tile(116, false, fs_eng::Tile::kRoadMark,    {0, 0});
    tiles_[117] = new fs_eng::Tile(117, false, fs_eng::Tile::kRoadMark,    {0, 0});
}

SilentSoundManager::SilentSoundManager() {
    disabled_ = true;
    audio_ = nullptr;
}

OneFrameAnimationManager::OneFrameAnimationManager() {
    addFrameElement(fs_eng::GameSpriteFrameElement());
    // A frame whose next frame is itself
    addFrame(fs_eng::GameSpriteFrame());
    for (int i = 0; i < kNbAnimations; ++i) {
        addFramesAnimation(0);
    }
}

MissionScenario::ScenarioWeaponManager::ScenarioWeaponManager() {
    ConfigFile conf(TEST_REF_DIR "/weapons.dat");
    const fs_knl::Weapon::WeaponType types[] = {
        fs_knl::Weapon::Persuadatron, fs_knl::Weapon::Pistol, fs_knl::Weapon::Shotgun,
        fs_knl::Weapon::Uzi, fs_knl::Weapon::Scanner, fs_knl::Weapon::MediKit,
        fs_knl::Weapon::Minigun, fs_knl::Weapon::Flamer, fs_knl::Weapon::LongRange,
        fs_knl::Weapon::EnergyShield, fs_knl::Weapon::Laser, fs_knl::Weapon::GaussGun,
        fs_knl::Weapon::AccessCard, fs_knl::Weapon::TimeBomb};
    for (fs_knl::Weapon::WeaponType type : types) {
        all_game_weapons_.push_back(new fs_knl::Weapon(type, conf));
    }
}

MissionScenario::ScenarioModManager::ScenarioModManager() {
    const fs_knl::Mod::EModType types[] = {fs_knl::Mod::MOD_LEGS, fs_knl::Mod::MOD_ARMS,
        fs_knl::Mod::MOD_CHEST, fs_knl::Mod::MOD_HEART, fs_knl::Mod::MOD_EYES, fs_knl::Mod::MOD_BRAIN};
    const fs_knl::Mod::EModVersion versions[] = {fs_knl::Mod::MOD_V1, fs_knl::Mod::MOD_V2, fs_knl::Mod::MOD_V3};
    for (fs_knl::Mod::EModType type : types) {
        for (fs_knl::Mod::EModVersion version : versions) {
            mods_.add(new fs_knl::Mod("TestMod", type, version, 0, "", 0));
        }
    }
}

MissionScenario::ScenarioMissionManager::ScenarioMissionManager(
        fs_eng::TileManager *pTileManager, fs_knl::Mission *pMission) :
        MissionManager(pTileManager) {
    pMission_ = pMission;
}

MissionScenario::ScenarioMissionManager::~ScenarioMissionManager() {
    // The mission belongs to the scenario
    pMission_ = nullptr;
}

MissionScenario::MissionScenario() :
        map_(&tileMgr_, 1), missionMgr_(&tileMgr_, &mission_), nextId_(1) {
    // A flat map : ground tiles under the walk level, transparent tiles above
    const int maxZ = kWalkLevel + 2;
    const int nbTiles = kMapSize * kMapSize * maxZ;
    std::vector<fs_eng::Tile *> tiles(static_cast<size_t>(nbTiles));
    for (int y = 0; y < kMapSize; y++) {
        for (int x = 0; x < kMapSize; x++) {
            for (int z = 0; z < maxZ; z++) {
                tiles[static_cast<size_t>((y * kMapSize + x) * maxZ + z)] = tileMgr_.getTile(
                    z < kWalkLevel ? MemoryTileManager::kTileIdGround
                                   : static_cast<uint8_t>(fs_eng::TileManager::kIndexTransparentTile));
            }
        }
    }
    map_.setTiles(kMapSize, kMapSize, maxZ, tiles.data());

    mission_.init(&map_);
    mission_.buildNavigationGraph();
}

MissionScenario::~MissionScenario() {
    // Weapons on the ground belong to the mission, weapons in hands to the scenario
    for (size_t i = 0; i < mission_.numPeds(); i++) {
        fs_knl::PedInstance *pPed = mission_.ped(i);
        while (pPed->numWeapons() > 0) {
            delete pPed->removeWeaponAtIndex(0);
        }
    }
}

fs_knl::PedInstance *MissionScenario::createPed(fs_knl::PedInstance::PedType type, bool isOurAgent,
        int tx, int ty) {
    fs_knl::PedInstance *pPed =
        new fs_knl::PedInstance(nextId_++, &map_, type, isOurAgent, pedMgr_.getDefaultSpeed(type));
    // Agents have their own set of animations, the others' animations are all alike here
    pPed->setAnimations(type == fs_knl::PedInstance::kPedTypeAgent ? 1 : 0);
    pPed->setStartHealth(isOurAgent ? fs_knl::PedInstance::kAgentMaxHealth : 2, true);
    pPed->goToState(fs_knl::kPedActionStateStanding, true);
    pPed->setSize(32, 32, 256);
    pPed->setPosition(fs_knl::TilePoint(tx, ty, kWalkLevel));
    // Faithful detection needs a non-neutral Perception level: the original
    // get_person_perception scales the held weapon's range by the IPA effect.
    // Adrenaline and Intelligence stay neutral so the "no drug" timing tests keep
    // their baseline and a passive target never auto-engages; autonomy tests set
    // Intelligence explicitly through addAgentWithBrain().
    pPed->initAllLevelsForIPAType(IPAStim::Perception,
        kTestIPAAmount, kTestIPADependency, kTestIPAEffect);
    mission_.addPed(pPed);
    return pPed;
}

fs_knl::PedInstance *MissionScenario::addPlayerAgent(int tx, int ty) {
    fs_knl::Squad *pSquad = mission_.getSquad();
    // Behaviours expect the player's agents to be the first peds of the mission
    REQUIRE( mission_.numPeds() == pSquad->size() );

    fs_knl::PedInstance *pPed = createPed(fs_knl::PedInstance::kPedTypeAgent, true, tx, ty);
    fs_knl::Agent agent("TestAgent", true);
    pedMgr_.initPedByType(pPed, &agent, kPlayerGroupId, 0xFFFF);
    pSquad->setMember(pSquad->size(), pPed);
    return pPed;
}

fs_knl::PedInstance *MissionScenario::addPed(fs_knl::PedInstance::PedType type, int tx, int ty) {
    fs_knl::PedInstance *pPed = createPed(type, false, tx, ty);
    pedMgr_.initPedByType(pPed, nullptr, kPlayerGroupId, 0xFFFF);
    return pPed;
}

fs_knl::PedInstance *MissionScenario::addPersuadedPed(fs_knl::PedInstance::PedType type, int tx, int ty,
        fs_knl::PedInstance *pPersuader) {
    fs_knl::PedInstance *pPed = addPed(type, tx, ty);
    persuade(pPed, pPersuader);
    return pPed;
}

void MissionScenario::persuade(fs_knl::PedInstance *pPed, fs_knl::PedInstance *pPersuader) {
    fs_knl::DamageToInflict dmg;
    dmg.dtype = fs_knl::kDmgTypePersuasion;
    dmg.d_owner = pPersuader;
    pPed->insertHitAction(dmg);
    // Persuasion lasts until the end of the persuasion animation
    for (int i = 0; i < kMaxTicksToPersuade && !pPed->isPersuaded(); i++) {
        advance(kTickDuration);
    }
    REQUIRE( pPed->isPersuaded() );
}

fs_knl::GenericCar *MissionScenario::addCar(int tx, int ty) {
    fs_knl::GenericCar *pCar = new fs_knl::GenericCar(nextId_++, fs_knl::Vehicle::kVehicleTypeRegularCar, &map_, 100);
    pCar->setPosition(fs_knl::TilePoint(tx, ty, kWalkLevel));
    mission_.addVehicle(pCar);
    return pCar;
}

fs_knl::Mod *MissionScenario::mod(fs_knl::Mod::EModType type, fs_knl::Mod::EModVersion version) {
    return modMgr_.getMod(type, version);
}

fs_knl::WeaponInstance *MissionScenario::giveWeapon(fs_knl::PedInstance *pPed,
        fs_knl::Weapon::WeaponType type, int remainingAmmo) {
    fs_knl::WeaponInstance *pWeapon =
        new fs_knl::WeaponInstance(weaponMgr_.getWeapon(type), nextId_++, &map_, remainingAmmo);
    pPed->addWeapon(pWeapon);
    pWeapon->setOwner(pPed);
    pPed->selectWeapon(pWeapon);
    return pWeapon;
}

void MissionScenario::advance(uint32_t duration) {
    for (uint32_t elapsed = 0; elapsed < duration; elapsed += kTickDuration) {
        fs_knl::Squad *pSquad = mission_.getSquad();
        for (auto it = pSquad->alive_begin(); it != pSquad->alive_end(); ++it) {
            (*it)->updateAllIPA(kTickDuration);
        }
        mission_.handleTick(kTickDuration, kTickDuration);
    }
}

void MissionScenario::addWall(int tx, int ty, int tz) {
    map_.patchMap(tx, ty, tz, MemoryTileManager::kTileIdWall);
    mission_.buildNavigationGraph();
}

void MissionScenario::patchTile(int tx, int ty, int tz, uint8_t tileId) {
    map_.patchMap(tx, ty, tz, tileId);
}

void MissionScenario::hit(fs_knl::PedInstance *pTarget, fs_knl::PedInstance *pShooter) {
    fs_knl::WeaponInstance *pWeapon = pShooter->selectedWeapon();
    REQUIRE( pWeapon != nullptr );

    fs_knl::DamageToInflict dmg;
    dmg.pWeapon = pWeapon;
    dmg.dtype = pWeapon->getClass()->dmgType();
    dmg.dvalue = pWeapon->getClass()->damagePerShot();
    dmg.range = pWeapon->getClass()->range();
    dmg.ddir = -1;
    dmg.d_owner = pShooter;
    dmg.originLocW.convertFromTilePoint(pShooter->position());
    // the weapon is located at half the size of the shooter
    dmg.originLocW.z += pShooter->sizeZ() >> 1;
    dmg.aimedLocW.convertFromTilePoint(pTarget->position());
    pTarget->handleHit(dmg);
}

TEST_CASE( "1: All test cases reside in other .cpp files (empty)", "[multi-file:1]" ) {
}