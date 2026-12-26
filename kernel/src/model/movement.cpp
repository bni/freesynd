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

#include "fs-kernel/model/movement.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "fs-kernel/model/mission.h"
#include "fs-kernel/model/ped.h"
#include "fs-kernel/model/damage.h"
#include "fs-kernel/model/trig.h"
#include "fs-kernel/model/vehicle.h"
#include "fs-utils/misc/random.h"

namespace fs_knl {
namespace movement {

int getDist(int dx, int dy) {
    return std::max(std::abs(dx), std::abs(dy));
}

int getRDist(int dx, int dy) {
    // Original getrdist (0x17510): integer floor(sqrt(dx^2 + dy^2)).
    long long s = static_cast<long long>(dx) * dx
        + static_cast<long long>(dy) * dy;
    if (s <= 0) {
        return 0;
    }
    auto r = static_cast<long long>(std::sqrt(static_cast<double>(s)));
    while ((r + 1) * (r + 1) <= s) {
        ++r;
    }
    while (r * r > s) {
        --r;
    }
    return static_cast<int>(r);
}

int getAngle(int dx, int dy) {
    return trig::arctan(static_cast<int16_t>(dx), static_cast<int16_t>(dy));
}

void gotoAngle(WorldPoint &cursor, int step, uint8_t angle) {
    // The original keeps the cursor in 16-bit words; the products fit an int.
    cursor.x += (trig::sin8(angle) * step) >> 8;
    cursor.y += (trig::cos8(angle) * step) >> 8;
}

void gotoZAngle(WorldPoint &cursor, int step, uint8_t angle, uint8_t zangle) {
    gotoAngle(cursor, step, angle);
    cursor.z += (trig::sin8(zangle) * step) >> 8;
}

int gotoPoint(WorldPoint &cursor, int step, int dx, int dy) {
    if (step * step <= dx * dx + dy * dy) {
        int angle = trig::arctan(static_cast<int16_t>(dx), static_cast<int16_t>(dy));
        gotoAngle(cursor, step, static_cast<uint8_t>(angle));
        return angle;
    }
    cursor.x += dx;
    cursor.y += dy;
    return -1;
}

bool canWalkInDirection(Mission *pMission, const WorldPoint &pos, int step,
        uint8_t angle, bool forcePoint1) {
    if (pMission == nullptr) {
        return false;
    }
    WorldPoint target = pos;
    target.x += (trig::sin8(angle) * step) >> 8;
    target.y += (trig::cos8(angle) * step) >> 8;
    return pMission->isWalkableAt(target, pos, forcePoint1);
}

int checkPoint1(int x, int y, int z, int type, const Mission *pMission) {
    // Original check_point1 (0x12400). The `z > 0x600` guard and the
    // `data_55358` + `h_col` lookup are done by the caller via `type`. `base`
    // is z with the sub-tile offset cleared; the handlers add a surface offset.
    if (static_cast<int16_t>(z) > 0x600) {
        return 0;
    }
    const int base = z & 0xff80;
    switch (type) {
        case 0x00:  // kNone: no ground
            return 0;
        case 0x01:  // kSlopeSN
            return base + ((~y & 0xff) >> 1);
        case 0x02:  // kSlopeNS
            return base + ((y & 0xff) >> 1);
        case 0x03:  // kSlopeEW
            return base + ((x & 0xff) >> 1);
        case 0x04:  // kSlopeWE
            return base + ((~x & 0xff) >> 1);
        case 0x0c:  // kHandrailLight
            return (z & ~0xff) + (z & 0x80) + 0x1000;
        case 0x10:  // kTrainStop (func_12520): a surface only under a train
            return pMission != nullptr
                    && pMission->hasTrainAtTile(x / 256, y / 256)
                ? (z & ~0xff) + (z & 0x80) + 0x80
                : 0;
        default:  // flat ground / road / wall types (func_12571)
            return (z & ~0xff) + (z & 0x80) + 0x80;
    }
}

int checkPoint2(int x, int y, int z, int type, const Mission *pMission) {
    // Original check_point2 (0x125f0). Same slopes as check_point1; the flat
    // handler (func_126a7) is +0x100 for types 6..9, 11 and 15 instead of
    // +0x80 (type 12 stays +0x1000, the rest stay +0x80).
    if (static_cast<int16_t>(z) > 0x600) {
        return 0;
    }
    const int base = z & 0xff80;
    switch (type) {
        case 0x00:  // kNone: no ground
            return 0;
        case 0x01:  // kSlopeSN
            return base + ((~y & 0xff) >> 1);
        case 0x02:  // kSlopeNS
            return base + ((y & 0xff) >> 1);
        case 0x03:  // kSlopeEW
            return base + ((x & 0xff) >> 1);
        case 0x04:  // kSlopeWE
            return base + ((~x & 0xff) >> 1);
        case 0x06:  // kRoadSideEW
        case 0x07:  // kRoadSideWE
        case 0x08:  // kRoadSideSN
        case 0x09:  // kRoadSideNS
        case 0x0b:  // kRoadCurve
        case 0x0f:  // kRoadMark (func_126a7)
            return (z & ~0xff) + (z & 0x80) + 0x100;
        case 0x0c:  // kHandrailLight (func_1270f)
            return (z & ~0xff) + (z & 0x80) + 0x1000;
        case 0x10:  // kTrainStop (func_12720): +0x80 under a train, else 0
            return pMission != nullptr
                    && pMission->hasTrainAtTile(x / 256, y / 256)
                ? (z & ~0xff) + (z & 0x80) + 0x80
                : 0;
        default:  // kGround / kWall / kRoof / kRoadPedCross / (func_12773)
            return (z & ~0xff) + (z & 0x80) + 0x80;
    }
}

/*!
 * Original `h_col[data_55358[...]]`: the column type at the world point
 * (x, y, z). The port derives it from the mission map, which holds the same
 * tile numbers (`Tile::EType` == the original h_col value). The original
 * truncates to the tile column (x / 256, y / 256, z / 128).
 */
int tileTypeAt(const Mission *pMission, int x, int y, int z) {
    if (pMission == nullptr) {
        return 0;
    }
    Map *pMap = pMission->map();
    if (pMap == nullptr) {
        return 0;
    }
    int tx = x / 256;
    int ty = y / 256;
    int tz = z / 128;
    if (tx < 0 || ty < 0 || tz < 0
            || tx >= pMap->maxTx() || ty >= pMap->maxTy()
            || tz >= pMap->maxTz()) {
        return 0;
    }
    fs_eng::Tile *pTile = pMap->getTileAt(tx, ty, tz);
    return pTile == nullptr ? 0 : static_cast<int>(pTile->type());
}

/*!
 * The raw tile number at the world point (x, y, z) (the original `data_55358`
 * column byte). Unlike `tileTypeAt`, this is the tile *id* the original
 * compares against 0x80/0x81 in `fn_S_PERSON_WANDER`.
 */
static int tileIdAt(const Mission *pMission, int x, int y, int z) {
    if (pMission == nullptr) {
        return 0;
    }
    Map *pMap = pMission->map();
    if (pMap == nullptr) {
        return 0;
    }
    int tx = x / 256;
    int ty = y / 256;
    int tz = z / 128;
    if (tx < 0 || ty < 0 || tz < 0
            || tx >= pMap->maxTx() || ty >= pMap->maxTy()
            || tz >= pMap->maxTz()) {
        return 0;
    }
    return pMap->getTileIdAt(tx, ty, tz);
}

int getAltitudePoint1(const Mission *pMission, int x, int y, int z) {
    // Original get_altitude_point1 (0x122d0): probe z+0x7f, then z-1, then
    // z-0x81; return the first non-zero check_point1 result. When the third
    // probe falls below zero, return the sub-tile bit (z - 0x80) & 0x80.
    int probe = static_cast<int16_t>(z + 0x7f);
    int altitude = checkPoint1(x, y, probe,
        tileTypeAt(pMission, x, y, probe), pMission);
    if ((altitude & 0xffff) != 0) {
        return altitude;
    }
    probe = static_cast<int16_t>(probe - 0x80);
    altitude = checkPoint1(x, y, probe,
        tileTypeAt(pMission, x, y, probe), pMission);
    if ((altitude & 0xffff) != 0) {
        return altitude;
    }
    probe = static_cast<int16_t>(probe - 0x80);
    if (static_cast<int16_t>(probe) < 0) {
        return probe + 1 & 0x80;
    }
    altitude = checkPoint1(x, y, probe,
        tileTypeAt(pMission, x, y, probe), pMission);
    if ((altitude & 0xffff) != 0) {
        return altitude;
    }
    return probe & 0x80;
}

int getAltitudePoint2(const Mission *pMission, int x, int y, int z) {
    // Original get_altitude_point2 (0x12340): same probes as point1, using
    // check_point2.
    int probe = static_cast<int16_t>(z + 0x7f);
    int altitude = checkPoint2(x, y, probe,
        tileTypeAt(pMission, x, y, probe), pMission);
    if ((altitude & 0xffff) != 0) {
        return altitude;
    }
    probe = static_cast<int16_t>(probe - 0x80);
    altitude = checkPoint2(x, y, probe,
        tileTypeAt(pMission, x, y, probe), pMission);
    if ((altitude & 0xffff) != 0) {
        return altitude;
    }
    probe = static_cast<int16_t>(probe - 0x80);
    if (static_cast<int16_t>(probe) < 0) {
        return probe + 1 & 0x80;
    }
    altitude = checkPoint2(x, y, probe,
        tileTypeAt(pMission, x, y, probe), pMission);
    if ((altitude & 0xffff) != 0) {
        return altitude;
    }
    return probe & 0x80;
}

int getAltitude(const Mission *pMission, int x, int y, int z, int objectType,
        bool forcePoint1) {
    // Original i_can_walk_here tests the object flags first: when set, it
    // always takes get_altitude_point1 (jump_2fdc8) and skips jpt_2FDBB.
    if (forcePoint1) {
        return getAltitudePoint1(pMission, x, y, z);
    }
    // Original jpt_2FDBB: types {0,6,7,8,9,11,15} take get_altitude_point1.
    switch (objectType) {
        case 0x00:
        case 0x06:
        case 0x07:
        case 0x08:
        case 0x09:
        case 0x0b:
        case 0x0f:
            return getAltitudePoint1(pMission, x, y, z);
        default:
            return getAltitudePoint2(pMission, x, y, z);
    }
}

bool canWalkHere(const Mission *pMission, int x, int y, int z,
        const WorldPoint &objectPos, bool forcePoint1, int *outDelta) {
    // Original i_can_walk_here (0x2fd20): the object's own column type (at
    // z - 1, as the original decrements the object z before the lookup) picks
    // the point variant; the point is walkable when the found altitude is
    // within 0x20 of z. `data_5e128` stores altitude - z for person_colide.
    int objectType = tileTypeAt(pMission, objectPos.x, objectPos.y,
        objectPos.z - 1);
    int altitude = getAltitude(pMission, x, y, z, objectType, forcePoint1);
    int diff = altitude - z;
    if (outDelta != nullptr) {
        *outDelta = diff;
    }
    return diff >= -0x20 && diff <= 0x20;
}

bool canWalkHere(const Mission *pMission, int x, int y, int z,
        bool forcePoint1, int *outDelta) {
    WorldPoint objectPos;
    objectPos.x = x;
    objectPos.y = y;
    objectPos.z = z;
    return canWalkHere(pMission, x, y, z, objectPos, forcePoint1, outDelta);
}

void wrapMapWhoPosition(int &x, int &y) {
    // Original move_mapwho (0x29530): wrap the position when its tile is
    // outside [1, 0x7e] on x or [1, 0x5e] on y.
    int tx = x >> 8;
    int ty = y >> 8;
    if (tx < 0x1) {
        x = 0x7e00;
    }
    if (ty < 0x1) {
        y = 0x5e00;
    }
    if (tx >= 0x7f) {
        x = 0x200;
    }
    if (ty >= 0x5f) {
        y = 0x200;
    }
}

bool steerWanderOnPlatform(const Mission *pMission, const WorldPoint &pos,
        uint8_t &heading) {
    // Original fn_S_PERSON_WANDER (0x33230): look up the raw column byte at
    // the ped's tile (level (z - 1) / 128) and steer on train platforms.
    int tile = tileIdAt(pMission, pos.x, pos.y, pos.z - 1);
    if (tile == 0x80) {  // Train platform, North-South
        if (heading >= 0x80) {
            heading = 0xc0;
            return true;
        }
    } else if (tile == 0x81) {  // Train platform, East-West
        if (heading >= 0x40 && heading <= 0xc0) {
            heading = 0x80;
            return true;
        }
    }
    return false;
}

bool doAHug(const Mission *pMission, PedInstance *pPed, int step, int offset,
        const WorldPoint &dest) {
    // Original do_a_hug (0x30cc0).
    if (pPed == nullptr) {
        return false;
    }
    WorldPoint pos(pPed->position());
    bool forcePoint1 = pPed->walkProbeUsesPoint1();
    auto heading = static_cast<uint8_t>(pPed->direction());
    auto candidate = static_cast<uint8_t>(heading + offset);
    int count = 0;
    while (count < 4) {
        WorldPoint target = pos;
        target.x += (trig::sin8(candidate) * step) >> 8;
        target.y += (trig::cos8(candidate) * step) >> 8;
        if (canWalkHere(pMission, target.x, target.y, target.z, pos,
                forcePoint1)) {
            break;
        }
        candidate = static_cast<uint8_t>(candidate - offset);
        ++count;
    }

    // The original returns 0 unless the destination got closer or the found
    // direction matches the recorded hug/wall direction.
    int rdist = getRDist(dest.x - pos.x, dest.y - pos.y);
    uint8_t hugDir = pPed->hugDir();
    bool allow = true;
    if (rdist < pPed->hugLastDist()) {
        auto a = static_cast<uint8_t>(hugDir - offset);
        if (a == candidate) {
            allow = true;
        } else if (static_cast<uint8_t>(hugDir + 0x80) != candidate) {
            allow = false;
        }
    }
    if (!allow) {
        return false;
    }

    // The original decrements the timer and bails out at 0, then requires a
    // non-zero hug counter.
    int timer = pPed->hugTimer() - 1;
    pPed->setHugTimer(timer);
    if (timer == 0 || pPed->hugCounter() == 0) {
        return false;
    }

    if (candidate != heading) {
        pPed->setHugCounter(static_cast<uint8_t>(pPed->hugCounter() - 1));
    } else {
        pPed->setHugCounter(4);
    }
    pPed->setDirection(candidate);
    return true;
}

bool thereIsARoadHere(const Mission *pMission, int x, int y, int z) {
    // Original there_is_a_road_here (0x36870).
    int type = tileTypeAt(pMission, x, y, z);
    return (type >= 0x06 && type <= 0x09) || type == 0x0b;
}

namespace {

/*!
 * One lane scan of `check_for_on_coming_cars`. `start` is the first cell
 * offset (in 256-unit tiles) and `dx`/`dy` the step; the original scans six
 * cells. `dir` is the vehicle heading that counts as coming.
 */
bool checkLane(const Mission *pMission, int x, int y, int z, int start, int dx,
        int dy, uint8_t dir) {
    for (int k = 0; k < 6; ++k) {
        int cx = x + (start + k) * dx;
        int cy = y + (start + k) * dy;
        for (size_t i = 0; i < pMission->numVehicles(); ++i) {
            Vehicle *pV = pMission->vehicle(i);
            if (pV == nullptr) {
                continue;
            }
            int vz = pV->tileZ() * 128 + pV->offZ();
            if ((vz & 0xff00) != (z & 0xff00)) {
                continue;
            }
            if (cx / 256 != pV->tileX() || cy / 256 != pV->tileY()) {
                continue;
            }
            if (pV->direction() != dir) {
                continue;
            }
            auto pCar = dynamic_cast<GenericCar *>(pV);
            if (pCar == nullptr) {
                continue;
            }
            PedInstance *pDriver = pCar->getDriver();
            if (pDriver == nullptr || !pDriver->isMoving()) {
                continue;
            }
            return true;
        }
    }
    return false;
}

}  // namespace

bool checkForOnComingCars(const Mission *pMission, int x, int y, int z) {
    // Original check_for_on_coming_cars (0x36730): dispatch on the road type.
    int type = tileTypeAt(pMission, x, y, z - 1);
    switch (type) {
        case 0x06:  // kRoadSideEW: scan the westbound lane (x decreasing start)
            return checkLane(pMission, x, y, z, -1, 0x100, 0, 0xc0);
        case 0x07:  // kRoadSideWE: scan the eastbound lane
            return checkLane(pMission, x, y, z, 0, -0x100, 0, 0x40);
        case 0x08:  // kRoadSideSN: scan the northbound lane (y decreasing start)
            return checkLane(pMission, x, y, z, 1, 0, -0x100, 0x00);
        case 0x09:  // kRoadSideNS: scan the southbound lane
            return checkLane(pMission, x, y, z, -1, 0, 0x100, 0x80);
        case 0x0b:  // kRoadCurve: any lane
            return checkLane(pMission, x, y, z, -1, 0x100, 0, 0xc0)
                || checkLane(pMission, x, y, z, 0, -0x100, 0, 0x40)
                || checkLane(pMission, x, y, z, 1, 0, -0x100, 0x00)
                || checkLane(pMission, x, y, z, -1, 0, 0x100, 0x80);
        default:
            return false;
    }
}

uint8_t decideRoadExitDirection(const Mission *pMission, int x, int y, int z) {
    // Original func_3140e (person_on_block road handler). `xl`/`yl` are the
    // sub-tile offsets; each axis probes one tile on both sides (surface z-1).
    const int surfaceZ = z - 1;
    const int xl = x & 0xff;
    const int yl = y & 0xff;
    int dir = 0;

    if (xl < 0x80) {
        if (thereIsARoadHere(pMission, x - 0x100, y, surfaceZ)) {
            if (!thereIsARoadHere(pMission, x + 0x100, y, surfaceZ)) {
                dir = 0x40;
            }
        } else {
            dir = 0xc0;
        }
    } else {
        if (thereIsARoadHere(pMission, x + 0x100, y, surfaceZ)) {
            if (!thereIsARoadHere(pMission, x - 0x100, y, surfaceZ)) {
                dir = 0xc0;
            }
        } else {
            dir = 0x40;
        }
    }

    if (dir == 0) {
        if (yl < 0x80) {
            if (!thereIsARoadHere(pMission, x, y - 0x100, surfaceZ)) {
                dir = 0x80;
            }
        } else if (thereIsARoadHere(pMission, x, y + 0x100, surfaceZ)
                && !thereIsARoadHere(pMission, x, y - 0x100, surfaceZ)) {
            dir = 0x80;
        }
    }

    return static_cast<uint8_t>(dir);
}

int personColide(const Mission *pMission, PedInstance *pPed, int x, int y,
        int &z) {
    // Original person_colide (0x2fc70).
    if (pPed == nullptr) {
        return 1;
    }
    int delta = 0;
    WorldPoint objectPos(pPed->position());
    if (!canWalkHere(pMission, x, y, z, objectPos,
            pPed->walkProbeUsesPoint1(), &delta)) {
        return 1;
    }
    z += delta;
    wrapMapWhoPosition(x, y);
    WorldPoint pos;
    pos.x = x;
    pos.y = y;
    pos.z = z;
    pPed->setPosition(pos);
    return 0;
}

bool iCanDriveInThisDirection(const Mission *pMission, int x, int y, int z,
        uint8_t dir) {
    // Original i_can_drive_in_this_direction (0x36c20). The four cardinal
    // directions step one tile (0x100) ahead and require the matching road-side
    // column type. The column is read one level below the vehicle: z - 1.
    int dx = 0;
    int dy = 0;
    int expected = 0;
    switch (dir) {
        case 0x00: dy = 0x100; expected = 0x08; break;   // south, kRoadSideSN
        case 0x40: dx = 0x100; expected = 0x07; break;   // east, kRoadSideWE
        case 0x80: dy = -0x100; expected = 0x09; break;  // north, kRoadSideNS
        case 0xc0: dx = -0x100; expected = 0x06; break;  // west, kRoadSideEW
        default: return false;
    }
    // The original masks x to its tile and wraps y modulo 96 tiles (0x6000).
    int tx = ((x + dx) & 0xff00) >> 8;
    int yv = (y + dy) % 0x6000;
    if (yv < 0) {
        yv += 0x6000;
    }
    int ty = yv >> 8;
    int tz = (z - 1) >> 7;
    return tileTypeAt(pMission, tx * 256, ty * 256, tz * 128) == expected;
}

uint8_t vehicleWhichWay(const Mission *pMission, int x, int y, int z,
        int destX, int destY, uint8_t dir) {
    // Original vehicle_which_way (0x36ec0) works on tile coordinates.
    const int xt = x >> 8;
    const int yt = y >> 8;
    if (dir == 0x00 || dir == 0x80) {
        // Moving on the y axis: turn toward the destination on x, if drivable.
        const int dxt = destX >> 8;
        if (xt != dxt) {
            uint8_t preferred = dxt > xt ? 0x40 : 0xc0;
            if (iCanDriveInThisDirection(pMission, x, y, z, preferred)) {
                return preferred;
            }
        }
    } else if (dir == 0x40 || dir == 0xc0) {
        // Moving on the x axis: turn toward the destination on y, if drivable.
        const int dyt = destY >> 8;
        if (yt != dyt) {
            uint8_t preferred = dyt > yt ? 0x00 : 0x80;
            if (iCanDriveInThisDirection(pMission, x, y, z, preferred)) {
                return preferred;
            }
        }
    } else {
        return dir;
    }

    if (iCanDriveInThisDirection(pMission, x, y, z, dir)) {
        return dir;
    }
    uint8_t turn = static_cast<uint8_t>(dir - 0x40);
    if (iCanDriveInThisDirection(pMission, x, y, z, turn)) {
        return turn;
    }
    turn = static_cast<uint8_t>(dir + 0x40);
    if (iCanDriveInThisDirection(pMission, x, y, z, turn)) {
        return turn;
    }
    return dir;
}

int centerBlock(int value, int center) {
    // Original center_block (0x36900): the low byte is the in-tile offset.
    const int offset = (value & 0xff) - center;
    const int target = (value & 0xff00) + center;
    if (offset >= -0x20 && offset <= 0x20) {
        return target;
    }
    return offset < -0x20 ? value + 0x20 : value - 0x20;
}

MapObject *thereIsACarOrPerson(Mission *pMission, int x, int y, int z,
        const MapObject *self) {
    // Original there_is_a_car_or_person (0x36940): the first vehicle or person
    // on the tile whose z high byte matches. The original walks the MapWho
    // grid; the port scans the mission lists, which holds the same objects.
    if (pMission == nullptr) {
        return nullptr;
    }
    const int tx = x / 256;
    const int ty = y / 256;
    const int tz = z / 128;
    const int zhi = z & 0xff00;
    auto matches = [&](MapObject *obj) {
        if (obj == nullptr || static_cast<const MapObject *>(obj) == self) {
            return false;
        }
        const WorldPoint p(obj->position());
        if (p.x / 256 != tx || p.y / 256 != ty || p.z / 128 != tz) {
            return false;
        }
        if ((p.z & 0xff00) != zhi) {
            return false;
        }
        if (obj->is(MapObject::kNaturePed)) {
            auto *pPed = static_cast<PedInstance *>(obj);
            // Peds riding in a vehicle are not on the map (the original flags).
            return !pPed->isDead() && !pPed->isInVehicle();
        }
        if (obj->is(MapObject::kNatureVehicle)) {
            return !static_cast<Vehicle *>(obj)->isDead();
        }
        return false;
    };
    for (size_t i = 0; i < pMission->numVehicles(); ++i) {
        MapObject *obj = pMission->vehicle(i);
        if (matches(obj)) {
            return obj;
        }
    }
    for (size_t i = 0; i < pMission->numPeds(); ++i) {
        MapObject *obj = pMission->ped(i);
        if (matches(obj)) {
            return obj;
        }
    }
    return nullptr;
}

void driveDownRoad(Mission *pMission, MapObject *pVehicle,
        uint8_t dir, bool invulnerable, int count, int destX, int destY,
        int &step, int maxStep, WorldPoint &cursor) {
    // Original drive_down_road (0x36a50). `firstTurn` is the original `esi`:
    // the first look-ahead step that differs from the original heading, or 999
    // after a collision.
    const uint8_t originalDir = dir;
    int firstTurn = -1;
    int i = 0;

    for (; i < count; ++i) {
        dir = vehicleWhichWay(pMission, cursor.x, cursor.y, cursor.z,
            destX, destY, dir);
        if (dir != originalDir && firstTurn == -1) {
            firstTurn = i;
        }
        cursor.x += trig::sin8(dir);
        cursor.y += trig::cos8(dir);

        if (i >= 3) {
            continue;  // the original only checks the first 3 steps
        }
        MapObject *hit = thereIsACarOrPerson(pMission, cursor.x, cursor.y,
            cursor.z, pVehicle);
        if (hit == nullptr) {
            continue;
        }
        if (hit->is(MapObject::kNatureVehicle)) {
            // car_break (0x369d0): slow to the blocker's step minus 8, or stop
            // when adjacent. The blocker's step is its driver's person[0x54].
            const int blockerStep = static_cast<Vehicle *>(hit)->speed();
            step = i >= 1 ? std::max(0, blockerStep - 8) : 0;
        } else {
            // A person: agents (person[0x1c] bit 1) are ignored.
            if (invulnerable) {
                continue;
            }
            // copy_speed (0x36a20): slow by 0x10, or stop when adjacent.
            step = i >= 1 ? std::max(0, step - 0x10) : 0;
        }
        firstTurn = 999;
        break;
    }

    // After a collision the original keeps simulating the remaining steps.
    for (; i < count; ++i) {
        dir = vehicleWhichWay(pMission, cursor.x, cursor.y, cursor.z,
            destX, destY, dir);
        if (dir != originalDir && firstTurn == -1) {
            firstTurn = i;
        }
        cursor.x += trig::sin8(dir);
        cursor.y += trig::cos8(dir);
    }

    if (firstTurn >= 0 && firstTurn < count) {
        // A turn was available: decelerate by 8 but keep at least half speed.
        step = std::max(0, step - 8);
        const int half = maxStep / 2;
        if (step < half) {
            step = half;
        }
    } else if (firstTurn == -1) {
        // Clear road: accelerate by 4 up to the maximum step.
        step = std::min(step + 4, maxStep);
    }
}

int quickDecideOnHugDirection(Mission *pMission, const WorldPoint &pos,
        int step, uint8_t heading, uint8_t &newHeading, bool forcePoint1) {
    // The original quantizes the heading to a multiple of 0x40, minus 0x40, and
    // advances while the next quadrant is still walkable, stopping at the first
    // blocked one (the wall to hug).
    int angle = (((static_cast<int>(heading) + 0x20) >> 6) << 6) - 0x40;
    angle &= 0xff;
    int count = 0;
    while (count < 4 && canWalkInDirection(pMission, pos, step,
            static_cast<uint8_t>(angle), forcePoint1)) {
        angle = angle + 0x40 & 0xff;
        ++count;
    }

    // Only a cardinal quadrant changes the heading (original jump_3075f/3077b).
    newHeading = heading;
    if ((angle & 0x3f) != 0) {
        return angle;
    }
    // Signed 8-bit comparison, like the original `movsbl`.
    if (static_cast<int8_t>(angle) >= static_cast<int8_t>(heading)) {
        newHeading = static_cast<uint8_t>(angle - 0x40);
        return 0x0f;
    }
    newHeading = static_cast<uint8_t>(angle + 0x40);
    return 0x0e;
}

int quickDecideOnHugDirection(Mission *pMission, PedInstance *pPed, int step,
        int timerArg, const WorldPoint &dest, uint8_t &newHeading) {
    // Original quick_decide_on_hug_direction (0x306d0) for a real ped: also
    // stores the hug state used by do_a_hug.
    WorldPoint pos(pPed->position());
    auto heading = static_cast<uint8_t>(pPed->direction());
    bool forcePoint1 = pPed->walkProbeUsesPoint1();
    int angle = (((static_cast<int>(heading) + 0x20) >> 6) << 6) - 0x40;
    angle &= 0xff;
    int count = 0;
    while (count < 4 && canWalkInDirection(pMission, pos, step,
            static_cast<uint8_t>(angle), forcePoint1)) {
        angle = angle + 0x40 & 0xff;
        ++count;
    }

    pPed->setHugLastDist(getRDist(dest.x - pos.x, dest.y - pos.y));
    pPed->setHugDir(static_cast<uint8_t>(angle));
    pPed->setHugCounter(4);
    pPed->setHugTimer(timerArg);

    newHeading = heading;
    if ((angle & 0x3f) != 0) {
        return angle;
    }
    if (static_cast<int8_t>(angle) >= static_cast<int8_t>(heading)) {
        newHeading = static_cast<uint8_t>(angle - 0x40);
        return 0x0f;
    }
    newHeading = static_cast<uint8_t>(angle + 0x40);
    return 0x0e;
}

namespace {

/*!
 * Port of `i_can_walk_here_quick` (0x2fe70): like `canWalkHere`, but the
 * altitude tolerance is 0x40 (not 0x20) and the object's own column drives the
 * point1/point2 dispatch. Returns `altitude - z` in `outDelta` (the original
 * `data_5e128`).
 */
bool canWalkHereQuick(const Mission *pMission, int x, int y, int z,
        const WorldPoint &objectPos, bool forcePoint1, int *outDelta) {
    int objectType = tileTypeAt(pMission, objectPos.x, objectPos.y,
        objectPos.z - 1);
    int altitude = getAltitude(pMission, x, y, z, objectType, forcePoint1);
    int diff = altitude - z;
    if (outDelta != nullptr) {
        *outDelta = diff;
    }
    return diff >= -0x40 && diff <= 0x40;
}

/*!
 * `i_cant_walk_in_this_direction_quick` (0x2fff0): the quick probe (step 0x80,
 * ±0x40 tolerance) used by the first pass of `decide_on_hug_direction`.
 */
bool canWalkInDirectionQuick(const Mission *pMission, const WorldPoint &pos,
        bool forcePoint1, uint8_t angle) {
    WorldPoint target = pos;
    target.x += (trig::sin8(angle) * 0x80) >> 8;
    target.y += (trig::cos8(angle) * 0x80) >> 8;
    return canWalkHereQuick(pMission, target.x, target.y, pos.z, pos,
        forcePoint1, nullptr);
}

/*!
 * A simulated person for `decide_on_hug_direction`: the original copies the
 * person struct and forces its step to 0x80.
 */
struct HugSim {
    WorldPoint pos;
    uint8_t heading;
    int lastDist;
    int delta;
};

/*!
 * `check_a_hug` (0x30db0): advances the simulated heading by `delta`, then
 * probes up to four directions stepping by `-delta` until one is walkable.
 * `sim.delta` receives the ground offset `altitude - z`.
 */
void checkAHug(const Mission *pMission, HugSim &sim, int delta,
        bool forcePoint1) {
    sim.heading = static_cast<uint8_t>(sim.heading + delta);
    for (int i = 0; i < 4; ++i) {
        int x = sim.pos.x + ((trig::sin8(sim.heading) * 0x80) >> 8);
        int y = sim.pos.y + ((trig::cos8(sim.heading) * 0x80) >> 8);
        if (canWalkHereQuick(pMission, x, y, sim.pos.z, sim.pos, forcePoint1,
                &sim.delta)) {
            return;
        }
        sim.heading = static_cast<uint8_t>(sim.heading - delta);
    }
}

}  // namespace

int decideOnHugDirection(Mission *pMission, PedInstance *pPed, int step,
        int timerArg, const WorldPoint &dest, uint8_t &newHeading) {
    // Original decide_on_hug_direction (0x307b0): a 32-step, two-sided wall
    // simulation. `c8`/`c4` are the blocked (wall) directions found by the
    // quick and full probes, `left`/`right` simulate hugging each side of the
    // wall and the side that gets closest to the destination wins.
    const WorldPoint pos(pPed->position());
    const int rdist = getRDist(dest.x - pos.x, dest.y - pos.y);
    const bool forcePoint1 = pPed->walkProbeUsesPoint1();
    const uint8_t dirStart = static_cast<uint8_t>(
        ((((pPed->direction() + 0x20) >> 6) << 6) - 0x40) & 0xff);

    uint8_t c8 = dirStart;
    int quickCount = 0;
    while (quickCount < 4
            && canWalkInDirectionQuick(pMission, pos, forcePoint1, c8)) {
        c8 = static_cast<uint8_t>(c8 + 0x40);
        ++quickCount;
    }
    uint8_t c4 = dirStart;
    int fullCount = 0;
    while (fullCount < 4
            && canWalkInDirection(pMission, pos, step, c4, forcePoint1)) {
        c4 = static_cast<uint8_t>(c4 + 0x40);
        ++fullCount;
    }

    if (fullCount >= 4) {
        // Fully blocked (original jump_30bfb): probe half a quadrant ahead,
        // add a random ±0x20 jitter and walk that way.
        uint8_t dir = static_cast<uint8_t>(dirStart + 0x20);
        int count = 0;
        while (count < 4
                && canWalkInDirection(pMission, pos, step, dir, forcePoint1)) {
            dir = static_cast<uint8_t>(dir + 0x40);
            ++count;
        }
        int jitter = (static_cast<int>(fs_utl::Random::nextU(2)) * 2 - 1) << 5;
        newHeading = static_cast<uint8_t>(dir + jitter);
        return 0;
    }

    pPed->setHugDir(c4);
    pPed->setHugTimer(timerArg);
    pPed->setHugCounter(4);
    pPed->setHugLastDist(rdist);

    HugSim left;
    left.pos = pos;
    left.heading = static_cast<uint8_t>(c8 - 0x40);
    left.lastDist = getDist(dest.x - pos.x, dest.y - pos.y);
    left.delta = 0;
    HugSim right;
    right.pos = pos;
    right.heading = static_cast<uint8_t>(c8 + 0x40);
    right.lastDist = getDist(dest.x - pos.x, dest.y - pos.y);
    right.delta = 0;

    int leftBest = 0, leftBestIter = 0;
    int rightBest = 0, rightBestIter = 0;

    for (int i = 0; i < 0x20; ++i) {
        // Right wall simulation (delta -0x40).
        checkAHug(pMission, right, -0x40, forcePoint1);
        if ((right.pos.x >> 8) == (dest.x >> 8)
                && (right.pos.y >> 8) == (dest.y >> 8)) {
            newHeading = static_cast<uint8_t>(c4 + 0x40);
            return 0x0e;
        }
        right.pos.x += ((trig::sin8(right.heading) * 0x80) >> 8);
        right.pos.y += ((trig::cos8(right.heading) * 0x80) >> 8);
        right.pos.z += right.delta;
        int d = getDist(dest.x - right.pos.x, dest.y - right.pos.y);
        if (d < right.lastDist) {
            right.lastDist = d;
            rightBest = d;
            rightBestIter = i;
        }

        // Left wall simulation (delta +0x40).
        checkAHug(pMission, left, 0x40, forcePoint1);
        if ((left.pos.x >> 8) == (dest.x >> 8)
                && (left.pos.y >> 8) == (dest.y >> 8)) {
            newHeading = static_cast<uint8_t>(c4 - 0x40);
            return 0x0f;
        }
        left.pos.x += ((trig::sin8(left.heading) * 0x80) >> 8);
        left.pos.y += ((trig::cos8(left.heading) * 0x80) >> 8);
        left.pos.z += left.delta;
        d = getDist(dest.x - left.pos.x, dest.y - left.pos.y);
        if (d < left.lastDist) {
            left.lastDist = d;
            leftBest = d;
            leftBestIter = i;
        }
    }

    // Final selection (original jump_30b09): the side that progressed toward
    // the destination wins; ties are broken with a 0x80 weight on the
    // iteration difference.
    if (leftBestIter == 0) {
        newHeading = static_cast<uint8_t>(c4 + 0x40);
        return 0x0e;
    }
    if (rightBestIter == 0) {
        newHeading = static_cast<uint8_t>(c4 - 0x40);
        return 0x0f;
    }
    if (leftBestIter > rightBestIter) {
        if (rightBest <= leftBest
                || (leftBestIter - rightBestIter) * 0x80
                    >= (rightBest - leftBest)) {
            newHeading = static_cast<uint8_t>(c4 + 0x40);
            return 0x0e;
        }
        newHeading = static_cast<uint8_t>(c4 - 0x40);
        return 0x0f;
    }
    if (rightBest >= leftBest
            || (rightBestIter - leftBestIter) * 0x80
                >= (leftBest - rightBest)) {
        newHeading = static_cast<uint8_t>(c4 - 0x40);
        return 0x0f;
    }
    newHeading = static_cast<uint8_t>(c4 + 0x40);
    return 0x0e;
}

void runOverPeds(Mission *pMission, MapObject *pBody) {
    if (pMission == nullptr || pBody == nullptr) {
        return;
    }
    for (size_t i = 0; i < pMission->numPeds(); ++i) {
        PedInstance *pPed = pMission->ped(i);
        if (pPed == nullptr || pPed->isDead() || pPed->isInVehicle()) {
            continue;
        }
        // The vehicle body half-size plus the ped, in world units.
        if (!pBody->isCloseTo(pPed, 160)) {
            continue;
        }
        DamageToInflict d;
        d.dtype = kDmgTypeCollision;
        d.d_owner = static_cast<ShootableMapObject *>(pBody);
        d.pWeapon = nullptr;
        d.dvalue = 1024;
        d.ddir = -1;
        d.originLocW = WorldPoint(pBody->position());
        d.aimedLocW = WorldPoint(pPed->position());
        pPed->handleHit(d);
    }
}

}  // namespace movement
}  // namespace fs_knl
