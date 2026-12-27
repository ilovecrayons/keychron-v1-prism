// SPDX-License-Identifier: GPL-2.0-or-later
#include "prism.h"

static inline uint8_t peak(uint8_t a, uint8_t b) {
    return a > b ? a : b;
}

static inline uint8_t facet(uint8_t phase) {
    return phase < 128 ? phase * 2 : (255 - phase) * 2;
}

rgb_t prism_kaleidoscope(const prism_frame_t *f, prism_pixel_t p) {
    // Fold both axes, then slide two sets of diagonal facets past each other.
    int     x = abs(p.x - 112), y = abs(p.y - 32);
    uint8_t a = facet(4 * (x + y) + (f->time >> 4));
    uint8_t b = facet(4 * (x - y) - (f->time >> 5));
    uint8_t edge = prism_falloff(abs(a - b), 88);
    rgb_t   glass = prism_color(f, 103 + (a >> 2), 229, 24 + (b >> 3) + (edge >> 3));
    uint8_t bloom = 0;
    for (uint8_t i = 0; i < f->count; ++i) {
        const prism_hit_t *h = &f->hits[i];
        if (h->age >= 1280) break;
        int d = abs(x - abs(h->x - 112)) + abs(y - abs(h->y - 32));
        int radius = 18 + h->age / 16;
        if (d >= radius) continue;
        // A bright cut rim separates from the slowly fading jewel at the center.
        uint8_t rim  = prism_falloff(abs(d - (radius - 18)), 18);
        uint8_t core = prism_falloff(d, radius);
        bloom = peak(bloom, scale8(peak(rim, core), prism_falloff(h->age, 1280)));
    }
    return prism_add(glass, prism_color(f, 169 + (b >> 3), 175, bloom));
}

// Trace a straight line on an unfolded board. The two virtual copies of each
// column cover the return paths; fold the vertical coordinate every 64 units.
static uint8_t laser_ray(int dx, int y, int origin, int slope, int travel) {
    int lag = travel - abs(dx);
    if (lag <= -20 || lag >= 104) return 0;
    int line = 64 - abs((origin + slope * dx / 2 + 256) % 128 - 64);
    uint8_t tail = lag < 0 ? prism_falloff(-lag, 20) : prism_falloff(lag, 104);
    return scale8(tail, prism_falloff(abs(y - line), 17));
}

rgb_t prism_laser(const prism_frame_t *f, prism_pixel_t p) {
    uint8_t u = sin8(p.x * 4 + (f->time >> 4));
    uint8_t v = sin8(p.y * 6 - (f->time >> 5));
    rgb_t grid = prism_color(f, 172 + (u >> 4), 230, 24 + scale8(u, u) / 9 + scale8(v, v) / 9);
    uint8_t beam = 0;
    for (uint8_t i = 0; i < f->count; ++i) {
        const prism_hit_t *h = &f->hits[i];
        if (h->age >= 1024) break;
        int travel = h->age / 5;
        int slope  = ((h->x + h->y) & 16) ? 1 : -1;
        uint8_t ray = laser_ray(p.x - h->x, p.y, h->y, slope, travel);
        ray = peak(ray, laser_ray(-p.x - h->x, p.y, h->y, slope, travel));
        ray = peak(ray, laser_ray(448 - p.x - h->x, p.y, h->y, slope, travel));
        beam = peak(beam, scale8(ray, 255 - h->age / 4));
    }
    return prism_add(grid, prism_color(f, 220 + (beam >> 4), 220, beam));
}

rgb_t prism_velvet(const prism_frame_t *f, prism_pixel_t p) {
    uint8_t sway = sin8((f->time >> 5) + p.y * 2 + p.x);
    uint8_t nap  = sin8(p.x * 5 + (sway >> 2) + (f->time >> 5));
    uint8_t fold = scale8(nap, nap);
    rgb_t cloth = prism_color(f, 234 + (nap >> 3), 242, 25 + scale8(fold, 56));
    uint8_t gold = 0;
    for (uint8_t i = 0; i < f->count; ++i) {
        const prism_hit_t *h = &f->hits[i];
        if (h->age >= 1536) break;
        // The curtains lift and part, catching a second glint off the valance.
        int lift = h->age / 14;
        int dy   = p.y - abs(h->y - lift);
        int dx   = abs(p.x - h->x) - lift * (224 - lift) / 160 - dy / 3;
        uint8_t ribbon = scale8(prism_falloff(abs(dx), 24), prism_falloff(abs(dy), 48));
        gold = peak(gold, scale8(ribbon, prism_falloff(h->age, 1536)));
    }
    return prism_add(cloth, prism_color(f, 24 + (fold >> 4), 203, gold));
}

rgb_t prism_equalizer(const prism_frame_t *f, prism_pixel_t p) {
    // Quantize the staggered rows into music bands reflected across the midline.
    int band = (p.x + 7) / 15;
    int y = abs(p.y - 32);
    uint8_t beat = sin8(band * 71 + (f->time >> 3));
    uint8_t bass = sin8(band * 23 - (f->time >> 4));
    int idle = 4 + (beat >> 4) + (bass >> 4);
    uint8_t level = 0;
    for (uint8_t i = 0; i < f->count; ++i) {
        const prism_hit_t *h = &f->hits[i];
        if (h->age >= 1152) break;
        int offset = abs(band - (h->x + 7) / 15);
        if (offset > 2) continue;
        int age = h->age - offset * 96;
        uint8_t gain = age < 0 ? prism_falloff(-age, 96) : prism_falloff(age, 960);
        level = peak(level, scale8(gain, 255 - offset * 80));
    }
    int height = idle + (32 - idle) * level / 255;
    uint8_t tip = prism_falloff(abs(y - height), 11);
    uint8_t bar = y <= height ? 255 : prism_falloff(y - height, 10);
    uint8_t value = 24 + scale8(bar, 30 + scale8(level, 163)) + (tip >> 3);
    return prism_color(f, 125 - y * 3 - (level >> 4), 242 - (tip >> 2), value);
}
