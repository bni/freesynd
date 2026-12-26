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
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *   You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#ifndef FS_KERNEL_MODEL_MOVEMENT_H
#define FS_KERNEL_MODEL_MOVEMENT_H

#include <cstdint>

#include "fs-kernel/model/position.h"

namespace fs_knl {

class Mission;
class PedInstance;
class MapObject;

namespace movement {

/*!
 * Original `getdist` (0x29360): the Chebyshev distance max(|dx|, |dy|).
 */
int getDist(int dx, int dy);

/*!
 * Original `getrdist` (0x17510): the integer distance floor(sqrt(dx^2 + dy^2)).
 */
int getRDist(int dx, int dy);

/*!
 * The tile column type at the world point (x, y, z) — the original
 * `h_col[data_55358[...]]`. `person_on_block` (0x31340) uses it to decide the
 * reaction (type 0x0A = `kWall`/no ground → DROWN).
 */
int tileTypeAt(const Mission *pMission, int x, int y, int z);

/*!
 * Original `get_angle` (0x29460): the direction of (dx, dy) as 0..255
 * (0 = +y, 64 = +x, 128 = -y, 192 = -x).
 */
int getAngle(int dx, int dy);

/*!
 * Original `goto_angle` (0x29390): moves the cursor by
 * `(sin[angle] * step) >> 8` and `(cos[angle] * step) >> 8`.
 * The cursor is the original's global `data_60b28`/`data_60b2a`/`data_60b2c`
 * (one per simulation step in the original; passed explicitly here).
 * \param cursor The world position to move
 * \param step The step length
 * \param angle The heading 0..255
 */
void gotoAngle(WorldPoint &cursor, int step, uint8_t angle);

/*!
 * Original `goto_zangle` (0x293e0): `goto_angle` plus a vertical component
 * `(sin[zangle] * step) >> 8`.
 */
void gotoZAngle(WorldPoint &cursor, int step, uint8_t angle, uint8_t zangle);

/*!
 * Original `goto_point` (0x29480): moves the cursor toward (dx, dy).
 * If the step fits within the distance, the cursor advances by `step` along
 * the heading and the heading (0..255) is returned; otherwise the cursor is
 * moved exactly by (dx, dy) and -1 is returned.
 */
int gotoPoint(WorldPoint &cursor, int step, int dx, int dy);

/*!
 * Port of `i_cant_walk_in_this_direction` (0x2ff80): tells whether a ped can
 * take a step of `step` from `pos` in the given direction, using
 * `Mission::isWalkableAt`.
 * \param forcePoint1 The object-flag short-circuit of `i_can_walk_here`
 *     (see `getAltitude`); pass `PedInstance::walkProbeUsesPoint1()`.
 * \return true when the step lands on a walkable tile
 */
bool canWalkInDirection(Mission *pMission, const WorldPoint &pos, int step,
        uint8_t angle, bool forcePoint1 = false);

/*!
 * Port of `quick_decide_on_hug_direction` (0x306d0): when a ped is blocked, it
 * probes the four quadrant directions and picks the one to slide along.
 * \param newHeading Set to the heading the ped should take
 * \param forcePoint1 The object-flag short-circuit passed to the probes.
 * \return The chosen direction (multiple of 0x40), or the original heading when
 *         no adjustment is needed
 */
int quickDecideOnHugDirection(Mission *pMission, const WorldPoint &pos,
        int step, uint8_t heading, uint8_t &newHeading,
        bool forcePoint1 = false);

/*!
 * Faithful overload of `quick_decide_on_hug_direction` (0x306d0) for a real
 * ped: it also stores the hug state on the ped (`hugLastDist_` = 0x1e,
 * `hugDir_` = 0x5a, `hugCounter_` = 0x59, `hugTimer_` = 0x42) and returns the
 * hug state id (0x0e = HUG_RIGHT, 0x0f = HUG_LEFT).
 * \param timerArg The original `0x42` timer (0xa from WANDER, 0x1f4 from GOTO).
 * \param dest The current destination (the original person[0x2e/0x30]).
 */
int quickDecideOnHugDirection(Mission *pMission, PedInstance *pPed, int step,
        int timerArg, const WorldPoint &dest, uint8_t &newHeading);

/*!
 * Port of `decide_on_hug_direction` (0x307b0), the faithful GOTO variant. It
 * probes the four quadrant directions, then simulates eight directions with
 * `check_a_hug` (0x30db0) and picks the one whose step gets closest to the
 * destination. It also stores the hug state (`hugDir_` 0x5a, `hugCounter_`
 * 0x59, `hugLastDist_` 0x1e, `hugTimer_` 0x42).
 * \param newHeading Set to the heading the ped should take
 * \return The hug state (0x0e HUG_RIGHT / 0x0f HUG_LEFT), or 0 when the ped is
 *     fully blocked
 */
int decideOnHugDirection(Mission *pMission, PedInstance *pPed, int step,
        int timerArg, const WorldPoint &dest, uint8_t &newHeading);

/*!
 * Port of `check_point1` (0x12400): the ground altitude at the world point
 * (x, y, z) for a tile of the given type (the original `h_col[tile]`). The
 * tile types are the engine's `Tile::EType` values, which match the original's
 * `h_col` column types exactly. `kTrainStop` (type 16) needs the mission to
 * find a train on the tile; pass nullptr when no train can be present.
 */
int checkPoint1(int x, int y, int z, int type,
        const Mission *pMission = nullptr);

/*!
 * Port of `check_point2` (0x125f0): like `check_point1`, but the column
 * handlers for the road-side/curve/mark types (6..9, 11, 15) raise the
 * surface by 0x100 instead of 0x80.
 */
int checkPoint2(int x, int y, int z, int type,
        const Mission *pMission = nullptr);

/*!
 * Port of `get_altitude_point1` (0x122d0): probes the column at z+0x7f, z-1
 * and z-0x81 and returns the first non-zero `check_point1` altitude. The tile
 * type of every probe is looked up from the mission map (the original reads
 * `h_col[data_55358[..]]` inside `check_point1`).
 */
int getAltitudePoint1(const Mission *pMission, int x, int y, int z);

/*!
 * Port of `get_altitude_point2` (0x12340): same three probes, using
 * `check_point2`.
 */
int getAltitudePoint2(const Mission *pMission, int x, int y, int z);

/*!
 * Port of the `jpt_2FDBB` dispatch used by `i_can_walk_here`: types
 * {0, 6, 7, 8, 9, 11, 15} use `get_altitude_point1`, the rest use
 * `get_altitude_point2`.
 * \param objectType The tile type of the object's own column (the original
 *     `h_col[data_55358[..]]` of the object tile).
 * \param forcePoint1 The object-flag short-circuit: when true, always use
 *     `get_altitude_point1` (original `i_can_walk_here` tests person[0x1c] bit 1
 *     and person[0x1d] bit 3 before the dispatch).
 */
int getAltitude(const Mission *pMission, int x, int y, int z, int objectType,
        bool forcePoint1 = false);

/*!
 * Port of `i_can_walk_here` (0x2fd20): the point is walkable when the ground
 * altitude found by the dispatched `get_altitude_point*` is within 0x20 of z.
 * The dispatch type is the object's own column type at (objectPos.x,
 * objectPos.y, objectPos.z - 1), as the original does for the object tile,
 * while the altitude probes use the (x, y, z) cursor point.
 * \param pMission The mission map holding the column types.
 * \param x,y,z The probe (cursor) point.
 * \param objectPos The object's own world position (its tile gives the type).
 * \param forcePoint1 The object-flag short-circuit (see `getAltitude`).
 * \param outDelta Receives `altitude - z` (the original `data_5e128`), which
 *     `personColide` uses to snap the cursor z to the ground.
 */
bool canWalkHere(const Mission *pMission, int x, int y, int z,
        const WorldPoint &objectPos, bool forcePoint1 = false,
        int *outDelta = nullptr);

/*!
 * Convenience overload for callers where the probe point is also the object
 * tile (`objectPos == (x, y, z)`).
 */
bool canWalkHere(const Mission *pMission, int x, int y, int z,
        bool forcePoint1 = false, int *outDelta = nullptr);

/*!
 * Port of the platform steering of `fn_S_PERSON_WANDER` (0x33230): the raw
 * column byte at the ped tile (level `(z - 1) / 128`) is compared to the train
 * platform ids 0x80 (NS) and 0x81 (EW). On an NS platform a heading in
 * [0x80, 0xff] is turned to 0xc0; on an EW platform a heading in [0x40, 0xc0]
 * is turned to 0x80. The caller then enters the wait-for-train state.
 * \param heading Updated in place when the ped is on a platform.
 * \return true when the heading was steered (the original sets state 0x29 and
 *     timer 0x64).
 */
bool steerWanderOnPlatform(const Mission *pMission, const WorldPoint &pos,
        uint8_t &heading);

/*!
 * Port of `move_mapwho` (0x29530) position wrapping: the original wraps a
 * position whose tile is outside [1, 0x7e] (x) / [1, 0x5e] (y) back to the
 * opposite edge before inserting it into the `MapWho` grid.
 */
void wrapMapWhoPosition(int &x, int &y);

/*!
 * Port of `do_a_hug` (0x30cc0): probes up to four directions starting at
 * `heading + offset` (stepping by `-offset`) for a walkable target, applies
 * the distance/timer logic and, when the slide is allowed, sets the ped's
 * heading.
 * \param step The step length (the original person[0x54]).
 * \param offset The direction offset: -0x40 for HUG_RIGHT, +0x40 for HUG_LEFT.
 * \param dest The current destination (the original person[0x2e/0x30]).
 * \return true when the ped should move along the (updated) heading.
 */
bool doAHug(const Mission *pMission, PedInstance *pPed, int step, int offset,
        const WorldPoint &dest);

/*!
 * Port of `there_is_a_road_here` (0x36870): the column type at (x, y, z) is a
 * road type. The original tests h_col >= 6 && <= 9, or == 0x0b, which is the
 * engine's `Tile::isRoad()` set (road sides and road curve).
 */
bool thereIsARoadHere(const Mission *pMission, int x, int y, int z);

/*!
 * Port of `check_for_on_coming_cars` (0x36730): looks at the road type at
 * (x, y, z - 1) and scans the corresponding lane for a moving vehicle heading
 * the lane direction. In the original the vehicle's driver step (person[0x54])
 * must be non-zero; the port approximates that with the driver's moving state.
 * \return true when a car is coming.
 */
bool checkForOnComingCars(const Mission *pMission, int x, int y, int z);

/*!
 * Port of the road handler `func_3140e` of `person_on_block` (0x31340):
 * chooses the heading a pedestrian on a road should walk to leave it. The four
 * one-tile probes (`there_is_a_road_here` at x/y +/- 0x100, on the surface
 * z - 1) pick the side that is not a road.
 * \return The 0x00/0x40/0x80/0xc0 heading (0 when both sides of both axes are
 *         roads).
 */
uint8_t decideRoadExitDirection(const Mission *pMission, int x, int y, int z);

/*!
 * Port of `person_colide` (0x2fc70): probes the cursor (x, y, z) with the
 * ped's object flags, snaps z to the found ground altitude and commits the
 * wrapped cursor position (`move_mapwho`).
 * \return 0 when the ped can move (x, y, z updated), 1 when blocked.
 */
int personColide(const Mission *pMission, PedInstance *pPed, int x, int y,
        int &z);

/*!
 * Port of `i_can_drive_in_this_direction` (0x36c20): whether the road tile one
 * step ahead of the world point (x, y, z) in the cardinal direction `dir` is
 * the road side a vehicle needs to drive on.
 *   0x00 (+y, south) needs `kRoadSideSN` (8)
 *   0x40 (+x, east)  needs `kRoadSideWE` (7)
 *   0x80 (-y, north) needs `kRoadSideNS` (9)
 *   0xc0 (-x, west)  needs `kRoadSideEW` (6)
 * The tile column is looked up at level `(z - 1) / 128`, exactly as the
 * original does (the road sits one level below the vehicle).
 */
bool iCanDriveInThisDirection(const Mission *pMission, int x, int y, int z,
        uint8_t dir);

/*!
 * Port of `vehicle_which_way` (0x36ec0): chooses the next direction of a
 * vehicle. When the vehicle is on an axis that differs from the destination
 * tile, it prefers the direction toward the destination if it is drivable;
 * otherwise it tries the current direction, then minus 0x40, then plus 0x40.
 * Returns the original direction when none is drivable.
 * \param destX,destY The destination world point (the original person[0x2e/0x30]).
 */
uint8_t vehicleWhichWay(const Mission *pMission, int x, int y, int z,
        int destX, int destY, uint8_t dir);

/*!
 * Port of `center_block` (0x36900): eases a world coordinate toward the lane
 * centre `center` inside its tile by at most 0x20 per call, snapping once
 * within 0x20 of it.
 */
int centerBlock(int value, int center);

/*!
 * Port of `there_is_a_car_or_person` (0x36940): the first vehicle or ped on
 * the tile of the world point (x, y, z) whose z high byte matches, ignoring
 * dead objects and `self` itself.
 */
MapObject *thereIsACarOrPerson(Mission *pMission, int x, int y, int z,
        const MapObject *self);

/*!
 * Port of `drive_down_road` (0x36a50): simulates `count` one-tile look-ahead
 * steps from `cursor` in the heading `dir` (following `vehicle_which_way`),
 * stopping when a car or person is in the way. It adjusts `step` (the original
 * person[0x54]) the way `copy_speed` (0x36a20) and `car_break` (0x369d0) do:
 * a collision stops it (or decelerates it when not adjacent); a turn keeps at
 * least half of `maxStep`; a clear road accelerates it by 4 up to `maxStep`.
 * \param pVehicle The moving object (excluded from the collision search).
 * \param invulnerable True when the driver is an agent (person[0x1c] bit 1),
 *     in which case a person blocker is ignored.
 * \param cursor Updated in place to the look-ahead position.
 */
void driveDownRoad(Mission *pMission, MapObject *pVehicle,
        uint8_t dir, bool invulnerable, int count, int destX, int destY,
        int &step, int maxStep, WorldPoint &cursor);

/*!
 * Port of the `move_objects` (0x2b940) vehicle/person overlap: a moving vehicle
 * that overlaps a ped sets its vehicle-hit damage bit, which `affect_person`
 * (0x30600) then turns into the HIT_BY_VEHICLE state (`fn_S_PERSON_HIT_BY_VEHICLE`
 * 0x32f60, instant death for chest armour 0/1).
 * \param pBody One body of the vehicle (the car itself, or one train car).
 */
void runOverPeds(Mission *pMission, MapObject *pBody);

}  // namespace movement
}  // namespace fs_knl

#endif  // FS_KERNEL_MODEL_MOVEMENT_H
