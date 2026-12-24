# Configure
```bash
cmake -DCMAKE_BUILD_TYPE=Release -DCMAKE_MAKE_PROGRAM=ninja -G Ninja -B build
```

# Build
```bash
cmake --build build --target all -j 6
```

# Test
```bash
cmake -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DCMAKE_MAKE_PROGRAM=ninja -G Ninja -B build-tests
cmake --build build-tests -j 6
cd build-tests && ctest --output-on-failure
```
