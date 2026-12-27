// SPDX-License-Identifier: GPL-2.0-or-later
#include "prism.h"

// A brief contact glow, independent of accumulated heat or typing speed.
static uint8_t contact_glow(const prism_frame_t *f, prism_pixel_t p) {
    uint8_t glow = 0;
    for (uint8_t i = 0; i < f->count; ++i) {
        const prism_hit_t *hit = &f->hits[i];
        if (hit->age >= 512) break;
        int distance = abs(p.x - hit->x) + abs(p.y - hit->y);
        int light    = 255 - hit->age / 2 - 9 * distance;
        if (light > glow) glow = light;
    }
    return glow;
}

rgb_t prism_heatmap(const prism_frame_t *f, prism_pixel_t p) {
    // A cool scanning contour gives way to persistent cyan, gold and red hot spots.
    uint8_t phase = f->time >> 5;
    uint8_t ridge = sin8(p.x + sin8(3 * p.y + phase) / 4 - phase);
    uint8_t cold  = 26 + scale8(ridge, ridge) / 8;
    uint8_t glow  = contact_glow(f, p);
    uint8_t hue   = 166 - scale8(p.heat, 167);
    uint8_t value = qadd8(cold + scale8(p.heat, 192), scale8(glow, 160));
    return prism_color(f, hue, 245 - glow / 2, value);
}

rgb_t prism_fire(const prism_frame_t *f, prism_pixel_t p) {
    // Advect the fine detail upward through slowly swaying columns.
    uint8_t t      = f->time >> 3;
    uint8_t sway   = sin8(2 * p.y + t) / 4;
    uint8_t column = sin8(3 * p.x + sway + (f->time >> 5));
    uint8_t curl   = sin8(5 * p.x + 2 * p.y + t + column / 4);
    uint8_t fuel   = p.y + column / 4 + curl / 8;
    uint8_t flame  = 16 + scale8(fuel, fuel) + p.heat / 5;

    // Each strike sheds a rising tongue. Let it fan out at the top edge.
    for (uint8_t i = 0; i < f->count; ++i) {
        const prism_hit_t *hit = &f->hits[i];
        if (hit->age >= 1024) break;
        int rise  = hit->age / 12;
        int y     = rise < hit->y ? hit->y - rise : 0;
        int drift = (sin8(t + 3 * hit->x) - 128) * rise / 1024;
        int dx    = abs(p.x - hit->x - drift);
        // Fade the whole plume, not its radius. A spacebar strike should still
        // have a visible crest when it reaches the function row.
        int body = 255 - dx * (9 - rise / 16) - 6 * abs(p.y - y);
        if (body > 0) {
            uint8_t fade = 255 - hit->age * hit->age / 4096;
            uint8_t light = scale8(body, fade);
            if (light > flame) flame = light;
        }
    }
    return prism_color(f, 250 + flame / 5, 255 - scale8(flame, flame) / 3, flame);
}

rgb_t prism_intensity(const prism_frame_t *f, prism_pixel_t p) {
    // Mirrored chevrons accelerate outward, sweeping from indigo to vermilion.
    uint8_t wave  = sin8((f->tempo >> 4) - 2 * abs(p.x - 112) - p.y);
    uint8_t crest = scale8(wave, wave);
    uint8_t glow  = contact_glow(f, p);
    uint8_t hue   = 170 + scale8(f->energy, 91) + crest / 16;
    uint8_t base  = 24 + f->energy / 5 + scale8(crest, 48 + f->energy / 4);
    return prism_color(f, hue, 235 - glow / 2, qadd8(base, scale8(glow, 208)));
}
