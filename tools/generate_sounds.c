/*
 * generate_sounds - produces procedural WAV music and SFX for NebulaCore.
 *
 * Output layout:
 *   assets/audio/music/...
 *   assets/audio/sfx/...
 *
 * The generator is deterministic and self-contained; it only depends on the
 * C standard library plus libm.
 */

#include <errno.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define SAMPLE_RATE 44100
#define PATH_CAPACITY 512
#define SCALE_SIZE 7
#define REST_STEP (-128)

typedef enum OscType {
    OSC_SINE,
    OSC_TRIANGLE,
    OSC_SAW,
    OSC_SQUARE
} OscType;

typedef enum InstrumentType {
    INST_PAD,
    INST_BASS,
    INST_PLUCK,
    INST_LEAD
} InstrumentType;

typedef struct Rng {
    uint32_t state;
} Rng;

typedef struct AudioBuffer {
    int frame_count;
    float *samples;
} AudioBuffer;

typedef struct MusicSpec {
    const char *filename;
    float bpm;
    int bars;
    int root_note;
    const int *scale;
    int progression[4];
    int progression_len;
    int arp_pattern[8];
    int lead_pattern[16];
    int lead_len;
    float pad_amp;
    float bass_amp;
    float arp_amp;
    float lead_amp;
    float drum_amp;
    bool dense_hat;
} MusicSpec;

static const int SCALE_NAT_MINOR[SCALE_SIZE] = { 0, 2, 3, 5, 7, 8, 10 };
static const int SCALE_DORIAN[SCALE_SIZE] = { 0, 2, 3, 5, 7, 9, 10 };
static const int SCALE_PHRYGIAN[SCALE_SIZE] = { 0, 1, 3, 5, 7, 8, 10 };
static const int SCALE_LYDIAN[SCALE_SIZE] = { 0, 2, 4, 6, 7, 9, 11 };
static const int SCALE_HARMONIC_MINOR[SCALE_SIZE] = { 0, 2, 3, 5, 7, 8, 11 };

static float clampf(float value, float lo, float hi) {
    if (value < lo) {
        return lo;
    }
    if (value > hi) {
        return hi;
    }
    return value;
}

static float lerpf(float a, float b, float t) {
    return a + ((b - a) * t);
}

static float smoothstep(float t) {
    t = clampf(t, 0.0f, 1.0f);
    return t * t * (3.0f - (2.0f * t));
}

static void rng_seed(Rng *rng, uint32_t seed) {
    rng->state = seed ? seed : 0xA341316Cu;
}

static uint32_t rng_next(Rng *rng) {
    uint32_t x = rng->state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng->state = x;
    return x;
}

static float rng_signed(Rng *rng) {
    return ((float) (rng_next(rng) & 0x00FFFFFFu) / 8388607.5f) - 1.0f;
}

static uint32_t hash_string(const char *text) {
    uint32_t hash = 2166136261u;

    while (*text != '\0') {
        hash ^= (uint8_t) *text++;
        hash *= 16777619u;
    }
    return hash;
}

static bool buffer_init(AudioBuffer *buffer, float duration_seconds) {
    int frame_count = (int) lroundf(duration_seconds * (float) SAMPLE_RATE);

    if (frame_count < 1) {
        frame_count = 1;
    }

    buffer->samples = (float *) calloc((size_t) frame_count, sizeof(float));
    if (buffer->samples == NULL) {
        fprintf(stderr, "out of memory allocating %d audio frames\n", frame_count);
        buffer->frame_count = 0;
        return false;
    }

    buffer->frame_count = frame_count;
    return true;
}

static void buffer_free(AudioBuffer *buffer) {
    free(buffer->samples);
    buffer->samples = NULL;
    buffer->frame_count = 0;
}

static float midi_to_frequency(int midi_note) {
    return 440.0f * powf(2.0f, ((float) midi_note - 69.0f) / 12.0f);
}

static int scale_note(int root_midi, const int *scale, int degree, int octave_bias) {
    int octave = degree / SCALE_SIZE;
    int index = degree % SCALE_SIZE;

    if (index < 0) {
        index += SCALE_SIZE;
        octave -= 1;
    }

    return root_midi + scale[index] + (12 * (octave + octave_bias));
}

static float osc_sample(OscType type, float phase) {
    float cycle = phase - floorf(phase);

    switch (type) {
        case OSC_SINE:
            return sinf(2.0f * (float) M_PI * cycle);
        case OSC_TRIANGLE:
            return 1.0f - (4.0f * fabsf(cycle - 0.5f));
        case OSC_SAW:
            return (2.0f * cycle) - 1.0f;
        case OSC_SQUARE:
            return cycle < 0.5f ? 1.0f : -1.0f;
        default:
            return 0.0f;
    }
}

static float edge_env(float progress, float attack_portion, float release_portion) {
    float env = 1.0f;

    if (attack_portion > 0.0f && progress < attack_portion) {
        env *= smoothstep(progress / attack_portion);
    }
    if (release_portion > 0.0f && progress > (1.0f - release_portion)) {
        env *= smoothstep((1.0f - progress) / release_portion);
    }
    return clampf(env, 0.0f, 1.0f);
}

static void add_sample(AudioBuffer *buffer, int frame_index, float sample) {
    if (frame_index >= 0 && frame_index < buffer->frame_count) {
        buffer->samples[frame_index] += sample;
    }
}

static void add_note(AudioBuffer *buffer,
                     InstrumentType instrument,
                     float start_seconds,
                     float duration_seconds,
                     float frequency,
                     float amplitude) {
    int start = (int) lroundf(start_seconds * (float) SAMPLE_RATE);
    int frame_count = (int) lroundf(duration_seconds * (float) SAMPLE_RATE);
    float phase_a = 0.0f;
    float phase_b = 0.0f;
    float phase_c = 0.0f;

    if (frame_count <= 0) {
        return;
    }

    for (int i = 0; i < frame_count; ++i) {
        float t = (float) i / (float) SAMPLE_RATE;
        float progress = (float) i / (float) frame_count;
        float env = 0.0f;
        float sample = 0.0f;
        float freq_a = frequency;
        float freq_b = frequency * 1.0035f;
        float freq_c = frequency * 0.5f;

        switch (instrument) {
            case INST_PAD:
                env = edge_env(progress, 0.10f, 0.18f) * (0.88f + (0.12f * cosf(progress * (float) M_PI)));
                sample =
                    (0.42f * osc_sample(OSC_SAW, phase_a)) +
                    (0.30f * osc_sample(OSC_SAW, phase_b)) +
                    (0.26f * osc_sample(OSC_SINE, phase_c));
                break;
            case INST_BASS:
                freq_a *= 1.0f + (0.12f * expf(-t * 12.0f));
                freq_b = freq_a * 1.997f;
                freq_c = frequency * 0.5f;
                env = edge_env(progress, 0.02f, 0.16f) * expf(-progress * 1.8f);
                sample =
                    (0.55f * osc_sample(OSC_TRIANGLE, phase_a)) +
                    (0.28f * osc_sample(OSC_SQUARE, phase_b)) +
                    (0.17f * osc_sample(OSC_SINE, phase_c));
                break;
            case INST_PLUCK:
                freq_b = frequency * 2.0f;
                env = edge_env(progress, 0.01f, 0.28f) * expf(-progress * 4.8f);
                sample =
                    (0.48f * osc_sample(OSC_SAW, phase_a)) +
                    (0.30f * osc_sample(OSC_SINE, phase_b)) +
                    (0.22f * osc_sample(OSC_TRIANGLE, phase_c));
                break;
            case INST_LEAD:
                freq_a *= 1.0f + (0.0035f * sinf(t * 5.2f * 2.0f * (float) M_PI));
                freq_b = freq_a * 0.501f;
                env = edge_env(progress, 0.03f, 0.22f) * expf(-progress * 1.2f);
                sample =
                    (0.44f * osc_sample(OSC_SQUARE, phase_a)) +
                    (0.34f * osc_sample(OSC_SINE, phase_b)) +
                    (0.22f * osc_sample(OSC_TRIANGLE, phase_c));
                break;
            default:
                break;
        }

        phase_a += freq_a / (float) SAMPLE_RATE;
        phase_b += freq_b / (float) SAMPLE_RATE;
        phase_c += freq_c / (float) SAMPLE_RATE;
        add_sample(buffer, start + i, sample * env * amplitude);
    }
}

static void add_sweep_tone(AudioBuffer *buffer,
                           float start_seconds,
                           float duration_seconds,
                           float start_frequency,
                           float end_frequency,
                           float amplitude,
                           OscType type,
                           float decay_rate) {
    int start = (int) lroundf(start_seconds * (float) SAMPLE_RATE);
    int frame_count = (int) lroundf(duration_seconds * (float) SAMPLE_RATE);
    float phase = 0.0f;

    if (frame_count <= 0) {
        return;
    }

    for (int i = 0; i < frame_count; ++i) {
        float progress = (float) i / (float) frame_count;
        float freq = lerpf(start_frequency, end_frequency, progress);
        float env = edge_env(progress, 0.02f, 0.24f) * expf(-progress * decay_rate);
        float sample = osc_sample(type, phase);

        phase += freq / (float) SAMPLE_RATE;
        add_sample(buffer, start + i, sample * env * amplitude);
    }
}

static void add_noise_burst(AudioBuffer *buffer,
                            float start_seconds,
                            float duration_seconds,
                            float amplitude,
                            float decay_rate,
                            uint32_t seed) {
    int start = (int) lroundf(start_seconds * (float) SAMPLE_RATE);
    int frame_count = (int) lroundf(duration_seconds * (float) SAMPLE_RATE);
    float prev_white = 0.0f;
    float prev_bright = 0.0f;
    Rng rng;

    if (frame_count <= 0) {
        return;
    }

    rng_seed(&rng, seed);

    for (int i = 0; i < frame_count; ++i) {
        float progress = (float) i / (float) frame_count;
        float white = rng_signed(&rng);
        float bright = white - (0.78f * prev_white);
        float shaped = (0.72f * bright) + (0.28f * prev_bright);
        float env = edge_env(progress, 0.01f, 0.18f) * expf(-progress * decay_rate);

        prev_white = white;
        prev_bright = shaped;
        add_sample(buffer, start + i, shaped * env * amplitude);
    }
}

static void add_kick(AudioBuffer *buffer, float start_seconds, float amplitude) {
    int start = (int) lroundf(start_seconds * (float) SAMPLE_RATE);
    int frame_count = (int) lroundf(0.30f * (float) SAMPLE_RATE);
    float phase_main = 0.0f;
    float phase_click = 0.0f;

    for (int i = 0; i < frame_count; ++i) {
        float progress = (float) i / (float) frame_count;
        float t = (float) i / (float) SAMPLE_RATE;
        float freq = lerpf(158.0f, 44.0f, smoothstep(progress));
        float env = edge_env(progress, 0.001f, 0.20f) * expf(-t * 8.0f);
        float sample =
            (0.82f * osc_sample(OSC_SINE, phase_main)) +
            (0.18f * osc_sample(OSC_SQUARE, phase_click));

        phase_main += freq / (float) SAMPLE_RATE;
        phase_click += (freq * 3.8f) / (float) SAMPLE_RATE;
        add_sample(buffer, start + i, sample * env * amplitude);
    }
}

static void add_snare(AudioBuffer *buffer, float start_seconds, float amplitude, uint32_t seed) {
    int start = (int) lroundf(start_seconds * (float) SAMPLE_RATE);
    int frame_count = (int) lroundf(0.20f * (float) SAMPLE_RATE);
    float phase = 0.0f;
    float prev_white = 0.0f;
    Rng rng;

    rng_seed(&rng, seed);

    for (int i = 0; i < frame_count; ++i) {
        float progress = (float) i / (float) frame_count;
        float white = rng_signed(&rng);
        float bright = white - (0.72f * prev_white);
        float body = osc_sample(OSC_TRIANGLE, phase);
        float freq = lerpf(260.0f, 140.0f, progress);
        float env = edge_env(progress, 0.002f, 0.22f) * expf(-progress * 5.0f);
        float sample = (0.68f * bright) + (0.32f * body);

        prev_white = white;
        phase += freq / (float) SAMPLE_RATE;
        add_sample(buffer, start + i, sample * env * amplitude);
    }
}

static void add_hat(AudioBuffer *buffer, float start_seconds, float amplitude, bool open, uint32_t seed) {
    int start = (int) lroundf(start_seconds * (float) SAMPLE_RATE);
    int frame_count = (int) lroundf((open ? 0.12f : 0.05f) * (float) SAMPLE_RATE);
    float prev_white = 0.0f;
    float prev_bright = 0.0f;
    Rng rng;

    rng_seed(&rng, seed);

    for (int i = 0; i < frame_count; ++i) {
        float progress = (float) i / (float) frame_count;
        float white = rng_signed(&rng);
        float bright = white - (0.86f * prev_white);
        float metallic = (bright * 0.72f) - (prev_bright * 0.24f);
        float env = edge_env(progress, 0.002f, 0.18f) * expf(-progress * (open ? 3.4f : 8.8f));

        prev_white = white;
        prev_bright = bright;
        add_sample(buffer, start + i, metallic * env * amplitude);
    }
}

static void apply_master_finish(AudioBuffer *buffer, float drive, float target_peak) {
    float peak = 0.0f;

    for (int i = 0; i < buffer->frame_count; ++i) {
        buffer->samples[i] = tanhf(buffer->samples[i] * drive);
        if (fabsf(buffer->samples[i]) > peak) {
            peak = fabsf(buffer->samples[i]);
        }
    }

    if (peak > 0.0001f) {
        float scale = target_peak / peak;

        for (int i = 0; i < buffer->frame_count; ++i) {
            buffer->samples[i] *= scale;
        }
    }

    {
        int fade_in = (int) lroundf(0.008f * (float) SAMPLE_RATE);
        int fade_out = (int) lroundf(0.030f * (float) SAMPLE_RATE);

        for (int i = 0; i < buffer->frame_count; ++i) {
            float gain = 1.0f;

            if (fade_in > 0 && i < fade_in) {
                gain *= (float) i / (float) fade_in;
            }
            if (fade_out > 0 && i > buffer->frame_count - fade_out) {
                gain *= (float) (buffer->frame_count - i) / (float) fade_out;
            }
            buffer->samples[i] *= clampf(gain, 0.0f, 1.0f);
        }
    }
}

static bool write_le16(FILE *file, uint16_t value) {
    unsigned char bytes[2];

    bytes[0] = (unsigned char) (value & 0xFFu);
    bytes[1] = (unsigned char) ((value >> 8) & 0xFFu);
    return fwrite(bytes, sizeof(bytes), 1, file) == 1;
}

static bool write_le32(FILE *file, uint32_t value) {
    unsigned char bytes[4];

    bytes[0] = (unsigned char) (value & 0xFFu);
    bytes[1] = (unsigned char) ((value >> 8) & 0xFFu);
    bytes[2] = (unsigned char) ((value >> 16) & 0xFFu);
    bytes[3] = (unsigned char) ((value >> 24) & 0xFFu);
    return fwrite(bytes, sizeof(bytes), 1, file) == 1;
}

static bool ensure_directory(const char *path) {
    char scratch[PATH_CAPACITY];
    size_t len = strlen(path);

    if (len == 0 || len >= sizeof(scratch)) {
        return false;
    }

    memcpy(scratch, path, len + 1);

    for (size_t i = 1; i < len; ++i) {
        if (scratch[i] == '/') {
            scratch[i] = '\0';
            if (mkdir(scratch, 0777) != 0 && errno != EEXIST) {
                fprintf(stderr, "mkdir %s failed: %s\n", scratch, strerror(errno));
                return false;
            }
            scratch[i] = '/';
        }
    }

    if (mkdir(scratch, 0777) != 0 && errno != EEXIST) {
        fprintf(stderr, "mkdir %s failed: %s\n", scratch, strerror(errno));
        return false;
    }

    return true;
}

static bool make_parent_directory(const char *path) {
    char scratch[PATH_CAPACITY];
    char *slash;

    if (snprintf(scratch, sizeof(scratch), "%s", path) >= (int) sizeof(scratch)) {
        return false;
    }

    slash = strrchr(scratch, '/');
    if (slash == NULL) {
        return true;
    }

    *slash = '\0';
    return ensure_directory(scratch);
}

static bool join_path(char *out, size_t out_size, const char *root, const char *relative) {
    int count = snprintf(out, out_size, "%s/%s", root, relative);
    return count > 0 && (size_t) count < out_size;
}

static bool write_wav_file(const char *path, const AudioBuffer *buffer) {
    FILE *file = fopen(path, "wb");
    uint32_t data_size = (uint32_t) buffer->frame_count * sizeof(int16_t);
    uint32_t riff_size = 36u + data_size;

    if (file == NULL) {
        fprintf(stderr, "could not open %s for writing: %s\n", path, strerror(errno));
        return false;
    }

    if (fwrite("RIFF", 4, 1, file) != 1 ||
        !write_le32(file, riff_size) ||
        fwrite("WAVE", 4, 1, file) != 1 ||
        fwrite("fmt ", 4, 1, file) != 1 ||
        !write_le32(file, 16u) ||
        !write_le16(file, 1u) ||
        !write_le16(file, 1u) ||
        !write_le32(file, SAMPLE_RATE) ||
        !write_le32(file, (uint32_t) (SAMPLE_RATE * sizeof(int16_t))) ||
        !write_le16(file, sizeof(int16_t)) ||
        !write_le16(file, 16u) ||
        fwrite("data", 4, 1, file) != 1 ||
        !write_le32(file, data_size)) {
        fclose(file);
        fprintf(stderr, "failed while writing WAV header for %s\n", path);
        return false;
    }

    for (int i = 0; i < buffer->frame_count; ++i) {
        int sample_i = (int) lroundf(clampf(buffer->samples[i], -1.0f, 1.0f) * 32767.0f);

        if (!write_le16(file, (uint16_t) (int16_t) sample_i)) {
            fclose(file);
            fprintf(stderr, "failed while writing sample data to %s\n", path);
            return false;
        }
    }

    fclose(file);
    return true;
}

static bool render_sound(const char *out_root,
                         const char *relative_path,
                         float duration_seconds,
                         void (*render_fn)(AudioBuffer *buffer, uint32_t seed)) {
    AudioBuffer buffer;
    char full_path[PATH_CAPACITY];
    uint32_t seed = hash_string(relative_path);
    bool ok;

    if (!join_path(full_path, sizeof(full_path), out_root, relative_path)) {
        fprintf(stderr, "path too long for %s\n", relative_path);
        return false;
    }
    if (!make_parent_directory(full_path)) {
        return false;
    }
    if (!buffer_init(&buffer, duration_seconds)) {
        return false;
    }

    render_fn(&buffer, seed);
    ok = write_wav_file(full_path, &buffer);
    if (ok) {
        printf("generated %s\n", full_path);
    }
    buffer_free(&buffer);
    return ok;
}

static void render_player_shot(AudioBuffer *buffer, uint32_t seed) {
    add_sweep_tone(buffer, 0.00f, 0.12f, 1420.0f, 760.0f, 0.54f, OSC_SAW, 4.6f);
    add_sweep_tone(buffer, 0.00f, 0.08f, 1880.0f, 980.0f, 0.24f, OSC_SINE, 6.0f);
    add_noise_burst(buffer, 0.00f, 0.04f, 0.10f, 12.0f, seed ^ 0x13579BDFu);
    apply_master_finish(buffer, 1.18f, 0.90f);
}

static void render_enemy_shot(AudioBuffer *buffer, uint32_t seed) {
    add_sweep_tone(buffer, 0.00f, 0.18f, 780.0f, 320.0f, 0.48f, OSC_TRIANGLE, 3.8f);
    add_sweep_tone(buffer, 0.01f, 0.12f, 540.0f, 220.0f, 0.20f, OSC_SQUARE, 4.2f);
    add_noise_burst(buffer, 0.00f, 0.05f, 0.08f, 10.0f, seed ^ 0x02468ACEu);
    apply_master_finish(buffer, 1.12f, 0.90f);
}

static void render_enemy_hit(AudioBuffer *buffer, uint32_t seed) {
    add_noise_burst(buffer, 0.00f, 0.08f, 0.34f, 7.0f, seed ^ 0x31415926u);
    add_sweep_tone(buffer, 0.00f, 0.09f, 860.0f, 220.0f, 0.20f, OSC_SINE, 7.2f);
    apply_master_finish(buffer, 1.25f, 0.92f);
}

static void render_enemy_explode(AudioBuffer *buffer, uint32_t seed) {
    add_kick(buffer, 0.00f, 0.62f);
    add_noise_burst(buffer, 0.00f, 0.48f, 0.44f, 2.6f, seed ^ 0xA5A5A5A5u);
    add_sweep_tone(buffer, 0.04f, 0.30f, 220.0f, 68.0f, 0.24f, OSC_SAW, 2.8f);
    apply_master_finish(buffer, 1.34f, 0.94f);
}

static void render_player_damage(AudioBuffer *buffer, uint32_t seed) {
    add_sweep_tone(buffer, 0.00f, 0.28f, 420.0f, 116.0f, 0.30f, OSC_SQUARE, 2.8f);
    add_noise_burst(buffer, 0.00f, 0.22f, 0.18f, 4.4f, seed ^ 0xDEADC0DEu);
    add_sweep_tone(buffer, 0.02f, 0.24f, 260.0f, 92.0f, 0.18f, OSC_TRIANGLE, 3.2f);
    apply_master_finish(buffer, 1.28f, 0.93f);
}

static void render_player_dodge(AudioBuffer *buffer, uint32_t seed) {
    (void) seed;
    add_sweep_tone(buffer, 0.00f, 0.16f, 540.0f, 1240.0f, 0.34f, OSC_SAW, 4.0f);
    add_sweep_tone(buffer, 0.00f, 0.14f, 840.0f, 1640.0f, 0.18f, OSC_SINE, 5.0f);
    apply_master_finish(buffer, 1.16f, 0.90f);
}

static void render_core_burst(AudioBuffer *buffer, uint32_t seed) {
    add_note(buffer, INST_PLUCK, 0.00f, 0.20f, midi_to_frequency(72), 0.22f);
    add_note(buffer, INST_PLUCK, 0.06f, 0.20f, midi_to_frequency(76), 0.24f);
    add_note(buffer, INST_PLUCK, 0.12f, 0.24f, midi_to_frequency(79), 0.26f);
    add_note(buffer, INST_LEAD, 0.18f, 0.34f, midi_to_frequency(84), 0.20f);
    add_kick(buffer, 0.18f, 0.52f);
    add_noise_burst(buffer, 0.18f, 0.60f, 0.36f, 2.8f, seed ^ 0xC001D00Du);
    add_sweep_tone(buffer, 0.18f, 0.55f, 360.0f, 78.0f, 0.24f, OSC_SAW, 2.0f);
    apply_master_finish(buffer, 1.38f, 0.94f);
}

static void render_graze(AudioBuffer *buffer, uint32_t seed) {
    (void) seed;
    add_note(buffer, INST_PLUCK, 0.00f, 0.08f, midi_to_frequency(95), 0.24f);
    add_note(buffer, INST_PLUCK, 0.03f, 0.10f, midi_to_frequency(102), 0.18f);
    apply_master_finish(buffer, 1.10f, 0.88f);
}

static void render_pickup_energy(AudioBuffer *buffer, uint32_t seed) {
    (void) seed;
    add_note(buffer, INST_PLUCK, 0.00f, 0.12f, midi_to_frequency(72), 0.18f);
    add_note(buffer, INST_PLUCK, 0.07f, 0.12f, midi_to_frequency(79), 0.20f);
    add_note(buffer, INST_PLUCK, 0.14f, 0.14f, midi_to_frequency(84), 0.22f);
    apply_master_finish(buffer, 1.08f, 0.90f);
}

static void render_pickup_repair(AudioBuffer *buffer, uint32_t seed) {
    (void) seed;
    add_note(buffer, INST_PAD, 0.00f, 0.26f, midi_to_frequency(69), 0.12f);
    add_note(buffer, INST_PLUCK, 0.02f, 0.14f, midi_to_frequency(74), 0.18f);
    add_note(buffer, INST_PLUCK, 0.10f, 0.14f, midi_to_frequency(77), 0.22f);
    add_note(buffer, INST_PLUCK, 0.18f, 0.18f, midi_to_frequency(81), 0.24f);
    apply_master_finish(buffer, 1.10f, 0.90f);
}

static void render_menu_move(AudioBuffer *buffer, uint32_t seed) {
    (void) seed;
    add_note(buffer, INST_PLUCK, 0.00f, 0.08f, midi_to_frequency(79), 0.16f);
    apply_master_finish(buffer, 1.06f, 0.88f);
}

static void render_menu_confirm(AudioBuffer *buffer, uint32_t seed) {
    (void) seed;
    add_note(buffer, INST_PLUCK, 0.00f, 0.10f, midi_to_frequency(72), 0.18f);
    add_note(buffer, INST_PLUCK, 0.05f, 0.12f, midi_to_frequency(76), 0.18f);
    add_note(buffer, INST_PLUCK, 0.10f, 0.14f, midi_to_frequency(79), 0.22f);
    add_note(buffer, INST_PAD, 0.00f, 0.22f, midi_to_frequency(84), 0.10f);
    apply_master_finish(buffer, 1.10f, 0.90f);
}

static void render_upgrade_select(AudioBuffer *buffer, uint32_t seed) {
    (void) seed;
    add_note(buffer, INST_PLUCK, 0.00f, 0.12f, midi_to_frequency(74), 0.18f);
    add_note(buffer, INST_PLUCK, 0.06f, 0.12f, midi_to_frequency(77), 0.19f);
    add_note(buffer, INST_PLUCK, 0.12f, 0.14f, midi_to_frequency(81), 0.22f);
    add_note(buffer, INST_LEAD, 0.20f, 0.20f, midi_to_frequency(86), 0.16f);
    apply_master_finish(buffer, 1.12f, 0.90f);
}

static void render_boss_alert(AudioBuffer *buffer, uint32_t seed) {
    (void) seed;
    add_sweep_tone(buffer, 0.00f, 0.18f, 440.0f, 680.0f, 0.30f, OSC_SAW, 3.0f);
    add_sweep_tone(buffer, 0.24f, 0.18f, 440.0f, 680.0f, 0.30f, OSC_SAW, 3.0f);
    add_sweep_tone(buffer, 0.48f, 0.22f, 440.0f, 720.0f, 0.34f, OSC_SAW, 2.8f);
    add_note(buffer, INST_BASS, 0.00f, 0.72f, midi_to_frequency(38), 0.10f);
    apply_master_finish(buffer, 1.24f, 0.92f);
}

static void render_music_track(AudioBuffer *buffer, uint32_t seed, const MusicSpec *spec) {
    float beat = 60.0f / spec->bpm;
    float bar_duration = beat * 4.0f;
    float eighth = beat * 0.5f;
    float sixteenth = beat * 0.25f;

    for (int bar = 0; bar < spec->bars; ++bar) {
        float bar_start = (float) bar * bar_duration;
        int degree = spec->progression[bar % spec->progression_len];
        int chord[4];
        int bass_root;
        int bass_fifth;
        int bass_third;

        chord[0] = scale_note(spec->root_note, spec->scale, degree, 1);
        chord[1] = scale_note(spec->root_note, spec->scale, degree + 2, 1);
        chord[2] = scale_note(spec->root_note, spec->scale, degree + 4, 1);
        chord[3] = scale_note(spec->root_note, spec->scale, degree + 6, 1);
        bass_root = scale_note(spec->root_note, spec->scale, degree, -1);
        bass_third = scale_note(spec->root_note, spec->scale, degree + 2, -1);
        bass_fifth = scale_note(spec->root_note, spec->scale, degree + 4, -1);

        add_note(buffer, INST_PAD, bar_start + 0.00f, bar_duration * 0.96f, midi_to_frequency(chord[0]), spec->pad_amp * 0.90f);
        add_note(buffer, INST_PAD, bar_start + 0.01f, bar_duration * 0.94f, midi_to_frequency(chord[1]), spec->pad_amp * 0.56f);
        add_note(buffer, INST_PAD, bar_start + 0.02f, bar_duration * 0.92f, midi_to_frequency(chord[2]), spec->pad_amp * 0.66f);
        add_note(buffer, INST_PAD, bar_start + 0.03f, bar_duration * 0.88f, midi_to_frequency(chord[3]), spec->pad_amp * 0.40f);

        for (int beat_index = 0; beat_index < 4; ++beat_index) {
            float beat_start = bar_start + ((float) beat_index * beat);
            int bass_note = bass_root;

            if (beat_index == 1) {
                bass_note = bass_fifth;
            } else if (beat_index == 3) {
                bass_note = bass_third;
            }

            if (beat_index == 0 || beat_index == 2 || (spec->dense_hat && beat_index == 3 && (bar % 2) == 1)) {
                add_kick(buffer, beat_start, spec->drum_amp * 0.72f);
            }
            if (beat_index == 1 || beat_index == 3) {
                add_snare(buffer, beat_start, spec->drum_amp * 0.44f, seed ^ (uint32_t) (0x1000 + (bar * 11) + beat_index));
            }

            add_note(buffer, INST_BASS, beat_start, beat * 0.78f, midi_to_frequency(bass_note), spec->bass_amp);

            if (spec->dense_hat) {
                for (int slot = 0; slot < 4; ++slot) {
                    float hat_start = beat_start + ((float) slot * sixteenth);
                    bool open = beat_index == 3 && slot == 3;
                    float level = slot == 0 ? 0.11f : 0.08f;
                    add_hat(buffer, hat_start, spec->drum_amp * level, open, seed ^ (uint32_t) (0x2000 + (bar * 29) + (beat_index * 4) + slot));
                }
            } else {
                add_hat(buffer, beat_start, spec->drum_amp * 0.10f, false, seed ^ (uint32_t) (0x3000 + (bar * 13) + beat_index));
                add_hat(buffer, beat_start + eighth, spec->drum_amp * 0.08f, beat_index == 3, seed ^ (uint32_t) (0x3400 + (bar * 13) + beat_index));
            }
        }

        for (int step = 0; step < 8; ++step) {
            float step_start = bar_start + ((float) step * eighth);
            int arp_choice = spec->arp_pattern[step % 8] & 3;
            int lead_choice = spec->lead_pattern[(bar * 8 + step) % spec->lead_len];
            int arp_note = chord[arp_choice] + ((step == 3 || step == 7) ? 12 : 0);

            add_note(buffer, INST_PLUCK, step_start, eighth * 0.88f, midi_to_frequency(arp_note), spec->arp_amp);

            if (lead_choice != REST_STEP && (bar > 0 || step >= 4)) {
                int lead_note = scale_note(spec->root_note, spec->scale, degree + lead_choice, 1);
                add_note(buffer, INST_LEAD, step_start, eighth * 0.92f, midi_to_frequency(lead_note + 12), spec->lead_amp);
            }
        }
    }

    apply_master_finish(buffer, 1.32f, 0.93f);
}

static void render_menu_music(AudioBuffer *buffer, uint32_t seed) {
    static const MusicSpec spec = {
        "menu-nebula-drift.wav",
        96.0f,
        8,
        50,
        SCALE_DORIAN,
        { 0, 3, 5, 4 },
        4,
        { 0, 2, 1, 3, 2, 1, 0, 1 },
        { 0, 2, 4, 2, 0, REST_STEP, 5, 4, 3, 2, 0, REST_STEP, 4, 2, 0, REST_STEP },
        16,
        0.13f, 0.21f, 0.13f, 0.10f, 0.30f,
        false
    };

    render_music_track(buffer, seed, &spec);
}

static void render_sector1_music(AudioBuffer *buffer, uint32_t seed) {
    static const MusicSpec spec = {
        "sector-1-rose-lattice.wav",
        118.0f,
        8,
        48,
        SCALE_NAT_MINOR,
        { 0, 5, 3, 4 },
        4,
        { 0, 1, 2, 1, 3, 2, 1, 2 },
        { 0, 2, 4, 2, 0, 2, 5, 4, 3, 2, 0, REST_STEP, 2, 4, 5, 2 },
        16,
        0.14f, 0.22f, 0.14f, 0.11f, 0.34f,
        false
    };

    render_music_track(buffer, seed, &spec);
}

static void render_sector2_music(AudioBuffer *buffer, uint32_t seed) {
    static const MusicSpec spec = {
        "sector-2-cinder-vector.wav",
        126.0f,
        8,
        45,
        SCALE_PHRYGIAN,
        { 0, 1, 5, 4 },
        4,
        { 0, 2, 3, 1, 0, 1, 2, 1 },
        { 0, 1, 3, 1, 4, 3, 1, REST_STEP, 0, 1, 3, 4, 3, 1, 0, REST_STEP },
        16,
        0.12f, 0.24f, 0.15f, 0.10f, 0.36f,
        true
    };

    render_music_track(buffer, seed, &spec);
}

static void render_sector3_music(AudioBuffer *buffer, uint32_t seed) {
    static const MusicSpec spec = {
        "sector-3-mantis-bloom.wav",
        112.0f,
        8,
        47,
        SCALE_LYDIAN,
        { 0, 4, 5, 1 },
        4,
        { 0, 2, 1, 3, 2, 3, 1, 2 },
        { 0, 2, 3, 5, 3, 2, 0, REST_STEP, 1, 3, 5, 6, 5, 3, 1, REST_STEP },
        16,
        0.15f, 0.20f, 0.13f, 0.11f, 0.30f,
        false
    };

    render_music_track(buffer, seed, &spec);
}

static void render_sector4_music(AudioBuffer *buffer, uint32_t seed) {
    static const MusicSpec spec = {
        "sector-4-prism-protocol.wav",
        132.0f,
        8,
        44,
        SCALE_DORIAN,
        { 0, 3, 6, 4 },
        4,
        { 0, 1, 2, 3, 2, 1, 3, 2 },
        { 0, 2, 4, 6, 4, 2, 0, REST_STEP, 3, 4, 6, 4, 3, 2, 0, REST_STEP },
        16,
        0.11f, 0.24f, 0.16f, 0.10f, 0.38f,
        true
    };

    render_music_track(buffer, seed, &spec);
}

static void render_sector5_music(AudioBuffer *buffer, uint32_t seed) {
    static const MusicSpec spec = {
        "sector-5-event-collapse.wav",
        138.0f,
        8,
        43,
        SCALE_HARMONIC_MINOR,
        { 0, 4, 5, 3 },
        4,
        { 0, 2, 1, 3, 2, 1, 0, 3 },
        { 0, 2, 3, 6, 5, 3, 2, REST_STEP, 0, 1, 3, 5, 6, 5, 3, REST_STEP },
        16,
        0.12f, 0.25f, 0.15f, 0.11f, 0.40f,
        true
    };

    render_music_track(buffer, seed, &spec);
}

static void render_boss_music(AudioBuffer *buffer, uint32_t seed) {
    static const MusicSpec spec = {
        "boss-pressure-field.wav",
        142.0f,
        8,
        41,
        SCALE_HARMONIC_MINOR,
        { 0, 0, 5, 4 },
        4,
        { 0, 1, 2, 3, 2, 3, 1, 2 },
        { 0, REST_STEP, 2, 3, 5, 3, 2, REST_STEP, 0, 1, 2, 4, 5, 4, 2, REST_STEP },
        16,
        0.10f, 0.28f, 0.16f, 0.11f, 0.42f,
        true
    };

    render_music_track(buffer, seed, &spec);
}

static void render_final_music(AudioBuffer *buffer, uint32_t seed) {
    static const MusicSpec spec = {
        "final-nebula-core.wav",
        148.0f,
        8,
        40,
        SCALE_HARMONIC_MINOR,
        { 0, 5, 3, 4 },
        4,
        { 0, 2, 3, 1, 2, 3, 1, 0 },
        { 0, 2, 3, 5, 6, 5, 3, REST_STEP, 0, 1, 3, 4, 6, 4, 3, REST_STEP },
        16,
        0.11f, 0.30f, 0.16f, 0.12f, 0.44f,
        true
    };

    render_music_track(buffer, seed, &spec);
}

static void render_victory_music(AudioBuffer *buffer, uint32_t seed) {
    static const MusicSpec spec = {
        "victory-ascending-glow.wav",
        120.0f,
        4,
        52,
        SCALE_LYDIAN,
        { 0, 4, 5, 0 },
        4,
        { 0, 2, 1, 3, 2, 1, 3, 2 },
        { 0, 2, 4, 5, 4, 2, 0, REST_STEP, 1, 3, 5, 6, 5, 3, 1, REST_STEP },
        16,
        0.16f, 0.18f, 0.12f, 0.11f, 0.26f,
        false
    };

    render_music_track(buffer, seed, &spec);
}

static bool generate_sfx(const char *out_root) {
    return
        render_sound(out_root, "audio/sfx/player-shot.wav", 0.18f, render_player_shot) &&
        render_sound(out_root, "audio/sfx/enemy-shot.wav", 0.22f, render_enemy_shot) &&
        render_sound(out_root, "audio/sfx/enemy-hit.wav", 0.12f, render_enemy_hit) &&
        render_sound(out_root, "audio/sfx/enemy-explode.wav", 0.65f, render_enemy_explode) &&
        render_sound(out_root, "audio/sfx/player-damage.wav", 0.34f, render_player_damage) &&
        render_sound(out_root, "audio/sfx/player-dodge.wav", 0.18f, render_player_dodge) &&
        render_sound(out_root, "audio/sfx/core-burst.wav", 0.92f, render_core_burst) &&
        render_sound(out_root, "audio/sfx/graze.wav", 0.16f, render_graze) &&
        render_sound(out_root, "audio/sfx/pickup-energy.wav", 0.30f, render_pickup_energy) &&
        render_sound(out_root, "audio/sfx/pickup-repair.wav", 0.40f, render_pickup_repair) &&
        render_sound(out_root, "audio/sfx/menu-move.wav", 0.10f, render_menu_move) &&
        render_sound(out_root, "audio/sfx/menu-confirm.wav", 0.26f, render_menu_confirm) &&
        render_sound(out_root, "audio/sfx/upgrade-select.wav", 0.42f, render_upgrade_select) &&
        render_sound(out_root, "audio/sfx/boss-alert.wav", 0.82f, render_boss_alert);
}

static bool generate_music(const char *out_root) {
    return
        render_sound(out_root, "audio/music/menu-nebula-drift.wav", 20.0f, render_menu_music) &&
        render_sound(out_root, "audio/music/sector-1-rose-lattice.wav", 16.5f, render_sector1_music) &&
        render_sound(out_root, "audio/music/sector-2-cinder-vector.wav", 15.5f, render_sector2_music) &&
        render_sound(out_root, "audio/music/sector-3-mantis-bloom.wav", 17.5f, render_sector3_music) &&
        render_sound(out_root, "audio/music/sector-4-prism-protocol.wav", 15.0f, render_sector4_music) &&
        render_sound(out_root, "audio/music/sector-5-event-collapse.wav", 14.2f, render_sector5_music) &&
        render_sound(out_root, "audio/music/boss-pressure-field.wav", 13.8f, render_boss_music) &&
        render_sound(out_root, "audio/music/final-nebula-core.wav", 13.4f, render_final_music) &&
        render_sound(out_root, "audio/music/victory-ascending-glow.wav", 8.2f, render_victory_music);
}

int main(int argc, char **argv) {
    const char *out_root = argc >= 2 ? argv[1] : "assets";

    if (!ensure_directory(out_root)) {
        fprintf(stderr, "could not prepare output root %s\n", out_root);
        return 1;
    }

    if (!generate_sfx(out_root) || !generate_music(out_root)) {
        return 1;
    }

    printf("all sounds generated under %s/audio\n", out_root);
    return 0;
}
