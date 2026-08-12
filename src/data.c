#include "nebulacore.h"

#include <ctype.h>
#include <sys/stat.h>
#include <sys/types.h>

const DifficultyConfig DIFFICULTIES[DIFFICULTY_COUNT] = {
    { easy,      "dificuldade.easy.nome",      "dificuldade.easy.desc",      0.82f, 0.92f, 0.88f, 0.78f, 0.80f, 5, true,  true  },
    { normal,    "dificuldade.normal.nome",    "dificuldade.normal.desc",    1.05f, 1.02f, 1.04f, 1.00f, 1.00f, 3, true,  true  },
    { frenetico, "dificuldade.frenetico.nome", "dificuldade.frenetico.desc", 1.28f, 1.14f, 1.18f, 1.40f, 1.45f, 3, true,  true  },
    { abissal,   "dificuldade.abissal.nome",   "dificuldade.abissal.desc",   1.58f, 1.26f, 1.32f, 1.85f, 2.00f, 2, false, true  },
    { lunatic,   "dificuldade.lunatic.nome",   "dificuldade.lunatic.desc",   1.92f, 1.40f, 1.50f, 2.40f, 2.75f, 1, false, false }
};

const UpgradeMetadata NORMAL_UPGRADES[NORMAL_UPGRADE_COUNT] = {
    { UPGRADE_DUAL_CANNON, "upgrade.duplo.nome", "upgrade.duplo.desc", false },
    { UPGRADE_TRIPLE_SPREAD, "upgrade.spread.nome", "upgrade.spread.desc", false },
    { UPGRADE_CONTINUOUS_LASER, "upgrade.laser.nome", "upgrade.laser.desc", false },
    { UPGRADE_FIRE_RATE, "upgrade.cadencia.nome", "upgrade.cadencia.desc", false },
    { UPGRADE_TRACTOR_BEAM, "upgrade.trator.nome", "upgrade.trator.desc", false },
    { UPGRADE_CRITICAL_DAMAGE, "upgrade.critico.nome", "upgrade.critico.desc", false },
    { UPGRADE_PLASMA_BOMB, "upgrade.plasma.nome", "upgrade.plasma.desc", false },
    { UPGRADE_AUTOSEEK, "upgrade.autobusca.nome", "upgrade.autobusca.desc", false },
    { UPGRADE_ELECTRIC_CHAIN, "upgrade.corrente.nome", "upgrade.corrente.desc", false },
    { UPGRADE_ICE_FIELD, "upgrade.gelo.nome", "upgrade.gelo.desc", false },
    { UPGRADE_PLASMA_MIRROR, "upgrade.espelho.nome", "upgrade.espelho.desc", false },
    { UPGRADE_OVERCHARGED_CORE, "upgrade.sobrecarga.nome", "upgrade.sobrecarga.desc", false },
    { UPGRADE_TWIN_LANCE, "upgrade.lanca.nome", "upgrade.lanca.desc", false },
    { UPGRADE_SCATTER_MINES, "upgrade.minas.nome", "upgrade.minas.desc", false },
    { UPGRADE_FROST_LANCE, "upgrade.gelolanca.nome", "upgrade.gelolanca.desc", false }
};

const UpgradeMetadata SPECIAL_UPGRADES[SPECIAL_UPGRADE_COUNT] = {
    { UPGRADE_PRISM_CORE, "upgrade.prisma.nome", "upgrade.prisma.desc", true },
    { UPGRADE_SINGULARITY_DRIVE, "upgrade.singularidade.nome", "upgrade.singularidade.desc", true },
    { UPGRADE_PHASE_ASSIST, "upgrade.fase.nome", "upgrade.fase.desc", true },
    { UPGRADE_IONIC_MESH, "upgrade.ionica.nome", "upgrade.ionica.desc", true }
};

const ShipMetadata SHIPS[SHIP_COUNT] = {
    { SHIP_CORE_9, "core_9", "ship.core9.nome", "ship.core9.desc", "player/core-9.png", 0, BOSS_NONE, true, true },
    { SHIP_ASTER, "aster", "ship.aster.nome", "ship.aster.desc", "player/aster-runner.png", 90, BOSS_NONE, true, false },
    { SHIP_BULWARK, "bulwark", "ship.bulwark.nome", "ship.bulwark.desc", "player/bulwark-rx.png", 120, BOSS_NONE, true, false },
    { SHIP_MANTIS, "mantis", "ship.mantis.nome", "ship.mantis.desc", "player/mantis-rig.png", 160, BOSS_NEBULA_MOTHER, false, false },
    { SHIP_PRISM, "prism", "ship.prism.nome", "ship.prism.desc", "player/prism-7.png", 190, BOSS_PULSING_CRYSTAL, false, false },
    { SHIP_NULLSPEAR, "nullspear", "ship.nullspear.nome", "ship.nullspear.desc", "player/null-spear.png", 230, BOSS_EXTINCTION_PROTOCOL, false, false }
};

const HangarUpgradeMetadata HANGAR_UPGRADES[HANGAR_UPGRADE_COUNT] = {
    { HANGAR_BURST_CAPACITOR, "burst_capacitor", "garage.upgrade.burst.nome", "garage.upgrade.burst.desc", 3, 80, 55 },
    { HANGAR_PLATING, "plating", "garage.upgrade.plating.nome", "garage.upgrade.plating.desc", 2, 110, 85 },
    { HANGAR_SALVAGE_GRID, "salvage_grid", "garage.upgrade.salvage.nome", "garage.upgrade.salvage.desc", 3, 95, 65 },
    { HANGAR_OVERCLOCKER, "overclocker", "garage.upgrade.overclock.nome", "garage.upgrade.overclock.desc", 3, 100, 70 }
};

const AchievementMetadata ACHIEVEMENTS[ACHIEVEMENT_COUNT] = {
    { ACH_FIRST_BLOOD, "first_blood", "achievement.first_blood.nome", "achievement.first_blood.desc" },
    { ACH_SECTOR_ONE, "sector_one", "achievement.sector_one.nome", "achievement.sector_one.desc" },
    { ACH_COMBO_15, "combo_15", "achievement.combo_15.nome", "achievement.combo_15.desc" },
    { ACH_COLLECTOR, "collector", "achievement.collector.nome", "achievement.collector.desc" },
    { ACH_FLAWLESS_BOSS, "flawless_boss", "achievement.flawless_boss.nome", "achievement.flawless_boss.desc" },
    { ACH_CLEAR_RUN, "clear_run", "achievement.clear_run.nome", "achievement.clear_run.desc" },
    { ACH_ABYSSAL_CLEAR, "abyssal_clear", "achievement.abyssal_clear.nome", "achievement.abyssal_clear.desc" }
};

static bool join_path(char *out, size_t size, const char *directory, const char *name) {
    const size_t directory_length = strlen(directory);
    const bool needs_separator = directory_length > 0 &&
        directory[directory_length - 1] != '/' &&
        directory[directory_length - 1] != '\\';
    const int written = snprintf(out, size, "%s%s%s", directory, needs_separator ? "/" : "", name);

    return written >= 0 && (size_t) written < size;
}

static const char *profile_save_filename(void) {
    return "profile.save";
}

static const ShipMetadata *find_ship_by_token(const char *token) {
    for (int i = 0; i < SHIP_COUNT; ++i) {
        if (strcmp(token, SHIPS[i].save_token) == 0) {
            return &SHIPS[i];
        }
    }
    return NULL;
}

static void initialize_profile_defaults(GameState *state) {
    memset(state->records, 0, sizeof(state->records));
    memset(state->achievements, 0, sizeof(state->achievements));
    memset(state->difficulty_cleared, 0, sizeof(state->difficulty_cleared));
    memset(state->ships_unlocked, 0, sizeof(state->ships_unlocked));
    memset(state->ships_owned, 0, sizeof(state->ships_owned));
    memset(state->hangar_upgrades, 0, sizeof(state->hangar_upgrades));

    state->meta_credits = 0;
    state->selected_ship = SHIP_CORE_9;
    state->garage_tab = GARAGE_TAB_SHIPS;
    state->garage_ship_index = 0;
    state->garage_upgrade_index = 0;

    for (int i = 0; i < SHIP_COUNT; ++i) {
        if (SHIPS[i].unlocked_by_default || SHIPS[i].owned_by_default) {
            state->ships_unlocked[SHIPS[i].id] = true;
        }
        if (SHIPS[i].owned_by_default) {
            state->ships_owned[SHIPS[i].id] = true;
        }
    }
}

static char *trim_in_place(char *text) {
    char *start = text;
    char *end;

    while (*start != '\0' && isspace((unsigned char) *start)) {
        ++start;
    }

    end = start + strlen(start);
    while (end > start && isspace((unsigned char) end[-1])) {
        --end;
    }
    *end = '\0';
    return start;
}

static void strip_quotes_in_place(char *text) {
    size_t length = strlen(text);
    if (length >= 2) {
        if ((text[0] == '"' && text[length - 1] == '"') ||
            (text[0] == '\'' && text[length - 1] == '\'')) {
            memmove(text, text + 1, length - 2);
            text[length - 2] = '\0';
        }
    }
}

static void catalog_add(LanguageCatalog *catalog, const char *key, const char *value) {
    TranslationEntry *entry;

    if (catalog->entry_count >= MAX_TRANSLATIONS) {
        return;
    }

    entry = &catalog->entries[catalog->entry_count++];
    snprintf(entry->key, sizeof(entry->key), "%s", key);
    snprintf(entry->value, sizeof(entry->value), "%s", value);
}

static void replace_format_tokens(const char *source, char *dest, size_t size) {
    size_t write_index = 0;

    for (size_t i = 0; source[i] != '\0' && write_index + 1 < size; ++i) {
        if (source[i] == '~') {
            if (source[i + 1] == 'd') {
                if (write_index + 2 < size) {
                    dest[write_index++] = '%';
                    dest[write_index++] = 'd';
                }
                ++i;
                continue;
            }
            if (source[i + 1] == 'a') {
                if (write_index + 2 < size) {
                    dest[write_index++] = '%';
                    dest[write_index++] = 's';
                }
                ++i;
                continue;
            }
            if (source[i + 1] == ',' && source[i + 2] == '1' && source[i + 3] == 'f') {
                if (write_index + 4 < size) {
                    dest[write_index++] = '%';
                    dest[write_index++] = '.';
                    dest[write_index++] = '1';
                    dest[write_index++] = 'f';
                }
                i += 3;
                continue;
            }
            if (source[i + 1] == '~') {
                dest[write_index++] = '~';
                ++i;
                continue;
            }
        }
        dest[write_index++] = source[i];
    }

    dest[write_index] = '\0';
}

static bool load_language_catalog(LanguageCatalog *catalog, const char *path, const char *code) {
    FILE *file = fopen(path, "r");
    char line[512];
    char section[64] = "";

    if (file == NULL) {
        return false;
    }

    memset(catalog, 0, sizeof(*catalog));
    snprintf(catalog->code, sizeof(catalog->code), "%s", code);

    while (fgets(line, sizeof(line), file) != NULL) {
        char *clean = trim_in_place(line);
        char *separator;
        char key_buffer[MAX_TEXT_KEY];

        if (clean[0] == '\0' || clean[0] == '#') {
            continue;
        }
        if (clean[0] == '[') {
            size_t length = strlen(clean);
            if (length >= 2 && clean[length - 1] == ']') {
                clean[length - 1] = '\0';
                snprintf(section, sizeof(section), "%s", trim_in_place(clean + 1));
            }
            continue;
        }

        separator = strchr(clean, '=');
        if (separator == NULL) {
            separator = strchr(clean, ':');
        }
        if (separator == NULL) {
            continue;
        }

        *separator = '\0';
        clean = trim_in_place(clean);
        separator = trim_in_place(separator + 1);
        strip_quotes_in_place(separator);

        if (clean[0] == '@') {
            snprintf(key_buffer, sizeof(key_buffer), "%s", clean);
        } else if (section[0] != '\0') {
            snprintf(key_buffer, sizeof(key_buffer), "%s.%s", section, clean);
        } else {
            snprintf(key_buffer, sizeof(key_buffer), "%s", clean);
        }
        catalog_add(catalog, key_buffer, separator);
    }

    fclose(file);
    return true;
}

static const char *catalog_lookup(const LanguageCatalog *catalog, const char *key) {
    for (int i = 0; i < catalog->entry_count; ++i) {
        if (strcmp(catalog->entries[i].key, key) == 0) {
            return catalog->entries[i].value;
        }
    }
    return NULL;
}

static bool ensure_save_directory(const GameState *state) {
    struct stat status;

    if (stat(state->save_dir, &status) == 0 && S_ISDIR(status.st_mode)) {
        return true;
    }

    if (!SDL_CreateDirectory(state->save_dir)) {
        fprintf(stderr, "Failed to create save directory %s: %s\n", state->save_dir, SDL_GetError());
        return false;
    }

    return true;
}

static int parse_legacy_record_value(const char *content, const char *token) {
    char pattern[64];
    const char *match;
    int value = 0;

    snprintf(pattern, sizeof(pattern), ":%s", token);
    match = strstr(content, pattern);
    if (match == NULL) {
        return 0;
    }
    sscanf(match, "%*[^0-9]%d", &value);
    return value;
}

static bool parse_save_assignment_line(char *line, char **out_key, char **out_value) {
    char *clean = trim_in_place(line);
    char *separator;

    if (clean[0] == '\0' || clean[0] == '#') {
        return false;
    }

    separator = strchr(clean, '=');
    if (separator == NULL) {
        return false;
    }

    *separator = '\0';
    *out_key = trim_in_place(clean);
    *out_value = trim_in_place(separator + 1);
    strip_quotes_in_place(*out_value);
    return (*out_key)[0] != '\0';
}

static bool parse_int_value(const char *text, int *out_value) {
    char *end;
    long value = strtol(text, &end, 10);

    if (end == text) {
        return false;
    }
    while (*end != '\0' && isspace((unsigned char) *end)) {
        ++end;
    }
    if (*end != '\0') {
        return false;
    }

    *out_value = (int) value;
    return true;
}

static bool load_profile_save(GameState *state) {
    char save_path[MAX_PATH_SIZE];
    FILE *file;
    char line[256];

    if (!build_save_path(state, save_path, sizeof(save_path), profile_save_filename())) {
        return false;
    }

    file = fopen(save_path, "r");
    if (file == NULL) {
        return false;
    }

    while (fgets(line, sizeof(line), file) != NULL) {
        char *key;
        char *value;
        int number;

        if (!parse_save_assignment_line(line, &key, &value)) {
            continue;
        }
        if (strcmp(key, "selected_ship") == 0) {
            const ShipMetadata *ship = find_ship_by_token(value);
            if (ship != NULL) {
                state->selected_ship = ship->id;
            }
            continue;
        }

        if (!parse_int_value(value, &number)) {
            continue;
        }

        if (strcmp(key, "credits") == 0) {
            state->meta_credits = number;
            continue;
        }

        for (int i = 0; i < DIFFICULTY_COUNT; ++i) {
            char expected_key[64];
            snprintf(expected_key, sizeof(expected_key), "record.%s", difficulty_token((DifficultyId) i));
            if (strcmp(key, expected_key) == 0) {
                state->records[i] = number;
                goto next_line;
            }
            snprintf(expected_key, sizeof(expected_key), "cleared.%s", difficulty_token((DifficultyId) i));
            if (strcmp(key, expected_key) == 0) {
                state->difficulty_cleared[i] = number > 0;
                goto next_line;
            }
        }

        for (int i = 0; i < ACHIEVEMENT_COUNT; ++i) {
            char expected_key[96];
            snprintf(expected_key, sizeof(expected_key), "achievement.%s", ACHIEVEMENTS[i].save_token);
            if (strcmp(key, expected_key) == 0) {
                state->achievements[ACHIEVEMENTS[i].id] = number > 0;
                goto next_line;
            }
        }

        for (int i = 0; i < SHIP_COUNT; ++i) {
            char unlock_key[96];
            char owned_key[96];

            snprintf(unlock_key, sizeof(unlock_key), "ship.unlock.%s", SHIPS[i].save_token);
            snprintf(owned_key, sizeof(owned_key), "ship.owned.%s", SHIPS[i].save_token);
            if (strcmp(key, unlock_key) == 0) {
                state->ships_unlocked[SHIPS[i].id] = number > 0;
                goto next_line;
            }
            if (strcmp(key, owned_key) == 0) {
                state->ships_owned[SHIPS[i].id] = number > 0;
                goto next_line;
            }
        }

        for (int i = 0; i < HANGAR_UPGRADE_COUNT; ++i) {
            char expected_key[96];
            snprintf(expected_key, sizeof(expected_key), "garage.%s", HANGAR_UPGRADES[i].save_token);
            if (strcmp(key, expected_key) == 0) {
                state->hangar_upgrades[HANGAR_UPGRADES[i].id] = number;
                goto next_line;
            }
        }

next_line:
        continue;
    }

    fclose(file);
    return true;
}

static bool load_legacy_records(const GameState *state, int *records) {
    char save_path[MAX_PATH_SIZE];
    FILE *file;
    char buffer[1024];
    size_t length;

    if (!build_save_path(state, save_path, sizeof(save_path), "recordes.sexp")) {
        return false;
    }

    file = fopen(save_path, "r");
    if (file == NULL) {
        return false;
    }

    length = fread(buffer, 1, sizeof(buffer) - 1, file);
    buffer[length] = '\0';
    fclose(file);

    for (int i = 0; i < DIFFICULTY_COUNT; ++i) {
        records[i] = parse_legacy_record_value(buffer, difficulty_token((DifficultyId) i));
    }
    return true;
}

static bool load_legacy_achievements(const GameState *state, bool *achievements) {
    char save_path[MAX_PATH_SIZE];
    FILE *file;
    char buffer[2048];
    size_t length;

    if (!build_save_path(state, save_path, sizeof(save_path), "achievements.sexp")) {
        return false;
    }

    file = fopen(save_path, "r");
    if (file == NULL) {
        return false;
    }

    length = fread(buffer, 1, sizeof(buffer) - 1, file);
    buffer[length] = '\0';
    fclose(file);

    for (int i = 0; i < ACHIEVEMENT_COUNT; ++i) {
        achievements[ACHIEVEMENTS[i].id] = parse_legacy_record_value(buffer, ACHIEVEMENTS[i].save_token) > 0;
    }
    return true;
}

static void save_profile(const GameState *state) {
    char save_path[MAX_PATH_SIZE];
    FILE *file;

    if (!build_save_path(state, save_path, sizeof(save_path), profile_save_filename())) {
        return;
    }
    if (!ensure_save_directory(state)) {
        return;
    }

    file = fopen(save_path, "w");
    if (file == NULL) {
        return;
    }

    fprintf(file, "# NebulaCore profile save\n");
    fprintf(file, "version=1\n");
    fprintf(file, "credits=%d\n", state->meta_credits);
    fprintf(file, "selected_ship=%s\n", SHIPS[state->selected_ship].save_token);
    for (int i = 0; i < DIFFICULTY_COUNT; ++i) {
        fprintf(file, "record.%s=%d\n", difficulty_token((DifficultyId) i), state->records[i]);
        fprintf(file, "cleared.%s=%d\n", difficulty_token((DifficultyId) i), state->difficulty_cleared[i] ? 1 : 0);
    }
    for (int i = 0; i < ACHIEVEMENT_COUNT; ++i) {
        fprintf(file, "achievement.%s=%d\n", ACHIEVEMENTS[i].save_token, state->achievements[ACHIEVEMENTS[i].id] ? 1 : 0);
    }
    for (int i = 0; i < SHIP_COUNT; ++i) {
        fprintf(file, "ship.unlock.%s=%d\n", SHIPS[i].save_token, state->ships_unlocked[SHIPS[i].id] ? 1 : 0);
        fprintf(file, "ship.owned.%s=%d\n", SHIPS[i].save_token, state->ships_owned[SHIPS[i].id] ? 1 : 0);
    }
    for (int i = 0; i < HANGAR_UPGRADE_COUNT; ++i) {
        fprintf(file, "garage.%s=%d\n", HANGAR_UPGRADES[i].save_token, state->hangar_upgrades[HANGAR_UPGRADES[i].id]);
    }
    fclose(file);
}

static void normalize_profile_state(GameState *state) {
    if (!state->ships_owned[SHIP_CORE_9]) {
        state->ships_owned[SHIP_CORE_9] = true;
    }
    if (!state->ships_unlocked[SHIP_CORE_9]) {
        state->ships_unlocked[SHIP_CORE_9] = true;
    }

    for (int i = 0; i < SHIP_COUNT; ++i) {
        if (state->ships_owned[SHIPS[i].id]) {
            state->ships_unlocked[SHIPS[i].id] = true;
        }
    }

    if (!state->ships_owned[state->selected_ship]) {
        state->selected_ship = SHIP_CORE_9;
    }

    for (int i = 0; i < HANGAR_UPGRADE_COUNT; ++i) {
        int max_level = HANGAR_UPGRADES[i].max_level;
        if (state->hangar_upgrades[HANGAR_UPGRADES[i].id] < 0) {
            state->hangar_upgrades[HANGAR_UPGRADES[i].id] = 0;
        } else if (state->hangar_upgrades[HANGAR_UPGRADES[i].id] > max_level) {
            state->hangar_upgrades[HANGAR_UPGRADES[i].id] = max_level;
        }
    }

    state->meta_credits = state->meta_credits < 0 ? 0 : state->meta_credits;

    if (state->difficulty_index < 0 || state->difficulty_index >= DIFFICULTY_COUNT
        || !difficulty_is_unlocked(state, (DifficultyId) state->difficulty_index)) {
        int fallback = 0;
        for (int i = DIFFICULTY_COUNT - 1; i >= 0; --i) {
            if (difficulty_is_unlocked(state, (DifficultyId) i)) {
                fallback = i;
                break;
            }
        }
        state->difficulty_index = fallback;
    }
}

void load_profile_state(GameState *state) {
    bool imported_legacy = false;

    initialize_profile_defaults(state);

    if (load_profile_save(state)) {
        normalize_profile_state(state);
        return;
    }

    imported_legacy |= load_legacy_records(state, state->records);
    imported_legacy |= load_legacy_achievements(state, state->achievements);
    normalize_profile_state(state);
    if (imported_legacy) {
        save_profile(state);
    }
}

float clampf(float value, float minimum, float maximum) {
    if (value < minimum) {
        return minimum;
    }
    if (value > maximum) {
        return maximum;
    }
    return value;
}

float sqr_distance(float x1, float y1, float x2, float y2) {
    float dx = x2 - x1;
    float dy = y2 - y1;
    return dx * dx + dy * dy;
}

float distancef(float x1, float y1, float x2, float y2) {
    return sqrtf(sqr_distance(x1, y1, x2, y2));
}

float lerpf(float a, float b, float factor) {
    return a + ((b - a) * factor);
}

void normalize_vector(float x, float y, float *out_x, float *out_y) {
    float length = sqrtf((x * x) + (y * y));

    if (length < 0.0001f) {
        *out_x = 0.0f;
        *out_y = 0.0f;
        return;
    }

    *out_x = x / length;
    *out_y = y / length;
}

float randf_range(float minimum, float maximum) {
    float t = (float) rand() / (float) RAND_MAX;
    return minimum + ((maximum - minimum) * t);
}

int rand_int(int exclusive_max) {
    if (exclusive_max <= 1) {
        return 0;
    }
    return rand() % exclusive_max;
}

bool initialize_paths(GameState *state) {
    const char *base_path = SDL_GetBasePath();

    if (base_path == NULL) {
        fprintf(stderr, "SDL_GetBasePath failed: %s\n", SDL_GetError());
        return false;
    }
    if (snprintf(state->base_path, sizeof(state->base_path), "%s", base_path) >= (int) sizeof(state->base_path)) {
        fprintf(stderr, "Executable path is too long.\n");
        return false;
    }

#define INIT_RUNTIME_DIRECTORY(field, directory_name) \
    if (!join_path(state->field, sizeof(state->field), state->base_path, directory_name)) { \
        fprintf(stderr, "Runtime path is too long for %s.\n", directory_name); \
        return false; \
    }
    RUNTIME_DIRECTORY_LIST(INIT_RUNTIME_DIRECTORY)
#undef INIT_RUNTIME_DIRECTORY

    if (!join_path(state->languages_dir, sizeof(state->languages_dir), state->assets_dir, "idiomas")) {
        fprintf(stderr, "Runtime path is too long for idiomas.\n");
        return false;
    }

    return true;
}

bool build_asset_path(const GameState *state, char *out, size_t size, const char *filename) {
    return join_path(out, size, state->assets_dir, filename);
}

bool build_language_path(const GameState *state, char *out, size_t size, const char *filename) {
    return join_path(out, size, state->languages_dir, filename);
}

bool build_save_path(const GameState *state, char *out, size_t size, const char *filename) {
    return join_path(out, size, state->save_dir, filename);
}

bool load_languages(GameState *state) {
    char pt_br_path[MAX_PATH_SIZE];
    char en_path[MAX_PATH_SIZE];

    if (!build_language_path(state, pt_br_path, sizeof(pt_br_path), "pt-br.lg") ||
        !build_language_path(state, en_path, sizeof(en_path), "en.lg")) {
        return false;
    }

    return load_language_catalog(&state->languages[LANGUAGE_PT_BR], pt_br_path, "pt-br") &&
           load_language_catalog(&state->languages[LANGUAGE_EN], en_path, "en");
}

const DifficultyConfig *current_difficulty(const GameState *state) {
    return &DIFFICULTIES[state->difficulty_index];
}

const char *text_value(const GameState *state, const char *key) {
    const char *value = catalog_lookup(&state->languages[state->current_language], key);
    return value != NULL ? value : key;
}

void text_valuef(const GameState *state, char *out, size_t size, const char *key, ...) {
    char format_buffer[MAX_TEXT_VALUE];
    va_list args;

    replace_format_tokens(text_value(state, key), format_buffer, sizeof(format_buffer));
    va_start(args, key);
    vsnprintf(out, size, format_buffer, args);
    va_end(args);
}

const char *difficulty_name(const GameState *state) {
    return text_value(state, current_difficulty(state)->name_key);
}

const char *difficulty_description(const GameState *state) {
    return text_value(state, current_difficulty(state)->desc_key);
}

float difficulty_health_factor(const GameState *state) {
    return current_difficulty(state)->health_factor;
}

float difficulty_speed_factor(const GameState *state) {
    return current_difficulty(state)->speed_factor;
}

float difficulty_fire_rate_factor(const GameState *state) {
    return current_difficulty(state)->fire_rate_factor;
}

float difficulty_damage_factor(const GameState *state) {
    return current_difficulty(state)->incoming_damage_factor;
}

float difficulty_score_factor(const GameState *state) {
    return current_difficulty(state)->score_factor;
}

void save_profile_state(const GameState *state) {
    save_profile(state);
}

void load_records(GameState *state) {
    load_profile_state(state);
}

void save_records(const GameState *state) {
    save_profile_state(state);
}

int current_record(const GameState *state) {
    return state->records[current_difficulty(state)->id];
}

void load_achievements(GameState *state) {
    load_profile_state(state);
}

void save_achievements(const GameState *state) {
    save_profile_state(state);
}

int unlocked_achievement_count(const GameState *state) {
    int count = 0;

    for (int i = 0; i < ACHIEVEMENT_COUNT; ++i) {
        if (state->achievements[i]) {
            ++count;
        }
    }
    return count;
}

bool ship_is_available(const GameState *state, ShipId id) {
    return state->ships_unlocked[id];
}

bool ship_is_owned(const GameState *state, ShipId id) {
    return state->ships_owned[id];
}

int hangar_upgrade_cost(const GameState *state, HangarUpgradeId id) {
    int level = state->hangar_upgrades[id];
    return HANGAR_UPGRADES[id].base_cost + (level * HANGAR_UPGRADES[id].cost_step);
}

static int garage_entry_count(const GameState *state) {
    return state->garage_tab == GARAGE_TAB_SHIPS ? SHIP_COUNT : HANGAR_UPGRADE_COUNT;
}

static int *garage_active_index(GameState *state) {
    return state->garage_tab == GARAGE_TAB_SHIPS ? &state->garage_ship_index : &state->garage_upgrade_index;
}

void garage_move(GameState *state, int direction) {
    int *index = garage_active_index(state);
    int count = garage_entry_count(state);
    int next;

    if (count <= 0) {
        return;
    }
    next = (*index + direction + count) % count;
    if (next != *index) {
        *index = next;
        play_sound_effect(state, SFX_MENU_MOVE, 0.34f);
    }
}

void garage_switch_tab(GameState *state, int direction) {
    int next = ((int) state->garage_tab + direction + GARAGE_TAB_COUNT) % GARAGE_TAB_COUNT;

    if (next != (int) state->garage_tab) {
        state->garage_tab = (GarageTab) next;
        play_sound_effect(state, SFX_MENU_MOVE, 0.34f);
    }
}

static void garage_show_message(GameState *state, const char *key, const char *ship_name, int value) {
    char buffer[MAX_MESSAGE_SIZE];

    if (ship_name != NULL) {
        text_valuef(state, buffer, sizeof(buffer), key, ship_name, value);
    } else {
        text_valuef(state, buffer, sizeof(buffer), key, value);
    }
    show_message(state, 1.8f, "%s", buffer);
}

static void garage_activate_ship(GameState *state, ShipId id) {
    const ShipMetadata *ship = &SHIPS[id];
    char buffer[MAX_MESSAGE_SIZE];

    if (!ship_is_available(state, id)) {
        text_valuef(state, buffer, sizeof(buffer), "mensagem.garagem_bloqueado", boss_name(state, ship->unlock_boss));
        show_message(state, 2.1f, "%s", buffer);
        return;
    }

    if (!ship_is_owned(state, id)) {
        if (state->meta_credits < ship->cost) {
            garage_show_message(state, "mensagem.garagem_sem_creditos", NULL, ship->cost);
            return;
        }
        state->meta_credits -= ship->cost;
        state->ships_owned[id] = true;
        state->selected_ship = id;
        save_profile_state(state);
        text_valuef(state, buffer, sizeof(buffer), "mensagem.garagem_comprou_nave", text_value(state, ship->name_key));
        show_message(state, 1.9f, "%s", buffer);
        play_sound_effect(state, SFX_MENU_CONFIRM, 0.50f);
        return;
    }

    state->selected_ship = id;
    save_profile_state(state);
    text_valuef(state, buffer, sizeof(buffer), "mensagem.garagem_equipou", text_value(state, ship->name_key));
    show_message(state, 1.6f, "%s", buffer);
    play_sound_effect(state, SFX_MENU_CONFIRM, 0.46f);
}

static void garage_activate_upgrade(GameState *state, HangarUpgradeId id) {
    const HangarUpgradeMetadata *upgrade = &HANGAR_UPGRADES[id];
    char buffer[MAX_MESSAGE_SIZE];
    int current_level = state->hangar_upgrades[id];
    int cost;

    if (current_level >= upgrade->max_level) {
        show_message(state, 1.7f, "%s", text_value(state, "mensagem.garagem_modulo_max"));
        return;
    }

    cost = hangar_upgrade_cost(state, id);
    if (state->meta_credits < cost) {
        garage_show_message(state, "mensagem.garagem_sem_creditos", NULL, cost);
        return;
    }

    state->meta_credits -= cost;
    state->hangar_upgrades[id] += 1;
    save_profile_state(state);
    text_valuef(
        state,
        buffer,
        sizeof(buffer),
        "mensagem.garagem_modulo",
        text_value(state, upgrade->name_key),
        state->hangar_upgrades[id]
    );
    show_message(state, 1.9f, "%s", buffer);
    play_sound_effect(state, SFX_UPGRADE_SELECT, 0.50f);
}

void garage_activate(GameState *state) {
    if (state->garage_tab == GARAGE_TAB_SHIPS) {
        garage_activate_ship(state, (ShipId) state->garage_ship_index);
    } else {
        garage_activate_upgrade(state, (HangarUpgradeId) state->garage_upgrade_index);
    }
}

void clear_input(GameState *state) {
    memset(&state->input, 0, sizeof(state->input));
}

void show_message(GameState *state, float duration, const char *format, ...) {
    va_list args;

    va_start(args, format);
    vsnprintf(state->message, sizeof(state->message), format, args);
    va_end(args);
    state->message_time = duration;
}

void change_language(GameState *state, int direction) {
    int next = ((int) state->current_language + direction + LANGUAGE_COUNT) % LANGUAGE_COUNT;

    if (next != (int) state->current_language) {
        state->current_language = (LanguageId) next;
        play_sound_effect(state, SFX_MENU_MOVE, 0.34f);
    }
}

bool difficulty_is_unlocked(const GameState *state, DifficultyId id) {
    int index = (int) id;
    if (index <= 0) return true;
    return state->difficulty_cleared[index - 1];
}

void mark_difficulty_cleared(GameState *state, DifficultyId id) {
    int index = (int) id;
    if (index < 0 || index >= DIFFICULTY_COUNT) return;
    if (state->difficulty_cleared[index]) return;
    state->difficulty_cleared[index] = true;
    save_profile_state(state);
}

void change_difficulty(GameState *state, int direction) {
    int step = direction > 0 ? 1 : (direction < 0 ? -1 : 0);
    if (step == 0) return;
    int next = state->difficulty_index;
    for (int guard = 0; guard < DIFFICULTY_COUNT; ++guard) {
        next = (next + step + DIFFICULTY_COUNT) % DIFFICULTY_COUNT;
        if (difficulty_is_unlocked(state, (DifficultyId) next)) {
            if (next != state->difficulty_index) {
                state->difficulty_index = next;
                play_sound_effect(state, SFX_MENU_MOVE, 0.34f);
            }
            return;
        }
    }
}

void unlock_everything(GameState *state) {
    for (int i = 0; i < SHIP_COUNT; ++i) {
        state->ships_unlocked[i] = true;
        state->ships_owned[i] = true;
    }
    for (int i = 0; i < HANGAR_UPGRADE_COUNT; ++i) {
        state->hangar_upgrades[i] = HANGAR_UPGRADES[i].max_level;
    }
    for (int i = 0; i < ACHIEVEMENT_COUNT; ++i) {
        state->achievements[i] = true;
    }
    for (int i = 0; i < DIFFICULTY_COUNT; ++i) {
        state->difficulty_cleared[i] = true;
    }
    state->meta_credits += 9999;
    save_profile_state(state);
    show_message(state, 2.4f, "%s", text_value(state, "mensagem.konami"));
}
