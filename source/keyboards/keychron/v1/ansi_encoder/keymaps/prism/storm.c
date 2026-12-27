// SPDX-License-Identifier: GPL-2.0-or-later
#include "prism.h"

// Keep overlapping strikes legible instead of blowing out the whole board.
static inline uint8_t peak(uint8_t a, uint8_t b) {
    return a > b ? a : b;
}

rgb_t prism_lightning(const prism_frame_t *f, prism_pixel_t p) {
    uint8_t cloud = sin8(p.x * 2 + p.y + (f->time >> 4));
    uint8_t veil  = sin8(p.y * 4 - p.x + (cloud >> 1) - (f->time >> 3));
    rgb_t   sky   = prism_color(f, 166 + (cloud >> 3), 231, 21 + (veil >> 3) + (f->energy >> 4));
    uint8_t bolt  = 0;
    for (uint8_t i = 0; i < f->count; ++i) {
        const prism_hit_t *h = &f->hits[i];
        if (h->age >= 720) break;
        int x   = abs(p.x - h->x);
        int lag = h->age - 3 * x;
        if (x >= 120 || lag < -45 || lag >= 360) continue;

        // Freeze each crooked path for its lifetime. Fork toward the roomier edge.
        int seed = h->x * 7 + h->y * 3 + (p.x < h->x ? 91 : 0);
        int bend = x < 8 ? 0 : (sin8(seed + ((x + 7) / 15) * 99) - 128) / 10;
        int y    = (p.y - h->y) * (h->y < 32 ? 1 : -1);
        uint8_t arc = prism_falloff(abs(y - bend), 18);
        if (x > 22) {
            uint8_t fork = prism_falloff(abs(y - (x - 22) / 2 + bend / 2), 16);
            arc = peak(arc, scale8(fork, 191));
        }
        uint8_t flash = lag < 0 ? prism_falloff(-lag, 45) : prism_falloff(lag, 360);
        bolt = peak(bolt, scale8(scale8(arc, flash), 255 - x * 3 / 2));
    }
    return prism_add(sky, prism_color(f, 148, 244 - (bolt * 3 / 4), bolt));
}

rgb_t prism_gravity(const prism_frame_t *f, prism_pixel_t p) {
    // Offset the falling glints across columns so they don't form horizontal bars.
    uint8_t phase = sin8(p.x * 5 + (f->time >> 6));
    uint8_t rain  = sin8(p.y * 3 + phase - (f->time >> 3));
    rgb_t   dusk  = prism_color(f, 136 + (phase >> 3), 221, 22 + scale8(rain, rain) / 5);
    uint8_t drop = 0, spray = 0;
    for (uint8_t i = 0; i < f->count; ++i) {
        const prism_hit_t *h = &f->hits[i];
        if (h->age >= 1024) break;
        int x = abs(p.x - h->x);
        if (x >= 84) continue;

        // Invert the fall curve to start the splash immediately on bottom-row hits.
        int age = h->age;
        int t   = age - 4 * sqrt16((64 - h->y) * 256);
        if (t < 120 && x < 20) {
            int y = t < 0 ? p.y - h->y - age * age / 4096 : p.y - 64;
            if (y < 0) y /= 2; // Longer trailing edge above the accelerating bead.
            uint8_t bead = scale8(prism_falloff(x, 20), prism_falloff(abs(y), 19));
            drop = peak(drop, t < 0 ? bead : scale8(bead, prism_falloff(t, 120)));
        }
        if (t < 0 || t >= 512) continue;
        int height = 64 - p.y;
        int lift   = t * (448 - t) / 1800;
        uint8_t sparks = prism_falloff(prism_distance(x - t / 8, height - lift), 22);
        uint8_t pool   = prism_falloff(x + 2 * height, 45);
        uint8_t flash = t < 80 ? t * 3 : prism_falloff(t - 80, 432);
        spray = peak(spray, scale8(peak(sparks, pool), flash));
    }
    return prism_add(dusk, prism_add(prism_color(f, 118, 105, drop), prism_color(f, 29, 167, spray)));
}

rgb_t prism_aurora(const prism_frame_t *f, prism_pixel_t p) {
    int     sway = 0;
    uint8_t glow = 0;
    for (uint8_t i = 0; i < f->count; ++i) {
        const prism_hit_t *h = &f->hits[i];
        if (h->age >= 1600) break;
        int x = p.x - h->x;
        if (abs(x) >= 80) continue;
        int d = prism_distance(x, p.y - h->y);
        if (d >= 80) continue;
        uint8_t strength = scale8(prism_falloff(d, 80), prism_falloff(h->age, 1600));
        sway += (sin8(h->age / 3 - d * 4) - 128) * strength / 2048;
        glow = peak(glow, scale8(prism_falloff(d, 34), prism_falloff(h->age, 840)));
    }

    // Broad silk folds carry finer vertical rays through mint, blue and orchid.
    uint8_t tide = sin8(p.x + (f->time >> 5));
    uint8_t fold = sin8(p.x * 3 + (tide >> 1) - (f->time >> 4));
    int     line = 4 + (tide >> 3) + (fold >> 3) + sway;
    uint8_t rays = sin8(p.x * 7 + p.y + (fold >> 2) + (f->time >> 3));
    uint8_t silk = scale8(prism_falloff(abs(p.y - line), 48), 42 + (rays >> 2));
    uint8_t hue  = 81 + (fold >> 2) + p.y + (p.heat >> 4);
    rgb_t   sky  = prism_color(f, hue, 213, 21 + silk + (p.heat >> 4));
    return prism_add(sky, prism_color(f, hue + 28, 110, glow));
}
