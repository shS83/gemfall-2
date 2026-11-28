# Gemfall 2

C++23 / SDL3 remake. Initial playable prototype v0.1.

## Arch Linux
```sh
sudo pacman -S --needed base-devel cmake sdl3 sdl3_ttf ttf-dejavu
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
ctest --test-dir build --output-on-failure
./build/gemfall2
```

Arrows and Space/Enter or mouse select gems. Adjacent diagonal swaps are supported. Invalid swaps animate back. F11 toggles fullscreen; Escape exits. A round lasts 30 seconds. Best score is persisted in the SDL preference directory. The game uses procedural faceted gems, additive glow, particles, combo multipliers, screen shake and scalable geometry. No Python or external image assets required. Set GEMFALL_FONT to a TTF path if needed.

This is an initial implementation, not a feature-complete port: named high-score table, original assets/audio, shader bloom, packaging and Windows testing remain future work.
