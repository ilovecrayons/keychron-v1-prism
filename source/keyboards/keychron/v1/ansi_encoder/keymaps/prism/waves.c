// SPDX-License-Identifier: GPL-2.0-or-later
#include "prism.h"

rgb_t prism_shockwave(const prism_frame_t *f, prism_pixel_t p) {
    // A slanting band of violet light under a hot pink compression front.
    uint8_t sweep = sin8(p.x + 2 * p.y - (f->time >> 4));
    rgb_t   base  = prism_color(f, 183 + (sweep >> 4), 243, 24 + scale8(sweep, sweep) / 6);
    uint8_t peak  = 0;
    uint8_t echo  = 0;
    for (uint8_t i = 0; i < f->count; ++i) {
        const prism_hit_t *hit = &f->hits[i];
        // Release the outgoing wave briefly on retrigger; never stack fronts.
        if (hit->age >= 1200 || (i && f->hits[i - 1].age >= 180)) {
            break;
        }
        int     behind = hit->age / 4 - prism_distance(p.x - hit->x, p.y - hit->y);
        uint8_t gain   = prism_falloff(hit->age, 1200);
        if (i) {
            gain = scale8(gain, prism_falloff(f->hits[i - 1].age, 180));
        }
        uint8_t front = scale8(prism_falloff(abs(behind), 17), gain);
        uint8_t tail  = scale8(prism_falloff(abs(behind - 35), 15), gain);
        if (front > peak) {
            peak = front;
        }
        if (tail > echo) {
            echo = tail;
        }
    }
    return prism_add(prism_add(base, prism_color(f, 213, 230, echo / 2)), prism_color(f, 238, 244 - peak / 2, peak));
}

rgb_t prism_ripples(const prism_frame_t *f, prism_pixel_t p) {
    // Crossing swells refract the blue-green light beneath the rings.
    uint8_t tide = sin8(2 * p.x + p.y - (f->time >> 4));
    uint8_t glint = sin8(4 * p.y - p.x + (f->time >> 5) + tide / 3);
    rgb_t   pool = prism_color(f, 151 - tide / 9, 225, 26 + tide / 12 + scale8(tide, glint) / 5);
    for (uint8_t i = 0; i < f->count; ++i) {
        const prism_hit_t *hit = &f->hits[i];
        if (hit->age >= 2400) {
            break;
        }
        int behind = hit->age / 9 - prism_distance(p.x - hit->x, p.y - hit->y);
        if (behind <= -19 || behind >= 60) {
            continue;
        }
        uint8_t crest = prism_falloff(abs(behind), 19);
        uint8_t wake  = prism_falloff(abs(behind - 38), 22) / 2;
        uint8_t gain  = prism_falloff(hit->age, 2400);
        if (i) {
            gain = scale8(gain, 205 - f->energy / 3);
        }
        uint8_t hue = 106 + sin8(hit->x * 3 + hit->y * 5) / 4;
        pool = prism_add(pool, prism_color(f, hue + wake / 6, 216, scale8(crest + wake, gain)));
    }
    return pool;
}

// Distance to the ink stroke joining two consecutive keystrokes.
static uint8_t stroke_distance(prism_pixel_t p, const prism_hit_t *a, const prism_hit_t *b) {
    int dx = b->x - a->x, dy = b->y - a->y;
    int x = p.x - a->x, y = p.y - a->y;
    int length_sq = dx * dx + dy * dy;
    int dot = x * dx + y * dy;
    if (dot <= 0) {
        return prism_distance(x, y);
    }
    if (dot >= length_sq) {
        return prism_distance(p.x - b->x, p.y - b->y);
    }
    return prism_distance(x - dx * dot / length_sq, y - dy * dot / length_sq);
}

rgb_t prism_trails(const prism_frame_t *f, prism_pixel_t p) {
    // Gold pen points leave copper filaments that cool to plum.
    uint8_t silk = sin8(p.x - (f->time >> 5) + sin8(3 * p.y + (f->time >> 4)) / 3);
    rgb_t   base = prism_color(f, 205 + silk / 8, 234, 22 + silk / 6);
    uint8_t peak = 0, hue = 0;
    for (uint8_t i = 0; i < f->count; ++i) {
        const prism_hit_t *hit = &f->hits[i];
        if (hit->age >= 1650) {
            break;
        }
        uint8_t ink = prism_falloff(prism_distance(p.x - hit->x, p.y - hit->y), 23);
        if (i) {
            const prism_hit_t *next = hit - 1;
            int gap = hit->age - next->age;
            if (gap < 500) {
                uint8_t line = prism_falloff(stroke_distance(p, hit, next), 15);
                line = scale8(line, scale8(prism_falloff(gap, 500), 176 - f->energy / 4));
                if (line > ink) {
                    ink = line;
                }
            }
        }
        uint8_t fade = prism_falloff(hit->age, 1650);
        uint8_t glow = scale8(ink, scale8(fade, fade));
        if (glow > peak) {
            peak = glow;
            hue = 34 - hit->age / 18;
        }
    }
    return prism_add(base, prism_color(f, hue, 240 - peak / 4, peak));
}
