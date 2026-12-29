#pragma once
#include <cstdint>

// Fire-and-forget sound playback on top of SDL audio streams. Every call is safe if audio failed to start.
namespace spaghetti::audio {
    struct Impl;
    struct Audio {
        Impl* impl = nullptr;
    };

    bool audio_create(Audio* a);
    void audio_destroy(Audio* a);
    int  audio_load(Audio* a, const char* wav_path);   // returns a sound id, -1 on failure
    void audio_play(Audio* a, int sound, float volume = 1.0f, float pitch = 1.0f);
    // Keeps `sound` running while on, silent otherwise. Call every frame.
    // pitch 2 = twice as fast and an octave up.
    void audio_set_loop(Audio* a, int sound, bool on, float volume = 1.0f, float pitch = 1.0f);
}
