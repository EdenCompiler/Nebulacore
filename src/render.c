#include "nebulacore.h"

enum {
    PIXEL_FONT_CELL_W = 14,
    PIXEL_FONT_CELL_H = 22,
    PIXEL_FONT_COLUMNS = 16,
    PIXEL_FONT_MAX_LINES = 32
};

typedef struct PixelFontLine {
    char text[MAX_TEXT_VALUE];
    int glyph_count;
} PixelFontLine;

static const uint32_t PIXEL_FONT_CODEPOINTS[] = {
    32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47,
    48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63,
    64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79,
    80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95,
    96, 97, 98, 99, 100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111,
    112, 113, 114, 115, 116, 117, 118, 119, 120, 121, 122, 123, 124, 125, 126,
    0x00B7, 0x00DA, 0x00E1, 0x00E3, 0x00E7, 0x00E9, 0x00EA, 0x00ED, 0x00F3,
    0x00F4, 0x00F5, 0x00FA, 0x2022, 0x2190, 0x2191, 0x2192, 0x2193
};

static float pixel_font_scale(void) {
    return 1.0f;
}

static float pixel_font_advance(void) {
    return (float) PIXEL_FONT_CELL_W * pixel_font_scale();
}

static float pixel_font_line_height(void) {
    return ((float) PIXEL_FONT_CELL_H * pixel_font_scale()) + 2.0f;
}

static void format_time_string(float time_value, char *out, size_t size) {
    int total_seconds = (int) floorf(time_value);
    int minutes = total_seconds / 60;
    int seconds = total_seconds % 60;

    snprintf(out, size, "%02d:%02d", minutes, seconds);
}

static TextureResource *background_resource(GameState *state) {
    int sector = 1;

    if (state->current_stage != NULL) {
        sector = state->current_stage->sector;
    }
    sector = (int) clampf((float) sector, 1.0f, 5.0f);
    return &state->resources.backgrounds[sector - 1];
}

static TextureResource *enemy_texture(Resources *resources, const Enemy *enemy) {
    if (enemy->boss_style != BOSS_NONE) {
        switch (enemy->boss_style) {
            case BOSS_JELLY_PRIME: return &resources->boss_1;
            case BOSS_VORTEX_LARVA: return &resources->boss_2;
            case BOSS_NEBULA_MOTHER: return &resources->boss_3;
            case BOSS_PULSING_CRYSTAL: return &resources->boss_4;
            case BOSS_EXTINCTION_PROTOCOL: return &resources->boss_5;
            case BOSS_NEBULA_CORE: return &resources->boss_final;
            default: return &resources->boss_1;
        }
    }

    switch (enemy->type) {
        case ENEMY_JELLY:
        case ENEMY_MINI_JELLY:
            return &resources->enemy_jelly;
        case ENEMY_SPORE:
            return &resources->enemy_spore;
        case ENEMY_LARVA:
            return &resources->enemy_larva;
        case ENEMY_MEDUSA:
            return &resources->enemy_medusa;
        case ENEMY_CRYSTAL:
            return &resources->enemy_crystal;
        case ENEMY_PROTOCOL:
            return &resources->enemy_protocol;
        case ENEMY_MANTA:
            return &resources->enemy_manta;
        case ENEMY_SENTINEL:
            return &resources->enemy_sentinel;
        case ENEMY_RAZORWING:
            return &resources->enemy_razorwing;
        case ENEMY_ORBITER:
            return &resources->enemy_orbiter;
        case ENEMY_TENDRIL:
            return &resources->enemy_tendril;
        case ENEMY_BROODPOD:
            return &resources->enemy_broodpod;
        default:
            return &resources->enemy_jelly;
    }
}

static TextureResource *fragment_texture(Resources *resources, const Fragment *fragment) {
    return fragment->kind == FRAGMENT_REPAIR ? &resources->repair : &resources->fragment;
}

static TextureResource *enemy_bullet_texture(Resources *resources, const Bullet *bullet) {
    switch (bullet->style) {
        case BULLET_STYLE_JELLY:
            return &resources->bullet_jelly;
        case BULLET_STYLE_VORTEX:
            return &resources->bullet_vortex;
        case BULLET_STYLE_BROOD:
            return &resources->bullet_brood;
        case BULLET_STYLE_CRYSTAL:
            return &resources->bullet_crystal;
        case BULLET_STYLE_PROTOCOL:
            return &resources->bullet_protocol;
        case BULLET_STYLE_CORE:
            return &resources->bullet_core;
        default:
            return &resources->bullet_enemy;
    }
}

static TextureResource *player_ship_texture(Resources *resources, ShipId id) {
    int index = (int) id;

    if (index < 0 || index >= SHIP_COUNT) {
        index = 0;
    }
    return &resources->player_ships[index];
}

static void draw_texture_centered(SDL_Renderer *renderer, const TextureResource *resource, float x, float y, float scale) {
    SDL_FRect dest;
    float width = TextureResource_get_width(resource) * scale;
    float height = TextureResource_get_height(resource) * scale;

    if (resource->texture == NULL) {
        return;
    }

    dest.x = x - (width * 0.5f);
    dest.y = y - (height * 0.5f);
    dest.w = width;
    dest.h = height;
    SDL_RenderTexture(renderer, resource->texture, NULL, &dest);
}

static void draw_rect(SDL_Renderer *renderer, float x, float y, float width, float height, Uint8 r, Uint8 g, Uint8 b, Uint8 a) {
    SDL_FRect rect = { x, y, width, height };
    SDL_SetRenderDrawColor(renderer, r, g, b, a);
    SDL_RenderFillRect(renderer, &rect);
}

static int collect_laser_emitters(const Player *player, bool focused, float *offsets) {
    float offset_scale = focused ? 0.74f : 1.0f;
    int count = 0;

    offsets[count++] = 0.0f;
    if (player->dual_cannon) {
        offsets[count++] = -14.0f * offset_scale;
        offsets[count++] = 14.0f * offset_scale;
    }
    if (player->spread_level >= 1) {
        offsets[count++] = -10.0f * offset_scale;
        offsets[count++] = 10.0f * offset_scale;
    }
    if (player->spread_level >= 2) {
        offsets[count++] = -18.0f * offset_scale;
        offsets[count++] = 18.0f * offset_scale;
    }
    return count;
}

static const char *next_utf8_codepoint(const char *text, uint32_t *codepoint) {
    const unsigned char *bytes = (const unsigned char *) text;

    if (bytes[0] == '\0') {
        *codepoint = 0;
        return text;
    }
    if (bytes[0] < 0x80) {
        *codepoint = bytes[0];
        return text + 1;
    }
    if ((bytes[0] & 0xE0) == 0xC0 && (bytes[1] & 0xC0) == 0x80) {
        *codepoint = ((uint32_t) (bytes[0] & 0x1F) << 6) |
                     (uint32_t) (bytes[1] & 0x3F);
        return text + 2;
    }
    if ((bytes[0] & 0xF0) == 0xE0 &&
        (bytes[1] & 0xC0) == 0x80 &&
        (bytes[2] & 0xC0) == 0x80) {
        *codepoint = ((uint32_t) (bytes[0] & 0x0F) << 12) |
                     ((uint32_t) (bytes[1] & 0x3F) << 6) |
                     (uint32_t) (bytes[2] & 0x3F);
        return text + 3;
    }
    if ((bytes[0] & 0xF8) == 0xF0 &&
        (bytes[1] & 0xC0) == 0x80 &&
        (bytes[2] & 0xC0) == 0x80 &&
        (bytes[3] & 0xC0) == 0x80) {
        *codepoint = ((uint32_t) (bytes[0] & 0x07) << 18) |
                     ((uint32_t) (bytes[1] & 0x3F) << 12) |
                     ((uint32_t) (bytes[2] & 0x3F) << 6) |
                     (uint32_t) (bytes[3] & 0x3F);
        return text + 4;
    }

    *codepoint = '?';
    return text + 1;
}

static int pixel_font_glyph_index(uint32_t codepoint) {
    if (codepoint >= 32 && codepoint <= 126) {
        return (int) (codepoint - 32);
    }

    for (size_t i = 95; i < META_ARRAY_COUNT(PIXEL_FONT_CODEPOINTS); ++i) {
        if (PIXEL_FONT_CODEPOINTS[i] == codepoint) {
            return (int) i;
        }
    }
    return '?' - 32;
}

static void draw_pixel_font_glyph(GameState *state, uint32_t codepoint, float x, float y, SDL_Color color) {
    TextureResource *atlas = &state->resources.font_atlas;
    SDL_FRect src;
    SDL_FRect dest;
    int index;

    if (atlas->texture == NULL) {
        return;
    }
    index = pixel_font_glyph_index(codepoint);

    src.x = (float) ((index % PIXEL_FONT_COLUMNS) * PIXEL_FONT_CELL_W);
    src.y = (float) ((index / PIXEL_FONT_COLUMNS) * PIXEL_FONT_CELL_H);
    src.w = (float) PIXEL_FONT_CELL_W;
    src.h = (float) PIXEL_FONT_CELL_H;
    dest.x = x;
    dest.y = y;
    dest.w = (float) PIXEL_FONT_CELL_W * pixel_font_scale();
    dest.h = (float) PIXEL_FONT_CELL_H * pixel_font_scale();
    SDL_SetTextureColorMod(atlas->texture, color.r, color.g, color.b);
    SDL_SetTextureAlphaMod(atlas->texture, color.a);
    SDL_RenderTexture(state->renderer, atlas->texture, &src, &dest);
}

static bool is_dark_color(SDL_Color c) {
    return (int) c.r + (int) c.g + (int) c.b < 360;
}

static void draw_text_line(GameState *state, const char *text, float x, float y, SDL_Color color) {
    const char *cursor = text;
    float draw_x = x;
    bool dark_text = is_dark_color(color);

    while (*cursor != '\0') {
        uint32_t codepoint;
        cursor = next_utf8_codepoint(cursor, &codepoint);
        if (codepoint == 0) {
            break;
        }
        if (codepoint == ' ') {
            draw_x += pixel_font_advance();
            continue;
        }

        if (!dark_text) {
            SDL_Color shadow = { 12, 15, 25, color.a };
            draw_pixel_font_glyph(state, codepoint, draw_x + 1.0f, y + 1.0f, shadow);
        }
        draw_pixel_font_glyph(state, codepoint, draw_x, y, color);
        draw_x += pixel_font_advance();
    }
}

static void append_bytes(char *dest, int *dest_len, const char *source, int source_len) {
    int capacity = MAX_TEXT_VALUE - 1;
    int copy_count = source_len;

    if (*dest_len >= capacity || source_len <= 0) {
        return;
    }
    if (*dest_len + copy_count > capacity) {
        copy_count = capacity - *dest_len;
    }
    memcpy(dest + *dest_len, source, (size_t) copy_count);
    *dest_len += copy_count;
    dest[*dest_len] = '\0';
}

static void store_line(PixelFontLine *lines, int *line_count, const char *text, int glyph_count) {
    if (*line_count >= PIXEL_FONT_MAX_LINES) {
        return;
    }

    snprintf(lines[*line_count].text, sizeof(lines[*line_count].text), "%s", text);
    lines[*line_count].glyph_count = glyph_count;
    *line_count += 1;
}

static void flush_layout_word(PixelFontLine *lines, int *line_count,
                              char *current_text, int *current_len, int *current_glyphs,
                              char *word_text, int *word_len, int *word_glyphs,
                              int glyph_limit) {
    if (*word_len <= 0 || *word_glyphs <= 0) {
        return;
    }

    if (*current_glyphs > 0 && glyph_limit > 0 && (*current_glyphs + 1 + *word_glyphs) > glyph_limit) {
        store_line(lines, line_count, current_text, *current_glyphs);
        current_text[0] = '\0';
        *current_len = 0;
        *current_glyphs = 0;
    }

    if (*current_glyphs > 0) {
        append_bytes(current_text, current_len, " ", 1);
        *current_glyphs += 1;
    }
    append_bytes(current_text, current_len, word_text, *word_len);
    *current_glyphs += *word_glyphs;
    word_text[0] = '\0';
    *word_len = 0;
    *word_glyphs = 0;
}

static int layout_text_lines(const char *text, int wrap_width, PixelFontLine *lines) {
    char current_text[MAX_TEXT_VALUE] = "";
    char word_text[MAX_TEXT_VALUE] = "";
    int current_len = 0;
    int current_glyphs = 0;
    int word_len = 0;
    int word_glyphs = 0;
    int glyph_limit = 0;
    int line_count = 0;
    const char *cursor = text;

    memset(lines, 0, sizeof(PixelFontLine) * PIXEL_FONT_MAX_LINES);

    if (wrap_width > 0) {
        glyph_limit = (int) floorf((float) wrap_width / pixel_font_advance());
        if (glyph_limit < 1) {
            glyph_limit = 1;
        }
    }

    while (*cursor != '\0') {
        const char *next;
        uint32_t codepoint;
        int byte_count;

        next = next_utf8_codepoint(cursor, &codepoint);
        byte_count = (int) (next - cursor);

        if (codepoint == '\n') {
            flush_layout_word(lines, &line_count, current_text, &current_len, &current_glyphs, word_text, &word_len, &word_glyphs, glyph_limit);
            store_line(lines, &line_count, current_text, current_glyphs);
            current_text[0] = '\0';
            word_text[0] = '\0';
            current_len = 0;
            current_glyphs = 0;
            word_len = 0;
            word_glyphs = 0;
            cursor = next;
            continue;
        }
        if (codepoint == ' ') {
            flush_layout_word(lines, &line_count, current_text, &current_len, &current_glyphs, word_text, &word_len, &word_glyphs, glyph_limit);
            cursor = next;
            continue;
        }

        append_bytes(word_text, &word_len, cursor, byte_count);
        word_glyphs += 1;
        cursor = next;
    }

    flush_layout_word(lines, &line_count, current_text, &current_len, &current_glyphs, word_text, &word_len, &word_glyphs, glyph_limit);
    if (current_glyphs > 0 || line_count == 0) {
        store_line(lines, &line_count, current_text, current_glyphs);
    }
    return line_count;
}

static void draw_text(GameState *state, const char *text, float x, float y, SDL_Color color, bool centered) {
    PixelFontLine lines[PIXEL_FONT_MAX_LINES];
    int line_count = layout_text_lines(text, 0, lines);

    for (int i = 0; i < line_count; ++i) {
        float line_width = (float) lines[i].glyph_count * pixel_font_advance();
        float line_x = centered ? x - (line_width * 0.5f) : x;
        draw_text_line(state, lines[i].text, line_x, y + ((float) i * pixel_font_line_height()), color);
    }
}

static int wrapped_text_height(GameState *state, const char *text, int wrap_width) {
    PixelFontLine lines[PIXEL_FONT_MAX_LINES];
    int line_count = layout_text_lines(text, wrap_width, lines);

    (void) state;
    return (int) ceilf((float) line_count * pixel_font_line_height());
}

static void draw_text_wrapped(GameState *state, const char *text, float x, float y, int wrap_width, SDL_Color color, bool centered) {
    PixelFontLine lines[PIXEL_FONT_MAX_LINES];
    int line_count = layout_text_lines(text, wrap_width, lines);

    for (int i = 0; i < line_count; ++i) {
        float line_width = (float) lines[i].glyph_count * pixel_font_advance();
        float line_x = centered ? x - (line_width * 0.5f) : x;
        draw_text_line(state, lines[i].text, line_x, y + ((float) i * pixel_font_line_height()), color);
    }
}

static void draw_background(GameState *state) {
    TextureResource *background = background_resource(state);
    float height = (float) TextureResource_get_height(background);
    float offset = (float) (((int) lroundf(state->total_time * 42.0f)) % TextureResource_get_height(background));
    SDL_FRect top = { 0.0f, -offset, (float) WINDOW_WIDTH, height };
    SDL_FRect bottom = { 0.0f, -offset + height, (float) WINDOW_WIDTH, height };

    SDL_RenderTexture(state->renderer, background->texture, NULL, &top);
    SDL_RenderTexture(state->renderer, background->texture, NULL, &bottom);
}

/* ============================================================
   Touhou-style UI helpers
   ============================================================ */

static const SDL_Color TH_PARCHMENT  = { 245, 232, 208, 248 };
static const SDL_Color TH_CREAM      = { 252, 244, 224, 255 };
static const SDL_Color TH_PINK_HOT   = { 235, 100, 145, 255 };
static const SDL_Color TH_PINK_DEEP  = { 175,  60, 105, 255 };
static const SDL_Color TH_INK        = {  28,  18,  40, 255 };
static const SDL_Color TH_INK_SOFT   = {  72,  48,  80, 255 };
static const SDL_Color TH_RED        = { 200,  65,  90, 255 };
static const SDL_Color TH_GOLD       = { 200, 140,  40, 255 };
static const SDL_Color TH_NAVY       = {  80,  40, 110, 255 };
static const SDL_Color TH_TEAL       = {  50, 140, 170, 255 };
static const SDL_Color TH_SHADOW     = {  20,  10,  30, 170 };

static void fill_rect_c(GameState *state, float x, float y, float w, float h, SDL_Color c) {
    SDL_FRect r = { x, y, w, h };
    SDL_SetRenderDrawColor(state->renderer, c.r, c.g, c.b, c.a);
    SDL_RenderFillRect(state->renderer, &r);
}

static void stroke_rect_c(GameState *state, float x, float y, float w, float h, SDL_Color c, int thickness) {
    SDL_SetRenderDrawColor(state->renderer, c.r, c.g, c.b, c.a);
    for (int i = 0; i < thickness; ++i) {
        SDL_FRect r = { x + (float) i, y + (float) i, w - (float) (i * 2), h - (float) (i * 2) };
        SDL_RenderRect(state->renderer, &r);
    }
}

static void draw_th_panel(GameState *state, float x, float y, float w, float h) {
    fill_rect_c(state, x + 5.0f, y + 6.0f, w, h, TH_SHADOW);
    fill_rect_c(state, x, y, w, h, TH_PARCHMENT);
    stroke_rect_c(state, x, y, w, h, TH_PINK_HOT, 3);
    stroke_rect_c(state, x + 5.0f, y + 5.0f, w - 10.0f, h - 10.0f, TH_PINK_DEEP, 1);
    fill_rect_c(state, x - 4.0f, y - 4.0f, 12.0f, 12.0f, TH_PINK_HOT);
    fill_rect_c(state, x + w - 8.0f, y - 4.0f, 12.0f, 12.0f, TH_PINK_HOT);
    fill_rect_c(state, x - 4.0f, y + h - 8.0f, 12.0f, 12.0f, TH_PINK_HOT);
    fill_rect_c(state, x + w - 8.0f, y + h - 8.0f, 12.0f, 12.0f, TH_PINK_HOT);
    fill_rect_c(state, x - 2.0f, y - 2.0f, 8.0f, 8.0f, TH_CREAM);
    fill_rect_c(state, x + w - 6.0f, y - 2.0f, 8.0f, 8.0f, TH_CREAM);
    fill_rect_c(state, x - 2.0f, y + h - 6.0f, 8.0f, 8.0f, TH_CREAM);
    fill_rect_c(state, x + w - 6.0f, y + h - 6.0f, 8.0f, 8.0f, TH_CREAM);
}

static void draw_th_banner(GameState *state, float x, float y, float w, float h, const char *text, SDL_Color text_color) {
    fill_rect_c(state, x + 4.0f, y + 4.0f, w, h, TH_SHADOW);
    fill_rect_c(state, x, y, w, h, TH_PINK_DEEP);
    fill_rect_c(state, x + 3.0f, y + 3.0f, w - 6.0f, h - 6.0f, TH_PINK_HOT);
    fill_rect_c(state, x + 6.0f, y + 6.0f, w - 12.0f, h - 12.0f, TH_CREAM);
    stroke_rect_c(state, x, y, w, h, TH_INK, 1);
    /* scroll-end triangles */
    for (int i = 0; i < 6; ++i) {
        fill_rect_c(state, x - 6.0f + (float) i, y + h * 0.5f - (float) (6 - i), 1.0f, (float) ((6 - i) * 2), TH_PINK_DEEP);
        fill_rect_c(state, x + w + (float) i, y + h * 0.5f - (float) (6 - i), 1.0f, (float) ((6 - i) * 2), TH_PINK_DEEP);
    }
    if (text != NULL) {
        SDL_Color shadow_save = TH_INK;
        (void) shadow_save;
        /* draw_text is below; forward declared via existing definitions */
        draw_text(state, text, x + w * 0.5f, y + (h - pixel_font_line_height()) * 0.5f, text_color, true);
    }
}

static void draw_th_cursor(GameState *state, float x, float y) {
    fill_rect_c(state, x,        y + 4.0f,  4.0f, 8.0f, TH_RED);
    fill_rect_c(state, x + 4.0f, y + 6.0f,  4.0f, 4.0f, TH_RED);
    fill_rect_c(state, x + 8.0f, y + 7.0f,  3.0f, 2.0f, TH_RED);
    fill_rect_c(state, x + 1.0f, y + 5.0f,  2.0f, 6.0f, TH_PINK_HOT);
}

static void draw_th_bar(GameState *state, float x, float y, float w, float h, float fill_ratio, SDL_Color fill_color) {
    fill_rect_c(state, x, y, w, h, TH_PINK_DEEP);
    fill_rect_c(state, x + 1.0f, y + 1.0f, w - 2.0f, h - 2.0f, TH_PARCHMENT);
    float fw = (w - 4.0f) * fmaxf(0.0f, fminf(1.0f, fill_ratio));
    fill_rect_c(state, x + 2.0f, y + 2.0f, fw, h - 4.0f, fill_color);
}

static void draw_th_dot(GameState *state, float x, float y, SDL_Color c) {
    fill_rect_c(state, x - 2.0f, y - 1.0f, 4.0f, 2.0f, c);
    fill_rect_c(state, x - 1.0f, y - 2.0f, 2.0f, 4.0f, c);
}

static void render_entities(GameState *state) {
    Resources *resources = &state->resources;

    for (int i = 0; i < MAX_FRAGMENTS; ++i) {
        if (state->fragments[i].active) {
            draw_texture_centered(
                state->renderer,
                fragment_texture(resources, &state->fragments[i]),
                state->fragments[i].x,
                state->fragments[i].y,
                state->fragments[i].kind == FRAGMENT_REPAIR ? 0.82f : 0.75f
            );
        }
    }

    for (int i = 0; i < MAX_PLAYER_BULLETS; ++i) {
        Bullet *bullet = &state->player_bullets[i];
        if (!bullet->active) {
            continue;
        }
        draw_texture_centered(state->renderer, bullet->homing ? &resources->missile : &resources->bullet_player, bullet->x, bullet->y, bullet->homing ? 0.72f : 0.70f);
    }

    for (int i = 0; i < MAX_ENEMY_BULLETS; ++i) {
        Bullet *bullet = &state->enemy_bullets[i];
        if (bullet->active) {
            draw_texture_centered(
                state->renderer,
                enemy_bullet_texture(resources, bullet),
                bullet->x,
                bullet->y,
                fmaxf(0.54f, bullet->radius / 14.0f)
            );
        }
    }

    for (int i = 0; i < MAX_ENEMIES; ++i) {
        Enemy *enemy = &state->enemies[i];
        if (enemy->active) {
            TextureResource *tex = enemy_texture(resources, enemy);
            if (tex->texture != NULL) {
                if (enemy->slow_timer > 0.0f) {
                    SDL_SetTextureColorMod(tex->texture, 150, 210, 255);
                } else {
                    SDL_SetTextureColorMod(tex->texture, 255, 255, 255);
                }
            }
            draw_texture_centered(state->renderer, tex, enemy->x, enemy->y, enemy->boss_style != BOSS_NONE ? 0.92f : 0.84f);
        }
    }

    if (state->player.laser && state->player.laser_flash > 0.0f && GameState_get_status(state) == STATUS_PLAYING) {
        bool focused = state->input.focus && !state->attract_mode;
        float beam_alpha = 160.0f * clampf(state->player.laser_flash / 0.14f, 0.0f, 1.0f);
        float beam_width = focused ? 10.0f : 16.0f;
        float inner_width = focused ? 4.0f : 6.0f;
        float offsets[7];
        int count = collect_laser_emitters(&state->player, focused, offsets);

        for (int i = 0; i < count; ++i) {
            float beam_x = state->player.x + offsets[i];
            float height = fmaxf(0.0f, state->player.y - 24.0f);

            draw_rect(state->renderer, beam_x - (beam_width * 0.5f), 0.0f, beam_width, height, 94, 235, 255, (Uint8) beam_alpha);
            draw_rect(state->renderer, beam_x - (inner_width * 0.5f), 0.0f, inner_width, height, 255, 255, 255, (Uint8) fminf(255.0f, beam_alpha + 56.0f));
        }
    }

    if (state->player.tractor_beam) {
        float radius = state->player.pickup_radius > 0.0f ? state->player.pickup_radius : 80.0f;
        float pulse = 0.5f + 0.5f * sinf(state->total_time * 3.4f);
        Uint8 alpha = (Uint8) (32.0f + pulse * 56.0f);
        int segments = 40;
        for (int s = 0; s < segments; ++s) {
            float t = (float) s / (float) segments * (float) (M_PI * 2.0);
            float rx = state->player.x + cosf(t) * radius;
            float ry = state->player.y + sinf(t) * radius;
            draw_rect(state->renderer, rx - 1.0f, ry - 1.0f, 2.0f, 2.0f, 90, 240, 255, alpha);
        }
    }

    if (state->player.invuln < 0.01f || (((int) floorf(state->player.invuln * 20.0f)) % 2) == 1) {
        draw_texture_centered(state->renderer, player_ship_texture(resources, state->player.ship_id), state->player.x, state->player.y, 0.84f);
        if (state->input.focus && !state->attract_mode) {
            draw_rect(state->renderer, state->player.x - 2.0f, state->player.y - 2.0f, 4.0f, 4.0f, 255, 255, 255, 255);
            draw_rect(state->renderer, state->player.x - 7.0f, state->player.y - 1.0f, 14.0f, 2.0f, 150, 235, 255, 220);
            draw_rect(state->renderer, state->player.x - 1.0f, state->player.y - 7.0f, 2.0f, 14.0f, 150, 235, 255, 220);
        }
    }

    for (int i = 0; i < MAX_PARTICLES; ++i) {
        Particle *particle = &state->particles[i];
        if (!particle->active) {
            continue;
        }
        draw_rect(
            state->renderer,
            particle->x,
            particle->y,
            particle->size,
            particle->size,
            particle->r,
            particle->g,
            particle->b,
            (Uint8) lroundf(255.0f * (particle->life / fmaxf(0.001f, particle->max_life)))
        );
    }
}

static void render_hud(GameState *state) {
    SDL_Color ink = TH_INK;
    SDL_Color cream = TH_CREAM;
    SDL_Color red = TH_RED;
    char buffer[256];
    char time_buffer[32];
    Stage *stage = state->current_stage;

    /* Top score banner */
    fill_rect_c(state, 0.0f, 0.0f, 480.0f, 36.0f, TH_PINK_DEEP);
    fill_rect_c(state, 0.0f, 32.0f, 480.0f, 4.0f, TH_PINK_HOT);
    fill_rect_c(state, 6.0f, 4.0f, 468.0f, 26.0f, TH_PARCHMENT);

    format_time_string(state->run_time, time_buffer, sizeof(time_buffer));
    snprintf(buffer, sizeof(buffer), "%08d", state->score);
    draw_text(state, buffer, 14.0f, 8.0f, ink, false);
    draw_text(state, time_buffer, 240.0f, 8.0f, ink, true);
    if (stage != NULL) {
        if (stage->type == STAGE_BOSS || stage->type == STAGE_FINAL_BOSS) {
            snprintf(buffer, sizeof(buffer), "S%d %s", stage->sector, text_value(state, "hud.chefe"));
        } else if (stage->type == STAGE_CHALLENGE) {
            snprintf(buffer, sizeof(buffer), "S%d *", stage->sector);
        } else {
            snprintf(buffer, sizeof(buffer), "S%d-W%d", stage->sector, stage->number);
        }
        float w = (float) strlen(buffer) * pixel_font_advance();
        draw_text(state, buffer, 466.0f - w, 8.0f, ink, false);
    }

    /* Bottom info panel */
    fill_rect_c(state, 0.0f, 740.0f, 480.0f, 60.0f, TH_PINK_DEEP);
    fill_rect_c(state, 0.0f, 740.0f, 480.0f, 4.0f, TH_PINK_HOT);
    fill_rect_c(state, 6.0f, 746.0f, 468.0f, 48.0f, TH_PARCHMENT);

    /* Row 1 (y=750): lives + shield + combo + graze */
    for (int i = 0; i < state->player.lives && i < 6; ++i) {
        float lx = 14.0f + (float) i * 14.0f;
        fill_rect_c(state, lx, 754.0f, 10.0f, 10.0f, TH_RED);
        fill_rect_c(state, lx + 2.0f, 752.0f, 6.0f, 2.0f, TH_PINK_HOT);
    }
    if (state->player.barrier_max > 0) {
        snprintf(buffer, sizeof(buffer), "S%d", state->player.barrier);
        draw_text(state, buffer, 116.0f, 750.0f, TH_TEAL, false);
    }
    if (state->combo > 0) {
        snprintf(buffer, sizeof(buffer), "x%d", state->combo);
        draw_text(state, buffer, 240.0f, 750.0f, TH_RED, true);
    }
    snprintf(buffer, sizeof(buffer), "G%d  x%.1f", state->graze_count, state->graze_multiplier);
    float gw = (float) strlen(buffer) * pixel_font_advance();
    draw_text(state, buffer, 466.0f - gw, 750.0f,
              state->graze_multiplier > 1.5f ? TH_GOLD : TH_PINK_HOT, false);

    /* Row 2 (y=778): burst + dodge bars */
    float burst_ratio = state->player.burst_charge / fmaxf(1.0f, state->player.burst_charge_max);
    float dodge_ratio = state->player.dodge_cooldown > 0.0f
        ? 1.0f - clampf(state->player.dodge_timer / state->player.dodge_cooldown, 0.0f, 1.0f)
        : 1.0f;
    draw_text(state, "B", 14.0f, 778.0f, ink, false);
    draw_th_bar(state, 32.0f, 780.0f, 180.0f, 12.0f, burst_ratio,
                burst_ratio >= 1.0f ? TH_GOLD : TH_PINK_HOT);
    draw_text(state, "D", 226.0f, 778.0f, ink, false);
    draw_th_bar(state, 244.0f, 780.0f, 220.0f, 12.0f, dodge_ratio,
                dodge_ratio >= 1.0f ? TH_TEAL : TH_INK_SOFT);
    (void) cream;

    /* Boss healthbar overlay */
    for (int i = 0; i < MAX_ENEMIES; ++i) {
        Enemy *enemy = &state->enemies[i];
        if (enemy->active && enemy->boss_style != BOSS_NONE) {
            float hp_ratio = enemy->hp / fmaxf(1.0f, enemy->max_hp);
            const char *bname = boss_name(state, enemy->boss_style);
            int name_h = wrapped_text_height(state, bname, 440);
            float panel_h = (float) name_h + 36.0f;
            float bar_y = 50.0f + (float) name_h + 4.0f;
            fill_rect_c(state, 0.0f, 42.0f, 480.0f, panel_h + 4.0f, TH_SHADOW);
            fill_rect_c(state, 6.0f, 46.0f, 468.0f, panel_h, TH_PARCHMENT);
            stroke_rect_c(state, 6.0f, 46.0f, 468.0f, panel_h, TH_PINK_HOT, 2);
            draw_text_wrapped(state, bname, 240.0f, 50.0f, 440, red, true);
            draw_th_bar(state, 14.0f, bar_y, 452.0f, 12.0f, hp_ratio, TH_PINK_HOT);

            if (state->current_attack_key[0] != '\0') {
                const char *atxt = text_value(state, state->current_attack_key);
                int atk_h = wrapped_text_height(state, atxt, 420);
                float banner_y = 46.0f + panel_h + 4.0f;
                fill_rect_c(state, 24.0f, banner_y, 432.0f, (float) atk_h + 12.0f, TH_SHADOW);
                fill_rect_c(state, 28.0f, banner_y + 2.0f, 424.0f, (float) atk_h + 8.0f, TH_NAVY);
                draw_text_wrapped(state, atxt, 240.0f, banner_y + 6.0f, 420, cream, true);
            }
            break;
        }
    }
}

static void render_menu_title(GameState *state) {
    draw_th_banner(state, 28.0f, 18.0f, 424.0f, 50.0f, text_value(state, "menu.titulo"), TH_INK);
}

static void render_menu_main(GameState *state, int unlocked) {
    const char *items[MENU_ITEM_COUNT] = {
        "menu.item.start",
        "menu.item.garage",
        "menu.item.difficulty",
        "menu.item.language",
        "menu.item.records",
        "menu.item.achievements"
    };
    char buffer[256];

    /* Portrait + stats card */
    draw_th_panel(state, 28.0f, 108.0f, 200.0f, 132.0f);
    draw_texture_centered(state->renderer, player_ship_texture(&state->resources, state->selected_ship), 128.0f, 158.0f, 0.78f);
    draw_text(state, text_value(state, SHIPS[state->selected_ship].name_key), 128.0f, 210.0f, TH_INK, true);

    draw_th_panel(state, 252.0f, 108.0f, 200.0f, 132.0f);
    snprintf(buffer, sizeof(buffer), "BEST  %d", current_record(state));
    draw_text(state, buffer, 352.0f, 120.0f, TH_INK, true);
    snprintf(buffer, sizeof(buffer), "CRED  %d", state->meta_credits);
    draw_text(state, buffer, 352.0f, 152.0f, TH_INK, true);
    snprintf(buffer, sizeof(buffer), "ACH  %d/%d", unlocked, ACHIEVEMENT_COUNT);
    draw_text(state, buffer, 352.0f, 184.0f, TH_INK, true);
    draw_text(state, difficulty_name(state), 352.0f, 216.0f, TH_RED, true);

    /* Menu list panel */
    draw_th_panel(state, 28.0f, 256.0f, 424.0f, 290.0f);
    for (int i = 0; i < MENU_ITEM_COUNT; ++i) {
        float item_y = 272.0f + (float) i * 40.0f;
        bool selected = (i == state->menu_index);
        SDL_Color color = selected ? TH_RED : TH_INK;

        if (selected) {
            fill_rect_c(state, 44.0f, item_y - 4.0f, 392.0f, 34.0f, TH_CREAM);
            draw_th_cursor(state, 52.0f, item_y);
        }
        if (i == 2) {
            snprintf(buffer, sizeof(buffer), "%s    %s", text_value(state, items[i]), difficulty_name(state));
        } else if (i == 3) {
            snprintf(buffer, sizeof(buffer), "%s    %s",
                     text_value(state, items[i]),
                     state->current_language == LANGUAGE_PT_BR ? text_value(state, "menu.pt") : text_value(state, "menu.en"));
        } else {
            snprintf(buffer, sizeof(buffer), "%s", text_value(state, items[i]));
        }
        draw_text(state, buffer, 240.0f, item_y + 2.0f, color, true);
    }

    /* Info panel — difficulty desc + context tip */
    draw_th_panel(state, 28.0f, 562.0f, 424.0f, 178.0f);
    float info_y = 576.0f;
    draw_text_wrapped(state, difficulty_description(state), 240.0f, info_y, 380, TH_INK_SOFT, true);
    info_y += (float) wrapped_text_height(state, difficulty_description(state), 380) + 10.0f;

    const char *context_tip;
    if (state->menu_index == 2) context_tip = "menu.troca_dificuldade";
    else if (state->menu_index == 3) context_tip = "menu.troca_idioma";
    else context_tip = "menu.dica_1";
    draw_text_wrapped(state, text_value(state, context_tip), 240.0f, info_y, 380, TH_RED, true);

    /* Demo countdown footer outside panel */
    text_valuef(state, buffer, sizeof(buffer), "menu.demo_hint", (int) ceilf(fmaxf(0.0f, 10.0f - state->menu_idle_time)));
    draw_text(state, buffer, 240.0f, 760.0f, TH_GOLD, true);
}

static void render_menu_garage(GameState *state) {
    ShipId ship_id = (ShipId) state->garage_ship_index;
    HangarUpgradeId upgrade_id = (HangarUpgradeId) state->garage_upgrade_index;
    char buffer[256];

    /* Title strip + credits */
    draw_th_banner(state, 28.0f, 112.0f, 424.0f, 36.0f, text_value(state, "menu.garage.title"), TH_INK);
    snprintf(buffer, sizeof(buffer), "%s: %d", text_value(state, "menu.creditos"), state->meta_credits);
    draw_text(state, buffer, 240.0f, 156.0f, TH_GOLD, true);

    /* Tabs */
    bool is_ships = state->garage_tab == GARAGE_TAB_SHIPS;
    float ship_tab_x = 60.0f, up_tab_x = 256.0f;
    fill_rect_c(state, ship_tab_x, 184.0f, 168.0f, 28.0f, is_ships ? TH_PINK_HOT : TH_PINK_DEEP);
    fill_rect_c(state, ship_tab_x + 2.0f, 186.0f, 164.0f, 24.0f, is_ships ? TH_CREAM : TH_PARCHMENT);
    draw_text(state, text_value(state, "menu.garage.ships"), ship_tab_x + 84.0f, 190.0f, is_ships ? TH_RED : TH_INK_SOFT, true);
    fill_rect_c(state, up_tab_x, 184.0f, 168.0f, 28.0f, !is_ships ? TH_PINK_HOT : TH_PINK_DEEP);
    fill_rect_c(state, up_tab_x + 2.0f, 186.0f, 164.0f, 24.0f, !is_ships ? TH_CREAM : TH_PARCHMENT);
    draw_text(state, text_value(state, "menu.garage.upgrades"), up_tab_x + 84.0f, 190.0f, !is_ships ? TH_RED : TH_INK_SOFT, true);

    if (is_ships) {
        /* List */
        draw_th_panel(state, 28.0f, 224.0f, 220.0f, 320.0f);
        for (int i = 0; i < SHIP_COUNT; ++i) {
            float row_y = 240.0f + (float) i * 36.0f;
            bool selected = (i == state->garage_ship_index);
            if (selected) {
                fill_rect_c(state, 40.0f, row_y - 4.0f, 196.0f, 32.0f, TH_CREAM);
                draw_th_cursor(state, 46.0f, row_y);
            }
            draw_text(state, text_value(state, SHIPS[i].name_key), 60.0f, row_y + 2.0f, selected ? TH_RED : TH_INK, false);
        }

        /* Portrait + status */
        draw_th_panel(state, 264.0f, 224.0f, 188.0f, 320.0f);
        draw_texture_centered(state->renderer, player_ship_texture(&state->resources, ship_id), 358.0f, 300.0f, 1.20f);
        draw_text(state, text_value(state, SHIPS[ship_id].name_key), 358.0f, 380.0f, TH_RED, true);

        if (!ship_is_available(state, ship_id)) {
            draw_text(state, text_value(state, "menu.garage.locked"), 358.0f, 420.0f, TH_RED, true);
            draw_text(state, text_value(state, "menu.garage.unlock_with"), 358.0f, 446.0f, TH_INK_SOFT, true);
            draw_text_wrapped(state, boss_name(state, SHIPS[ship_id].unlock_boss), 358.0f, 470.0f, 168, TH_INK, true);
        } else if (!ship_is_owned(state, ship_id)) {
            draw_text(state, text_value(state, "menu.garage.cost"), 358.0f, 430.0f, TH_INK_SOFT, true);
            snprintf(buffer, sizeof(buffer), "%d", SHIPS[ship_id].cost);
            draw_text(state, buffer, 358.0f, 466.0f, TH_GOLD, true);
        } else if (state->selected_ship == ship_id) {
            draw_text(state, text_value(state, "menu.garage.selected"), 358.0f, 450.0f, TH_RED, true);
        } else {
            draw_text(state, text_value(state, "menu.garage.owned"), 358.0f, 450.0f, TH_INK, true);
        }

        /* Description footer */
        draw_th_panel(state, 28.0f, 562.0f, 424.0f, 158.0f);
        draw_text_wrapped(state, text_value(state, SHIPS[ship_id].desc_key), 240.0f, 580.0f, 400, TH_INK, true);
    } else {
        /* Upgrade list */
        draw_th_panel(state, 28.0f, 224.0f, 424.0f, 200.0f);
        for (int i = 0; i < HANGAR_UPGRADE_COUNT; ++i) {
            float row_y = 240.0f + (float) i * 40.0f;
            bool selected = (i == state->garage_upgrade_index);
            if (selected) {
                fill_rect_c(state, 44.0f, row_y - 4.0f, 392.0f, 36.0f, TH_CREAM);
                draw_th_cursor(state, 52.0f, row_y);
            }
            snprintf(buffer, sizeof(buffer), "%s  %d/%d",
                     text_value(state, HANGAR_UPGRADES[i].name_key),
                     state->hangar_upgrades[HANGAR_UPGRADES[i].id],
                     HANGAR_UPGRADES[i].max_level);
            draw_text(state, buffer, 80.0f, row_y + 2.0f, selected ? TH_RED : TH_INK, false);
        }

        /* Detail */
        draw_th_panel(state, 28.0f, 442.0f, 424.0f, 278.0f);
        draw_text(state, text_value(state, HANGAR_UPGRADES[upgrade_id].name_key), 240.0f, 462.0f, TH_RED, true);
        draw_text_wrapped(state, text_value(state, HANGAR_UPGRADES[upgrade_id].desc_key), 240.0f, 502.0f, 400, TH_INK, true);
        if (state->hangar_upgrades[upgrade_id] >= HANGAR_UPGRADES[upgrade_id].max_level) {
            draw_text(state, text_value(state, "menu.garage.maxed"), 240.0f, 680.0f, TH_RED, true);
        } else {
            snprintf(buffer, sizeof(buffer), "%s: %d", text_value(state, "menu.garage.cost"), hangar_upgrade_cost(state, upgrade_id));
            draw_text(state, buffer, 240.0f, 680.0f, TH_GOLD, true);
        }
    }

    draw_text(state, text_value(state, "menu.back"), 240.0f, 750.0f, TH_GOLD, true);

    if (state->message_time > 0.0f) {
        fill_rect_c(state, 60.0f, 92.0f, 360.0f, 24.0f, TH_PINK_HOT);
        draw_text(state, state->message, 240.0f, 96.0f, TH_CREAM, true);
    }
}

static void render_menu_records(GameState *state) {
    char buffer[256];

    draw_th_banner(state, 28.0f, 112.0f, 424.0f, 36.0f, text_value(state, "menu.records.title"), TH_INK);

    draw_th_panel(state, 28.0f, 188.0f, 424.0f, 540.0f);
    for (int i = 0; i < DIFFICULTY_COUNT; ++i) {
        float row_y = 220.0f + (float) i * 64.0f;
        bool current = (i == state->difficulty_index);
        bool unlocked = difficulty_is_unlocked(state, (DifficultyId) i);
        if (current) {
            fill_rect_c(state, 44.0f, row_y - 6.0f, 392.0f, 48.0f, TH_CREAM);
            draw_th_cursor(state, 52.0f, row_y + 12.0f);
        }
        SDL_Color name_color = unlocked ? (current ? TH_RED : TH_INK) : TH_INK_SOFT;
        draw_text(state, text_value(state, DIFFICULTIES[i].name_key), 80.0f, row_y, name_color, false);
        if (unlocked) {
            snprintf(buffer, sizeof(buffer), "%d", state->records[i]);
            float w = (float) strlen(buffer) * pixel_font_advance();
            draw_text(state, buffer, 420.0f - w, row_y, TH_GOLD, false);
        } else {
            snprintf(buffer, sizeof(buffer), "%s", text_value(state, "menu.locked"));
            float w = (float) strlen(buffer) * pixel_font_advance();
            draw_text(state, buffer, 420.0f - w, row_y, TH_RED, false);
        }
        if (i < DIFFICULTY_COUNT - 1) {
            for (int d = 0; d < 8; ++d) {
                draw_th_dot(state, 100.0f + (float) d * 36.0f, row_y + 42.0f, TH_PINK_DEEP);
            }
        }
    }
    draw_text(state, text_value(state, "menu.back"), 240.0f, 750.0f, TH_GOLD, true);
}

static void render_menu_achievements(GameState *state, int unlocked) {
    char buffer[256];

    draw_th_banner(state, 28.0f, 112.0f, 424.0f, 36.0f, text_value(state, "menu.achievements.title"), TH_INK);
    snprintf(buffer, sizeof(buffer), "%d / %d", unlocked, ACHIEVEMENT_COUNT);
    draw_text(state, buffer, 240.0f, 156.0f, TH_GOLD, true);

    draw_th_panel(state, 28.0f, 188.0f, 424.0f, 540.0f);
    float entry_y = 202.0f;
    for (int i = 0; i < ACHIEVEMENT_COUNT; ++i) {
        bool got = state->achievements[i];
        SDL_Color name_color = got ? TH_RED : TH_INK;
        fill_rect_c(state, 44.0f, entry_y - 2.0f, 16.0f, 16.0f, got ? TH_GOLD : TH_PARCHMENT);
        stroke_rect_c(state, 44.0f, entry_y - 2.0f, 16.0f, 16.0f, TH_PINK_DEEP, 1);
        if (got) {
            fill_rect_c(state, 48.0f, entry_y + 2.0f, 8.0f, 8.0f, TH_RED);
        }
        draw_text(state, text_value(state, ACHIEVEMENTS[i].name_key), 70.0f, entry_y, name_color, false);
        draw_text_wrapped(state, text_value(state, ACHIEVEMENTS[i].desc_key), 70.0f, entry_y + 22.0f, 380, TH_INK_SOFT, false);
        entry_y += 22.0f + (float) wrapped_text_height(state, text_value(state, ACHIEVEMENTS[i].desc_key), 380) + 6.0f;
    }
    draw_text(state, text_value(state, "menu.back"), 240.0f, 750.0f, TH_GOLD, true);
}

static void render_menu(GameState *state) {
    int unlocked = unlocked_achievement_count(state);

    /* Soft tint over background so panels read clearly */
    fill_rect_c(state, 0.0f, 0.0f, 480.0f, 800.0f, ((SDL_Color){8, 10, 30, 175}));

    render_menu_title(state);

    if (state->menu_panel == MENU_PANEL_MAIN) {
        render_menu_main(state, unlocked);
    } else if (state->menu_panel == MENU_PANEL_GARAGE) {
        render_menu_garage(state);
    } else if (state->menu_panel == MENU_PANEL_RECORDS) {
        render_menu_records(state);
    } else {
        render_menu_achievements(state, unlocked);
    }
}

static void render_selection(GameState *state) {
    char buffer[256];

    /* Dim playfield behind */
    fill_rect_c(state, 0.0f, 88.0f, 480.0f, 652.0f, ((SDL_Color){8, 6, 24, 190}));

    draw_th_banner(state, 32.0f, 130.0f, 416.0f, 40.0f,
                   text_value(state, state->selection_special ? "painel.modulo" : "painel.melhoria"),
                   TH_INK);
    draw_th_panel(state, 32.0f, 188.0f, 416.0f, 460.0f);

    float item_y = 208.0f;
    for (int i = 0; i < state->selection_count; ++i) {
        float entry_top = item_y - 8.0f;
        fill_rect_c(state, 46.0f, entry_top, 388.0f, 4.0f, TH_PINK_HOT);
        snprintf(buffer, sizeof(buffer), "%d.  %s", i + 1, text_value(state, state->selection[i].name_key));
        draw_text(state, buffer, 60.0f, item_y, TH_RED, false);
        draw_text_wrapped(state, text_value(state, state->selection[i].desc_key), 240.0f, item_y + 26.0f, 360, TH_INK, true);
        item_y += 26.0f + (float) wrapped_text_height(state, text_value(state, state->selection[i].desc_key), 360) + 20.0f;
    }

    draw_text(state,
              text_value(state, state->selection_special ? "painel.modulo_dica" : "painel.melhoria_dica"),
              240.0f, 668.0f, TH_GOLD, true);
}

static void render_pause(GameState *state) {
    fill_rect_c(state, 0.0f, 0.0f, 480.0f, 800.0f, ((SDL_Color){4, 4, 18, 180}));

    draw_th_banner(state, 60.0f, 232.0f, 360.0f, 44.0f, text_value(state, "pause.titulo"), TH_INK);
    draw_th_panel(state, 36.0f, 292.0f, 408.0f, 310.0f);
    draw_text(state, text_value(state, "pause.dica"), 240.0f, 312.0f, TH_RED, true);

    float help_y = 358.0f;
    draw_text_wrapped(state, text_value(state, "pause.ajuda_1"), 240.0f, help_y, 360, TH_INK, true);
    help_y += (float) wrapped_text_height(state, text_value(state, "pause.ajuda_1"), 360) + 18.0f;
    draw_text_wrapped(state, text_value(state, "pause.ajuda_2"), 240.0f, help_y, 360, TH_INK_SOFT, true);
}

static void render_end_screens(GameState *state) {
    char buffer[256];
    char time_buffer[32];

    fill_rect_c(state, 0.0f, 0.0f, 480.0f, 800.0f, ((SDL_Color){4, 4, 18, 200}));
    format_time_string(state->run_time, time_buffer, sizeof(time_buffer));

    bool victory = (GameState_get_status(state) != STATUS_GAME_OVER);
    const char *title_key = victory ? "vitoria.titulo" : "fim.titulo";

    draw_th_banner(state, 32.0f, 180.0f, 416.0f, 46.0f, text_value(state, title_key), victory ? TH_INK : TH_INK);
    draw_th_panel(state, 32.0f, 244.0f, 416.0f, 380.0f);

    /* Score block */
    snprintf(buffer, sizeof(buffer), "%08d", state->score);
    draw_text(state, buffer, 240.0f, 264.0f, TH_RED, true);

    /* Stat rows */
    float row = 304.0f;
    const struct { const char *key; const char *fmt; long val; const char *str; } rows[] = {
        { "fim.recorde",      "%ld",     current_record(state),        NULL },
        { "fim.melhor_combo", "%ldx",    state->best_combo,            NULL },
        { "fim.tempo",        NULL,      0,                            time_buffer },
        { "fim.dificuldade",  NULL,      0,                            difficulty_name(state) },
        { "fim.nave",         NULL,      0,                            text_value(state, SHIPS[state->player.ship_id].name_key) },
        { "menu.achievements", NULL,     0,                            NULL },
    };
    for (int i = 0; i < (int) (sizeof(rows) / sizeof(rows[0])); ++i) {
        draw_text(state, text_value(state, rows[i].key), 60.0f, row, TH_INK_SOFT, false);
        char val_buf[64];
        if (i == 5) {
            snprintf(val_buf, sizeof(val_buf), "%d/%d", unlocked_achievement_count(state), ACHIEVEMENT_COUNT);
        } else if (rows[i].str != NULL) {
            snprintf(val_buf, sizeof(val_buf), "%s", rows[i].str);
        } else {
            snprintf(val_buf, sizeof(val_buf), rows[i].fmt, rows[i].val);
        }
        float w = (float) strlen(val_buf) * pixel_font_advance();
        draw_text(state, val_buf, 420.0f - w, row, TH_INK, false);
        row += 30.0f;
    }

    /* Credits row */
    snprintf(buffer, sizeof(buffer), "+%d  /  %d", state->run_credits_earned, state->meta_credits);
    draw_text(state, text_value(state, "fim.creditos"), 60.0f, row, TH_INK_SOFT, false);
    float vw = (float) strlen(buffer) * pixel_font_advance();
    draw_text(state, buffer, 420.0f - vw, row, TH_GOLD, false);

    if (state->new_record) {
        draw_text(state, text_value(state, "fim.novo_recorde"), 240.0f, 600.0f, TH_RED, true);
    }
    draw_text(state, text_value(state, victory ? "vitoria.dica" : "fim.dica"), 240.0f, 656.0f, TH_GOLD, true);
}

void render_game(GameState *state) {
    SDL_SetRenderDrawColor(state->renderer, 5, 8, 18, 255);
    SDL_RenderClear(state->renderer);
    draw_background(state);
    if (GameState_get_status(state) != STATUS_MENU) {
        render_entities(state);
    }

    if (GameState_get_status(state) == STATUS_MENU) {
        render_menu(state);
    } else {
        render_hud(state);
        if (state->attract_mode) {
            SDL_Color demo = { 255, 220, 150, 255 };
            draw_text(state, text_value(state, "menu.demo"), 240.0f, 184.0f, demo, true);
        }
        if (state->message_time > 0.0f) {
            SDL_Color color = { 255, 250, 200, 255 };
            draw_text(state, state->message, 240.0f, 228.0f, color, true);
        }
        if (GameState_get_status(state) == STATUS_SELECTION) {
            render_selection(state);
        }
        if (GameState_get_status(state) == STATUS_PAUSED) {
            render_pause(state);
        }
        if (GameState_get_status(state) == STATUS_GAME_OVER || GameState_get_status(state) == STATUS_VICTORY) {
            render_end_screens(state);
        }
    }

    SDL_RenderPresent(state->renderer);
}
