#ifndef NEBULACORE_H
#define NEBULACORE_H

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

#include <math.h>
#include <stdbool.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "metac.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define WINDOW_WIDTH 480
#define WINDOW_HEIGHT 800
#define TARGET_FPS 60.0f
#define FIXED_STEP (1.0f / TARGET_FPS)

#define MAX_PLAYER_BULLETS 640
#define MAX_ENEMY_BULLETS 1024
#define MAX_ENEMIES 256
#define MAX_PARTICLES 1400
#define MAX_FRAGMENTS 256
#define MAX_STAGE_EVENTS 64
#define MAX_STAGES 24
#define MAX_UPGRADE_CHOICES 3
#define MAX_TRANSLATIONS 256
#define MAX_TEXT_KEY 96
#define MAX_TEXT_VALUE 320
#define MAX_MESSAGE_SIZE 256
#define MAX_PLAYER_HISTORY 64
#define MAX_PATH_SIZE 1024
#define MAX_AUDIO_VOICES 24

#define DIFFICULTY_ID_LIST(X) \
    X(easy) \
    X(normal) \
    X(frenetico) \
    X(abissal) \
    X(lunatic)

#define GAME_STATUS_LIST(X) \
    X(STATUS_MENU) \
    X(STATUS_PLAYING) \
    X(STATUS_SELECTION) \
    X(STATUS_PAUSED) \
    X(STATUS_GAME_OVER) \
    X(STATUS_VICTORY)

#define LANGUAGE_ID_LIST(X) \
    X(LANGUAGE_PT_BR) \
    X(LANGUAGE_EN)

#define MENU_PANEL_LIST(X) \
    X(MENU_PANEL_MAIN) \
    X(MENU_PANEL_GARAGE) \
    X(MENU_PANEL_RECORDS) \
    X(MENU_PANEL_ACHIEVEMENTS)

#define GARAGE_TAB_LIST(X) \
    X(GARAGE_TAB_SHIPS) \
    X(GARAGE_TAB_UPGRADES)

#define STAGE_TYPE_LIST(X) \
    X(STAGE_WAVE) \
    X(STAGE_CHALLENGE) \
    X(STAGE_BOSS) \
    X(STAGE_FINAL_BOSS)

#define ENEMY_TYPE_LIST(X) \
    X(ENEMY_JELLY) \
    X(ENEMY_SPORE) \
    X(ENEMY_LARVA) \
    X(ENEMY_MEDUSA) \
    X(ENEMY_CRYSTAL) \
    X(ENEMY_PROTOCOL) \
    X(ENEMY_MANTA) \
    X(ENEMY_SENTINEL) \
    X(ENEMY_RAZORWING) \
    X(ENEMY_ORBITER) \
    X(ENEMY_TENDRIL) \
    X(ENEMY_BROODPOD) \
    X(ENEMY_MINI_JELLY) \
    X(ENEMY_BOSS)

#define BOSS_STYLE_LIST(X) \
    X(BOSS_NONE) \
    X(BOSS_JELLY_PRIME) \
    X(BOSS_VORTEX_LARVA) \
    X(BOSS_NEBULA_MOTHER) \
    X(BOSS_PULSING_CRYSTAL) \
    X(BOSS_EXTINCTION_PROTOCOL) \
    X(BOSS_NEBULA_CORE)

#define PATTERN_TYPE_LIST(X) \
    X(PATTERN_STRAIGHT) \
    X(PATTERN_SINE_LEFT) \
    X(PATTERN_SINE_RIGHT) \
    X(PATTERN_TRACKER) \
    X(PATTERN_HOVER) \
    X(PATTERN_DIVE) \
    X(PATTERN_SWEEP) \
    X(PATTERN_SENTRY) \
    X(PATTERN_ZIGZAG) \
    X(PATTERN_ORBIT) \
    X(PATTERN_BOSS)

#define BOSS_PHASE_LIST(X) \
    X(PHASE_NORMAL) \
    X(PHASE_OPEN) \
    X(PHASE_CLOSED)

#define BULLET_STYLE_LIST(X) \
    X(BULLET_STYLE_GENERIC) \
    X(BULLET_STYLE_JELLY) \
    X(BULLET_STYLE_VORTEX) \
    X(BULLET_STYLE_BROOD) \
    X(BULLET_STYLE_CRYSTAL) \
    X(BULLET_STYLE_PROTOCOL) \
    X(BULLET_STYLE_CORE)

#define FRAGMENT_KIND_LIST(X) \
    X(FRAGMENT_ENERGY) \
    X(FRAGMENT_REPAIR)

#define SHIP_ID_LIST(X) \
    X(SHIP_CORE_9) \
    X(SHIP_ASTER) \
    X(SHIP_BULWARK) \
    X(SHIP_MANTIS) \
    X(SHIP_PRISM) \
    X(SHIP_NULLSPEAR)

#define HANGAR_UPGRADE_ID_LIST(X) \
    X(HANGAR_BURST_CAPACITOR) \
    X(HANGAR_PLATING) \
    X(HANGAR_SALVAGE_GRID) \
    X(HANGAR_OVERCLOCKER)

#define UPGRADE_ID_LIST(X) \
    X(UPGRADE_DUAL_CANNON) \
    X(UPGRADE_TRIPLE_SPREAD) \
    X(UPGRADE_CONTINUOUS_LASER) \
    X(UPGRADE_FIRE_RATE) \
    X(UPGRADE_TRACTOR_BEAM) \
    X(UPGRADE_CRITICAL_DAMAGE) \
    X(UPGRADE_PLASMA_BOMB) \
    X(UPGRADE_AUTOSEEK) \
    X(UPGRADE_ELECTRIC_CHAIN) \
    X(UPGRADE_ICE_FIELD) \
    X(UPGRADE_PLASMA_MIRROR) \
    X(UPGRADE_OVERCHARGED_CORE) \
    X(UPGRADE_TWIN_LANCE) \
    X(UPGRADE_SCATTER_MINES) \
    X(UPGRADE_FROST_LANCE) \
    X(UPGRADE_PRISM_CORE) \
    X(UPGRADE_SINGULARITY_DRIVE) \
    X(UPGRADE_PHASE_ASSIST) \
    X(UPGRADE_IONIC_MESH)

#define ACHIEVEMENT_ID_LIST(X) \
    X(ACH_FIRST_BLOOD) \
    X(ACH_SECTOR_ONE) \
    X(ACH_COMBO_15) \
    X(ACH_COLLECTOR) \
    X(ACH_FLAWLESS_BOSS) \
    X(ACH_CLEAR_RUN) \
    X(ACH_ABYSSAL_CLEAR)

#define SOUND_EFFECT_ID_LIST(X) \
    X(SFX_PLAYER_SHOT) \
    X(SFX_ENEMY_SHOT) \
    X(SFX_ENEMY_HIT) \
    X(SFX_ENEMY_EXPLODE) \
    X(SFX_PLAYER_DAMAGE) \
    X(SFX_PLAYER_DODGE) \
    X(SFX_CORE_BURST) \
    X(SFX_GRAZE) \
    X(SFX_PICKUP_ENERGY) \
    X(SFX_PICKUP_REPAIR) \
    X(SFX_MENU_MOVE) \
    X(SFX_MENU_CONFIRM) \
    X(SFX_UPGRADE_SELECT) \
    X(SFX_BOSS_ALERT)

#define MUSIC_TRACK_ID_LIST(X) \
    X(MUSIC_NONE) \
    X(MUSIC_MENU) \
    X(MUSIC_SECTOR_1) \
    X(MUSIC_SECTOR_2) \
    X(MUSIC_SECTOR_3) \
    X(MUSIC_SECTOR_4) \
    X(MUSIC_SECTOR_5) \
    X(MUSIC_BOSS) \
    X(MUSIC_FINAL) \
    X(MUSIC_VICTORY)

#define RUNTIME_DIRECTORY_LIST(X) \
    X(assets_dir, "assets") \
    X(save_dir, "save")

#define RUNTIME_DIRECTORY_FIELD(field, directory_name) char field[MAX_PATH_SIZE];

META_X_DECLARE(DifficultyId, DIFFICULTY_ID_LIST)
META_X_DECLARE(GameStatus, GAME_STATUS_LIST)
META_X_DECLARE(LanguageId, LANGUAGE_ID_LIST)
META_X_DECLARE(MenuPanel, MENU_PANEL_LIST)
META_X_DECLARE(GarageTab, GARAGE_TAB_LIST)
META_X_DECLARE(StageType, STAGE_TYPE_LIST)
META_X_DECLARE(EnemyType, ENEMY_TYPE_LIST)
META_X_DECLARE(BossStyle, BOSS_STYLE_LIST)
META_X_DECLARE(PatternType, PATTERN_TYPE_LIST)
META_X_DECLARE(BossPhase, BOSS_PHASE_LIST)
META_X_DECLARE(BulletStyle, BULLET_STYLE_LIST)
META_X_DECLARE(FragmentKind, FRAGMENT_KIND_LIST)
META_X_DECLARE(ShipId, SHIP_ID_LIST)
META_X_DECLARE(HangarUpgradeId, HANGAR_UPGRADE_ID_LIST)
META_X_DECLARE(UpgradeId, UPGRADE_ID_LIST)
META_X_DECLARE(AchievementId, ACHIEVEMENT_ID_LIST)
META_X_DECLARE(SoundEffectId, SOUND_EFFECT_ID_LIST)
META_X_DECLARE(MusicTrackId, MUSIC_TRACK_ID_LIST)

enum {
    DIFFICULTY_COUNT = 5,
    LANGUAGE_COUNT = 2,
    GARAGE_TAB_COUNT = 2,
    SHIP_COUNT = 6,
    HANGAR_UPGRADE_COUNT = 4,
    NORMAL_UPGRADE_COUNT = 15,
    SPECIAL_UPGRADE_COUNT = 4,
    ACHIEVEMENT_COUNT = 7,
    SOUND_EFFECT_COUNT = 14,
    MUSIC_TRACK_COUNT = 10,
    MENU_ITEM_COUNT = 6
};

META_STRUCT(TextureResource,
    SDL_Texture *texture;
    int width;
    int height;
);

META_STRUCT(AudioClip,
    float *samples;
    int frame_count;
);

META_STRUCT(AudioVoice,
    const AudioClip *clip;
    int frame_position;
    float gain;
    bool loop;
    bool active;
);

META_STRUCT(TranslationEntry,
    char key[MAX_TEXT_KEY];
    char value[MAX_TEXT_VALUE];
);

META_STRUCT(LanguageCatalog,
    char code[16];
    TranslationEntry entries[MAX_TRANSLATIONS];
    int entry_count;
);

META_STRUCT(SpawnEvent,
    float time;
    EnemyType type;
    float x;
    float y;
    PatternType pattern;
);

META_STRUCT(Stage,
    StageType type;
    int sector;
    int number;
    SpawnEvent events[MAX_STAGE_EVENTS];
    int event_count;
    int next_event;
    BossStyle boss_style;
);

META_STRUCT(Bullet,
    bool active;
    float x;
    float y;
    float vx;
    float vy;
    float radius;
    float damage;
    float ttl;
    bool friendly;
    bool homing;
    float plasma_radius;
    bool chain;
    bool ice;
    int ricochets;
    int pierce_remaining;
    bool grazed;
    BulletStyle style;
);

META_STRUCT(Enemy,
    bool active;
    EnemyType type;
    BossStyle boss_style;
    float x;
    float y;
    float base_x;
    float vx;
    float vy;
    float radius;
    float hp;
    float max_hp;
    float age;
    float shot_timer;
    float shot_period;
    PatternType pattern;
    float amplitude;
    float phase_angle;
    BossPhase phase_state;
    int score_value;
    float slow_timer;
    float armor;
    bool divided;
    float summon_timer;
    float mode_timer;
    float spread_angle;
);

META_STRUCT(Particle,
    bool active;
    float x;
    float y;
    float vx;
    float vy;
    float life;
    float max_life;
    float size;
    Uint8 r;
    Uint8 g;
    Uint8 b;
);

META_STRUCT(Fragment,
    bool active;
    float x;
    float y;
    float vx;
    float vy;
    float radius;
    float value;
    float ttl;
    FragmentKind kind;
);

META_STRUCT(InputState,
    bool up;
    bool down;
    bool left;
    bool right;
    bool fire;
    bool focus;
);

META_STRUCT(Player,
    ShipId ship_id;
    float x;
    float y;
    float radius;
    float speed;
    int lives;
    int barrier;
    int barrier_max;
    float shot_timer;
    float shot_interval;
    float dodge_timer;
    float dodge_cooldown;
    float invuln;
    float burst_charge;
    float burst_charge_max;
    float burst_power;
    float damage;
    int shot_counter;
    float crit_chance;
    float crit_multiplier;
    bool dual_cannon;
    int spread_level;
    bool laser;
    float laser_flash;
    bool plasma;
    float plasma_radius;
    int homing_every;
    bool chain;
    bool ice;
    int ricochets;
    bool tractor_beam;
    bool twin_lance;
    bool scatter_mines;
    bool frost_lance;
    float mine_timer;
    float pickup_radius;
    float focus_speed_scale;
    float graze_score_multiplier;
    float graze_charge_multiplier;
    float credit_multiplier;
    float dodge_distance;
    UpgradeId history[MAX_PLAYER_HISTORY];
    int history_count;
);

META_STRUCT(DifficultyConfig,
    DifficultyId id;
    const char *name_key;
    const char *desc_key;
    float health_factor;
    float speed_factor;
    float fire_rate_factor;
    float incoming_damage_factor;
    float score_factor;
    int initial_lives;
    bool extra_life_on_boss;
    bool special_modules;
);

META_STRUCT(UpgradeMetadata,
    UpgradeId id;
    const char *name_key;
    const char *desc_key;
    bool special;
);

META_STRUCT(ShipMetadata,
    ShipId id;
    const char *save_token;
    const char *name_key;
    const char *desc_key;
    const char *asset_file;
    int cost;
    BossStyle unlock_boss;
    bool unlocked_by_default;
    bool owned_by_default;
);

META_STRUCT(HangarUpgradeMetadata,
    HangarUpgradeId id;
    const char *save_token;
    const char *name_key;
    const char *desc_key;
    int max_level;
    int base_cost;
    int cost_step;
);

META_STRUCT(AchievementMetadata,
    AchievementId id;
    const char *save_token;
    const char *name_key;
    const char *desc_key;
);

META_STRUCT(Resources,
    TextureResource font_atlas;
    AudioClip sfx[SOUND_EFFECT_COUNT];
    AudioClip music[MUSIC_TRACK_COUNT];
    TextureResource player_ships[SHIP_COUNT];
    TextureResource enemy_jelly;
    TextureResource enemy_spore;
    TextureResource enemy_larva;
    TextureResource enemy_medusa;
    TextureResource enemy_crystal;
    TextureResource enemy_protocol;
    TextureResource enemy_manta;
    TextureResource enemy_sentinel;
    TextureResource enemy_razorwing;
    TextureResource enemy_orbiter;
    TextureResource enemy_tendril;
    TextureResource enemy_broodpod;
    TextureResource boss_1;
    TextureResource boss_2;
    TextureResource boss_3;
    TextureResource boss_4;
    TextureResource boss_5;
    TextureResource boss_final;
    TextureResource bullet_player;
    TextureResource bullet_enemy;
    TextureResource bullet_jelly;
    TextureResource bullet_vortex;
    TextureResource bullet_brood;
    TextureResource bullet_crystal;
    TextureResource bullet_protocol;
    TextureResource bullet_core;
    TextureResource missile;
    TextureResource fragment;
    TextureResource repair;
    TextureResource panel;
    TextureResource attack_banner;
    TextureResource backgrounds[5];
);

META_STRUCT(ProgramOptions,
    bool hidden;
    int frame_limit;
    bool autostart;
    char inspect_view[32];
    char screenshot_path[MAX_PATH_SIZE];
);

META_STRUCT(AudioState,
    bool enabled;
    bool subsystem_ready;
    SDL_AudioStream *stream;
    SDL_Mutex *mutex;
    SDL_AudioSpec mix_spec;
    AudioVoice music_voice;
    AudioVoice sfx_voices[MAX_AUDIO_VOICES];
    MusicTrackId current_music;
    float music_gain;
    float sfx_gain;
    float enemy_shot_cooldown;
);

META_STRUCT(GameState,
    SDL_Window *window;
    SDL_Renderer *renderer;
    Resources resources;
    AudioState audio;
    LanguageCatalog languages[LANGUAGE_COUNT];
    LanguageId current_language;
    MenuPanel menu_panel;
    int menu_index;
    GarageTab garage_tab;
    int garage_ship_index;
    int garage_upgrade_index;
    int difficulty_index;
    int records[DIFFICULTY_COUNT];
    bool difficulty_cleared[DIFFICULTY_COUNT];
    bool achievements[ACHIEVEMENT_COUNT];
    int meta_credits;
    ShipId selected_ship;
    bool ships_unlocked[SHIP_COUNT];
    bool ships_owned[SHIP_COUNT];
    int hangar_upgrades[HANGAR_UPGRADE_COUNT];
    InputState input;
    Player player;
    Bullet player_bullets[MAX_PLAYER_BULLETS];
    Bullet enemy_bullets[MAX_ENEMY_BULLETS];
    Enemy enemies[MAX_ENEMIES];
    Particle particles[MAX_PARTICLES];
    Fragment fragments[MAX_FRAGMENTS];
    Stage stages[MAX_STAGES];
    int stage_count;
    int stage_index;
    Stage *current_stage;
    GameStatus status;
    UpgradeMetadata selection[MAX_UPGRADE_CHOICES];
    int selection_count;
    bool selection_special;
    int score;
    int kills;
    int stages_cleared;
    float stage_time;
    char message[MAX_MESSAGE_SIZE];
    float message_time;
    int combo;
    float combo_timer;
    int best_combo;
    bool new_record;
    bool final_score_recorded;
    int run_credits_earned;
    bool run_credits_awarded;
    bool attract_mode;
    float menu_idle_time;
    float attract_decision_time;
    float attract_target_x;
    float attract_target_y;
    int next_extend_score;
    int fragments_collected_run;
    int graze_count;
    int stage_graze;
    float graze_multiplier;
    int bombs_remaining;
    bool took_hull_damage_stage;
    float attack_flash_time;
    char current_attack_key[MAX_TEXT_KEY];
    float total_time;
    float run_time;
    int frame_counter;
    int frame_limit;
    int konami_progress;
    char base_path[MAX_PATH_SIZE];
    RUNTIME_DIRECTORY_LIST(RUNTIME_DIRECTORY_FIELD)
    char languages_dir[MAX_PATH_SIZE];
    bool running;
);

META_PROPERTY(TextureResource, int, width)
META_PROPERTY(TextureResource, int, height)
META_PROPERTY(GameState, GameStatus, status)

META_STATIC_ASSERT(DIFFICULTY_COUNT == 5, "Difficulty count must match record storage");
META_STATIC_ASSERT(LANGUAGE_COUNT == 2, "Language count must match catalogs");

extern const DifficultyConfig DIFFICULTIES[DIFFICULTY_COUNT];
extern const UpgradeMetadata NORMAL_UPGRADES[NORMAL_UPGRADE_COUNT];
extern const UpgradeMetadata SPECIAL_UPGRADES[SPECIAL_UPGRADE_COUNT];
extern const ShipMetadata SHIPS[SHIP_COUNT];
extern const HangarUpgradeMetadata HANGAR_UPGRADES[HANGAR_UPGRADE_COUNT];
extern const AchievementMetadata ACHIEVEMENTS[ACHIEVEMENT_COUNT];

static inline const char *difficulty_token(DifficultyId id) {
    return DifficultyId_str[(int) id];
}

float clampf(float value, float minimum, float maximum);
float sqr_distance(float x1, float y1, float x2, float y2);
float distancef(float x1, float y1, float x2, float y2);
float lerpf(float a, float b, float factor);
void normalize_vector(float x, float y, float *out_x, float *out_y);
float randf_range(float minimum, float maximum);
int rand_int(int exclusive_max);

bool initialize_paths(GameState *state);
bool build_asset_path(const GameState *state, char *out, size_t size, const char *filename);
bool build_language_path(const GameState *state, char *out, size_t size, const char *filename);
bool build_save_path(const GameState *state, char *out, size_t size, const char *filename);

bool load_languages(GameState *state);
const DifficultyConfig *current_difficulty(const GameState *state);
const char *text_value(const GameState *state, const char *key);
void text_valuef(const GameState *state, char *out, size_t size, const char *key, ...);
const char *difficulty_name(const GameState *state);
const char *difficulty_description(const GameState *state);
float difficulty_health_factor(const GameState *state);
float difficulty_speed_factor(const GameState *state);
float difficulty_fire_rate_factor(const GameState *state);
float difficulty_damage_factor(const GameState *state);
float difficulty_score_factor(const GameState *state);
void load_profile_state(GameState *state);
void save_profile_state(const GameState *state);
void load_records(GameState *state);
void save_records(const GameState *state);
void load_achievements(GameState *state);
void save_achievements(const GameState *state);
int current_record(const GameState *state);
int unlocked_achievement_count(const GameState *state);
bool ship_is_available(const GameState *state, ShipId id);
bool ship_is_owned(const GameState *state, ShipId id);
int hangar_upgrade_cost(const GameState *state, HangarUpgradeId id);
void garage_move(GameState *state, int direction);
void garage_switch_tab(GameState *state, int direction);
void garage_activate(GameState *state);
void clear_input(GameState *state);
void show_message(GameState *state, float duration, const char *format, ...);
void change_language(GameState *state, int direction);
void change_difficulty(GameState *state, int direction);
bool difficulty_is_unlocked(const GameState *state, DifficultyId id);
void mark_difficulty_cleared(GameState *state, DifficultyId id);
void unlock_everything(GameState *state);

bool load_resources(GameState *state);
void destroy_resources(GameState *state);
const char *boss_name(const GameState *state, BossStyle style);
bool init_audio(GameState *state);
void shutdown_audio(GameState *state);
void play_sound_effect(GameState *state, SoundEffectId id, float gain);
void set_music_track(GameState *state, MusicTrackId track);
void sync_music(GameState *state);

void build_campaign(GameState *state);
Player make_player(const GameState *state);
void start_next_stage(GameState *state);
void begin_run(GameState *state, bool attract_mode);
void go_to_menu(GameState *state);

void reset_campaign(GameState *state);
void apply_upgrade(GameState *state, UpgradeMetadata upgrade);
void trigger_dodge(GameState *state);
void use_burst(GameState *state);
void update_game(GameState *state, float dt);

void render_game(GameState *state);

#endif
