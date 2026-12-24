# Configure
```bash
cmake -DCMAKE_BUILD_TYPE=Release -DCMAKE_MAKE_PROGRAM=ninja -G Ninja -B build
```

Original game data sets live in `data_floppy`, `data_plus` and `data_revolt`
in the repository root (all gitignored). Pick the one to bundle at configure
time:
```bash
cmake -DFS_ORIGINAL_DATA=data_plus -B build
```

# Build
```bash
cmake --build build --target all -j 6
```

# Tests
```bash
cmake -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DCMAKE_MAKE_PROGRAM=ninja -G Ninja -B build-tests
cmake --build build-tests -j 6
cd build-tests && ctest --output-on-failure
```

# Editor
The editor is only built in Debug builds:
```bash
cmake -DCMAKE_BUILD_TYPE=Debug -DCMAKE_MAKE_PROGRAM=ninja -G Ninja -B build-debug
cmake --build build-debug --target fs-editor -j 6
```

The editor needs the game data:
```bash
# run from the repo root; $PWD expands to an absolute path
defaults write fs-editor freesynd_data_dir "$PWD/build/game/FreeSynd.app/Contents/Resources"
defaults write fs-editor data_dir      "$PWD/build/game/FreeSynd.app/Contents/Resources/data"
```

Run it:
```bash
./build-debug/editor/fs-editor
```
