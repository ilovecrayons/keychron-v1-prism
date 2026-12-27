// SPDX-License-Identifier: GPL-2.0-or-later
#include "prism.h"

rgb_t prism_eclipse(const prism_frame_t *f, prism_pixel_t p) {
    // A copper rim with a rotating bright bead against the indigo sky.
    uint8_t phase = f->time >> 6;
    int dx = p.x - 112 - (sin8(phase) - 128) / 2;
    int dy = p.y - 32 - (sin8(phase + 64) - 128) / 10;
    int radius = prism_distance(dx, dy);
    uint8_t sky = 24 + sin8(p.x + 2 * p.y - 2 * phase) / 16;
    uint8_t bead = sin8(3 * phase + 4 * dx - 3 * dy);
    uint8_t rim = scale8(prism_falloff(abs(radius - 25), 17), 118 + bead / 3);
    uint8_t shade = prism_falloff(radius, 24);

    // Start each satellite one radius behind the key so the leading limb
    // lights it immediately. The shadow follows the rim across the board.
    for (uint8_t i = 0; i < f->count; ++i) {
        const prism_hit_t *hit = &f->hits[i];
        if (hit->age >= 2048) break;
        int travel = hit->age / 13 - 14;
        int x = hit->x + (hit->x < 112 ? travel : -travel);
        if (abs(p.x - x) >= 28) continue;
        int arc = (128 - sin8(64 + hit->age / 8)) / 10;
        int y = hit->y + (hit->y < 32 ? arc : -arc);
        int d = prism_distance(p.x - x, p.y - y);
        uint8_t fade = 255 - hit->age / 8;
        uint8_t edge = scale8(prism_falloff(abs(d - 14), 14), fade);
        uint8_t core = scale8(prism_falloff(d, 14), fade);
        if (edge > rim) rim = edge;
        if (core > shade) shade = core;
    }
    rgb_t dusk = prism_color(f, 178, 222, scale8(sky, 255 - shade));
    return prism_add(dusk, prism_color(f, 4 + rim / 9, 255 - rim / 4, rim));
}

// Fold drifting lights back into the canopy instead of losing edge strikes.
static uint8_t firefly(prism_pixel_t p, int x, int y, uint8_t pulse) {
    int dx = abs(p.x - (224 - abs(224 - abs(x))));
    int dy = abs(p.y - (64 - abs(64 - abs(y))));
    return scale8(prism_falloff(dx + dy, 23), 152 + scale8(pulse, 103));
}

rgb_t prism_fireflies(const prism_frame_t *f, prism_pixel_t p) {
    uint8_t t = f->time >> 4;
    uint8_t leaves = sin8(3 * p.x + sin8(t + 2 * p.y) / 4);
    uint8_t swarm = scale8(sin8(5 * p.x + t + leaves / 4), sin8(7 * p.y - t + leaves / 2));
    uint8_t glow = scale8(swarm, swarm) / 3;

    for (uint8_t i = 0; i < f->count; ++i) {
        const prism_hit_t *hit = &f->hits[i];
        if (hit->age >= 3072) break;
        int drift = hit->age / 48;
        uint8_t wing = hit->age / 6;
        int sway = (sin8(wing + hit->x) - 128) * drift / 512;
        int rise = hit->y < 32 ? drift : -drift;
        uint8_t a = firefly(p, hit->x + sway, hit->y + rise, sin8(wing + 64));
        uint8_t b = firefly(p, hit->x - drift, hit->y + rise / 2 + sway, sin8(wing + 150));
        uint8_t c = firefly(p, hit->x + drift, hit->y + rise / 3 - sway, sin8(wing));
        uint8_t pair = a > b ? a : b;
        uint8_t light = scale8(pair > c ? pair : c, 255 - hit->age / 12);
        if (light > glow) glow = light;
    }
    rgb_t forest = prism_color(f, 111 - leaves / 16, 245, 22 + leaves / 16);
    return prism_add(forest, prism_color(f, 61 - glow / 7, 244 - glow / 4, glow));
}

// In flight coordinates the head moves along y = x / 3. Confine the
// scintillation to the wake so the tip stays solid between keys.
static uint8_t streak(int x, int y, int travel, uint8_t sparkle) {
    int lag = travel - x;
    if (x <= -23 || lag <= -23 || lag >= 74) return 0;
    int offset = abs(3 * y - x) / 3;
    uint8_t head = prism_falloff(abs(lag) + offset, 23);
    if (lag <= 0 || x < 0) return head;
    uint8_t tail = scale8(prism_falloff(offset, 17), prism_falloff(lag, 74));
    tail = scale8(tail, 112 + sparkle / 2);
    return head > tail ? head : tail;
}

rgb_t prism_meteor(const prism_frame_t *f, prism_pixel_t p) {
    uint8_t sparkle = sin8(13 * p.x + 19 * p.y + (f->time >> 2));
    uint8_t stars = scale8(sparkle, sparkle);
    // Two staggered passes enter above the top row and leave below the deck.
    int pass = (f->time >> 4) & 511;
    uint8_t a = streak(276 - p.x, p.y + 24, pass, stars);
    uint8_t b = streak(184 - p.x, p.y + 8, (pass + 256) & 511, stars);
    uint8_t light = (a > b ? a : b) / 3;

    for (uint8_t i = 0; i < f->count; ++i) {
        const prism_hit_t *hit = &f->hits[i];
        if (hit->age >= 1440) break;
        // Aim into the longer half of each axis, even from a corner.
        int x = hit->x < 112 ? p.x - hit->x : hit->x - p.x;
        int y = hit->y < 32 ? p.y - hit->y : hit->y - p.y;
        uint8_t beam = streak(x, y, hit->age / 9, stars);
        if (hit->age > 675) beam = scale8(beam, (1440 - hit->age) / 3);
        if (beam > light) light = beam;
    }
    return prism_color(f, 183 + light / 9, 236 - light / 2, qadd8(22 + stars / 15, light));
}
