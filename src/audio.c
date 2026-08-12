#include "nebulacore.h"

enum {
    AUDIO_MIX_CHANNELS = 2,
    AUDIO_CALLBACK_FRAMES = 1024
};

static const AudioClip *music_clip_for_track(const GameState *state, MusicTrackId track) {
    int index = (int) track;

    if (index <= 0 || index >= MUSIC_TRACK_COUNT) {
        return NULL;
    }
    return &state->resources.music[index];
}

static void mix_voice_into_buffer(float *mix_buffer, int frame_count, AudioVoice *voice) {
    if (!voice->active || voice->clip == NULL || voice->clip->samples == NULL || voice->clip->frame_count <= 0) {
        voice->active = false;
        return;
    }

    for (int i = 0; i < frame_count; ++i) {
        int clip_index;

        if (voice->frame_position >= voice->clip->frame_count) {
            if (voice->loop) {
                voice->frame_position = 0;
            } else {
                voice->active = false;
                break;
            }
        }

        clip_index = voice->frame_position * AUDIO_MIX_CHANNELS;
        mix_buffer[i * AUDIO_MIX_CHANNELS] += voice->clip->samples[clip_index] * voice->gain;
        mix_buffer[(i * AUDIO_MIX_CHANNELS) + 1] += voice->clip->samples[clip_index + 1] * voice->gain;
        voice->frame_position += 1;
    }
}

static void SDLCALL audio_stream_callback(void *userdata, SDL_AudioStream *stream, int additional_amount, int total_amount) {
    GameState *state = (GameState *) userdata;
    AudioState *audio = &state->audio;
    const int bytes_per_frame = SDL_AUDIO_FRAMESIZE(audio->mix_spec);
    float mix_buffer[AUDIO_CALLBACK_FRAMES * AUDIO_MIX_CHANNELS];
    int remaining = additional_amount;

    (void) total_amount;

    while (remaining > 0) {
        int frame_count = remaining / bytes_per_frame;
        int byte_count;

        if (frame_count <= 0) {
            break;
        }
        if (frame_count > AUDIO_CALLBACK_FRAMES) {
            frame_count = AUDIO_CALLBACK_FRAMES;
        }

        memset(mix_buffer, 0, (size_t) frame_count * sizeof(float) * AUDIO_MIX_CHANNELS);

        SDL_LockMutex(audio->mutex);
        mix_voice_into_buffer(mix_buffer, frame_count, &audio->music_voice);
        for (int i = 0; i < MAX_AUDIO_VOICES; ++i) {
            mix_voice_into_buffer(mix_buffer, frame_count, &audio->sfx_voices[i]);
        }
        SDL_UnlockMutex(audio->mutex);

        for (int i = 0; i < frame_count * AUDIO_MIX_CHANNELS; ++i) {
            mix_buffer[i] = clampf(mix_buffer[i], -0.98f, 0.98f);
        }

        byte_count = frame_count * bytes_per_frame;
        if (!SDL_PutAudioStreamData(stream, mix_buffer, byte_count)) {
            break;
        }
        remaining -= byte_count;
    }
}

static AudioVoice *pick_sfx_voice(AudioState *audio) {
    AudioVoice *fallback = &audio->sfx_voices[0];
    float best_progress = -1.0f;

    for (int i = 0; i < MAX_AUDIO_VOICES; ++i) {
        AudioVoice *voice = &audio->sfx_voices[i];

        if (!voice->active) {
            return voice;
        }
        if (voice->clip != NULL && voice->clip->frame_count > 0) {
            float progress = (float) voice->frame_position / (float) voice->clip->frame_count;

            if (progress > best_progress) {
                best_progress = progress;
                fallback = voice;
            }
        }
    }

    return fallback;
}

static MusicTrackId music_for_sector(int sector) {
    switch (sector) {
        case 1: return MUSIC_SECTOR_1;
        case 2: return MUSIC_SECTOR_2;
        case 3: return MUSIC_SECTOR_3;
        case 4: return MUSIC_SECTOR_4;
        case 5: return MUSIC_SECTOR_5;
        default: return MUSIC_MENU;
    }
}

bool init_audio(GameState *state) {
    AudioState *audio = &state->audio;

    audio->mix_spec.format = SDL_AUDIO_F32;
    audio->mix_spec.channels = AUDIO_MIX_CHANNELS;
    audio->mix_spec.freq = 44100;
    audio->music_gain = 0.48f;
    audio->sfx_gain = 0.90f;
    audio->current_music = MUSIC_NONE;
    audio->enemy_shot_cooldown = 0.0f;

    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        fprintf(stderr, "Audio disabled: %s\n", SDL_GetError());
        return true;
    }
    audio->subsystem_ready = true;

    audio->mutex = SDL_CreateMutex();
    if (audio->mutex == NULL) {
        fprintf(stderr, "Audio disabled: failed to create mutex: %s\n", SDL_GetError());
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        audio->subsystem_ready = false;
        return true;
    }

    audio->stream = SDL_OpenAudioDeviceStream(
        SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,
        &audio->mix_spec,
        audio_stream_callback,
        state
    );
    if (audio->stream == NULL) {
        fprintf(stderr, "Audio disabled: failed to open playback stream: %s\n", SDL_GetError());
        SDL_DestroyMutex(audio->mutex);
        audio->mutex = NULL;
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        audio->subsystem_ready = false;
        return true;
    }

    if (!SDL_ResumeAudioStreamDevice(audio->stream)) {
        fprintf(stderr, "Audio disabled: failed to resume playback stream: %s\n", SDL_GetError());
        SDL_DestroyAudioStream(audio->stream);
        audio->stream = NULL;
        SDL_DestroyMutex(audio->mutex);
        audio->mutex = NULL;
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        audio->subsystem_ready = false;
        return true;
    }

    audio->enabled = true;
    return true;
}

void shutdown_audio(GameState *state) {
    AudioState *audio = &state->audio;

    audio->enabled = false;

    if (audio->stream != NULL) {
        SDL_DestroyAudioStream(audio->stream);
        audio->stream = NULL;
    }
    if (audio->mutex != NULL) {
        SDL_DestroyMutex(audio->mutex);
        audio->mutex = NULL;
    }
    if (audio->subsystem_ready) {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        audio->subsystem_ready = false;
    }

    memset(&audio->music_voice, 0, sizeof(audio->music_voice));
    memset(audio->sfx_voices, 0, sizeof(audio->sfx_voices));
    audio->current_music = MUSIC_NONE;
}

void play_sound_effect(GameState *state, SoundEffectId id, float gain) {
    AudioState *audio = &state->audio;
    AudioVoice *voice;
    int index = (int) id;

    if (!audio->enabled || audio->mutex == NULL || index < 0 || index >= SOUND_EFFECT_COUNT || gain <= 0.0f) {
        return;
    }
    if (state->resources.sfx[index].samples == NULL || state->resources.sfx[index].frame_count <= 0) {
        return;
    }

    SDL_LockMutex(audio->mutex);
    voice = pick_sfx_voice(audio);
    voice->clip = &state->resources.sfx[index];
    voice->frame_position = 0;
    voice->gain = gain * audio->sfx_gain;
    voice->loop = false;
    voice->active = true;
    SDL_UnlockMutex(audio->mutex);
}

void set_music_track(GameState *state, MusicTrackId track) {
    AudioState *audio = &state->audio;
    const AudioClip *clip = music_clip_for_track(state, track);

    if (audio->current_music == track && (track == MUSIC_NONE || audio->music_voice.active)) {
        return;
    }

    audio->current_music = track;
    if (!audio->enabled || audio->mutex == NULL) {
        return;
    }

    SDL_LockMutex(audio->mutex);
    memset(&audio->music_voice, 0, sizeof(audio->music_voice));
    if (clip != NULL && clip->samples != NULL && clip->frame_count > 0) {
        audio->music_voice.clip = clip;
        audio->music_voice.gain = audio->music_gain;
        audio->music_voice.loop = true;
        audio->music_voice.active = true;
    }
    SDL_UnlockMutex(audio->mutex);
}

void sync_music(GameState *state) {
    MusicTrackId track = MUSIC_MENU;

    if (GameState_get_status(state) == STATUS_VICTORY) {
        track = MUSIC_VICTORY;
    } else if (GameState_get_status(state) == STATUS_MENU) {
        track = MUSIC_MENU;
    } else if (state->current_stage != NULL) {
        switch (state->current_stage->type) {
            case STAGE_WAVE:
            case STAGE_CHALLENGE:
                track = music_for_sector(state->current_stage->sector);
                break;
            case STAGE_BOSS:
                track = MUSIC_BOSS;
                break;
            case STAGE_FINAL_BOSS:
                track = MUSIC_FINAL;
                break;
            default:
                track = MUSIC_MENU;
                break;
        }
    }

    set_music_track(state, track);
}
