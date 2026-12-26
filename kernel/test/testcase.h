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

 #include <string>

 #include "fs-utils/io/configfile.h"
 #include "fs-engine/appcontext.h"
 #include "fs-engine/gfx/animationmanager.h"
 #include "fs-engine/gfx/tilemanager.h"
 #include "fs-engine/sound/soundmanager.h"
 #include "fs-kernel/mgr/missionmanager.h"
 #include "fs-kernel/mgr/modmanager.h"
 #include "fs-kernel/mgr/pedmanager.h"
 #include "fs-kernel/mgr/weaponmanager.h"
 #include "fs-kernel/model/map.h"
 #include "fs-kernel/model/mission.h"
 #include "fs-kernel/model/ped.h"
 #include "fs-kernel/model/vehicle.h"

 void initWeaponConfigFile( ConfigFile &config );

/*!
 * @brief Loads a tile map from a CSV file and initializes the Map via setTiles().
 *
 * File format:
 *   - Lines starting with '#' are ignored (comments).
 *   - The first non-comment line contains the map dimensions: maxX,maxY,maxZ
 *   - Each subsequent line describes one Z level:
 *       z_value,tileId(x=0,y=0),tileId(x=1,y=0),...,tileId(x=maxX-1,y=0),tileId(x=0,y=1),...
 *     Tile IDs are listed in row-major order (y increasing, then x increasing).
 *
 * @param filepath Absolute or relative path to the CSV file.
 * @param tileMgr  TileManager used to resolve tile IDs.
 * @param map      Map to initialize.
 * @return true if loading succeeded, false otherwise.
 */
 bool loadMapFromCsv(const std::string &filepath,
                     fs_eng::TileManager &tileMgr,
                     fs_knl::Map &map);


/*!
 * @brief A Mock TileManager
 */
class MemoryTileManager : public fs_eng::TileManager {
public:
    //! Id of a flat walkable tile
    static constexpr uint8_t kTileIdGround = 10;
    //! Id of a solid wall tile
    static constexpr uint8_t kTileIdWall = 11;
    //! Id of a train-stop tile (walkable only when a train is present)
    static constexpr uint8_t kTileIdTrainStop = 12;
    //! Id of a train platform tile, North-South (raw id compared by fn_S_PERSON_WANDER)
    static constexpr uint8_t kTileIdTrainPlatformNS = 0x80;
    //! Id of a train platform tile, East-West
    static constexpr uint8_t kTileIdTrainPlatformEW = 0x81;
    //! Id of a road-curve tile
    static constexpr uint8_t kTileIdRoadCurve = 110;
    //! Id of a road-side tile, East-West (the type vehicles need when heading west)
    static constexpr uint8_t kTileIdRoadSideEW = 106;
    //! Id of a road-side tile, West-East (the type vehicles need when heading east)
    static constexpr uint8_t kTileIdRoadSideWE = 107;
    //! Id of a road-side tile, South-North (the type vehicles need when heading south)
    static constexpr uint8_t kTileIdRoadSideSN = 108;
    //! Id of a road-side tile, North-South (the type vehicles need when heading north)
    static constexpr uint8_t kTileIdRoadSideNS = 109;
    //! Ids of the four isometric slope (stairs) tiles
    static constexpr uint8_t kTileIdSlopeSN = 20;
    static constexpr uint8_t kTileIdSlopeNS = 21;
    static constexpr uint8_t kTileIdSlopeEW = 22;
    static constexpr uint8_t kTileIdSlopeWE = 23;
    //! Id of a roof tile (a walkable surface that does not hide the room below)
    static constexpr uint8_t kTileIdRoof = 24;

    MemoryTileManager();
};
/*! Test-only sound manager that never plays anything, so weapons can fire without audio.*/
class SilentSoundManager : public fs_eng::SoundManager {
public:
    SilentSoundManager();
};

/*! Test-only animation manager where every animation is a single frame, so map objects can play animations without game data.*/
class OneFrameAnimationManager : public fs_eng::AnimationManager {
public:
    OneFrameAnimationManager();

private:
    //! Higher than any animation id used by the game
    static constexpr int kNbAnimations = 1024;
};

/*!
 * @brief A mission on a flat map, where tests place peds, advance time and inject hits.
 *
 * Peds are created and initialized by the PedManager as in a real mission, and
 * time advances through the same game loop as in a real mission. The game managers
 * that peds use during a mission (sound, animations, weapons, mods and the current
 * mission) are replaced by in-memory ones; only weapons are read from the game's
 * reference file data/ref/weapons.dat.
 * IPA levels are set with the ped's own methods (initAllLevelsForIPAType(), setIPAAmount()).
 * Only one scenario can exist at a time.
 */
class MissionScenario {
public:
    //! Number of tiles on each side of the flat map
    static constexpr int kMapSize = 40;
    //! Level of the tiles where peds walk on the flat map
    static constexpr int kWalkLevel = 1;
    //! Duration of a game loop when time advances. Uses the production
    //! fixed simulation step so tests exercise the same tick as the game
    //! (~100 ms, the tuned effective original cadence).
    static constexpr uint32_t kTickDuration = fs_knl::Mission::kSimulationTickMs;
    //! Id of the group of the player's agents
    static constexpr uint32_t kPlayerGroupId = 1;
    //! IPA triple used by the test scenario, in the original 0..255 data units
    //! (amount, dependency, effect). Effect above dependency gives a positive
    //! get_person_* delta, as the real level files do.
    static constexpr uint8_t kTestIPAAmount = 128;
    static constexpr uint8_t kTestIPADependency = 110;
    static constexpr uint8_t kTestIPAEffect = 238;

    MissionScenario();
    ~MissionScenario();

    /*!
     * @brief Returns the mission of the scenario.
     * @return The mission where peds are placed
     */
    fs_knl::Mission &mission() { return mission_; }

    /*!
     * @brief Places one of the player's agents on the walk level of the map.
     * Agents must be placed before any other ped, as in a real mission.
     * @param tx Tile coordinate on the X axis
     * @param ty Tile coordinate on the Y axis
     * @return The new agent, owned by the mission
     */
    fs_knl::PedInstance *addPlayerAgent(int tx, int ty);

    /*!
     * @brief Places a ped that is not one of the player's agents on the walk level of the map.
     * As in a real mission, an enemy agent starts with the V3 of every mod.
     * @param type Type of ped: kPedTypeAgent gives an enemy agent
     * @param tx Tile coordinate on the X axis
     * @param ty Tile coordinate on the Y axis
     * @return The new ped, owned by the mission
     */
    fs_knl::PedInstance *addPed(fs_knl::PedInstance::PedType type, int tx, int ty);

    /*!
     * @brief Places a ped and lets the given agent persuade it with the Persuadotron.
     * Time advances until the ped is persuaded.
     * @param type Type of ped
     * @param tx Tile coordinate on the X axis
     * @param ty Tile coordinate on the Y axis
     * @param pPersuader The player's agent that persuades the ped
     * @return The new persuaded ped, owned by the mission
     */
    fs_knl::PedInstance *addPersuadedPed(fs_knl::PedInstance::PedType type, int tx, int ty,
            fs_knl::PedInstance *pPersuader);

    /*!
     * @brief Lets the given agent persuade a ped already placed, with the Persuadotron.
     * Time advances until the ped is persuaded.
     * @param pPed The ped to persuade
     * @param pPersuader The player's agent that persuades the ped
     */
    void persuade(fs_knl::PedInstance *pPed, fs_knl::PedInstance *pPersuader);

    /*!
     * @brief Places an empty car on the walk level of the map.
     * @param tx Tile coordinate on the X axis
     * @param ty Tile coordinate on the Y axis
     * @return The new car, owned by the mission
     */
    fs_knl::GenericCar *addCar(int tx, int ty);

    /*!
     * @brief Returns a mod, to be given to a ped with PedInstance::addMod().
     * @param type Type of mod
     * @param version Version of mod
     * @return A mod owned by the scenario
     */
    fs_knl::Mod *mod(fs_knl::Mod::EModType type, fs_knl::Mod::EModVersion version);

    /*!
     * @brief Gives the ped a new weapon of the given type and puts it in its hand.
     * @param pPed The ped receiving the weapon
     * @param type Type of weapon
     * @param remainingAmmo Ammo in the weapon, or -1 for a full weapon
     * @return The weapon in the hand of the ped
     */
    fs_knl::WeaponInstance *giveWeapon(fs_knl::PedInstance *pPed, fs_knl::Weapon::WeaponType type,
            int remainingAmmo = -1);

    /*!
     * @brief Advances time by running game loops, which run every ped's behaviour and actions.
     * IPA levels of the player's agents are updated as in the game.
     * @param duration Time in milliseconds, rounded up to a whole number of game loops
     */
    void advance(uint32_t duration);

    /*!
     * @brief Places a solid wall tile at the given position and rebuilds the
     * navigation graph so that it blocks line of sight.
     */
    void addWall(int tx, int ty, int tz);

    /*!
     * @brief Replaces the tile at the given position with the given tile id
     * (used by movement tests to lay road-side tiles).
     */
    void patchTile(int tx, int ty, int tz, uint8_t tileId);

    /*!
     * @brief Hits the target with a shot from the shooter, as a shot that reaches its target.
     * The damage is the one of the weapon in the hand of the shooter.
     * @param pTarget The ped that is hit
     * @param pShooter The ped that shot, with a weapon in hand
     */
    void hit(fs_knl::PedInstance *pTarget, fs_knl::PedInstance *pShooter);

private:
    /*! Weapon manager that knows the weapons of the game data files.*/
    class ScenarioWeaponManager : public fs_knl::WeaponManager {
    public:
        ScenarioWeaponManager();
    };

    /*! Mod manager where every mod of the game is available, without game data.*/
    class ScenarioModManager : public fs_knl::ModManager {
    public:
        ScenarioModManager();
    };

    /*! Mission manager whose current mission is the scenario's mission.*/
    class ScenarioMissionManager : public fs_knl::MissionManager {
    public:
        ScenarioMissionManager(fs_eng::TileManager *pTileManager, fs_knl::Mission *pMission);
        ~ScenarioMissionManager();
    };

    //! Number of game loops after which a persuasion should be over
    static constexpr int kMaxTicksToPersuade = 50;

    //! Creates a ped as the PedManager does when loading a mission
    fs_knl::PedInstance *createPed(fs_knl::PedInstance::PedType type, bool isOurAgent, int tx, int ty);


    fs_eng::AppContext appCtx_;
    SilentSoundManager soundMgr_;
    OneFrameAnimationManager animMgr_;
    MemoryTileManager tileMgr_;
    ScenarioWeaponManager weaponMgr_;
    ScenarioModManager modMgr_;
    fs_knl::PedManager pedMgr_;
    fs_knl::Map map_;
    fs_knl::Mission mission_;
    ScenarioMissionManager missionMgr_;
    //! Used to give a unique id to each new ped or weapon
    uint16_t nextId_;
};
