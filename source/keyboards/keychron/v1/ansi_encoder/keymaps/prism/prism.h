// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <stdlib.h>
#include "rgb_matrix_types.h"
#include "lib/lib8tion/lib8tion.h"

// Coordinates are QMK units (0..224, 0..64), about 15 units per key.
typedef struct {
    uint8_t x, y, heat;
} prism_pixel_t;

typedef struct {
    uint8_t  x, y;
    uint16_t age; // Speed-adjusted milliseconds, less than 4096.
} prism_hit_t;

typedef struct {
    uint32_t    time;   // Speed-adjusted animation clock, milliseconds.
    uint32_t    tempo;  // Same clock accelerated up to 4x by typing.
    uint8_t     hue, sat;
    uint8_t     energy; // Typing intensity, 0..255.
    uint8_t     count;
    prism_hit_t hits[LED_HITS_TO_REMEMBER]; // Newest first.
} prism_frame_t;

typedef rgb_t (*prism_effect_t)(const prism_frame_t *f, prism_pixel_t p);

// Hue rotates the palette, saturation can pull it all the way to grayscale.
// The renderer applies master brightness once, after compositing.
static inline rgb_t prism_color(const prism_frame_t *f, uint8_t hue, uint8_t sat, uint8_t value) {
    return hsv_to_rgb_nocie((hsv_t){f->hue + hue, (sat * f->sat + 127) / 255, value});
}

// Lift midtones by at most 11 PWM steps. Black, off and full scale stay put.
static inline uint8_t prism_lift(uint8_t channel, uint8_t ceiling) {
    return channel + (channel * qsub8(ceiling, channel) + 768) / 1536;
}

// Fixed violet hue. Fade only the saturation, independently of VIA's palette.
static inline rgb_t prism_caps_color(uint8_t white, uint8_t value) {
    return hsv_to_rgb_nocie((hsv_t){195, 255 - white, value});
}

static inline rgb_t prism_add(rgb_t a, rgb_t b) {
    return (rgb_t){qadd8(a.r, b.r), qadd8(a.g, b.g), qadd8(a.b, b.b)};
}

static inline uint8_t prism_distance(int dx, int dy) {
    return sqrt16(dx * dx + dy * dy);
}

// A linear falloff from full at the center to dark at the radius.
static inline uint8_t prism_falloff(int distance, int radius) {
    return distance >= radius ? 0 : 255 - distance * 255 / radius;
}

// Put white on the moving shoulder, not the broad peaks or the midpoint
// where opposing waves cancel. Most LEDs stay saturated violet.
static inline uint8_t prism_caps_ramp(uint8_t field) {
    uint8_t reflection = prism_falloff(abs(field - 168), 40);
    return lerp8by8(scale8(field, 42), 255, reflection);
}

rgb_t prism_shockwave(const prism_frame_t *f, prism_pixel_t p);
rgb_t prism_ripples(const prism_frame_t *f, prism_pixel_t p);
rgb_t prism_heatmap(const prism_frame_t *f, prism_pixel_t p);
rgb_t prism_trails(const prism_frame_t *f, prism_pixel_t p);
rgb_t prism_lightning(const prism_frame_t *f, prism_pixel_t p);
rgb_t prism_gravity(const prism_frame_t *f, prism_pixel_t p);
rgb_t prism_fire(const prism_frame_t *f, prism_pixel_t p);
rgb_t prism_aurora(const prism_frame_t *f, prism_pixel_t p);
rgb_t prism_intensity(const prism_frame_t *f, prism_pixel_t p);
rgb_t prism_charge(const prism_frame_t *f, prism_pixel_t p);
rgb_t prism_mercury(const prism_frame_t *f, prism_pixel_t p);
rgb_t prism_caustics(const prism_frame_t *f, prism_pixel_t p);
rgb_t prism_dichroic(const prism_frame_t *f, prism_pixel_t p);
rgb_t prism_eclipse(const prism_frame_t *f, prism_pixel_t p);
rgb_t prism_fireflies(const prism_frame_t *f, prism_pixel_t p);
rgb_t prism_meteor(const prism_frame_t *f, prism_pixel_t p);
rgb_t prism_kaleidoscope(const prism_frame_t *f, prism_pixel_t p);
rgb_t prism_laser(const prism_frame_t *f, prism_pixel_t p);
rgb_t prism_velvet(const prism_frame_t *f, prism_pixel_t p);
rgb_t prism_equalizer(const prism_frame_t *f, prism_pixel_t p);

void  prism_reset(void);
void  prism_key(const led_point_t *points, uint8_t led, bool down, bool charge);
void  prism_sweep(bool up);
void  prism_signals(bool caps, uint8_t origin, uint32_t elapsed);
typedef enum { PRISM_BASE, PRISM_FN_LIT, PRISM_FN_DARK } prism_layer_t;
void  prism_begin(uint32_t now, const rgb_config_t *config, const last_hit_t *history, bool charge_caps);
rgb_t prism_pixel(prism_effect_t effect, led_point_t point, uint8_t led, prism_layer_t layer);
bool  prism_render(effect_params_t *params, prism_effect_t effect);
