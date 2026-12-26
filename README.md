# Revolt - Remaster of [Syndicate (1993)](https://en.wikipedia.org/wiki/Syndicate_(1993_video_game))

![Screenshot](screenshot.png)

## Improvements

Make it playable with modern controls and high-resolution screens.

- Fullscreen by default, preserving aspect ratio as in the original DOS game.
- Configurable scaling. Set for example scale_factor = 3 in user.conf. Default is calculated depending on resolution.
- See more of the map in a zoomed out view, pixel-perfect integer scaled.
- Hold down Tab (or the middle mouse button) to pan the view using the mouse.
- Smooth panning with WASD keys.
- High framerate. If you have a 144 Hz monitor scrolling is 144 fps (for example).
- Faster menu transitions.
- Press key 1-4 to select agent. Double press key 1-4 to center on agent.
- Syndicate Plus data files supported. Data files from [GOG](https://www.gog.com/en/game/syndicate) works.
- Accurate game logic verified against the original (In Progress)

## Credits
This project is a fork of FreeSynd [FreeSynd](https://freesynd.sourceforge.io).

The disassembly in [syndicatfx](https://github.com/swfans/syndicatfx) was used as reference.

## License
Revolt is released under the GNU General Public License, version 3.
See [COPYING](COPYING) for the full license text. It is a fork of
[FreeSynd](https://freesynd.sourceforge.io), which is also GPLv3.

Parts of the code derive from other GPLv3 projects:
- Preliminary work on the level files by Tomasz Lis.
- The "libsyndicate" library by Paul Chavent.

## Controls

### Menus
 * Left / Right : Move the mission selector on the map screen.
 * Up / Down   : Increase / decrease the tax rate of the selected country by 1%.
   Holding Control while clicking the on-screen button changes the rate by 10%.
   Rates above 30% make the population rebellious (the mission must be played
   again); rates below 30% upgrade the population status to "very happy".
 * Page Up / Page Down : Increase / decrease the tax rate by 10%.

### Agent Selection Menu
 * Right click on an agent number : (de-)activates the agent.
 * Right click and drag a weapon onto an agent number : exchange the weapon.

### In game
 * F1 - F8 : select/deselect an inventory item. Holding Control when selecting
   a Medikit applies it to all selected agents that own one; the same works for
   an Energy Shield.
 * 1 - 4 : select the corresponding agent. Press the same key again quickly to
   center the view on that agent; hold Control to add/remove the agent from the
   current selection.
 * 0 : select all agents, or only the leader.
 * Arrow keys or W A S D : scroll the map.
 * Hold Tab (or the middle mouse button) and move the mouse : pan the view.
 * P : pause the game.
 * Ctrl + D : self-destruct the selected agent(s). A Mod Chest v2/v3 will
   explode and damage everything nearby.
 * Left click an inventory item : (de-)select or activate it. Ctrl + left click
   a Medikit to apply it to all selected agents that own one.
 * Right click an inventory item : drop it on the ground.
 * Left click an item on the map : order the agent(s) to pick it up.
 * Left click a vehicle : order the agent(s) to enter or leave it.
 * Space : continue after a mission succeeds or fails.
 * Escape : abort the current mission.

The following experimental commands are added to the execution queue:
 * Ctrl + Left click  : set a waypoint for the selected agents.
 * Ctrl + Right click : set a target to shoot for the selected agents.

Debug builds only:
 * F11 : instantly complete the mission.
 * F12 : instantly fail the mission.

## Data files
Original game data files are needed and is not included here.

### User data files info
macOS: Put data files in ~/Library/Application Support/Syndicate/DATA
Windows: Should find GOG install. You can also put them in install folder in DATA sub-folder.

### Developer data files info

Put each data set in the repository root and select the one to bundle with `FS_ORIGINAL_DATA`:

```
cmake -DFS_ORIGINAL_DATA=data_plus -B build
```

```
data_floppy/    # Syndicate original release floppy version
data_plus/      # Syndicate Plus version (SYNDICAT folder)
data_revolt/    # Syndicate: American Revolt (DATADISK folder) ⚠️ Not working yet
```

## Configuration

Revolt stores a single per-user `user.conf` and the save games in a `.revolt`
folder in your home directory:

- Linux / macOS: `~/.revolt/user.conf`, saves in `~/.revolt/save/`
- Windows: `%USERPROFILE%\.revolt\user.conf`, saves in `%USERPROFILE%\.revolt\save\`

The file is created on first run.

Run `./revolt --help` for the available command-line options. Parameters:

- `fullscreen` (true/false) — run in fullscreen mode. Default `true`.
- `scale_factor` — integer pixel scale. `0` (default) picks a factor from the
  screen resolution.
- `language` — 0: OS locale, 1: français, 2: italiano, 3: deutsch, 4: english.
- `sound_volume` — 0 to 128.
- `play_intro` (true/false) — play the introduction. Turned off automatically
  after the first launch.
- `test_data` (true/false) — verify the original game data on every startup
  (default `true`). Set to `false` to skip the check.
- `original_data_dir` — path to the original Syndicate "DATA" directory. Empty
  means auto-detect (see "Data files").

## Build dependencies

### Must be installed beforehand
* [CMake](https://cmake.org/) >= 3.28
* [SDL3](https://github.com/libsdl-org/SDL)
* [SDL3_image](https://github.com/libsdl-org/SDL_image)
* [SDL3_mixer](https://github.com/libsdl-org/SDL_mixer)
* [libpng](https://github.com/pnggroup/libpng)

### Optional
* [Catch2](https://github.com/catchorg/Catch2)
* [dylibbundler](https://github.com/auriamg/macdylibbundler)

### Downloaded automatically if missing
* [CLI11](https://github.com/CLIUtils/CLI11)
* [utfcpp](https://github.com/nemtrif/utfcpp)
* [CRC++](https://github.com/d-bahr/CRCpp)
* [libADLMIDI](https://github.com/Wohlstand/libADLMIDI)

```bash
cmake -DCMAKE_BUILD_TYPE=Release -DCMAKE_MAKE_PROGRAM=ninja -G Ninja -B build
cmake --build build --target all -j 6
```

### Start with lots of cash and all weapons and mods unlocked
./revolt -m 18 -c "STACKED"

## TODO
* New high res icon for current Mac/Windows/Linux. .svg, .icns, .png, .ico
* Fix build warnings. Use CLion MCP to fix static anlysis warnings.
* American Revolt support.

## Wild ideas
* Multiplayer. American Revolt expansion has 10 multiplayer maps. I never got to experience NetBIOS multiplayer in Syndicate back in the day. It is the end goal of this project to be able to play Syndicate LAN TCP/IP multiplayer.
* Option to see inside buildings when agent enter a building. Should be possible to do with 50% transparency on the tiles when agens are inside.
* Modern HUD layouts that can be cycled with F12 in game. Bottom corners HUD layout.
* Interpolate the animations of agents, NPCs, cars etc. Smother animations without affecting game speed.
