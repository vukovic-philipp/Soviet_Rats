#include <spaghetti/audio.hpp>

#include <SDL3/SDL.h>
#include <vector>

namespace spaghetti::audio {
    namespace {
        constexpr int VOICES = 16;
        struct Sound {
            SDL_AudioSpec spec{};
            Uint8* data = nullptr;
            Uint32 size = 0;
            SDL_AudioStream* loop = nullptr;
        };
    }

    struct Impl {
        SDL_AudioDeviceID device = 0;
        SDL_AudioStream* voices[VOICES]{};
        int next = 0;
        std::vector<Sound> sounds;
    };

    bool audio_create(Audio* a) {
        if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) { SDL_Log("audio: %s", SDL_GetError()); return false; }
        const SDL_AudioDeviceID dev = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
        if (!dev) {
            SDL_Log("audio: %s", SDL_GetError());
            SDL_QuitSubSystem(SDL_INIT_AUDIO);
            return false;
        }
        a->impl = new Impl();
        a->impl->device = dev;
        return true;
    }

    void audio_destroy(Audio* a) {
        if (!a->impl) return;
        for (SDL_AudioStream* s : a->impl->voices) SDL_DestroyAudioStream(s);
        for (Sound& s : a->impl->sounds) {
            SDL_DestroyAudioStream(s.loop);
            SDL_free(s.data);
        }
        SDL_CloseAudioDevice(a->impl->device);
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        delete a->impl;
        a->impl = nullptr;
    }

    int audio_load(Audio* a, const char* path) {
        if (!a->impl) return -1;
        Sound s;
        if (!SDL_LoadWAV(path, &s.spec, &s.data, &s.size)) { SDL_Log("audio: %s: %s", path, SDL_GetError()); return -1; }
        a->impl->sounds.push_back(s);
        return int(a->impl->sounds.size()) - 1;
    }

    void audio_play(Audio* a, int sound, float volume, float pitch) {
        if (!a->impl || sound < 0 || sound >= int(a->impl->sounds.size())) return;
        const Sound& s = a->impl->sounds[size_t(sound)];
        SDL_AudioStream*& v = a->impl->voices[a->impl->next];
        a->impl->next = (a->impl->next + 1) % VOICES;
        SDL_DestroyAudioStream(v);   // steals the oldest voice
        v = SDL_CreateAudioStream(&s.spec, nullptr);
        if (!v) return;
        SDL_SetAudioStreamGain(v, volume);
        SDL_SetAudioStreamFrequencyRatio(v, pitch);
        SDL_BindAudioStream(a->impl->device, v);
        SDL_PutAudioStreamData(v, s.data, int(s.size));
        SDL_FlushAudioStream(v);
    }

    void audio_set_loop(Audio* a, int sound, bool on, float volume, float pitch) {
        if (!a->impl || sound < 0 || sound >= int(a->impl->sounds.size())) return;
        Sound& s = a->impl->sounds[size_t(sound)];
        if (!on) {
            SDL_DestroyAudioStream(s.loop);
            s.loop = nullptr;
            return;
        }
        if (!s.loop) {
            s.loop = SDL_CreateAudioStream(&s.spec, nullptr);
            if (!s.loop) return;
            SDL_BindAudioStream(a->impl->device, s.loop);
        }
        SDL_SetAudioStreamGain(s.loop, volume);
        SDL_SetAudioStreamFrequencyRatio(s.loop, SDL_clamp(pitch, 0.1f, 4.0f));
        while (SDL_GetAudioStreamQueued(s.loop) < int(s.size))
            if (!SDL_PutAudioStreamData(s.loop, s.data, int(s.size))) break;
    }
}
