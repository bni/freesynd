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
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/enginecommon.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/base_app.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/appcontext.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/config.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/system/system.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/gfx/cp437.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/gfx/dirtylist.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/gfx/font.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/gfx/fontmanager.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/gfx/logomanager.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/gfx/sprite.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/gfx/spritemanager.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/gfx/animationloader.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/gfx/animationmanager.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/gfx/tile.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/gfx/tilemanager.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/gfx/fstexture.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/gfx/animationplayer.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/sound/audio.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/sound/musicmanager.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/sound/sound.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/sound/soundmanager.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/io/keys.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/io/resources.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/menus/menu.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/menus/menumanager.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/menus/widget.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/menus/fliplayer.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/menus/flimenu.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/menus/logoutmenu.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/events/event.h"
    "${Revolt_SOURCE_DIR}/engine/include/fs-engine/events/default_events.h"
    )

set(SOURCE_LIST
    "${Revolt_SOURCE_DIR}/engine/src/base_app.cpp"
    "${Revolt_SOURCE_DIR}/engine/src/appcontext.cpp"
    "${Revolt_SOURCE_DIR}/engine/src/system/system.cpp"
    "${Revolt_SOURCE_DIR}/engine/src/gfx/dirtylist.cpp"
    "${Revolt_SOURCE_DIR}/engine/src/gfx/font.cpp"
    "${Revolt_SOURCE_DIR}/engine/src/gfx/fontmanager.cpp"
    "${Revolt_SOURCE_DIR}/engine/src/gfx/sprite.cpp"
    "${Revolt_SOURCE_DIR}/engine/src/gfx/spritemanager.cpp"
    "${Revolt_SOURCE_DIR}/engine/src/gfx/animationloader.cpp"
    "${Revolt_SOURCE_DIR}/engine/src/gfx/animationmanager.cpp"
    "${Revolt_SOURCE_DIR}/engine/src/gfx/animationplayer.cpp"
    "${Revolt_SOURCE_DIR}/engine/src/gfx/logomanager.cpp"
    "${Revolt_SOURCE_DIR}/engine/src/gfx/tile.cpp"
    "${Revolt_SOURCE_DIR}/engine/src/gfx/tilemanager.cpp"
    "${Revolt_SOURCE_DIR}/engine/src/sound/audio.cpp"
    "${Revolt_SOURCE_DIR}/engine/src/sound/musicmanager.cpp"
    "${Revolt_SOURCE_DIR}/engine/src/sound/soundmanager.cpp"
    "${Revolt_SOURCE_DIR}/engine/src/menus/menu.cpp"
    "${Revolt_SOURCE_DIR}/engine/src/menus/menumanager.cpp"
    "${Revolt_SOURCE_DIR}/engine/src/menus/widget.cpp"
    "${Revolt_SOURCE_DIR}/engine/src/menus/fliplayer.cpp"
    "${Revolt_SOURCE_DIR}/engine/src/menus/flimenu.cpp"
    "${Revolt_SOURCE_DIR}/engine/src/menus/logoutmenu.cpp"
    )


find_package (PNG REQUIRED)
find_package (CLI11 REQUIRED)

# This is the main library for this directory
add_library(fs_engine ${SOURCE_LIST} ${HEADER_LIST})
add_library(Revolt::Engine ALIAS fs_engine)

# We need this directory, and users of our library will need it too
target_include_directories(fs_engine PUBLIC include)

target_link_libraries(fs_engine PRIVATE Revolt::Utils PNG::PNG CLI11::CLI11 utf8cpp)
target_link_libraries(fs_engine INTERFACE CLI11::CLI11 utf8cpp)

find_package (SDL3 CONFIG REQUIRED)
find_package (SDL3_image CONFIG REQUIRED)
find_package (SDL3_mixer CONFIG REQUIRED)

option(USE_SYSTEM_SDL "Use SDL Library" ON)

if (USE_SYSTEM_SDL)
    target_compile_definitions(fs_engine PRIVATE "SYSTEM_SDL")

    add_library(fs_engine_sdl STATIC
                  "${Revolt_SOURCE_DIR}/engine/src/system/sdl/system_sdl.cpp"
                  "${Revolt_SOURCE_DIR}/engine/src/system/sdl/fstexture_sdl.cpp"

                  "${Revolt_SOURCE_DIR}/engine/src/system/sdl/system_sdl.h"
                  "${Revolt_SOURCE_DIR}/engine/src/system/sdl/fstexture_sdl.h"
                )
    add_library(Revolt::Engine::Sdl ALIAS fs_engine_sdl)

    target_include_directories(fs_engine_sdl PUBLIC src/system)
    target_include_directories(fs_engine_sdl PRIVATE include)

    target_link_libraries(fs_engine_sdl PUBLIC SDL3::SDL3 SDL3_image::SDL3_image Revolt::Utils)
    target_link_libraries(fs_engine_sdl PRIVATE utf8cpp)

    target_link_libraries(fs_engine PRIVATE Revolt::Engine::Sdl)
endif()

add_library(fs_engine_sdlmixer STATIC
              "${Revolt_SOURCE_DIR}/engine/src/sound/mixer/sdlmixeraudio.cpp"
              "${Revolt_SOURCE_DIR}/engine/src/sound/mixer/sdlmixersound.cpp"

              "${Revolt_SOURCE_DIR}/engine/src/sound/mixer/sdlmixeraudio.h"
              "${Revolt_SOURCE_DIR}/engine/src/sound/mixer/sdlmixersound.h"
            )
add_library(Revolt::Engine::SdlMixer ALIAS fs_engine_sdlmixer)

target_include_directories(fs_engine_sdlmixer PUBLIC src/sound)
target_include_directories(fs_engine_sdlmixer PRIVATE include)
target_link_libraries(fs_engine_sdlmixer PRIVATE Revolt::Utils SDL3::SDL3 SDL3_mixer::SDL3_mixer ADLMIDI)

target_compile_definitions(fs_engine_sdlmixer PUBLIC "HAVE_SDL_MIXER")

target_link_libraries(fs_engine_sdl PUBLIC Revolt::Engine::SdlMixer)


# IDEs should put the headers in a nice place
source_group(
  TREE "${PROJECT_SOURCE_DIR}/engine/include"
  FILES ${HEADER_LIST})

if(BUILD_TESTING)
  add_subdirectory(test)
endif()
