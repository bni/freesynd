/*
 *  FreeSynd - a remake of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2026  FreeSynd contributors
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

#include <cstdint>
#include <vector>

namespace fs_knl {

class PedInstance;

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
     * Only the recoverable, bridge-free cases are handled so far; the
     * follow-and-attack (types 3/8/9), mission (4), nearest-player (7) and
     * destroy-vehicle (10) handlers are left to the behaviour components.
     */
    void executeObjective(CPAgent &agent, const CPObjective &objective);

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
};

}  // namespace fs_knl

#endif  // FS_KERNEL_IA_CPAI_H
