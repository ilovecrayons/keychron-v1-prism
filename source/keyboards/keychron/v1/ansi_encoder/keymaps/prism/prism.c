// SPDX-License-Identifier: GPL-2.0-or-later
#include "prism.h"

// Volatile visual state only. No changes to Keychron's EEPROM layout or drivers.
typedef struct {
    led_point_t origin;
    uint16_t    held, released;
    bool        down;
} charge_t;

enum { FULL_CHARGE = 1275, BURST_MS = 960 };

static struct {
    prism_frame_t frame;
    uint32_t      last_frame;
    uint16_t      energy; // Q8 to avoid losing the tail of a slow decay.
    uint8_t       heat[RGB_MATRIX_LED_COUNT];
    uint8_t       cooling, fraction, brightness;
    bool          charge_caps, started;
    charge_t      charges[LED_HITS_TO_REMEMBER];
    uint8_t       charge_count;
    // Two directional light tracks. Each LED samples the same waveform at a
    // different delay, so fast turns never grow a queue or cancel older waves.
    uint8_t       track[2][256];
    uint8_t       head, sub_tick, remaining, pending;
} scene;

void prism_reset(void) {
    memset(&scene, 0, sizeof(scene));
}

void prism_sweep(bool up) {
    // Multiple detents in a single display frame share the same crest.
    scene.pending |= 1u << up;
}

// One sample every 4 animation ms. At 3 ms per coordinate unit, the far
// corner (224 + 64/2) reads 192 samples behind the source. The remaining
// slots hold the leading edge and tail, with no wrap into the visible field.
enum { SWEEP_DELAY = 192, SWEEP_LEAD = 15, SWEEP_TAIL = 42 };
STATIC_ASSERT(SWEEP_DELAY + SWEEP_LEAD + SWEEP_TAIL < 256, "Sweep exceeds delay line");

static void advance_sweeps(uint16_t step) {
    if (scene.remaining) {
        uint16_t elapsed = scene.sub_tick + step;
        scene.sub_tick = elapsed % 4;
        uint8_t advance = MIN(elapsed / 4, scene.remaining);
        scene.remaining -= advance;
        while (advance--) {
            uint8_t expired = scene.head - SWEEP_DELAY;
            scene.track[0][expired] = scene.track[1][expired] = 0;
            ++scene.head;
        }
    }
    if (!scene.pending) return;
    for (uint8_t up = 0; up < 2; ++up) {
        if (!(scene.pending & (1u << up))) continue;
        for (int t = -SWEEP_LEAD + 1; t < SWEEP_TAIL; ++t) {
            uint8_t *sample = &scene.track[up][(uint8_t)(scene.head + t)];
            uint8_t gain = prism_falloff(abs(t), t < 0 ? SWEEP_LEAD : SWEEP_TAIL);
            *sample = MAX(*sample, gain);
        }
    }
    scene.pending = 0;
    scene.remaining = SWEEP_DELAY + SWEEP_TAIL;
}

static void charge_key(led_point_t point, bool down) {
    // Preserve held keys when a new strike needs to reclaim a fading burst.
    uint8_t slot = scene.charge_count;
    for (uint8_t i = 0; i < scene.charge_count; ++i) {
        charge_t *c = &scene.charges[i];
        if (c->down && c->origin.x == point.x && c->origin.y == point.y) {
            c->down = down;
            return;
        }
        if (!c->down && (slot == scene.charge_count || c->released > scene.charges[slot].released)) slot = i;
    }
    if (!down) return;
    if (scene.charge_count < ARRAY_SIZE(scene.charges)) slot = scene.charge_count++;
    if (slot < ARRAY_SIZE(scene.charges)) scene.charges[slot] = (charge_t){.origin = point, .down = true};
}

void prism_key(const led_point_t *points, uint8_t led, bool down, bool charge) {
    if (charge) charge_key(points[led], down);
    if (!down) return;

    scene.energy = MIN(UINT16_MAX, scene.energy + (28 << 8));
    // One short pass per strike. Squared distance keeps heat local even on
    // staggered rows and around wide keys, without an all-pairs simulation.
    for (uint8_t i = 0; i < RGB_MATRIX_LED_COUNT; ++i) {
        int dx = points[i].x - points[led].x;
        int dy = points[i].y - points[led].y;
        int d2 = dx * dx + dy * dy;
        if (d2 < 26 * 26) scene.heat[i] = qadd8(scene.heat[i], i == led ? 92 : 42 - d2 / 16);
    }
}

static void update_charges(uint16_t step) {
    for (uint8_t i = 0; i < scene.charge_count;) {
        charge_t *c = &scene.charges[i];
        if (c->down) {
            c->held = MIN(FULL_CHARGE, c->held + step);
        } else {
            c->released += step;
            if (c->released >= BURST_MS) {
                *c = scene.charges[--scene.charge_count];
                continue;
            }
        }
        ++i;
    }
}

// Advance once per frame, not once per QMK LED batch. A speed change must not
// jump the background phase, and a wrapped millisecond clock must stay smooth.
void prism_begin(uint32_t now, const rgb_config_t *config, const last_hit_t *history, bool charge_caps) {
    prism_frame_t *f = &scene.frame;
    uint32_t elapsed = scene.started ? now - scene.last_frame : 0;
    scene.last_frame = now;
    scene.started    = true;
    uint16_t delta   = MIN(elapsed, 1000u);
    uint16_t rate    = 128 + config->speed + qsub8(config->speed, 128);
    uint32_t scaled  = delta * rate + scene.fraction;
    uint16_t step    = scaled >> 8;
    scene.fraction   = scaled & 255;

    scene.energy -= (uint32_t)scene.energy * delta / (1200 + delta);
    f->energy = scene.energy >> 8;
    f->time  += step;
    f->tempo += step + step * 3 * f->energy / 255;
    f->hue    = config->hsv.h;
    f->sat    = config->hsv.s;
    scene.brightness = hsv_to_rgb((hsv_t){0, 0, config->hsv.v}).r;

    f->count = 0;
    for (uint8_t i = history->count; i > 0; --i) {
        uint32_t age = ((uint32_t)history->tick[i - 1] * rate) >> 8;
        if (age >= 4096) break;
        f->hits[f->count++] = (prism_hit_t){history->x[i - 1], history->y[i - 1], age};
    }

    uint16_t cool = scene.cooling + step;
    scene.cooling = cool % 38;
    if (cool >= 38) {
        for (uint8_t i = 0; i < RGB_MATRIX_LED_COUNT; ++i) scene.heat[i] = qsub8(scene.heat[i], cool / 38);
    }
    advance_sweeps(step);
    scene.charge_caps = charge_caps;
    update_charges(step);
}

rgb_t prism_charge(const prism_frame_t *f, prism_pixel_t p) {
    // Keep the strongest crest so overlapping rings never bleach the backdrop.
    uint8_t glow = 0;
    for (uint8_t i = 0; i < scene.charge_count; ++i) {
        const charge_t *c = &scene.charges[i];
        uint8_t power = c->held / 5;
        int     d     = prism_distance(p.x - c->origin.x, p.y - c->origin.y);
        if (c->down) {
            uint8_t halo  = prism_falloff(d, 22 + power / 3);
            uint8_t pulse = sin8(5 * d + (f->time >> 2));
            uint8_t gain  = d == 0 ? 232 + scale8(power, 23) : scale8(halo, 136 + scale8(pulse, 118));
            glow = MAX(glow, gain);
        } else {
            int     radius = c->released * (70 + power) / 1024;
            uint8_t ring   = prism_falloff(abs(d - radius), 19 + power / 18);
            // Keep the crest bright through the first few rows, then fade.
            uint8_t age    = c->released * 255 / BURST_MS;
            uint8_t fade   = 255 - scale8(age, age);
            uint8_t gain   = scale8(scale8(ring, fade), 225 + scale8(power, 30));
            glow = MAX(glow, gain);
        }
    }
    // Broad cobalt and jade fields, with a narrow cyan reflection where they
    // meet. Easing gives both colors room on the board at every phase.
    uint8_t phase = f->time >> 6;
    uint8_t swell = sin8(p.x + p.y / 2 + sin8(2 * p.y + phase) / 8 - phase);
    uint8_t seam  = scale8(prism_falloff(abs(swell - 128), 78), 34);
    // Caps follows the same current and pulse timing, from purple to white.
    uint8_t base = (scene.charge_caps ? 165 : 46) + seam;
    uint8_t value = base + scale8(glow, 255 - base);
    uint8_t highlight = 255 - scale8(255 - glow, 255 - glow);
    if (scene.charge_caps) return prism_caps_color(lerp8by8(prism_caps_ramp(swell), 230, highlight), value);

    int hue = 165 - scale8(ease8InOutQuad(swell), 68);
    hue += (136 - hue) * highlight / 255;
    return prism_color(f, hue, 248 - scale8(highlight, 224), value);
}

static rgb_t sweep_light(prism_pixel_t p, bool charge, bool up) {
    int x = up ? p.x : 224 - p.x;
    uint8_t delay = 3 * (x + p.y / 2) / 4;
    uint8_t beam = scene.track[up][(uint8_t)(scene.head - delay)];
    if (!beam) return (rgb_t){0};
    uint8_t gain = scale8(beam, 255 - 3 * p.y);
    if (scene.charge_caps) return prism_caps_color(up ? 225 : 112, gain);
    uint8_t hue = charge ? (up ? 108 : 128) : (up ? 103 : 226);
    return prism_color(&scene.frame, hue, 153, gain);
}

rgb_t prism_pixel(prism_effect_t effect, led_point_t point, uint8_t led, prism_layer_t layer) {
    const prism_frame_t *f = &scene.frame;
    prism_pixel_t p = {point.x, point.y, scene.heat[led]};
    rgb_t light = {0};
    if (layer == PRISM_FN_LIT) {
        uint8_t shine = sin8(p.x - (f->time >> 3));
        uint8_t value = 125 + shine / 3;
        light = scene.charge_caps ? prism_caps_color(prism_caps_ramp(shine), value) : prism_color(f, p.y == 0 ? 132 : 32, 179, value);
    } else if (layer == PRISM_BASE) {
        light = effect(f, p);
    }
    // Add sweeps after the Fn mask, so volume keys can light the entire path.
    if (scene.remaining) {
        light = prism_add(light, sweep_light(p, effect == prism_charge, true));
        light = prism_add(light, sweep_light(p, effect == prism_charge, false));
    }
    // Prism composes at full scale, then applies the user's brightness once.
    return (rgb_t){scale8(prism_lift(light.r, 255), scene.brightness),
                   scale8(prism_lift(light.g, 255), scene.brightness),
                   scale8(prism_lift(light.b, 255), scene.brightness)};
}
