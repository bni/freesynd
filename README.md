# FreeSynd fork - [Syndicate](https://en.wikipedia.org/wiki/Syndicate_(1993_video_game)) remake

![Screenshot](screenshot.png)

## Improvements

Make it playable with modern controls and high-resolution screens.

- Fullscreen by default, preserving aspect ratio as in the original DOS game.
- Configurable scaling. Set for example scale_factor = 3 in user.conf. Default is calculated depending on resolution.
- See more of the map in a zoomed out view, pixel-perfect integer scaled.
- Hold down Tab key or Mousewheel to pan the view using the mouse.
- Smooth panning with WASD keys.
- High framerate. If you have a 144 Hz monitor scrolling is 144 fps (for example).
- Faster menu transitions.
- Press key 1-4 to select agent. Double press key 1-4 to center on agent.
- Syndicate Plus data files supported. Data files from [GOG](https://www.gog.com/en/game/syndicate) works.
- Accurate game logic verified against the original (In Progress)

## Credits
This project is a fork of FreeSynd [FreeSynd](https://freesynd.sourceforge.io).

The disassembly in [syndicatfx](https://github.com/swfans/syndicatfx) was used as reference.

## Data files
Original game data files are needed and is not included here.

### User data fiels info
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

## Build dependencies

### Must be installed beforehand
* CMake >= 3.28
* SDL3
* SDL3_image
* SDL3_mixer
* libpng

## Optional
* Catch2
* dylibbundler

### Downloaded automatically if missing
* CLI11
* utfcpp
* CRCpp
* libADLMIDI

```bash
cmake -DCMAKE_BUILD_TYPE=Release -DCMAKE_MAKE_PROGRAM=ninja -G Ninja -B build
cmake --build build --target all -j 6
```

### Start with lots of cash and all weapons and mods unlocked
./FreeSynd -m 18 -c "STACKED"

## TODO
* Rename the project to make it distinct from FreeSynd, still a fork but goals are different.
* New high res icon for current Mac/Windows/Linux. .svg, .icns, .png, .ico
* Fix build warnings. Use CLion MCP to fix static anlysis warnings.
* American Revolt support.

## Wild ideas
* Multiplayer. American Revolt has 10 multiplayer maps. I never got to experience NetBIOS multiplayer in Syndicate back in the day. It is the end goal of this project to be able to play Syndicate LAN TCP/IP multiplayer.
* Option to see inside buildings when agent enter a building. Should be possible to do with 50% transparency on the tiles when agens are inside.
* Modern HUD layouts that can be cycled with F12 in game. Bottom corners HUD layout.
* Interpolate the animations of agents, NPCs, cars etc. Smother animations without affecting game speed.
