#include "nebulacore.h"

static BossStyle boss_style_for_sector(int sector) {
    switch (sector) {
        case 1: return BOSS_JELLY_PRIME;
        case 2: return BOSS_VORTEX_LARVA;
        case 3: return BOSS_NEBULA_MOTHER;
        case 4: return BOSS_PULSING_CRYSTAL;
        default: return BOSS_EXTINCTION_PROTOCOL;
    }
}

static ShipId active_ship_id(const GameState *state) {
    return ship_is_owned(state, state->selected_ship) ? state->selected_ship : SHIP_CORE_9;
}

static int scaled_wave_count(const GameState *state, int base_count) {
    switch (current_difficulty(state)->id) {
        case easy:
            return base_count >= 6 ? base_count - 1 : base_count;
        default:
            return base_count;
    }
}

static float scaled_spawn_delay(const GameState *state, float base_delay) {
    switch (current_difficulty(state)->id) {
        case easy:
            return base_delay * 1.08f;
        case normal:
            return base_delay * 0.96f;
        case frenetico:
            return base_delay * 0.92f;
        case abissal:
            return base_delay * 0.84f;
        case lunatic:
            return base_delay * 0.72f;
        default:
            return base_delay;
    }
}

static void sector_enemy_types(int sector, EnemyType *a, EnemyType *b, EnemyType *c, EnemyType *d) {
    switch (sector) {
        case 1: *a = ENEMY_JELLY; *b = ENEMY_SPORE; *c = ENEMY_LARVA; *d = ENEMY_MANTA; break;
        case 2: *a = ENEMY_LARVA; *b = ENEMY_SPORE; *c = ENEMY_MANTA; *d = ENEMY_BROODPOD; break;
        case 3: *a = ENEMY_MEDUSA; *b = ENEMY_TENDRIL; *c = ENEMY_CRYSTAL; *d = ENEMY_MANTA; break;
        case 4: *a = ENEMY_CRYSTAL; *b = ENEMY_TENDRIL; *c = ENEMY_PROTOCOL; *d = ENEMY_SENTINEL; break;
        default: *a = ENEMY_SENTINEL; *b = ENEMY_BROODPOD; *c = ENEMY_MEDUSA; *d = ENEMY_PROTOCOL; break;
    }
}

static void stage_add_event(Stage *stage, float time, EnemyType type, float x, float y, PatternType pattern) {
    SpawnEvent *event;

    if (stage->event_count >= MAX_STAGE_EVENTS) {
        return;
    }

    event = &stage->events[stage->event_count++];
    event->time = time;
    event->type = type;
    event->x = x;
    event->y = y;
    event->pattern = pattern;
}

static int compare_events(const void *left, const void *right) {
    const SpawnEvent *a = (const SpawnEvent *) left;
    const SpawnEvent *b = (const SpawnEvent *) right;

    if (a->time < b->time) {
        return -1;
    }
    if (a->time > b->time) {
        return 1;
    }
    return 0;
}

static void create_line(const GameState *state, Stage *stage, float time, EnemyType type, int count, PatternType pattern,
                        float x0, float spacing, float delay, float y) {
    count = scaled_wave_count(state, count);
    delay = scaled_spawn_delay(state, delay);
    for (int i = 0; i < count; ++i) {
        stage_add_event(stage, time + (i * delay), type, x0 + (i * spacing), y, pattern);
    }
}

static void create_edges(const GameState *state, Stage *stage, float time, EnemyType type, int count, bool left, PatternType pattern, float delay) {
    count = scaled_wave_count(state, count);
    delay = scaled_spawn_delay(state, delay);
    for (int i = 0; i < count; ++i) {
        stage_add_event(stage, time + (i * delay), type, left ? 30.0f : (WINDOW_WIDTH - 30.0f), -20.0f - (i * 24.0f), pattern);
    }
}

static void create_arc(const GameState *state, Stage *stage, float time, EnemyType type, int count, PatternType pattern, float y, float delay) {
    count = scaled_wave_count(state, count);
    delay = scaled_spawn_delay(state, delay);
    for (int i = 0; i < count; ++i) {
        stage_add_event(stage, time + (i * delay), type, 70.0f + (i * 62.0f), y - (fabsf((float) i - 2.0f) * 28.0f), pattern);
    }
}

static Stage make_wave_stage(const GameState *state, int sector, int wave) {
    Stage stage;
    EnemyType a, b, c, d;
    EnemyType e = sector <= 2 ? ENEMY_RAZORWING : (sector == 3 ? ENEMY_TENDRIL : ENEMY_ORBITER);
    EnemyType f = sector >= 4 ? ENEMY_BROODPOD : ENEMY_ORBITER;
    bool early_sector = sector <= 2;
    bool intro_sector = sector == 1;
    bool late_sector = sector >= 4;

    memset(&stage, 0, sizeof(stage));
    stage.type = STAGE_WAVE;
    stage.sector = sector;
    stage.number = wave;

    sector_enemy_types(sector, &a, &b, &c, &d);

    switch (wave) {
        case 1:
            create_line(state, &stage, 0.30f, a, intro_sector ? 5 : 6, PATTERN_STRAIGHT, 54.0f, 64.0f, early_sector ? 0.40f : 0.34f, -40.0f);
            create_line(state, &stage, 2.70f, b, early_sector ? 4 : 5, (sector % 2 == 1) ? PATTERN_SINE_LEFT : PATTERN_SINE_RIGHT, 68.0f, 76.0f, early_sector ? 0.38f : 0.34f, -40.0f);
            create_edges(state, &stage, 5.70f, a, intro_sector ? 3 : 4, true, PATTERN_DIVE, early_sector ? 0.52f : 0.45f);
            create_line(state, &stage, early_sector ? 8.45f : 8.00f, b, early_sector ? 3 : 4, PATTERN_HOVER, 86.0f, 90.0f, early_sector ? 0.62f : 0.55f, -40.0f);
            create_edges(state, &stage, 9.75f, e, 2, false, PATTERN_ZIGZAG, 0.42f);
            if (sector >= 2) {
                create_edges(state, &stage, 10.65f, d, 2, sector % 2 == 0, sector >= 4 ? PATTERN_SENTRY : PATTERN_SWEEP, 0.56f);
            }
            if (sector >= 3) {
                stage_add_event(&stage, 11.40f, ENEMY_TENDRIL, WINDOW_WIDTH * 0.5f, -34.0f, PATTERN_HOVER);
            }
            break;
        case 2:
            create_arc(state, &stage, 0.35f, b, early_sector ? 4 : 5, PATTERN_SINE_RIGHT, -40.0f, early_sector ? 0.32f : 0.28f);
            create_edges(state, &stage, 3.40f, c, early_sector ? 3 : 4, false, PATTERN_TRACKER, early_sector ? 0.54f : 0.45f);
            create_line(state, &stage, 6.75f, a, intro_sector ? 6 : 7, PATTERN_STRAIGHT, 38.0f, 58.0f, early_sector ? 0.28f : 0.24f, -40.0f);
            create_line(state, &stage, 8.25f, e, 2, PATTERN_ZIGZAG, 92.0f, 220.0f, 0.62f, -40.0f);
            create_line(state, &stage, early_sector ? 9.60f : 9.20f, d, early_sector ? 2 : 3, sector >= 4 ? PATTERN_SENTRY : PATTERN_SWEEP, 102.0f, 120.0f, early_sector ? 0.78f : 0.70f, -40.0f);
            if (sector >= 2) {
                create_line(state, &stage, 11.35f, sector >= 4 ? ENEMY_BROODPOD : ENEMY_TENDRIL, 2, PATTERN_HOVER, 110.0f, 160.0f, 0.58f, -40.0f);
            }
            break;
        default:
            create_line(state, &stage, 0.25f, a, intro_sector ? 5 : 6, PATTERN_STRAIGHT, 48.0f, 64.0f, early_sector ? 0.27f : 0.22f, -40.0f);
            create_edges(state, &stage, 2.35f, b, early_sector ? 3 : 4, true, PATTERN_DIVE, early_sector ? 0.52f : 0.45f);
            create_edges(state, &stage, 3.55f, b, early_sector ? 3 : 4, false, PATTERN_DIVE, early_sector ? 0.52f : 0.45f);
            create_arc(state, &stage, 5.55f, c, early_sector ? 4 : 5, PATTERN_HOVER, -40.0f, early_sector ? 0.32f : 0.28f);
            create_line(state, &stage, 8.90f, d, early_sector ? 3 : 4, sector >= 4 ? PATTERN_SENTRY : PATTERN_TRACKER, 70.0f, 90.0f, early_sector ? 0.58f : 0.50f, -40.0f);
            create_edges(state, &stage, 10.00f, f, 3, sector % 2 == 0, sector >= 3 ? PATTERN_ORBIT : PATTERN_ZIGZAG, 0.48f);
            if (sector >= 3) {
                create_line(state, &stage, 10.90f, ENEMY_TENDRIL, 2, PATTERN_HOVER, 120.0f, 140.0f, 0.62f, -40.0f);
            }
            create_line(state, &stage, 11.40f, a, late_sector ? 6 : 5, PATTERN_SINE_LEFT, 72.0f, 72.0f, late_sector ? 0.26f : 0.30f, -40.0f);
            break;
    }

    qsort(stage.events, stage.event_count, sizeof(stage.events[0]), compare_events);
    return stage;
}

static Stage make_boss_stage(int sector) {
    Stage stage;

    memset(&stage, 0, sizeof(stage));
    stage.type = STAGE_BOSS;
    stage.sector = sector;
    stage.number = 4;
    stage.boss_style = boss_style_for_sector(sector);
    return stage;
}

static Stage make_challenge_stage(const GameState *state, int sector) {
    Stage stage;

    memset(&stage, 0, sizeof(stage));
    stage.type = STAGE_CHALLENGE;
    stage.sector = sector;
    stage.number = 0;

    create_edges(state, &stage, 0.20f, ENEMY_RAZORWING, 4, true, PATTERN_ZIGZAG, 0.30f);
    create_edges(state, &stage, 0.55f, ENEMY_RAZORWING, 4, false, PATTERN_ZIGZAG, 0.30f);
    create_line(state, &stage, 2.70f, sector >= 4 ? ENEMY_BROODPOD : ENEMY_ORBITER, 3, PATTERN_ORBIT, 88.0f, 152.0f, 0.45f, -40.0f);
    create_arc(state, &stage, 5.20f, sector >= 4 ? ENEMY_SENTINEL : ENEMY_TENDRIL, 4, PATTERN_SENTRY, -40.0f, 0.34f);
    create_line(state, &stage, 8.20f, sector >= 4 ? ENEMY_ORBITER : ENEMY_TENDRIL, 4, sector >= 4 ? PATTERN_ORBIT : PATTERN_HOVER, 54.0f, 108.0f, 0.30f, -40.0f);

    qsort(stage.events, stage.event_count, sizeof(stage.events[0]), compare_events);
    return stage;
}

static Stage make_final_stage(void) {
    Stage stage;

    memset(&stage, 0, sizeof(stage));
    stage.type = STAGE_FINAL_BOSS;
    stage.sector = 5;
    stage.number = 5;
    stage.boss_style = BOSS_NEBULA_CORE;
    return stage;
}

void build_campaign(GameState *state) {
    state->stage_count = 0;
    state->stage_index = 0;
    state->current_stage = NULL;

    for (int sector = 1; sector <= 5; ++sector) {
        for (int wave = 1; wave <= 3; ++wave) {
            state->stages[state->stage_count++] = make_wave_stage(state, sector, wave);
        }
        if (sector == 2 || sector == 4) {
            state->stages[state->stage_count++] = make_challenge_stage(state, sector);
        }
        state->stages[state->stage_count++] = make_boss_stage(sector);
    }
    state->stages[state->stage_count++] = make_final_stage();
}

Player make_player(const GameState *state) {
    const DifficultyConfig *difficulty = current_difficulty(state);
    ShipId ship_id = active_ship_id(state);
    Player player;
    float interval_floor;

    memset(&player, 0, sizeof(player));
    player.ship_id = ship_id;
    player.x = WINDOW_WIDTH / 2.0f;
    player.y = 690.0f;
    player.radius = 18.0f;
    player.speed = 305.0f;
    player.lives = difficulty->initial_lives;
    player.shot_interval = 0.18f;
    player.dodge_cooldown = 1.85f;
    player.pickup_radius = 52.0f;
    player.burst_charge_max = 100.0f;
    player.burst_charge = 18.0f;
    player.burst_power = 32.0f;
    player.damage = 2.0f;
    player.crit_chance = 0.12f;
    player.crit_multiplier = 3.0f;
    player.focus_speed_scale = 0.48f;
    player.graze_score_multiplier = 1.0f;
    player.graze_charge_multiplier = 1.0f;
    player.credit_multiplier = 1.0f;
    player.dodge_distance = 104.0f;

    switch (difficulty->id) {
        case easy:
            player.barrier_max = 2;
            player.burst_charge = 30.0f;
            player.speed = 312.0f;
            break;
        case normal:
            player.barrier_max = 1;
            player.burst_charge = 20.0f;
            break;
        case frenetico:
            player.barrier_max = 1;
            break;
        case abissal:
            player.barrier_max = 0;
            player.burst_charge = 12.0f;
            break;
        case lunatic:
            player.barrier_max = 0;
            player.burst_charge = 0.0f;
            player.dodge_cooldown = player.dodge_cooldown > 0.0f ? player.dodge_cooldown * 1.20f : 0.0f;
            break;
    }

    switch (ship_id) {
        case SHIP_ASTER:
            player.radius = 16.0f;
            player.speed += 28.0f;
            player.focus_speed_scale = 0.60f;
            player.graze_score_multiplier = 1.55f;
            player.graze_charge_multiplier = 1.40f;
            player.dodge_cooldown = fmaxf(1.10f, player.dodge_cooldown - 0.35f);
            player.dodge_distance = 118.0f;
            break;
        case SHIP_BULWARK:
            player.lives += 1;
            player.barrier_max += 1;
            player.speed -= 26.0f;
            player.shot_interval *= 1.08f;
            player.burst_power += 10.0f;
            player.dodge_distance = 96.0f;
            break;
        case SHIP_MANTIS:
            player.tractor_beam = true;
            player.pickup_radius = 164.0f;
            player.credit_multiplier = 1.35f;
            player.burst_charge += 12.0f;
            player.speed += 12.0f;
            break;
        case SHIP_PRISM:
            player.laser = true;
            player.shot_interval *= 0.78f;
            player.barrier_max = player.barrier_max > 0 ? player.barrier_max - 1 : 0;
            player.burst_charge_max = 90.0f;
            player.burst_charge += 16.0f;
            player.burst_power += 8.0f;
            player.focus_speed_scale = 0.54f;
            break;
        case SHIP_NULLSPEAR:
            player.dual_cannon = true;
            player.damage += 0.55f;
            player.crit_chance = fminf(0.45f, player.crit_chance + 0.10f);
            player.shot_interval *= 0.92f;
            player.lives = player.lives > 1 ? player.lives - 1 : 1;
            player.barrier_max = player.barrier_max > 0 ? player.barrier_max - 1 : 0;
            player.dodge_distance = 112.0f;
            player.burst_charge += 10.0f;
            break;
        case SHIP_CORE_9:
        default:
            break;
    }

    player.burst_charge += 10.0f * (float) state->hangar_upgrades[HANGAR_BURST_CAPACITOR];
    player.barrier_max += state->hangar_upgrades[HANGAR_PLATING];
    player.shot_interval *= 1.0f - (0.04f * (float) state->hangar_upgrades[HANGAR_OVERCLOCKER]);

    if (player.barrier_max < 0) {
        player.barrier_max = 0;
    }
    interval_floor = player.laser ? 0.055f : 0.075f;
    player.shot_interval = fmaxf(interval_floor, player.shot_interval);
    player.burst_charge = clampf(player.burst_charge, 0.0f, player.burst_charge_max);
    player.barrier = player.barrier_max;
    return player;
}
