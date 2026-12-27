// SPDX-License-Identifier: GPL-2.0-or-later
// QMK includes this list separately for the IDs, implementations and dispatch.
#ifdef RGB_MATRIX_CUSTOM_EFFECT_IMPLS
#    include "prism.h"
// Apply the same brightness curve to Keychron's 24 regional effects.
#    define RGB_MATRIX_REGION_CHANNEL_FILTER prism_lift
#    define PRISM_MODE(name, effect)                         \
        static bool name(effect_params_t *params) {         \
            return prism_render(params, effect);            \
        }
#else
#    define PRISM_MODE(name, effect) RGB_MATRIX_EFFECT(name)
#endif

// Append only: these numbers are saved by QMK and appear in the VIA definition.
PRISM_MODE(PRISM_SHOCKWAVE, prism_shockwave)
PRISM_MODE(PRISM_RIPPLES, prism_ripples)
PRISM_MODE(PRISM_HEATMAP, prism_heatmap)
PRISM_MODE(PRISM_TRAILS, prism_trails)
PRISM_MODE(PRISM_LIGHTNING, prism_lightning)
PRISM_MODE(PRISM_GRAVITY, prism_gravity)
PRISM_MODE(PRISM_FIRE, prism_fire)
PRISM_MODE(PRISM_AURORA, prism_aurora)
PRISM_MODE(PRISM_INTENSITY, prism_intensity)
PRISM_MODE(PRISM_CHARGE, prism_charge)
PRISM_MODE(PRISM_MERCURY, prism_mercury)
PRISM_MODE(PRISM_CAUSTICS, prism_caustics)
PRISM_MODE(PRISM_DICHROIC, prism_dichroic)
PRISM_MODE(PRISM_ECLIPSE, prism_eclipse)
PRISM_MODE(PRISM_FIREFLIES, prism_fireflies)
PRISM_MODE(PRISM_METEOR, prism_meteor)
PRISM_MODE(PRISM_KALEIDOSCOPE, prism_kaleidoscope)
PRISM_MODE(PRISM_LASER, prism_laser)
PRISM_MODE(PRISM_VELVET, prism_velvet)
PRISM_MODE(PRISM_EQUALIZER, prism_equalizer)
#undef PRISM_MODE
