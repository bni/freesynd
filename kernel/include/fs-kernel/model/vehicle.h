/*
 *  Revolt - a remaster of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2005  Stuart Binge  <skbinge@gmail.com>
 *   Copyright (C) 2005  Joost Peters  <joostp@users.sourceforge.net>
 *   Copyright (C) 2006  Trent Waddington <qg@biodome.org>
 *   Copyright (C) 2006  Tarjei Knapstad <tarjei.knapstad@gmail.com>
 *   Copyright (C) 2010  Bohdan Stelmakh <chamel@users.sourceforge.net> 
 *   Copyright (C) 2013, 2025-2026  Benoit Blancard <benblan@users.sourceforge.net>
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

#ifndef VEHICLE_H
#define VEHICLE_H

#include <string>

#include "fs-kernel/model/mapobject.h"
#include "fs-kernel/model/map.h"
#include "ped.h"

namespace fs_knl {

/*!
 * Generic class for all transports.
 * Transport can be driven or not.
 */
class Vehicle : public ShootableMovableMapObject{
public:
    static const uint8_t kVehicleTypeLargeArmored;
    static const uint8_t kVehicleTypeLargeArmoredDamaged;
    static const uint8_t kVehicleTypeTrainHead;
    static const uint8_t kVehicleTypeTrainBody;
    static const uint8_t kVehicleTypeRegularCar;
    static const uint8_t kVehicleTypeFireFighter;
    static const uint8_t kVehicleTypeSmallArmored;
    static const uint8_t kVehicleTypePolice;
    static const uint8_t kVehicleTypeMedics;

    Vehicle(uint16_t anId, uint8_t aType, Map *pMap, int maxSpeed) :
        ShootableMovableMapObject(anId, pMap, MapObject::kNatureVehicle, maxSpeed) {
        type_ = aType;
    }

    virtual ~Vehicle() {}

    //! Animation used when the vehicle is ok
    uint16_t regularAnimation() { return regularAnimation_; }
    //! Animation used when the vehicle is burnt
    uint16_t burntAnimation() { return burntAnimation_; }

    void draw(const Point2D &screenPos) override;

    //! Return type of vehicle
    uint8_t getType() { return type_; }
    //! Return true if vehicle is a car
    bool isCar() { return type_ != kVehicleTypeTrainHead && type_ != kVehicleTypeTrainBody; }

    //! Adds the given ped to the list of passengers
    virtual void addPassenger(PedInstance *p);
    //! Removes the passenger from the vehicle
    virtual void dropPassenger(PedInstance *p);

    //! Returns true if given ped is in the vehicle
    bool containsPed(PedInstance *p) {
        for (std::list<PedInstance *>::iterator it = passengers_.begin();
        it != passengers_.end(); it++)
        {
            if ((*it)->id() == p->id()) {
                return true;
            }
        }
        return false;
    }
    //! Returns true if the vehicle contains one of our agent
    bool containsOurAgents();

    /*!
     * @brief Build vehicle animations using the base animation.
     */
    void setAnimations(uint16_t baseSpriteAnimationId);

protected:
    void doUpdateState([[maybe_unused]] uint32_t elapsed) override;
    void handleAnimationEnded() override;

protected:
    /*! The passengers of the vehicle.*/
    std::list <PedInstance *> passengers_;
    //! Animation used when the vehicle is ok
    uint16_t regularAnimation_;
    //! Animation used when the vehicle is burning
    uint16_t burningAnimation_;
    //! Animation used after the vehicle has finished burning
    uint16_t burntAnimation_;

private:
    /*! Type of vehicle.*/
    uint8_t type_;
};

/*!
 * This class represents a playable car on a map.
 */
class GenericCar : public Vehicle
{
public:
    GenericCar(uint16_t id, uint8_t aType, Map *pMap, int maxSpeed);
    virtual ~GenericCar() {}

    //! See ShootableMovableMapObject::initMovementToDestination()
    bool initMovementToDestination(Mission *m, const TilePoint &destinationPt) override;

    //! @copydoc ShootableMovableMapObject::doMove()
    bool doMove(uint32_t elapsed) override;

    //! Adds the given ped to the list of passengers
    void addPassenger(PedInstance *p) override;
    //! Removes the passenger from the vehicle
    void dropPassenger(PedInstance *p) override;

    PedInstance *getDriver(void) {
        return pDriver_;
    }
    //! Set this ped as the new driver
    void setDriver(PedInstance *pPed, bool forceDriver = true);

    /*!
     * Return true given ped is the driver of this vehicle.
     * \param pPed a Ped.
     */
    bool isDriver(PedInstance *pPed) {
        return (pPed != NULL && pDriver_ == pPed);
    }

    void handleHit(DamageToInflict &d) override;

    // Intra-tile lane offsets (ox/oy range 0-255)
    static const int kLaneOffsetLow  = 32;  ///< Position on the low side of the lane
    static const int kLaneOffsetHigh = 200; ///< Position on the high side of the lane
    static const int kLaneOffsetMiddle = 128;

    // Pathfinding limits
    static const int   kMaxWalkableSearchRadius = 16;       ///< Max tile search radius in findPathToNearestWalkableTile()
    static const int   kPathfindingWatchdog     = 5000;     ///< Max A* search iterations before giving up
    static const float kInfiniteDistance;                   ///< Sentinel "infinity" for distance comparisons

protected:
    bool findPathToNearestWalkableTile(TilePoint &startPt, std::vector < TilePoint > &recoveryPath);
    //! Return true if car is blocked by something
    bool isBlocked();
    //! Check for potential blockers on the road
    virtual bool checkForBlockers(bool checkForCrossings);
    //! In pathfinding, find possible tiles around p that can be crossed when leaving p
    void expandCandidateNeighbours(const TilePoint &p, std::list<TilePoint> & candidateNeighbors);

    //!
    void addIntraTileOffsetsToPath();

protected:
    //! Vehicle driver
    PedInstance *pDriver_;
};

}
#endif
