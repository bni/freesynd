# About this fork of FreeSynd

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
- Syndicate Plus data files supported.
- Accurate game logic verified against the original (In Progress)
- Ported to SDL3, so will use Metal on macOS.
- Much easier to get a build going, updated and less obscure dependencies.

All credits to the original FreeSynd authors and Bullfrog.

## Data files
Only DOS versions data is supported. Data files from GOG works (SYNDICAT folder).

Put each data set in the repository root and select the one to bundle with `FS_ORIGINAL_DATA`:

```
data_floppy/    # Syndicate original release floppy version
data_plus/      # Syndicate Plus version
data_revolt/    # Syndicate: American Revolt DATADISK content
```

```
cmake -DFS_ORIGINAL_DATA=data_plus -B build
```

Supported data sets:
- Syndicate (`data_floppy`)
- Syndicate Plus (`data_plus`)

The Syndicate: American Revolt content is not supported yet.

### Convert data files to lower case
 ```bash
for f in *; do n=$(tr '[:upper:]' '[:lower:]' <<<"$f"); [ "$f" = "$n" ] || mv -- "$f" "$n"; done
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
* Read GOG data files from "~/Library/Application Support/Syndicate"
* Clean up freesynd.ini, freesynd.conf, macOS defaults config mess. Make it consistent across platforms.
* American Revolt support.
* Rename the project to make it distinct from FreeSynd, still a fork but goals are different.
* Optional bottom corners HUD layout.
* Fix build warnings. Use CLion MCP to fix static anlysis warnings.
