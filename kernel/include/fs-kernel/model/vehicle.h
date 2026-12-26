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
        ShootableMovableMapObject(anId, pMap, kNatureVehicle, maxSpeed) {
        type_ = aType;
    }

    virtual ~Vehicle() = default;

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
        for (auto it = passengers_.begin();
        it != passengers_.end(); ++it)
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
     * @param baseSpriteAnimationId The direction-0 animation id
     * @param directionCount Number of isometric directions this vehicle type has
     */
    void setAnimations(uint16_t baseSpriteAnimationId, uint8_t directionCount = 4);

    /*!
     * Number of isometric directions used by a vehicle sub-type, from the
     * original `move_vehicles` (0x39890) vtable `vtable_397d8`.
     */
    static uint8_t directionCountForType(uint8_t type);

    /*!
     * Frame offset of the burning animation, from the direction-0 regular base.
     * Original `move_vehicles` (0x39890) / `vtable_397d8`: the fire animation
     * sits 8 frames after the regular base for the 8-direction cars (it has its
     * own 4 direction variants), 4 for the 4-direction train head and 2 for the
     * 2-direction train body.
     */
    uint16_t burningAnimationOffset() const;

    /*!
     * Frame offset of the burnt animation, from the direction-0 regular base.
     * Original `move_vehicles` (0x39890) / `vtable_397d8`: 12 for the cars, 8
     * for the train head and 4 for the train body.
     */
    uint16_t burntAnimationOffset() const;

    /*!
     * Faithful direction index of the original `move_vehicles` (0x39890):
     *   n == 8 : ((orientation + 0x10) / 0x20) & 7
     *   n <= 4 : ((orientation + 0x20) / 0x40) & (n - 1)
     */
    static uint8_t directionIndexForOrientation(int orientation, uint8_t numDirections);

protected:
    void doUpdateState([[maybe_unused]] uint32_t elapsed) override;
    void handleAnimationEnded() override;


    /*! The passengers of the vehicle.*/
    std::list <PedInstance *> passengers_;
    //! Animation used when the vehicle is ok
    uint16_t regularAnimation_;
    //! Animation used when the vehicle is burning
    uint16_t burningAnimation_;
    //! Animation used after the vehicle has finished burning
    uint16_t burntAnimation_;
    //! Number of isometric directions this vehicle type uses (2, 4 or 8)
    uint8_t directionCount_ = 4;

private:
    /*! Type of vehicle.*/
    uint8_t type_;
};

/*!
 * This class represents a playable car on a map.
 *
 * The car is driven faithfully: `doMove` ports `person_goto_in_vehicle`
 * (0x37110) — the car locally follows the road toward its destination with
 * `drive_down_road` (0x36a50), instead of following a precomputed A* path.
 */
class GenericCar : public Vehicle
{
public:
    GenericCar(uint16_t id, uint8_t aType, Map *pMap, int maxSpeed);
    virtual ~GenericCar() = default;

    //! See ShootableMovableMapObject::initMovementToDestination()
    bool initMovementToDestination(Mission *m, const TilePoint &destinationPt) override;

    //! @copydoc ShootableMovableMapObject::doMove()
    bool doMove(uint32_t elapsed) override;

    //! Adds the given ped to the list of passengers
    void addPassenger(PedInstance *p) override;
    //! Removes the passenger from the vehicle
    void dropPassenger(PedInstance *p) override;

    PedInstance *getDriver() {
        return pDriver_;
    }
    //! Set this ped as the new driver
    void setDriver(PedInstance *pPed, bool forceDriver = true);

    /*!
     * Return true given ped is the driver of this vehicle.
     * \param pPed a Ped.
     */
    bool isDriver(PedInstance *pPed) {
        return pPed != nullptr && pDriver_ == pPed;
    }

    void handleHit(DamageToInflict &d) override;

protected:
    //! Vehicle driver
    PedInstance *pDriver_;

    //! Original person[0x34]: world X of the car's tile when it was last
    //! recorded (used to select a new direction on entering a tile).
    int lastTileX_;
    //! Original person[0x36]: world Y of the last recorded tile.
    int lastTileY_;
};

}
#endif
