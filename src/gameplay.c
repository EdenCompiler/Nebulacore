#include "nebulacore.h"

static void reset_game_arrays(GameState *state) {
    memset(state->player_bullets, 0, sizeof(state->player_bullets));
    memset(state->enemy_bullets, 0, sizeof(state->enemy_bullets));
    memset(state->enemies, 0, sizeof(state->enemies));
    memset(state->particles, 0, sizeof(state->particles));
    memset(state->fragments, 0, sizeof(state->fragments));
}

static void reset_combo(GameState *state) {
    state->combo = 0;
    state->combo_timer = 0.0f;
}

static void clear_attack_key(GameState *state) {
    state->current_attack_key[0] = '\0';
    state->attack_flash_time = 0.0f;
}

static void set_attack_key(GameState *state, const char *key) {
    if (key == NULL || key[0] == '\0') {
        clear_attack_key(state);
        return;
    }
    if (strcmp(state->current_attack_key, key) == 0) {
        return;
    }

    snprintf(state->current_attack_key, sizeof(state->current_attack_key), "%s", key);
    state->attack_flash_time = 0.9f;
    if (!state->attract_mode) {
        show_message(state, 1.1f, "%s", text_value(state, key));
    }
}

static void clear_playfield(GameState *state) {
    memset(state->player_bullets, 0, sizeof(state->player_bullets));
    memset(state->enemy_bullets, 0, sizeof(state->enemy_bullets));
    memset(state->enemies, 0, sizeof(state->enemies));
    memset(state->particles, 0, sizeof(state->particles));
    memset(state->fragments, 0, sizeof(state->fragments));
}

static void create_particles(GameState *state, float x, float y, Uint8 r, Uint8 g, Uint8 b, int count);
static void award_extend_if_needed(GameState *state);
static void apply_secondary_effects(GameState *state, Enemy *target, const Bullet *bullet);
static void award_run_credits(GameState *state, GameStatus status);
static void unlock_ship_from_boss(GameState *state, BossStyle boss_style);

static bool unlock_achievement(GameState *state, AchievementId id) {
    char buffer[MAX_MESSAGE_SIZE];

    if (state->attract_mode || state->achievements[id]) {
        return false;
    }

    state->achievements[id] = true;
    save_achievements(state);
    text_valuef(state, buffer, sizeof(buffer), "mensagem.conquista", text_value(state, ACHIEVEMENTS[id].name_key));
    show_message(state, 2.2f, "%s", buffer);
    return true;
}

static float combo_multiplier(const GameState *state) {
    if (state->combo > 0) {
        float multiplier = 1.0f + (0.12f * (float) (state->combo - 1));
        return multiplier > 3.0f ? 3.0f : multiplier;
    }
    return 1.0f;
}

static float register_combo_kill(GameState *state) {
    state->combo += 1;
    state->combo_timer = 2.4f;
    if (state->combo > state->best_combo) {
        state->best_combo = state->combo;
    }
    if (state->combo >= 15) {
        unlock_achievement(state, ACH_COMBO_15);
    }
    return combo_multiplier(state);
}

static void add_burst_charge(Player *player, float value) {
    player->burst_charge = clampf(player->burst_charge + value, 0.0f, player->burst_charge_max);
}

static void register_graze(GameState *state, Bullet *bullet) {
    int graze_points;
    float graze_multiplier = fmaxf(0.25f, state->player.graze_score_multiplier);
    float charge_multiplier = fmaxf(0.25f, state->player.graze_charge_multiplier);

    if (bullet->grazed || state->attract_mode) {
        return;
    }

    bullet->grazed = true;
    state->graze_count += 1;
    state->stage_graze += 1;
    /* Each graze nudges score multiplier; caps at 4x and decays passively elsewhere */
    state->graze_multiplier = fminf(4.0f, state->graze_multiplier + (state->input.focus ? 0.05f : 0.03f));
    graze_points = state->input.focus ? 75 : 45;
    state->score += (int) lroundf((float) graze_points * difficulty_score_factor(state) * graze_multiplier * state->graze_multiplier);
    award_extend_if_needed(state);
    add_burst_charge(&state->player, (state->input.focus ? 1.0f : 0.7f) * charge_multiplier);
    create_particles(state, bullet->x, bullet->y, 255, 255, 255, 3);
    play_sound_effect(state, SFX_GRAZE, 0.28f);
}

static void restore_barrier(Player *player, int amount) {
    if (player->barrier_max <= 0 || amount <= 0) {
        return;
    }
    player->barrier += amount;
    if (player->barrier > player->barrier_max) {
        player->barrier = player->barrier_max;
    }
}

static void refill_barrier(Player *player) {
    player->barrier = player->barrier_max;
}

static int active_enemy_count(const GameState *state) {
    int count = 0;

    for (int i = 0; i < MAX_ENEMIES; ++i) {
        if (state->enemies[i].active) {
            ++count;
        }
    }
    return count;
}

static Bullet *spawn_bullet(Bullet *pool, int count) {
    for (int i = 0; i < count; ++i) {
        if (!pool[i].active) {
            memset(&pool[i], 0, sizeof(pool[i]));
            pool[i].active = true;
            return &pool[i];
        }
    }
    return NULL;
}

static Enemy *spawn_enemy_slot(GameState *state) {
    for (int i = 0; i < MAX_ENEMIES; ++i) {
        if (!state->enemies[i].active) {
            memset(&state->enemies[i], 0, sizeof(state->enemies[i]));
            state->enemies[i].active = true;
            return &state->enemies[i];
        }
    }
    return NULL;
}

static Particle *spawn_particle_slot(GameState *state) {
    for (int i = 0; i < MAX_PARTICLES; ++i) {
        if (!state->particles[i].active) {
            memset(&state->particles[i], 0, sizeof(state->particles[i]));
            state->particles[i].active = true;
            return &state->particles[i];
        }
    }
    return NULL;
}

static Fragment *spawn_fragment_slot(GameState *state) {
    for (int i = 0; i < MAX_FRAGMENTS; ++i) {
        if (!state->fragments[i].active) {
            memset(&state->fragments[i], 0, sizeof(state->fragments[i]));
            state->fragments[i].active = true;
            return &state->fragments[i];
        }
    }
    return NULL;
}

static void create_particles(GameState *state, float x, float y, Uint8 r, Uint8 g, Uint8 b, int count) {
    for (int i = 0; i < count; ++i) {
        float angle = randf_range(0.0f, 2.0f * (float) M_PI);
        float speed = randf_range(40.0f, 240.0f);
        float life = randf_range(0.25f, 0.75f);
        Particle *particle = spawn_particle_slot(state);

        if (particle == NULL) {
            return;
        }

        particle->x = x;
        particle->y = y;
        particle->vx = cosf(angle) * speed;
        particle->vy = sinf(angle) * speed;
        particle->life = life;
        particle->max_life = life;
        particle->size = randf_range(2.0f, 5.5f);
        particle->r = r;
        particle->g = g;
        particle->b = b;
    }
}

static void enemy_color(EnemyType type, Uint8 *r, Uint8 *g, Uint8 *b) {
    switch (type) {
        case ENEMY_JELLY: *r = 255; *g = 120; *b = 220; break;
        case ENEMY_SPORE: *r = 255; *g = 170; *b = 90; break;
        case ENEMY_LARVA: *r = 130; *g = 255; *b = 170; break;
        case ENEMY_MEDUSA: *r = 100; *g = 185; *b = 255; break;
        case ENEMY_CRYSTAL: *r = 180; *g = 235; *b = 255; break;
        case ENEMY_PROTOCOL: *r = 255; *g = 120; *b = 170; break;
        case ENEMY_MANTA: *r = 255; *g = 208; *b = 110; break;
        case ENEMY_SENTINEL: *r = 172; *g = 200; *b = 255; break;
        case ENEMY_RAZORWING: *r = 255; *g = 118; *b = 156; break;
        case ENEMY_ORBITER: *r = 162; *g = 255; *b = 205; break;
        case ENEMY_TENDRIL: *r = 255; *g = 142; *b = 232; break;
        case ENEMY_BROODPOD: *r = 255; *g = 186; *b = 94; break;
        case ENEMY_MINI_JELLY: *r = 255; *g = 200; *b = 255; break;
        default: *r = 255; *g = 255; *b = 255; break;
    }
}

static void create_energy_fragments(GameState *state, float x, float y, int count) {
    for (int i = 0; i < count; ++i) {
        Fragment *fragment = spawn_fragment_slot(state);

        if (fragment == NULL) {
            return;
        }

        fragment->x = x + randf_range(-18.0f, 18.0f);
        fragment->y = y + randf_range(-14.0f, 14.0f);
        fragment->vx = randf_range(-48.0f, 48.0f);
        fragment->vy = randf_range(65.0f, 120.0f);
        fragment->radius = 14.0f;
        fragment->value = 10.0f;
        fragment->ttl = 8.0f;
        fragment->kind = FRAGMENT_ENERGY;
    }
}

static void create_repair_fragments(GameState *state, float x, float y, int count) {
    for (int i = 0; i < count; ++i) {
        Fragment *fragment = spawn_fragment_slot(state);

        if (fragment == NULL) {
            return;
        }

        fragment->x = x + randf_range(-16.0f, 16.0f);
        fragment->y = y + randf_range(-12.0f, 12.0f);
        fragment->vx = randf_range(-30.0f, 30.0f);
        fragment->vy = randf_range(45.0f, 90.0f);
        fragment->radius = 16.0f;
        fragment->value = 1.0f;
        fragment->ttl = 9.0f;
        fragment->kind = FRAGMENT_REPAIR;
    }
}

static void grant_intermission_support(GameState *state, bool boss_clear) {
    if (boss_clear) {
        refill_barrier(&state->player);
        add_burst_charge(&state->player, 34.0f);
    } else {
        restore_barrier(&state->player, 1);
        add_burst_charge(&state->player, 18.0f);
    }
}

static void award_extend_if_needed(GameState *state);

static void award_stage_bonus(GameState *state, int score) {
    char buffer[MAX_MESSAGE_SIZE];

    if (state->attract_mode || score <= 0) {
        return;
    }

    state->score += score;
    award_extend_if_needed(state);
    text_valuef(state, buffer, sizeof(buffer), "mensagem.bonus", score);
    show_message(state, 1.4f, "%s", buffer);
}

static void award_extend_if_needed(GameState *state) {
    if (state->attract_mode) {
        return;
    }

    while (state->score >= state->next_extend_score) {
        state->player.lives += 1;
        state->next_extend_score += 40000;
        show_message(state, 1.4f, "%s", text_value(state, "mensagem.extend"));
    }
}

static void unlock_ship_from_boss(GameState *state, BossStyle boss_style) {
    char buffer[MAX_MESSAGE_SIZE];

    if (state->attract_mode || boss_style == BOSS_NONE) {
        return;
    }

    for (int i = 0; i < SHIP_COUNT; ++i) {
        const ShipMetadata *ship = &SHIPS[i];
        if (ship->unlock_boss != boss_style || state->ships_unlocked[ship->id]) {
            continue;
        }

        state->ships_unlocked[ship->id] = true;
        save_profile_state(state);
        text_valuef(state, buffer, sizeof(buffer), "mensagem.nova_nave", text_value(state, ship->name_key));
        show_message(state, 2.4f, "%s", buffer);
    }
}

static void award_run_credits(GameState *state, GameStatus status) {
    float payout;

    if (state->attract_mode || state->run_credits_awarded) {
        return;
    }

    payout = 8.0f;
    payout += state->stages_cleared * 4.0f;
    payout += state->kills * 0.18f;
    payout += (float) state->fragments_collected_run * 0.20f;
    payout += (float) state->graze_count * 0.04f;
    payout += (float) state->score / 4500.0f;
    if (status == STATUS_VICTORY) {
        payout += 24.0f;
    }
    payout *= fmaxf(0.5f, state->player.credit_multiplier);
    payout *= 1.0f + (0.12f * (float) state->hangar_upgrades[HANGAR_SALVAGE_GRID]);

    state->run_credits_earned = (int) lroundf(fmaxf(0.0f, payout));
    state->meta_credits += state->run_credits_earned;
    state->run_credits_awarded = true;
    save_profile_state(state);
}

static void record_final_score(GameState *state) {
    int difficulty_id;
    int best;

    if (state->final_score_recorded || state->attract_mode) {
        return;
    }

    difficulty_id = current_difficulty(state)->id;
    best = state->records[difficulty_id];
    state->new_record = state->score > best;
    if (state->new_record) {
        state->records[difficulty_id] = state->score;
        save_records(state);
    }
    state->final_score_recorded = true;
}

static void finish_run(GameState *state, GameStatus status) {
    if (state->attract_mode) {
        go_to_menu(state);
        return;
    }
    award_run_credits(state, status);
    record_final_score(state);
    if (status == STATUS_VICTORY) {
        mark_difficulty_cleared(state, current_difficulty(state)->id);
    }
    GameState_set_status(state, status);
    sync_music(state);
}

static Enemy *nearest_enemy(const GameState *state, float x, float y, const Enemy *ignore) {
    Enemy *best = NULL;
    float best_distance = 1e30f;

    for (int i = 0; i < MAX_ENEMIES; ++i) {
        Enemy *enemy = (Enemy *) &state->enemies[i];
        float distance_sq;

        if (!enemy->active || enemy == ignore) {
            continue;
        }

        distance_sq = sqr_distance(x, y, enemy->x, enemy->y);
        if (distance_sq < best_distance) {
            best = enemy;
            best_distance = distance_sq;
        }
    }
    return best;
}

static void kill_enemy(GameState *state, Enemy *enemy) {
    float multiplier;
    int points;
    Uint8 r, g, b;

    if (!enemy->active) {
        return;
    }

    play_sound_effect(state, SFX_ENEMY_EXPLODE, enemy->boss_style != BOSS_NONE ? 0.88f : 0.58f);

    points = (int) lroundf((float) enemy->score_value * difficulty_score_factor(state));
    multiplier = register_combo_kill(state);
    points = (int) lroundf((float) points * multiplier);

    enemy->active = false;
    state->score += points;
    state->kills += 1;
    award_extend_if_needed(state);
    unlock_achievement(state, ACH_FIRST_BLOOD);
    add_burst_charge(&state->player, enemy->boss_style != BOSS_NONE ? 18.0f : 8.0f);
    enemy_color(enemy->type, &r, &g, &b);
    create_particles(state, enemy->x, enemy->y, r, g, b, enemy->boss_style != BOSS_NONE ? 40 : 14);
    create_energy_fragments(state, enemy->x, enemy->y, enemy->boss_style != BOSS_NONE ? 4 : 1);
    if (enemy->boss_style != BOSS_NONE) {
        create_repair_fragments(state, enemy->x, enemy->y, 2);
    } else if ((enemy->type == ENEMY_MEDUSA || enemy->type == ENEMY_CRYSTAL || enemy->type == ENEMY_PROTOCOL ||
                enemy->type == ENEMY_MANTA || enemy->type == ENEMY_SENTINEL ||
                enemy->type == ENEMY_RAZORWING || enemy->type == ENEMY_ORBITER ||
                enemy->type == ENEMY_TENDRIL || enemy->type == ENEMY_BROODPOD) &&
               rand_int(100) < 24) {
        create_repair_fragments(state, enemy->x, enemy->y, 1);
    }
}

static void damage_enemy(GameState *state, Enemy *enemy, float damage) {
    if (enemy == NULL || !enemy->active) {
        return;
    }
    enemy->hp -= damage * enemy->armor;
    if (enemy->hp <= 0.0f) {
        kill_enemy(state, enemy);
    } else {
        play_sound_effect(state, SFX_ENEMY_HIT, enemy->boss_style != BOSS_NONE ? 0.18f : 0.12f);
    }
}

static float enemy_bullet_speed_scale(const GameState *state) {
    switch (current_difficulty(state)->id) {
        case easy:      return 0.90f;
        case normal:    return 1.00f;
        case frenetico: return 1.10f;
        case abissal:   return 1.20f;
        case lunatic:   return 1.32f;
        default:        return 1.0f;
    }
}

static int scaled_enemy_volley_count(const GameState *state, int base_count) {
    switch (current_difficulty(state)->id) {
        case easy:
            return base_count >= 4 ? base_count - 1 : base_count;
        case frenetico:
            return base_count >= 3 ? base_count + 1 : base_count;
        case abissal:
            return base_count >= 2 ? base_count + 2 : base_count + 1;
        case lunatic:
            return base_count + 3;
        default:
            return base_count;
    }
}

static float wrap_angle_delta(float angle) {
    while (angle > (float) M_PI) {
        angle -= 2.0f * (float) M_PI;
    }
    while (angle < -(float) M_PI) {
        angle += 2.0f * (float) M_PI;
    }
    return angle;
}

static void spawn_styled_enemy_bullet(GameState *state, float x, float y, float speed, float angle, float damage,
                                      BulletStyle style, float radius, float ttl) {
    Bullet *bullet = spawn_bullet(state->enemy_bullets, MAX_ENEMY_BULLETS);

    if (bullet == NULL) {
        return;
    }

    speed *= enemy_bullet_speed_scale(state);
    bullet->x = x;
    bullet->y = y;
    bullet->vx = sinf(angle) * speed;
    bullet->vy = cosf(angle) * speed;
    bullet->radius = radius;
    bullet->damage = damage;
    bullet->ttl = ttl;
    bullet->style = style;

    if (state->audio.enemy_shot_cooldown <= 0.0f) {
        play_sound_effect(state, SFX_ENEMY_SHOT, 0.18f);
        state->audio.enemy_shot_cooldown = 0.045f;
    }
}

static void direction_to(float x1, float y1, float x2, float y2, float *dx, float *dy) {
    normalize_vector(x2 - x1, y2 - y1, dx, dy);
}

static void spawn_styled_fan(GameState *state, float x, float y, float speed, float base_angle, float span, int count, float damage,
                             BulletStyle style, float radius, float ttl) {
    int volley_count = scaled_enemy_volley_count(state, count);

    if (volley_count <= 1) {
        spawn_styled_enemy_bullet(state, x, y, speed, base_angle, damage, style, radius, ttl);
        return;
    }

    for (int i = 0; i < volley_count; ++i) {
        float t = (float) i / (float) (volley_count - 1);
        float angle = base_angle + lerpf(-0.5f * span, 0.5f * span, t);

        spawn_styled_enemy_bullet(state, x, y, speed, angle, damage, style, radius, ttl);
    }
}

static void spawn_styled_aimed_fan(GameState *state, float x, float y, float target_x, float target_y, float speed, float span, int count,
                                   float damage, BulletStyle style, float radius, float ttl) {
    float dx, dy;
    float base_angle;

    direction_to(x, y, target_x, target_y, &dx, &dy);
    base_angle = atan2f(dx, dy);
    spawn_styled_fan(state, x, y, speed, base_angle, span, count, damage, style, radius, ttl);
}

__attribute__((unused))
static void spawn_styled_directed_shot(GameState *state, float x, float y, float target_x, float target_y, float speed, float damage,
                                       BulletStyle style, float radius, float ttl, const float *spread, int spread_count) {
    float dx, dy;
    float base_angle;
    int volley_count = scaled_enemy_volley_count(state, spread_count);

    direction_to(x, y, target_x, target_y, &dx, &dy);
    base_angle = atan2f(dx, dy);

    if (volley_count == spread_count) {
        for (int i = 0; i < spread_count; ++i) {
            spawn_styled_enemy_bullet(state, x, y, speed, base_angle + spread[i], damage, style, radius, ttl);
        }
        return;
    }

    if (volley_count <= 1) {
        spawn_styled_enemy_bullet(state, x, y, speed, base_angle, damage, style, radius, ttl);
        return;
    }

    {
        float min_spread = 0.0f;
        float max_spread = 0.0f;

        if (spread_count > 1) {
            min_spread = spread[0];
            max_spread = spread[0];
            for (int i = 1; i < spread_count; ++i) {
                if (spread[i] < min_spread) {
                    min_spread = spread[i];
                }
                if (spread[i] > max_spread) {
                    max_spread = spread[i];
                }
            }
        } else {
            float synthetic_extent = 0.08f * (float) (volley_count - 1);
            min_spread = -0.5f * synthetic_extent;
            max_spread = 0.5f * synthetic_extent;
        }

        for (int i = 0; i < volley_count; ++i) {
            float t = volley_count == 1 ? 0.5f : (float) i / (float) (volley_count - 1);
            spawn_styled_enemy_bullet(state, x, y, speed, base_angle + lerpf(min_spread, max_spread, t), damage, style, radius, ttl);
        }
    }
}

static void spawn_styled_gap_ring(GameState *state, float x, float y, float speed, int count, float start_angle, float gap_angle,
                                  float gap_width, float damage, BulletStyle style, float radius, float ttl) {
    int volley_count = scaled_enemy_volley_count(state, count);

    for (int i = 0; i < volley_count; ++i) {
        float angle = start_angle + (i * (2.0f * (float) M_PI / (float) volley_count));
        if (gap_width > 0.0f && fabsf(wrap_angle_delta(angle - gap_angle)) < gap_width * 0.5f) {
            continue;
        }
        spawn_styled_enemy_bullet(state, x, y, speed, angle, damage, style, radius, ttl);
    }
}

static void spawn_enemy_from_event(GameState *state, const SpawnEvent *event) {
    Enemy *enemy = spawn_enemy_slot(state);
    int sector = state->current_stage != NULL ? state->current_stage->sector : 1;
    float health_scale = (1.0f + (0.09f * (float) (sector - 1))) * difficulty_health_factor(state);
    float speed_scale = (1.0f + (0.06f * (float) (sector - 1))) * difficulty_speed_factor(state);
    float cadence = difficulty_fire_rate_factor(state) * (1.0f + (0.04f * (float) (sector - 1)));

    if (enemy == NULL) {
        return;
    }

    enemy->type = event->type;
    enemy->boss_style = BOSS_NONE;
    enemy->x = event->x;
    enemy->y = event->y;
    enemy->base_x = event->x;
    enemy->pattern = event->pattern;
    enemy->phase_angle = randf_range(0.0f, 6.28f);
    enemy->phase_state = PHASE_NORMAL;
    enemy->armor = 1.0f;

    switch (event->type) {
        case ENEMY_JELLY:
            enemy->vy = 96.0f * speed_scale;
            enemy->radius = 22.0f;
            enemy->hp = enemy->max_hp = 5.0f * health_scale;
            enemy->shot_timer = 1.55f / cadence;
            enemy->shot_period = 1.80f / cadence;
            enemy->amplitude = 46.0f;
            enemy->score_value = 80;
            break;
        case ENEMY_SPORE:
            enemy->vy = 82.0f * speed_scale;
            enemy->radius = 22.0f;
            enemy->hp = enemy->max_hp = 6.5f * health_scale;
            enemy->shot_timer = 1.95f / cadence;
            enemy->shot_period = 2.20f / cadence;
            enemy->amplitude = 34.0f;
            enemy->score_value = 95;
            break;
        case ENEMY_LARVA:
            enemy->vy = 114.0f * speed_scale;
            enemy->radius = 24.0f;
            enemy->hp = enemy->max_hp = 8.0f * health_scale;
            enemy->shot_timer = 1.45f / cadence;
            enemy->shot_period = 1.70f / cadence;
            enemy->amplitude = 26.0f;
            enemy->score_value = 110;
            break;
        case ENEMY_MEDUSA:
            enemy->vy = 74.0f * speed_scale;
            enemy->radius = 26.0f;
            enemy->hp = enemy->max_hp = 12.0f * health_scale;
            enemy->shot_timer = 1.25f / cadence;
            enemy->shot_period = 1.75f / cadence;
            enemy->amplitude = 52.0f;
            enemy->score_value = 145;
            break;
        case ENEMY_CRYSTAL:
            enemy->vy = 68.0f * speed_scale;
            enemy->radius = 28.0f;
            enemy->hp = enemy->max_hp = 16.0f * health_scale;
            enemy->shot_timer = 1.15f / cadence;
            enemy->shot_period = 1.45f / cadence;
            enemy->amplitude = 48.0f;
            enemy->score_value = 180;
            break;
        case ENEMY_PROTOCOL:
            enemy->vy = 82.0f * speed_scale;
            enemy->radius = 28.0f;
            enemy->hp = enemy->max_hp = 15.0f * health_scale;
            enemy->shot_timer = 1.00f / cadence;
            enemy->shot_period = 1.28f / cadence;
            enemy->amplitude = 42.0f;
            enemy->score_value = 200;
            break;
        case ENEMY_MANTA:
            enemy->vx = event->x < (WINDOW_WIDTH * 0.5f) ? 165.0f * speed_scale : -165.0f * speed_scale;
            enemy->vy = 104.0f * speed_scale;
            enemy->radius = 26.0f;
            enemy->hp = enemy->max_hp = 11.0f * health_scale;
            enemy->shot_timer = 1.18f / cadence;
            enemy->shot_period = 1.55f / cadence;
            enemy->amplitude = 0.0f;
            enemy->score_value = 155;
            break;
        case ENEMY_SENTINEL:
            enemy->vy = 72.0f * speed_scale;
            enemy->radius = 30.0f;
            enemy->hp = enemy->max_hp = 18.0f * health_scale;
            enemy->shot_timer = 0.95f / cadence;
            enemy->shot_period = 1.25f / cadence;
            enemy->amplitude = 58.0f;
            enemy->score_value = 230;
            break;
        case ENEMY_RAZORWING:
            enemy->vx = event->x < (WINDOW_WIDTH * 0.5f) ? 145.0f * speed_scale : -145.0f * speed_scale;
            enemy->vy = 94.0f * speed_scale;
            enemy->radius = 24.0f;
            enemy->hp = enemy->max_hp = 12.5f * health_scale;
            enemy->shot_timer = 1.02f / cadence;
            enemy->shot_period = 1.25f / cadence;
            enemy->amplitude = 76.0f;
            enemy->score_value = 165;
            break;
        case ENEMY_ORBITER:
            enemy->vy = 76.0f * speed_scale;
            enemy->radius = 24.0f;
            enemy->hp = enemy->max_hp = 14.5f * health_scale;
            enemy->shot_timer = 1.10f / cadence;
            enemy->shot_period = 1.40f / cadence;
            enemy->amplitude = 42.0f;
            enemy->score_value = 175;
            break;
        case ENEMY_TENDRIL:
            enemy->vy = 88.0f * speed_scale;
            enemy->radius = 26.0f;
            enemy->hp = enemy->max_hp = 13.0f * health_scale;
            enemy->shot_timer = 1.08f / cadence;
            enemy->shot_period = 1.34f / cadence;
            enemy->amplitude = 68.0f;
            enemy->score_value = 185;
            break;
        case ENEMY_BROODPOD:
            enemy->vy = 70.0f * speed_scale;
            enemy->radius = 28.0f;
            enemy->hp = enemy->max_hp = 16.5f * health_scale;
            enemy->shot_timer = 1.25f / cadence;
            enemy->shot_period = 1.55f / cadence;
            enemy->summon_timer = 2.7f / cadence;
            enemy->amplitude = 40.0f;
            enemy->score_value = 215;
            break;
        case ENEMY_MINI_JELLY:
            enemy->vy = 140.0f * speed_scale;
            enemy->radius = 16.0f;
            enemy->hp = enemy->max_hp = 3.0f * health_scale;
            enemy->shot_timer = 99.0f;
            enemy->shot_period = 99.0f;
            enemy->pattern = PATTERN_STRAIGHT;
            enemy->amplitude = 18.0f;
            enemy->phase_angle = 0.0f;
            enemy->score_value = 45;
            break;
        default:
            break;
    }
}

static Enemy *create_boss(GameState *state, int sector, BossStyle style) {
    Enemy *enemy = spawn_enemy_slot(state);
    float health = (165.0f + (sector * 45.0f)) * difficulty_health_factor(state);

    if (enemy == NULL) {
        return NULL;
    }

    enemy->type = ENEMY_BOSS;
    enemy->boss_style = style;
    enemy->x = WINDOW_WIDTH / 2.0f;
    enemy->y = 120.0f;
    enemy->base_x = WINDOW_WIDTH / 2.0f;
    enemy->radius = style == BOSS_NEBULA_CORE ? 68.0f : 58.0f;
    enemy->hp = enemy->max_hp = style == BOSS_NEBULA_CORE ? 490.0f * difficulty_health_factor(state) : health;
    enemy->pattern = PATTERN_BOSS;
    enemy->amplitude = 120.0f;
    enemy->phase_state = PHASE_NORMAL;
    enemy->score_value = style == BOSS_NEBULA_CORE ? 5000 : 1500;
    enemy->armor = 1.0f;
    enemy->shot_timer = 1.25f / difficulty_fire_rate_factor(state);
    enemy->shot_period = 0.90f / difficulty_fire_rate_factor(state);
    enemy->summon_timer = 3.6f;
    enemy->mode_timer = 3.1f;
    return enemy;
}

void start_next_stage(GameState *state) {
    char buffer[MAX_MESSAGE_SIZE];

    if (state->stage_index >= state->stage_count) {
        state->current_stage = NULL;
        return;
    }

    state->current_stage = &state->stages[state->stage_index++];
    state->current_stage->next_event = 0;
    state->selection_count = 0;
    state->selection_special = false;
    state->stage_time = 0.0f;
    state->stage_graze = 0;
    state->took_hull_damage_stage = false;
    clear_attack_key(state);
    sync_music(state);

    if (state->current_stage->type == STAGE_WAVE) {
        text_valuef(state, buffer, sizeof(buffer), "mensagem.setor_onda", state->current_stage->sector, state->current_stage->number);
        show_message(state, 1.5f, "%s", buffer);
    } else if (state->current_stage->type == STAGE_CHALLENGE) {
        text_valuef(state, buffer, sizeof(buffer), "mensagem.desafio", state->current_stage->sector);
        show_message(state, 1.6f, "%s", buffer);
    } else if (state->current_stage->type == STAGE_BOSS) {
        create_boss(state, state->current_stage->sector, state->current_stage->boss_style);
        text_valuef(state, buffer, sizeof(buffer), "mensagem.chefe", state->current_stage->sector);
        show_message(state, 1.5f, "%s", buffer);
        play_sound_effect(state, SFX_BOSS_ALERT, 0.54f);
    } else {
        create_boss(state, 6, BOSS_NEBULA_CORE);
        show_message(state, 1.8f, "%s", text_value(state, "mensagem.final"));
        play_sound_effect(state, SFX_BOSS_ALERT, 0.58f);
    }
}

void go_to_menu(GameState *state) {
    clear_input(state);
    clear_playfield(state);
    state->attract_mode = false;
    state->current_stage = NULL;
    state->stage_index = 0;
    state->stage_count = 0;
    state->selection_count = 0;
    state->selection_special = false;
    state->message[0] = '\0';
    state->message_time = 0.0f;
    state->menu_idle_time = 0.0f;
    state->menu_panel = MENU_PANEL_MAIN;
    state->menu_index = 0;
    state->konami_progress = 0;
    GameState_set_status(state, STATUS_MENU);
    sync_music(state);
}

void begin_run(GameState *state, bool attract_mode) {
    reset_campaign(state);
    state->attract_mode = attract_mode;
    state->menu_idle_time = 0.0f;
    state->menu_panel = MENU_PANEL_MAIN;
    state->menu_index = 0;
    state->attract_decision_time = 0.0f;
    state->attract_target_x = WINDOW_WIDTH * 0.5f;
    state->attract_target_y = 640.0f;
    start_next_stage(state);
    if (attract_mode) {
        show_message(state, 1.4f, "%s", text_value(state, "menu.demo"));
    }
}

static void choose_distinct_upgrades(GameState *state, const UpgradeMetadata *pool, int pool_count, int amount) {
    int indexes[16];

    for (int i = 0; i < pool_count; ++i) {
        indexes[i] = i;
    }
    for (int i = pool_count - 1; i > 0; --i) {
        int j = rand_int(i + 1);
        META_SWAP(int, indexes[i], indexes[j]);
    }

    state->selection_count = amount < pool_count ? amount : pool_count;
    for (int i = 0; i < state->selection_count; ++i) {
        state->selection[i] = pool[indexes[i]];
    }
}

static void prepare_upgrade_selection(GameState *state, bool special) {
    if (state->attract_mode) {
        choose_distinct_upgrades(
            state,
            special ? SPECIAL_UPGRADES : NORMAL_UPGRADES,
            special ? SPECIAL_UPGRADE_COUNT : NORMAL_UPGRADE_COUNT,
            special ? 2 : 3
        );
        apply_upgrade(state, state->selection[rand_int(state->selection_count)]);
        return;
    }

    reset_combo(state);
    GameState_set_status(state, STATUS_SELECTION);
    state->selection_special = special;
    memset(state->fragments, 0, sizeof(state->fragments));
    memset(state->enemy_bullets, 0, sizeof(state->enemy_bullets));
    memset(state->player_bullets, 0, sizeof(state->player_bullets));
    choose_distinct_upgrades(
        state,
        special ? SPECIAL_UPGRADES : NORMAL_UPGRADES,
        special ? SPECIAL_UPGRADE_COUNT : NORMAL_UPGRADE_COUNT,
        special ? 2 : 3
    );
}

void apply_upgrade(GameState *state, UpgradeMetadata upgrade) {
    Player *player = &state->player;
    float interval_floor = player->laser ? 0.045f : 0.075f;

    play_sound_effect(state, SFX_UPGRADE_SELECT, 0.50f);

    if (player->history_count < MAX_PLAYER_HISTORY) {
        player->history[player->history_count++] = upgrade.id;
    }

    switch (upgrade.id) {
        case UPGRADE_DUAL_CANNON:
            player->dual_cannon = true;
            player->damage += 0.15f;
            player->shot_interval = fmaxf(interval_floor, 0.97f * player->shot_interval);
            break;
        case UPGRADE_TRIPLE_SPREAD:
            if (player->spread_level < 2) {
                player->spread_level += 1;
            } else {
                player->damage += 0.35f;
            }
            player->shot_interval = fmaxf(interval_floor, 0.98f * player->shot_interval);
            break;
        case UPGRADE_CONTINUOUS_LASER:
            player->laser = true;
            player->damage += 0.18f;
            player->shot_interval = fmaxf(0.055f, 0.72f * player->shot_interval);
            add_burst_charge(player, 8.0f);
            break;
        case UPGRADE_FIRE_RATE:
            player->shot_interval = fmaxf(interval_floor, 0.80f * player->shot_interval);
            break;
        case UPGRADE_TRACTOR_BEAM:
            player->tractor_beam = true;
            player->pickup_radius = fmaxf(player->pickup_radius, 176.0f);
            add_burst_charge(player, 10.0f);
            break;
        case UPGRADE_CRITICAL_DAMAGE:
            player->crit_chance = fminf(0.45f, player->crit_chance + 0.08f);
            player->crit_multiplier = fminf(4.0f, player->crit_multiplier + 0.20f);
            break;
        case UPGRADE_PLASMA_BOMB:
            player->plasma = true;
            player->plasma_radius = fmaxf(48.0f, 16.0f + player->plasma_radius);
            add_burst_charge(player, 8.0f);
            break;
        case UPGRADE_AUTOSEEK:
            player->homing_every = player->homing_every == 0 ? 4 :
                                   (player->homing_every == 4 ? 3 :
                                   (player->homing_every == 3 ? 2 : 2));
            break;
        case UPGRADE_ELECTRIC_CHAIN:
            player->chain = true;
            player->damage += 0.30f;
            break;
        case UPGRADE_ICE_FIELD:
            player->ice = true;
            restore_barrier(player, 1);
            break;
        case UPGRADE_PLASMA_MIRROR:
            player->ricochets = player->ricochets < 2 ? 2 : player->ricochets + 1;
            restore_barrier(player, 1);
            break;
        case UPGRADE_OVERCHARGED_CORE:
            player->burst_power += 16.0f;
            player->burst_charge_max = fmaxf(76.0f, player->burst_charge_max - 8.0f);
            add_burst_charge(player, 20.0f);
            break;
        case UPGRADE_TWIN_LANCE:
            player->twin_lance = true;
            player->damage += 0.25f;
            break;
        case UPGRADE_SCATTER_MINES:
            player->scatter_mines = true;
            player->mine_timer = 0.0f;
            break;
        case UPGRADE_FROST_LANCE:
            player->frost_lance = true;
            player->ice = true;
            player->damage += 0.15f;
            break;
        case UPGRADE_PRISM_CORE:
            player->lives += 1;
            player->barrier_max += 1;
            refill_barrier(player);
            break;
        case UPGRADE_SINGULARITY_DRIVE:
            player->burst_charge_max = fmaxf(64.0f, player->burst_charge_max - 20.0f);
            player->burst_power += 12.0f;
            add_burst_charge(player, 35.0f);
            break;
        case UPGRADE_PHASE_ASSIST:
            player->speed += 45.0f;
            player->dodge_cooldown = fmaxf(0.80f, player->dodge_cooldown - 0.40f);
            if (player->tractor_beam) {
                player->pickup_radius += 28.0f;
            }
            break;
        case UPGRADE_IONIC_MESH:
            player->damage += 1.25f;
            player->shot_interval = fmaxf(player->laser ? 0.045f : 0.072f, 0.88f * player->shot_interval);
            restore_barrier(player, 1);
            break;
    }

    GameState_set_status(state, STATUS_PLAYING);
    start_next_stage(state);
}

void reset_campaign(GameState *state) {
    clear_input(state);
    reset_game_arrays(state);
    state->player = make_player(state);
    build_campaign(state);
    GameState_set_status(state, STATUS_PLAYING);
    state->selection_count = 0;
    state->selection_special = false;
    state->score = 0;
    state->kills = 0;
    state->stages_cleared = 0;
    state->message[0] = '\0';
    state->message_time = 0.0f;
    state->combo = 0;
    state->combo_timer = 0.0f;
    state->best_combo = 0;
    state->new_record = false;
    state->final_score_recorded = false;
    state->run_credits_earned = 0;
    state->run_credits_awarded = false;
    state->next_extend_score = 20000;
    state->fragments_collected_run = 0;
    state->graze_count = 0;
    state->stage_graze = 0;
    state->graze_multiplier = 1.0f;
    state->took_hull_damage_stage = false;
    clear_attack_key(state);
    state->run_time = 0.0f;
    state->stage_time = 0.0f;
}

static void damage_player(GameState *state) {
    Player *player = &state->player;

    if (player->invuln > 0.0f) {
        return;
    }

    if (player->barrier > 0) {
        player->barrier -= 1;
        player->invuln = 0.85f;
        add_burst_charge(player, 10.0f);
        create_particles(state, player->x, player->y, 110, 255, 255, 22);
        play_sound_effect(state, SFX_PLAYER_DAMAGE, 0.30f);
        return;
    }

    reset_combo(state);
    state->took_hull_damage_stage = true;
    player->invuln = 1.0f;
    create_particles(state, player->x, player->y, 255, 200, 120, 26);
    play_sound_effect(state, SFX_PLAYER_DAMAGE, 0.52f);

    player->lives -= 1;
    memset(state->enemy_bullets, 0, sizeof(state->enemy_bullets));
    if (player->lives > 0) {
        refill_barrier(player);
        player->x = WINDOW_WIDTH / 2.0f;
        player->y = 700.0f;
        player->invuln = 2.2f;
        add_burst_charge(player, 22.0f);
    } else {
        finish_run(state, STATUS_GAME_OVER);
    }
}

void use_burst(GameState *state) {
    Player *player = &state->player;

    if (GameState_get_status(state) != STATUS_PLAYING || player->burst_charge < player->burst_charge_max) {
        return;
    }

    player->burst_charge = 0.0f;
    player->invuln = fmaxf(player->invuln, 1.4f);
    memset(state->enemy_bullets, 0, sizeof(state->enemy_bullets));
    show_message(state, 0.8f, "%s", text_value(state, "mensagem.burst"));
    create_particles(state, player->x, player->y, 120, 255, 255, 60);
    play_sound_effect(state, SFX_CORE_BURST, 0.78f);

    /* Expanding shockwave ring */
    int ring = 40;
    for (int s = 0; s < ring; ++s) {
        Particle *p = spawn_particle_slot(state);
        if (p == NULL) break;
        float t = (float) s / (float) ring * (float) (M_PI * 2.0);
        p->x = player->x;
        p->y = player->y;
        p->vx = cosf(t) * 360.0f;
        p->vy = sinf(t) * 360.0f;
        p->life = p->max_life = 0.55f;
        p->size = 5.0f;
        p->r = 200; p->g = 240; p->b = 255;
    }

    for (int i = 0; i < MAX_ENEMIES; ++i) {
        if (state->enemies[i].active) {
            damage_enemy(state, &state->enemies[i], player->burst_power * 1.25f);
        }
    }
}

static float player_screen_pad(const Player *player) {
    /* Match the rendered 112px ship sprite at the in-game draw scale. */
    return fmaxf(player->radius, 48.0f);
}

static float enemy_screen_pad(const Enemy *enemy) {
    /* Enemy sprites are wider than their hit radii, especially the bosses. */
    float visual_pad = enemy->boss_style != BOSS_NONE ? 104.0f : 41.0f;
    return fmaxf(enemy->radius, visual_pad);
}

static void clamp_player_to_bounds(Player *player) {
    float pad = player_screen_pad(player);

    player->x = clampf(player->x, pad, WINDOW_WIDTH - pad);
    player->y = clampf(player->y, pad, WINDOW_HEIGHT - pad);
}

static void clamp_enemy_to_bounds(Enemy *enemy) {
    float pad = enemy_screen_pad(enemy);

    if (enemy->x < pad) {
        enemy->x = pad;
        if (enemy->vx < 0.0f) {
            enemy->vx = -enemy->vx;
        }
    } else if (enemy->x > WINDOW_WIDTH - pad) {
        enemy->x = WINDOW_WIDTH - pad;
        if (enemy->vx > 0.0f) {
            enemy->vx = -enemy->vx;
        }
    }

    if (enemy->y < pad) {
        enemy->y = pad;
        if (enemy->vy < 0.0f) {
            enemy->vy = 0.0f;
        }
    }
}

void trigger_dodge(GameState *state) {
    float dx, dy;
    Player *player = &state->player;
    float dodge_distance = player->dodge_distance > 0.0f ? player->dodge_distance : 104.0f;

    if (GameState_get_status(state) != STATUS_PLAYING || player->dodge_timer > 0.0f) {
        return;
    }

    normalize_vector(
        (state->input.right ? 1.0f : 0.0f) + (state->input.left ? -1.0f : 0.0f),
        (state->input.down ? 1.0f : 0.0f) + (state->input.up ? -1.0f : 0.0f),
        &dx, &dy
    );

    if (dx == 0.0f && dy == 0.0f) {
        dy = -1.0f;
    }

    player->x += dx * dodge_distance;
    player->y += dy * dodge_distance;
    clamp_player_to_bounds(player);
    player->dodge_timer = player->dodge_cooldown;
    player->invuln = 0.40f;
    create_particles(state, player->x, player->y, 170, 255, 255, 16);
    play_sound_effect(state, SFX_PLAYER_DODGE, 0.44f);
}

static void add_player_shot(GameState *state, const Player *player, float offset_x, float angle, bool homing, float damage_scale) {
    Bullet *bullet = spawn_bullet(state->player_bullets, MAX_PLAYER_BULLETS);
    float speed = homing ? 430.0f : 720.0f;
    float crit_roll = randf_range(0.0f, 1.0f);

    if (bullet == NULL) {
        return;
    }

    bullet->x = player->x + offset_x;
    bullet->y = player->y - 34.0f;
    bullet->vx = sinf(angle) * speed;
    bullet->vy = -(cosf(angle) * speed);
    bullet->radius = homing ? 12.0f : 9.0f;
    bullet->damage = crit_roll < player->crit_chance
        ? (player->damage * player->crit_multiplier * damage_scale)
        : (player->damage * damage_scale);
    bullet->ttl = homing ? 5.2f : 2.0f;
    bullet->friendly = true;
    bullet->homing = homing;
    bullet->plasma_radius = player->plasma ? fmaxf(36.0f, player->plasma_radius) : 0.0f;
    bullet->chain = player->chain;
    bullet->ice = player->ice;
    bullet->ricochets = player->ricochets;
    bullet->pierce_remaining = player->twin_lance ? 3 : 0;
}

static int collect_player_mounts(const Player *player, bool focused, float *offsets, float *angles) {
    float angle_scale = focused ? 0.38f : 1.0f;
    float offset_scale = focused ? 0.74f : 1.0f;
    int count = 0;

    offsets[count] = 0.0f;
    angles[count++] = 0.0f;

    if (player->dual_cannon) {
        offsets[count] = -14.0f * offset_scale;
        angles[count++] = 0.0f;
        offsets[count] = 14.0f * offset_scale;
        angles[count++] = 0.0f;
    }
    if (player->spread_level >= 1) {
        offsets[count] = -10.0f * offset_scale;
        angles[count++] = -0.18f * angle_scale;
        offsets[count] = 10.0f * offset_scale;
        angles[count++] = 0.18f * angle_scale;
    }
    if (player->spread_level >= 2) {
        offsets[count] = -18.0f * offset_scale;
        angles[count++] = -0.32f * angle_scale;
        offsets[count] = 18.0f * offset_scale;
        angles[count++] = 0.32f * angle_scale;
    }

    return count;
}

static void fire_player_laser(GameState *state, bool focused) {
    Player *player = &state->player;
    Bullet effect;
    float offsets[7];
    float angles[7];
    float beam_width = focused ? 14.0f : 19.0f;
    float damage_scale = focused ? 1.08f : 0.88f;
    int count = collect_player_mounts(player, focused, offsets, angles);

    memset(&effect, 0, sizeof(effect));
    effect.damage = player->damage * damage_scale;
    effect.plasma_radius = player->plasma ? fmaxf(28.0f, player->plasma_radius * 0.65f) : 0.0f;
    effect.chain = player->chain;
    effect.ice = player->ice;
    player->laser_flash = 0.14f;

    for (int enemy_index = 0; enemy_index < MAX_ENEMIES; ++enemy_index) {
        Enemy *enemy = &state->enemies[enemy_index];
        float best_distance = 1e30f;

        if (!enemy->active || enemy->y > player->y + enemy->radius) {
            continue;
        }

        for (int mount_index = 0; mount_index < count; ++mount_index) {
            float distance = fabsf(enemy->x - (player->x + offsets[mount_index]));
            if (distance < best_distance) {
                best_distance = distance;
            }
        }

        if (best_distance <= enemy->radius + beam_width) {
            effect.x = enemy->x;
            effect.y = enemy->y;
            damage_enemy(state, enemy, effect.damage);
            if (enemy->active) {
                create_particles(state, enemy->x, enemy->y, 150, 245, 255, enemy->boss_style != BOSS_NONE ? 4 : 2);
                apply_secondary_effects(state, enemy, &effect);
            }
        }
    }

    if (player->homing_every > 0 && (player->shot_counter % player->homing_every) == 0) {
        add_player_shot(state, player, 0.0f, 0.0f, true, focused ? 1.05f : 0.95f);
    }
}

static void fire_player_weapons(GameState *state) {
    Player *player = &state->player;
    bool focused = state->input.focus && !state->attract_mode;
    float offsets[7];
    float angles[7];
    float damage_scale = focused ? 1.18f : 1.0f;
    int count = collect_player_mounts(player, focused, offsets, angles);

    play_sound_effect(state, SFX_PLAYER_SHOT, player->laser ? 0.26f : 0.38f);

    if (player->laser) {
        fire_player_laser(state, focused);
        return;
    }

    for (int i = 0; i < count; ++i) {
        add_player_shot(state, player, offsets[i], angles[i], false, damage_scale);
    }

    if (player->homing_every > 0 && (player->shot_counter % player->homing_every) == 0) {
        add_player_shot(state, player, 0.0f, 0.0f, true, focused ? 1.10f : 1.0f);
    }
}

static void update_attract_ai(GameState *state, float dt, float *dx, float *dy) {
    Player *player = &state->player;
    Enemy *target = nearest_enemy(state, player->x, player->y, NULL);
    float move_x = 0.0f;
    float move_y = 0.0f;

    state->attract_decision_time -= dt;
    if (state->attract_decision_time <= 0.0f) {
        state->attract_decision_time = 0.22f;
        state->attract_target_x = target != NULL ? clampf(target->x, 64.0f, WINDOW_WIDTH - 64.0f) : (WINDOW_WIDTH * 0.5f);
        state->attract_target_y = target != NULL && target->y > 180.0f ? 668.0f : 628.0f;
    }

    for (int i = 0; i < MAX_ENEMY_BULLETS; ++i) {
        Bullet *bullet = &state->enemy_bullets[i];
        if (!bullet->active) {
            continue;
        }
        if (fabsf(bullet->x - player->x) < 26.0f && bullet->y < player->y && bullet->y > player->y - 180.0f) {
            move_x += bullet->x < player->x ? 1.2f : -1.2f;
            move_y += 0.5f;
        }
    }

    move_x += clampf((state->attract_target_x - player->x) / 80.0f, -1.0f, 1.0f);
    move_y += clampf((state->attract_target_y - player->y) / 90.0f, -0.8f, 0.8f);
    normalize_vector(move_x, move_y, dx, dy);
}

static void update_player(GameState *state, float dt) {
    Player *player = &state->player;
    float dx, dy;
    float speed_scale = 1.0f;

    player->shot_timer = fmaxf(0.0f, player->shot_timer - dt);
    player->dodge_timer = fmaxf(0.0f, player->dodge_timer - dt);
    player->invuln = fmaxf(0.0f, player->invuln - dt);
    player->laser_flash = fmaxf(0.0f, player->laser_flash - (dt * 1.8f));

    if (GameState_get_status(state) != STATUS_PLAYING) {
        return;
    }

    if (state->attract_mode) {
        update_attract_ai(state, dt, &dx, &dy);
    } else {
        if (state->input.focus) {
            speed_scale = player->focus_speed_scale;
        }
        normalize_vector(
            (state->input.right ? 1.0f : 0.0f) + (state->input.left ? -1.0f : 0.0f),
            (state->input.down ? 1.0f : 0.0f) + (state->input.up ? -1.0f : 0.0f),
            &dx, &dy
        );
    }

    player->x += dx * player->speed * speed_scale * dt;
    player->y += dy * player->speed * speed_scale * dt;
    clamp_player_to_bounds(player);

    if ((state->input.fire || state->attract_mode) && player->shot_timer <= 0.0f) {
        player->shot_timer = player->shot_interval;
        player->shot_counter += 1;
        fire_player_weapons(state);
    }

    if (player->scatter_mines) {
        player->mine_timer -= dt;
        if (player->mine_timer <= 0.0f) {
            player->mine_timer = 1.40f;
            for (int side = -1; side <= 1; side += 2) {
                Bullet *mine = spawn_bullet(state->player_bullets, MAX_PLAYER_BULLETS);
                if (mine == NULL) break;
                mine->x = player->x + (float) side * 22.0f;
                mine->y = player->y - 6.0f;
                mine->vx = (float) side * 80.0f;
                mine->vy = -160.0f;
                mine->radius = 10.0f;
                mine->damage = player->damage * 1.4f;
                mine->ttl = 3.6f;
                mine->friendly = true;
                mine->plasma_radius = 64.0f;
                mine->style = BULLET_STYLE_CORE;
            }
        }
    }
}

static void update_bullets(GameState *state, Bullet *pool, int count, float dt, bool friendly) {
    for (int i = 0; i < count; ++i) {
        Bullet *bullet = &pool[i];

        if (!bullet->active) {
            continue;
        }

        if (friendly && bullet->homing) {
            Enemy *target = nearest_enemy(state, bullet->x, bullet->y, NULL);
            if (target != NULL) {
                float dx, dy;
                direction_to(bullet->x, bullet->y, target->x, target->y, &dx, &dy);
                bullet->vx = lerpf(bullet->vx, dx * 420.0f, 0.08f);
                bullet->vy = lerpf(bullet->vy, dy * 420.0f, 0.08f);
            }
        }

        /* Per-boss-style enemy bullet mechanics + trails */
        if (!friendly) {
            Player *pl = &state->player;
            switch (bullet->style) {
                case BULLET_STYLE_JELLY:
                    /* Magenta drip trail */
                    if ((((int) lroundf(state->total_time * 20.0f)) % 2) == 0) {
                        Particle *p = spawn_particle_slot(state);
                        if (p != NULL) {
                            p->x = bullet->x; p->y = bullet->y;
                            p->vx = randf_range(-10.0f, 10.0f);
                            p->vy = randf_range(20.0f, 60.0f);
                            p->life = p->max_life = 0.35f;
                            p->size = 3.0f;
                            p->r = 220; p->g = 80; p->b = 180;
                        }
                    }
                    break;
                case BULLET_STYLE_VORTEX:
                {
                    /* Pulls player slightly toward bullet when close */
                    float d = distancef(bullet->x, bullet->y, pl->x, pl->y);
                    if (d < 90.0f && d > 4.0f) {
                        float pdx, pdy;
                        direction_to(pl->x, pl->y, bullet->x, bullet->y, &pdx, &pdy);
                        pl->x += pdx * 18.0f * dt;
                        pl->y += pdy * 18.0f * dt;
                        clamp_player_to_bounds(pl);
                    }
                    Particle *p = spawn_particle_slot(state);
                    if (p != NULL) {
                        p->x = bullet->x; p->y = bullet->y;
                        p->vx = -bullet->vx * 0.15f;
                        p->vy = -bullet->vy * 0.15f;
                        p->life = p->max_life = 0.30f;
                        p->size = 3.0f;
                        p->r = 160; p->g = 255; p->b = 220;
                    }
                    break;
                }
                case BULLET_STYLE_BROOD:
                {
                    /* Amber sparks */
                    Particle *p = spawn_particle_slot(state);
                    if (p != NULL) {
                        p->x = bullet->x; p->y = bullet->y;
                        p->vx = randf_range(-30.0f, 30.0f);
                        p->vy = randf_range(-30.0f, 30.0f);
                        p->life = p->max_life = 0.28f;
                        p->size = 2.5f;
                        p->r = 255; p->g = 200; p->b = 100;
                    }
                    break;
                }
                case BULLET_STYLE_CRYSTAL:
                {
                    /* White flicker trail */
                    if ((((int) lroundf(state->total_time * 24.0f)) % 2) == 0) {
                        Particle *p = spawn_particle_slot(state);
                        if (p != NULL) {
                            p->x = bullet->x; p->y = bullet->y;
                            p->vx = 0.0f; p->vy = 0.0f;
                            p->life = p->max_life = 0.20f;
                            p->size = 3.0f;
                            p->r = 220; p->g = 240; p->b = 255;
                        }
                    }
                    break;
                }
                case BULLET_STYLE_PROTOCOL:
                {
                    /* Accelerates over lifetime */
                    bullet->vx *= 1.0f + (dt * 0.40f);
                    bullet->vy *= 1.0f + (dt * 0.40f);
                    break;
                }
                case BULLET_STYLE_CORE:
                {
                    /* Lavender wobble */
                    float wobble = sinf(state->total_time * 8.0f + bullet->ttl * 2.0f) * 30.0f * dt;
                    bullet->x += wobble;
                    Particle *p = spawn_particle_slot(state);
                    if (p != NULL) {
                        p->x = bullet->x; p->y = bullet->y;
                        p->vx = 0.0f; p->vy = 0.0f;
                        p->life = p->max_life = 0.25f;
                        p->size = 3.0f;
                        p->r = 200; p->g = 140; p->b = 255;
                    }
                    break;
                }
                default:
                    break;
            }
        }

        bullet->x += bullet->vx * dt;
        bullet->y += bullet->vy * dt;
        bullet->ttl -= dt;

        if (!friendly && !bullet->grazed && state->player.invuln <= 0.0f && GameState_get_status(state) == STATUS_PLAYING) {
            float graze_radius = bullet->radius + state->player.radius + (state->input.focus ? 16.0f : 12.0f);
            float hit_radius = bullet->radius + state->player.radius;
            float distance_sq = sqr_distance(bullet->x, bullet->y, state->player.x, state->player.y);

            if (distance_sq < graze_radius * graze_radius && distance_sq > hit_radius * hit_radius) {
                register_graze(state, bullet);
            }
        }

        if (friendly) {
            if (bullet->x < 4.0f && bullet->ricochets > 0) {
                bullet->x = 4.0f;
                bullet->vx = fabsf(bullet->vx);
                bullet->ricochets -= 1;
            } else if (bullet->x > WINDOW_WIDTH - 4.0f && bullet->ricochets > 0) {
                bullet->x = WINDOW_WIDTH - 4.0f;
                bullet->vx = -fabsf(bullet->vx);
                bullet->ricochets -= 1;
            }
        }

        if (bullet->ttl <= 0.0f ||
            bullet->y < -60.0f ||
            bullet->y > WINDOW_HEIGHT + 60.0f ||
            bullet->x < -40.0f ||
            bullet->x > WINDOW_WIDTH + 40.0f) {
            bullet->active = false;
        }
    }
}

static void update_particles(GameState *state, float dt) {
    for (int i = 0; i < MAX_PARTICLES; ++i) {
        Particle *particle = &state->particles[i];
        if (!particle->active) {
            continue;
        }
        particle->x += particle->vx * dt;
        particle->y += particle->vy * dt;
        particle->vx *= 1.0f - (dt * 2.1f);
        particle->vy = (particle->vy * (1.0f - (dt * 1.8f))) + (10.0f * dt);
        particle->life -= dt;
        if (particle->life <= 0.0f) {
            particle->active = false;
        }
    }
}

static void update_fragments(GameState *state, float dt) {
    for (int i = 0; i < MAX_FRAGMENTS; ++i) {
        Fragment *fragment = &state->fragments[i];
        float dx;
        float dy;
        float distance;
        float magnet_radius;

        if (!fragment->active) {
            continue;
        }

        dx = state->player.x - fragment->x;
        dy = state->player.y - fragment->y;
        distance = distancef(fragment->x, fragment->y, state->player.x, state->player.y);
        magnet_radius = state->player.tractor_beam
            ? state->player.pickup_radius + (fragment->kind == FRAGMENT_REPAIR ? 32.0f : 0.0f)
            : 0.0f;

        if (state->player.tractor_beam && distance < magnet_radius) {
            float dir_x;
            float dir_y;
            float target_speed = fragment->kind == FRAGMENT_REPAIR ? 360.0f : 320.0f;

            normalize_vector(dx, dy, &dir_x, &dir_y);
            fragment->vx = lerpf(fragment->vx, dir_x * target_speed, fminf(1.0f, dt * 7.0f));
            fragment->vy = lerpf(fragment->vy, dir_y * target_speed, fminf(1.0f, dt * 7.0f));
        } else {
            fragment->vx *= 1.0f - fminf(0.95f, dt * 1.8f);
        }

        fragment->x += fragment->vx * dt;
        fragment->y += fragment->vy * dt;
        fragment->ttl -= dt;

        distance = distancef(fragment->x, fragment->y, state->player.x, state->player.y);
        if (distance < fragment->radius + state->player.radius) {
            int barrier_before = state->player.barrier;

            state->fragments_collected_run += 1;
            if (state->fragments_collected_run >= 50) {
                unlock_achievement(state, ACH_COLLECTOR);
            }
            if (fragment->kind == FRAGMENT_REPAIR) {
                restore_barrier(&state->player, 1);
                add_burst_charge(&state->player, state->player.barrier > barrier_before ? 12.0f : 20.0f);
                create_particles(state, fragment->x, fragment->y, 130, 255, 180, 10);
                play_sound_effect(state, SFX_PICKUP_REPAIR, 0.38f);
            } else {
                add_burst_charge(&state->player, fragment->value);
                create_particles(state, fragment->x, fragment->y, 120, 255, 245, 8);
                play_sound_effect(state, SFX_PICKUP_ENERGY, 0.28f);
            }
            fragment->ttl = -1.0f;
        }
        if (fragment->ttl <= 0.0f ||
            fragment->y >= WINDOW_HEIGHT + 40.0f ||
            fragment->x <= -40.0f ||
            fragment->x >= WINDOW_WIDTH + 40.0f) {
            fragment->active = false;
        }
    }
}

static void update_normal_enemy(GameState *state, Enemy *enemy, float dt) {
    Player *player = &state->player;
    int sector = state->current_stage != NULL ? state->current_stage->sector : 1;
    float speed_scale = enemy->slow_timer > 0.0f ? 0.56f : 1.0f;

    enemy->slow_timer = fmaxf(0.0f, enemy->slow_timer - dt);
    enemy->summon_timer -= dt;
    enemy->age += dt;

    switch (enemy->pattern) {
        case PATTERN_STRAIGHT:
            enemy->y += enemy->vy * dt * speed_scale;
            break;
        case PATTERN_SINE_LEFT:
            enemy->y += enemy->vy * dt * speed_scale;
            enemy->x = enemy->base_x + (enemy->amplitude * sinf(enemy->phase_angle + (enemy->age * 2.1f)));
            break;
        case PATTERN_SINE_RIGHT:
            enemy->y += enemy->vy * dt * speed_scale;
            enemy->x = enemy->base_x + (enemy->amplitude * cosf(enemy->phase_angle + (enemy->age * 2.1f)));
            break;
        case PATTERN_TRACKER:
            enemy->y += enemy->vy * dt * 0.72f * speed_scale;
            enemy->x += (player->x - enemy->x) * dt * 1.2f;
            break;
        case PATTERN_HOVER:
            if (enemy->y < 150.0f) {
                enemy->y += enemy->vy * dt * speed_scale;
            } else {
                enemy->y += sinf(enemy->age * 1.6f) * 22.0f * dt;
                enemy->x = enemy->base_x + (enemy->amplitude * sinf(enemy->phase_angle + (enemy->age * 1.35f)));
            }
            break;
        case PATTERN_DIVE:
            if (enemy->age < 0.8f) {
                enemy->y += 65.0f * dt;
            } else {
                enemy->y += 210.0f * dt * speed_scale;
                enemy->x += (player->x - enemy->x) * dt * 1.6f;
            }
            break;
        case PATTERN_SWEEP:
        {
            float side_pad = enemy_screen_pad(enemy);

            enemy->x += enemy->vx * dt * speed_scale;
            enemy->y += enemy->vy * dt * 0.60f * speed_scale;
            if (enemy->x < side_pad) {
                enemy->x = side_pad;
                enemy->vx = fabsf(enemy->vx);
            } else if (enemy->x > WINDOW_WIDTH - side_pad) {
                enemy->x = WINDOW_WIDTH - side_pad;
                enemy->vx = -fabsf(enemy->vx);
            }
            break;
        }
        case PATTERN_SENTRY:
            if (enemy->y < 142.0f) {
                enemy->y += enemy->vy * dt * speed_scale;
            } else {
                enemy->x = enemy->base_x + (enemy->amplitude * sinf(enemy->phase_angle + (enemy->age * 1.10f)));
                enemy->y += sinf(enemy->age * 1.4f) * 10.0f * dt;
            }
            break;
        case PATTERN_ZIGZAG:
            enemy->y += enemy->vy * dt * 0.85f * speed_scale;
            enemy->x = enemy->base_x + (enemy->amplitude * asinf(sinf(enemy->phase_angle + (enemy->age * 3.6f))) * 0.65f);
            break;
        case PATTERN_ORBIT:
            if (enemy->y < 160.0f) {
                enemy->y += enemy->vy * dt * speed_scale;
            } else {
                enemy->x = enemy->base_x + cosf(enemy->phase_angle + enemy->age * 1.9f) * enemy->amplitude;
                enemy->y = 166.0f + sinf(enemy->phase_angle + enemy->age * 1.9f) * (enemy->amplitude * 0.46f);
            }
            break;
        default:
            break;
    }

    enemy->shot_timer -= dt;
    if (enemy->shot_timer > 0.0f) {
        return;
    }

    float ex = enemy->x, ey = enemy->y;
    float px = player->x, py = player->y;
    float dxn, dyn, aim;
    direction_to(ex, ey, px, py, &dxn, &dyn);
    aim = atan2f(dxn, dyn);

    switch (enemy->type) {
        case ENEMY_JELLY:
            /* Slow aimed jelly bullet — readable telegraph */
            spawn_styled_enemy_bullet(state, ex, ey, 180.0f, aim, 1.0f, BULLET_STYLE_JELLY, 11.0f, 7.0f);
            break;
        case ENEMY_SPORE:
            /* Radial ring — not aimed, blooms outward */
            spawn_styled_gap_ring(state, ex, ey, 150.0f, 8, enemy->age * 0.4f, 0.0f, 0.0f, 1.0f, BULLET_STYLE_BROOD, 9.0f, 6.5f);
            break;
        case ENEMY_LARVA:
            /* Aimed twin pulse */
            spawn_styled_enemy_bullet(state, ex - 8.0f, ey, 240.0f, aim, 1.0f, BULLET_STYLE_GENERIC, 8.0f, 5.5f);
            spawn_styled_enemy_bullet(state, ex + 8.0f, ey, 240.0f, aim, 1.0f, BULLET_STYLE_GENERIC, 8.0f, 5.5f);
            break;
        case ENEMY_MEDUSA:
            /* Wide aimed 5-fan */
            spawn_styled_aimed_fan(state, ex, ey, px, py, 170.0f, 1.05f, 5, 1.0f, BULLET_STYLE_GENERIC, 9.0f, 6.0f);
            break;
        case ENEMY_CRYSTAL:
            /* Rotating cross — 4 bullets, rotation per shot */
            for (int k = 0; k < 4; ++k) {
                spawn_styled_enemy_bullet(state, ex, ey, 150.0f,
                    enemy->spread_angle + (float) k * (float) (M_PI * 0.5),
                    1.0f, BULLET_STYLE_CRYSTAL, 9.0f, 7.0f);
            }
            enemy->spread_angle += 0.40f;
            break;
        case ENEMY_PROTOCOL:
            /* Aimed triple burst (3 bullets stacked tight) */
            spawn_styled_enemy_bullet(state, ex, ey, 260.0f, aim - 0.06f, 1.0f, BULLET_STYLE_PROTOCOL, 8.0f, 5.0f);
            spawn_styled_enemy_bullet(state, ex, ey, 280.0f, aim,         1.0f, BULLET_STYLE_PROTOCOL, 8.0f, 5.0f);
            spawn_styled_enemy_bullet(state, ex, ey, 260.0f, aim + 0.06f, 1.0f, BULLET_STYLE_PROTOCOL, 8.0f, 5.0f);
            break;
        case ENEMY_MANTA:
            /* Wide aimed 5-fan, faster bullets */
            spawn_styled_aimed_fan(state, ex, ey, px, py, 210.0f, 1.30f, 5, 1.0f, BULLET_STYLE_GENERIC, 9.0f, 5.5f);
            break;
        case ENEMY_SENTINEL:
            /* Sniper: single fast aimed shot */
            spawn_styled_enemy_bullet(state, ex, ey, 360.0f, aim, 1.0f, BULLET_STYLE_PROTOCOL, 7.0f, 4.5f);
            break;
        case ENEMY_RAZORWING:
            /* Twin side-bullets bracketing the player */
            spawn_styled_enemy_bullet(state, ex, ey, 230.0f, aim - 0.32f, 1.0f, BULLET_STYLE_GENERIC, 9.0f, 5.5f);
            spawn_styled_enemy_bullet(state, ex, ey, 230.0f, aim + 0.32f, 1.0f, BULLET_STYLE_GENERIC, 9.0f, 5.5f);
            break;
        case ENEMY_ORBITER:
            /* Slow spiral — 2 opposing bullets, rotation per shot */
            spawn_styled_enemy_bullet(state, ex, ey, 170.0f,
                enemy->spread_angle, 1.0f, BULLET_STYLE_CRYSTAL, 8.0f, 6.5f);
            spawn_styled_enemy_bullet(state, ex, ey, 170.0f,
                enemy->spread_angle + (float) M_PI, 1.0f, BULLET_STYLE_CRYSTAL, 8.0f, 6.5f);
            enemy->spread_angle += 0.45f;
            break;
        case ENEMY_TENDRIL:
            /* Slow aimed wave: 3 bullets, staggered speeds */
            spawn_styled_enemy_bullet(state, ex, ey, 150.0f, aim,         1.0f, BULLET_STYLE_JELLY, 10.0f, 8.0f);
            spawn_styled_enemy_bullet(state, ex, ey, 175.0f, aim - 0.10f, 1.0f, BULLET_STYLE_JELLY, 10.0f, 7.5f);
            spawn_styled_enemy_bullet(state, ex, ey, 175.0f, aim + 0.10f, 1.0f, BULLET_STYLE_JELLY, 10.0f, 7.5f);
            break;
        case ENEMY_BROODPOD:
            /* Aimed wide scatter + periodic summon */
            spawn_styled_aimed_fan(state, ex, ey, px, py, 185.0f, 1.50f, 5, 1.0f, BULLET_STYLE_BROOD, 10.0f, 6.0f);
            if (enemy->summon_timer <= 0.0f) {
                const float positions[] = { -20.0f, 20.0f };
                enemy->summon_timer = 3.20f / difficulty_fire_rate_factor(state);
                for (size_t i = 0; i < META_ARRAY_COUNT(positions); ++i) {
                    SpawnEvent event = {
                        0.0f,
                        sector >= 4 ? ENEMY_MINI_JELLY : ENEMY_SPORE,
                        enemy->x + positions[i],
                        enemy->y + 18.0f,
                        sector >= 4 ? PATTERN_DIVE : PATTERN_STRAIGHT
                    };
                    spawn_enemy_from_event(state, &event);
                }
            }
            break;
        default:
            break;
    }
    enemy->shot_timer = enemy->shot_period;
}

static const char *boss_attack_key(BossStyle style, float life_ratio) {
    switch (style) {
        case BOSS_JELLY_PRIME:
            return life_ratio > 0.50f ? "attack.jelly_1" : "attack.jelly_2";
        case BOSS_VORTEX_LARVA:
            return life_ratio > 0.52f ? "attack.vortex_1" : "attack.vortex_2";
        case BOSS_NEBULA_MOTHER:
            return life_ratio > 0.48f ? "attack.mae_1" : "attack.mae_2";
        case BOSS_PULSING_CRYSTAL:
            return life_ratio > 0.50f ? "attack.cristal_1" : "attack.cristal_2";
        case BOSS_EXTINCTION_PROTOCOL:
            return life_ratio > 0.45f ? "attack.protocolo_1" : "attack.protocolo_2";
        case BOSS_NEBULA_CORE:
            if (life_ratio > 0.75f) {
                return "attack.final_1";
            }
            if (life_ratio > 0.50f) {
                return "attack.final_2";
            }
            if (life_ratio > 0.25f) {
                return "attack.final_3";
            }
            return "attack.final_4";
        default:
            return "";
    }
}

static void update_boss(GameState *state, Enemy *boss, float dt) {
    Player *player = &state->player;
    float difficulty_fire = difficulty_fire_rate_factor(state);
    float life_ratio = boss->hp / fmaxf(1.0f, boss->max_hp);

    boss->age += dt;
    boss->shot_timer -= dt;
    boss->summon_timer -= dt;
    boss->mode_timer -= dt;
    boss->armor = 1.0f;
    set_attack_key(state, boss_attack_key(boss->boss_style, life_ratio));

    switch (boss->boss_style) {
        case BOSS_JELLY_PRIME:
        {
            boss->x = 240.0f + (150.0f * sinf(boss->age * 0.75f));
            boss->y = 118.0f + (10.0f * sinf(boss->age * 1.4f));
            if (boss->mode_timer <= 0.0f) {
                boss->mode_timer = (life_ratio > 0.50f ? 1.35f : 1.10f) / difficulty_fire;
                boss->phase_state = boss->phase_state == PHASE_OPEN ? PHASE_CLOSED : PHASE_OPEN;
            }
            if (!boss->divided && life_ratio < 0.5f) {
                const float positions[] = { 180.0f, 240.0f, 300.0f };
                boss->divided = true;
                for (size_t i = 0; i < META_ARRAY_COUNT(positions); ++i) {
                    SpawnEvent event = { 0.0f, ENEMY_MINI_JELLY, positions[i], 140.0f, PATTERN_STRAIGHT };
                    spawn_enemy_from_event(state, &event);
                }
            }
            if (boss->shot_timer <= 0.0f) {
                float dx, dy;
                float aim_angle;

                direction_to(boss->x, boss->y, player->x, player->y, &dx, &dy);
                aim_angle = atan2f(dx, dy);
                if (life_ratio > 0.50f && boss->phase_state == PHASE_OPEN) {
                    spawn_styled_aimed_fan(state, boss->x, boss->y, player->x, player->y, 174.0f, 0.90f, 5, 1.0f, BULLET_STYLE_JELLY, 9.0f, 6.0f);
                    boss->shot_timer = 0.96f / difficulty_fire;
                } else {
                    spawn_styled_gap_ring(state, boss->x, boss->y, 166.0f, life_ratio > 0.50f ? 10 : 12, boss->spread_angle, aim_angle, life_ratio > 0.50f ? 0.82f : 0.92f, 1.0f, BULLET_STYLE_JELLY, 9.0f, 6.2f);
                    spawn_styled_aimed_fan(state, boss->x, boss->y, player->x, player->y, 184.0f, 0.44f, life_ratio > 0.50f ? 3 : 4, 1.0f, BULLET_STYLE_JELLY, 8.0f, 5.6f);
                    boss->spread_angle += 0.16f;
                    boss->shot_timer = (life_ratio > 0.50f ? 1.10f : 1.00f) / difficulty_fire;
                }
            }
            break;
        }
        case BOSS_VORTEX_LARVA:
        {
            boss->x = 240.0f + (128.0f * sinf(boss->age * 0.95f));
            boss->y = 130.0f + (14.0f * sinf(boss->age * 1.2f));
            {
                float dx, dy;
                direction_to(player->x, player->y, boss->x, boss->y, &dx, &dy);
                player->x += dx * (life_ratio > 0.52f ? 8.0f : 13.0f) * dt;
                player->y += dy * (life_ratio > 0.52f ? 8.0f : 13.0f) * dt;
            }
            if (boss->shot_timer <= 0.0f) {
                if (life_ratio > 0.52f) {
                    for (int i = 0; i < 4; ++i) {
                        spawn_styled_enemy_bullet(
                            state,
                            boss->x,
                            boss->y,
                            170.0f,
                            boss->spread_angle + (i * (0.5f * (float) M_PI)),
                            1.0f,
                            BULLET_STYLE_VORTEX,
                            8.0f,
                            5.8f
                        );
                    }
                    boss->spread_angle += 0.22f;
                    boss->shot_timer = 0.30f / difficulty_fire;
                } else {
                    spawn_styled_aimed_fan(state, boss->x, boss->y, player->x, player->y, 188.0f, 0.42f, 3, 1.0f, BULLET_STYLE_VORTEX, 8.0f, 5.8f);
                    spawn_styled_enemy_bullet(state, boss->x, boss->y, 176.0f, boss->spread_angle, 1.0f, BULLET_STYLE_VORTEX, 8.0f, 5.8f);
                    spawn_styled_enemy_bullet(state, boss->x, boss->y, 176.0f, boss->spread_angle + (float) M_PI, 1.0f, BULLET_STYLE_VORTEX, 8.0f, 5.8f);
                    boss->spread_angle += 0.28f;
                    boss->shot_timer = 0.62f / difficulty_fire;
                }
            }
            break;
        }
        case BOSS_NEBULA_MOTHER:
        {
            boss->x = 240.0f + (140.0f * sinf(boss->age * 0.42f));
            boss->y = 120.0f;
            if (boss->summon_timer <= 0.0f) {
                const float offsets[] = { -90.0f, 0.0f, 90.0f };
                boss->summon_timer = (life_ratio > 0.48f ? 4.6f : 3.6f) / difficulty_fire;
                for (size_t i = 0; i < META_ARRAY_COUNT(offsets); ++i) {
                    SpawnEvent event = { 0.0f, ENEMY_LARVA, boss->x + offsets[i], boss->y + 26.0f, PATTERN_TRACKER };
                    spawn_enemy_from_event(state, &event);
                }
            }
            if (boss->shot_timer <= 0.0f) {
                if (life_ratio > 0.48f) {
                    spawn_styled_fan(state, boss->x, boss->y + 12.0f, 152.0f, 0.0f, 1.26f, 7, 1.0f, BULLET_STYLE_BROOD, 10.0f, 6.4f);
                    boss->shot_timer = 1.12f / difficulty_fire;
                } else {
                    spawn_styled_fan(state, boss->x - 52.0f, boss->y + 12.0f, 164.0f, -0.12f, 0.62f, 4, 1.0f, BULLET_STYLE_BROOD, 10.0f, 6.0f);
                    spawn_styled_fan(state, boss->x + 52.0f, boss->y + 12.0f, 164.0f, 0.12f, 0.62f, 4, 1.0f, BULLET_STYLE_BROOD, 10.0f, 6.0f);
                    spawn_styled_fan(state, boss->x, boss->y + 6.0f, 150.0f, 0.0f, 0.34f, 3, 1.0f, BULLET_STYLE_BROOD, 9.0f, 5.8f);
                    boss->shot_timer = 0.98f / difficulty_fire;
                }
            }
            break;
        }
        case BOSS_PULSING_CRYSTAL:
        {
            boss->x = 240.0f + (138.0f * sinf(boss->age * 0.55f));
            boss->y = 118.0f + (8.0f * sinf(boss->age * 1.8f));
            if (boss->mode_timer <= 0.0f) {
                boss->mode_timer = 2.4f / difficulty_fire;
                boss->phase_state = boss->phase_state == PHASE_CLOSED ? PHASE_OPEN : PHASE_CLOSED;
            }
            if (boss->phase_state == PHASE_CLOSED) {
                boss->armor = life_ratio > 0.50f ? 0.52f : 0.42f;
            }
            if (boss->shot_timer <= 0.0f) {
                if (life_ratio > 0.50f) {
                    spawn_styled_fan(state, boss->x - 40.0f, boss->y, 174.0f, 0.14f, 0.78f, 4, 1.0f, BULLET_STYLE_CRYSTAL, 9.0f, 6.0f);
                    spawn_styled_fan(state, boss->x + 40.0f, boss->y, 174.0f, -0.14f, 0.78f, 4, 1.0f, BULLET_STYLE_CRYSTAL, 9.0f, 6.0f);
                    boss->shot_timer = 0.90f / difficulty_fire;
                } else {
                    float dx, dy;
                    float aim_angle;

                    direction_to(boss->x, boss->y, player->x, player->y, &dx, &dy);
                    aim_angle = atan2f(dx, dy);
                    spawn_styled_gap_ring(state, boss->x, boss->y, 166.0f, 12, boss->spread_angle, aim_angle, 0.78f, 1.0f, BULLET_STYLE_CRYSTAL, 9.0f, 6.0f);
                    spawn_styled_aimed_fan(state, boss->x, boss->y, player->x, player->y, 186.0f, 0.34f, 3, 1.0f, BULLET_STYLE_CRYSTAL, 9.0f, 5.4f);
                    boss->spread_angle += 0.14f;
                    boss->shot_timer = 0.78f / difficulty_fire;
                }
            }
            break;
        }
        case BOSS_EXTINCTION_PROTOCOL:
        {
            boss->x = lerpf(boss->x, player->x, fminf(1.0f, dt * 2.1f));
            boss->y = 110.0f + (12.0f * sinf(boss->age * 1.5f));
            if (boss->mode_timer <= 0.0f) {
                boss->mode_timer = 1.15f / difficulty_fire;
                boss->phase_state = boss->phase_state == PHASE_OPEN ? PHASE_CLOSED : PHASE_OPEN;
            }
            if (boss->shot_timer <= 0.0f) {
                if (life_ratio > 0.45f) {
                    static const float lanes[] = { 72.0f, 152.0f, 240.0f, 328.0f, 408.0f };
                    float lane_offset = boss->phase_state == PHASE_OPEN ? -24.0f : 24.0f;
                    int safe_lane = 0;
                    float best = 1e30f;

                    for (size_t i = 0; i < META_ARRAY_COUNT(lanes); ++i) {
                        float distance = fabsf(player->x - (lanes[i] + lane_offset));
                        if (distance < best) {
                            best = distance;
                            safe_lane = (int) i;
                        }
                    }
                    for (size_t i = 0; i < META_ARRAY_COUNT(lanes); ++i) {
                        if ((int) i == safe_lane) {
                            continue;
                        }
                        spawn_styled_enemy_bullet(state, lanes[i] + lane_offset, boss->y + 16.0f, 186.0f, 0.0f, 1.0f, BULLET_STYLE_PROTOCOL, 8.0f, 5.4f);
                    }
                    spawn_styled_aimed_fan(state, boss->x, boss->y, player->x, player->y, 178.0f, 0.30f, 3, 1.0f, BULLET_STYLE_PROTOCOL, 8.0f, 5.0f);
                    boss->shot_timer = 0.84f / difficulty_fire;
                } else {
                    float angles[7];
                    int count = 0;

                    angles[count++] = 0.0f;
                    if (player->dual_cannon) {
                        angles[count++] = 0.0f;
                        angles[count++] = 0.0f;
                    }
                    if (player->spread_level >= 1) {
                        angles[count++] = -0.16f;
                        angles[count++] = 0.16f;
                    }
                    if (player->spread_level >= 2) {
                        angles[count++] = -0.30f;
                        angles[count++] = 0.30f;
                    }
                    for (int i = 0; i < count; ++i) {
                        spawn_styled_enemy_bullet(state, boss->x, boss->y, 210.0f, (float) M_PI + angles[i], 1.0f, BULLET_STYLE_PROTOCOL, 8.0f, 5.4f);
                    }
                    if (player->laser) {
                        spawn_styled_enemy_bullet(state, boss->x - 38.0f, boss->y + 12.0f, 182.0f, 0.0f, 1.0f, BULLET_STYLE_PROTOCOL, 8.0f, 5.0f);
                        spawn_styled_enemy_bullet(state, boss->x + 38.0f, boss->y + 12.0f, 182.0f, 0.0f, 1.0f, BULLET_STYLE_PROTOCOL, 8.0f, 5.0f);
                    }
                    boss->shot_timer = 0.96f / difficulty_fire;
                }
            }
            break;
        }
        case BOSS_NEBULA_CORE:
        {
            boss->x = 240.0f + (118.0f * sinf(boss->age * 0.40f));
            boss->y = 118.0f + (18.0f * sinf(boss->age * 0.95f));
            if (life_ratio > 0.75f) {
                if (boss->shot_timer <= 0.0f) {
                    spawn_styled_aimed_fan(state, boss->x, boss->y, player->x, player->y, 184.0f, 0.92f, 5, 1.0f, BULLET_STYLE_CORE, 10.0f, 6.0f);
                    boss->shot_timer = 0.78f / difficulty_fire;
                }
            } else if (life_ratio > 0.50f) {
                if (boss->shot_timer <= 0.0f) {
                    for (int i = 0; i < 3; ++i) {
                        float angle = boss->spread_angle + (i * (2.0f * (float) M_PI / 3.0f));
                        spawn_styled_enemy_bullet(state, boss->x, boss->y, 176.0f, angle, 1.0f, BULLET_STYLE_CORE, 9.0f, 5.8f);
                    }
                    boss->spread_angle += 0.24f;
                    boss->shot_timer = 0.26f / difficulty_fire;
                }
                {
                    float dx, dy;
                    direction_to(player->x, player->y, boss->x, boss->y, &dx, &dy);
                    player->x += dx * 10.5f * dt;
                    player->y += dy * 10.5f * dt;
                }
            } else if (life_ratio > 0.25f) {
                if (boss->summon_timer <= 0.0f) {
                    const float offsets[] = { -120.0f, -40.0f, 40.0f, 120.0f };
                    boss->summon_timer = 3.8f / difficulty_fire;
                    for (size_t i = 0; i < META_ARRAY_COUNT(offsets); ++i) {
                        SpawnEvent event = { 0.0f, ENEMY_MEDUSA, boss->x + offsets[i], 150.0f, PATTERN_HOVER };
                        spawn_enemy_from_event(state, &event);
                    }
                }
                if (boss->shot_timer <= 0.0f) {
                    float dx, dy;
                    float aim_angle;

                    direction_to(boss->x, boss->y, player->x, player->y, &dx, &dy);
                    aim_angle = atan2f(dx, dy);
                    spawn_styled_gap_ring(state, boss->x, boss->y, 158.0f, 10, boss->spread_angle, aim_angle, 0.92f, 1.0f, BULLET_STYLE_CORE, 10.0f, 6.4f);
                    boss->spread_angle += 0.12f;
                    boss->shot_timer = 0.94f / difficulty_fire;
                }
            } else {
                if (boss->mode_timer <= 0.0f) {
                    boss->mode_timer = 2.1f / difficulty_fire;
                    boss->phase_state = boss->phase_state == PHASE_CLOSED ? PHASE_OPEN : PHASE_CLOSED;
                }
                if (boss->phase_state == PHASE_CLOSED) {
                    boss->armor = 0.55f;
                }
                if (boss->shot_timer <= 0.0f) {
                    float dx, dy;
                    float aim_angle;

                    direction_to(boss->x, boss->y, player->x, player->y, &dx, &dy);
                    aim_angle = atan2f(dx, dy);
                    spawn_styled_aimed_fan(state, boss->x, boss->y, player->x, player->y, 194.0f, 0.40f, 3, 1.0f, BULLET_STYLE_CORE, 9.0f, 5.6f);
                    spawn_styled_gap_ring(state, boss->x, boss->y, 152.0f, 7, boss->spread_angle, aim_angle, 0.72f, 1.0f, BULLET_STYLE_CORE, 10.0f, 6.0f);
                    boss->spread_angle += 0.18f;
                    boss->shot_timer = 0.70f / difficulty_fire;
                }
            }
            break;
        }
        default:
            break;
    }

    clamp_player_to_bounds(player);
}

static void update_enemies(GameState *state, float dt) {
    for (int i = 0; i < MAX_ENEMIES; ++i) {
        Enemy *enemy = &state->enemies[i];
        if (!enemy->active) {
            continue;
        }

        if (enemy->boss_style != BOSS_NONE) {
            update_boss(state, enemy, dt);
        } else {
            update_normal_enemy(state, enemy, dt);
        }

        /* Keep enemies fully visible on the sides/top; only the bottom may despawn them. */
        clamp_enemy_to_bounds(enemy);

        if (enemy->hp <= 0.0f || enemy->y >= WINDOW_HEIGHT + 120.0f) {
            enemy->active = false;
        }
    }
}

static bool circles_collide(float x1, float y1, float r1, float x2, float y2, float r2) {
    float radius = r1 + r2;
    return sqr_distance(x1, y1, x2, y2) < radius * radius;
}

static void apply_secondary_effects(GameState *state, Enemy *target, const Bullet *bullet) {
    if (bullet->ice) {
        float slow_dur = state->player.frost_lance ? 3.2f : 1.7f;
        target->slow_timer = fmaxf(target->slow_timer, slow_dur);
        /* Visible: chilled puff of blue particles */
        for (int s = 0; s < 10; ++s) {
            Particle *p = spawn_particle_slot(state);
            if (p == NULL) break;
            float ang = randf_range(0.0f, 2.0f * (float) M_PI);
            float spd = randf_range(40.0f, 130.0f);
            p->x = target->x + randf_range(-target->radius, target->radius) * 0.6f;
            p->y = target->y + randf_range(-target->radius, target->radius) * 0.6f;
            p->vx = cosf(ang) * spd;
            p->vy = sinf(ang) * spd - 30.0f;
            p->life = p->max_life = randf_range(0.35f, 0.65f);
            p->size = randf_range(2.0f, 4.0f);
            p->r = 170; p->g = 230; p->b = 255;
        }
    }
    if (bullet->plasma_radius > 0.0f) {
        for (int i = 0; i < MAX_ENEMIES; ++i) {
            Enemy *other = &state->enemies[i];
            if (!other->active || other == target) {
                continue;
            }
            if (distancef(bullet->x, bullet->y, other->x, other->y) < bullet->plasma_radius) {
                damage_enemy(state, other, 0.50f * bullet->damage);
            }
        }
        /* Visible: expanding orange shockwave ring */
        int ring = 20;
        for (int s = 0; s < ring; ++s) {
            Particle *p = spawn_particle_slot(state);
            if (p == NULL) break;
            float t = (float) s / (float) ring * (float) (M_PI * 2.0);
            p->x = bullet->x;
            p->y = bullet->y;
            p->vx = cosf(t) * 220.0f;
            p->vy = sinf(t) * 220.0f;
            p->life = p->max_life = 0.42f;
            p->size = 4.0f;
            p->r = 255; p->g = 170; p->b = 80;
        }
    }
    if (bullet->chain) {
        Enemy *next = nearest_enemy(state, target->x, target->y, target);
        if (next != NULL && distancef(target->x, target->y, next->x, next->y) < 140.0f) {
            damage_enemy(state, next, 0.65f * bullet->damage);
            /* Visible: yellow lightning arc between targets */
            int steps = 12;
            for (int s = 0; s <= steps; ++s) {
                Particle *p = spawn_particle_slot(state);
                if (p == NULL) break;
                float t = (float) s / (float) steps;
                p->x = lerpf(target->x, next->x, t) + randf_range(-4.0f, 4.0f);
                p->y = lerpf(target->y, next->y, t) + randf_range(-4.0f, 4.0f);
                p->vx = randf_range(-20.0f, 20.0f);
                p->vy = randf_range(-20.0f, 20.0f);
                p->life = p->max_life = 0.28f;
                p->size = 3.0f;
                p->r = 255; p->g = 240; p->b = 100;
            }
        }
    }
}

static void resolve_collisions(GameState *state) {
    for (int i = 0; i < MAX_PLAYER_BULLETS; ++i) {
        Bullet *bullet = &state->player_bullets[i];
        if (!bullet->active) {
            continue;
        }
        for (int j = 0; j < MAX_ENEMIES; ++j) {
            Enemy *enemy = &state->enemies[j];
            if (!enemy->active) {
                continue;
            }
            if (circles_collide(bullet->x, bullet->y, bullet->radius, enemy->x, enemy->y, enemy->radius)) {
                create_particles(state, bullet->x, bullet->y, 255, 255, 255, 6);
                damage_enemy(state, enemy, bullet->damage);
                if (enemy->active) {
                    apply_secondary_effects(state, enemy, bullet);
                }
                if (bullet->pierce_remaining > 0) {
                    bullet->pierce_remaining -= 1;
                } else {
                    bullet->active = false;
                    break;
                }
            }
        }
    }

    for (int i = 0; i < MAX_ENEMY_BULLETS; ++i) {
        Bullet *bullet = &state->enemy_bullets[i];
        if (!bullet->active) {
            continue;
        }
        if (circles_collide(bullet->x, bullet->y, bullet->radius, state->player.x, state->player.y, state->player.radius)) {
            bullet->active = false;
            damage_player(state);
        }
    }

    for (int i = 0; i < MAX_ENEMIES; ++i) {
        Enemy *enemy = &state->enemies[i];
        if (!enemy->active) {
            continue;
        }
        if (circles_collide(state->player.x, state->player.y, state->player.radius, enemy->x, enemy->y, enemy->radius)) {
            damage_player(state);
            if (enemy->boss_style == BOSS_NONE) {
                kill_enemy(state, enemy);
            }
        }
    }
}

static void update_stage(GameState *state, float dt) {
    Stage *stage = state->current_stage;

    if (stage == NULL || GameState_get_status(state) != STATUS_PLAYING) {
        return;
    }

    state->stage_time += dt;

    if (stage->type == STAGE_WAVE) {
        while (stage->next_event < stage->event_count && stage->events[stage->next_event].time <= state->stage_time) {
            spawn_enemy_from_event(state, &stage->events[stage->next_event]);
            stage->next_event += 1;
        }
        if (stage->next_event >= stage->event_count && active_enemy_count(state) == 0) {
            int wave_bonus = (stage->sector * 400) + (stage->number * 250);
            if (!state->took_hull_damage_stage) {
                wave_bonus += 600;
            }
            state->stages_cleared += 1;
            award_stage_bonus(state, wave_bonus);
            grant_intermission_support(state, false);
            prepare_upgrade_selection(state, false);
        }
        return;
    }

    if (stage->type == STAGE_CHALLENGE) {
        while (stage->next_event < stage->event_count && stage->events[stage->next_event].time <= state->stage_time) {
            spawn_enemy_from_event(state, &stage->events[stage->next_event]);
            stage->next_event += 1;
        }
        if (stage->next_event >= stage->event_count && active_enemy_count(state) == 0) {
            int challenge_bonus = 1800 + (stage->sector * 700) + (state->stage_graze * 14);

            if (!state->took_hull_damage_stage) {
                challenge_bonus += 900;
            }
            state->stages_cleared += 1;
            award_stage_bonus(state, challenge_bonus);
            grant_intermission_support(state, false);
            show_message(state, 1.3f, "%s", text_value(state, "mensagem.desafio_limpo"));
            start_next_stage(state);
        }
        return;
    }

    if (active_enemy_count(state) != 0) {
        return;
    }

    state->stages_cleared += 1;
    if (stage->type == STAGE_BOSS) {
        int boss_bonus = (stage->sector * 1200) + 800;

        if (!state->took_hull_damage_stage) {
            boss_bonus += 1400;
            unlock_achievement(state, ACH_FLAWLESS_BOSS);
        }
        award_stage_bonus(state, boss_bonus);
        grant_intermission_support(state, true);
        unlock_ship_from_boss(state, stage->boss_style);
        if (current_difficulty(state)->extra_life_on_boss) {
            state->player.lives += 1;
            show_message(state, 1.4f, "%s", text_value(state, "mensagem.vida_extra"));
        }
        if (stage->sector == 1) {
            unlock_achievement(state, ACH_SECTOR_ONE);
        }
        if (current_difficulty(state)->special_modules) {
            prepare_upgrade_selection(state, true);
        } else {
            show_message(state, 1.6f, "%s", text_value(state, "mensagem.abissal_sem_modulo"));
            start_next_stage(state);
        }
    } else {
        award_stage_bonus(state, 10000);
        unlock_achievement(state, ACH_CLEAR_RUN);
        if (current_difficulty(state)->id == abissal) {
            unlock_achievement(state, ACH_ABYSSAL_CLEAR);
        }
        finish_run(state, STATUS_VICTORY);
    }
}

void update_game(GameState *state, float dt) {
    state->total_time += dt;
    state->message_time = fmaxf(0.0f, state->message_time - dt);
    state->attack_flash_time = fmaxf(0.0f, state->attack_flash_time - dt);
    state->audio.enemy_shot_cooldown = fmaxf(0.0f, state->audio.enemy_shot_cooldown - dt);

    if (GameState_get_status(state) == STATUS_MENU) {
        if (state->menu_panel == MENU_PANEL_MAIN) {
            state->menu_idle_time += dt;
            if (state->menu_idle_time >= 10.0f) {
                begin_run(state, true);
            }
        }
        return;
    }

    if (GameState_get_status(state) == STATUS_PAUSED) {
        return;
    }

    if (GameState_get_status(state) == STATUS_PLAYING || GameState_get_status(state) == STATUS_SELECTION) {
        state->run_time += dt;
    }

    if (GameState_get_status(state) == STATUS_PLAYING) {
        state->combo_timer = fmaxf(0.0f, state->combo_timer - dt);
        if (state->combo_timer <= 0.0f) {
            state->combo = 0;
        }
        state->graze_multiplier = fmaxf(1.0f, state->graze_multiplier - dt * 0.12f);
    }

    if (GameState_get_status(state) == STATUS_GAME_OVER || GameState_get_status(state) == STATUS_VICTORY) {
        update_particles(state, dt);
        return;
    }

    if (GameState_get_status(state) == STATUS_SELECTION) {
        update_particles(state, dt);
        return;
    }

    update_player(state, dt);
    update_stage(state, dt);
    update_bullets(state, state->player_bullets, MAX_PLAYER_BULLETS, dt, true);
    update_bullets(state, state->enemy_bullets, MAX_ENEMY_BULLETS, dt, false);
    update_enemies(state, dt);
    update_fragments(state, dt);
    resolve_collisions(state);
    update_particles(state, dt);
}
