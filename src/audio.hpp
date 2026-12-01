#pragma once
#include <SDL3/SDL.h>
#include <SDL3_mixer/SDL_mixer.h>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <random>
#include <string>
#include <vector>

struct Audio {
    MIX_Mixer *mixer{};
    MIX_Track *music{}, *move{};
    std::vector<MIX_Audio *> playlist;
    int previous = -1;
    Uint64 retryAt = 0;
    std::array<MIX_Track *, 8> effects{};
    std::array<MIX_Audio *, 8> sounds{};
    std::mt19937 rng{std::random_device{}()};
    unsigned next = 0;
    bool initialized = false, audioSubsystem = false;
    MIX_Audio *load(const std::string &name, bool decode) {
        namespace fs = std::filesystem;
        std::vector<fs::path> roots;
        if (const char *p = std::getenv("GEMFALL_ASSET_DIR"))
            roots.emplace_back(p);
        roots.emplace_back(GEMFALL_SOURCE_DIR);
        roots.push_back(fs::current_path());
        if (const char *p = SDL_GetBasePath()) {
            roots.emplace_back(p);
            roots.emplace_back(std::filesystem::path(p) / "../share/gemfall2");
        }
        for (const auto &root : roots)
            for (const auto &dir :
                 {root, root / "assets", root / "assets" / "audio", root / "audio"}) {
                auto path = dir / name;
                if (!fs::is_regular_file(path))
                    continue;
                if (auto *a = MIX_LoadAudio(mixer, path.string().c_str(), decode))
                    return a;
                std::cerr << "Audio load failed: " << path << ": " << SDL_GetError() << '\n';
            }
        std::cerr << "Missing audio: " << name << '\n';
        return nullptr;
    }
    MIX_Track *track(const std::string &name, float gain, bool decode) {
        auto *a = load(name, decode);
        if (!a)
            return nullptr;
        auto *t = MIX_CreateTrack(mixer);
        if (t) {
            if (!MIX_SetTrackAudio(t, a)) {
                MIX_DestroyTrack(t);
                t = nullptr;
            } else
                MIX_SetTrackGain(t, gain);
        }
        MIX_DestroyAudio(a);
        return t;
    }
    void init() {
        if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
            std::cerr << SDL_GetError() << '\n';
            return;
        }
        audioSubsystem = true;
        if (!MIX_Init()) {
            std::cerr << SDL_GetError() << '\n';
            return;
        }
        initialized = true;
        mixer = MIX_CreateMixerDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
        if (!mixer) {
            std::cerr << SDL_GetError() << '\n';
            return;
        }
        music = MIX_CreateTrack(mixer);
        if (music) {
            MIX_SetTrackGain(music, .40f);
            for (const char *name :
                 {"leberch-ambient-music.mp3", "morgan-ambient-dreamscape.mp3",
                  "sub_clair-ambient-deep.mp3", "sub_clair-soft-ambient.mp3",
                  "sub_clair-space-ambient.mp3", "velariomusic-tech-ambient.mp3"})
                if (auto *a = load(name, false))
                    playlist.push_back(a);
        }
        move = track("diamond_move.mp3", .50f, true);
        for (int i = 0; i < 8; ++i) {
            sounds[i] = load("diamond_" + std::to_string(i + 1) + ".mp3", true);
            effects[i] = MIX_CreateTrack(mixer);
            if (effects[i])
                MIX_SetTrackGain(effects[i], .75f);
        }
        update();
    }
    void update() {
        if (!music || playlist.empty() || MIX_TrackPlaying(music) || SDL_GetTicks() < retryAt)
            return;
        // Exclude the last successful selection; a single available song repeats.
        int count = static_cast<int>(playlist.size());
        int choice = std::uniform_int_distribution<int>(
            0, count - 1 - (previous >= 0 && count > 1 ? 1 : 0))(rng);
        if (previous >= 0 && count > 1 && choice >= previous)
            ++choice;
        if (MIX_SetTrackAudio(music, playlist[choice]) && MIX_PlayTrack(music, 0)) {
            previous = choice;
            retryAt = SDL_GetTicks() + 250;
        } else {
            std::cerr << "Ambient playback failed: " << SDL_GetError() << '\n';
            retryAt = SDL_GetTicks() + 1000;
        }
    }
    void playMove() {
        if (move)
            MIX_PlayTrack(move, 0);
    }
    void playMatch() {
        if (!mixer)
            return;
        std::array<MIX_Audio *, 8> available{};
        int n = 0;
        for (auto *a : sounds)
            if (a)
                available[n++] = a;
        if (!n)
            return;
        auto *t = effects[next++ % effects.size()];
        if (t) {
            MIX_SetTrackAudio(t, available[std::uniform_int_distribution<int>(0, n - 1)(rng)]);
            MIX_PlayTrack(t, 0);
        }
    }
    void destroy() {
        if (mixer)
            MIX_DestroyMixer(mixer);
        for (auto *a : sounds)
            if (a)
                MIX_DestroyAudio(a);
        for (auto *a : playlist)
            MIX_DestroyAudio(a);
        if (initialized)
            MIX_Quit();
        if (audioSubsystem)
            SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
};
