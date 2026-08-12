/*
 * generate_assets — produces every PNG under assets/ for NebulaCore.
 *
 * Port of tools/generate_assets.py. Output not byte-identical (different
 * RNG + rasterizer) but visually equivalent. Uses SDL3 + SDL3_image
 * + SDL3_ttf so no extra dependencies beyond what the game already links.
 */

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>
#include <SDL3_ttf/SDL_ttf.h>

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

#define SCREEN_W 480
#define SCREEN_H 800
#define BACKGROUND_W (SCREEN_W / 4)
#define BACKGROUND_H ((SCREEN_H * 2) / 4)

#define FONT_CELL_W 14
#define FONT_CELL_H 22
#define FONT_COLUMNS 16
#define FONT_TTF_SIZE 16

typedef struct { Uint8 r, g, b, a; } Color;
typedef struct { bool has; Color color; } OptColor;
typedef struct { int x, y; } Pt;

#define COLOR_RGB(R, G, B) ((Color){ (R), (G), (B), 255 })
#define FILL(c) ((OptColor){ true, (c) })
#define NO_FILL ((OptColor){ false, { 0, 0, 0, 0 } })

#if defined(__GNUC__) || defined(__clang__)
#define UNUSED_VAR __attribute__((unused))
#else
#define UNUSED_VAR
#endif

static const Color OUTLINE    = COLOR_RGB( 12,  15,  25);
static const Color WHITE      = COLOR_RGB(244, 246, 255);
static const Color STEEL      = COLOR_RGB(171, 188, 212);
static UNUSED_VAR const Color NAVY = COLOR_RGB( 30,  44,  83);
static const Color CYAN       = COLOR_RGB( 88, 235, 255);
static const Color TEAL       = COLOR_RGB( 80, 198, 232);
static const Color BLUE       = COLOR_RGB( 78, 124, 250);
static const Color LAVENDER   = COLOR_RGB(173, 126, 255);
static const Color MAGENTA    = COLOR_RGB(255,  88, 198);
static const Color PINK       = COLOR_RGB(255, 144, 220);
static const Color RED        = COLOR_RGB(255,  98, 130);
static const Color ORANGE     = COLOR_RGB(255, 170,  76);
static const Color YELLOW     = COLOR_RGB(255, 231, 120);
static UNUSED_VAR const Color LIME = COLOR_RGB(147, 244, 124);
static const Color GREEN      = COLOR_RGB( 82, 220, 145);
static const Color MINT       = COLOR_RGB(161, 255, 220);
static const Color PLUM       = COLOR_RGB( 88,  36, 108);
static const Color VIOLET     = COLOR_RGB(118,  76, 178);
static const Color INDIGO     = COLOR_RGB( 56,  58, 118);
static const Color SLATE      = COLOR_RGB( 64,  78, 120);
static const Color BONE       = COLOR_RGB(234, 239, 220);
static const Color PEACH      = COLOR_RGB(255, 198, 170);
static const Color AMBER      = COLOR_RGB(255, 198,  96);
static const Color ACID       = COLOR_RGB(205, 255, 114);
static const Color MOSS       = COLOR_RGB( 76, 138,  86);
static const Color CRIMSON    = COLOR_RGB(174,  38,  72);
static const Color GUNMETAL   = COLOR_RGB( 22,  28,  48);
static const Color CORAL      = COLOR_RGB(255, 126, 114);
static const Color CORE_BLACK = COLOR_RGB(  4,   8,  18);

static Color with_alpha(Color c, Uint8 a) {
    c.a = a;
    return c;
}

/* -------------------------- xorshift32 PRNG -------------------------- */

typedef struct { uint32_t state; } Rng;

static void rng_seed(Rng *rng, uint32_t seed) {
    rng->state = seed ? seed : 0xDEADBEEFu;
}

static uint32_t rng_next(Rng *rng) {
    uint32_t x = rng->state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng->state = x;
    return x;
}

static int rng_int(Rng *rng, int lo, int hi) {
    if (hi <= lo) {
        return lo;
    }
    return lo + (int) (rng_next(rng) % (uint32_t) (hi - lo + 1));
}

static int rng_range(Rng *rng, int exclusive_hi) {
    if (exclusive_hi <= 0) {
        return 0;
    }
    return (int) (rng_next(rng) % (uint32_t) exclusive_hi);
}

static float rng_float(Rng *rng) {
    return (float) (rng_next(rng) & 0xFFFFFFu) / (float) 0x1000000u;
}

/* ---------------------------- pixel ops ----------------------------- */

static void put_pixel_raw(SDL_Surface *surface, int x, int y, Color color) {
    if (x < 0 || y < 0 || x >= surface->w || y >= surface->h) {
        return;
    }
    Uint8 *base = (Uint8 *) surface->pixels;
    Uint8 *pixel = base + (size_t) y * (size_t) surface->pitch + (size_t) x * 4u;
    pixel[0] = color.r;
    pixel[1] = color.g;
    pixel[2] = color.b;
    pixel[3] = color.a;
}

static Color get_pixel(const SDL_Surface *surface, int x, int y) {
    Color c = { 0, 0, 0, 0 };
    if (x < 0 || y < 0 || x >= surface->w || y >= surface->h) {
        return c;
    }
    const Uint8 *base = (const Uint8 *) surface->pixels;
    const Uint8 *pixel = base + (size_t) y * (size_t) surface->pitch + (size_t) x * 4u;
    c.r = pixel[0];
    c.g = pixel[1];
    c.b = pixel[2];
    c.a = pixel[3];
    return c;
}

static void hline(SDL_Surface *surface, int x0, int x1, int y, Color color) {
    if (y < 0 || y >= surface->h) {
        return;
    }
    if (x0 > x1) {
        int tmp = x0; x0 = x1; x1 = tmp;
    }
    if (x1 < 0 || x0 >= surface->w) {
        return;
    }
    if (x0 < 0) x0 = 0;
    if (x1 >= surface->w) x1 = surface->w - 1;
    for (int x = x0; x <= x1; ++x) {
        put_pixel_raw(surface, x, y, color);
    }
}

/* PIL line at width=1: Bresenham, endpoints inclusive. */
static void draw_line(SDL_Surface *surface, int x0, int y0, int x1, int y1, Color color) {
    int dx = abs(x1 - x0);
    int sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0);
    int sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    int x = x0;
    int y = y0;
    for (;;) {
        put_pixel_raw(surface, x, y, color);
        if (x == x1 && y == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x += sx; }
        if (e2 <= dx) { err += dx; y += sy; }
    }
}

/* ---------------------------- rect ----------------------------- */

static void fill_rect_box(SDL_Surface *surface, int x0, int y0, int x1, int y1, Color color) {
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    for (int y = y0; y <= y1; ++y) {
        hline(surface, x0, x1, y, color);
    }
}

static void stroke_rect_box(SDL_Surface *surface, int x0, int y0, int x1, int y1, Color color) {
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    for (int x = x0; x <= x1; ++x) {
        put_pixel_raw(surface, x, y0, color);
        put_pixel_raw(surface, x, y1, color);
    }
    for (int y = y0; y <= y1; ++y) {
        put_pixel_raw(surface, x0, y, color);
        put_pixel_raw(surface, x1, y, color);
    }
}

static void rect_shape(SDL_Surface *surface, int x0, int y0, int x1, int y1, OptColor fill, OptColor outline) {
    if (fill.has) {
        fill_rect_box(surface, x0, y0, x1, y1, fill.color);
    }
    if (outline.has) {
        stroke_rect_box(surface, x0, y0, x1, y1, outline.color);
    }
}

/* ---------------------------- ellipse ----------------------------- */

/* PIL ellipse uses inclusive bbox (x0,y0)..(x1,y1). Width = x1-x0, height = y1-y0. */
static void ellipse_fill(SDL_Surface *surface, int x0, int y0, int x1, int y1, Color color) {
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    float cx = (float) (x0 + x1) * 0.5f;
    float cy = (float) (y0 + y1) * 0.5f;
    float rx = (float) (x1 - x0) * 0.5f;
    float ry = (float) (y1 - y0) * 0.5f;
    if (rx < 0.5f) rx = 0.5f;
    if (ry < 0.5f) ry = 0.5f;
    for (int y = y0; y <= y1; ++y) {
        float dy = ((float) y - cy) / ry;
        float disc = 1.0f - dy * dy;
        if (disc <= 0.0f) continue;
        float dx = sqrtf(disc) * rx;
        int left = (int) lroundf(cx - dx);
        int right = (int) lroundf(cx + dx);
        if (left > right) continue;
        hline(surface, left, right, y, color);
    }
}

static void ellipse_outline(SDL_Surface *surface, int x0, int y0, int x1, int y1, Color color) {
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    float cx = (float) (x0 + x1) * 0.5f;
    float cy = (float) (y0 + y1) * 0.5f;
    float rx = (float) (x1 - x0) * 0.5f;
    float ry = (float) (y1 - y0) * 0.5f;
    if (rx < 0.5f && ry < 0.5f) {
        put_pixel_raw(surface, x0, y0, color);
        return;
    }
    float r = rx > ry ? rx : ry;
    float step = r > 1.0f ? 0.5f / r : 0.25f;
    for (float t = 0.0f; t < (float) (2.0 * M_PI); t += step) {
        int x = (int) lroundf(cx + rx * cosf(t));
        int y = (int) lroundf(cy + ry * sinf(t));
        put_pixel_raw(surface, x, y, color);
    }
}

static void ellipse_shape(SDL_Surface *surface, int x0, int y0, int x1, int y1, OptColor fill, OptColor outline) {
    if (fill.has) ellipse_fill(surface, x0, y0, x1, y1, fill.color);
    if (outline.has) ellipse_outline(surface, x0, y0, x1, y1, outline.color);
}

/* ---------------------------- arc ----------------------------- */

/* PIL: angle 0 = +x, increases clockwise (y down). Sweep clockwise from start to end. */
static void draw_arc(SDL_Surface *surface, int x0, int y0, int x1, int y1, float start_deg, float end_deg, Color color) {
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    float cx = (float) (x0 + x1) * 0.5f;
    float cy = (float) (y0 + y1) * 0.5f;
    float rx = (float) (x1 - x0) * 0.5f;
    float ry = (float) (y1 - y0) * 0.5f;
    if (end_deg <= start_deg) end_deg += 360.0f;
    float r = rx > ry ? rx : ry;
    if (r < 0.5f) r = 0.5f;
    float step_deg = r > 1.0f ? 90.0f / (r * (float) M_PI) : 4.0f;
    if (step_deg < 0.2f) step_deg = 0.2f;
    for (float d = start_deg; d <= end_deg; d += step_deg) {
        float t = d * (float) (M_PI / 180.0);
        int x = (int) lroundf(cx + rx * cosf(t));
        int y = (int) lroundf(cy + ry * sinf(t));
        put_pixel_raw(surface, x, y, color);
    }
}

/* ---------------------------- pieslice ----------------------------- */

static bool angle_in_range(float angle_deg, float start, float end) {
    if (end <= start) end += 360.0f;
    while (angle_deg < start) angle_deg += 360.0f;
    return angle_deg >= start && angle_deg <= end;
}

static void pieslice_fill(SDL_Surface *surface, int x0, int y0, int x1, int y1, float start_deg, float end_deg, Color color) {
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    float cx = (float) (x0 + x1) * 0.5f;
    float cy = (float) (y0 + y1) * 0.5f;
    float rx = (float) (x1 - x0) * 0.5f;
    float ry = (float) (y1 - y0) * 0.5f;
    if (rx < 0.5f) rx = 0.5f;
    if (ry < 0.5f) ry = 0.5f;
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            float dx = ((float) x - cx) / rx;
            float dy = ((float) y - cy) / ry;
            if (dx * dx + dy * dy > 1.0f) continue;
            float ang = atan2f((float) y - cy, (float) x - cx) * (float) (180.0 / M_PI);
            if (ang < 0.0f) ang += 360.0f;
            if (angle_in_range(ang, start_deg, end_deg)) {
                put_pixel_raw(surface, x, y, color);
            }
        }
    }
}

static void pieslice_outline(SDL_Surface *surface, int x0, int y0, int x1, int y1, float start_deg, float end_deg, Color color) {
    float cx = (float) (x0 + x1) * 0.5f;
    float cy = (float) (y0 + y1) * 0.5f;
    float rx = (float) (x1 - x0) * 0.5f;
    float ry = (float) (y1 - y0) * 0.5f;
    draw_arc(surface, x0, y0, x1, y1, start_deg, end_deg, color);
    float ts = start_deg * (float) (M_PI / 180.0);
    float te = end_deg * (float) (M_PI / 180.0);
    int sx = (int) lroundf(cx + rx * cosf(ts));
    int sy = (int) lroundf(cy + ry * sinf(ts));
    int ex = (int) lroundf(cx + rx * cosf(te));
    int ey = (int) lroundf(cy + ry * sinf(te));
    draw_line(surface, (int) lroundf(cx), (int) lroundf(cy), sx, sy, color);
    draw_line(surface, (int) lroundf(cx), (int) lroundf(cy), ex, ey, color);
}

static void pieslice_shape(SDL_Surface *surface, int x0, int y0, int x1, int y1, float start_deg, float end_deg, OptColor fill, OptColor outline) {
    if (fill.has) pieslice_fill(surface, x0, y0, x1, y1, start_deg, end_deg, fill.color);
    if (outline.has) pieslice_outline(surface, x0, y0, x1, y1, start_deg, end_deg, outline.color);
}

/* ---------------------------- polygon ----------------------------- */

static void polygon_fill(SDL_Surface *surface, const Pt *points, int n, Color color) {
    if (n < 3) return;
    int ymin = points[0].y;
    int ymax = points[0].y;
    for (int i = 1; i < n; ++i) {
        if (points[i].y < ymin) ymin = points[i].y;
        if (points[i].y > ymax) ymax = points[i].y;
    }
    float nodes[64];
    for (int y = ymin; y <= ymax; ++y) {
        int count = 0;
        for (int i = 0, j = n - 1; i < n; j = i++) {
            float yi = (float) points[i].y;
            float yj = (float) points[j].y;
            if ((yi <= (float) y && yj > (float) y) || (yj <= (float) y && yi > (float) y)) {
                float t = ((float) y - yi) / (yj - yi);
                float x = (float) points[i].x + t * ((float) points[j].x - (float) points[i].x);
                if (count < (int) (sizeof(nodes) / sizeof(nodes[0]))) {
                    nodes[count++] = x;
                }
            }
        }
        for (int a = 1; a < count; ++a) {
            float key = nodes[a];
            int b = a - 1;
            while (b >= 0 && nodes[b] > key) {
                nodes[b + 1] = nodes[b];
                --b;
            }
            nodes[b + 1] = key;
        }
        for (int k = 0; k + 1 < count; k += 2) {
            int xa = (int) ceilf(nodes[k]);
            int xb = (int) floorf(nodes[k + 1]);
            if (xb >= xa) {
                hline(surface, xa, xb, y, color);
            }
        }
    }
}

static void polygon_outline(SDL_Surface *surface, const Pt *points, int n, Color color) {
    if (n < 2) return;
    for (int i = 0; i < n; ++i) {
        const Pt *a = &points[i];
        const Pt *b = &points[(i + 1) % n];
        draw_line(surface, a->x, a->y, b->x, b->y, color);
    }
}

static void polygon_shape(SDL_Surface *surface, const Pt *points, int n, OptColor fill, OptColor outline) {
    if (fill.has) polygon_fill(surface, points, n, fill.color);
    if (outline.has) polygon_outline(surface, points, n, outline.color);
}

/* ---------------------------- rounded rectangle ----------------------------- */

static void rounded_rect_shape(SDL_Surface *surface, int x0, int y0, int x1, int y1, int radius, OptColor fill, OptColor outline) {
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    int w = x1 - x0;
    int h = y1 - y0;
    if (radius * 2 > w) radius = w / 2;
    if (radius * 2 > h) radius = h / 2;
    if (radius < 0) radius = 0;
    if (fill.has) {
        Color c = fill.color;
        if (radius == 0) {
            fill_rect_box(surface, x0, y0, x1, y1, c);
        } else {
            fill_rect_box(surface, x0 + radius, y0, x1 - radius, y1, c);
            fill_rect_box(surface, x0, y0 + radius, x0 + radius - 1, y1 - radius, c);
            fill_rect_box(surface, x1 - radius + 1, y0 + radius, x1, y1 - radius, c);
            ellipse_fill(surface, x0, y0, x0 + 2 * radius, y0 + 2 * radius, c);
            ellipse_fill(surface, x1 - 2 * radius, y0, x1, y0 + 2 * radius, c);
            ellipse_fill(surface, x0, y1 - 2 * radius, x0 + 2 * radius, y1, c);
            ellipse_fill(surface, x1 - 2 * radius, y1 - 2 * radius, x1, y1, c);
        }
    }
    if (outline.has) {
        Color c = outline.color;
        if (radius == 0) {
            stroke_rect_box(surface, x0, y0, x1, y1, c);
        } else {
            draw_line(surface, x0 + radius, y0, x1 - radius, y0, c);
            draw_line(surface, x0 + radius, y1, x1 - radius, y1, c);
            draw_line(surface, x0, y0 + radius, x0, y1 - radius, c);
            draw_line(surface, x1, y0 + radius, x1, y1 - radius, c);
            draw_arc(surface, x0, y0, x0 + 2 * radius, y0 + 2 * radius, 180.0f, 270.0f, c);
            draw_arc(surface, x1 - 2 * radius, y0, x1, y0 + 2 * radius, 270.0f, 360.0f, c);
            draw_arc(surface, x0, y1 - 2 * radius, x0 + 2 * radius, y1, 90.0f, 180.0f, c);
            draw_arc(surface, x1 - 2 * radius, y1 - 2 * radius, x1, y1, 0.0f, 90.0f, c);
        }
    }
}

/* ---------------------------- surface helpers ----------------------------- */

static SDL_Surface *make_surface(int w, int h) {
    SDL_Surface *surface = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);
    if (surface == NULL) {
        fprintf(stderr, "SDL_CreateSurface failed: %s\n", SDL_GetError());
        exit(1);
    }
    memset(surface->pixels, 0, (size_t) surface->pitch * (size_t) h);
    return surface;
}

static void fill_solid(SDL_Surface *surface, Color color) {
    for (int y = 0; y < surface->h; ++y) {
        hline(surface, 0, surface->w - 1, y, color);
    }
}

static void alpha_composite_over(SDL_Surface *dest, SDL_Surface *src) {
    int w = dest->w < src->w ? dest->w : src->w;
    int h = dest->h < src->h ? dest->h : src->h;
    for (int y = 0; y < h; ++y) {
        Uint8 *drow = (Uint8 *) dest->pixels + (size_t) y * (size_t) dest->pitch;
        Uint8 *srow = (Uint8 *) src->pixels + (size_t) y * (size_t) src->pitch;
        for (int x = 0; x < w; ++x) {
            Uint8 *d = drow + (size_t) x * 4u;
            Uint8 *s = srow + (size_t) x * 4u;
            float sa = (float) s[3] / 255.0f;
            float da = (float) d[3] / 255.0f;
            float out_a = sa + da * (1.0f - sa);
            if (out_a <= 0.0001f) {
                d[0] = d[1] = d[2] = d[3] = 0;
                continue;
            }
            for (int c = 0; c < 3; ++c) {
                float sc = (float) s[c] * sa;
                float dc = (float) d[c] * da * (1.0f - sa);
                d[c] = (Uint8) lroundf(fminf(255.0f, (sc + dc) / out_a));
            }
            d[3] = (Uint8) lroundf(fminf(255.0f, out_a * 255.0f));
        }
    }
}

static SDL_Surface *upscale_surface(SDL_Surface *src, int scale) {
    if (scale <= 1) return src;
    SDL_Surface *dst = make_surface(src->w * scale, src->h * scale);
    for (int y = 0; y < src->h; ++y) {
        for (int x = 0; x < src->w; ++x) {
            Color c = get_pixel(src, x, y);
            for (int dy = 0; dy < scale; ++dy) {
                for (int dx = 0; dx < scale; ++dx) {
                    put_pixel_raw(dst, x * scale + dx, y * scale + dy, c);
                }
            }
        }
    }
    SDL_DestroySurface(src);
    return dst;
}

static void ensure_parent_dir(const char *path) {
    char buffer[1024];
    snprintf(buffer, sizeof(buffer), "%s", path);
    for (char *slash = buffer + 1; *slash != '\0'; ++slash) {
        if (*slash == '/') {
            *slash = '\0';
            mkdir(buffer, 0775);
            *slash = '/';
        }
    }
}

static void save_surface(SDL_Surface *surface, const char *base_dir, const char *name) {
    char path[1024];
    snprintf(path, sizeof(path), "%s/%s", base_dir, name);
    ensure_parent_dir(path);
    if (!IMG_SavePNG(surface, path)) {
        fprintf(stderr, "IMG_SavePNG %s failed: %s\n", path, SDL_GetError());
        exit(1);
    }
    printf("wrote %s\n", path);
    SDL_DestroySurface(surface);
}

/* ---------------------------- convenience ----------------------------- */

static void add_eye(SDL_Surface *s, int x0, int y0, int x1, int y1, Color iris) {
    ellipse_shape(s, x0, y0, x1, y1, FILL(WHITE), FILL(OUTLINE));
    ellipse_shape(s, x0 + 1, y0 + 1, x1 - 1, y1 - 1, FILL(iris), NO_FILL);
    put_pixel_raw(s, (x0 + x1) / 2, (y0 + y1) / 2, OUTLINE);
    if (x1 - x0 >= 4) {
        put_pixel_raw(s, x0 + 1, y0 + 1, WHITE);
    }
}

/* ---------------------------- backgrounds ----------------------------- */

static void paint_bands(SDL_Surface *image, const Color *colors, int n) {
    int band_h = image->h / n;
    for (int i = 0; i < n; ++i) {
        int y0 = i * band_h;
        int y1 = (i == n - 1) ? image->h : (i + 1) * band_h;
        fill_rect_box(image, 0, y0, image->w - 1, y1 - 1, colors[i]);
    }
}

static void paint_clouds(SDL_Surface *image, Rng *rng, const Color *palette, int palette_size, int count, int radius_min, int radius_max) {
    for (int i = 0; i < count; ++i) {
        SDL_Surface *overlay = make_surface(image->w, image->h);
        int cx = rng_int(rng, -12, image->w + 12);
        int cy = rng_int(rng, -20, image->h + 20);
        int base_rx = rng_int(rng, radius_min, radius_max);
        int base_ry = rng_int(rng, radius_min / 2, radius_max);
        Color color = palette[rng_range(rng, palette_size)];
        for (int layer = 0; layer < 4; ++layer) {
            int ox = rng_int(rng, -base_rx / 2, base_rx / 2);
            int oy = rng_int(rng, -base_ry / 2, base_ry / 2);
            int rx = base_rx - rng_int(rng, 0, base_rx / 3 + 1);
            int ry = base_ry - rng_int(rng, 0, base_ry / 3 + 1);
            if (rx < 5) rx = 5;
            if (ry < 5) ry = 5;
            ellipse_fill(overlay, cx + ox - rx, cy + oy - ry, cx + ox + rx, cy + oy + ry,
                         with_alpha(color, (Uint8) rng_int(rng, 44, 92)));
        }
        alpha_composite_over(image, overlay);
        SDL_DestroySurface(overlay);
    }
}

static void draw_stars(SDL_Surface *image, Rng *rng, int count) {
    Color palette[4] = { WHITE, CYAN, PINK, LAVENDER };
    for (int i = 0; i < count; ++i) {
        int x = rng_range(rng, image->w);
        int y = rng_range(rng, image->h);
        Color color = palette[rng_range(rng, 4)];
        if (rng_float(rng) < 0.18f) {
            draw_line(image, x - 1, y, x + 1, y, color);
            draw_line(image, x, y - 1, x, y + 1, color);
        } else {
            put_pixel_raw(image, x, y, color);
        }
    }
}

static void draw_comets(SDL_Surface *image, Rng *rng, int count, const Color *palette, int palette_size) {
    for (int i = 0; i < count; ++i) {
        int x = rng_range(rng, image->w - 8);
        int y = rng_range(rng, image->h);
        int length = rng_int(rng, 4, 10);
        Color color = palette[rng_range(rng, palette_size)];
        draw_line(image, x, y, x + length, y + length / 2, color);
        put_pixel_raw(image, x - 1, y, WHITE);
    }
}

static void paint_sector_1(SDL_Surface *image, Rng *rng) {
    SDL_Surface *overlay = make_surface(image->w, image->h);
    for (int i = 0; i < 12; ++i) {
        int cx = rng_int(rng, 10, image->w - 10);
        int cy = rng_int(rng, 10, image->h - 10);
        int radius = rng_int(rng, 6, 15);
        draw_arc(overlay, cx - radius, cy - radius, cx + radius, cy + radius, 0.0f, 360.0f, PINK);
    }
    int xs[2] = { 16, image->w - 20 };
    for (int b = 0; b < 2; ++b) {
        int base_x = xs[b];
        for (int step = 0; step < 12; ++step) {
            int y = 24 + step * 18;
            draw_arc(overlay, base_x - 16, y - 12, base_x + 16, y + 12, 80.0f, 260.0f, with_alpha(LAVENDER, 180));
        }
    }
    alpha_composite_over(image, overlay);
    SDL_DestroySurface(overlay);
}

static void paint_sector_2(SDL_Surface *image, Rng *rng) {
    SDL_Surface *overlay = make_surface(image->w, image->h);
    for (int x = 12; x < image->w; x += 20) {
        for (int y = 8; y < image->h; y += 26) {
            draw_arc(overlay, x - 8, y - 10, x + 8, y + 10, 280.0f, 80.0f, with_alpha(CYAN, 200));
        }
    }
    for (int i = 0; i < 30; ++i) {
        int x = rng_range(rng, image->w - 12);
        int y = rng_range(rng, image->h);
        draw_line(overlay, x, y, x + 6, y - 2, with_alpha(WHITE, 180));
    }
    alpha_composite_over(image, overlay);
    SDL_DestroySurface(overlay);
}

static void paint_sector_3(SDL_Surface *image, Rng *rng) {
    SDL_Surface *overlay = make_surface(image->w, image->h);
    for (int i = 0; i < 22; ++i) {
        int cx = rng_int(rng, 8, image->w - 8);
        int cy = rng_int(rng, 14, image->h - 14);
        int radius = rng_int(rng, 4, 8);
        ellipse_shape(overlay, cx - radius, cy - radius, cx + radius, cy + radius,
                      FILL(with_alpha(ORANGE, 160)), FILL(YELLOW));
        ellipse_fill(overlay, cx - 1, cy - 1, cx + 1, cy + 1, WHITE);
        const int dirs[4][2] = { { -radius - 2, 0 }, { radius + 2, 0 }, { 0, -radius - 2 }, { 0, radius + 2 } };
        for (int d = 0; d < 4; ++d) {
            draw_line(overlay, cx, cy, cx + dirs[d][0], cy + dirs[d][1], with_alpha(PINK, 160));
        }
    }
    alpha_composite_over(image, overlay);
    SDL_DestroySurface(overlay);
}

static void paint_sector_4(SDL_Surface *image, Rng *rng) {
    SDL_Surface *overlay = make_surface(image->w, image->h);
    int xs[4] = { 12, 30, image->w - 18, image->w - 36 };
    for (int b = 0; b < 4; ++b) {
        int base_x = xs[b];
        for (int y = 18; y < image->h; y += 40) {
            int h = rng_int(rng, 10, 22);
            Pt poly[3] = { { base_x, y + h }, { base_x + 4, y }, { base_x + 8, y + h } };
            polygon_shape(overlay, poly, 3, FILL(with_alpha(CYAN, 175)), FILL(WHITE));
        }
    }
    for (int i = 0; i < 18; ++i) {
        int cx = rng_int(rng, 14, image->w - 14);
        int cy = rng_int(rng, 8, image->h - 8);
        int radius = rng_int(rng, 6, 12);
        draw_arc(overlay, cx - radius, cy - radius, cx + radius, cy + radius, 25.0f, 155.0f, with_alpha(MINT, 170));
    }
    alpha_composite_over(image, overlay);
    SDL_DestroySurface(overlay);
}

static void paint_sector_5(SDL_Surface *image, Rng *rng) {
    SDL_Surface *overlay = make_surface(image->w, image->h);
    for (int x = 10; x < image->w; x += 18) {
        draw_line(overlay, x, 0, x, image->h - 1, with_alpha(MAGENTA, 82));
    }
    for (int y = 14; y < image->h; y += 22) {
        draw_line(overlay, 0, y, image->w - 1, y, with_alpha(CYAN, 72));
    }
    for (int i = 0; i < 18; ++i) {
        int cx = rng_int(rng, 16, image->w - 16);
        int cy = rng_int(rng, 18, image->h - 18);
        int radius = rng_int(rng, 7, 13);
        draw_arc(overlay, cx - radius, cy - radius, cx + radius, cy + radius, 0.0f, 360.0f, with_alpha(PINK, 200));
        draw_arc(overlay, cx - radius - 4, cy - radius - 4, cx + radius + 4, cy + radius + 4, 0.0f, 360.0f, with_alpha(LAVENDER, 140));
    }
    alpha_composite_over(image, overlay);
    SDL_DestroySurface(overlay);
}

typedef void (*MotifFn)(SDL_Surface *image, Rng *rng);

typedef struct {
    Color bands[5];
    Color nebula[4];
    MotifFn motif;
} SectorConfig;

static const SectorConfig SECTOR_CONFIGS[5] = {
    { { COLOR_RGB(11, 8, 24), COLOR_RGB(19, 12, 40), COLOR_RGB(27, 14, 58), COLOR_RGB(19, 12, 40), COLOR_RGB(12, 10, 28) },
      { COLOR_RGB(62, 26, 116), COLOR_RGB(112, 40, 158), COLOR_RGB(60, 110, 184), COLOR_RGB(208, 72, 156) },
      paint_sector_1 },
    { { COLOR_RGB(6, 12, 30), COLOR_RGB(10, 22, 50), COLOR_RGB(12, 34, 74), COLOR_RGB(8, 18, 46), COLOR_RGB(4, 10, 26) },
      { COLOR_RGB(28, 84, 156), COLOR_RGB(40, 132, 198), COLOR_RGB(58, 212, 238), COLOR_RGB(92, 96, 210) },
      paint_sector_2 },
    { { COLOR_RGB(18, 8, 20), COLOR_RGB(42, 10, 36), COLOR_RGB(68, 16, 42), COLOR_RGB(42, 12, 34), COLOR_RGB(18, 8, 20) },
      { COLOR_RGB(120, 24, 68), COLOR_RGB(188, 38, 82), COLOR_RGB(255, 114, 72), COLOR_RGB(146, 58, 168) },
      paint_sector_3 },
    { { COLOR_RGB(8, 14, 28), COLOR_RGB(10, 28, 42), COLOR_RGB(14, 42, 58), COLOR_RGB(10, 28, 42), COLOR_RGB(8, 14, 28) },
      { COLOR_RGB(20, 84, 90), COLOR_RGB(30, 146, 132), COLOR_RGB(88, 220, 214), COLOR_RGB(120, 198, 255) },
      paint_sector_4 },
    { { COLOR_RGB(7, 7, 18), COLOR_RGB(18, 8, 30), COLOR_RGB(38, 10, 40), COLOR_RGB(18, 8, 30), COLOR_RGB(7, 7, 18) },
      { COLOR_RGB(88, 18, 76), COLOR_RGB(160, 42, 116), COLOR_RGB(86, 188, 232), COLOR_RGB(212, 90, 186) },
      paint_sector_5 },
};

static SDL_Surface *make_background(int index) {
    const SectorConfig *cfg = &SECTOR_CONFIGS[index - 1];
    Rng rng;
    rng_seed(&rng, 1800u + (uint32_t) index);
    SDL_Surface *image = make_surface(BACKGROUND_W, BACKGROUND_H);
    fill_solid(image, CORE_BLACK);
    paint_bands(image, cfg->bands, 5);
    paint_clouds(image, &rng, cfg->nebula, 4, 11, 10, 24);
    cfg->motif(image, &rng);
    draw_stars(image, &rng, 180);
    Color comet_palette[3] = { CYAN, PINK, LAVENDER };
    draw_comets(image, &rng, 26, comet_palette, 3);
    return upscale_surface(image, 4);
}

/* ---------------------------- sprites ----------------------------- */

#define POLY(...) (Pt[]) { __VA_ARGS__ }
#define POLY_N(arr) (int) (sizeof(arr) / sizeof((arr)[0]))

static SDL_Surface *make_player(void) {
    SDL_Surface *s = make_surface(28, 28);
    Pt hull[] = { {14,1},{18,4},{21,10},{21,18},{18,24},{15,26},{13,26},{10,24},{7,18},{7,10},{10,4} };
    polygon_shape(s, hull, POLY_N(hull), FILL(STEEL), FILL(OUTLINE));
    Pt left_wing[] = { {10,9},{1,15},{7,20},{11,16} };
    polygon_shape(s, left_wing, POLY_N(left_wing), FILL(VIOLET), FILL(OUTLINE));
    Pt right_wing[] = { {18,9},{27,15},{21,20},{17,16} };
    polygon_shape(s, right_wing, POLY_N(right_wing), FILL(VIOLET), FILL(OUTLINE));
    Pt spine[] = { {14,3},{17,9},{16,19},{14,24},{12,19},{11,9} };
    polygon_shape(s, spine, POLY_N(spine), FILL(GUNMETAL), FILL(CYAN));
    Pt core[] = { {14,5},{16,9},{14,14},{12,9} };
    polygon_shape(s, core, POLY_N(core), FILL(CYAN), FILL(WHITE));
    rect_shape(s, 8, 18, 10, 21, FILL(BLUE), FILL(OUTLINE));
    rect_shape(s, 18, 18, 20, 21, FILL(BLUE), FILL(OUTLINE));
    draw_line(s, 8, 22, 6, 27, ORANGE);
    draw_line(s, 20, 22, 22, 27, ORANGE);
    draw_line(s, 13, 23, 12, 27, YELLOW);
    draw_line(s, 15, 23, 16, 27, YELLOW);
    put_pixel_raw(s, 14, 2, WHITE);
    put_pixel_raw(s, 7, 14, WHITE);
    put_pixel_raw(s, 21, 14, WHITE);
    return upscale_surface(s, 4);
}

static SDL_Surface *make_player_aster(void) {
    SDL_Surface *s = make_surface(28, 28);
    Pt hull[] = { {14,1},{17,4},{19,8},{20,15},{17,22},{14,26},{11,22},{8,15},{9,8},{11,4} };
    polygon_shape(s, hull, POLY_N(hull), FILL(MINT), FILL(OUTLINE));
    Pt left_wing[] = { {10,9},{1,12},{7,16},{11,14} };
    polygon_shape(s, left_wing, POLY_N(left_wing), FILL(BLUE), FILL(OUTLINE));
    Pt right_wing[] = { {18,9},{27,12},{21,16},{17,14} };
    polygon_shape(s, right_wing, POLY_N(right_wing), FILL(BLUE), FILL(OUTLINE));
    Pt spine[] = { {14,4},{16,8},{15,18},{14,23},{13,18},{12,8} };
    polygon_shape(s, spine, POLY_N(spine), FILL(GUNMETAL), FILL(CYAN));
    Pt core[] = { {14,6},{15,9},{14,13},{13,9} };
    polygon_shape(s, core, POLY_N(core), FILL(WHITE), FILL(CYAN));
    draw_line(s, 7, 17, 4, 25, YELLOW);
    draw_line(s, 21, 17, 24, 25, YELLOW);
    draw_line(s, 13, 22, 11, 27, ORANGE);
    draw_line(s, 15, 22, 17, 27, ORANGE);
    put_pixel_raw(s, 14, 2, WHITE);
    put_pixel_raw(s, 8, 12, WHITE);
    put_pixel_raw(s, 20, 12, WHITE);
    return upscale_surface(s, 4);
}

static SDL_Surface *make_player_bulwark(void) {
    SDL_Surface *s = make_surface(28, 28);
    Pt hull[] = { {14,2},{19,5},{22,11},{22,19},{18,24},{14,26},{10,24},{6,19},{6,11},{9,5} };
    polygon_shape(s, hull, POLY_N(hull), FILL(STEEL), FILL(OUTLINE));
    Pt left_wing[] = { {9,10},{2,13},{8,18},{11,16} };
    polygon_shape(s, left_wing, POLY_N(left_wing), FILL(ORANGE), FILL(OUTLINE));
    Pt right_wing[] = { {19,10},{26,13},{20,18},{17,16} };
    polygon_shape(s, right_wing, POLY_N(right_wing), FILL(ORANGE), FILL(OUTLINE));
    rect_shape(s, 11, 7, 17, 21, FILL(GUNMETAL), FILL(CYAN));
    Pt core[] = { {14,6},{16,10},{14,15},{12,10} };
    polygon_shape(s, core, POLY_N(core), FILL(CYAN), FILL(WHITE));
    rect_shape(s, 8, 19, 11, 22, FILL(AMBER), FILL(OUTLINE));
    rect_shape(s, 17, 19, 20, 22, FILL(AMBER), FILL(OUTLINE));
    draw_line(s, 10, 22, 9, 27, ORANGE);
    draw_line(s, 18, 22, 19, 27, ORANGE);
    draw_line(s, 13, 22, 13, 27, YELLOW);
    draw_line(s, 15, 22, 15, 27, YELLOW);
    put_pixel_raw(s, 14, 3, WHITE);
    return upscale_surface(s, 4);
}

static SDL_Surface *make_player_mantis(void) {
    SDL_Surface *s = make_surface(28, 28);
    Pt hull[] = { {14,1},{17,4},{19,9},{19,18},{16,24},{14,26},{12,24},{9,18},{9,9},{11,4} };
    polygon_shape(s, hull, POLY_N(hull), FILL(GREEN), FILL(OUTLINE));
    Pt left_wing[] = { {10,8},{2,10},{6,16},{11,14} };
    polygon_shape(s, left_wing, POLY_N(left_wing), FILL(MOSS), FILL(OUTLINE));
    Pt right_wing[] = { {18,8},{26,10},{22,16},{17,14} };
    polygon_shape(s, right_wing, POLY_N(right_wing), FILL(MOSS), FILL(OUTLINE));
    Pt spine[] = { {14,4},{16,8},{15,18},{14,23},{13,18},{12,8} };
    polygon_shape(s, spine, POLY_N(spine), FILL(GUNMETAL), FILL(MINT));
    Pt core[] = { {14,6},{15,10},{14,14},{13,10} };
    polygon_shape(s, core, POLY_N(core), FILL(ACID), FILL(WHITE));
    draw_line(s, 7, 15, 4, 23, MINT);
    draw_line(s, 21, 15, 24, 23, MINT);
    draw_line(s, 12, 22, 10, 27, YELLOW);
    draw_line(s, 16, 22, 18, 27, YELLOW);
    put_pixel_raw(s, 14, 2, WHITE);
    put_pixel_raw(s, 11, 6, BONE);
    put_pixel_raw(s, 17, 6, BONE);
    return upscale_surface(s, 4);
}

static SDL_Surface *make_player_prism(void) {
    SDL_Surface *s = make_surface(28, 28);
    Pt hull[] = { {14,1},{18,5},{20,11},{20,18},{17,23},{14,26},{11,23},{8,18},{8,11},{10,5} };
    polygon_shape(s, hull, POLY_N(hull), FILL(CYAN), FILL(OUTLINE));
    Pt left_wing[] = { {10,9},{2,14},{9,18},{12,15} };
    polygon_shape(s, left_wing, POLY_N(left_wing), FILL(LAVENDER), FILL(OUTLINE));
    Pt right_wing[] = { {18,9},{26,14},{19,18},{16,15} };
    polygon_shape(s, right_wing, POLY_N(right_wing), FILL(LAVENDER), FILL(OUTLINE));
    Pt spine[] = { {14,4},{17,8},{16,18},{14,24},{12,18},{11,8} };
    polygon_shape(s, spine, POLY_N(spine), FILL(WHITE), FILL(TEAL));
    Pt core[] = { {14,7},{15,10},{14,15},{13,10} };
    polygon_shape(s, core, POLY_N(core), FILL(INDIGO), FILL(CYAN));
    draw_line(s, 8, 19, 5, 26, WHITE);
    draw_line(s, 20, 19, 23, 26, WHITE);
    draw_line(s, 13, 22, 12, 27, CYAN);
    draw_line(s, 15, 22, 16, 27, CYAN);
    put_pixel_raw(s, 14, 3, WHITE);
    put_pixel_raw(s, 8, 14, WHITE);
    put_pixel_raw(s, 20, 14, WHITE);
    return upscale_surface(s, 4);
}

static SDL_Surface *make_player_nullspear(void) {
    SDL_Surface *s = make_surface(28, 28);
    Pt hull[] = { {14,0},{18,4},{21,10},{21,19},{17,24},{14,27},{11,24},{7,19},{7,10},{10,4} };
    polygon_shape(s, hull, POLY_N(hull), FILL(SLATE), FILL(OUTLINE));
    Pt left_wing[] = { {10,9},{0,13},{7,18},{11,15} };
    polygon_shape(s, left_wing, POLY_N(left_wing), FILL(MAGENTA), FILL(OUTLINE));
    Pt right_wing[] = { {18,9},{28,13},{21,18},{17,15} };
    polygon_shape(s, right_wing, POLY_N(right_wing), FILL(MAGENTA), FILL(OUTLINE));
    Pt spine[] = { {14,3},{17,8},{16,19},{14,24},{12,19},{11,8} };
    polygon_shape(s, spine, POLY_N(spine), FILL(GUNMETAL), FILL(PINK));
    Pt core[] = { {14,6},{15,10},{14,17},{13,10} };
    polygon_shape(s, core, POLY_N(core), FILL(PINK), FILL(WHITE));
    rect_shape(s, 7, 18, 10, 21, FILL(INDIGO), FILL(OUTLINE));
    rect_shape(s, 18, 18, 21, 21, FILL(INDIGO), FILL(OUTLINE));
    draw_line(s, 8, 22, 6, 27, CORAL);
    draw_line(s, 20, 22, 22, 27, CORAL);
    draw_line(s, 13, 23, 12, 27, YELLOW);
    draw_line(s, 15, 23, 16, 27, YELLOW);
    put_pixel_raw(s, 14, 2, WHITE);
    put_pixel_raw(s, 7, 13, WHITE);
    put_pixel_raw(s, 21, 13, WHITE);
    return upscale_surface(s, 4);
}

static SDL_Surface *make_enemy_jelly(void) {
    SDL_Surface *s = make_surface(24, 24);
    Pt body[] = { {4,9},{5,5},{8,3},{12,2},{16,3},{19,5},{20,9},{19,13},{17,15},{7,15},{5,13} };
    polygon_shape(s, body, POLY_N(body), FILL(MAGENTA), FILL(OUTLINE));
    draw_arc(s, 6, 4, 18, 10, 185.0f, 350.0f, PINK);
    Pt mouth[] = { {8,11},{10,9},{14,9},{16,11},{14,14},{10,14} };
    polygon_shape(s, mouth, POLY_N(mouth), FILL(PLUM), FILL(LAVENDER));
    add_eye(s, 8, 7, 11, 10, CYAN);
    add_eye(s, 13, 7, 16, 10, CYAN);
    draw_arc(s, 10, 10, 14, 13, 15.0f, 165.0f, PEACH);
    draw_line(s, 6, 14, 5, 22, CYAN);
    draw_line(s, 9, 15, 8, 23, WHITE);
    draw_line(s, 12, 15, 12, 23, CYAN);
    draw_line(s, 15, 15, 16, 23, WHITE);
    draw_line(s, 18, 14, 19, 22, CYAN);
    put_pixel_raw(s, 12, 3, WHITE);
    return upscale_surface(s, 4);
}

static SDL_Surface *make_enemy_spore(void) {
    SDL_Surface *s = make_surface(24, 24);
    Pt spikes[][3] = {
        { {12,1},{14,5},{10,5} },
        { {22,12},{18,10},{18,14} },
        { {12,23},{10,19},{14,19} },
        { {1,12},{5,10},{5,14} },
        { {4,4},{8,6},{6,8} },
        { {20,4},{18,8},{16,6} },
        { {4,20},{6,16},{8,18} },
        { {20,20},{16,18},{18,16} }
    };
    for (int i = 0; i < 8; ++i) {
        polygon_shape(s, spikes[i], 3, FILL(AMBER), FILL(OUTLINE));
    }
    ellipse_shape(s, 6, 5, 18, 19, FILL(CRIMSON), FILL(OUTLINE));
    draw_arc(s, 7, 6, 17, 17, 200.0f, 340.0f, CORAL);
    Pt diamond[] = { {9,12},{12,8},{15,12},{12,16} };
    polygon_shape(s, diamond, POLY_N(diamond), FILL(ORANGE), FILL(OUTLINE));
    add_eye(s, 10, 10, 14, 14, YELLOW);
    draw_line(s, 8, 16, 10, 18, PEACH);
    draw_line(s, 16, 16, 14, 18, PEACH);
    return upscale_surface(s, 4);
}

static SDL_Surface *make_enemy_larva(void) {
    SDL_Surface *s = make_surface(24, 24);
    ellipse_shape(s, 8, 2, 16, 8, FILL(MOSS), FILL(OUTLINE));
    ellipse_shape(s, 7, 6, 17, 12, FILL(GREEN), FILL(OUTLINE));
    ellipse_shape(s, 6, 10, 18, 17, FILL(MINT), FILL(OUTLINE));
    ellipse_shape(s, 5, 14, 19, 22, FILL(TEAL), FILL(OUTLINE));
    draw_line(s, 12, 4, 12, 20, WHITE);
    draw_line(s, 8, 6, 6, 3, BONE);
    draw_line(s, 16, 6, 18, 3, BONE);
    draw_line(s, 7, 11, 3, 10, BONE);
    draw_line(s, 17, 11, 21, 10, BONE);
    draw_line(s, 7, 16, 2, 18, BONE);
    draw_line(s, 17, 16, 22, 18, BONE);
    Pt foot_l[] = { {8,20},{5,23},{8,23} };
    polygon_shape(s, foot_l, 3, FILL(WHITE), FILL(OUTLINE));
    Pt foot_r[] = { {16,20},{16,23},{19,23} };
    polygon_shape(s, foot_r, 3, FILL(WHITE), FILL(OUTLINE));
    add_eye(s, 10, 15, 12, 17, ACID);
    add_eye(s, 12, 15, 14, 17, ACID);
    return upscale_surface(s, 4);
}

static SDL_Surface *make_enemy_medusa(void) {
    SDL_Surface *s = make_surface(24, 24);
    Pt body[] = { {4,8},{6,4},{9,2},{15,2},{18,4},{20,8},{20,13},{17,16},{7,16},{4,13} };
    polygon_shape(s, body, POLY_N(body), FILL(TEAL), FILL(OUTLINE));
    Pt ear_l[] = { {7,5},{5,1},{10,4} };
    polygon_shape(s, ear_l, 3, FILL(CYAN), FILL(OUTLINE));
    Pt ear_r[] = { {17,5},{19,1},{14,4} };
    polygon_shape(s, ear_r, 3, FILL(CYAN), FILL(OUTLINE));
    draw_arc(s, 7, 4, 17, 10, 185.0f, 355.0f, WHITE);
    Pt mouth[] = { {8,11},{10,9},{14,9},{16,11},{15,14},{9,14} };
    polygon_shape(s, mouth, POLY_N(mouth), FILL(INDIGO), FILL(CYAN));
    add_eye(s, 8, 7, 10, 9, CYAN);
    add_eye(s, 11, 6, 13, 8, CYAN);
    add_eye(s, 14, 7, 16, 9, CYAN);
    draw_arc(s, 10, 11, 14, 13, 20.0f, 160.0f, PEACH);
    draw_line(s, 6, 15, 5, 23, CYAN);
    draw_line(s, 9, 16, 8, 23, WHITE);
    draw_line(s, 12, 16, 12, 23, CYAN);
    draw_line(s, 15, 16, 16, 23, WHITE);
    draw_line(s, 18, 15, 19, 23, CYAN);
    return upscale_surface(s, 4);
}

static SDL_Surface *make_enemy_crystal(void) {
    SDL_Surface *s = make_surface(24, 24);
    Pt body[] = { {12,2},{18,7},{21,12},{18,18},{12,22},{6,18},{3,12},{6,7} };
    polygon_shape(s, body, POLY_N(body), FILL(CYAN), FILL(OUTLINE));
    Pt inner[] = { {12,5},{15,9},{14,15},{12,18},{10,15},{9,9} };
    polygon_shape(s, inner, POLY_N(inner), FILL(WHITE), FILL(TEAL));
    Pt spike_l[] = { {6,10},{2,8},{4,14} };
    polygon_shape(s, spike_l, 3, FILL(MINT), FILL(OUTLINE));
    Pt spike_r[] = { {18,10},{22,8},{20,14} };
    polygon_shape(s, spike_r, 3, FILL(MINT), FILL(OUTLINE));
    Pt spike_bl[] = { {10,18},{8,23},{12,21} };
    polygon_shape(s, spike_bl, 3, FILL(MINT), FILL(OUTLINE));
    Pt spike_br[] = { {14,18},{12,21},{16,23} };
    polygon_shape(s, spike_br, 3, FILL(MINT), FILL(OUTLINE));
    add_eye(s, 10, 10, 14, 14, INDIGO);
    draw_line(s, 12, 3, 12, 21, TEAL);
    return upscale_surface(s, 4);
}

static SDL_Surface *make_enemy_protocol(void) {
    SDL_Surface *s = make_surface(24, 24);
    Pt body[] = { {12,2},{16,4},{20,9},{19,16},{16,21},{12,23},{8,21},{5,16},{4,9},{8,4} };
    polygon_shape(s, body, POLY_N(body), FILL(SLATE), FILL(OUTLINE));
    Pt wing_l[] = { {7,8},{3,11},{7,14} };
    polygon_shape(s, wing_l, 3, FILL(INDIGO), FILL(OUTLINE));
    Pt wing_r[] = { {17,8},{21,11},{17,14} };
    polygon_shape(s, wing_r, 3, FILL(INDIGO), FILL(OUTLINE));
    rect_shape(s, 9, 7, 15, 15, FILL(GUNMETAL), FILL(CYAN));
    add_eye(s, 10, 9, 14, 13, MAGENTA);
    draw_line(s, 12, 15, 12, 20, PINK);
    draw_line(s, 9, 18, 7, 23, WHITE);
    draw_line(s, 15, 18, 17, 23, WHITE);
    put_pixel_raw(s, 8, 6, WHITE);
    put_pixel_raw(s, 16, 6, WHITE);
    return upscale_surface(s, 4);
}

static SDL_Surface *make_enemy_manta(void) {
    SDL_Surface *s = make_surface(24, 24);
    Pt body[] = { {12,3},{17,6},{22,11},{17,14},{12,12},{7,14},{2,11},{7,6} };
    polygon_shape(s, body, POLY_N(body), FILL(AMBER), FILL(OUTLINE));
    Pt wing_l[] = { {7,6},{2,4},{5,11} };
    polygon_shape(s, wing_l, 3, FILL(ORANGE), FILL(OUTLINE));
    Pt wing_r[] = { {17,6},{22,4},{19,11} };
    polygon_shape(s, wing_r, 3, FILL(ORANGE), FILL(OUTLINE));
    Pt core[] = { {10,10},{12,7},{14,10},{12,15} };
    polygon_shape(s, core, POLY_N(core), FILL(CRIMSON), FILL(OUTLINE));
    add_eye(s, 10, 8, 14, 11, CYAN);
    draw_line(s, 7, 14, 5, 22, WHITE);
    draw_line(s, 12, 12, 12, 23, CYAN);
    draw_line(s, 17, 14, 19, 22, WHITE);
    put_pixel_raw(s, 12, 4, WHITE);
    return upscale_surface(s, 4);
}

static SDL_Surface *make_enemy_sentinel(void) {
    SDL_Surface *s = make_surface(24, 24);
    Pt body[] = { {12,2},{17,4},{20,9},{20,16},{17,21},{12,23},{7,21},{4,16},{4,9},{7,4} };
    polygon_shape(s, body, POLY_N(body), FILL(SLATE), FILL(OUTLINE));
    Pt wing_l[] = { {8,9},{4,11},{8,13} };
    polygon_shape(s, wing_l, 3, FILL(INDIGO), FILL(OUTLINE));
    Pt wing_r[] = { {16,9},{20,11},{16,13} };
    polygon_shape(s, wing_r, 3, FILL(INDIGO), FILL(OUTLINE));
    rect_shape(s, 8, 8, 16, 15, FILL(GUNMETAL), FILL(CYAN));
    add_eye(s, 10, 10, 14, 13, MAGENTA);
    rect_shape(s, 10, 15, 14, 18, FILL(INDIGO), FILL(OUTLINE));
    draw_line(s, 10, 18, 8, 23, WHITE);
    draw_line(s, 14, 18, 16, 23, WHITE);
    put_pixel_raw(s, 9, 6, WHITE);
    put_pixel_raw(s, 15, 6, WHITE);
    return upscale_surface(s, 4);
}

static SDL_Surface *make_enemy_razorwing(void) {
    SDL_Surface *s = make_surface(24, 24);
    Pt body[] = { {12,2},{18,5},{22,12},{18,16},{12,14},{6,16},{2,12},{6,5} };
    polygon_shape(s, body, POLY_N(body), FILL(CRIMSON), FILL(OUTLINE));
    Pt wing_l[] = { {7,7},{1,6},{5,12} };
    polygon_shape(s, wing_l, 3, FILL(CORAL), FILL(OUTLINE));
    Pt wing_r[] = { {17,7},{23,6},{19,12} };
    polygon_shape(s, wing_r, 3, FILL(CORAL), FILL(OUTLINE));
    Pt core[] = { {10,10},{12,6},{14,10},{12,18} };
    polygon_shape(s, core, POLY_N(core), FILL(PEACH), FILL(OUTLINE));
    add_eye(s, 10, 8, 14, 11, CYAN);
    draw_line(s, 8, 15, 5, 23, WHITE);
    draw_line(s, 16, 15, 19, 23, WHITE);
    draw_line(s, 12, 14, 12, 23, YELLOW);
    put_pixel_raw(s, 12, 3, WHITE);
    return upscale_surface(s, 4);
}

static SDL_Surface *make_enemy_orbiter(void) {
    SDL_Surface *s = make_surface(24, 24);
    draw_arc(s, 1, 3, 23, 21, 15.0f, 345.0f, with_alpha(MINT, 220));
    draw_arc(s, 4, 0, 20, 24, 115.0f, 245.0f, with_alpha(CYAN, 200));
    ellipse_shape(s, 6, 6, 18, 18, FILL(INDIGO), FILL(CYAN));
    ellipse_shape(s, 8, 8, 16, 16, FILL(TEAL), FILL(WHITE));
    add_eye(s, 10, 10, 14, 14, MAGENTA);
    put_pixel_raw(s, 5, 10, WHITE);
    put_pixel_raw(s, 19, 10, WHITE);
    put_pixel_raw(s, 10, 5, WHITE);
    put_pixel_raw(s, 14, 19, WHITE);
    return upscale_surface(s, 4);
}

static SDL_Surface *make_enemy_tendril(void) {
    SDL_Surface *s = make_surface(24, 24);
    Pt body[] = { {5,8},{7,4},{10,2},{14,2},{17,4},{19,8},{18,13},{15,16},{9,16},{6,13} };
    polygon_shape(s, body, POLY_N(body), FILL(PINK), FILL(OUTLINE));
    Pt mouth[] = { {8,10},{10,8},{14,8},{16,10},{14,13},{10,13} };
    polygon_shape(s, mouth, POLY_N(mouth), FILL(PLUM), FILL(LAVENDER));
    add_eye(s, 9, 7, 12, 10, CYAN);
    add_eye(s, 12, 7, 15, 10, CYAN);
    draw_arc(s, 10, 10, 14, 13, 20.0f, 160.0f, PEACH);
    draw_line(s, 7, 15, 4, 23, WHITE);
    draw_line(s, 10, 16, 9, 23, CYAN);
    draw_line(s, 12, 16, 12, 23, WHITE);
    draw_line(s, 14, 16, 15, 23, CYAN);
    draw_line(s, 17, 15, 20, 23, WHITE);
    draw_arc(s, 2, 4, 22, 18, 205.0f, 335.0f, with_alpha(MAGENTA, 170));
    put_pixel_raw(s, 12, 3, WHITE);
    return upscale_surface(s, 4);
}

static SDL_Surface *make_enemy_broodpod(void) {
    SDL_Surface *s = make_surface(24, 24);
    ellipse_shape(s, 4, 3, 20, 19, FILL(ORANGE), FILL(OUTLINE));
    draw_arc(s, 6, 5, 18, 15, 190.0f, 350.0f, AMBER);
    Pt core[] = { {9,10},{12,7},{15,10},{12,14} };
    polygon_shape(s, core, POLY_N(core), FILL(CRIMSON), FILL(OUTLINE));
    add_eye(s, 10, 8, 14, 12, YELLOW);
    int pods[3][2] = { {8,16}, {12,17}, {16,16} };
    for (int i = 0; i < 3; ++i) {
        int x = pods[i][0];
        int y = pods[i][1];
        ellipse_shape(s, x - 2, y - 2, x + 2, y + 2, FILL(PEACH), FILL(OUTLINE));
    }
    draw_line(s, 9, 18, 7, 23, WHITE);
    draw_line(s, 15, 18, 17, 23, WHITE);
    draw_line(s, 12, 18, 12, 23, YELLOW);
    put_pixel_raw(s, 12, 4, WHITE);
    return upscale_surface(s, 4);
}

static SDL_Surface *make_boss_jelly_prime(void) {
    SDL_Surface *s = make_surface(56, 56);
    Pt body[] = { {11,18},{13,10},{18,6},{28,4},{38,6},{43,10},{45,18},{45,27},{42,33},{37,36},{19,36},{14,33},{11,27} };
    polygon_shape(s, body, POLY_N(body), FILL(MAGENTA), FILL(OUTLINE));
    Pt spike_a[] = { {20,6},{22,1},{24,6} };
    polygon_shape(s, spike_a, 3, FILL(PINK), FILL(OUTLINE));
    Pt spike_b[] = { {28,4},{28,0},{30,4} };
    polygon_shape(s, spike_b, 3, FILL(PINK), FILL(OUTLINE));
    Pt spike_c[] = { {36,6},{34,1},{32,6} };
    polygon_shape(s, spike_c, 3, FILL(PINK), FILL(OUTLINE));
    draw_arc(s, 16, 9, 40, 18, 185.0f, 350.0f, PINK);
    Pt mouth[] = { {19,24},{23,18},{33,18},{37,24},{34,31},{22,31} };
    polygon_shape(s, mouth, POLY_N(mouth), FILL(PLUM), FILL(LAVENDER));
    add_eye(s, 20, 16, 24, 20, CYAN);
    add_eye(s, 26, 15, 30, 19, CYAN);
    add_eye(s, 32, 16, 36, 20, CYAN);
    draw_arc(s, 24, 23, 32, 28, 10.0f, 170.0f, PEACH);
    int legs[7][2] = { {17,-2}, {21,-1}, {25,0}, {29,1}, {33,2}, {37,3}, {41,4} };
    Color leg_colors[7] = { CYAN, WHITE, CYAN, WHITE, CYAN, WHITE, CYAN };
    for (int i = 0; i < 7; ++i) {
        draw_line(s, legs[i][0], 35, legs[i][0] + legs[i][1], 54, leg_colors[i]);
    }
    draw_arc(s, 7, 12, 49, 44, 10.0f, 170.0f, with_alpha(PINK, 180));
    put_pixel_raw(s, 28, 8, WHITE);
    return upscale_surface(s, 4);
}

static SDL_Surface *make_boss_vortex_larva(void) {
    SDL_Surface *s = make_surface(56, 56);
    int bounds[5][4] = { {22,5,34,13}, {19,11,37,21}, {16,18,40,30}, {14,28,42,41}, {12,37,44,51} };
    Color colors[5] = { MOSS, GREEN, MINT, TEAL, CYAN };
    for (int i = 0; i < 5; ++i) {
        ellipse_shape(s, bounds[i][0], bounds[i][1], bounds[i][2], bounds[i][3], FILL(colors[i]), FILL(OUTLINE));
    }
    draw_line(s, 28, 8, 28, 47, WHITE);
    Pt tufts[6][3] = {
        { {20,7},{18,1},{23,5} },
        { {36,7},{38,1},{33,5} },
        { {17,20},{10,17},{15,23} },
        { {39,20},{46,17},{41,23} },
        { {17,33},{8,34},{16,37} },
        { {39,33},{48,34},{40,37} }
    };
    for (int i = 0; i < 6; ++i) {
        polygon_shape(s, tufts[i], 3, FILL(BONE), FILL(OUTLINE));
    }
    add_eye(s, 23, 38, 27, 42, ACID);
    add_eye(s, 29, 38, 33, 42, ACID);
    Pt foot_l[] = { {20,46},{15,54},{21,52} };
    polygon_shape(s, foot_l, 3, FILL(WHITE), FILL(OUTLINE));
    Pt foot_r[] = { {36,46},{35,52},{41,54} };
    polygon_shape(s, foot_r, 3, FILL(WHITE), FILL(OUTLINE));
    int aura_r[3] = { 18, 24, 30 };
    Color aura_c[3] = { CYAN, WHITE, TEAL };
    for (int i = 0; i < 3; ++i) {
        int r = aura_r[i];
        draw_arc(s, 28 - r, 28 - r, 28 + r, 28 + r, 35.0f, 325.0f, with_alpha(aura_c[i], 160));
    }
    return upscale_surface(s, 4);
}

static SDL_Surface *make_boss_nebula_mother(void) {
    SDL_Surface *s = make_surface(56, 56);
    Pt body[] = { {14,10},{20,6},{36,6},{42,10},{46,18},{45,32},{40,40},{16,40},{11,32},{10,18} };
    polygon_shape(s, body, POLY_N(body), FILL(CRIMSON), FILL(OUTLINE));
    ellipse_shape(s, 18, 14, 38, 30, FILL(ORANGE), FILL(AMBER));
    Pt focus[] = { {28,19},{33,25},{28,31},{23,25} };
    polygon_shape(s, focus, POLY_N(focus), FILL(PEACH), FILL(OUTLINE));
    add_eye(s, 26, 22, 30, 26, RED);
    int eggs[3][2] = { {18,33}, {28,36}, {38,33} };
    Color egg_colors[3] = { YELLOW, AMBER, YELLOW };
    for (int i = 0; i < 3; ++i) {
        int x = eggs[i][0];
        int y = eggs[i][1];
        ellipse_shape(s, x - 5, y - 4, x + 5, y + 4, FILL(egg_colors[i]), FILL(OUTLINE));
        put_pixel_raw(s, x, y, WHITE);
    }
    int xs[3] = { 18, 28, 38 };
    for (int i = 0; i < 3; ++i) {
        int x = xs[i];
        draw_line(s, x, 37, x - 2, 52, PINK);
    }
    Pt fin_l[] = { {10,18},{4,24},{10,28} };
    polygon_shape(s, fin_l, 3, FILL(CORAL), FILL(OUTLINE));
    Pt fin_r[] = { {46,18},{52,24},{46,28} };
    polygon_shape(s, fin_r, 3, FILL(CORAL), FILL(OUTLINE));
    draw_arc(s, 8, 10, 48, 44, 0.0f, 360.0f, with_alpha(PINK, 140));
    return upscale_surface(s, 4);
}

static SDL_Surface *make_boss_pulsing_crystal(void) {
    SDL_Surface *s = make_surface(56, 56);
    Pt outer[] = { {28,4},{42,17},{49,28},{42,40},{28,52},{14,40},{7,28},{14,17} };
    polygon_shape(s, outer, POLY_N(outer), FILL(CYAN), FILL(OUTLINE));
    Pt inner[] = { {28,10},{36,19},{39,28},{36,37},{28,46},{20,37},{17,28},{20,19} };
    polygon_shape(s, inner, POLY_N(inner), FILL(WHITE), FILL(TEAL));
    Pt spikes[4][3] = {
        { {28,0},{34,10},{22,10} },
        { {56,28},{46,34},{46,22} },
        { {28,56},{22,46},{34,46} },
        { {0,28},{10,22},{10,34} }
    };
    for (int i = 0; i < 4; ++i) {
        polygon_shape(s, spikes[i], 3, FILL(MINT), FILL(OUTLINE));
    }
    add_eye(s, 24, 24, 32, 32, INDIGO);
    draw_line(s, 28, 4, 28, 52, TEAL);
    draw_line(s, 7, 28, 49, 28, with_alpha(WHITE, 220));
    put_pixel_raw(s, 28, 12, WHITE);
    put_pixel_raw(s, 18, 28, WHITE);
    put_pixel_raw(s, 38, 28, WHITE);
    return upscale_surface(s, 4);
}

static SDL_Surface *make_boss_extinction_protocol(void) {
    SDL_Surface *s = make_surface(56, 56);
    Pt body[] = { {28,4},{38,8},{46,18},{48,30},{42,44},{28,52},{14,44},{8,30},{10,18},{18,8} };
    polygon_shape(s, body, POLY_N(body), FILL(SLATE), FILL(OUTLINE));
    Pt wing_l[] = { {16,16},{6,24},{16,32} };
    polygon_shape(s, wing_l, 3, FILL(INDIGO), FILL(OUTLINE));
    Pt wing_r[] = { {40,16},{50,24},{40,32} };
    polygon_shape(s, wing_r, 3, FILL(INDIGO), FILL(OUTLINE));
    Pt crown[] = { {18,10},{28,4},{38,10},{34,16},{22,16} };
    polygon_shape(s, crown, POLY_N(crown), FILL(VIOLET), FILL(OUTLINE));
    rect_shape(s, 20, 16, 36, 34, FILL(GUNMETAL), FILL(CYAN));
    add_eye(s, 24, 20, 32, 28, MAGENTA);
    rect_shape(s, 24, 34, 32, 40, FILL(INDIGO), FILL(OUTLINE));
    draw_line(s, 24, 40, 18, 52, WHITE);
    draw_line(s, 32, 40, 38, 52, WHITE);
    draw_line(s, 28, 0, 28, 6, PINK);
    draw_line(s, 28, 50, 28, 56, PINK);
    draw_arc(s, 10, 8, 46, 44, 0.0f, 360.0f, with_alpha(PINK, 140));
    return upscale_surface(s, 4);
}

static SDL_Surface *make_boss_final(void) {
    SDL_Surface *s = make_surface(56, 56);
    draw_arc(s, 4, 4, 52, 52, 0.0f, 360.0f, with_alpha(PINK, 220));
    draw_arc(s, 8, 8, 48, 48, 0.0f, 360.0f, with_alpha(CYAN, 180));
    Pt body[] = { {28,5},{40,10},{48,18},{50,32},{42,44},{28,51},{14,44},{6,32},{8,18},{16,10} };
    polygon_shape(s, body, POLY_N(body), FILL(INDIGO), FILL(OUTLINE));
    Pt fin_l[] = { {16,12},{12,6},{20,10} };
    polygon_shape(s, fin_l, 3, FILL(PINK), FILL(OUTLINE));
    Pt fin_r[] = { {40,12},{44,6},{36,10} };
    polygon_shape(s, fin_r, 3, FILL(PINK), FILL(OUTLINE));
    pieslice_shape(s, 14, 12, 42, 31, 180.0f, 360.0f, FILL(MAGENTA), FILL(PINK));
    ellipse_shape(s, 18, 18, 38, 36, FILL(CYAN), FILL(WHITE));
    Pt diamond[] = { {28,15},{34,27},{28,39},{22,27} };
    polygon_shape(s, diamond, POLY_N(diamond), FILL(WHITE), FILL(TEAL));
    Pt cheek_l[] = { {15,23},{9,26},{15,30} };
    polygon_shape(s, cheek_l, 3, FILL(SLATE), FILL(OUTLINE));
    Pt cheek_r[] = { {41,23},{47,26},{41,30} };
    polygon_shape(s, cheek_r, 3, FILL(SLATE), FILL(OUTLINE));
    add_eye(s, 25, 24, 31, 30, INDIGO);
    int legs[6][2] = { {18,-2}, {22,-1}, {26,0}, {30,1}, {34,2}, {38,3} };
    Color leg_colors[6] = { CYAN, WHITE, CYAN, WHITE, CYAN, WHITE };
    for (int i = 0; i < 6; ++i) {
        draw_line(s, legs[i][0], 31, legs[i][0] + legs[i][1], 52, leg_colors[i]);
    }
    draw_line(s, 28, 0, 28, 9, LAVENDER);
    draw_line(s, 0, 28, 9, 28, LAVENDER);
    draw_line(s, 47, 28, 56, 28, LAVENDER);
    return upscale_surface(s, 4);
}

static SDL_Surface *make_bullet_player(void) {
    SDL_Surface *s = make_surface(10, 18);
    Pt body[] = { {5,0},{8,4},{8,12},{5,17},{2,12},{2,4} };
    polygon_shape(s, body, POLY_N(body), FILL(CYAN), FILL(OUTLINE));
    draw_line(s, 5, 2, 5, 14, WHITE);
    draw_line(s, 5, 14, 5, 17, BLUE);
    return upscale_surface(s, 2);
}

static SDL_Surface *make_bullet_enemy(void) {
    SDL_Surface *s = make_surface(10, 16);
    ellipse_shape(s, 2, 1, 8, 7, FILL(MAGENTA), FILL(OUTLINE));
    Pt tail[] = { {5,6},{8,14},{2,14} };
    polygon_shape(s, tail, 3, FILL(RED), FILL(OUTLINE));
    put_pixel_raw(s, 5, 4, WHITE);
    return upscale_surface(s, 2);
}

static SDL_Surface *make_bullet_jelly(void) {
    SDL_Surface *s = make_surface(12, 12);
    ellipse_shape(s, 1, 1, 10, 10, FILL(MAGENTA), FILL(OUTLINE));
    ellipse_shape(s, 3, 3, 8, 8, FILL(PINK), FILL(LAVENDER));
    put_pixel_raw(s, 5, 3, WHITE);
    put_pixel_raw(s, 5, 7, CYAN);
    return upscale_surface(s, 3);
}

static SDL_Surface *make_bullet_vortex(void) {
    SDL_Surface *s = make_surface(10, 18);
    Pt body[] = { {5,0},{8,4},{8,11},{5,17},{2,11},{2,4} };
    polygon_shape(s, body, POLY_N(body), FILL(MINT), FILL(OUTLINE));
    draw_line(s, 5, 2, 5, 14, WHITE);
    draw_line(s, 3, 8, 7, 8, CYAN);
    return upscale_surface(s, 2);
}

static SDL_Surface *make_bullet_brood(void) {
    SDL_Surface *s = make_surface(12, 16);
    ellipse_shape(s, 2, 1, 10, 10, FILL(ORANGE), FILL(OUTLINE));
    Pt tail[] = { {6,8},{9,15},{3,15} };
    polygon_shape(s, tail, 3, FILL(AMBER), FILL(OUTLINE));
    put_pixel_raw(s, 6, 4, WHITE);
    return upscale_surface(s, 2);
}

static SDL_Surface *make_bullet_crystal(void) {
    SDL_Surface *s = make_surface(12, 16);
    Pt outer[] = { {6,0},{11,6},{6,15},{1,6} };
    polygon_shape(s, outer, POLY_N(outer), FILL(CYAN), FILL(OUTLINE));
    Pt inner[] = { {6,3},{8,6},{6,11},{4,6} };
    polygon_shape(s, inner, POLY_N(inner), FILL(WHITE), FILL(TEAL));
    put_pixel_raw(s, 6, 2, WHITE);
    return upscale_surface(s, 2);
}

static SDL_Surface *make_bullet_protocol(void) {
    SDL_Surface *s = make_surface(14, 14);
    rect_shape(s, 2, 2, 11, 11, FILL(SLATE), FILL(CYAN));
    rect_shape(s, 4, 4, 9, 9, FILL(GUNMETAL), FILL(MAGENTA));
    draw_line(s, 6, 0, 6, 13, WHITE);
    draw_line(s, 0, 6, 13, 6, WHITE);
    return upscale_surface(s, 2);
}

static SDL_Surface *make_bullet_core(void) {
    SDL_Surface *s = make_surface(14, 14);
    ellipse_shape(s, 1, 1, 12, 12, FILL(INDIGO), FILL(PINK));
    ellipse_shape(s, 3, 3, 10, 10, NO_FILL, FILL(CYAN));
    ellipse_shape(s, 5, 5, 8, 8, FILL(WHITE), FILL(TEAL));
    put_pixel_raw(s, 6, 2, LAVENDER);
    put_pixel_raw(s, 6, 10, LAVENDER);
    return upscale_surface(s, 2);
}

static SDL_Surface *make_missile(void) {
    SDL_Surface *s = make_surface(12, 20);
    Pt body[] = { {6,0},{10,6},{10,14},{6,19},{2,14},{2,6} };
    polygon_shape(s, body, POLY_N(body), FILL(ORANGE), FILL(OUTLINE));
    draw_line(s, 6, 3, 6, 15, YELLOW);
    draw_line(s, 2, 11, 0, 15, WHITE);
    draw_line(s, 10, 11, 12, 15, WHITE);
    put_pixel_raw(s, 6, 2, WHITE);
    return upscale_surface(s, 2);
}

static SDL_Surface *make_core_shard(void) {
    SDL_Surface *s = make_surface(12, 12);
    Pt outer[] = { {6,0},{11,6},{6,11},{0,6} };
    polygon_shape(s, outer, POLY_N(outer), FILL(CYAN), FILL(OUTLINE));
    Pt inner[] = { {6,2},{9,6},{6,9},{3,6} };
    polygon_shape(s, inner, POLY_N(inner), FILL(WHITE), FILL(TEAL));
    put_pixel_raw(s, 6, 1, WHITE);
    return upscale_surface(s, 4);
}

static SDL_Surface *make_repair_core(void) {
    SDL_Surface *s = make_surface(12, 12);
    ellipse_shape(s, 1, 1, 10, 10, FILL(GREEN), FILL(OUTLINE));
    rect_shape(s, 5, 2, 6, 9, FILL(WHITE), NO_FILL);
    rect_shape(s, 2, 5, 9, 6, FILL(WHITE), NO_FILL);
    put_pixel_raw(s, 5, 5, MINT);
    return upscale_surface(s, 4);
}

static SDL_Surface *make_panel(void) {
    SDL_Surface *s = make_surface(120, 54);
    rounded_rect_shape(s, 1, 1, 118, 52, 4, FILL(((Color){10, 16, 30, 232})), FILL(CYAN));
    stroke_rect_box(s, 5, 5, 114, 48, with_alpha(WHITE, 110));
    stroke_rect_box(s, 8, 8, 32, 16, with_alpha(CYAN, 140));
    stroke_rect_box(s, 88, 8, 112, 16, with_alpha(CYAN, 140));
    stroke_rect_box(s, 11, 21, 109, 43, with_alpha(WHITE, 72));
    for (int y = 23; y < 42; y += 4) {
        draw_line(s, 13, y, 107, y, with_alpha(BLUE, 42));
    }
    for (int x = 16; x < 106; x += 16) {
        put_pixel_raw(s, x, 10, PINK);
        put_pixel_raw(s, x, 45, PINK);
    }
    put_pixel_raw(s, 5, 5, WHITE);
    put_pixel_raw(s, 114, 5, WHITE);
    return upscale_surface(s, 4);
}

static SDL_Surface *make_attack_banner(void) {
    SDL_Surface *s = make_surface(96, 24);
    rounded_rect_shape(s, 1, 4, 94, 20, 6, FILL(((Color){12, 18, 32, 214})), FILL(with_alpha(CYAN, 220)));
    stroke_rect_box(s, 7, 7, 88, 17, with_alpha(WHITE, 120));
    draw_line(s, 18, 4, 24, 1, with_alpha(ORANGE, 180));
    draw_line(s, 72, 1, 78, 4, with_alpha(ORANGE, 180));
    draw_line(s, 18, 20, 24, 23, with_alpha(ORANGE, 180));
    draw_line(s, 72, 23, 78, 20, with_alpha(ORANGE, 180));
    draw_line(s, 24, 12, 72, 12, with_alpha(WHITE, 180));
    for (int x = 28; x < 69; x += 10) {
        put_pixel_raw(s, x, 8, CYAN);
        put_pixel_raw(s, x, 16, ORANGE);
    }
    stroke_rect_box(s, 10, 10, 13, 13, with_alpha(PINK, 220));
    stroke_rect_box(s, 82, 10, 85, 13, with_alpha(PINK, 220));
    return upscale_surface(s, 4);
}

/* ---------------------------- font atlas ----------------------------- */

static const uint32_t FONT_CODEPOINTS[] = {
    32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47,
    48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63,
    64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79,
    80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95,
    96, 97, 98, 99, 100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111,
    112, 113, 114, 115, 116, 117, 118, 119, 120, 121, 122, 123, 124, 125, 126,
    0x00B7, 0x00DA, 0x00E1, 0x00E3, 0x00E7, 0x00E9, 0x00EA,
    0x00ED, 0x00F3, 0x00F4, 0x00F5, 0x00FA, 0x2022,
    0x2190, 0x2191, 0x2192, 0x2193
};

static const char *FONT_TTF_CANDIDATES[] = {
    "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
    "/usr/share/fonts/truetype/noto/NotoSansMono-Regular.ttf",
    NULL
};

static TTF_Font *open_font(void) {
    for (int i = 0; FONT_TTF_CANDIDATES[i] != NULL; ++i) {
        TTF_Font *font = TTF_OpenFont(FONT_TTF_CANDIDATES[i], (float) FONT_TTF_SIZE);
        if (font != NULL) {
            return font;
        }
    }
    return NULL;
}

static SDL_Surface *make_bitmap_font(void) {
    int glyph_count = (int) (sizeof(FONT_CODEPOINTS) / sizeof(FONT_CODEPOINTS[0]));
    int rows = (glyph_count + FONT_COLUMNS - 1) / FONT_COLUMNS;
    SDL_Surface *atlas = make_surface(FONT_COLUMNS * FONT_CELL_W, rows * FONT_CELL_H);
    TTF_Font *font = open_font();
    if (font == NULL) {
        fprintf(stderr, "no suitable TTF font found\n");
        exit(1);
    }
    SDL_Color white_color = { 255, 255, 255, 255 };
    for (int index = 0; index < glyph_count; ++index) {
        Uint32 cp = FONT_CODEPOINTS[index];
        SDL_Surface *glyph = TTF_RenderGlyph_Blended(font, cp, white_color);
        if (glyph == NULL) {
            continue;
        }
        int gw = glyph->w;
        int gh = glyph->h;
        Uint8 *mask = (Uint8 *) calloc((size_t) gw * (size_t) gh, 1);
        Uint8 *thick = (Uint8 *) calloc((size_t) gw * (size_t) gh, 1);
        if (mask == NULL || thick == NULL) {
            free(mask); free(thick);
            SDL_DestroySurface(glyph);
            continue;
        }
        for (int gy = 0; gy < gh; ++gy) {
            for (int gx = 0; gx < gw; ++gx) {
                Uint8 *p = (Uint8 *) glyph->pixels + (size_t) gy * (size_t) glyph->pitch + (size_t) gx * 4u;
                if (p[3] >= 100) mask[gy * gw + gx] = 1;
            }
        }
        /* Mild horizontal dilation: each on-pixel sets its right neighbor too. */
        for (int gy = 0; gy < gh; ++gy) {
            for (int gx = 0; gx < gw; ++gx) {
                if (mask[gy * gw + gx] ||
                    (gx > 0 && mask[gy * gw + (gx - 1)])) {
                    thick[gy * gw + gx] = 1;
                }
            }
        }
        int gx0 = gw, gy0 = gh, gx1 = -1, gy1 = -1;
        for (int gy = 0; gy < gh; ++gy) {
            for (int gx = 0; gx < gw; ++gx) {
                if (thick[gy * gw + gx]) {
                    if (gx < gx0) gx0 = gx;
                    if (gy < gy0) gy0 = gy;
                    if (gx > gx1) gx1 = gx;
                    if (gy > gy1) gy1 = gy;
                }
            }
        }
        int cell_x = (index % FONT_COLUMNS) * FONT_CELL_W;
        int cell_y = (index / FONT_COLUMNS) * FONT_CELL_H;
        int glyph_w = gx1 < 0 ? 0 : (gx1 - gx0 + 1);
        int glyph_h = gy1 < 0 ? 0 : (gy1 - gy0 + 1);
        int draw_x = cell_x + (glyph_w < FONT_CELL_W ? (FONT_CELL_W - glyph_w) / 2 : 0) - gx0;
        int draw_y = cell_y + (glyph_h < FONT_CELL_H ? (FONT_CELL_H - glyph_h) / 2 : 0) - gy0;
        if (gx1 >= 0) {
            for (int gy = gy0; gy <= gy1; ++gy) {
                for (int gx = gx0; gx <= gx1; ++gx) {
                    if (!thick[gy * gw + gx]) continue;
                    int ax = draw_x + gx;
                    int ay = draw_y + gy;
                    if (ax < cell_x || ay < cell_y) continue;
                    if (ax >= cell_x + FONT_CELL_W || ay >= cell_y + FONT_CELL_H) continue;
                    put_pixel_raw(atlas, ax, ay, WHITE);
                }
            }
        }
        free(thick);
        free(mask);
        SDL_DestroySurface(glyph);
    }
    TTF_CloseFont(font);
    return atlas;
}

/* ---------------------------- main ----------------------------- */

int main(int argc, char **argv) {
    const char *out_dir = "assets";
    if (argc >= 2) {
        out_dir = argv[1];
    }

    if (!SDL_Init(0)) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    if (!TTF_Init()) {
        fprintf(stderr, "TTF_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    mkdir(out_dir, 0775);

    for (int i = 1; i <= 5; ++i) {
        char name[64];
        snprintf(name, sizeof(name), "backgrounds/sector-%d.png", i);
        save_surface(make_background(i), out_dir, name);
    }

    save_surface(make_player(),            out_dir, "player/core-9.png");
    save_surface(make_player_aster(),      out_dir, "player/aster-runner.png");
    save_surface(make_player_bulwark(),    out_dir, "player/bulwark-rx.png");
    save_surface(make_player_mantis(),     out_dir, "player/mantis-rig.png");
    save_surface(make_player_prism(),      out_dir, "player/prism-7.png");
    save_surface(make_player_nullspear(),  out_dir, "player/null-spear.png");

    save_surface(make_enemy_jelly(),       out_dir, "enemies/rose-jelly.png");
    save_surface(make_enemy_spore(),       out_dir, "enemies/cinder-spore.png");
    save_surface(make_enemy_larva(),       out_dir, "enemies/spine-larva.png");
    save_surface(make_enemy_medusa(),      out_dir, "enemies/veil-medusa.png");
    save_surface(make_enemy_crystal(),     out_dir, "enemies/prism-drone.png");
    save_surface(make_enemy_protocol(),    out_dir, "enemies/protocol-drone.png");
    save_surface(make_enemy_manta(),       out_dir, "enemies/sun-manta.png");
    save_surface(make_enemy_sentinel(),    out_dir, "enemies/null-sentinel.png");
    save_surface(make_enemy_razorwing(),   out_dir, "enemies/razorwing-striker.png");
    save_surface(make_enemy_orbiter(),     out_dir, "enemies/watcher-orbiter.png");
    save_surface(make_enemy_tendril(),     out_dir, "enemies/rose-tendril.png");
    save_surface(make_enemy_broodpod(),    out_dir, "enemies/brood-pod.png");

    save_surface(make_boss_jelly_prime(),         out_dir, "bosses/aurelia-prime.png");
    save_surface(make_boss_vortex_larva(),        out_dir, "bosses/kharvax-vortex-spine.png");
    save_surface(make_boss_nebula_mother(),       out_dir, "bosses/matriarch-naeva.png");
    save_surface(make_boss_pulsing_crystal(),     out_dir, "bosses/ilyon-prismheart.png");
    save_surface(make_boss_extinction_protocol(), out_dir, "bosses/px77-extinction-marshal.png");
    save_surface(make_boss_final(),               out_dir, "bosses/aion-nebula-core.png");

    save_surface(make_bullet_player(),     out_dir, "projectiles/bullet-player.png");
    save_surface(make_bullet_enemy(),      out_dir, "projectiles/bullet-enemy.png");
    save_surface(make_bullet_jelly(),      out_dir, "projectiles/bullet-jelly.png");
    save_surface(make_bullet_vortex(),     out_dir, "projectiles/bullet-vortex.png");
    save_surface(make_bullet_brood(),      out_dir, "projectiles/bullet-brood.png");
    save_surface(make_bullet_crystal(),    out_dir, "projectiles/bullet-crystal.png");
    save_surface(make_bullet_protocol(),   out_dir, "projectiles/bullet-protocol.png");
    save_surface(make_bullet_core(),       out_dir, "projectiles/bullet-core.png");
    save_surface(make_missile(),           out_dir, "projectiles/missile.png");
    save_surface(make_core_shard(),        out_dir, "collectibles/core-shard.png");
    save_surface(make_repair_core(),       out_dir, "collectibles/repair-core.png");
    save_surface(make_panel(),             out_dir, "ui/ui-panel.png");
    save_surface(make_attack_banner(),     out_dir, "ui/ui-attack-banner.png");
    save_surface(make_bitmap_font(),       out_dir, "ui/ui-font.png");

    TTF_Quit();
    SDL_Quit();
    return 0;
}
