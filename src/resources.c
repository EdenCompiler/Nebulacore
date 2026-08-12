#include "nebulacore.h"

static const char *BACKGROUND_FILES[] = {
    "backgrounds/sector-1.png",
    "backgrounds/sector-2.png",
    "backgrounds/sector-3.png",
    "backgrounds/sector-4.png",
    "backgrounds/sector-5.png"
};

META_STATIC_ASSERT(META_ARRAY_COUNT(BACKGROUND_FILES) == 5, "Background count must match sector count");

static const char *SFX_FILES[SOUND_EFFECT_COUNT] = {
    "audio/sfx/player-shot.wav",
    "audio/sfx/enemy-shot.wav",
    "audio/sfx/enemy-hit.wav",
    "audio/sfx/enemy-explode.wav",
    "audio/sfx/player-damage.wav",
    "audio/sfx/player-dodge.wav",
    "audio/sfx/core-burst.wav",
    "audio/sfx/graze.wav",
    "audio/sfx/pickup-energy.wav",
    "audio/sfx/pickup-repair.wav",
    "audio/sfx/menu-move.wav",
    "audio/sfx/menu-confirm.wav",
    "audio/sfx/upgrade-select.wav",
    "audio/sfx/boss-alert.wav"
};

static const char *MUSIC_FILES[MUSIC_TRACK_COUNT] = {
    NULL,
    "audio/music/menu-nebula-drift.wav",
    "audio/music/sector-1-rose-lattice.wav",
    "audio/music/sector-2-cinder-vector.wav",
    "audio/music/sector-3-mantis-bloom.wav",
    "audio/music/sector-4-prism-protocol.wav",
    "audio/music/sector-5-event-collapse.wav",
    "audio/music/boss-pressure-field.wav",
    "audio/music/final-nebula-core.wav",
    "audio/music/victory-ascending-glow.wav"
};

META_STATIC_ASSERT(META_ARRAY_COUNT(SFX_FILES) == SOUND_EFFECT_COUNT, "SFX count must match enum");
META_STATIC_ASSERT(META_ARRAY_COUNT(MUSIC_FILES) == MUSIC_TRACK_COUNT, "Music count must match enum");

static bool load_texture(SDL_Renderer *renderer, TextureResource *resource, const char *path) {
    SDL_Surface *surface = IMG_Load(path);

    if (surface == NULL) {
        fprintf(stderr, "Failed to load image %s: %s\n", path, SDL_GetError());
        return false;
    }

    resource->texture = SDL_CreateTextureFromSurface(renderer, surface);
    resource->width = surface->w;
    resource->height = surface->h;
    SDL_DestroySurface(surface);

    if (resource->texture == NULL) {
        fprintf(stderr, "Failed to create texture %s: %s\n", path, SDL_GetError());
        return false;
    }
    SDL_SetTextureScaleMode(resource->texture, SDL_SCALEMODE_NEAREST);
    return true;
}

static bool load_named_texture(GameState *state, TextureResource *resource, const char *filename) {
    char asset_path[MAX_PATH_SIZE];

    return build_asset_path(state, asset_path, sizeof(asset_path), filename) &&
           load_texture(state->renderer, resource, asset_path);
}

static bool load_audio_clip(GameState *state, AudioClip *clip, const char *filename) {
    SDL_AudioSpec source_spec;
    SDL_AudioSpec target_spec = { SDL_AUDIO_F32, 2, 44100 };
    Uint8 *source_data = NULL;
    Uint32 source_len = 0;
    Uint8 *converted_data = NULL;
    int converted_len = 0;
    char asset_path[MAX_PATH_SIZE];

    if (!build_asset_path(state, asset_path, sizeof(asset_path), filename)) {
        return false;
    }
    if (!SDL_LoadWAV(asset_path, &source_spec, &source_data, &source_len)) {
        fprintf(stderr, "Failed to load audio %s: %s\n", asset_path, SDL_GetError());
        return false;
    }
    if (!SDL_ConvertAudioSamples(&source_spec, source_data, (int) source_len, &target_spec, &converted_data, &converted_len)) {
        fprintf(stderr, "Failed to convert audio %s: %s\n", asset_path, SDL_GetError());
        SDL_free(source_data);
        return false;
    }

    SDL_free(source_data);
    clip->samples = (float *) converted_data;
    clip->frame_count = converted_len / SDL_AUDIO_FRAMESIZE(target_spec);
    return true;
}

static void destroy_texture(TextureResource *resource) {
    if (resource->texture != NULL) {
        SDL_DestroyTexture(resource->texture);
        resource->texture = NULL;
    }
    TextureResource_set_width(resource, 0);
    TextureResource_set_height(resource, 0);
}

static void destroy_audio_clip(AudioClip *clip) {
    if (clip->samples != NULL) {
        SDL_free(clip->samples);
        clip->samples = NULL;
    }
    clip->frame_count = 0;
}

bool load_resources(GameState *state) {
    Resources *resources = &state->resources;

    memset(resources, 0, sizeof(*resources));

    for (int i = 0; i < SOUND_EFFECT_COUNT; ++i) {
        if (!load_audio_clip(state, &resources->sfx[i], SFX_FILES[i])) {
            return false;
        }
    }
    for (int i = 1; i < MUSIC_TRACK_COUNT; ++i) {
        if (!load_audio_clip(state, &resources->music[i], MUSIC_FILES[i])) {
            return false;
        }
    }

    if (!load_named_texture(state, &resources->font_atlas, "ui/ui-font.png")) {
        return false;
    }

    for (int i = 0; i < SHIP_COUNT; ++i) {
        if (!load_named_texture(state, &resources->player_ships[i], SHIPS[i].asset_file)) {
            return false;
        }
    }

    if (!load_named_texture(state, &resources->enemy_jelly, "enemies/rose-jelly.png") ||
        !load_named_texture(state, &resources->enemy_spore, "enemies/cinder-spore.png") ||
        !load_named_texture(state, &resources->enemy_larva, "enemies/spine-larva.png") ||
        !load_named_texture(state, &resources->enemy_medusa, "enemies/veil-medusa.png") ||
        !load_named_texture(state, &resources->enemy_crystal, "enemies/prism-drone.png") ||
        !load_named_texture(state, &resources->enemy_protocol, "enemies/protocol-drone.png") ||
        !load_named_texture(state, &resources->enemy_manta, "enemies/sun-manta.png") ||
        !load_named_texture(state, &resources->enemy_sentinel, "enemies/null-sentinel.png") ||
        !load_named_texture(state, &resources->enemy_razorwing, "enemies/razorwing-striker.png") ||
        !load_named_texture(state, &resources->enemy_orbiter, "enemies/watcher-orbiter.png") ||
        !load_named_texture(state, &resources->enemy_tendril, "enemies/rose-tendril.png") ||
        !load_named_texture(state, &resources->enemy_broodpod, "enemies/brood-pod.png") ||
        !load_named_texture(state, &resources->boss_1, "bosses/aurelia-prime.png") ||
        !load_named_texture(state, &resources->boss_2, "bosses/kharvax-vortex-spine.png") ||
        !load_named_texture(state, &resources->boss_3, "bosses/matriarch-naeva.png") ||
        !load_named_texture(state, &resources->boss_4, "bosses/ilyon-prismheart.png") ||
        !load_named_texture(state, &resources->boss_5, "bosses/px77-extinction-marshal.png") ||
        !load_named_texture(state, &resources->boss_final, "bosses/aion-nebula-core.png") ||
        !load_named_texture(state, &resources->bullet_player, "projectiles/bullet-player.png") ||
        !load_named_texture(state, &resources->bullet_enemy, "projectiles/bullet-enemy.png") ||
        !load_named_texture(state, &resources->bullet_jelly, "projectiles/bullet-jelly.png") ||
        !load_named_texture(state, &resources->bullet_vortex, "projectiles/bullet-vortex.png") ||
        !load_named_texture(state, &resources->bullet_brood, "projectiles/bullet-brood.png") ||
        !load_named_texture(state, &resources->bullet_crystal, "projectiles/bullet-crystal.png") ||
        !load_named_texture(state, &resources->bullet_protocol, "projectiles/bullet-protocol.png") ||
        !load_named_texture(state, &resources->bullet_core, "projectiles/bullet-core.png") ||
        !load_named_texture(state, &resources->missile, "projectiles/missile.png") ||
        !load_named_texture(state, &resources->fragment, "collectibles/core-shard.png") ||
        !load_named_texture(state, &resources->repair, "collectibles/repair-core.png") ||
        !load_named_texture(state, &resources->panel, "ui/ui-panel.png") ||
        !load_named_texture(state, &resources->attack_banner, "ui/ui-attack-banner.png")) {
        return false;
    }

    for (size_t i = 0; i < META_ARRAY_COUNT(BACKGROUND_FILES); ++i) {
        if (!load_named_texture(state, &resources->backgrounds[i], BACKGROUND_FILES[i])) {
            return false;
        }
    }

    return true;
}

void destroy_resources(GameState *state) {
    Resources *resources = &state->resources;

    for (int i = 0; i < SOUND_EFFECT_COUNT; ++i) {
        destroy_audio_clip(&resources->sfx[i]);
    }
    for (int i = 0; i < MUSIC_TRACK_COUNT; ++i) {
        destroy_audio_clip(&resources->music[i]);
    }

    destroy_texture(&resources->font_atlas);
    for (int i = 0; i < SHIP_COUNT; ++i) {
        destroy_texture(&resources->player_ships[i]);
    }
    destroy_texture(&resources->enemy_jelly);
    destroy_texture(&resources->enemy_spore);
    destroy_texture(&resources->enemy_larva);
    destroy_texture(&resources->enemy_medusa);
    destroy_texture(&resources->enemy_crystal);
    destroy_texture(&resources->enemy_protocol);
    destroy_texture(&resources->enemy_manta);
    destroy_texture(&resources->enemy_sentinel);
    destroy_texture(&resources->enemy_razorwing);
    destroy_texture(&resources->enemy_orbiter);
    destroy_texture(&resources->enemy_tendril);
    destroy_texture(&resources->enemy_broodpod);
    destroy_texture(&resources->boss_1);
    destroy_texture(&resources->boss_2);
    destroy_texture(&resources->boss_3);
    destroy_texture(&resources->boss_4);
    destroy_texture(&resources->boss_5);
    destroy_texture(&resources->boss_final);
    destroy_texture(&resources->bullet_player);
    destroy_texture(&resources->bullet_enemy);
    destroy_texture(&resources->bullet_jelly);
    destroy_texture(&resources->bullet_vortex);
    destroy_texture(&resources->bullet_brood);
    destroy_texture(&resources->bullet_crystal);
    destroy_texture(&resources->bullet_protocol);
    destroy_texture(&resources->bullet_core);
    destroy_texture(&resources->missile);
    destroy_texture(&resources->fragment);
    destroy_texture(&resources->repair);
    destroy_texture(&resources->panel);
    destroy_texture(&resources->attack_banner);

    for (int i = 0; i < 5; ++i) {
        destroy_texture(&resources->backgrounds[i]);
    }
}

const char *boss_name(const GameState *state, BossStyle style) {
    switch (style) {
        case BOSS_JELLY_PRIME: return text_value(state, "boss.jelly");
        case BOSS_VORTEX_LARVA: return text_value(state, "boss.vortex");
        case BOSS_NEBULA_MOTHER: return text_value(state, "boss.mae");
        case BOSS_PULSING_CRYSTAL: return text_value(state, "boss.cristal");
        case BOSS_EXTINCTION_PROTOCOL: return text_value(state, "boss.protocolo");
        case BOSS_NEBULA_CORE: return text_value(state, "boss.final");
        default: return "";
    }
}
