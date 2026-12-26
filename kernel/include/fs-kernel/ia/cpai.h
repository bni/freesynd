/*
 *  Revolt - a remaster of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2027  Revolt contributors
 *
 *   This program is free software: you can redistribute it and/or
 *  modify it under the terms of the GNU General Public License as
 *  published by the Free Software Foundation, either version 3 of
 *  the License, or (at your option) any later version.
 *
 *   This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#ifndef FS_KERNEL_IA_CPAI_H
#define FS_KERNEL_IA_CPAI_H

#include <array>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace fs_knl {

class Mission;
class PedInstance;
class Vehicle;
class WeaponInstance;

/*!
 * Action types of the original `process_action` (0x25A10) command engine that
 * the CP objective behaviours emit. The command packet is the original
 * `packets` entry: x/y/z at +0x0/+0x2/+0x4 and the action type at +0x0d.
 * Only the types reached by the CP helpers are named; the others are decoded
 * in re/docs/07-cp-ai.md.
 */
enum CPProcessAction : uint8_t {
    kCPActNone = 0x00,
    //! Network map reload (func_25a6f). Outlier: no single-player equivalent.
    kCPActNetworkReload = 0x01,
    //! Network stop (func_25b45). Outlier.
    kCPActNetworkStop = 0x02,
    //! Walk to a point; x/y/z are the destination (func_25c00).
    kCPActGotoPoint = 0x03,
    //! Walk to a "thing"; x is its index in the original things array (func_25d74).
    kCPActGotoThing = 0x04,
    //! Select the wielded weapon, or state 9 if fewer than 8 (func_25e1f).
    kCPActSelectWeapon = 0x05,
    //! Set the ped's player/base offset (person+0xb6) from packet.x (func_25ef5).
    kCPActSetPlayerOffset = 0x06,
    //! Store the target thing (person+0x44); x is its index (func_25f0d).
    kCPActSetTargetThing = 0x07,
    //! Use the wielded weapon at x/y/z (func_2601f).
    kCPActUseWeapon = 0x08,
    //! Follow a person; x is its people index (func_261c0).
    kCPActFollowPerson = 0x09,
    //! Store the target thing and use it (state 0xA) (func_2627c).
    kCPActUseThing = 0x0A,
    //! Clear the target thing and stop shooting (func_262e0).
    kCPActClearTarget = 0x0B,
    //! Set the aim x offset (person+0x49) from packet.y (func_26592).
    kCPActSetAimX = 0x0C,
    //! Set the aim y offset (person+0x4d) from packet.y (func_26616).
    kCPActSetAimY = 0x0D,
    //! Set the aim z offset (person+0x51) from packet.y (func_2669a).
    kCPActSetAimZ = 0x0E,
    //! Enter state 0x1c (func_2671e).
    kCPActState1C = 0x0F,
    //! Explode and die with effects (func_267be). Outlier.
    kCPActExplode = 0x10,
    //! Choose the best weapon (func_26c98).
    kCPActBestWeapon = 0x11,
    //! Enter state 0x1f with a person link (func_26dfc).
    kCPActState1F = 0x12,
    //! Enter state 0x20 with a person link (func_26e4a).
    kCPActState20 = 0x13,
    //! Set the aim offsets (person+0x49/0x4d/0x51); x/y/z are direction bytes
    //! with 0xFFFF meaning "leave unchanged" (func_264c8).
    kCPActSetAim = 0x14,
    //! Select a weapon of type packet.x (func_26d37).
    kCPActWeaponOfType = 0x16,
    //! Network player init (func_26e94). Outlier.
    kCPActNetworkInit = 0x17,
    //! Aim before firing (func_25bbb).
    kCPActAim = 0x18,
    //! Order the ped out of its vehicle, state 7 MOVE_OUT_OF_VEHICLE (func_26362).
    kCPActLeaveVehicle = 0x19,
    //! Walk to a point in formation, x/y/z (func_25c58).
    kCPActGroupGotoPoint = 0x23,
    //! Walk to a thing, x is its index (func_25dbc).
    kCPActGroupGotoThing = 0x24,
    //! Select the wielded weapon (func_25e7e).
    kCPActGroupSelectWeapon = 0x25,
    //! Set the player/base offset (func_25ef5 duplicate).
    kCPActGroupSetPlayerOffset = 0x26,
    //! Choose the best weapon (func_25f53).
    kCPActGroupBestWeapon = 0x27,
    //! Use the wielded weapon at x/y/z (func_260db).
    kCPActGroupUseWeapon = 0x28,
    //! Follow a person; x is its people index (func_26211).
    kCPActGroupFollowPerson = 0x29,
    //! Store the target thing and use it (func_2627c duplicate).
    kCPActGroupUseThing = 0x2A,
    //! Clear the target thing (func_26315).
    kCPActGroupClearTarget = 0x2B,
    //! Set the aim x offset (func_265c7).
    kCPActGroupSetAimX = 0x2C,
    //! Set the aim y offset (func_2664b).
    kCPActGroupSetAimY = 0x2D,
    //! Set the aim z offset (func_266cf).
    kCPActGroupSetAimZ = 0x2E,
    //! Enter state 0x1c (func_26761).
    kCPActGroupState1C = 0x2F,
    //! Explode and die with effects (func_26a18). Outlier.
    kCPActGroupExplode = 0x30,
    //! Choose the best weapon (func_26cd9).
    kCPActGroupBestWeapon2 = 0x31,
    //! Enter state 0x1f (func_26dfc duplicate).
    kCPActGroupState1F = 0x32,
    //! Enter state 0x20 (func_26e4a duplicate).
    kCPActGroupState20 = 0x33,
    //! Set the aim offsets (func_26524).
    kCPActGroupSetAim = 0x34,
    //! Replace an empty weapon (func_26d80).
    kCPActGroupReloadWeapon = 0x36,
    //! Network player init (func_26e94 duplicate). Outlier.
    kCPActGroupNetworkInit = 0x37,
    //! Aim/stand (func_25bbb duplicate).
    kCPActGroupAim = 0x38,
    //! Order the group out of its vehicles (func_2640e).
    kCPActGroupLeaveVehicle = 0x39,
    //! Walk to a point in formation (func_25cd6).
    kCPActGroupFormation = 0x3A
};

/*!
 * Objective type stored at objective+0x07 in the original (1..10).
 * The type selects how CPSetupNewObjective / CPDoObjectiveStep behave.
 */
enum CPObjectiveType : uint8_t {
    kCPObjTypeUndefined = 0,
    kCPObjTypeGoto = 1,          //!< step driven through process_action
    kCPObjType2 = 2,
    kCPObjType3 = 3,             //!< team bound (objective[+0x9] == agent team)
    kCPObjType4 = 4,
    kCPObjType5 = 5,
    kCPObjType6 = 6,
    kCPObjType7 = 7,
    kCPObjType8 = 8,
    kCPObjType9 = 9,
    kCPObjType10 = 10,
    kCPObjTypeMax = 10
};

/*! Flags stored at objective+0x06. */
enum CPObjectiveFlags : uint8_t {
    kCPObjNeedsWeapon = 0x08,   //!< agent must own a weapon (original checks an access card)
    kCPObjFlag10 = 0x10,        //!< skipped by CPGetObjective
    kCPObjFlag40 = 0x40,        //!< skipped by CPGetObjective
};

/*! Owner marker at objective+0x05 meaning "any team". */
static constexpr uint8_t kCPObjectiveAnyOwner = 0xFF;

/*!
 * A computer-player objective step.
 *
 * Mirrors the original `level__CPObjectives` entry (15 bytes, stride 0x0F).
 * Fields whose meaning is not fully recovered are marked in re/docs/07-cp-ai.md.
 */
struct CPObjective {
    //! +0x00: unknown / step id.
    uint8_t unkn0 = 0;
    //! +0x01: unknown.
    uint8_t unkn1 = 0;
    //! +0x02: index of the next step (0 = end of list).
    int16_t next = 0;
    //! +0x04: flag checked by CPGetObjective.
    uint8_t flag4 = 0;
    //! +0x05: owner team (0xFF = any; 0 = unset/zero-initialised).
    uint8_t owner = 0;
    //! +0x06: flags (see CPObjectiveFlags).
    uint8_t flags = 0;
    //! +0x07: objective type (1..10).
    uint8_t type = kCPObjTypeUndefined;
    //! +0x08: action/step type fed to process_action.
    uint8_t stepType = 0;
    //! +0x09/+0x0b/+0x0d: target coordinates, or a "thing" index when
    //! stepType == 9.
    int16_t x = 0;
    int16_t y = 0;
    int16_t z = 0;
};

/*!
 * A computer-player agent slot (original `computer_players`, 64 slots x 20
 * bytes). The original stores the ped pointer at +0x0c and the objective index
 * at +0x00.
 */
struct CPAgent {
    //! +0x00: index of the current objective in the list.
    uint8_t cmdIdx = 0;
    //! +0x01: per-agent flags copied from the level's `level__CPFlags`
    //! (original `init_computer_players`). Not consumed at runtime yet.
    uint8_t flags = 0;
    //! +0x03: status (0x0D = freshly initialised).
    uint8_t status = 0x0D;
    //! +0x05: objective scratch (reset by CPSetupNewObjective).
    uint8_t field5 = 0;
    //! +0x06: objective owner/type byte (type-7 objectives store objective+0x9 here).
    uint8_t field6 = 0;
    //! +0x07: team index.
    uint8_t team = 0;
    //! +0x0c: the ped this slot drives.
    PedInstance *pPed = nullptr;
    /*!
     * +0x10: target "thing" for attack/guard objectives (types 8..10 store
     * objective+0x09, a thing index, here in the original). Kept as an index
     * until the mission object catalog can resolve it.
     */
    int16_t targetThingIdx = 0;
    //! +0x10 scratch used by CPGetObjective.
    uint32_t scratch = 0;
};

/*!
 * A mission objective as the CP AI sees it (original `level__Objectives`,
 * 6..8 x 14-byte entries). `state` starts as the objective type from the
 * level data (0x01 persuade, 0x02 assassinate, 0x05 equipment acquisition,
 * 0x0E destroy vehicle, 0x0F use vehicle).
 */
struct CPMissionObjective {
    //! True when the slot holds a mission objective (type != 0).
    bool active = false;
    //! Original `data_9be3e`: the objective type / state.
    uint8_t state = 0;
    //! Original `data_9be40`: the target thing index.
    int16_t target = 0;
    //! Original `data_9be42/44/46`: the objective location.
    int16_t x = 0;
    int16_t y = 0;
    int16_t z = 0;
};

/*!
 * The objective table (original `level__CPObjectives`).
 *
 * Implements the recoverable list/selection logic so the turn loop and the
 * objective behaviours can be built on it.
 */
class CPObjectiveList {
public:
    static constexpr int kMaxObjectives = 128;

    CPObjectiveList();
    explicit CPObjectiveList(std::vector<CPObjective> objectives);

    int count() const { return static_cast<int>(objectives_.size()); }
    const CPObjective &objectiveAt(int index) const { return objectives_[index]; }
    CPObjective &objectiveAt(int index) { return objectives_[index]; }

    /*!
     * Original `CPGetFirstObjectiveInList`: follows the `next` links from the
     * given index until a step with no successor, and returns that last index.
     * An out-of-range index returns -1.
     */
    int firstObjectiveInList(int index) const;

    /*!
     * Original `CPCanAgentDoMission`: whether the given agent may perform the
     * objective (team ownership, type-3 team match and weapon requirement).
     */
    bool canAgentDoMission(const CPAgent &agent, const CPObjective &objective) const;

    /*!
     * Original `CPGetObjective`: scans the type-1 steps for one the agent's
     * team can do and that is free (no successor, not skipped), and returns its
     * index. Returns -1 if there is none.
     */
    int getObjective(const CPAgent &agent) const;

private:
    std::vector<CPObjective> objectives_;
};

/*!
 * Drives the computer-player teams, mirroring the original
 * `process_computer_players` / `CPDoTurn` turn loop:
 *
 *  - `process()` is called once per simulation tick and increments an internal
 *    timer;
 *  - when the timer has advanced by `process_interval` since the last turn, the
 *    turn runs for every non-idle CP agent.
 *
 * The per-agent behaviour lives in `doTurn()`, which slice 3 fills in.
 */
class CPManager {
public:
    /*!
     * Configures the CT turn loop (original `level__CP*` fields).
     * \param teamsCount Number of rival teams (`level__ComputerPlayersCount`)
     * \param teamSize Agents per team (`level__CPTeamSize`)
     * \param processInterval Ticks between CP turns (`level__CPProcessInterval`)
     * \param levelInit Initial CP level (`level__CPLvlInit`)
     */
    void setConfig(uint8_t teamsCount, uint8_t teamSize, uint8_t processInterval, uint8_t levelInit);

    /*!
     * Per-level CP config not consumed by the turn loop (original
     * `level__CPFlags` / `level__CPWieldedWeaponType` / `level__CPIsBombingTeam`
     * / `level__CPIsPersuadingTeam`).
     */
    void setLevelFlags(uint8_t flags, uint8_t wieldedWeaponType,
            bool isBombingTeam, bool isPersuadingTeam) {
        flags_ = flags;
        wieldedWeaponType_ = wieldedWeaponType;
        isBombingTeam_ = isBombingTeam;
        isPersuadingTeam_ = isPersuadingTeam;
    }
    uint8_t flags() const { return flags_; }
    //! Weapon type (1..19) the CP agents carry, or 0 for the default pick.
    uint8_t wieldedWeaponType() const { return wieldedWeaponType_; }
    bool isBombingTeam() const { return isBombingTeam_; }
    bool isPersuadingTeam() const { return isPersuadingTeam_; }

    void setObjectives(CPObjectiveList objectives) { objectives_ = std::move(objectives); }

    /*!
     * Sets the mission the CP agents act in (used by `closest_player`).
     * Set from `Mission::start`.
     */
    void setMission(Mission *pMission) { pMission_ = pMission; }
    Mission *mission() const { return pMission_; }

    /*!
     * Sets the resolvers from the original "thing" index (the offset used by
     * `level__People` / `level__Cars`) to the mission objects. The original
     * `CPSetupNewObjective` stores `&thing[objective[+0x9]]` for types 8..10;
     * the port cannot use that global array, so MissionManager fills these maps
     * at load time.
     */
    void setTargets(std::unordered_map<int16_t, PedInstance *> peds,
            std::unordered_map<int16_t, Vehicle *> vehicles) {
        pedTargets_ = std::move(peds);
        vehicleTargets_ = std::move(vehicles);
    }

    /*! Weapon thing-index resolver (original `level__Weapons` offsets). */
    void setWeaponTargets(std::unordered_map<int16_t, WeaponInstance *> weapons) {
        weaponTargets_ = std::move(weapons);
    }

    /*!
     * The mission objectives (original `level__Objectives`) the type-4 CP
     * objective works on.
     */
    void setMissionObjectives(std::vector<CPMissionObjective> objectives) {
        missionObjectives_ = std::move(objectives);
    }
    const std::vector<CPMissionObjective> &missionObjectives() const {
        return missionObjectives_;
    }

    /*!
     * Replaces the CP agents (one slot per computer-controlled agent).
     * Resets the turn counters (original `init_computer_players`).
     */
    void setAgents(std::vector<CPAgent> agents);

    /*!
     * Advance the turn loop by one tick (original `process_computer_players`).
     * Runs a turn when `process_interval` ticks have elapsed.
     */
    void process();

    const CPObjectiveList &objectives() const { return objectives_; }
    const std::vector<CPAgent> &agents() const { return agents_; }

    /*!
     * Original `closest_player`: returns the player's agent nearest to the
     * given ped, or nullptr if there is none. In the original the network slot
     * picks the player team; the port uses the mission's agents.
     */
    PedInstance *closestPlayerAgent(const PedInstance *pFrom) const;

    /*!
     * Original `weakest_player` (0x34590): the player agent with the lowest
     * combat strength. The strength is the sum of the recovered per-weapon-type
     * weights of the loaded weapons (see `re/docs/07-cp-ai.md`), multiplied by
     * the Chest mod version + 1 (`(person[0x3c] & 0x60) >> 5) + 1`) and doubled
     * for a healthy agent (`person[0x14] > 4`).
     */
    PedInstance *weakestPlayerAgent() const;

    /*!
     * Original `CPLivingHAgents` (0x17580): true while at least one of the
     * player's agents is alive.
     */
    bool livingPlayerAgents() const;

    /*!
     * Original type-5 objective (func_168aa): `data_5c358[team] = objective+9`,
     * the team's objective list start used by `CPGetObjective`.
     */
    uint8_t teamObjective(uint8_t team) const;

    /*!
     * Port of `CPShouldIShootMyTarget` (0x16260): the target's kind bits select
     * which bit of the agent's "can shoot" mask (`agent+1`, copied from
     * `level__CPFlags`) must be set. For an agent target the port resolves its
     * team from the computer-player list: its own team is never shot, a rival
     * CPU team needs bit 0x04, and the human player's agents need bit 0x02.
     * Exposed for tests.
     */
    bool shouldShootTarget(const CPAgent &agent, const PedInstance *pTarget) const;

    //! Exposed for tests.
    uint32_t processTimer() const { return processTimer_; }
    uint32_t lastProcessTime() const { return lastProcessTime_; }
    int turnCount() const { return turnCount_; }
    uint8_t processInterval() const { return processInterval_; }
    uint8_t teamsCount() const { return teamsCount_; }
    uint8_t teamSize() const { return teamSize_; }

private:
    //! Per-agent turn (original `CPDoTurn`). Filled in by slice 3.
    void doTurn(CPAgent &agent);
    //! Objective setup (original `CPSetupNewObjective`).
    void configureObjective(CPAgent &agent, const CPObjective &objective);
    /*!
     * Objective execution for one turn (original `CPDoObjectiveStep`).
     * Types 3/8/9 follow and attack, 7 follows the nearest player and 10
     * destroys the target vehicle; type 1 runs the `process_action` command.
     */
    void executeObjective(CPAgent &agent, const CPObjective &objective);
    //! Original `process_action`: applies a command packet to the agent's ped
    //! (or, for the group variants, to every agent of the same team).
    void processAction(CPAgent &agent, uint8_t action, int16_t x, int16_t y, int16_t z);
    //! Applies one command packet to a single agent. `memberIndex` is the
    //! agent's ordinal within its team, used by the group goto/formation
    //! variants to place the agents (func_25c58 / func_25cd6).
    void applyAction(CPAgent &agent, uint8_t action, int16_t x, int16_t y, int16_t z,
        int memberIndex = 0);
    //! Original `CPFollowAndAttackTarget` / `CPShootPerson`.
    void followAndAttack(CPAgent &agent, PedInstance *pTarget, bool persuade);
    //! Original `CPDestroyVehicle`.
    void destroyVehicle(CPAgent &agent, Vehicle *pVehicle);
    //! Original `CPGotoOldStateAndRelax` (0x16380): reset the agent and relax it.
    void gotoOldStateAndRelax(CPAgent &agent, uint8_t action);
    //! Original `CPPersuadePerson` (0x16480): use the Persuadatron on the target.
    void persuadePerson(CPAgent &agent, PedInstance *pTarget);
    //! Original `CPSetupDoMissionObjective` + `CPDoObjectiveStep` type 4.
    void executeMissionObjective(CPAgent &agent);
    //! Original `CPDoIOwnWeapon` (0x17200).
    bool agentOwnsWeapon(const CPAgent &agent, int16_t thingIdx) const;
    //! Resolves a thing index stored in an objective (types 8..10).
    PedInstance *resolvePed(int16_t thingIdx) const;
    Vehicle *resolveVehicle(int16_t thingIdx) const;
    WeaponInstance *resolveWeapon(int16_t thingIdx) const;

    uint8_t teamsCount_ = 0;
    uint8_t teamSize_ = 0;
    uint8_t processInterval_ = 0;
    uint8_t levelInit_ = 0;
    uint8_t flags_ = 0;
    uint8_t wieldedWeaponType_ = 0;
    bool isBombingTeam_ = false;
    bool isPersuadingTeam_ = false;

    //! Turn counter (original `comp_plyr_process_timer`).
    uint32_t processTimer_ = 0;
    //! Last turn time (original `comp_plyr_last_process_time`).
    uint32_t lastProcessTime_ = 0;
    //! Number of turns run (exposed for tests).
    int turnCount_ = 0;

    CPObjectiveList objectives_;
    std::vector<CPAgent> agents_;

    Mission *pMission_ = nullptr;
    std::unordered_map<int16_t, PedInstance *> pedTargets_;
    std::unordered_map<int16_t, Vehicle *> vehicleTargets_;
    std::unordered_map<int16_t, WeaponInstance *> weaponTargets_;
    std::vector<CPMissionObjective> missionObjectives_;
    //! Original `data_5c358`: per-team objective list start (type 5).
    std::array<uint8_t, 8> teamObjectives_{};
};

}  // namespace fs_knl

#endif  // FS_KERNEL_IA_CPAI_H
