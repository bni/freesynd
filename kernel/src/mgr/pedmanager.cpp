/*
 *  Revolt - a remaster of the classic Bullfrog game "Syndicate".
 *
 *   Copyright (C) 2005  Stuart Binge  <skbinge@gmail.com>
 *   Copyright (C) 2005  Joost Peters  <joostp@users.sourceforge.net>
 *   Copyright (C) 2006  Trent Waddington <qg@biodome.org>
 *   Copyright (C) 2006  Tarjei Knapstad <tarjei.knapstad@gmail.com>
 *   Copyright (C) 2010  Bohdan Stelmakh <chamel@users.sourceforge.net>
 *   Copyright (C) 2024-2025  Benoit Blancard <benblan@users.sourceforge.net>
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

#include "fs-kernel/mgr/pedmanager.h"

#include <stdio.h>
#include <assert.h>

#include "fs-utils/log/log.h"
#include "fs-kernel/mgr/agentmanager.h"
#include "fs-kernel/mgr/modmanager.h"

namespace fs_knl {

namespace {
/*!
 * Equips a mod of the given type from a level-data mod level.
 * A level of 0 means no mod, 1/2/3 means version V1/V2/V3.
 */
void equipModFromLevel(PedInstance *pPed, Mod::EModType type, int level) {
    if (level >= 1 && level <= 3) {
        pPed->addMod(g_modMgr.getMod(type, static_cast<Mod::EModVersion>(level - 1)));
    }
}
}  // namespace

/*!
 * Instanciate a PedInstance from the given data.
 * \param gamdata
 * \param ped_idx Index of the ped in the file.
 * \param map id of the map
 * \return NULL if the ped could not be created.
 */
PedInstance *PedManager::loadInstance(const LevelData::People & gamdata, uint16_t ped_idx, Map *pMap, uint32_t playerGroupId)
{
    if(gamdata.type == 0x0 ||
        gamdata.location == LevelData::kPeopleLocNotVisible ||
        gamdata.location == LevelData::kPeopleLocAboveWalkSurf)
        return nullptr;

    bool isOurAgent = ped_idx < Squad::kMaxSlot;
    if (isOurAgent && !g_agentMgr.isSquadSlotActive(ped_idx)) {
        // Creates agent only if he's active
        return nullptr;
    }if (ped_idx >= 4 && ped_idx < 8) {
        // Ped between index 4 and 7 are not used
        // In original game must be the place where persuaded agents were stored
        return nullptr;
    }

    PedInstance::PedType pedType = getTypeFromValue(gamdata.type_ped);
    auto newped = new PedInstance(ped_idx, pMap, pedType, isOurAgent, getDefaultSpeed(pedType));
    newped->setAnimations(fs_utl::READ_LE_UINT16(gamdata.index_base_anim));

    int hp = fs_utl::READ_LE_INT16(gamdata.health);
    if (isOurAgent) {
        // not in all missions our agents health is 16, this fixes it
        hp = PedInstance::kAgentMaxHealth;
    }else if (hp <= 0) {
        hp = 2;
    }

    newped->setStartHealth(hp);

    newped->setDirection(gamdata.orientation);
    if (gamdata.state == LevelData::kPeopleStateDead) {
        newped->playDeadAnimation();
        newped->setHealth(-1);
    } else {
        newped->setHealth(hp);
        newped->goToState(kPedActionStateStanding, true);
    }
    // this is tile based Z we get, realword Z is in gamdata,
    // for correct calculations of viewpoint, target hit etc.
    // Zr = (Zt * 128) / 256
    int z = fs_utl::READ_LE_UINT16(gamdata.mapposz) >> 7;
    // some peds have z = 0 - map paraguay
    int oz = gamdata.mapposz[0] & 0x7F;
    newped->setSize(32, 32, 256);
    //printf("x %i y %i z %i ox %i oy %i oz %i\n", gamdata.mapposx[1], gamdata.mapposy[1], z, gamdata.mapposx[0], gamdata.mapposy[0], oz);
    newped->setPosition(gamdata.mapposx[1], gamdata.mapposy[1],
                        z, gamdata.mapposx[0],
                        gamdata.mapposy[0], oz);

    newped->initAllLevelsForIPAType(IPAStim::Adrenaline,
        gamdata.adrena_amount, gamdata.adrena_dependency, gamdata.adrena_effect);
    newped->initAllLevelsForIPAType(IPAStim::Intelligence,
        gamdata.inteli_amount, gamdata.inteli_dependency, gamdata.inteli_effect);
    newped->initAllLevelsForIPAType(IPAStim::Perception,
        gamdata.percep_amount, gamdata.percep_dependency, gamdata.percep_effect);

    // Our agents embody an agent of the squad
    Agent *pAg = isOurAgent ? g_agentMgr.squadMember(ped_idx) : nullptr;
    // Original person[0x55]: the level file speed stat (0x20 for most peds).
    newped->setSpeedStat(gamdata.unkn14[2]);
    initPedByType(newped, pAg, playerGroupId, fs_utl::READ_LE_UINT16(gamdata.mods_info));

    return newped;
}

/*!
 * @brief Initializes the groups and the behaviour of the ped according to its type.
 * @param pPed The ped to initialize
 * @param pAgent The agent the ped embodies, or nullptr if the ped is not one of our agents
 * @param playerGroupId Id of the group of our agents
 */
void PedManager::initPedByType(PedInstance *pPed, Agent *pAgent, uint32_t playerGroupId, uint16_t modsInfo) {
    if (pAgent) {
        initOurAgent(pAgent, playerGroupId, pPed);
    } else {
        switch (pPed->type()) {
        case PedInstance::kPedTypeAgent:
            initEnemyAgent(pPed, modsInfo);
            break;
        case PedInstance::kPedTypeGuard:
            initGuard(pPed);
            break;
        case PedInstance::kPedTypePolice:
            initPolice(pPed);
            break;
        case PedInstance::kPedTypeCivilian:
            initCivilian(pPed);
            break;
        case PedInstance::kPedTypeCriminal:
            initCriminal(pPed);
            break;
        }
    }
}

/*!
 * @brief Returns the ped type matching the given value of the mission data.
 * @param value The type value read in the mission data
 * @return Civilian when the value is unknown
 */
PedInstance::PedType PedManager::getTypeFromValue(uint8_t value) {
    switch(value) {
    case 0x01:
        return PedInstance::kPedTypeCivilian;
    case 0x02:
        return PedInstance::kPedTypeAgent;
        break;
    case 0x04:
        return PedInstance::kPedTypePolice;
        break;
    case 0x08:
        return PedInstance::kPedTypeGuard;
        break;
    case 0x10:
        return PedInstance::kPedTypeCriminal;
        break;
    }

    return PedInstance::kPedTypeCivilian;
}

int PedManager::getDefaultSpeed(PedInstance::PedType type) {
    switch (type) {
        case PedInstance::kPedTypeCivilian :
            return 128;
        case PedInstance::kPedTypeAgent :
            return 256;
        case PedInstance::kPedTypePolice :
            return 160;
        case PedInstance::kPedTypeGuard :
            return 192;
        case PedInstance::kPedTypeCriminal:
            return 128;
        default:
            return 0;
    }
}

/*!
 * Initialize the ped instance as one of our agent.
 * \param pAgent The agent reference
 * \param obj_group_id Id of the agent's group.
 * \param pPed The ped to initialize
 */
void PedManager::initOurAgent(Agent *pAgent, unsigned int obj_group_id, PedInstance *pPed) {
    LOG(Log::k_FLG_GAME, "PedManager","initOurAgent", ("Create player agent with id %d", pPed->id()))

    while (pAgent->numWeapons()) {
        WeaponInstance *wi = pAgent->removeWeaponAtIndex(0);
        pPed->addWeapon(wi);
        wi->setOwner(pPed);
    }
    pAgent->transferMods(*pPed);

    pPed->setObjGroupID(obj_group_id);

    // Set components of behaviour for our agent. The autonomous combat state is
    // folded into PedInstance (agentTick/agentEvent).
    pPed->behaviour().addComponent(new PersuaderBehaviourComponent());
}

/*!
 * Initialize the ped instance as an enemy agent.
 * \param p_agent The agent reference
 * \param obj_group_id Id of the agent's group.
 * \param pPed The ped to initialize
 */
void PedManager::initEnemyAgent(PedInstance *pPed, uint16_t modsInfo) {
    LOG(Log::k_FLG_GAME, "PedManager","initEnemyAgent", ("Create enemy agent with id %d", pPed->id()))

    pPed->setObjGroupID(PedInstance::kEnemyAgentGroupId);
    // Enemy agents get the mods stored in the level data (2 bits per mod).
    // A value of 0 means no mod, otherwise V1/V2/V3 for 1/2/3.
    equipModFromLevel(pPed, Mod::MOD_LEGS, (modsInfo >> 1) & 0x3);
    equipModFromLevel(pPed, Mod::MOD_ARMS, (modsInfo >> 3) & 0x3);
    equipModFromLevel(pPed, Mod::MOD_CHEST, (modsInfo >> 5) & 0x3);
    equipModFromLevel(pPed, Mod::MOD_HEART, (modsInfo >> 7) & 0x3);
    equipModFromLevel(pPed, Mod::MOD_EYES, (modsInfo >> 9) & 0x3);
    equipModFromLevel(pPed, Mod::MOD_BRAIN, (modsInfo >> 11) & 0x3);

    pPed->setHostileCombat(true);
    // The combat states are driven by the state dispatcher (vtable_34054).
    pPed->setNextStatePerson(PedInstance::kPersonStateGuardArea);
}

/*!
 * Initialize the ped instance as a guard.
 * \param p_agent The agent reference
 * \param obj_group_id Id of the agent's group.
 * \param pPed The ped to initialize
 */
void PedManager::initGuard(PedInstance *pPed) {
    LOG(Log::k_FLG_GAME, "PedManager","initGuard", ("Create guard with id %d", pPed->id()))

    pPed->setObjGroupID(PedInstance::kGuardGroupId);
    
    pPed->setHostileCombat(true);
    // The combat states are driven by the state dispatcher (vtable_34054).
    pPed->setNextStatePerson(PedInstance::kPersonStateGuardArea);
}

/*!
 * Initialize the ped instance as a police.
 * \param p_agent The agent reference
 * \param obj_group_id Id of the agent's group.
 * \param pPed The ped to initialize
 */
void PedManager::initPolice(PedInstance *pPed) {
    LOG(Log::k_FLG_GAME, "PedManager","initPolice", ("Create police with id %d", pPed->id()))

    pPed->setObjGroupID(PedInstance::kPoliceGroupId);
    // The police combat state is folded into PedInstance (policeTick/policeEvent).
}

/*!
 * Initialize the ped instance as a civilian.
 * \param p_agent The agent reference
 * \param obj_group_id Id of the agent's group.
 * \param pPed The ped to initialize
 */
void PedManager::initCivilian(PedInstance *pPed) {
    LOG(Log::k_FLG_GAME, "PedManager","initCivilian", ("Create civilian with id %d", pPed->id()))

    pPed->setObjGroupID(PedInstance::kCivilianGroupId);

    pPed->behaviour().addComponent(new PanicComponent());
}

/*!
 * Initialize the ped instance as a criminal.
 * \param p_agent The agent reference
 * \param obj_group_id Id of the agent's group.
 * \param pPed The ped to initialize
 */
void PedManager::initCriminal(PedInstance *pPed) {
    LOG(Log::k_FLG_GAME, "PedManager","initCriminal", ("Create criminal with id %d", pPed->id()))

    pPed->setObjGroupID(PedInstance::kCriminalGroupId);
}

}