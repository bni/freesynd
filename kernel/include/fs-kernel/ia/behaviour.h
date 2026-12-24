/*
 *  FreeSynd - a remake of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2013  Bohdan Stelmakh <chamel@users.sourceforge.net>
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

#ifndef IA_BEHAVIOUR_H_
#define IA_BEHAVIOUR_H_

#include <list>

#include "fs-utils/misc/timer.h"
#include "fs-kernel/ia/actions.h"

namespace fs_knl {
class Mission;
class PedInstance;
class BehaviourComponent;
class WeaponInstance;

/*!
 * A Behaviour drives the ped's reactions.
 * It is composed of a set of components, each one
 * responsible for an aspect of the reaction.
 * Behaviour reacts to events and modify the ped's
 * actions.
 */
class Behaviour {
public:
    /*!
     * List of events that may affect behaviours.
     */
    enum BehaviourEventType {
        //! An agent has activated his Persuadotron
        kBehvEvtPersuadotronActivated,
        //! An agent has deactivated his Persuadotron
        kBehvEvtPersuadotronDeactivated,
        //! A ped has been hit : the context is the ShootableMapObject that shot
        kBehvEvtHit,
        //! A ped has shown his weapon
        kBehvEvtWeaponOut,
        //! A ped has cleared his weapon
        kBehvEvtWeaponCleared,
        //! An action has ended
        kBehvEvtActionEnded,
        //! An agent is getting into a vehicle so do his persuadeds
        kBehvEvtEnterVehicle,
        //! Car driver has been shot so he is ejected from the car
        kBehvEvtEjectedFromVehicle,
        //! Another member of the tactical network has a new aggressor : the context is that member
        kBehvEvtTeammateHit,
    };

    struct BehaviourEvent {
        PedInstance *pPed;
        BehaviourEventType evtType;
        void *pCtxt;
    };

    struct BehaviourParam {
        //! elapsed Time elapsed since last frame
        uint32_t elapsed;
        //! Mission data
        Mission *pMission;
        //! The owner of the behaviour
        PedInstance *pPed;
    };

    virtual ~Behaviour();

    void setOwner(PedInstance *pPed) { pThisPed_ = pPed; }
    //! Adds a component to the behaviour
    void addComponent(BehaviourComponent *pComp);
    //! Destroy existing components and set given one as new one
    void replaceAllcomponentsBy(BehaviourComponent *pComp);

    /*!
     * @brief Returns the first component of the given type.
     * @tparam T Type of the component
     * @return The component, or nullptr if the behaviour has no component of that type
     */
    template <class T>
    T *component() {
        for (BehaviourComponent *pComp : compLst_) {
            if (T *pFound = dynamic_cast<T *>(pComp)) {
                return pFound;
            }
        }
        return nullptr;
    }

    virtual void execute(uint32_t elapsed, Mission *pMission);

    virtual void handleBehaviourEvent(BehaviourEventType evtType, void *pCtxt = NULL);
protected:
    void destroyComponents();
protected:
    /*! The ped that use this behaviour.*/
    PedInstance *pThisPed_;
    /*! List of behaviour components.*/
    std::list <BehaviourComponent *> compLst_;
};

/*!
 * Abstract class that represent an aspect of a behaviour.
 * A component may be disabled according to certain types of events.
 */
class BehaviourComponent {
public:
    BehaviourComponent() { enabled_ = true; }
    virtual ~BehaviourComponent() {}

    bool isEnabled() { return enabled_; }
    void setEnabled(bool val) { enabled_ = val; }

    virtual void execute(const Behaviour::BehaviourParam &param) = 0;

    virtual void handleBehaviourEvent([[maybe_unused]] const Behaviour::BehaviourEvent &event){};

protected:
    bool enabled_;
};

/*!
 * This class defines commons behaviours for all agents (good or bad).
 * It is responsible for :
 * - regenerating life for agents that are hurt
 */
class CommonAgentBehaviourComponent : public BehaviourComponent {
public:
    //! Amount of health regenerated each period
    static const int kRegeratesHealthStep;

    CommonAgentBehaviourComponent(PedInstance *pPed);

    void execute(const Behaviour::BehaviourParam &param) override;

    void handleBehaviourEvent(const Behaviour::BehaviourEvent &event) override;
private:
    /*! Flag to indicate whether ped can regenerate his health.*/
    bool doRegenerates_;
    //! used for health regeneration
    fs_utl::Timer healthTimer_;
};

/*!
 * Component for user of Persuadotron. Only our agents use this component.
 */
class PersuaderBehaviourComponent : public BehaviourComponent {
public:
    PersuaderBehaviourComponent();

    void execute(const Behaviour::BehaviourParam &param) override;

    void handleBehaviourEvent(const Behaviour::BehaviourEvent &event) override;
private:
    /*! Flag to indicate an agent can use his persuadotron.*/
    bool doUsePersuadotron_;
    int persuadotronRange_;
};

/*!
 * Component for peds who are persuaded by an agent.
 * With this component, peds will follow their owner.
 * When owner has a gun, persuaded will look for a weapon if
 * he has not one already and will show it.
 */
class PersuadedBehaviourComponent : public BehaviourComponent {
public:
    PersuadedBehaviourComponent();

    void execute(const Behaviour::BehaviourParam &param) override;

    void handleBehaviourEvent(const Behaviour::BehaviourEvent &event) override;
private:
    WeaponInstance * findWeaponWithAmmo(Mission *pMission, PedInstance *pPed);
    void changeTargetWeaponInAltActions(WeaponInstance *pWeapon, PedInstance *pPed);

private:
    /*!
     * Status of persuaded.
     */
    enum PersuadedStatus {
        //! Behaviour will wait until current action is finished to initialize
        kPersuadStatusWaitForHitAction,
        //! Behaviour will run some initialization
        kPersuadStatusInitializing,
        //! Default status : just follow the leada
        kPersuadStatusFollow,
        //! Search for a nearby weapon
        kPersuadStatusLookForWeapon,
        //! Saw a weapon, go take it
        kPersuadStatusTakeWeapon
    };

    static const double kMaxRangeForSearchingWeapon;

    PersuadedStatus status_;

    //! used for delaying checking of nearby weapon search
    fs_utl::Timer checkWeaponTimer_;
};

/*!
 * Component for civilians who can panic when a gun is out.
 * Civilians in cars and which have scripted actions don't panic.
 * Civilians who have this component should only have one defaut action:
 * walk continuously.
 */
class PanicComponent : public BehaviourComponent {
public:
    //! Range for looking for armed ped
    static const int kScoutDistance;
    //! The distance a panicking ped walks before calming down
    static const int kDistanceToRun;

    PanicComponent();

    void execute(const Behaviour::BehaviourParam &param) override;

    void handleBehaviourEvent(const Behaviour::BehaviourEvent &event) override;
private:
    //! Checks whether there is an armed ped next to the ped : returns that ped
    PedInstance * findNearbyArmedPed(Mission *pMission, PedInstance *pPed);
    //! Makes the ped runs in the opposite direction from the armed ped
    void  runAway(PedInstance *pPed);
private:
    /*!
     * Status of police behaviour.
     */
    enum PanicStatus {
        //! Default status : not panicking
        kPanicStatusCalm,
        //! Ped is in panic
        kPanicStatusInPanic
    };

    PanicStatus status_;
    /*! This timer is used to delay checking by the ped in order to
     * not consume too much CPU.*/
    fs_utl::Timer scoutTimer_;
    /*! Use to detect if ped is getting from panic to not panic.*/
    bool backFromPanic_;
    /*! The ped that frightened this civilian.*/
    PedInstance *pArmedPed_;
};

class PoliceBehaviourComponent : public BehaviourComponent {
public:
    PoliceBehaviourComponent();

    void execute(const Behaviour::BehaviourParam &param) override;

    void handleBehaviourEvent(const Behaviour::BehaviourEvent &event) override;
private:
    void handleEjectionFromVehicle(PedInstance *pPed, void *pCtxt);
    //! Find a nearby armed Ped and follow and shoot him
    bool findAndEngageNewTarget(Mission *pMission, PedInstance *pPed);
    //! Checks whether there is an armed ped next to the ped : returns that ped
    PedInstance * findArmedPedNotPolice(Mission *pMission, PedInstance *pPed);
    //! Initiate the process of following and shooting at a target
    void followAndShootTarget(PedInstance *pPed, PedInstance *pArmedGuy);
private:
    static const int kPoliceScoutDistance;
    static const int kPolicePendingTime;
    /*!
     * Status of police behaviour.
     */
    enum PoliceStatus {
        //! Police is walking or driving car
        kPoliceStatusDefault,
        //! Search for someone who pulled his gun
        kPoliceStatusAlert,
        //! Move closer from target to shoot at him
        kPoliceStatusFollowAndShootTarget,
        //! When target drops his weapon, wait some time
        kPoliceStatusPendingEndFollow,
        //! after waiting, check if police should go on patrol again
        kPoliceStatusCheckReengageOrDefault,
        //! Police ped is going away from vehicle
        kPoliceStatusOutOfVehicle
    };

    PoliceStatus status_;
    /*! This timer is used to delay checking by the ped in order to
     * not consume too much CPU.*/
    fs_utl::Timer scoutTimer_;
    /*! The ped that the police officer is watching and eventually shooting at.*/
    PedInstance *pTarget_;
};

/*!
 * This behaviour is for guards and enemy agents, who fight the player's agents
 * and the peds persuaded by the player.
 * The ped scans for threats at its scan interval and engages the first of its
 * tracked threats. It keeps its target as long as the target is tracked.
 * When a threat hits it, the shooter becomes its aggressor and the ped
 * chooses its target again among its updated tracked threats.
 * When it tracks no threat anymore, it finishes its shot, puts its weapon away
 * and goes back to its default actions.
 * In a vehicle, it neither scans nor fires, and a hit makes no aggressor.
 */
class PlayerHostileBehaviourComponent : public BehaviourComponent {
public:
    PlayerHostileBehaviourComponent();

    void execute(const Behaviour::BehaviourParam &param) override;

    void handleBehaviourEvent(const Behaviour::BehaviourEvent &event) override;

    /*!
     * @brief Returns the threat the owner engages.
     * @return The target, or nullptr if the owner engages no one
     */
    PedInstance *target() const { return pTarget_; }

private:
    //! Records the shooter as a threat or an aggressor, then chooses the target again
    void handleHitBy(PedInstance *pPed, PedInstance *pShooter);
    //! Makes the ped follow and shoot at the given target
    void engage(PedInstance *pPed, PedInstance *pTarget);
    //! Makes the ped finish its shot before going back to its default actions
    void disengage(PedInstance *pPed);
    //! Makes the ped put its weapon away and resume its default actions at once
    void resumeDefaultActions(PedInstance *pPed);

private:
   /*!
     * Status for behavior.
     */
    enum PlayerHostileStatus {
        //! Default status : ped executes default actions
        kHostileStatusDefault,
        //! The owner has a target : it follows it and shoots when nearby
        kHostileStatusEngaging,
        //! The owner tracks no threat anymore : it finishes its shot
        kHostileStatusDisengaging,
        //! The last shot is over : the owner puts its weapon away and resumes its default actions
        kHostileStatusShotFinished
    };

    PlayerHostileStatus status_;
    /*! The ped that the owner has targeted and potentially is shooting at.*/
    PedInstance *pTarget_;
};

/*!
 * This behaviour is for the player's agents, who act on their own according to
 * their autonomy tier.
 * The agent scans for threats at its scan interval, and a threat that hits it
 * becomes its aggressor, whatever its tier.
 * - At tier 0, it never acts on its own.
 * - At tier 1, it fires back at its aggressor, only if it already holds a loaded
 *   shooting weapon and its aggressor is within that weapon's range. It aims
 *   before firing, never draws a weapon and never approaches: when its aggressor
 *   is out of range, it waits.
 * - At tier 2 and above, with tracked threats and nothing or an empty weapon in
 *   hand, it first draws its best loaded weapon. It never swaps a loaded weapon or
 *   an item that does not shoot: holding a Persuadotron, it does not fire. It
 *   fires at the first tracked threat within the range of its weapon, and keeps
 *   that target while it stays tracked and in range and the agent is not hit.
 *   It never approaches: when no tracked threat is in range, it waits.
 *   Tier 3 behaves like tier 2.
 * In a vehicle, it neither scans nor fires on its own at any tier, and a hit makes
 * no aggressor.
 * A member of the tactical network covers the other members: when one of them gets
 * an aggressor, the agent sorts its tracked threats again at once, giving priority
 * to that aggressor if within its detection range, and, at tier 2 and above and
 * carrying out no order, chooses its target again as when it is hit itself. A new
 * target needs a new aim; an unchanged target keeps its aim.
 * Members also spread their fire: at tier 2 and above, a member choosing a new target
 * takes a priority threat (its aggressor within perception range or another member's
 * aggressor) at once, otherwise the first threat in range that no other member has as
 * its autonomous target, otherwise the first threat in range. A member's own current
 * target never counts as engaged by the others.
 */
class PlayerAgentBehaviourComponent : public BehaviourComponent {
public:
    PlayerAgentBehaviourComponent();

    void execute(const Behaviour::BehaviourParam &param) override;

    void handleBehaviourEvent(const Behaviour::BehaviourEvent &event) override;

    /*!
     * @brief Returns the threat the owner fires at on its own.
     * @return The target, or nullptr if the owner fires at no one
     */
    PedInstance *target() const { return pTarget_; }

private:
    //! Returns the threat the owner should fire at on its own, or nullptr.
    //! At tier 2 and above, keepTarget keeps the current target while it is tracked and in range
    PedInstance *chooseTarget(PedInstance *pPed, bool keepTarget);
    //! Engages the chosen target, or disengages: returns true if the target has changed
    bool updateTarget(PedInstance *pPed, bool keepTarget);
    //! Makes the owner aim and fire at the given target, without approaching it
    void engage(PedInstance *pPed, PedInstance *pTarget);
    //! Makes the owner stop firing on its own once its shot is over
    void disengage(PedInstance *pPed);
    //! Sets the aggressor of the owner and warns the other members of the tactical network
    void setAggressorAndWarnNetwork(PedInstance *pPed, PedInstance *pShooter);
    //! Covers another member of the tactical network that has a new aggressor
    void coverTeammate(PedInstance *pPed);

private:
    /*! The ped that the owner fires at on its own, or nullptr.*/
    PedInstance *pTarget_;
};

}

#endif // IA_BEHAVIOUR_H_
