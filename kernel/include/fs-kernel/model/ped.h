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

#ifndef PED_H
#define PED_H

#include <set>

#include "fs-utils/common.h"
#include "fs-engine/enginecommon.h"
#include "fs-engine/gfx/spritemanager.h"
#include "fs-kernel/model/static.h"
#include "fs-kernel/model/modowner.h"
#include "fs-kernel/model/weapon.h"
#include "fs-kernel/model/weaponholder.h"
#include "fs-kernel/model/ipastim.h"
#include "fs-kernel/model/pedactionstate.h"
#include "fs-kernel/ia/actions.h"
#include "fs-kernel/ia/behaviour.h"
#include "fs-kernel/ia/trackedthreats.h"

namespace fs_knl {

class Agent;
class Mission;
class Squad;
class GenericCar;
class Vehicle;

#define NUM_ANIMS 10

/*!
 * Structure to hold all animations for a PedInstance
 */
struct PedAnimations {
    //! Animation when standing with or without a weapon
    uint16_t standAnimations[NUM_ANIMS];
    //! Animation when walking with or without a weapon
    uint16_t walkAnimations[NUM_ANIMS];
    //! Animation when standing and shooting with a weapon
    uint16_t standShootAnimations[NUM_ANIMS];
    //! Animation when walking and shooting with a weapon
    uint16_t walkShootAnimations[NUM_ANIMS];
    //! Animation when ped pick up or drop object
    uint16_t pickAnimation;
    //! Animation when ped is hit by weapon
    uint16_t hitAnimation;
    uint16_t dyingAnimation;
    //! Single frame animation for dead ped
    uint16_t deadAnimation;
    //! Hit by laser
    uint16_t vaporizeAnimation;
    uint16_t deadAgentAnimation;
    //! Hit by flame
    uint16_t walkBurnAnimation;
    //! when dying from flame
    uint16_t dyingBurnAnimation;
    //! end of burning animation
    uint16_t smokeBurnAnimation;
    //! dead by burning
    uint16_t deadBurnAnimation;
    //! Persuaded animation
    uint16_t persuadedAnimation;
};

/*!
 * Pedestrian instance class.
 */
class PedInstance : public ShootableMovableMapObject, public WeaponHolder,
    public ModOwner
{
public:
    //! starting health for agents
    static const int kAgentMaxHealth;
    //! Id of the group for the player's agents
    static const uint32_t kPlayerGroupId;
    //! Id of the group for the enemy agents
    static const uint32_t kEnemyAgentGroupId;
    //! Id of the group for the guards
    static const uint32_t kGuardGroupId;
    //! Id of the group for the police
    static const uint32_t kPoliceGroupId;
    //! Id of the group for the civilians
    static const uint32_t kCivilianGroupId;
    //! Id of the group for the criminals
    static const uint32_t kCriminalGroupId;
    //! Maximum speed an agent has when he carries too much weight
    static const int kAgentMaxSpeedWithOverweight;
    //! No per-agent limit on tracked threats (the original scans every person).
    static constexpr int kUnlimitedThreatsTracked = 1000000;
    /*!
     * Original person[0x19] state ids (the `fn_S_PERSON_*` dispatch).
     */
    static constexpr int kPersonStateStand = 0x00;
    static constexpr int kPersonStateNextCommand = 0x01;
    static constexpr int kPersonStateGotoPoint = 0x02;
    static constexpr int kPersonStateWander = 0x1d;
    static constexpr int kPersonStatePersuaded = 0x1e;
    static constexpr int kPersonStateWaitToCrossRoad = 0x26;
    static constexpr int kPersonStateWalkOffRoad = 0x27;
    static constexpr int kPersonStateGuardArea = 0x1c;
    static constexpr int kPersonStateRunAway = 0x1f;
    //! `vtable_34054` (0x34054) index of each `fn_S_PERSON_*` handler:
    //! 0x20 = FOLLOW_AND_ATTACK, 0x21 = DROWN, 0x22 = GIVE_WARNING.
    static constexpr int kPersonStateFollowAndAttack = 0x20;
    static constexpr int kPersonStateDrown = 0x21;
    static constexpr int kPersonStateGiveWarning = 0x22;
    /*!
     * Type of Ped.
     */
    enum PedType {
        kPedTypeCivilian = 0x01,
        kPedTypeAgent = 0x02,
        kPedTypePolice = 0x04,
        kPedTypeGuard = 0x08,
        kPedTypeCriminal = 0x10
    } ;

    PedInstance(uint16_t id, Map *pMap, PedType type, bool isOur, int maxSpeed);
    ~PedInstance();

    /*!
     * @name Properties
     */
    ///@{

    //! Returns true if the agent is one of us.
    bool isOurAgent() const { return is_our_; }
    //! Return the type of Ped
    PedType type() const { return type_; }
    /*!
     * @brief Port of the `i_can_walk_here` object-flag short-circuit.
     *
     * When true, the original bypasses the `jpt_2FDBB` dispatch and always
     * uses `get_altitude_point1`: person[0x1c] bit 1 is set (the ped is an
     * agent) or person[0x1d] bit 3 is set (the ped is walking to a
     * structure, `fn_S_PERSON_GOTO_STRUCTURE`).
     */
    bool walkProbeUsesPoint1() const {
        return walkToStructure_ || type_ == kPedTypeAgent;
    }
    //! Original person[0x1d] bit 3: set while the ped walks to a structure.
    void setWalkToStructure(bool value) { walkToStructure_ = value; }

    //! Original person[0x1e]: distance to the destination when the hug started.
    int hugLastDist() const { return hugLastDist_; }
    void setHugLastDist(int value) { hugLastDist_ = value; }
    //! Original person[0x5a]: the blocked (wall) direction found by the decision.
    uint8_t hugDir() const { return hugDir_; }
    void setHugDir(uint8_t value) { hugDir_ = value; }
    //! Original person[0x59]: the hug counter (4 at start).
    uint8_t hugCounter() const { return hugCounter_; }
    void setHugCounter(uint8_t value) { hugCounter_ = value; }
    //! Original person[0x42]: the hug countdown timer.
    int hugTimer() const { return hugTimer_; }
    void setHugTimer(int value) { hugTimer_ = value; }

    //! True while the ped is in the GOTO HUG_RIGHT/HUG_LEFT state
    //! (`person[0x19]` = 0x0e/0x0f): `gotoPointStep` runs `do_a_hug` instead of
    //! re-deciding the wall direction every tick.
    bool isHugging() const { return hugging_; }
    //! Enter the hug state with the HUG_RIGHT (-0x40) or HUG_LEFT (+0x40) offset.
    void startHug(int offset) { hugging_ = true; hugOffset_ = offset; }
    //! Leave the hug state (back to GOTO).
    void stopHug() { hugging_ = false; }
    //! The hug direction offset used by `do_a_hug` (-0x40 or +0x40).
    int hugOffset() const { return hugOffset_; }

    /*!
     * @brief Original `get_person_*` scaling (0x30060 / 0x300c0 / 0x30120).
     *
     * `v` is the capability baseline; `base`/`cur` are the person's 0..255
     * levels. Returns the signed delta the capability is moved by:
     * `v * (cur - base) / base` when the level dropped, else
     * `v * (cur - base) / (255 - base)`.
     */
    static int getPersonStat(int v, int base, int cur);
    //! Adrenaline-scaled capability (person[0x48] base, person[0x49] current).
    int getPersonAdrenaline(int v) const;
    //! Intelligence-scaled capability (person[0x4c] base, person[0x4d] current).
    int getPersonIntelligence(int v) const;
    //! Perception-scaled capability (person[0x50] base, person[0x51] current).
    int getPersonPerception(int v) const;

    /*!
     * @brief Faithful replacement for `capability::compute`.
     *
     * The original moves a capability baseline `baseValue` by the signed
     * `get_person_*` delta: larger-is-better capabilities increase when the IPA
     * effect is above the dependency, smaller-is-better ones (delays) decrease.
     */
    int applyIPA(int baseValue, const IPAStim &ipa, bool largerIsBetter) const;


    /*!
     * @brief Original `get_person_speed` (0x30180).
     * @param arg The raw speed stat (the original person[0x55]).
     * @param flags person[0x1c]; bits 1 and 12 mean the ped is an agent with
     *     mods and takes the legs/weight path.
     * @param legsBits `person[0x3c] & 0x18` (the legs mod bits).
     * @param weaponsWeight `weapons_in_weight(person)`.
     * @param adrBase,adrCur The adrenaline 0..255 levels.
     * @return The step (the original person[0x54]).
     */
    static int getPersonSpeed(int arg, int flags, int legsBits,
        int weaponsWeight, int adrBase, int adrCur);

    /*!
     * @brief Original `new_state_person` (0x30250).
     *
     * When the requested next state (`person[0x58]`) is zero or equal to the
     * current state (`person[0x19]`), it picks the default from the ped's
     * conditions: persuaded -> PERSUADED (0x1e), walking -> WANDER (0x1d),
     * scripted -> NEXT_COMMAND (0x01), else STAND (0x00).
     * @return The state id that becomes current.
     */
    int newStatePerson();
    //! Original person[0x58]: the requested next state id.
    void setNextStatePerson(int state) { nextStatePerson_ = state; }
    //! Original person[0x19]: the state id currently running.
    int currentStatePerson() const { return currentStatePerson_; }
    //! Original person[0x5b]: the road direction stored before a turn-around.
    uint8_t roadDirection() const { return roadDirection_; }
    void setRoadDirection(uint8_t direction) { roadDirection_ = direction; }
    //! Original person[0xb] bit 4: the ped is a walker (level-data state).
    bool walks() const { return walks_; }
    void setWalks(bool walks) { walks_ = walks; }
    //! Original person[0x2a]: the linked target/flee-from person.
    PedInstance *targetPerson() const { return targetPerson_; }
    void setTargetPerson(PedInstance *pPed) { targetPerson_ = pPed; }
    //! Original person[0x2c]: the state countdown timer.
    int stateTimer() const { return stateTimer_; }
    void setStateTimer(int ticks) { stateTimer_ = ticks; }
    void decrStateTimer() { if (stateTimer_ > 0) --stateTimer_; }

    /*!
     * @brief Original person[0x55]: the raw speed stat used by
     * `get_person_speed` (0x30180).
     *
     * The level files store 0x20 for most peds; our agents get it from their
     * Legs mod (`init_players_people` sets 0x28/0x30/0x38/0x40 for Legs
     * V0/V1/V2/V3).
     */
    void setSpeedStat(int value) { speedStat_ = value; }
    int speedStat() const { return speedStat_; }

    /*!
     * @brief The faithful movement step (the original person[0x54]).
     *
     * Applies `get_person_speed` to this ped's speed stat, object flags, Legs
     * mod bits, `weapons_in_weight` and Adrenaline levels.
     */
    int movementStep();
    /*!
     * @brief Tells whether this ped is a combatant, persuaded or not.
     * @return true if the ped is an agent or a guard
     */
    bool isCombatant() const { return type_ == kPedTypeAgent || type_ == kPedTypeGuard; }
    //! Return the Adrenaline
    IPAStim & adrenaline() { return adrenaline_; }
    //! Return the Adrenaline
    IPAStim & intelligence() { return intelligence_; }
    //! Return the Adrenaline
    IPAStim & perception() { return perception_; }
    ///@}

    //! Returns the ped's behaviour
    Behaviour & behaviour() { return behaviour_; }

    /*!
     * @brief Returns the threats this ped is aware of, nearest first.
     * @return The ped's tracked threats
     */
    TrackedThreats & trackedThreats() { return trackedThreats_; }

    /*!
     * @brief Returns the threat this player's agent currently fires at on its own.
     * A shot ordered by the player is not autonomous: an agent carrying out an order
     * has no autonomous target.
     * @return The autonomous target, or nullptr if the ped fires at no one on its own,
     * carries out an order or is not one of the player's agents
     */
    PedInstance *autonomousTarget();
    
    //! Return true if a ped can go in panic mode
    bool isImmunedToPanic();
    //! Tells the ped not to panic
    void setPanicImmuned() { panicImmuned_ = true; }
    //! Return true if the ped is currently in panic
    bool isInPanic();

    /**
     * @name Animation
     */
    ///@{
    /*!
     * @brief Init PedInstance animations using the base animation.
     */
    void setAnimations(uint16_t baseSpriteAnimationId);

    void draw(const Point2D &screenPos) override;

    void drawSelectorAnim(const Point2D &screenPos);

    void playStandOrWalkAnimation();
    void playStandAndShootAnimation();
    void playWalkAndShootAnimation();
    void playPickupOrDropAnimation();
    void playHitAnimation();
    void playDyingAnimation();
    void playDeadAnimation();
    void playVaporizeAnimation();
    void playDeadAgentAnimation();
    void playWalkBurnAnimation();
    void playDyingBurnAnimation();
    void playSmokeBurnAnimation();
    void playDeadBurnAnimation();
    void playPersuadedAnimation();
    ///@}

    void showPath(int scrollX, int scrollY, fs_eng::FSColor color);

    /**
     * @name State management
     */
    ///@{
    //! Set state for ped
    void goToState(PedActionState as, bool forceSync = false);
    //! Quit state for ped
    void leaveState(PedActionState as);
    //! Return is current state is equal to given state
    bool isState(PedActionState as);
    ///@}

    /**
     * @name Action management
     */
    ///@{
    //! Return true if the given type of action can be created in current state
    bool canTakeAction(Action::ActionType type);
    //! Adds the given action to the list of actions
    void addMovementAction(MovementAction *pAction, bool appendAction);
    //! Adds the given action to the list of default scripted actions
    void addToDefaultActions(MovementAction *pToAdd);
    //! Adds the given action to the list of alternative scripted actions
    void addToAltActions(MovementAction *pToAdd);
    //! Returns the ped's current movement action
    MovementAction * currentAction() { return currentAction_; }
    //! Return true if current movement action is non null and has given type
    bool isCurrentActionOfType(Action::ActionType type) {
        return currentAction_ != nullptr &&
                currentAction_->type() == type;
    }
    //! True when the current action walks/follows toward a destination. The
    //! faithful movement has no A* `dest_path_`, so the shoot actions use this
    //! to suspend walking while firing.
    bool isMovingToDestination() const {
        if (currentAction_ == nullptr) {
            return false;
        }
        const Action::ActionType t = currentAction_->type();
        return t == Action::kActTypeWalk || t == Action::kActTypeFollow
            || t == Action::kActTypeFollowToShoot;
    }
    //! Returns the ped's first default action (can be null)
    MovementAction * defaultAction() { return defaultAction_; }
    //! Returns true if ped's current action is from given source
    bool isCurrentActionFromSource(Action::ActionSource source) {
        return currentAction_ != nullptr &&
                currentAction_->source() == source;
    }
    //! Returns the ped's first alternative action (can be null)
    MovementAction * altAction() { return altAction_; }
    //! Removes all ped's actions : current + scripted
    void destroyAllActions(bool includeScripted = true);
    //! Removes ped's action of using weapon
    void destroyUseWeaponAction();
    //! Execute the current action if any
    bool executeAction(uint32_t elapsed, Mission *pMission);
    //! Execute a weapon action if any
    bool executeUseWeaponAction(uint32_t elapsed, Mission *pMission);
    /*!
     * @brief Tells whether the ped is carrying out an order: one of its current
     * actions, other than a hit, was given to it rather than scripted.
     * For a player's agent, this is a player order: moving, picking up, shooting...
     * @return true if the ped is carrying out an order
     */
    bool isCarryingOutOrder();
    //! Restart the actions of given source and set as current action
    void resetActions(Action::ActionSource source);
    //! Switch to the given source of action
    void setCurrentActionWithSource(Action::ActionSource source);

    //! Adds action to walk to a given destination
    void addActionWalk(const TilePoint &destPosT, bool appendAction);

    //! Adds action to follow a ped
    void addActionFollowPed(PedInstance *pPed);
    //! Adds action to put down weapon on the ground
    void addActionPutdown(uint8_t weaponIndex, bool appendAction);
    //! Adds action to pick up weapon from the ground
    MovementAction * createActionPickup(WeaponInstance *pWeapon);
    //! Creates actions to walk and enter a given vehicle
    MovementAction * createActionEnterVehicle(Vehicle *pVehicle);
    //! Adds action to drive vehicle to destination
    void addActionDriveVehicle(
           GenericCar *pVehicle, const TilePoint &destination, bool appendAction);
    //! Return true if ped can use a weapon
    bool canAddUseWeaponAction(WeaponInstance *pWeapon = nullptr);
    /*!
     * @brief Adds action to shoot somewhere.
     * @param aimedPt Where the ped must shoot
     * @param kind Kind of the shot, which sets the delay before the next one
     * @return kShootActionNotAdded if no action was added, else the type of shot
     */
    uint8_t addActionShootAt(const WorldPoint &aimedPt, ShotKind kind = kShotOrdered);
    //! Adds action to use medikit
    void addActionUseMedikit(WeaponInstance *pMedikit);
    //! Adds action to use Energy Shield
    void addActionUseEnergyShield(WeaponInstance *pMedikit);
    //! Creates and insert a HitAction for the ped
    void insertHitAction(DamageToInflict &d);

    ///@}

    /**
     * @name Movement management
     */
    ///@{
    //! See ShootableMovableMapObject::initMovementToDestination()
    bool initMovementToDestination(Mission *m, const TilePoint &destinationPt) override;

    //! See ShootableMovableMapObject::doMove()
    bool doMove(uint32_t elapsed) override;

    /*!
     * @brief One faithful movement tick: `person_goto` (0x2fc10) followed by
     * `person_colide` (0x2fc70). It sets the step from `get_person_speed`
     * (`person[0x54]`), turns toward `destW` (or hugs an obstacle with
     * `decide_on_hug_direction`), advances the cursor and commits the position.
     * @param pMission Mission data
     * @param destW The destination (the original `person[0x2e/0x30]`)
     * @param hugTimer The original `person[0x42]` timer passed to the hug
     *     decision (0x1f4 from GOTO_POINT, 0xa from FOLLOW_AND_ATTACK)
     * @return true when the destination is reached (original `goto_point` = -1)
     */
    bool gotoPointStep(Mission *pMission, const WorldPoint &destW, int hugTimer);

    /*!
     * @brief Ports `person_on_block` (0x31340): `move_people` (0x34110) calls it
     * on the ped's own position before dispatching the state. The column type
     * at the position (`h_col[data_55358[...]]`) is dispatched through
     * `jpt_313DF`; type 0x0A (`kWall`, no ground) runs `func_313e7` which puts
     * the ped in the DROWN state (0x21), sets its quantity to -1 and marks the
     * `person[0xa]` 0x108 bits.
     */
    void personOnBlock(Mission *pMission);


    /*!
     * @brief One faithful `fn_S_PERSON_FOLLOW_AND_ATTACK` movement tick: set
     * the heading toward `destW` and step along it (no arrival test).
     */
    void stepToward(Mission *pMission, const WorldPoint &destW, int hugTimer);

    /*!
     * @brief Steps along an explicit heading using the cursor primitives
     * (`goto_angle` + `person_colide`), hugging with
     * `quick_decide_on_hug_direction` when blocked. Used by the "walk in a
     * direction" states (vehicle exit, on-fire run) that have no destination.
     * @param heading The 0..255 heading to walk along
     * @param maxStep Upper bound for this tick's step, or 0 for `movementStep()`
     * @return The distance actually moved
     */
    int stepAlongHeading(Mission *pMission, int heading, int maxStep);

    /*!
     * @brief Moves the ped by a world-space offset, applying collision and
     * wrapping. Used by the wander state to apply its cursor step.
     * @return true if the offset was applied
     */
    bool moveByOffset(int dx, int dy) { return addOffsetToPosition(dx, dy); }
    ///@}

    /**
     * @name Weapon & Shooting management
     */
    ///@{
    WeaponInstance * dropWeapon(uint8_t index);
    void dropAllWeapons();
    bool pickupWeapon();

    //! Return true if ped is currently using a weapon (ie there's an active action)
    bool isUsingWeapon() { return pUseWeaponAction_ != nullptr; }
    /*!
     * @brief Tells whether the ped is firing a shot or a burst it decided on its own.
     * @return true if the ped's weapon action is an autonomous shot
     */
    bool isFiringAutonomously();
    //! Make the ped stop using weapon
    void stopUsingWeapon();
    //! Make the ped stop using a weapon that shoots
    void stopShooting();
    /*!
     * @brief Makes the peds persuaded by this ped stop shooting, when this ped's
     * shot or burst ends: their bursts end with it.
     */
    void stopPersuadedPedsShooting();
    //! Update the ped's shooting target
    void updateShootingTarget(const WorldPoint &aimedPt);
    /*!
     * @brief Re-aims the current shot at the given target's current position
     * (body centre), applying the weapon accuracy. Used so an autonomous burst
     * keeps tracking a moving target, as the original does.
     * \param pTarget The target to aim at
     */
    void retargetShooting(PedInstance *pTarget);
    //! Adjust aimed point with user accuracy and weapon max range
    void adjustAimedPtWithRangeAndAccuracy(Weapon *pWeaponClass, WorldPoint *pAimedLocW);
    /*!
     * @brief Gets the time before a ped can shoot again.
     * The original `fn_S_PERSON_FOLLOW_AND_ATTACK` (0x337b0) sets the shoot
     * timer to `person[0x2c] = 50 - get_person_adrenlin(50)` ticks (state 0xd,
     * WAIT_FOR_TIME). The weapon's fire animation is waited separately by the
     * ShootAction; there is no reload term.
     * @param pWeapon The weapon used to shoot (unused; kept for the call sites)
     * @return Time to wait in milliseconds
     */
    int getTimeBetweenShoots(WeaponInstance *pWeapon);
    /*!
     * @brief Gets the time before a ped firing on its own can shoot again.
     * It is the same `person[0x2c]` state timer; for an automatic weapon, it is
     * the time between two bursts.
     * @param pWeapon The weapon used to shoot (unused; kept for the call sites)
     * @return Time to wait in milliseconds
     */
    int getTimeBetweenAutonomousShots(WeaponInstance *pWeapon) const;

    //! Return true if ped has activated his energy shield
    bool isEnergyShieldActivated();
    ///@}

    /**
     * @name Damage management
     */
    ///@{
    //! Forces agent to kill himself
    void commitSuicide();
    //! Take the damage inflicted
    bool takeDamage(DamageToInflict &d);
    //! Method called when object is hit by a weapon shot.
    void handleHit(DamageToInflict &d) override;
    //! Method when a Ped is dead
    void handleDeath(const DamageToInflict &damage);
    //! Return true if Ped is currently being hit by bullet
    bool isHitByBullet();
    ///@}

    /**
     * @name Persuasion
     */
    ///@{
    //! Return true if ped is persuaded
    bool isPersuaded() const { return owner_ != nullptr; }
    //! Return true if ped is persuaded by one of the player's agents
    bool isPersuadedByPlayer() const { return owner_ != nullptr && owner_->isOurAgent(); }
    //! Returns true if this ped can persuade that ped
    bool canPersuade(PedInstance *pOtherPed, int persuadotronRange);
    //! Return owner of persuaded
    PedInstance * owner() { return owner_; }
    //! Adds given ped to the list of persuaded peds by this agent
    void addPersuaded(PedInstance *p);
    //! Removes given ped to the list of persuaded peds by this agent
    void removePersuaded(PedInstance *p);
    //! Method called when an agent persuads this ped
    void handlePersuadedBy(PedInstance *pAgent);

    /*!
     * @brief Copies the owner's IPA effect levels onto this persuaded ped.
     *
     * Original fn_S_PERSON_PERSUADED (0x33370): a persuaded ped copies its
     * owner's adrenaline (0x49), intelligence (0x4d) and perception (0x51)
     * effect levels every tick, so it shares the owner's drug boosts.
     */
    void adoptOwnerStats();
    //! Change the owner of the ped
    void setNewOwner(PedInstance *pPed);
    //!
    void informPersuadedToEnterVehicle(Vehicle *pVehicle);
    void dropPersuadedFromCar(Vehicle *pCar);
    ///@}

    /**
     * @name Threats
     */
    ///@{
    /*!
     * @brief Tells whether the given ped is a threat to this ped.
     * Only unpersuaded combatants (agents and guards) see threats, and a dead ped or a
     * member of this ped's group is never one. A combatant of another group is a threat,
     * except that unpersuaded guards take no part in the rivalry between syndicates:
     * they are threats only to the player's group and see threats only in it.
     * A persuaded non-combatant is a threat only to the observers that recorded it.
     * @param pPed The ped that may be a threat
     * @return true if pPed is a threat to this ped
     */
    bool isThreat(PedInstance *pPed);
    /*!
     * @brief Records a persuaded ped as a threat to this ped until the end of the mission.
     * Other observers are not affected.
     * @param pPed The persuaded ped that becomes a threat
     */
    void recordThreat(PedInstance *pPed);
    ///@}

    Vehicle * inVehicle() const;
    //! Return true if this ped is inside a vehicle
    bool isInVehicle() { return in_vehicle_ != nullptr; }

    void putInVehicle(Vehicle *v);
    void leaveVehicle();
    //! Return true if this ped is currently following someone
    bool isFollowing();

    /**
     * @name IPA Management
     */
    ///@{
    //! Initiate the amount, depend and effect level for a given type of IPA.
    void initAllLevelsForIPAType(IPAStim::IPAType type, uint8_t amount, uint8_t depend, uint8_t effect);

    //! Set the amount for the given IPA Type
    void setIPAAmount(IPAStim::IPAType type, uint8_t amount);

    /*!
     * @brief Triggers Panic Mode: sets the amount of all three IPA levels to 100.
     * Effect and dependency are unchanged and then evolve under the normal rules.
     * Does nothing if the ped is dead. Unrelated to civilian panic.
     */
    void triggerPanicMode();
    
    //! Update the state for each IPA (original adjust_bar_levels, 0x2fae0)
    void updateAllIPA(uint32_t elapsed);
    ///@}

    /*!
     * @brief Sets the group of this ped.
     * @param obj_group_id Id of the group
     */
    void setObjGroupID(unsigned int obj_group_id) {
        obj_group_id_ = obj_group_id;
    }
    /*!
     * @brief Returns the id of the group this ped fights for.
     * @return The group id
     */
    unsigned int objGroupID() const { return obj_group_id_; }

    /*!
     * @brief Returns the speed ceiling of this ped, common to all peds with the same base max speed.
     * @return The base max speed x the speed ceiling factor of the capability table
     */
    float getSpeedCeiling() const;

    /*!
     * @brief Returns the IPA intensity applied to the speed of the peds persuaded by this ped.
     * @return Half of the Adrenaline intensity for agents, 0 for other peds
     */
    float getPersuadedSpeedIntensity() const;

    /*!
     * @brief Returns the absolute deviation applied to a shot.
     *
     * Original `move_weapons` (0x3a970): the spread is
     * `15 - get_person_perception(p, 15)`. A neutral Perception level gives the
     * full deviation (15), a full boost the minimum (0).
     * @return The deviation in the original angle units
     */
    int getAccuracyDeviation() const;

    /*!
     * @brief Returns the distance at which this ped spots threats.
     * For agents, it is the Perception-scaled range of the best held shooting
     * weapon (`get_person_perception(p, weaponRange)`, the original
     * `func_318fe`); it is 0 when the ped holds no shooting weapon. Guards and
     * other non-agent peds have a fixed value.
     * @return The perception range in distance units
     */
    int getPerceptionRange() const;

    /*!
     * @brief Returns how many threats this ped considers at the same time.
     * For agents, it is the Brain baseline moved by the Intelligence intensity toward
     * a common ceiling or toward half the baseline, rounded down but never below 1.
     * Guards and other non-agent peds have a fixed value.
     * @return The number of threats tracked
     */
    int getNumberOfThreatsTracked() const;

    /*!
     * @brief Returns the distance up to which this ped spots threats.
     * It is the faithful perception range (see getPerceptionRange()); the
     * original `func_318fe` already folds the weapon range into it.
     * @return The detection range in distance units
     */
    int getDetectionRange();

    /*!
     * @brief Returns the time between two scans for threats.
     * For agents, it is the Brain baseline moved by the Intelligence intensity toward
     * a common ceiling or toward twice the baseline. Guards and other non-agent
     * peds have a fixed value.
     * @return The scan interval in milliseconds
     */
    int getScanInterval() const;

    /*!
     * @brief Returns the time this ped takes to aim before firing on its own.
     * For agents, it is the Arms baseline moved by the Adrenaline intensity toward
     * a common ceiling or toward twice the baseline. Guards and other non-agent
     * peds have a fixed value.
     * @return The aiming delay in milliseconds, before the factor of the weapon's handling class
     */
    int getAimingDelay() const;

    /*!
     * @brief Returns the reaction part of the delay between two shots fired on its own.
     * Original `fn_S_PERSON_FOLLOW_AND_ATTACK` (0x337b0):
     * `50 - get_person_adrenlin(50)` ticks, independent of the Brain mod. Guards
     * and other non-agent peds have a fixed value, and persuaded peds another one.
     * @return The autonomous reaction delay in milliseconds
     */
    int getAutonomousReactionDelay() const;

    /*!
     * @brief The police GIVE_WARNING countdown, in simulation ticks.
     * Original `set_who_shot_me` (0x127a0) sets
     * `person[0x2c] = 30 - get_person_adrenlin(30)` before entering the state;
     * `fn_S_PERSON_GIVE_WARNING` (0x33740) counts it down and then goes to
     * FOLLOW_AND_ATTACK. Zero clamps negative values.
     */
    int getWarningDelayTicks() const {
        int ticks = 30 - getPersonAdrenaline(30);
        return ticks < 0 ? 0 : ticks;
    }

    /*!
     * @brief Tells whether the ped reacts to spotted threats on its own.
     * Original `func_318fe` (the `person_intel` observer pass) returns early
     * when `get_person_intelligence(p, 100) <= 0`. There is no per-agent
     * autonomy tier in the original.
     * @return true when the ped's Intelligence level is above its dependency
     */
    bool reactsToThreats() const;

    bool hasAccessCard();

    bool isArmed() { return selectedWeapon() != nullptr; }

protected:
    //! Called before a weapon is selected to check if weapon can be selected.
    bool canSelectWeapon(WeaponInstance *pNewWeapon) override;
    /*!
     * Called when a weapon has been deselected.
     * \param wi The deselected weapon
     */
    void handleWeaponDeselected(WeaponInstance * wi) override;
    //! See WeaponHolder::handleWeaponSelected()
    void handleWeaponSelected(WeaponInstance * wi, WeaponInstance * previousWeapon) override;
    //! See ModOwner::handleModAdded()
    void handleModAdded(Mod *pNewMod) override;
    //! See ModOwner::handleModsCleared()
    void handleModsCleared() override;

    //! Original adjust_bar_levels (0x2fae0): the per-tick health and IPA bars
    void adjustBarLevels();

    //! Original move_people state dispatch (vtable_34054): runs the handler for
    //! `currentStatePerson_` (the port implements movement states as actions).
    void executePersonState(uint32_t elapsed, Mission *pMission);

    /*!
     * @brief Runs the hostile combat state (GUARD_AREA / FOLLOW_AND_ATTACK),
     * folded from the former `PlayerHostileBehaviourComponent`: scans threats,
     * picks the target and drives the aim/follow/fire chain.
     */
    void hostileTick(uint32_t elapsed, Mission *pMission);
    //! Records a shooter as aggressor and re-targets (former kBehvEvtHit handler).
    void hostileHitBy(PedInstance *pShooter);
    //! Ends the burst of an automatic weapon fired on its own, if any.
    void stopAutonomousBurst();
    //! Restarts the aim after a recoil (former loseAim helper).
    void loseAim();
    //! Sets the given target in the ped's chain of alternative actions.
    void retargetAltActions(PedInstance *pTarget);
    //! Finds an action of the given type in the alternative chain, or nullptr.
    MovementAction *findAltAction(Action::ActionType type);

public:
    //! True when this ped runs the hostile combat state.
    bool hasHostileCombat() const { return hostileCombat_; }
    void setHostileCombat(bool val) { hostileCombat_ = val; }

    /*!
     * @brief Runs the police combat state (GIVE_WARNING / follow-and-shoot),
     * folded from the former `PoliceBehaviourComponent`.
     */
    void policeTick(uint32_t elapsed, Mission *pMission);
    //! Handles a behaviour event for the police state (folded from the component).
    void policeEvent(const Behaviour::BehaviourEvent &event);

    /*!
     * @brief Runs the player-agent autonomous combat state (folded from the
     * former `PlayerAgentBehaviourComponent`): scans threats, covers the
     * tactical network and drives the autonomous aim/fire chain.
     */
    void agentTick(uint32_t elapsed, Mission *pMission);
    //! Handles a behaviour event for the player-agent state (folded from the component).
    void agentEvent(const Behaviour::BehaviourEvent &event);

private:
    //! Returns the threat to fire at on its own, or nullptr.
    PedInstance *agentChooseTarget(bool keepTarget);
    //! Engages the chosen target or disengages; returns true when it changed.
    bool agentUpdateTarget(bool keepTarget);
    //! Aims and fires at the given target, without approaching it.
    void agentEngage(PedInstance *pTarget);
    //! Stops firing on its own once its shot is over.
    void agentDisengage();
    //! Sets the aggressor and warns the other tactical-network members.
    void agentSetAggressorAndWarnNetwork(PedInstance *pShooter);
    //! Covers a tactical-network member that has a new aggressor.
    void agentCoverTeammate(PedInstance *pHitMember);


    void policeEjectionFromVehicle(PedInstance *pPed, void *pCtxt);
    //! Find a nearby armed ped and follow and shoot him.
    bool policeFindAndEngageNewTarget(Mission *pMission);
    //! Returns an armed ped (not police) close to this officer, or nullptr.
    PedInstance *policeFindArmedPedNotPolice(Mission *pMission);
    //! Initiates the process of following and shooting at a target.
    void policeFollowAndShootTarget(PedInstance *pArmedGuy);


    //! Makes the ped follow and shoot at the given target.
    void hostileEngage(PedInstance *pTarget);
    //! Makes the ped finish its shot before going back to its default actions.
    void hostileDisengage();
    //! Makes the ped put its weapon away and resume its default actions at once.
    void hostileResumeDefaultActions();

    //! Called when a weapon has no ammo to select another one
    void handleSelectedWeaponHasNoAmmo();

    //! Returns the number of points an agent must have to persuade a ped of given type
    uint16_t getRequiredPointsToPersuade(PedType type);
    //! When a ped dies, changes the persuaded owner/persuaded_group relation.
    void updatePersuadedRelations(Squad *pSquad);

    //! Subclasses reimplement this to update their internal state
    void doUpdateState(uint32_t elapsed) override;

    void handleAnimationEnded() override;

    int applySpeedModifier(int speed) override;


    //! Recomputes the max speed as the speed baseline given by the Legs mod.
    void updateMaxSpeed();
    //! Applies the inventory weight penalty to a speed.
    float applyLoadPenalty(float speed);
    /*!
     * @brief Moves a Reactivity delay by the Adrenaline level (get_person_*).
     * @param baseline The delay given by the Arms mod, in milliseconds
     */
    int applyAdrenalineToDelay(float baseline) const;

    //! set animation based on current state
    void synchDrawnAnimWithActionState();

protected:
    //! Type of Ped
    PedType type_;

    //! This flag tells if this is our agent, assuming it's an agent.
    bool is_our_;

    //! Original person[0x1d] bit 3: set while walking to a structure.
    bool walkToStructure_;

    //! Original person[0x1e]: distance to the destination when the hug started.
    int hugLastDist_;
    //! Original person[0x5a]: the blocked (wall) direction found by the decision.
    uint8_t hugDir_;
    //! Original person[0x59]: the hug counter (4 at start).
    uint8_t hugCounter_;
    //! Original person[0x42]: the hug countdown timer.
    int hugTimer_;
    //! Port-only: true while `gotoPointStep` is in the HUG state.
    bool hugging_;
    //! Port-only: the HUG_RIGHT (-0x40) / HUG_LEFT (+0x40) offset.
    int hugOffset_;

    //! Original person[0x19]: the state id currently running.
    int currentStatePerson_;
    //! Original person[0x58]: the requested next state id.
    int nextStatePerson_;
    //! Original person[0x5b]: the road direction stored before a turn-around.
    uint8_t roadDirection_ = 0;
    //! Original person[0xb] bit 4: the ped walks by default (wander state).
    bool walks_ = false;
    //! Original person[0x2a]: the linked target/flee-from person.
    PedInstance *targetPerson_ = nullptr;
    //! Original person[0x2c]: the state countdown timer.
    int stateTimer_ = 0;
    //! True when the ped runs the hostile combat state.
    bool hostileCombat_ = false;
    //! Hostile combat status (GUARD_AREA / FOLLOW_AND_ATTACK lifecycle).
    int combatStatus_ = 0;
    //! Police combat status (GIVE_WARNING / follow-and-shoot lifecycle).
    int policeStatus_ = 0;
    //! Police scout timer, in milliseconds.
    int policeScoutTimer_ = 0;
    //! Original person[0x55]: the raw speed stat.
    int speedStat_;

    //! Stores the current vehicle the ped is in. Null if not in vehicle.
    Vehicle *in_vehicle_;

    //! Base max speed for the ped's type, unaffected by mods or inventory weight.
    int baseMaxSpeed_;

    /*! Ped's behaviour.*/
    Behaviour behaviour_;
    /*! Threats this ped is aware of.*/
    TrackedThreats trackedThreats_;
    /*!
     * Default and Alternative actions are predefined sequences of actions for non player 
     * controlled peds. Those actions are not deleted when finished.
     * Default actions come from the original mission file.
     */
    MovementAction *defaultAction_;
    /*!
     * Alternative actions are used by ped to react in certain situations (like fight).
     */
    MovementAction *altAction_;
    //! The action currently performed by the ped (everything outside of using a weapon).
    MovementAction *currentAction_;
    /*! Current action of using a weapon.*/
    UseWeaponAction *pUseWeaponAction_;
    
    //! The list of animations for the ped
    PedAnimations animations_;
    //! State of the ped
    PedActionState state_;
    //! Id of the group the ped fights for; a persuaded ped takes its owner's
    uint32_t obj_group_id_;
    
    //! controller of ped - for persuaded
    PedInstance *owner_;
    //! Points obtained by agents for persuading peds
    uint16_t totalPersuasionPoints_;
    //! The group of peds that this ped has persuaded
    std::set <PedInstance *> persuadedSet_;
    //! Persuaded peds that have become threats to this ped for the rest of the mission
    std::set <PedInstance *> recordedThreats_;
    //! Tells whether the panic can react to panic or not
    bool panicImmuned_;
    //! This field is used to select a weapon after medikit was used
    WeaponInstance *pSelectedWeaponBeforeMedikit_;

    //! Adrenaline boost
    IPAStim adrenaline_;
    //! Perception boost
    IPAStim perception_;
    //! Intelligence boost
    IPAStim intelligence_;
    //! Original person[0x53]: the shared tick counter of adjust_bar_levels
    uint8_t ipaCounter_ = 0;
    //! Milliseconds accumulated toward the next adjust_bar_levels tick
    uint32_t ipaAccumulator_ = 0;
};

/** \brief Event sent when our agent has died
 */
struct AgentDiedEvent {
    PedInstance *pPed;
};

/** \brief Event sent when an agent has selected or deselected a shooting weapon.
 */
struct ShootingWeaponSelectedEvent {
    //! The agent who has selected/deselected the weapon
    PedInstance *pPed;
    //! True means it was a selection, false a deselection
    bool isSelected;
};

/** \brief Event sent when a policeman warns an armed agent.
 */
struct PoliceWarningEmittedEvent {
    // for compilation
    int id;
};

}
#endif
