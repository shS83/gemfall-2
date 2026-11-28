# Gemfall 2

C++23 / SDL3 remake. Initial playable prototype v0.1.

## Arch Linux
```sh
sudo pacman -S --needed base-devel cmake sdl3 sdl3_ttf sdl3_image ttf-dejavu
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
ctest --test-dir build --output-on-failure
./build/gemfall2
```

Arrows and Space/Enter or mouse select gems. Adjacent diagonal swaps are supported. Invalid swaps animate back. F11 toggles fullscreen; Escape exits. Each level lasts 60 seconds. Targets are 20, 30, 40 and so on. Reaching the target advances the level after the current cascade; total score carries over, level progress resets, and the same board remains. Best score is persisted in the SDL preference directory. The game uses procedural faceted gems, additive glow, particles, combo multipliers, screen shake and scalable geometry. No Python required. Optional artwork: place pelitausta_2.png and gemfall2_logo.png in the project root or assets/ directory. The board artwork is drawn behind the 8x8 grid, and the finished sequel logo is drawn as-is. Missing images use procedural fallback artwork. Set GEMFALL_FONT to a TTF path if needed.

This is an initial implementation, not a feature-complete port: original assets/audio, shader bloom, packaging and Windows testing remain future work.

Hall of Fame: qualifying positive scores prompt for a name; Enter saves it, then Space/Enter starts a new round. Top ten scores are stored in highscores.txt in the SDL preference directory. Set GEMFALL_ASSET_DIR to the directory containing both PNGs if artwork lookup fails.

Fluid Fire: adapted the CPU pressure-projection, vorticity, bilinear advection and combustion solver from shS83/Smoke/fire_smoke_cpp v1.2. A circular one-shot heat/fuel pulse replaces continuous emission; the shared 192x144 field is composited via an SDL3 streaming RGBA texture. The original OpenGL shader is not used; its palette and density lighting are adapted to CPU compositing. No additional libraries required.

Fluid Fire tuning v0.1.6: finite fuel pulse strengthened; combustion slowed and heat/smoke decay defined in seconds. Increased smoke visibility and softened final fade. No continuous emission.

Crystal Mesh v0.1.7: round brilliant-style 3D geometry with crown, table, girdle and pavilion, animated orientation, perspective projection, face normals, specular lights and an analytic environment reflection. CPU transforms and SDL3 GPU triangle rasterization, no Python/ModernGL dependency. This is not a custom OpenGL shader or a live scene reflection. Fragment angular speed increased 20% without changing travel speed or fluid effects.

Crystal Forms v0.1.8: sixteen randomized low-poly models (6–10 girdle sides), per-gem shape and animated orientation preserved during swaps and falls. The projected convex silhouette is supersampled into the fluid grid on destruction. Existing fluid decay and fragment speeds are unchanged.
