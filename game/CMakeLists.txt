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

# Add this folder to the include directories.
include_directories (${CMAKE_CURRENT_SOURCE_DIR})

set (SOURCES
	app.cpp
	core/gamesession.cpp
	core/gamecontroller.cpp
	revolt.cpp
	menus/agentselectorrenderer.cpp
	menus/maprenderer.cpp
	menus/minimaprenderer.cpp
	menus/briefmenu.cpp
	menus/confmenu.cpp
	menus/debriefmenu.cpp
	menus/gameplaymenu.cpp
	menus/loadingmenu.cpp
	menus/loadsavemenu.cpp
	menus/mainmenu.cpp
	menus/mapmenu.cpp
	menus/gamemenufactory.cpp
	menus/researchmenu.cpp
	menus/selectmenu.cpp
	menus/squadselection.cpp
)

set(HEADERS
    version.h
	app.h
	core/gamesession.h
	core/gamecontroller.h
	menus/agentselectorrenderer.h
	menus/maprenderer.h
	menus/minimaprenderer.h
	menus/briefmenu.h
	menus/confmenu.h
	menus/debriefmenu.h
	menus/gameplaymenu.h
	menus/loadingmenu.h
	menus/loadsavemenu.h
	menus/mainmenu.h
	menus/mapmenu.h
	menus/gamemenufactory.h
	menus/gamemenuid.h
	menus/researchmenu.h
	menus/selectmenu.h
	menus/squadselection.h
)

source_group(Menus REGULAR_EXPRESSION menus/*)
source_group(Core REGULAR_EXPRESSION core/*)

# When building for Mac, it will build as a Bundle
add_executable (revolt MACOSX_BUNDLE ${SOURCES} ${HEADERS})

target_link_libraries (revolt PRIVATE Revolt::Utils Revolt::Engine Revolt::Kernel)

# We only define an install target if we're doing a release build.
if (APPLE)
    install (TARGETS revolt BUNDLE DESTINATION .)

	set(MACOS_ASSETS "${CMAKE_SOURCE_DIR}/resources/icons/sword.icns")
	target_sources(revolt PUBLIC ${MACOS_ASSETS})

	add_dependencies(revolt revolt-data)
	add_custom_command(TARGET revolt POST_BUILD
						COMMAND ${CMAKE_COMMAND} -E copy_directory
						"${FS_DATA_STAGE}"
						"$<TARGET_FILE_DIR:revolt>/../Resources")

	add_custom_command(TARGET revolt POST_BUILD
		COMMAND ${CMAKE_COMMAND} -E rename
				"$<TARGET_FILE:revolt>"
				"$<TARGET_FILE_DIR:revolt>/revolt"
		COMMAND /usr/libexec/PlistBuddy -c "Set :CFBundleExecutable revolt"
				"$<TARGET_BUNDLE_DIR:revolt>/Contents/Info.plist"
		VERBATIM)

	find_program(DYLIBBUNDLER_EXE dylibbundler REQUIRED)

	add_custom_command(TARGET revolt POST_BUILD
		COMMAND ${CMAKE_COMMAND} -E make_directory
				"$<TARGET_BUNDLE_DIR:revolt>/Contents/Frameworks"
		COMMAND ${DYLIBBUNDLER_EXE}
				-od -b -of
				-x "$<TARGET_BUNDLE_DIR:revolt>/Contents/MacOS/revolt"
				-d "$<TARGET_BUNDLE_DIR:revolt>/Contents/Frameworks/"
				-p "@loader_path/../Frameworks/"
		COMMENT "Bundling dylibs into Revolt.app/Contents/Frameworks"
		VERBATIM)

	# Override certain properties to make the revolt
	# executable into an application bundle for macOS.
	set_target_properties (revolt PROPERTIES
		OUTPUT_NAME "Revolt"
		MACOSX_BUNDLE_BUNDLE_NAME "Revolt"
		MACOSX_BUNDLE_ICON_FILE "sword.icns"
		MACOSX_BUNDLE_GUI_IDENTIFIER "com.revolt.Revolt"
		MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
		MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
		MACOSX_BUNDLE_COPYRIGHT "© 2027 Revolt Team"
		RESOURCE "${MACOS_ASSETS}"
	)

elseif (WIN32)
    # Embed the application icon in the executable's resources.
    set(ICON_PATH "${CMAKE_SOURCE_DIR}/resources/icons/sword.ico")
    configure_file(
        "${CMAKE_SOURCE_DIR}/resources/icons/revolt.rc.in"
        "${CMAKE_CURRENT_BINARY_DIR}/revolt.rc" @ONLY)
    target_sources(revolt PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/revolt.rc")

    install (TARGETS revolt DESTINATION .)
else ()
    # Linux/BSD: install the icon following the freedesktop hicolor theme
    # plus a .desktop entry so desktop environments can display it.
    foreach (size 48 128 256 512)
        install (FILES "${CMAKE_SOURCE_DIR}/resources/icons/linux/${size}x${size}/sword.png"
                 DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps"
                 RENAME revolt.png)
    endforeach ()
    install (FILES "${CMAKE_SOURCE_DIR}/resources/revolt.desktop"
             DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")

    # We use the default installation directory
    install (TARGETS revolt DESTINATION ${CMAKE_INSTALL_FULL_BINDIR})
endif ()

if (NOT APPLE)
    # Deploy the staged runtime data next to the executable so a build-tree
    # run finds it. The layout mirrors the Mac bundle / install tree:
    #   <exe-dir>/data/{cursors,lang,ref,data}
    add_dependencies(revolt revolt-data)
    add_custom_command(TARGET revolt POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
                "${FS_DATA_STAGE}" "$<TARGET_FILE_DIR:revolt>/data")
endif ()
