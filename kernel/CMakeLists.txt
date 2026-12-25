#
#  FreeSynd - a remake of the classic Bullfrog game "Syndicate".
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
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/model/mod.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/model/modowner.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/model/position.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/model/path.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/model/pathsurfaces.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/model/trig.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/model/movement.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/model/roadfield.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/model/leveldata.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/model/agent.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/model/capability.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/model/ipastim.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/model/mapobject.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/model/missionbriefing.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/model/research.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/model/sfxobject.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/model/shot.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/model/static.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/model/damage.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/model/map.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/model/mission.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/model/objectivedesc.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/model/pedactionstate.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/model/ped.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/model/train.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/model/vehicle.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/model/squad.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/model/time.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/model/weapon.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/model/weaponholder.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/ia/actions.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/ia/behaviour.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/ia/cpai.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/ia/trackedthreats.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/mgr/agentmanager.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/mgr/pedmanager.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/mgr/mapmanager.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/mgr/modmanager.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/mgr/researchmanager.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/mgr/weaponmanager.h"
    "${Freesynd_SOURCE_DIR}/kernel/include/fs-kernel/mgr/missionmanager.h"
    )

set(SOURCE_LIST
    "${Freesynd_SOURCE_DIR}/kernel/src/model/agent.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/model/ipastim.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/model/mod.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/model/map.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/model/mapobject.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/model/missionbriefing.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/model/mission.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/model/objectivedesc.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/model/trig.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/model/movement.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/model/roadfield.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/model/ped.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/model/pedactions.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/model/pedpathfinding.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/model/research.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/model/static.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/model/sfxobject.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/model/shot.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/model/squad.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/model/time.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/model/train.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/model/vehicle.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/model/weapon.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/model/weaponholder.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/ia/actions.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/ia/behaviour.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/ia/cpai.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/ia/trackedthreats.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/mgr/agentmanager.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/mgr/pedmanager.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/mgr/mapmanager.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/mgr/modmanager.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/mgr/researchmanager.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/mgr/weaponmanager.cpp"
    "${Freesynd_SOURCE_DIR}/kernel/src/mgr/missionmanager.cpp"
    )

# Make an automatic library - will be static or dynamic based on user setting
add_library(fs_kernel ${SOURCE_LIST} ${HEADER_LIST})
add_library(Freesynd::Kernel ALIAS fs_kernel)

# We need this directory, and users of our library will need it too
target_include_directories(fs_kernel PUBLIC include)

target_link_libraries(fs_kernel PRIVATE Freesynd::Utils Freesynd::Engine )

# IDEs should put the headers in a nice place
source_group(
  TREE "${PROJECT_SOURCE_DIR}/kernel/include"
  FILES ${HEADER_LIST})

if(BUILD_TESTING)
    add_subdirectory(test)
endif()

