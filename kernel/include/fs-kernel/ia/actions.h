/*
 *  Revolt - a remaster of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2013  Bohdan Stelmakh <chamel@users.sourceforge.net>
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

#ifndef IA_ACTIONS_H_
#define IA_ACTIONS_H_

#include "fs-utils/misc/timer.h"
#include "fs-kernel/model/path.h"
#include "fs-kernel/model/static.h"
#include "fs-kernel/model/pedactionstate.h"

namespace fs_knl {

class Mission;
class PedInstance;
class WeaponInstance;
class Vehicle;
class GenericCar;
class TrainHead;

/*!
 * @brief Tells who decided a shot, which sets the delay before the next one.
 */
enum ShotKind {
    //! A player agent fires on the player's order: ordered reaction delay
    kShotOrdered,
    //! A ped fires on its own: autonomous reaction delay
    kShotAutonomous
};

/*!
 * The Action class is an abstract class representing an action that a ped can do
 * like walking, driving a car, pick up someting or shoot.
 * Every action has following attributes :
 *   - status (from not started to finished),
 *   - origin : can be created from game file or after a player action. When
 *      an action is finished it is removed from the list except for scripted actions
 *      which are replayed.
 * Subclasses must implement the execute() method.
 */
class Action {
public:
    /*!
     * The source of an action is whether the action is scripted
     * or not.
     */
    enum ActionSource {
        kActionNotScripted,
        kActionDefault,
        kActionAlt
    };
    /*!
     * What type of action.
     * Only usefull types are defined.
     * Other actions have type kActTypeUndefined.
     */
    enum ActionType {
        //! Action of following a ped
        kActTypeFollow,
        //! For all type of hit action
        kActTypeHit,
        //! Action of resetting scripted action
        kActTypeReset,
        //! Special action for switching source of actions
        kActTypeSwitch,
        //! Action of shooting
        kActTypeShoot,
        //! The walk action
        kActTypeWalk,
        //! Wait to shoot action
        kActTypeWaitShoot,
        //! Aiming before an autonomous shot
        kActTypeAim,
        kActTypeWait,
        //! Action of following a ped to shoot at it
        kActTypeFollowToShoot,
        kActTypeFire,
        kActTypeReplaceCurrent,
        //! Action to pick weapon up
        kActTypePickUp,
        //! Drop weapon
        kActTypeDrop,
        kActTypeUndefined
    };

    //! Possible status of an action.
    enum ActionStatus {
        //! Initial status for action
        kActStatusNotStarted,
        //! When action is running
        kActStatusRunning,
        //! When action needs to wait for the end of animation to complete
        kActStatusWaitForAnim,
        //! When action needs to wait for some time to complete
        kActStatusWaitForTime,
        //! When action ends with success
        kActStatusSucceeded,
        //! When action ends with failure
        kActStatusFailed,
        //! When action is suspended during its execution
        kActStatusSuspended
    };

    //! Constructor for the class
    Action(ActionType type);
    //! Destructor of the class
    virtual ~Action() = default;

    //! Entry point to execute the action
    virtual bool execute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) = 0;

    //! Returns the source of the action
    ActionSource source() { return source_; }
    //! Sets the source of the action
    void setSource(ActionSource aSource) { source_ = aSource; }
    //! Returns the type of action
    ActionType type() { return type_; }
    //! Returns true if action is running
    bool isRunning() { return status_ == kActStatusRunning; }
    //! Returns true if action is waiting for animation to end
    bool isWaitingForAnimation() { return status_ == kActStatusWaitForAnim; }
    //! Returns true if action has succeeded or failed
    bool isFinished() { return status_ == kActStatusSucceeded || status_ == kActStatusFailed; }
    //! Returns true if action has failed
    bool hasFailed() { return status_ == kActStatusFailed; }

    //! Sets the status to Running
    void setRunning() { status_ = kActStatusRunning; }
    //! Sets the status to WaitForTime and (re)starts the wait timer
    //! \param timeToWait Duration (ms) to wait before the action can complete
    void waitForTime(uint32_t timeToWait) {
        timeToWaitTimer_.reset(timeToWait);
        status_ = kActStatusWaitForTime;
    }
    //! Sets the status to WaitForAnimation
    void waitForAnimation() { status_ = kActStatusWaitForAnim; }
    //! Sets the status to Succeeded
    void setSucceeded() { status_ = kActStatusSucceeded; }
    //! Sets the status to Failed
    void setFailed() { status_ = kActStatusFailed; }

    //! Reset the action
    virtual void reset();

protected:
    /*! The type of action.*/
    ActionType type_;
    ActionSource source_;
    /*! This is the status of the action.*/
    ActionStatus status_;
    /*! Timer used when status is kActStatusWaitForTime.*/
    fs_utl::Timer timeToWaitTimer_;
};

/*!
 * MovementAction (not happy with the name) are every action a Ped can make except shooting.
 * A Ped can chain multiple MovementActions.
 * Normaly, a ped can shoot while doing movement actions except if current action is exclusive.
 * For example, ped cannot shoot while dropping his weapon on the ground.
 * Some actions are not possible while ped is in car (like walking) and other are (like driving).
 * The targetState field stores the state that the ped will have when action is realized.
 *
 * MovementAction exposes 2 methods for subclasses to implement :
 * - doStart() : method called one time when action is first started
 * - doExecute() : method called every time to do the action implementation
 */
class MovementAction : public Action {
public:
    //! Constructor for the class
    MovementAction(ActionType type, bool isExclusive = false, bool canExecVehicle = false,
            bool blocking = false);
    //! Destructor of the class
    virtual ~MovementAction() { pNext_ = nullptr; }

    //! Entry point to execute the action
    bool execute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;
    //! Return true if action has been suspended
    virtual bool suspend(PedInstance *pPed);
    //! Resume action
    virtual void resume(Mission *pMission, PedInstance *pPed);
    //! Returns true if action is currently suspended
    bool isSuspended() { return status_ == kActStatusSuspended; }

    //! Returns true if action is exclusive
    bool isExclusive() { return isExclusive_; }
    //! Returns true if the action can be executed while ped is in a vehicle
    bool canExecInVehicle() { return canExecInVehicle_; }

    //! Returns true if a failure of this action must stop the rest of the chain
    bool isBlocking() { return blocking_; }
    //! Set if a failure of this action must stop the rest of the chain
    void setBlocking(bool blocking) { blocking_ = blocking; }

    //! Returns true if Behaviour must be warned when action is finished
    bool warnBehaviour() { return warnBehaviour_; }
    //! Set if Behaviour must be warned when action is finished
    void setWarnBehaviour(bool warn) { warnBehaviour_ = warn; }

    //! Return the next action in the list
    MovementAction *next() { return pNext_; }
    //! Return the previous action in the list
    MovementAction *previous() { return pPrevious_; }
    //! Set the previous action
    void setPrevious(MovementAction *pAction) { pPrevious_ = pAction; }
    //! Set given action as the next of this action
    void link(MovementAction *pNext) {
        pNext_ = pNext;
        if (pNext != nullptr) {
            pNext->setPrevious(this);
        }
    }

    void unlinkNext();

    void insertNext(MovementAction *pAction);
    void insertPrevious(MovementAction *pAction);

    void removeAndJoinChain();
protected:
    //! Subclasses must implement this method to do somthing at the begining of the action
    virtual void doStart([[maybe_unused]] Mission *pMission, [[maybe_unused]] PedInstance *pPed) {}
    //! Sublasses must implement this method to realize this action
    virtual bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) = 0;

    /*! When this flag is set, the ped cannot shoot.*/
    bool isExclusive_;
    /*! This flag tells that the action can be executed when ped is in a vehicule.*/
    bool canExecInVehicle_;
    /*! When this flag is set, a failure of this action stops the rest of the chain from executing.*/
    bool blocking_;
    /*! Store the state the ped will have when executing the action.*/
    PedActionState targetState_;
    /*! Previous action in the chain.*/
    MovementAction *pPrevious_;
    /*! Next action in the chain.*/
    MovementAction *pNext_;
    /*! This is the status of the action before it was suspended.*/
    ActionStatus savedStatus_;
    /*! This flag is used to alert the behaviour on the action lifecycle.*/
    bool warnBehaviour_;
};

/*!
 * This action is used to move a ped to a given point by walking.
 */
class WalkAction : public MovementAction {
public:
    //! Walt to given point
    WalkAction(const TilePoint &locT);
    //! Walk to given object
    WalkAction(ShootableMapObject *smo);

    //! Set the destination as the location of the given object
    void setDestination(ShootableMapObject *smo);
    //! The destination tile point.
    const TilePoint &destination() const { return destLocT_; }
    //! Suspend action
    bool suspend(PedInstance *pPed) override;
    //! Resume action
    void resume(Mission *pMission, PedInstance *pPed) override;
protected:
    void doStart(Mission *pMission, PedInstance *pPed) override;
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;

    /*! Where to walk to.*/
    TilePoint destLocT_;
};

/*!
 * This action is used to move a ped towards a direction.
 * Direction is either the one he's already pointing to or using a target location.
 * When direction is given by ped's direction, it is possible to specify a distance
 * so that movement stops when ped travels that distance.
 * When direction is given by a location, movement stops when
 * ped reaches that location.
 */
class WalkToDirectionAction : public MovementAction {
public:
    //! Walk to direction given by point
    WalkToDirectionAction(const WorldPoint &destLocW);
    //! Walk following ped's direction
    WalkToDirectionAction();

    void setMaxDistanceToWalk(int distance) { maxDistanceToWalk_ = distance; }
    //! Suspend action
    bool suspend(PedInstance *pPed) override;
protected:
    void doStart(Mission *pMission, PedInstance *pPed) override;
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;

    /*! Where to walk to.*/
    WorldPoint destLocW_;
    /*! Structure to hold information while walking.*/
    DirMoveType moveDirdesc_;
    /*! Count the distance the ped has walked since starting the action.*/
    int distWalked_;
    int maxDistanceToWalk_;
};

/*!
 * This action ports the original `fn_S_PERSON_GOTO_POINT` (0x32130): the ped
 * steps toward a destination with the cursor primitives (`person_goto`), and
 * hugs an obstacle when the step is blocked. The original's
 * `decide_on_hug_direction` fallback is approximated by
 * `quickDecideOnHugDirection`.
 */
class GotoPointAction : public MovementAction {
public:
    explicit GotoPointAction(const TilePoint &dest);
protected:
    void doStart(Mission *pMission, PedInstance *pPed) override;
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;
private:
    //! The destination of the walk.
    TilePoint dest_; 
};

/*!
 * This action ports the original `fn_S_PERSON_STAND` (0x31f60): the ped stays
 * idle (step 0) and lets the behaviour handle reactions. It never finishes, so
 * it can be used as a default idle action.
 */
class StandAction : public MovementAction {
public:
    StandAction();
protected:
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;
};

/*!
 * This action ports the original `fn_S_PERSON_WANDER` (0x33230): the ped walks
 * a fixed step (0x10) along its heading, hugs a wall when the step is blocked
 * (`quick_decide_on_hug_direction`) and turns slightly at random each tick.
 * The platform steering is ported too: when the ped stands on a train
 * platform tile (0x80/0x81) it turns along the platform and waits (the
 * original `fn_S_PERSON_WAIT_FOR_TRAIN`, state 0x29, timer 0x64).
 */
class WanderAction : public MovementAction {
public:
    WanderAction();
protected:
    void doStart(Mission *pMission, PedInstance *pPed) override;
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;
private:
    //! Original person[0x42] timer while waiting for a train, in ticks.
    int trainWaitTimer_;
};

/*!
 * This action ports the original `HUG_RIGHT`/`HUG_LEFT` states (0x32930 /
 * 0x32aa0): each tick it runs `movement::doAHug` (0x30cc0) and, when the slide
 * is allowed, steps along the resulting heading with `personColide`. It ends
 * when `do_a_hug` returns false.
 */
class HugAction : public MovementAction {
public:
    //! \param offset -0x40 for HUG_RIGHT, +0x40 for HUG_LEFT.
    HugAction(int offset, const WorldPoint &dest);
protected:
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;
private:
    //! Direction offset passed to `do_a_hug`.
    int offset_;
    //! The destination used by `do_a_hug` (the original person[0x2e/0x30]).
    WorldPoint dest_;
};

/*!
 * This action ports the original `WAIT_TO_CROSS_ROAD` states (0x33b80): each
 * tick it probes the tile one step ahead in the ped's heading with
 * `check_for_on_coming_cars` and leaves the state once the road is clear.
 */
class WaitToCrossRoadAction : public MovementAction {
public:
    WaitToCrossRoadAction();
protected:
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;
};

/*!
 * Ports the original `fn_S_PERSON_WALK_OFF_ROAD` (0x33c00): a pedestrian on a
 * road steers off it. The original uses the global cursor `data_60b28/2a` and
 * the road direction `person[0x5b]`; the port uses the ped position and heading.
 * The step is the original's fixed 0x10/0x20 value.
 */
class WalkOffRoadAction : public MovementAction {
public:
    WalkOffRoadAction();
protected:
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;
};

/*!
 * Ports `fn_S_PERSON_RUNAWAY` (0x33660): run away from the linked person
 * (`person[0x2a]`) at step 0x28, and leave the state once the distance exceeds
 * `get_person_perception(person, 0xa00)`.
 */
class RunAwayAction : public MovementAction {
public:
    RunAwayAction();
protected:
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;
};

/*!
 * Ports `fn_S_PERSON_GIVE_WARNING` (0x33740): face the linked target and count
 * down `person[0x2c]`; the state stays until the timer runs out or the target
 * puts its weapon away.
 */
class GiveWarningAction : public MovementAction {
public:
    GiveWarningAction();
protected:
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;
};

/*!
 * Ports `fn_S_PERSON_GUARD_AREA` (0x33120): stand and scan; the person_intel
 * pass fills the threats and the state moves to FOLLOW_AND_ATTACK when one is
 * visible.
 */
class GuardAreaAction : public MovementAction {
public:
    GuardAreaAction();
protected:
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;
};

/*!
 * Ports `fn_S_PERSON_FOLLOW_AND_ATTACK` (0x337b0): pursue the linked target and
 * fire on it once in range with line of sight, otherwise walk toward it.
 */
class FollowAndAttackAction : public MovementAction {
public:
    FollowAndAttackAction();
protected:
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;
};

/*!
 * A trigger is an action that ends only when one of our agent
 * enter a zone defined by a center and a radius.
 */
class TriggerAction : public MovementAction {
public:
    TriggerAction(int32_t range, const WorldPoint &loc);
protected:
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;

    /*! Center of trigger zone.*/
    WorldPoint centerLoc_;
    /*! The range of trigger zone.*/
    int32_t range_;
};

/*!
 * This action is used in scripted action when a ped
 * needs to escape the map and our agents must kill him.
 */
class EscapeAction : public MovementAction {
public:
    EscapeAction():
        MovementAction(kActTypeUndefined, false, true) {}
protected:
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;
};

/*!
 * Ports the scripted "mission complete" command (original command type 0x0B of
 * `fn_S_PERSON_NEXT_COMMAND`, `vtable_31f8c` index 0xA -> `level_complete`).
 * It is emitted by scenario type 11 (protected target reached destination).
 */
class MissionCompleteAction : public MovementAction {
public:
    MissionCompleteAction():
        MovementAction(kActTypeUndefined, false, true) {}
protected:
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;
};

/*!
 * Ports the scripted "mission failed" command (original command type 0x07 of
 * `fn_S_PERSON_NEXT_COMMAND`, `vtable_31f8c` index 0x6 -> `level_failed`).
 * It is emitted by scenario type 7 (assassinate target escaped).
 */
class MissionFailedAction : public MovementAction {
public:
    MissionFailedAction():
        MovementAction(kActTypeUndefined, false, true) {}
protected:
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;
};

/*!
 * This action does nothing but its presence makes all scripted to start again
 * and potentially change source of actions.
 */
class ResetScriptedAction : public MovementAction {
public:
    ResetScriptedAction(ActionSource aSource):
        MovementAction(kActTypeReset, false, true) {
            sourceToReset_ = aSource;
        }

    ActionSource sourceToReset() { return sourceToReset_; }
protected:
    bool doExecute([[maybe_unused]] uint32_t elapsed,
                    [[maybe_unused]] Mission *pMission,
                    [[maybe_unused]] PedInstance *pPed) override { return true; }
private:
    ActionSource sourceToReset_;
};

/*!
 * This action is special: it used when we want to terminate the current chain of action
 * in order to do something different but the current action is not suspendable.
 * So we insert this action just after the current action and when it will be executed,
 * the current chain will be dropped and the target action will take place.
 */
class ReplaceCurrentAction : public MovementAction {
public:
    ReplaceCurrentAction(MovementAction *newAction):
        MovementAction(kActTypeReplaceCurrent, false, true) {
            pTargetAction_ = newAction;
        }

    MovementAction *targetAction() { return pTargetAction_; }
protected:
    bool doExecute([[maybe_unused]] uint32_t elapsed,
                    [[maybe_unused]] Mission *pMission, 
                    [[maybe_unused]] PedInstance *pPed) override { return true; }
private:
    MovementAction *pTargetAction_;
};

/*!
 * This action is used to make a ped follow another ped.
 * Both must be walking.
 * This action is only available to player.
 */
class FollowAction : public MovementAction {
public:
    //! Walt to given point
    FollowAction(PedInstance *pTarget);
    void setTarget(PedInstance *pTarget) { pTarget_ = pTarget; }
    //! Returns the ped this action follows.
    PedInstance *target() const { return pTarget_; }

protected:
    void doStart(Mission *pMission, PedInstance *pPed) override;
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;

    //! Update the target's last position
    void updateLastTargetPos();

    /*! This constant defines the closest distance a ped can
     * approach a target when following.*/
    static const int kFollowDistance;

    /*! The ped to follow.*/
    PedInstance *pTarget_;
    /*! To keep track of target position and see if it has moved.*/
    TilePoint targetLastPos_;
};

/*!
 * This action is used for a policeman to follow a target and when
 * the target is in shooting range, the action is finished.
 * The shooting range is 2/3 of the currently selected weapon range.
 */
class FollowToShootAction : public MovementAction {
public:
    //! Constructor
    FollowToShootAction(PedInstance *pTarget);
    void setTarget(PedInstance *pTarget) { pTarget_ = pTarget; }
protected:
    void doStart(Mission *pMission, PedInstance *pPed) override;
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;

    void updateLastTargetPos();


    /*! The ped to follow.*/
    PedInstance *pTarget_;
    /*! To keep track of target position and see if it has moved.*/
    WorldPoint targetLastPosW_;
    /*! The distance.*/
    int followDistance_;
};

/*!
 * This action allows an agent to drop a weapon (identified by its
 * position in the agent's inventory) on the ground.
 * It is only available for our agents (so it's a player action).
 */
class PutdownWeaponAction : public MovementAction {
public:
    PutdownWeaponAction(uint8_t weaponIdx);

protected:
    void doStart(Mission *pMission, PedInstance *pPed) override;
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;

    /*! Index of the weapon to drop in the ped's inventory.*/
    uint8_t weaponIdx_;
};

/*!
 * This action allows an agent to pick a weapon up from the ground
 * and to add it in his inventory.
 * It is only available for our agents (so it's a player action).
 */
class PickupWeaponAction : public MovementAction {
public:
    PickupWeaponAction(WeaponInstance *pWeapon);

    void setWeapon(WeaponInstance *pWeapon) { pWeapon_ = pWeapon; }
protected:
    void doStart(Mission *pMission, PedInstance *pPed) override;
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;

    /*! The weapon to pick up.*/
    WeaponInstance *pWeapon_;
};

/*!
 * This action is used to get a ped in a vehicle.
 */
class EnterVehicleAction : public MovementAction {
public:
    EnterVehicleAction(Vehicle *pVehicle);

protected:
    void doStart(Mission *pMission, PedInstance *pPed) override;
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;

    /*! The vehicle to enter.*/
    Vehicle *pVehicle_;
};

/*!
 * This action is used to drive a vehicle to a point.
 */
class DriveVehicleAction : public MovementAction {
public:
    DriveVehicleAction(GenericCar *pVehicle, const TilePoint &dest);

protected:
    void doStart(Mission *pMission, PedInstance *pPed) override;
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;

    /*! Vehicle to drive.*/
    GenericCar *pVehicle_;
    /*! Destination point.*/
    TilePoint dest_;
};

/*!
 * This action is used to drive a train to a point.
 */
class DriveTrainAction : public MovementAction {
public:
    DriveTrainAction(TrainHead *pTrain, const TilePoint &dest);

protected:
    void doStart(Mission *pMission, PedInstance *pPed) override;
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;

    void dropAgents(const Mission &mission);

    /*! Train to drive.*/
    TrainHead *pTrain_;
    /*! Destination point.*/
    TilePoint dest_;
};

/*!
 * This action is used to make a ped wait.
 */
class WaitAction : public MovementAction {
public:

    enum WaitEnum {
        kWaitTime,
        kWaitWeapon
    };

    //! Wait for time
    WaitAction(WaitEnum waitFor, uint32_t duration);
    //! Wait for weapon action
    WaitAction(WaitEnum waitFor);

protected:
    void doStart(Mission *pMission, PedInstance *pPed) override;
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;


    WaitEnum waitType_;
    /*! Duration of waiting.*/
    fs_utl::Timer waitTimer_;
};

/*!
 * This action is used by peds that shoot at other peds.
 * It is used to insert a delay between 2 shoots.
 * When the ped is a policeman and the target is the player agent, the policeman
 * yields a warning.
 */
class WaitBeforeShootingAction : public MovementAction {
public:
    WaitBeforeShootingAction(PedInstance *pPed);

    void setTarget(PedInstance *pPed) { pTarget_ = pPed; }
protected:
    void doStart(Mission *pMission, PedInstance *pPed) override;
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;


    /*! The ped watched by this ped.*/
    PedInstance *pTarget_;
    /*! Duration of waiting.*/
    fs_utl::Timer waitTimer_;
};

/*!
 * This action is the aiming step before an autonomous shot.
 * The ped stops, draws its best loaded weapon if it has none in hand and turns
 * toward its target. The original has no Arms-aim delay (fn_S_PERSON_GUARD_AREA
 * 0x33120 and fn_S_PERSON_FOLLOW_AND_ATTACK 0x337b0 set the heading then call
 * person_use_weapon 0x31ec0 on the same tick), so the aim is taken at once.
 * Once the aim is taken, the action succeeds at once each time the chain of
 * actions comes back to it, until the target changes or the ped loses its aim.
 * The action is not exclusive: the delay before the next shot of a previous
 * shot keeps running during the aim.
 */
class AimAction : public MovementAction {
public:
    /*!
     * @brief Constructor.
     * @param pTarget The ped to aim at
     */
    AimAction(PedInstance *pTarget);

    /*!
     * @brief Sets the ped to aim at. A new aim is needed, even on the same ped.
     * @param pTarget The ped to aim at
     */
    void setTarget(PedInstance *pTarget);
    /*!
     * @brief Makes the ped lose its aim: the next time the chain of actions
     * comes back to this action, the ped aims again.
     * An aim in progress is not affected.
     */
    void loseAim();
    /*!
     * @brief Tells whether the ped is aiming, the action being possibly suspended by a hit.
     * @return True if the aim has started and its time has not run out yet
     */
    bool isAiming();
    /*!
     * @brief Takes the aim as soon as the action has started. The original has no
     * aiming delay, but the shot must not leave on the same game loop as the
     * engagement, so the aim is taken at the next one.
     * @param elapsed Time in milliseconds since the last game loop
     */
    void elapse(uint32_t elapsed);

protected:
    void doStart(Mission *pMission, PedInstance *pPed) override;
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;


    /*! The ped to aim at.*/
    PedInstance *pTarget_;
    /*! True when the aim on the target is taken.*/
    bool aimTaken_;
};

/*!
 * This action is used to make peds other than the player's agent shoot.
 */
class FireWeaponAction : public MovementAction {
public:
    /*!
     * @brief Constructor.
     * @param pTarget The ped to shoot at
     * @param kind Kind of the shots fired, which sets the delay between two shots
     */
    FireWeaponAction(PedInstance *pTarget, ShotKind kind);

    void setTarget(PedInstance *pPed) { pTarget_ = pPed; }
    /*!
     * @brief Suspends the action, unless a burst of an automatic weapon fired on
     * the ped's own is in progress. Once the shot is fired, or when a player's order
     * has taken the burst over, the action only waits for the delay before the next
     * shot, which keeps running.
     * @param pPed The ped executing the action
     * @return True if the action is suspended
     */
    bool suspend(PedInstance *pPed) override;
    /*!
     * @brief Ends the burst of an automatic weapon in progress, if any.
     * The delay before the next shot starts. A burst that a player's order has
     * taken over goes on.
     * @param pPed The ped executing the action
     */
    void stopBurst(PedInstance *pPed);
protected:
    void doStart(Mission *pMission, PedInstance *pPed) override;
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;

    /*! Minimum duration (ms) of a single automatic-shooting burst.*/
    static const int kMinAutomaticShootingTime;
    /*! Maximum duration (ms) of a single automatic-shooting burst.*/
    static const int kMaxAutomaticShootingTime;
    /*! The ped that is being shot at by the action owner.*/
    PedInstance *pTarget_;
    /*! tells if it is a single or automatic shot.*/
    uint8_t shootType_;
    /*! Kind of the shots fired.*/
    ShotKind shotKind_;
};

/*!
 * A HitAction is used to implement the reaction of the ped to an impact.
 * When a Ped is hit by a shot, a HitAction is created and inserted directly
 * as the ped's current action but only if current action is not already
 * a HitAction.
 */
class HitAction : public MovementAction {
public:
    //! Constructor of the class
    HitAction(DamageToInflict &d);

    //! Entry point to execute the action
    bool execute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;

    //! HitAction cannot be suspended
    bool suspend([[maybe_unused]] PedInstance *pPed) override { return false; }
protected:
    //! Stores the damage received
    DamageToInflict damage_;
};

/*!
 * This action is used to represent a hit when ped is suiciding by bullet.
 */
class FallDeadHitAction : public HitAction {
public:
    //!
    FallDeadHitAction(DamageToInflict &d);
protected:
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;
};

/*!
 * This action is used to represent a hit by a bullet
 * or explosion.
 */
class RecoilHitAction : public HitAction {
public:
    //!
    RecoilHitAction(DamageToInflict &d);
protected:
    void doStart(Mission *pMission, PedInstance *pPed) override;
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;


    //! The different phase of being hit by bullet
    enum RecoilPhase {
        kRecoilPhaseRecoil,
        kRecoilPhaseDying
    };

    //! Keep track of current phase
    RecoilPhase phase_;
};

/*!
 * This action is used to represent a hit by a laser.
 */
class LaserHitAction : public HitAction {
public:
    //!
    LaserHitAction(DamageToInflict &d);
protected:
    void doStart(Mission *pMission, PedInstance *pPed) override;
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;
};

/*!
 * This class is used when a ped is burned. He walks while burning.
 * The ped walks towards a random direction.
 */
class WalkBurnHitAction : public HitAction {
public:
    //!
    WalkBurnHitAction(DamageToInflict &d);
protected:
    void doStart(Mission *pMission, PedInstance *pPed) override;
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;


    /*!
     * A constant to define the time a burning ped
     * can walk before dying.
     */
    static const int kTimeToWalkBurning;

    //! The different phase of dying by burning
    enum BurnPhase {
        kBurnPhaseWalk,
        kBurnPhaseDying,
        kBurnPhaseDead
    };
    //! Keep track of current phase
    BurnPhase phase_;
    /*! Structure to hold information while walking.*/
    DirMoveType moveDirdesc_;
    /*! Used to store the distance the ped has walked.*/
    int walkedDist_;
    /*! The direction he will walked towards.*/
    int moveDirection_;
    /*! Duration of burning.*/
    fs_utl::Timer burnTimer_;
};

/*!
 * This action is used to represent a hit by a laser.
 */
class PersuadedHitAction : public HitAction {
public:
    //!
    PersuadedHitAction(DamageToInflict &d);
protected:
    void doStart(Mission *pMission, PedInstance *pPed) override;
    bool doExecute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;
};

/*!
 * This action is for using a weapon. A ped can only have a single weapon action
 * at a given time.
 */
class UseWeaponAction : public Action {
public:
    UseWeaponAction(WeaponInstance *pWeapon) : Action(kActTypeUndefined) {
        pWeapon_ = pWeapon;
    }
    UseWeaponAction(ActionType aType, WeaponInstance *pWeapon) : Action(aType) {
        pWeapon_ = pWeapon;
    }

    //! Stop shooting (mainly used with AutomaticShootAction)
    virtual void stop() {}
protected:
    //! The weapon to use
    WeaponInstance *pWeapon_;
};

/*!
 * This action is used to shoot with a one shot gun.
 */
class ShootAction : public UseWeaponAction {
public:
    //! This constant is returned by Ped::addActionShootAt to indicate no action was added
    static const uint8_t kShootActionNotAdded;
    //! This constant is returned by Ped::addActionShootAt to indicate that an AutomaticShootAction was added
    static const uint8_t kShootActionAutomaticShoot;
    //! This constant is returned by Ped::addActionShootAt to indicate that a ShootAction was added
    static const uint8_t kShootActionSingleShoot;


    /*!
     * @brief Constructor.
     * @param aimedAt Where to shoot
     * @param pWeapon The weapon to use
     * @param kind Kind of the shot, which sets the delay before the next one
     */
    ShootAction(const WorldPoint &aimedAt, WeaponInstance *pWeapon, ShotKind kind);

    //! Entry point to execute the action
    bool execute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;
    //! Update target position
    void setAimedAt(const WorldPoint &aimedAt);
    /*!
     * @brief Returns the kind of the shot.
     * @return Ordered or autonomous
     */
    ShotKind kind() const { return kind_; }
    /*!
     * @brief Turns an autonomous shot into an ordered one, when a player's order
     * takes it over. The delay before the next shot becomes the ordered one, the
     * time already waited included.
     * @param pShooter The ped firing the shot
     */
    virtual void becomeOrdered(PedInstance *pShooter);
protected:
    //! Fills the ShotAttributes with values
    void fillDamageDesc(PedInstance *pShooter, WeaponInstance *pWeapon, DamageToInflict &dmg);
    //! Returns the time before the shooter can shoot again, depending on the kind of shot
    uint32_t timeBeforeNextShot(PedInstance *pShooter);

    //! Where the player aimed with the mouse
    WorldPoint aimedAt_;
    //! Kind of the shot
    ShotKind kind_;
};

/*!
 * This action is used to shoot with automatic gun.
 */
class AutomaticShootAction : public ShootAction {
public:
    /*!
     * @brief Constructor.
     * @param aimedAt Where to shoot
     * @param pWeapon The weapon to use
     * @param kind Kind of the burst, which sets the delay before the next shot
     */
    AutomaticShootAction(const WorldPoint &aimedAt, WeaponInstance *pWeapon, ShotKind kind);

    bool execute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;
    /*!
     * @brief Stops shooting. If the action has not started yet, it stops
     * right after its first shot.
     */
    void stop() override;
    /*!
     * @brief Turns an autonomous burst into an ordered one and ends it: the
     * ordered delay before the next shot starts.
     * @param pShooter The ped firing the burst
     */
    void becomeOrdered(PedInstance *pShooter) override;
    /*!
     * @brief Minimum duration (ms) of an autonomous automatic burst.
     * An autonomous burst not driven by a FireWeaponAction must end on its own,
     * otherwise it would fire until the magazine is empty.
     */
    static const int kMinAutonomousBurstTime;
    //! Maximum duration (ms) of an autonomous automatic burst.
    static const int kMaxAutonomousBurstTime;
protected:
    /*! Fire rate.*/
    fs_utl::Timer fireRateTimer_;
    //! True if stop was requested before the action started
    bool stopRequested_;
    //! Counts the duration of an autonomous burst.
    fs_utl::Timer burstTimer_;
};

/*!
 * This action is for healing the owner with a medikit.
 */
class UseMedikitAction : public UseWeaponAction {
public:
    UseMedikitAction(WeaponInstance *pMedikit) : UseWeaponAction(pMedikit) {}

    //! Entry point to execute the action
    bool execute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;
};

/*!
 * This action is used when player activates an energy shield.
 */
class UseEnergyShieldAction : public UseWeaponAction {
public:
    UseEnergyShieldAction(WeaponInstance *pEnergyShield) : UseWeaponAction(pEnergyShield) {}

    //! Entry point to execute the action
    bool execute(uint32_t elapsed, Mission *pMission, PedInstance *pPed) override;
    void stop() override;
protected:

};

}
#endif // IA_ACTIONS_H_
