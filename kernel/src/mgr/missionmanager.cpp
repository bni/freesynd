/*
 *  Revolt - a remaster of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2005  Stuart Binge  <skbinge@gmail.com>
 *   Copyright (C) 2005  Joost Peters  <joostp@users.sourceforge.net>
 *   Copyright (C) 2006  Trent Waddington <qg@biodome.org>
 *   Copyright (C) 2024-2025  Benoit Blancard <benblan@users.sourceforge.net>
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

#include "fs-kernel/mgr/missionmanager.h"

#include <format>

#include "fs-engine/appcontext.h"
#include "fs-utils/io/file.h"
#include "fs-utils/log/log.h"
#include "fs-utils/misc/random.h"
#include "fs-kernel/ia/cpai.h"
#include "fs-kernel/model/missionbriefing.h"
#include "fs-kernel/model/objectivedesc.h"
#include "fs-kernel/model/vehicle.h"
#include "fs-kernel/model/train.h"
#include "fs-kernel/model/squad.h"
#include "fs-kernel/model/mission.h"
#include "fs-kernel/mgr/pedmanager.h"
#include "fs-kernel/mgr/weaponmanager.h"

namespace fs_knl {

/*!
 * Offset in the game data from the start to find the scenario section.
 */
const uint32_t kScenarioOffset = 97128;
//! Pattern for filename for mission briefing
//constexpr std::string kFileMissionPattern = "miss{}{:02}.dat";
//! Pattern for filename for mission game
//constexpr std::string kFileGamePattern = "game{:02}.dat";

class LoadMissionException : public std::exception
{
public:
    LoadMissionException( const char * Msg )
    {
        this->msg = Msg;
    }

    virtual ~LoadMissionException() throw()
    {

    }

    virtual const char * what() const throw()
    {
        return this->msg.c_str();
    }

private:
    std::string msg;
};

MissionManager::MissionManager(fs_eng::TileManager *pTileManager) : mapManager_(pTileManager) {
    pMission_ = nullptr;
}

/*!
 * Loads the briefing for the given mission id.
 * \param n Mission id
 * \return NULL if mission could not be loaded
 */
MissionBriefing *MissionManager::loadBriefing(int n) {
    std::string filename;
    // Briefing file depends on the current language
    switch(g_Ctx.currLanguage()) {
        case fs_eng::ENGLISH:
            filename = std::format("miss{}{:02}.dat", "", n);
            break;
        case fs_eng::FRENCH:
            filename = std::format("miss{}{:02}.dat", "1", n);
            break;
        case fs_eng::ITALIAN:
            filename = std::format("miss{}{:02}.dat", "2", n);
            break;
        case fs_eng::GERMAN:
            filename = std::format("miss{}{:02}.dat", "3", n);
            break;
    }
    size_t size;
    uint8_t *data = fs_utl::File::loadOriginalFile(filename, size);
    if (data == nullptr) {
        return nullptr;
    }

    // Create Briefing
    auto p_mb = new MissionBriefing();
    // Loads briefing text
    if (!p_mb->loadBriefing(data, size)) {
        delete[] data;
        delete p_mb;
        return nullptr;
    }
    delete[] data;

    // Loads the mission to get the minimap
    LevelData::LevelDataAll level_data;
    if (load_level_data(n, level_data)) {
        Map *p_map = mapManager_.getMap(level_data.mapinfos);
        if (p_map == nullptr) {
            delete p_mb;
            return nullptr;
        }
        p_mb->init_minimap(p_map, level_data);
    } else {
        delete p_mb;
        return nullptr;
    }

    return p_mb;
}

#define copydata(x, y) memcpy(&level_data.x, data + y, sizeof(level_data.x))

/*!
 * Loads a mission.
 * \param n Mission id.
 * \return NULL if Mission could not be loaded.
 */
Mission *MissionManager::loadMission(int missionId, int paletteId)
{
    LOG(Log::k_FLG_IO, "MissionManager", "loadMission()", ("loading mission %i", missionId));

    // Initialize LevelData structure from data read in file
    LevelData::LevelDataAll level_data;
    if (load_level_data(missionId, level_data)) {
        // The original reads the 16-bit RNG seed from the level file: it is the
        // first word of the decompressed file (level__Seed == LevelDataAll+0).
        uint16_t seed = static_cast<uint16_t>(level_data.u01.unkn10[0])
            | (static_cast<uint16_t>(level_data.u01.unkn10[1]) << 8);
        fs_utl::Random::seed(seed);

        pMission_ = create_mission(level_data);

        if (pMission_) {
            if (pMission_->buildNavigationGraph()) {
                if (mapManager_.loadPalette(paletteId)) {
                    return pMission_;
                }   
            }
        }
    }
    destroyMission();
    return nullptr;
}

void MissionManager::destroyMission() {
    if (pMission_) {
        LOG(Log::k_FLG_IO, "MissionManager", "destroyMission()", ("destroy mission"));
        delete pMission_;
        pMission_ = nullptr;
    }
}

/*!
 * Creates a Mission object from the LevelDataAll structure and fills the overlay for the
 * briefing minimap.
 */
bool MissionManager::load_level_data(int n, LevelData::LevelDataAll &level_data) {
    size_t size;

    std::string filename = std::format("game{:02}.dat", n);
    LOG(Log::k_FLG_IO, "MissionManager", "load_level_data()", ("Loading file %s", filename.c_str()));
    uint8_t *data = fs_utl::File::loadOriginalFile(filename, size);
    if (data == nullptr) {
        return false;
    }

#if 1
    hackMissions(n, data);
#endif

    // Initialize LevelData structure from data read in file
    memset(&level_data, 0, sizeof(level_data));
    copydata(u01, 0);
    copydata(map, 6);
    copydata(offset_ref, 32774);
    copydata(people, 32776);
    copydata(cars, 56328);
    copydata(statics, 59016);
    copydata(weapons, 71016);
    copydata(sfx, 89448);
    copydata(scenarios, 97128);
    copydata(u09, 113512);
    copydata(mapinfos, 113960);
    copydata(objectives, 113974);
    copydata(u11, 114058);

    return true;
}

/*!
 *
 */
void MissionManager::hackMissions(int missionId, uint8_t *data) {
    if (missionId == 1) { // Western Europe
        hackScenarioLocation(data, 440, kScenarioAttTileZ, 2);  // Ped 8
    } else if (missionId == 2) { // Far east
        // Change the second destination of the car for ped #40
        // because in original it is not walkable
        uint8_t *scen_start = data + kScenarioOffset + 8 * 57;
        scen_start[5] = 86; // change only the ty coord
        // Same for ped #42
        scen_start = data + kScenarioOffset + 8 * 55;
        scen_start[5] = 86; // change only the ty coord
        // Same for ped #44
        scen_start = data + kScenarioOffset + 8 * 45;
        scen_start[5] = 96; // change only the ty coord
        // Same for ped #45
        scen_start = data + kScenarioOffset + 8 * 59;
        scen_start[4] = 114; // change only the tx coord
        // Same for ped #46
        scen_start = data + kScenarioOffset + 8 * 63;
        scen_start[4] = 110; // change only the tx coord
    } else if (missionId == 6) { // Iraq
        // Change the second destination of the car 14 for ped 146
        hackScenarioLocation(data, 384, kScenarioAttTileX, 90);
        hackScenarioLocation(data, 384, kScenarioAttTileZ, 6);
        // Change the second destination of the car 15 for ped 148
        hackScenarioLocation(data, 400, kScenarioAttTileY, 54);
        hackScenarioLocation(data, 400, kScenarioAttTileZ, 6);
        // Change the second destination of the car 16 for ped 171
        hackScenarioLocation(data, 416, kScenarioAttTileY, 54);
        hackScenarioLocation(data, 416, kScenarioAttTileZ, 6);
        // Change the second destination of the car 17 for ped 166
        hackScenarioLocation(data, 432, kScenarioAttTileX, 94);
        hackScenarioLocation(data, 432, kScenarioAttTileZ, 6);
        // Change the second destination of the car 18 for ped 159
        hackScenarioLocation(data, 448, kScenarioAttTileX, 130);
        hackScenarioLocation(data, 448, kScenarioAttTileZ, 6);
        // Change the second destination of the car 9 for ped 143
        hackScenarioLocation(data, 368, kScenarioAttTileY, 50);
        // Change the second destination of the car 11 for ped 131
        hackScenarioLocation(data, 296, kScenarioAttTileX, 200);
    } else if (missionId == 10) { // Western Europe
        // Change the second destination of the car for ped #168
        // as in original scenario that destination seems non walkable
        uint8_t *scen_start = data + kScenarioOffset + 8 * 8;
        scen_start[4] = 74;
        scen_start[5] = 120;
        scen_start[6] = 2;
    } else if (missionId == 22) { // Siberia
        // Change destination of second action for ped #192 (police)
        // because in original it is not walkable
        uint8_t *scen_start = data + kScenarioOffset + 8 * 7;
        scen_start[5] = 120;
        scen_start[6] = 3;
    } else if (missionId == 40) { // Kenya
        // adding additional walking points to scenarios
        uint8_t *scen_start = data + kScenarioOffset + 8 * 86;
        // coord offsets changing for next point
        scen_start[4] = (scen_start[4] & 0xFE) | 1;
        scen_start[5] = scen_start[5] & 0xFE;

        scen_start = data + kScenarioOffset + 8 * 87;
        fs_utl::WRITE_LE_UINT16(scen_start, 90 * 8);
        scen_start = data + kScenarioOffset + 8 * 90;
        fs_utl::WRITE_LE_UINT16(scen_start, 91 *8);
        scen_start += 4;
        // coords x = 72,ox = 128, y = 32, oy = 128, z = 2
        scen_start[0] = (72 << 1) | 1;
        scen_start[1] = (32 << 1) | 1;
        // type 1 = reach location
        scen_start[3] = 1;

        scen_start += 4;
        fs_utl::WRITE_LE_UINT16(scen_start, 92 *8);
        scen_start += 4;
        // coords x = 61,ox = 0, y = 32, oy = 0, z = 2
        scen_start[0] = (62 << 1) | 1;
        scen_start[1] = (57 << 1) | 1;
        // type 1 = reach location
        scen_start[3] = 1;

        scen_start += 4;
        fs_utl::WRITE_LE_UINT16(scen_start, 88 *8);
        scen_start += 4;
        // coords x = 42,ox = 0, y = 59, oy = 0, z = 2
        scen_start[0] = (42 << 1) | 1;
        scen_start[1] = 59 << 1;
        // type 1 = reach location
        scen_start[3] = 1;
    }
}

/*!
 * Change an attribut of a scenario
 * @param data Level data
 * @param offset Offset of the scenario to hack
 * @param coord The type of attribute to change
 * @param newCoord The new value
 */
void MissionManager::hackScenarioLocation(uint8_t *data, int offset, ScenarioAttribute coord, uint8_t newCoord) {
    uint8_t *scen_start = data + kScenarioOffset + offset;
    scen_start[coord] = newCoord;
}

void MissionManager::createComputerPlayers(const LevelData::LevelDataAll &level_data,
        DataIndex &di, Mission *pMission) {
    // The original level data stores the computer-player configuration at
    // u11+24 and the objective list (128 x 15 bytes) at u11+32.
    const uint8_t *u11 = level_data.u11.unkn10;

    pMission->cpManager().setConfig(u11[24], u11[25], u11[26], u11[27]);
    pMission->cpManager().setLevelFlags(u11[30], u11[31], u11[28] != 0, u11[29] != 0);

    auto readI16 = [](const uint8_t *p) {
        return static_cast<int16_t>(static_cast<uint16_t>(p[0]) |
                                    (static_cast<uint16_t>(p[1]) << 8));
    };

    std::vector<CPObjective> objectives;
    objectives.reserve(CPObjectiveList::kMaxObjectives);
    const uint8_t *objData = u11 + 32;
    for (int i = 0; i < CPObjectiveList::kMaxObjectives; ++i) {
        const uint8_t *o = objData + i * 15;
        CPObjective obj;
        obj.unkn0 = o[0];
        obj.unkn1 = o[1];
        obj.next = readI16(o + 2);
        obj.flag4 = o[4];
        obj.owner = o[5];
        obj.flags = o[6];
        obj.type = o[7];
        obj.stepType = o[8];
        obj.x = readI16(o + 9);
        obj.y = readI16(o + 11);
        obj.z = readI16(o + 13);
        objectives.push_back(obj);
    }
    pMission->cpManager().setObjectives(CPObjectiveList(std::move(objectives)));

    // Resolve the original "thing" indices (the offsets used by level__People
    // and level__Cars) to the mission objects, so CPSetupNewObjective types
    // 8..10 can store a real target (see re/docs/07-cp-ai.md).
    std::unordered_map<int16_t, PedInstance *> pedTargets;
    for (int i = 0; i < 256; ++i) {
        if (di.pindx[i] != 0xFFFF) {
            pedTargets[static_cast<int16_t>(2 + i * 92)] = pMission->ped(di.pindx[i]);
        }
    }
    std::unordered_map<int16_t, Vehicle *> vehicleTargets;
    for (int i = 0; i < 64; ++i) {
        if (di.vindx[i] != 0xFFFF) {
            vehicleTargets[static_cast<int16_t>(0x5C02 + i * 42)] =
                pMission->vehicle(di.vindx[i]);
        }
    }
    pMission->cpManager().setTargets(std::move(pedTargets), std::move(vehicleTargets));

    // Weapon thing indices (level__Weapons offsets) for the equipment
    // objectives and CPDoIOwnWeapon.
    std::unordered_map<int16_t, WeaponInstance *> weaponTargets;
    for (int i = 0; i < 512; ++i) {
        if (di.weapons[i] != nullptr) {
            weaponTargets[static_cast<int16_t>(0x9562 + i * 36)] = di.weapons[i];
        }
    }
    pMission->cpManager().setWeaponTargets(std::move(weaponTargets));

    // The runtime `level__Objectives` the type-4 CP objective works on. Its
    // state starts as the objective type from the level data.
    std::vector<CPMissionObjective> missionObjectives;
    for (int i = 0; i < 6; ++i) {
        const LevelData::Objectives &o = level_data.objectives[i];
        CPMissionObjective obj;
        uint16_t type = fs_utl::READ_LE_UINT16(o.type);
        obj.active = type != 0;
        obj.state = static_cast<uint8_t>(type);
        obj.target = static_cast<int16_t>(fs_utl::READ_LE_UINT16(o.offset));
        obj.x = fs_utl::READ_LE_INT16(o.mapposx);
        obj.y = fs_utl::READ_LE_INT16(o.mapposy);
        obj.z = fs_utl::READ_LE_INT16(o.mapposz);
        missionObjectives.push_back(obj);
    }
    pMission->cpManager().setMissionObjectives(std::move(missionObjectives));
}

void MissionManager::exportMissionData(LevelData::LevelDataAll &level_data, Mission *pMission) {

#if 0
    // for hacking vehicles data
    char nameSv[256];
    sprintf(nameSv, "vehicles%02X.hex", pMission->mapId());
    FILE *staticsFv = fopen(nameSv,"wb");
    if (staticsFv) {
        fwrite(level_data.cars, 1, 42*64, staticsFv);
        fclose(staticsFv);
    }
#endif

#if 0
    // for hacking map data
    char nameSmap[256];
    sprintf(nameSmap, "map%02X.hex", pMission->mapId());
    FILE *staticsFmap = fopen(nameSmap,"wb");
    if (staticsFmap) {
        fwrite(level_data.map.objs, 1, 32768, staticsFmap);
        fclose(staticsFmap);
    }

#endif

#if 0
    // for hacking statics data
    char nameSs[256];
    sprintf(nameSs, "statics%02X.hex", pMission->mapId());
    FILE *staticsFs = fopen(nameSs,"wb");
    if (staticsFs) {
        fwrite(level_data.statics, 1, 12000, staticsFs);
        fclose(staticsFs);
    }
#endif

#if 0
    // for hacking weapons data
    char nameSw[256];
    sprintf(nameSw, "weapons%02X.hex", pMission->mapId());
    FILE *staticsFw = fopen(nameSw,"wb");
    if (staticsFw) {
        fwrite(level_data.weapons, 1, 36*512, staticsFw);
        fclose(staticsFw);
    }
#endif

#if 0
    // for hacking objectives data
    char nameSo[256];
    sprintf(nameSo, "obj%02X.hex", pMission->mapId());
    FILE *staticsFo = fopen(nameSo,"wb");
    if (staticsFo) {
        fwrite(level_data.objectives, 1, 140, staticsFo);
        fclose(staticsFo);
    }
#endif

#if 0
    // for hacking scenarios data
    char nameSss[256];
    sprintf(nameSss, "scenarios%02X.hex", pMission->mapId());
    FILE *staticsFss = fopen(nameSss,"wb");
    if (staticsFss) {
        fwrite(level_data.scenarios, 1, 2048 * 8, staticsFss);
        fclose(staticsFss);
    }
#endif
}

/*!
 * Creates a Mission object from the LevelDataAll structure.
 */
Mission * MissionManager::create_mission(LevelData::LevelDataAll &level_data) {
    Map *pMap = mapManager_.getMap(level_data.mapinfos);
    if (pMap == nullptr) {
        return nullptr;
    }

    auto p_mission = new Mission();

    // Init indexes
    DataIndex di;
    memset(di.vindx, 0xFF, 2*64);
    memset(di.pindx, 0xFF, 2*256);
    memset(di.driverindx, 0xFF, 2*256);


    try {
        if (!p_mission->init(pMap)) {
            FSERR(Log::k_FLG_GAME, "MissionManager", "loadMission", ("Failed to load mission : init failed\n"));
            return nullptr;
        }
        LOG(Log::k_FLG_GAME, "MissionManager", "create_mission", ("Vehicles creation"));
        createVehicles(level_data, di, p_mission);

        LOG(Log::k_FLG_GAME, "MissionManager", "create_mission", ("Peds creation"));
        createPeds(level_data, di, p_mission);

        LOG(Log::k_FLG_GAME, "MissionManager", "create_mission", ("Static creation"));
        for (uint16_t i = 0; i < 400; i++) {
            LevelData::Statics & sref = level_data.statics[i];
            if(sref.desc == 0)
                continue;
            auto s = Static::loadInstance((uint8_t *) & sref, i, p_mission->map());
            if (s) {
                p_mission->addStatic(std::unique_ptr<Static>(s));
            }
        }

        LOG(Log::k_FLG_GAME, "MissionManager", "create_mission", ("Weapons creation"));
        createWeapons(level_data, di, p_mission);

        LOG(Log::k_FLG_GAME, "MissionManager", "create_mission", ("Objectives creation"));
        createObjectives(level_data, di, p_mission);

        LOG(Log::k_FLG_GAME, "MissionManager", "create_mission", ("Computer players creation"));
        createComputerPlayers(level_data, di, p_mission);

#ifdef SHOW_SCENARIOS_DEBUG
    for (uint16 i = 1; i < 2047; i++) {
        LevelData::Scenarios & scenario = level_data.scenarios[i];
        if (scenario.type == 0)
            break;
        else {
            printf("num %i\n", i);
            printf("next %i\n", READ_LE_INT16(scenario.next) / 8);
            printf("object offset 0x%X\n", READ_LE_INT16(scenario.offset_object));
            printf("x = %i, y = %i, z = %i\n",
                   scenario.tilex >> 1,
                   scenario.tiley >> 1,
                   scenario.tilez);
            printf("type = %i\n\n", scenario.type);
        }
    }
#endif

        // adding visual markers(arrow + 1,2,3,4) above our agents
        // availiable/selected on screen
        p_mission->addSfxObject(std::make_unique<SFXObject>(p_mission->map(), SFXObject::sfxt_SelArrow, false));
        p_mission->addSfxObject(std::make_unique<SFXObject>(p_mission->map(), SFXObject::sfxt_SelArrow, false));
        p_mission->addSfxObject(std::make_unique<SFXObject>(p_mission->map(), SFXObject::sfxt_SelArrow, false));
        p_mission->addSfxObject(std::make_unique<SFXObject>(p_mission->map(), SFXObject::sfxt_SelArrow, false));
        p_mission->addSfxObject(std::make_unique<SFXObject>(p_mission->map(), SFXObject::sfxt_AgentFirst));
        p_mission->addSfxObject(std::make_unique<SFXObject>(p_mission->map(), SFXObject::sfxt_AgentSecond));
        p_mission->addSfxObject(std::make_unique<SFXObject>(p_mission->map(), SFXObject::sfxt_AgentThird));
        p_mission->addSfxObject(std::make_unique<SFXObject>(p_mission->map(), SFXObject::sfxt_AgentFourth));

        LOG(Log::k_FLG_GAME, "MissionManager", "create_mission", ("End of Mission creation"));
        return p_mission;

    } catch (const LoadMissionException & ex) {
        FSERR(Log::k_FLG_GAME, "MissionManager", "loadMission", ("Failed to load mission %s\n", ex.what()));
        if (p_mission) {
            delete p_mission;
        }
        return nullptr;
    }
}

void MissionManager::createWeapons(const LevelData::LevelDataAll &level_data, DataIndex &di, Mission *pMission) {
    for (uint16_t i = 0; i < 512; i++) {
        const LevelData::Weapons & wref = level_data.weapons[i];
        if(wref.desc == 0)
            continue;
        WeaponInstance *w = create_weapon_instance(wref, pMission->map());
        if (w) {
            if (wref.desc == 0x05) {
                uint16_t offset_owner = fs_utl::READ_LE_UINT16(wref.offset_owner);
                if (offset_owner != 0) {
                    offset_owner = (offset_owner - 2) / 92; // 92 = ped data size
                    if (offset_owner > 7 && di.pindx[offset_owner] != 0xFFFF) {
                        // NOTE: still there is a problem of weapons setup
                        // some police officers can have more then 1 weapon
                        // others none (pacific Rim)
                        pMission->ped(di.pindx[offset_owner])->addWeapon(w);
                        w->setOwner(pMission->ped(di.pindx[offset_owner]));
                        di.weapons[i] = w;
                    } else {
                        delete w;
                    }
                } else {
                    delete w;
                }
            } else {
                w->setDrawable(true);
                di.weapons[i] = w;
                pMission->addWeaponToGround(w);
            }
        }
    }
}

WeaponInstance * MissionManager::create_weapon_instance(const LevelData::Weapons &gamdata, Map *pMap) {
    Weapon::WeaponType wType = Weapon::Unknown;
    WeaponInstance *pNewWeapon = nullptr;

    switch (gamdata.sub_type) {
        case 0x01:
            wType = Weapon::Persuadatron;
            break;
        case 0x02:
            wType = Weapon::Pistol;
            break;
        case 0x03:
            wType = Weapon::GaussGun;
            break;
        case 0x04:
            wType = Weapon::Shotgun;
            break;
        case 0x05:
            wType = Weapon::Uzi;
            break;
        case 0x06:
            wType = Weapon::Minigun;
            break;
        case 0x07:
            wType = Weapon::Laser;
            break;
        case 0x08:
            wType = Weapon::Flamer;
            break;
        case 0x09:
            wType = Weapon::LongRange;
            break;
        case 0x0A:
            wType = Weapon::Scanner;
            break;
        case 0x0B:
            wType = Weapon::MediKit;
            break;
        case 0x0C:
            wType = Weapon::TimeBomb;
            break;
        case 0x0D:
            wType = Weapon::AccessCard;
            break;
        case 0x11:
            wType = Weapon::EnergyShield;
            break;
        default:
            FSERR(Log::k_FLG_GAME, "Mission", "create_weapon_instance", ("unknown weapon type : %d", gamdata.sub_type));
            return nullptr;
    }

    Weapon *pWeapon = g_weaponMgr.getWeapon(wType);
    if (pWeapon) {
        pNewWeapon = WeaponInstance::createInstance(pWeapon);
        pNewWeapon->setMap(pMap);
        pNewWeapon->setPosition(gamdata.mapposx[1], gamdata.mapposy[1],
            fs_utl::READ_LE_UINT16(gamdata.mapposz) >> 7, gamdata.mapposx[0],
            gamdata.mapposy[0], gamdata.mapposz[0] & 0x7F);
    }

    return pNewWeapon;
}


void MissionManager::createVehicles(const LevelData::LevelDataAll &level_data, DataIndex &di, Mission *pMission) {
    TrainHead *pTrainHead = nullptr;
    for (uint16_t i = 0; i < 64; i++) {
        const LevelData::Cars & car = level_data.cars[i];
        // car.sub_type 0x09 - train
        if (car.type == 0x0)
            continue;
        Vehicle *v =
            createVehicleInstance(car, i, pMission->map());
        if (v) {
            di.vindx[i] = pMission->numVehicles();
            pMission->addVehicle(v);
            if (car.offset_of_driver != 0 && ((car.offset_of_driver - 2) / 92 + 2) * 92
                == car.offset_of_driver)
            {
                di.driverindx[(car.offset_of_driver - 2) / 92] = di.vindx[i];
            }

            if (v->getType() == Vehicle::kVehicleTypeTrainHead) {
                auto pHead = dynamic_cast<TrainHead *>(v);
                if (pTrainHead == nullptr) {
                    pTrainHead = pHead;
                } else {
                    pTrainHead->appendTrainBody(pHead);
                }
            } else if (v->getType() == Vehicle::kVehicleTypeTrainBody) {
                pTrainHead->appendTrainBody(dynamic_cast<TrainBody *>(v));
            }
        }
    }
}
/*!
 *
 */
Vehicle * MissionManager::createVehicleInstance(const LevelData::Cars &gamdata, uint16_t id, Map *pMap) {

    int hp = fs_utl::READ_LE_INT16(gamdata.health);

    // The original `move_vehicles` (0x39890) selects the animation as
    // `base + directionIndex`, the direction index depending on the vehicle
    // sub-type (2, 4 or 8 isometric directions). The level stores the
    // animation matching the vehicle's loaded orientation, so normalize it
    // back to the direction-0 base animation. The sprite orientation of a
    // vehicle is independent from its movement heading (see TrainHead::doMove).
    uint8_t directionCount = Vehicle::directionCountForType(gamdata.sub_type);
    uint8_t directionIndex = Vehicle::directionIndexForOrientation(
        gamdata.orientation, directionCount);

    uint16_t cur_anim = fs_utl::READ_LE_UINT16(gamdata.index_current_anim) - directionIndex;
    bool playBurnAnimation = false;

    Vehicle *pVehicle = nullptr;
    if (gamdata.sub_type == Vehicle::kVehicleTypeTrainHead) {
        LOG(Log::k_FLG_GAME, "MissionManager","createVehicleInstance", ("Create Train Head %d", id))
        // The train's max per-tick step is its level-data `speed` byte
        // (person[0x55] = vehicle[0x28] on entry, 0x32300).
        pVehicle = new TrainHead(id, Vehicle::kVehicleTypeTrainHead, pMap, hp, gamdata.orientation == 192, gamdata.speed);
    } else if (gamdata.sub_type == Vehicle::kVehicleTypeTrainBody) {
        LOG(Log::k_FLG_GAME, "MissionManager","createVehicleInstance", ("Create Train Body %d", id))
        pVehicle = new TrainBody(id, Vehicle::kVehicleTypeTrainBody, pMap, hp, gamdata.orientation == 192);
    } else {
        // standard car
        LOG(Log::k_FLG_GAME, "MissionManager","createVehicleInstance", ("Create generic car %d", id))
        // The car's max speed is its level-data `speed` byte: the original sets
        // person[0x55] (the per-tick movement step) from `vehicle[0x28]` when a
        // driver enters (fn_S_PERSON_MOVE_INTO_VEHICLE, 0x32300).
        pVehicle = new GenericCar(id, gamdata.sub_type, pMap, gamdata.speed);
        pVehicle->setHealth(hp);
        pVehicle->setStartHealth(hp);

        switch (gamdata.sub_type) {
            case 0x04:
                // The level stores the burnt large-armored base animation
                // (sub-type 4); the port rebuilds the burnt animation from the
                // normal base (base + 12), so step back to the normal base.
                cur_anim = cur_anim - 12;
                playBurnAnimation = true;
                pVehicle->setStartHealth(0);
                pVehicle->setHealth(-1);
                break;
            // remaining cases are just here to detect unknown vehicle types
            case 0x01: // large armored
            case 0x0D: // grey vehicle
            case 0x11: // firefighters vehicle
            case 0x1C: // small armored vehicle
            case 0x24: // police vehicle
            case 0x28: // medical vehicle
                break;
            default:
                FSERR(Log::k_FLG_GAME, "Mission", "createVehicleInstance", ("Unknown Car subtype : %d", gamdata.sub_type));
                break;

        }
    }

    if (pVehicle) {
        int z = fs_utl::READ_LE_UINT16(gamdata.mapposz) >> 7;

        // TODO: the size should be adjusted on orientation/direction change
        // and it should be different per vehicle type
        pVehicle->setSize(256, 256, 192);

        int oz = gamdata.mapposz[0] & 0x7F;
        pVehicle->setPosition(gamdata.mapposx[1], gamdata.mapposy[1],
                                z, gamdata.mapposx[0],
                                gamdata.mapposy[0], oz);
        pVehicle->setDirection(gamdata.orientation);

        LOG(Log::k_FLG_GAME, "MissionManager","createVehicleInstance", (" - position %d, %d, %d, %d, %d, %d", gamdata.mapposx[1], gamdata.mapposy[1], z, gamdata.mapposx[0],gamdata.mapposy[0], oz))
        LOG(Log::k_FLG_GAME, "MissionManager","createVehicleInstance", (" - field unknown 1 %u", gamdata.unkn1))
        LOG(Log::k_FLG_GAME, "MissionManager","createVehicleInstance", (" - field unknown 2 %u", gamdata.unkn2))
        LOG(Log::k_FLG_GAME, "MissionManager","createVehicleInstance", (" - field unknown 3 %u", gamdata.unkn3))
        LOG(Log::k_FLG_GAME, "MissionManager","createVehicleInstance", (" - field unknown 4 %u", gamdata.unkn4))
        LOG(Log::k_FLG_GAME, "MissionManager","createVehicleInstance", (" - field unknown 6 %u", gamdata.unkn6))

        pVehicle->setAnimations(cur_anim, directionCount);
        pVehicle->playAnimation(playBurnAnimation ? 
                                    pVehicle->burntAnimation() : pVehicle->regularAnimation());
    }

    return pVehicle;
}

void MissionManager::createPeds(const LevelData::LevelDataAll &level_data, DataIndex &di, Mission *pMission) {

#if 0
    // for hacking peds data
    char nameSp[256];
    sprintf(nameSp, "peds%02X.hex", p_mission->mapId());
    FILE *staticsFp = fopen(nameSp,"wb");
    if (staticsFp) {
        fwrite(level_data.people, 1, 256*92, staticsFp);
        fclose(staticsFp);
    }
#endif
#ifdef _DEBUG
    std::map <uint32_t, std::string> obj_ids;
    // NOTE: not very useful way of remembering "Who is who"
    obj_ids[0] = "Undefined";
    obj_ids[PedInstance::kPlayerGroupId] = "Players Agents or Persuaded";
    obj_ids[2] = "Enemy Agents";
    obj_ids[3] = "Enemy Guards";
    obj_ids[4] = "Policemen";
    obj_ids[5] = "Civilians";
#endif

    PedManager peds;
    for (uint16_t i = 0; i < 256; i++) {
        const LevelData::People & pedref = level_data.people[i];

        PedInstance *p =
            peds.loadInstance(pedref, i, pMission->map(), PedInstance::kPlayerGroupId);
        if (p) {
            di.pindx[i] = pMission->numPeds();
            pMission->addPed(p);

            if (pedref.location == LevelData::kPeopleLocInVehicle) {
                uint16_t vid = 0xFFFF;  // Id of the vehicle
                bool setDriver = false;  // Tells if ped should be the driver
                if (di.driverindx[i] != 0xFFFF) {
                    // Current ped is the driver
                    vid = di.driverindx[i];
                    setDriver = true;
                } else {
                    // Current ped is just a passenger
                    uint16_t vin = fs_utl::READ_LE_UINT16(pedref.offset_of_vehicle);
                    if (vin != 0) {
                        vin = (vin - 0x5C02) / 42; // 42 vehicle data size
                        vid = di.vindx[vin];
                    }
                }

                if(vid == 0xFFFF) {
                    throw LoadMissionException("Vehicle not found");
                }
                Vehicle *pVehicle = pMission->vehicle(vid);

                pVehicle->addPassenger(p);
                if (setDriver) {
                    auto pCar = dynamic_cast<GenericCar *>(pVehicle);
                    pCar->setDriver(p);
                }
            }

            if (p->isOurAgent()) {
                // adds the agent to the mission squad
                pMission->getSquad()->setMember(i, p);
            } else {
                // Set scenarios for non player ped
                createScriptedActionsForPed(pMission, di, level_data, p);
            }
        }
    }
}

void MissionManager::createScriptedActionsForPed(Mission *pMission, DataIndex &di, const LevelData::LevelDataAll &level_data, PedInstance *pPed) {
    const LevelData::People & peopleData = level_data.people[pPed->id()];
    uint16_t offset_start = fs_utl::READ_LE_UINT16(peopleData.offset_scenario_start);
    uint16_t offset_nxt = offset_start;
    Vehicle *v = pPed->inVehicle();
    bool isInVehicle = v != nullptr;

#ifdef _DEBUG
    if (offset_nxt) {
        LOG(Log::k_FLG_GAME, "MissionManager","createScriptedActionsForPed", ("Scenarios for ped : %d", pPed->id()))
    }
#endif

    while (offset_nxt) {
        // sc.type
        // 1 - walking/driving to pos, x,y defined
        // 2 - vehicle to use and goto
        // 3?(south africa)
        // 5?(kenya)
        // 6 (kenya) - ped offset when in vehicle, and? (TODO)
        // 7 - assasinate target escaped, mission failed (TODO properly)
        // 8 - walking to pos, triggers on our agents in range, x,y defined
        // 9 - repeat from start, actually this might be end of script
        // 10 - train stops and waits
        // 11 - protected target reached destination(kenya) (TODO properly)
        LevelData::Scenarios sc = level_data.scenarios[offset_nxt / 8];
        LOG(Log::k_FLG_GAME, "MissionManager","createScriptedActionsForPed", ("At offset %d, type : %d", offset_nxt, sc.type))

        offset_nxt = fs_utl::READ_LE_UINT16(sc.next);
        if (offset_nxt == offset_start) {
            throw LoadMissionException("Bad scenario offset");
        }

        if (sc.tilex != 0 && sc.tiley != 0) {
            // This scenario defines something that uses a location
            TilePoint locT(sc.tilex >> 1, sc.tiley >> 1, sc.tilez,
                (sc.tilex & 0x01) << 7, (sc.tiley & 0x01) << 7);
            WorldPoint locW(locT);
            if (sc.type == LevelData::kScenarioTypeTrigger) {
                LOG(Log::k_FLG_GAME, "MissionManager","createScriptedActionsForPed", (" - Trigger at (%d, %d, %d)", locT.tx, locT.ty, locT.tz))
                pPed->addToDefaultActions(new TriggerAction(6 * 256, locW));
            }
            if (v) {
                if (v->isCar()) {
                    LOG(Log::k_FLG_GAME, "MissionManager","createScriptedActionsForPed", (" - Drive car %d to (%d, %d, %d) (%d, %d)", v->id(), locT.tx, locT.ty, locT.tz, locT.ox, locT.oy))
                    auto pCar = dynamic_cast<GenericCar *>(v);
                    pPed->addToDefaultActions(new DriveVehicleAction(pCar, locT));
                } else {
                    LOG(Log::k_FLG_GAME, "MissionManager","createScriptedActionsForPed", (" - Drive train (a) %d to (%d, %d, %d) (%d, %d)", v->id(), locT.tx, locT.ty, locT.tz, locT.ox, locT.oy))
                    auto pTrain = dynamic_cast<TrainHead *>(v);
                    pPed->addToDefaultActions(new DriveTrainAction(pTrain, locT));
                }
            } else {
                LOG(Log::k_FLG_GAME, "MissionManager","createScriptedActionsForPed", (" - Walk toward location (%d, %d, %d)", locT.tx, locT.ty, locT.tz))
                pPed->addToDefaultActions(new WalkAction(locT));
            }
            if (isInVehicle && offset_nxt == 0) {
                LOG(Log::k_FLG_GAME, "MissionManager","createScriptedActionsForPed", (" - Repeat driving scenario"))
                pPed->addToDefaultActions(new ResetScriptedAction(Action::kActionDefault));
            }
        } else if (sc.type == LevelData::kScenarioTypeUseVehicle) {
            if (!isInVehicle) {
                LOG(Log::k_FLG_GAME, "MissionManager","createScriptedActionsForPed", (" - Enter vehicle"))
                uint16_t bindx = fs_utl::READ_LE_UINT16(sc.offset_object);
                // TODO: test all maps for objects other then vehicle
                assert(bindx >= 0x5C02 && bindx < 0x6682);
                bindx -= 0x5C02;
                bindx /= 42;
                if (di.vindx[bindx] != 0xFFFF) {
                    v = pMission->vehicle(di.vindx[bindx]);
                    isInVehicle = true; // set this to true so next scenarios knows we are in a car
                    // go to car and enter inside
                    MovementAction *pAction =
                        pPed->createActionEnterVehicle(v);
                    pPed->addToDefaultActions(pAction);
                }
            } else {
                if (v->isCar()) {
                    LOG(Log::k_FLG_GAME, "MissionManager","createScriptedActionsForPed", (" - Drive car %d to (%d, %d, %d) (%d, %d)", v->id(), v->tileX(), v->tileY(), v->tileZ(), v->offX(), v->offY()))
                    auto pCar = dynamic_cast<GenericCar *>(v);
                    pPed->addToDefaultActions(
                        new DriveVehicleAction(pCar, v->position()));
                } else {
                    LOG(Log::k_FLG_GAME, "MissionManager","createScriptedActionsForPed", (" - Drive train (b) %d to (%d, %d, %d) (%d, %d)", v->id(), v->tileX(), v->tileY(), v->tileZ(), v->offX(), v->offY()))
                    // NOTE : this action is redundant with action of type 1
                }
            }
        } else if (sc.type == LevelData::kScenarioTypeEscape) {
            LOG(Log::k_FLG_GAME, "MissionManager","createScriptedActionsForPed", (" - Escape"))
            pPed->addToDefaultActions(new EscapeAction());
            // Original scenario type 7 issues `fn_S_PERSON_NEXT_COMMAND` command
            // 0x07, which calls level_failed directly, independently of any
            // objective. Add the explicit failure so non-assassinate scripts
            // behave faithfully too.
            pPed->addToDefaultActions(new MissionFailedAction());
        } else if (sc.type == LevelData::kScenarioTypeReset) {
            LOG(Log::k_FLG_GAME, "MissionManager","createScriptedActionsForPed", (" - Reset actions"))
            pPed->addToDefaultActions(new ResetScriptedAction(Action::kActionDefault));
        } else if (sc.type == 10) {
            LOG(Log::k_FLG_GAME, "MissionManager","createScriptedActionsForPed", (" scenario type 10"))
            pPed->addToDefaultActions(new WaitAction(WaitAction::kWaitTime, 7000));
            if (offset_nxt == 0) {
                // on the last action, add a reset
                pPed->addToDefaultActions(new ResetScriptedAction(Action::kActionDefault));
            }
        } else if (sc.type == 11) {
            // Original scenario type 11 emits `fn_S_PERSON_NEXT_COMMAND` command
            // 0x0B, which calls level_complete: the protected target reached
            // its destination, the mission is won.
            LOG(Log::k_FLG_GAME, "MissionManager","createScriptedActionsForPed", (" scenario type 11 (protected target reached destination)"))
            pPed->addToDefaultActions(new MissionCompleteAction());
        } else {
            LOG(Log::k_FLG_GAME, "MissionManager","createScriptedActionsForPed", (" - unknown type %d", sc.type))
        }
    } // end while

    MovementAction *pScriptAction = pPed->defaultAction();
    if (pScriptAction == nullptr) {
        // When ped has no scenario, check its state : if ped is walking then
        // mark it so that the state dispatch (executePersonState) starts the
        // original wander state (fn_S_PERSON_WANDER).
        if (peopleData.state == LevelData::kPeopleStateWalking) {
            pPed->setWalks(true);
        }
    }

    // set any default action as the current action
    // don't matter if there is no default action, we check if null
    pPed->addMovementAction(pScriptAction, false);
}

void MissionManager::createObjectives(const LevelData::LevelDataAll &level_data,
                                        DataIndex &di, Mission *pMission) {
    // 0x01 offset of ped
    // 0x02 offset of ped
    // 0x03 offset of ped, next objective 0x00 + coord, nxt 0x00 + offset of ped
    // second objective is where ped should go, third ped that should reach it
    // also can be without those data or can have offset of ped + coord
    // 0x05 offset of weapon
    // 0x0E offset of vehicle
    // 0x0F offset of vehicle
    // 0x10 coordinates
    // looks like that objectives even if they are defined where not fully
    // defined(or are correct), indonesia has one objective but has 2
    // 0x0 objectives with peds offset + coords, rockies mission
    // has 0x0e objective + 0x01 but offsets are wrong as in original
    // gameplay only 1 persuade + evacuate present, in description
    // 0x0e + 2 x 0x01 + 0x0f, because of this careful loading required
    // max 5(6 read) objectives
    std::vector <PedInstance *> peds_evacuate;
    for (uint8_t i = 0; i < 6; i++) {
        ObjectiveDesc *objd = nullptr;

        const LevelData::Objectives & obj = level_data.objectives[i];
        uint16_t bindx = fs_utl::READ_LE_UINT16(obj.offset), cindx = 0;
        // TODO: checking is implemented for correct offset, because
        // in game data objective description is not correctly defined
        // some offsets are wrong, objective type is missing somewhere
        // check this, also 0x03 is not fully implemented
        // Also for some objectives there should be "small" actions defined
        // inside ped data, in 1 lvl when agents are close to target
        // ped goes to car and moves to location, if reached mission is
        // failed, similar actions are in many missions(scenarios defines this)

        switch (fs_utl::READ_LE_UINT16(obj.type)) {
            case LevelData::kObjectiveTypeNonAgentAction:
            {
                FSERR(Log::k_FLG_GAME, "MissionManager", "createObjectives", (" - %d : Objective 0x00 not implemented", i));
                int x = fs_utl::READ_LE_INT16(obj.mapposx);
                if (x != 0) {
/*                    objd = new LocationObjective(objv_ReachLocation,
                       READ_LE_INT16(obj.mapposx),
                       READ_LE_INT16(obj.mapposy),
                       READ_LE_INT16(obj.mapposz));
                    //objd->pos_xyz.x = READ_LE_INT16(obj.mapposx);
                    //objd->pos_xyz.y = READ_LE_INT16(obj.mapposy);
                    //objd->pos_xyz.z = READ_LE_INT16(obj.mapposz);
                    objd->msg = "";
                    objd->condition = 32;
                    assert(objectives_.size() != 0);
                    ObjectiveDesc *pLastObj = objectives_.back();
                    pLastObj->condition |= 1;
                    pLastObj->subobjindx = objectives_.size();
                    objd->indx_grpid.targetindx = pLastObj->indx_grpid.targetindx;
                    objd->targettype = pLastObj->targettype;
                    */
                }
            }
                break;
            case LevelData::kObjectiveTypePersuade:
                if (bindx > 0 && bindx < 0x5C02) {
                    cindx = (bindx - 2) / 92;
                    if (cindx * 92 + 2 == bindx && di.pindx[cindx] != 0xFFFF) {
                        PedInstance *p = pMission->ped(di.pindx[cindx]);
                        objd = new ObjPersuade(p);
                        p->setPanicImmuned();
                        // Adds the ped to the list of peds to evacuate
                        peds_evacuate.push_back(p);
                        LOG(Log::k_FLG_GAME, "MissionManager", "createObjectives", (" - %d : Persuad", i));
                    } else {
                        FSERR(Log::k_FLG_GAME, "MissionManager", "createObjectives", ("0x01 incorrect offset"));
                    }
                } else  {
                    FSERR(Log::k_FLG_GAME, "MissionManager", "createObjectives", ("0x01 type not matched"));
                }
                break;
            case LevelData::kObjectiveTypeAssassinate: // Assassinate a civilian
                if (bindx > 0 && bindx < 0x5C02) {
                    cindx = (bindx - 2) / 92;
                    if (cindx * 92 + 2 == bindx && di.pindx[cindx] != 0xFFFF) {
                        PedInstance *p = pMission->ped(di.pindx[cindx]);
                        p->setPanicImmuned();
                        objd = new ObjAssassinate(p);
                        LOG(Log::k_FLG_GAME, "MissionManager", "createObjectives", (" - %d : Assassinate", i));
                    } else {
                        FSERR(Log::k_FLG_GAME, "MissionManager", "createObjectives", ("0x02 incorrect offset"));
                    }
                } else  {
                    FSERR(Log::k_FLG_GAME, "MissionManager", "createObjectives", ("0x02 type not matched"));
                }
                break;
            case LevelData::kObjectiveTypeProtect:
                if (bindx > 0 && bindx < 0x5C02) {
                    cindx = (bindx - 2) / 92;
                    if (cindx * 92 + 2 == bindx && di.pindx[cindx] != 0xFFFF) {
                        PedInstance *p = pMission->ped(di.pindx[cindx]);
                        p->setPanicImmuned();
                        objd = new ObjProtect(p);
                        LOG(Log::k_FLG_GAME, "MissionManager", "createObjectives", (" - %d : Protect", i));
                    } else {
                        FSERR(Log::k_FLG_GAME, "MissionManager", "createObjectives", ("0x03 incorrect offset"));
                    }
                } else  {
                    FSERR(Log::k_FLG_GAME, "MissionManager", "createObjectives", ("0x03 type not matched"));
                }
                break;
            case LevelData::kObjectiveTypeEquipmentAcquisition:
                if (bindx >= 0x9562 && bindx < 0xDD62) {
                    bindx -= 0x9562;
                    cindx = bindx / 36;
                    if (cindx * 36 == bindx && di.weapons[cindx] != nullptr) {
                        objd = new ObjTakeWeapon(di.weapons[cindx]);
                        LOG(Log::k_FLG_GAME, "MissionManager", "createObjectives", (" - %d : TakeWeapon", i));
                    } else {
                        FSERR(Log::k_FLG_GAME, "MissionManager", "createObjectives", ("Error creating Take Weapon objective(0x05) : incorrect offset %d", cindx));
                    }
                } else {
                    FSERR(Log::k_FLG_GAME, "MissionManager", "createObjectives", ("Error creating Take Weapon objective(0x05) : type not matched %X", bindx));
                }

                break;
            case LevelData::kObjectiveTypeCombatSweepPolice:
                objd = new ObjEliminate(PedInstance::kPedTypePolice);
                LOG(Log::k_FLG_GAME, "MissionManager", "createObjectives", (" - %d : Eliminate Police", i));
                break;
            case LevelData::kObjectiveTypeCombatSweep:
                objd = new ObjEliminate(PedInstance::kPedTypeAgent);
                LOG(Log::k_FLG_GAME, "MissionManager", "createObjectives", (" - %d : Eliminate Agent", i));
                break;
            case LevelData::kObjectiveTypeDestroyVehicle:
                if (bindx >= 0x5C02 && bindx < 0x6682) {
                    bindx -= 0x5C02;
                    cindx = bindx / 42;
                    if (cindx * 42 == bindx && di.vindx[cindx] != 0xFFFF) {
                        objd = new ObjDestroyVehicle(pMission->vehicle(di.vindx[cindx]));
                        LOG(Log::k_FLG_GAME, "MissionManager", "createObjectives", (" - %d : Destroy Vehicle", i));
                    } else {
                        FSERR(Log::k_FLG_GAME, "MissionManager", "createObjectives", ("0x01 incorrect offset"));
                    }
                } else  {
                    FSERR(Log::k_FLG_GAME, "MissionManager", "createObjectives", ("0x0E type not matched"));
                }

                break;
            case LevelData::kObjectiveTypeUseVehicle:
                if (bindx >= 0x5C02 && bindx < 0x6682) {
                    bindx -= 0x5C02;
                    cindx = bindx / 42;
                    if (cindx * 42 == bindx && di.vindx[cindx] != 0xFFFF) {
                        objd = new ObjUseVehicle(pMission->vehicle(di.vindx[cindx]));
                        LOG(Log::k_FLG_GAME, "MissionManager", "createObjectives", (" - %d : Use Vehicle", i));
                        // TODO Do we have to add the vehicle to the list of object to evacuate?
                    } else {
                        FSERR(Log::k_FLG_GAME, "MissionManager", "createObjectives", ("0x01 incorrect offset"));
                    }
                } else {
                    FSERR(Log::k_FLG_GAME, "MissionManager", "createObjectives", ("0x0F type not matched"));
                }
                break;
            case LevelData::kObjectiveTypeEvacuate:
                // realworld coordinates, not tile based
                objd = new ObjEvacuate(fs_utl::READ_LE_INT16(obj.mapposx),
                    fs_utl::READ_LE_INT16(obj.mapposy),
                    fs_utl::READ_LE_INT16(obj.mapposz),
                    peds_evacuate);
                LOG(Log::k_FLG_GAME, "MissionManager", "createObjectives", (" - %d : Evacuate ped", i));

                break;
#ifdef _DEBUG
            default:
                FSERR(Log::k_FLG_GAME, "MissionManager", "createObjectives", ("Unknown objective %X", fs_utl::READ_LE_UINT16(obj.type)));
                break;
#endif
        }

        // An objective has been created, adds it to the list
        // of objectives
        if (objd != nullptr) {
            pMission->addObjective(objd);
        } else {
            break;
        }
    }

    // Clear temp list
    peds_evacuate.clear();
}

}
