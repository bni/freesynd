#
#  Revolt - a remaster of the classic Bullfrog game "Syndicate".
#
#   Copyright (C) 2023-2025  Benoit Blancard <benblan@users.sourceforge.net>
#
#   This program is free software: you can redistribute it and/or
#  modify it under the terms of the GNU General Public License as 
#  published by the Free Software Foundation, either version 3 of the
#  License, or (at your option) any later version.
#
#   This program is distributed in the hope that it will be useful,
#  but WITHOUT ANY WARRANTY; without even the implied warranty of 
#  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
#  See the GNU General Public License for more details.
#
#   You should have received a copy of the GNU General Public License
#  along with this program. If not, see <https://www.gnu.org/licenses/>. 
# 

# Note that headers are optional, and do not affect add_library, but they will not
# show up in IDEs unless they are listed in add_library.

set(HEADER_LIST
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/model/mod.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/model/modowner.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/model/position.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/model/path.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/model/pathsurfaces.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/model/trig.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/model/movement.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/model/roadfield.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/model/leveldata.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/model/agent.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/model/capability.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/model/ipastim.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/model/mapobject.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/model/missionbriefing.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/model/research.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/model/sfxobject.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/model/shot.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/model/static.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/model/damage.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/model/map.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/model/mission.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/model/objectivedesc.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/model/pedactionstate.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/model/ped.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/model/train.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/model/vehicle.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/model/squad.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/model/time.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/model/weapon.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/model/weaponholder.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/ia/actions.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/ia/behaviour.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/ia/cpai.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/ia/trackedthreats.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/mgr/agentmanager.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/mgr/pedmanager.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/mgr/mapmanager.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/mgr/modmanager.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/mgr/researchmanager.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/mgr/weaponmanager.h"
    "${Revolt_SOURCE_DIR}/kernel/include/fs-kernel/mgr/missionmanager.h"
    )

set(SOURCE_LIST
    "${Revolt_SOURCE_DIR}/kernel/src/model/agent.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/model/ipastim.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/model/mod.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/model/map.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/model/mapobject.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/model/missionbriefing.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/model/mission.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/model/objectivedesc.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/model/trig.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/model/movement.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/model/roadfield.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/model/ped.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/model/pedactions.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/model/research.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/model/static.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/model/sfxobject.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/model/shot.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/model/squad.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/model/time.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/model/train.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/model/vehicle.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/model/weapon.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/model/weaponholder.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/ia/actions.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/ia/behaviour.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/ia/cpai.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/ia/trackedthreats.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/mgr/agentmanager.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/mgr/pedmanager.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/mgr/mapmanager.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/mgr/modmanager.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/mgr/researchmanager.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/mgr/weaponmanager.cpp"
    "${Revolt_SOURCE_DIR}/kernel/src/mgr/missionmanager.cpp"
    )

# Make an automatic library - will be static or dynamic based on user setting
add_library(fs_kernel ${SOURCE_LIST} ${HEADER_LIST})
add_library(Revolt::Kernel ALIAS fs_kernel)

# We need this directory, and users of our library will need it too
target_include_directories(fs_kernel PUBLIC include)

target_link_libraries(fs_kernel PRIVATE Revolt::Utils Revolt::Engine )

# IDEs should put the headers in a nice place
source_group(
  TREE "${PROJECT_SOURCE_DIR}/kernel/include"
  FILES ${HEADER_LIST})

if(BUILD_TESTING)
    add_subdirectory(test)
endif()

