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


}

#endif // IA_BEHAVIOUR_H_
