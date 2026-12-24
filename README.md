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

All credits to the original FreeSynd authors and Bullfrog.

## Data files
Only files from the original DOS floppy version works currently.

### Convert data files to lower case
rename.pl -f 'y/A-Z/a-z/' *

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
* Tracy
* libADLMIDI

```bash
cmake -DCMAKE_BUILD_TYPE=Release -DCMAKE_MAKE_PROGRAM=ninja -G Ninja -B build
cmake --build build --target all -j 6
```

### Start with lots of cash and all weapons and mods unlocked
./FreeSynd -m 18 -c "STACKED"
