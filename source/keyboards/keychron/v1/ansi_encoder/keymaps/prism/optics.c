// SPDX-License-Identifier: GPL-2.0-or-later
#include "prism.h"

rgb_t prism_mercury(const prism_frame_t *f, prism_pixel_t p) {
    // Long reflections bend over the surface; the brightest metal loses its tint.
    uint8_t bend = sin8(3 * p.y + (f->time >> 5) + sin8(p.x - (f->time >> 5)) / 2);
    uint8_t sky  = sin8(2 * p.x + bend / 3 - (f->time >> 4));
    uint8_t foil = scale8(sky, sky);
    uint8_t peak = 0;
    for (uint8_t i = 0; i < f->count; ++i) {
        const prism_hit_t *hit = &f->hits[i];
        if (hit->age >= 1600) {
            break;
        }
        int dx = abs(p.x - hit->x), dy = abs(p.y - hit->y);
        // Two bowed edges pinch together at 480 ms, then spring apart.
        int gap = hit->age < 480 ? (480 - hit->age) / 8 : (hit->age - 480) / 14;
        uint8_t rim = prism_falloff(abs(dx - gap - dy * dy / 96), 21);
        rim = scale8(rim, scale8(prism_falloff(dy, 54), prism_falloff(hit->age, 1600)));
        uint8_t bead = scale8(prism_falloff(dx + dy, 29), prism_falloff(hit->age, 520));
        uint8_t light = bead > rim ? bead : rim;
        if (light > peak) {
            peak = light;
        }
    }
    return prism_color(f, 197 - foil / 10 - peak / 16, 144 - foil / 5 - peak / 3, qadd8(24 + foil / 5, scale8(peak, 190)));
}

rgb_t prism_caustics(const prism_frame_t *f, prism_pixel_t p) {
    uint8_t lens = 0, sun = 0;
    for (uint8_t i = 0; i < f->count; ++i) {
        const prism_hit_t *hit = &f->hits[i];
        if (hit->age >= 1900) {
            break;
        }
        int dx = p.x - hit->x, dy = p.y - hit->y;
        uint8_t fade = prism_falloff(hit->age, 1900);
        uint8_t focus = scale8(prism_falloff(prism_distance(dx, dy), 72), fade);
        if (focus > lens) {
            lens = focus;
        }
        // A gold fleck skims toward mid-board and reflects off the pool walls.
        int x = hit->x < 112 ? dx : -dx;
        int y = 64 - abs(((hit->y + hit->age / 16) & 127) - 64);
        uint8_t ray = scale8(prism_falloff(abs(x - hit->age / 12) + abs(p.y - y), 28), fade);
        if (ray > sun) {
            sun = ray;
        }
    }
    // Refraction shifts the two crossing families of caustic lines in opposition.
    uint8_t u = 4 * p.x + 3 * p.y + sin8(5 * p.y + (f->time >> 4)) / 2 + lens / 3;
    uint8_t v = 2 * p.x - 6 * p.y + sin8(3 * p.x - (f->time >> 5)) / 2 - lens / 2;
    uint8_t a = prism_falloff(abs(u - 128), 75);
    uint8_t b = prism_falloff(abs(v - 128), 75);
    uint8_t facet = qadd8(a, b);
    rgb_t water = prism_color(f, 146 - facet / 10, 236 - facet / 4, 25 + facet / 5 + scale8(facet, lens) / 3);
    return prism_add(water, prism_color(f, 33, 203, scale8(sun, 222)));
}

rgb_t prism_dichroic(const prism_frame_t *f, prism_pixel_t p) {
    // Thin-film bands follow the changing thickness of a slow, folded sheet.
    uint8_t fold = sin8(2 * p.x - (f->time >> 5));
    uint8_t film = sin8(4 * p.y + p.x + fold / 2 + (f->time >> 4));
    rgb_t pearl = prism_color(f, 119 + film / 2, 195 - fold / 4, 27 + sin8(2 * film + 32) / 5);
    uint8_t rose = 0, mint = 0;
    for (uint8_t i = 0; i < f->count; ++i) {
        const prism_hit_t *hit = &f->hits[i];
        if (hit->age >= 1800) {
            break;
        }
        int dx = p.x - hit->x, dy = p.y - hit->y;
        // A tilted seam opens into two differently curved spectral ribbons.
        int seam = dy - dx * hit->age / 2400;
        int split = hit->age / 32 + dx * dx / 320;
        uint8_t reach = prism_falloff(abs(dx), 26 + hit->age / 9);
        uint8_t gain = scale8(reach, prism_falloff(hit->age, 1800));
        uint8_t a = scale8(prism_falloff(abs(seam - split), 18), gain);
        uint8_t b = scale8(prism_falloff(abs(seam + split), 18), gain);
        if (a > rose) {
            rose = a;
        }
        if (b > mint) {
            mint = b;
        }
    }
    rgb_t warm = prism_color(f, 218 + film / 8, 193, scale8(rose, 190));
    rgb_t cool = prism_color(f, 111 + film / 9, 204, scale8(mint, 148));
    return prism_add(pearl, prism_add(warm, cool));
}
