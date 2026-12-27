// SPDX-License-Identifier: GPL-2.0-or-later
#include "prism.h"
#include "rgb_matrix.h"
#include "rgb_matrix_kb_config.h"
#include "keychron_rgb_type.h"

// Each score has two different moving textures and a path for the leading edge.
// The centered Caps pattern stays bright even between highlights. Mod textures
// are drawn relative to the pressed switch, not the center of the keyboard.
enum texture {
    HALO, FOLD, BRAID, SHARDS, VEIL, COMBS, SOLAR, PLUME,
    TIDE, SPIRES, SCALES, TUNNEL, RIBBON, LATTICE, ORBIT, SPARKS, CASCADE
};

enum path { CIRCLE, DIAMOND, BOX, CROSS, FAN, RIPPLE, WINGS, STEPS, STREAM, LENS, PRISM };

typedef struct {
    uint8_t caps, mod, mod_hue, path, pace;
} score_t;

// Indexed by the stable VIA effect number. Fixed signal palettes deliberately
// stay legible even if the user desaturates the background or rotates its hue.
static const score_t scores[] = {
    [RGB_MATRIX_SOLID_COLOR]             = {FOLD,    TUNNEL,  124, CIRCLE,  8},
    [RGB_MATRIX_BREATHING]               = {SOLAR,   BRAID,   151, FAN,     9},
    [RGB_MATRIX_BAND_SPIRAL_VAL]         = {ORBIT,   LATTICE,  99, LENS,    7},
    [RGB_MATRIX_CYCLE_ALL]               = {LATTICE, PLUME,   145, STEPS,   8},
    [RGB_MATRIX_CYCLE_LEFT_RIGHT]        = {COMBS,   TIDE,    119, STREAM,  8},
    [RGB_MATRIX_CYCLE_UP_DOWN]           = {TIDE,    SPIRES,  150, WINGS,   9},
    [RGB_MATRIX_RAINBOW_MOVING_CHEVRON]  = {SHARDS,  FOLD,    156, DIAMOND, 7},
    [RGB_MATRIX_CYCLE_OUT_IN]            = {TUNNEL,  HALO,    104, BOX,     9},
    [RGB_MATRIX_CYCLE_OUT_IN_DUAL]       = {BRAID,   ORBIT,   146, CROSS,   8},
    [RGB_MATRIX_CYCLE_PINWHEEL]          = {SPIRES,  SOLAR,    98, PRISM,   7},
    [RGB_MATRIX_CYCLE_SPIRAL]            = {RIBBON,  SCALES,  132, RIPPLE,  9},
    [RGB_MATRIX_DUAL_BEACON]             = {PLUME,   SHARDS,  161, BOX,     7},
    [RGB_MATRIX_RAINBOW_BEACON]          = {SCALES,  RIBBON,  114, LENS,    9},
    [RGB_MATRIX_JELLYBEAN_RAINDROPS]     = {SPARKS,  VEIL,    144, STEPS,  10},
    [RGB_MATRIX_PIXEL_RAIN]              = {VEIL,    COMBS,   160, STREAM,  9},
    [RGB_MATRIX_TYPING_HEATMAP]          = {SHARDS,  PLUME,    95, WINGS,   7},
    [RGB_MATRIX_DIGITAL_RAIN]            = {COMBS,   SPARKS,  183, DIAMOND, 9},
    [RGB_MATRIX_SOLID_REACTIVE_SIMPLE]   = {HALO,    RIBBON,  123, CIRCLE, 10},
    [RGB_MATRIX_SOLID_REACTIVE_MULTIWIDE]= {ORBIT,   TIDE,    114, FAN,     7},
    [RGB_MATRIX_SOLID_REACTIVE_MULTINEXUS] = {LATTICE, SPIRES, 163, CROSS,   9},
    [RGB_MATRIX_SPLASH]                  = {TIDE,    TUNNEL,  110, RIPPLE,  7},
    [RGB_MATRIX_SOLID_SPLASH]            = {BRAID,   SOLAR,   177, PRISM,   9},
    [RGB_MATRIX_CUSTOM_PER_KEY_RGB]      = {SCALES,  LATTICE, 132, STEPS,   7},
    [RGB_MATRIX_CUSTOM_MIXED_RGB]        = {RIBBON,  SPARKS,  152, FAN,    10},
    [RGB_MATRIX_CUSTOM_PRISM_SHOCKWAVE]  = {HALO,    SHARDS,   95, CIRCLE,  6},
    [RGB_MATRIX_CUSTOM_PRISM_RIPPLES]    = {TIDE,    ORBIT,   204, RIPPLE, 10},
    [RGB_MATRIX_CUSTOM_PRISM_HEATMAP]    = {FOLD,    SPARKS,  108, LENS,    8},
    [RGB_MATRIX_CUSTOM_PRISM_TRAILS]     = {BRAID,   COMBS,   130, STREAM,  6},
    [RGB_MATRIX_CUSTOM_PRISM_LIGHTNING]  = {SPIRES,  FOLD,     93, CROSS,   6},
    [RGB_MATRIX_CUSTOM_PRISM_GRAVITY]    = {PLUME,   SCALES,  105, WINGS,   8},
    [RGB_MATRIX_CUSTOM_PRISM_FIRE]       = {SOLAR,   VEIL,    215, FAN,     8},
    [RGB_MATRIX_CUSTOM_PRISM_AURORA]     = {VEIL,    BRAID,    63, RIPPLE,  8},
    [RGB_MATRIX_CUSTOM_PRISM_INTENSITY]  = {LATTICE, HALO,     95, BOX,     6},
    // Charge shifts its own ambient palette, preserving the live pulse field.
    [RGB_MATRIX_CUSTOM_PRISM_CHARGE]     = {.mod = ORBIT, .mod_hue = 151, .path = CIRCLE, .pace = 9},
    [RGB_MATRIX_CUSTOM_PRISM_MERCURY]    = {RIBBON,  SOLAR,    88, LENS,   10},
    [RGB_MATRIX_CUSTOM_PRISM_CAUSTICS]   = {SCALES,  TUNNEL,   64, STREAM, 10},
    [RGB_MATRIX_CUSTOM_PRISM_DICHROIC]   = {SHARDS,  COMBS,    81, PRISM,  10},
    [RGB_MATRIX_CUSTOM_PRISM_ECLIPSE]    = {ORBIT,   HALO,    205, CIRCLE,  7},
    [RGB_MATRIX_CUSTOM_PRISM_FIREFLIES]  = {SPARKS,  PLUME,   175, WINGS,  10},
    [RGB_MATRIX_CUSTOM_PRISM_METEOR]     = {COMBS,   RIBBON,  105, DIAMOND, 6},
    [RGB_MATRIX_CUSTOM_PRISM_KALEIDOSCOPE] = {TUNNEL, SHARDS, 222, PRISM,   8},
    [RGB_MATRIX_CUSTOM_PRISM_LASER]      = {FOLD,    LATTICE, 153, CROSS,   7},
    [RGB_MATRIX_CUSTOM_PRISM_VELVET]     = {VEIL,    TIDE,    178, BOX,     8},
    [RGB_MATRIX_CUSTOM_PRISM_EQUALIZER]  = {SPIRES,  CASCADE, 157, STEPS,   9},
};
STATIC_ASSERT(ARRAY_SIZE(scores) == RGB_MATRIX_EFFECT_MAX, "Give each new mode a signal score");

// Return a light field, not a blink: every contour has dark and bright regions
// simultaneously, and the palette travels with the highlights.
static uint8_t texture(uint8_t kind, int x, int y, uint8_t t) {
    int u = abs(x), v = abs(y);
    switch (kind) {
        case HALO:    return sin8(4 * prism_distance(u, v) - t);
        case FOLD:    return sin8(3 * u - 4 * v + t);
        case BRAID:   return (sin8(x * 3 + y * 4 - t) + sin8(x * 3 - y * 4 - t)) / 2;
        case SHARDS:  return triwave8(3 * u + 5 * v - t);
        case VEIL:    return sin8(x * 3 + sin8(y * 3 + t) / 2 - t);
        case COMBS:   return triwave8(x * 5 + y * 2 + t);
        case SOLAR:   return sin8(2 * x + sin8(prism_distance(u, v) * 5 - t) / 2 + t);
        case PLUME:   return sin8(y * 5 + sin8(x * 3 - t) / 3 + t);
        case TIDE:    return sin8(5 * v - t + sin8(x * 2 + t) / 3);
        case SPIRES:  return sin8(4 * v + sin8((u / 15) * 79 + t) / 2 - t);
        case SCALES:  return abs(sin8(x * 4 + t) - sin8(y * 6 - t));
        case TUNNEL:  return triwave8(4 * MAX(u, v * 2) - t);
        case RIBBON:  return sin8(5 * y + sin8(2 * x + t) / 2 + t);
        case LATTICE: return MAX(triwave8(x * 4 - t), triwave8(y * 5 + t));
        case ORBIT:   return sin8(3 * prism_distance(u, v) - t + (x * (sin8(t) - 128) + y * (cos8(t) - 128)) / 128);
        case CASCADE: return triwave8(5 * v + (u / 15) * 47 - t);
        default:      return sin8(x * 29 + y * 17 + t);
    }
}

// Wavefront travel cost in keyboard units. Delays are zero at the source,
// increase away from it, and keep the first frame local even at the edges.
static uint16_t travel(uint8_t path, int x, int y) {
    int u = abs(x), v = abs(y);
    switch (path) {
        case CIRCLE:  return prism_distance(u, v);
        case DIAMOND: return u + v;
        case BOX:     return MAX(u, 2 * v);
        case CROSS:   return MAX(u, v) + 2 * MIN(u, v);
        case FAN:     return u + v * (224 - u) / 112;
        case RIPPLE:  return prism_distance(u, v) + v * sin8(x * 4) / 384;
        case WINGS:   return MAX(u, v) + abs(u / 2 - v);
        case STEPS:   return (u / 16) * 16 + (v / 12) * 12 + (u + v) / 4;
        case STREAM:  return u + v * v / 40;
        case LENS:    return prism_distance(u, v) + u * v / 160;
        default:      return (u + v + abs(u - 2 * v)) / 2;
    }
}

// These stock effects leave pixels from previous frames in the PWM buffer.
// Re-seed only those regions when a signal ends, never the saved user mode.
extern bool JELLYBEAN_RAINDROPS(effect_params_t *params);
extern uint8_t rgb_regions[RGB_MATRIX_LED_COUNT];
extern uint8_t layer_effect_index[EFFECT_LAYERS];
extern effect_config_t effect_list[EFFECT_LAYERS][EFFECTS_PER_LAYER];

static void restore_sparse(uint8_t mode) {
    for (uint8_t region = 0; region < (mode == RGB_MATRIX_CUSTOM_MIXED_RGB ? EFFECT_LAYERS : 1); ++region) {
        uint8_t effect = mode == RGB_MATRIX_CUSTOM_MIXED_RGB ? effect_list[region][layer_effect_index[region]].effect : mode;
        if (effect == RGB_MATRIX_JELLYBEAN_RAINDROPS) {
            effect_params_t params = {.flags = rgb_matrix_get_flags(), .init = true, .region = region};
            while (JELLYBEAN_RAINDROPS(&params)) ++params.iter;
        } else if (effect == RGB_MATRIX_PIXEL_RAIN) {
            for (uint8_t i = 0; i < RGB_MATRIX_LED_COUNT; ++i) {
                if (rgb_regions[i] == region) rgb_matrix_set_color(i, 0, 0, 0);
            }
        } else if (effect == RGB_MATRIX_TYPING_HEATMAP || effect == RGB_MATRIX_DIGITAL_RAIN) {
            // The knob light is the only LED outside the switch matrix.
            rgb_matrix_region_set_color(region, 14, 0, 0, 0);
        }
    }
}

void prism_signals(bool caps, uint8_t origin, uint32_t elapsed) {
    static bool painted;
    uint8_t mode = rgb_matrix_get_mode();
    bool mod = origin < RGB_MATRIX_LED_COUNT;
    if (!mode || mode >= RGB_MATRIX_EFFECT_MAX || !rgb_matrix_is_enabled() || rgb_matrix_get_suspend_state()) return;
    bool paint_caps = caps && mode != RGB_MATRIX_CUSTOM_PRISM_CHARGE;
    if (!paint_caps && !mod) {
        if (painted) restore_sparse(mode);
        painted = false;
        return;
    }

    painted = true;
    const score_t *s = &scores[mode];
    const led_point_t source = mod ? g_led_config.point[origin] : (led_point_t){112, 32};
    uint8_t ceiling = hsv_to_rgb((hsv_t){0, 0, rgb_matrix_get_val()}).r;
    uint8_t phase = g_rgb_timer * (uint32_t)(128 + rgb_matrix_get_speed()) >> 11;
    uint16_t progress = MIN(elapsed, 1024u) * 4 / s->pace;
    for (uint8_t i = 0; i < RGB_MATRIX_LED_COUNT; ++i) {
        led_point_t p = g_led_config.point[i];
        int x = p.x - source.x, y = p.y - source.y;
        int behind = mod ? progress - travel(s->path, x, y) : -1;
        // Retain a full Caps rail above the Mod field when both are active.
        bool held = behind >= 0 && !(caps && p.y == 0 && i != origin);
        if (!held && !paint_caps) continue;
        rgb_t color;
        if (held) {
            uint8_t rim = prism_falloff(behind, 34);
            uint8_t light = texture(s->mod, x, y, -phase);
            uint8_t hue = s->mod_hue + light / 7;
            uint8_t sat = i == origin ? 45 : 236 - scale8(rim, 172);
            uint8_t val = i == origin ? 255 : qadd8(87 + scale8(light, 148), scale8(rim, 165));
            color = hsv_to_rgb_nocie((hsv_t){hue, sat, scale8(val, ceiling)});
        } else {
            // Stagger repeated textures across modes without changing the hue.
            uint8_t light = texture(s->caps, p.x - 112, p.y - 32, phase + mode * 37);
            color = prism_caps_color(prism_caps_ramp(light), scale8(175 + scale8(light, 80), ceiling));
        }
        rgb_matrix_set_color(i, color.r, color.g, color.b);
    }
}
