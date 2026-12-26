/*
 *  Revolt - a remaster of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2010  Bohdan Stelmakh <chamel@users.sourceforge.net> 
 *   Copyright (C) 2013, 2024-2025  Benoit Blancard <benblan@users.sourceforge.net>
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

#ifndef MODEL_OBJECTIVEDESC_H
#define MODEL_OBJECTIVEDESC_H

#include <vector>

#include "fs-utils/common.h"
#include "ped.h"

namespace fs_knl {

/*!
 * Defines all possible status for the current objective.
 */
enum EObjectiveStatus {
    //! Objective is not started
    kNotStarted,
    //! Objective is started
    kStarted,
    //! Objective has failed
    kFailed,
    //! Objective is completed
    kCompleted
};

class Mission;

/*!
 * An ObjectiveDesc class holds the elements defining an objective.
 */
class ObjectiveDesc {
public:
    ObjectiveDesc() {
        indx_grpid.targetindx = 0;
        status = kNotStarted;
        subobjindx = 0;
        nxtobjindx = 0;
    }

    virtual ~ObjectiveDesc() = default;

    union {
        // index within vector of data
        uint16_t targetindx;
        uint16_t grpid;
    } indx_grpid;

    /*! Status of the objective.*/
    EObjectiveStatus status;

    // indx for sub objective
    uint16_t subobjindx;

    //! This message should be set during objective definition
    std::string msg;
    uint16_t nxtobjindx;

    /*!
     * Return true if objective is cleared (succeeded or failed)
     */
    bool isTerminated() {
        return status == kCompleted || status == kFailed;
    }

    /*!
     * This method declares the objective as 'started'.
     * Then calls handleStart() to give the class the ability
     * to customize the start phase. The handleStart() event is emitted at most
     * once, even if start() is called again after an earlier startSilently().
     * Only start objectives can be evaluated.
     */
    void start();

    /*!
     * Same as start() but does not call handleStart(), so the objective is
     * armed for evaluation without emitting its HUD signal event. The original
     * `check_end_level` (0x105e0) evaluates every objective slot each frame;
     * the port keeps `Mission::cur_objective_` only to decide which slot owns
     * the (single) minimap signal, which is emitted later by start().
     */
    void startSilently();

    /*!
     * @brief This method is called to evaluate the status of the objective in the
     * current mission.
     */
    void evaluate(Mission *pMission);

    //! Convenient method to end an objective in failure
    void forceEnd() {
        endObjective(false);
    }

    /*!
     * Called when a map object that may be this objective's target is removed
     * from the mission (e.g. a destroyed ground weapon). The original keeps the
     * object record alive and only observes its state, so an objective whose
     * target is gone stays active; subclasses clear their reference to stay
     * memory-safe.
     */
    virtual void onTargetRemoved([[maybe_unused]] MapObject *pObject) {}

protected:
    /*!
     * Shared implementation of start()/startSilently().
     * \param fireEvents When true, handleStart() is called (once).
     */
    void startObjective(bool fireEvents);

    /*!
     * Subclasses should implements this method to do specific tasks on starting.
     */
    virtual void handleStart() {}

    /*!
     * This method is calle to evaluate the status of the objective in the
     * current mission.
     * Subclasses must implements this method.
     */
    virtual void doEvaluate(Mission *pMission) = 0;

    /*!
     * A common method to end objective.
     * \param succeeded True means objective is completed with success.
     */
    void endObjective(bool succeeded);

    //! True once handleStart() has been emitted for this objective.
    bool notified_ = false;
};

/** \brief Event sent when an objective has ended.
 */
struct ObjectiveEndedEvent {
    //! True means objective has end with success, false means failed
    bool succeeded;
};

/** \brief Event sent when an objective to evacuate has started.
 */
struct EvacuateObjectiveStartedEvent {
    //! Position of the evacuation point
    WorldPoint evacuationPoint;
};

/** \brief Event sent when an objective to a target has started.
 */
struct TargetObjectiveStartedEvent {
    //! the target
    MapObject *pTarget;
};

/*!
 * A ObjEliminate defines an objective where player has to kill every
 * ped of a given type.
 */
class ObjEliminate : public ObjectiveDesc {
public:
    /*!
     * @brief Creates an objective to eliminate every ped of the given type.
     * @param pedType Type of the peds to eliminate: agent or police
     */
    explicit ObjEliminate(PedInstance::PedType pedType);

protected:
    void doEvaluate(Mission *pMission) override;


    /*! The type of peds to eliminate.*/
    PedInstance::PedType pedType_;
    /*! The group of the peds to eliminate: persuaded ones have left it.*/
    uint32_t groupId_;
};

/*!
 * A TargetObjective defines an objective with a MapObject as target.
 */
class TargetObjective : public ObjectiveDesc {
public:
    TargetObjective(MapObject * pMapObject) : ObjectiveDesc() {
        p_target_ = pMapObject;
    }

    MapObject * target() { return p_target_; }

    void onTargetRemoved(MapObject *pObject) override {
        if (p_target_ == pObject) {
            p_target_ = nullptr;
        }
    }
protected:
    /*!
     * All targeted objectives sends the same event to indicate
     * the target to the user (signal on the map).
     */
    void handleStart() override;


    MapObject *p_target_;
};

/*!
 * This objective is for persuading civilians.
 */
class ObjPersuade : public TargetObjective {
public:
    ObjPersuade(MapObject * pMapObject);

protected:
    void doEvaluate(Mission *pMission) override;
};

/*!
 * A ObjAssassinate defines an objective where a Ped has to be killed.
 */
class ObjAssassinate : public TargetObjective {
public:
    ObjAssassinate(MapObject * pMapObject);

protected:
    void doEvaluate(Mission *pMission) override;
};

/*!
 * A ObjProtect defines an objective where player must prevent a Ped from being killed.
 */
class ObjProtect : public TargetObjective {
public:
    ObjProtect(MapObject * pMapObject);

protected:
    void doEvaluate(Mission *pMission) override;
};

/*!
 * This objective is for destroying a vehicle.
 */
class ObjDestroyVehicle : public TargetObjective {
public:
    ObjDestroyVehicle(MapObject * pVehicle);
protected:
    void doEvaluate(Mission *pMission) override;
};

/*!
 * This objective is for taking control of a vehicle.
 */
class ObjUseVehicle : public TargetObjective {
public:
    ObjUseVehicle(MapObject * pVehicle);

protected:
    void doEvaluate(Mission *pMission) override;
};

/*!
 * This objective is for taking a weapon.
 */
class ObjTakeWeapon : public TargetObjective {
public:
    ObjTakeWeapon(MapObject * pWeapon);

protected:
    void doEvaluate(Mission *pMission) override;
};

/*!
 * A LocationObjective defines an objective with a Location as target.
 */
class LocationObjective : public ObjectiveDesc {
public:
    LocationObjective(int x, int y, int z) : ObjectiveDesc() {
        objectiveLocw_.x = x;
        objectiveLocw_.y = y;
        objectiveLocw_.z = z;
    }

    const WorldPoint & location() { return objectiveLocw_; }
protected:
    WorldPoint objectiveLocw_;
};

/*!
 * This objective is for evacuating a list of peds to a location.
 * Objective is completed if agents and peds are in the red zone.
 */
class ObjEvacuate : public LocationObjective {
public:
    ObjEvacuate(int x, int y, int z, std::vector <PedInstance *> &lstOfPeds);

protected:
    void handleStart() override;
    void doEvaluate(Mission *pMission) override;

private:
    std::vector <PedInstance *> pedsToEvacuate;
};

}

#endif // MODEL_OBJECTIVEDESC_H
