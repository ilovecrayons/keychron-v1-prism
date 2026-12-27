// SPDX-License-Identifier: GPL-2.0-or-later
// Inherit the vendor's four layers and encoder bindings, including VIA remaps.
#include "../keychron/keymap.c"
#include "prism.h"
#include "keycode_config.h"

STATIC_ASSERT(RGB_MATRIX_CUSTOM_PRISM_SHOCKWAVE == 25 && RGB_MATRIX_CUSTOM_PRISM_CHARGE == 34, "Check the V1 VIA effect IDs");
STATIC_ASSERT(RGB_MATRIX_CUSTOM_PRISM_MERCURY == 35 && RGB_MATRIX_CUSTOM_PRISM_EQUALIZER == 44, "Check the new VIA effect IDs");
STATIC_ASSERT(RGB_MATRIX_EFFECT_MAX <= 64, "QMK stores the mode in six bits");
STATIC_ASSERT(RGB_MATRIX_LED_COUNT == 82 && MATRIX_ROWS == 6 && MATRIX_COLS == 16, "Expected the V1 ANSI knob layout");

static uint8_t scene;
static uint8_t fn_layer;
static bool    assigned[RGB_MATRIX_LED_COUNT];

static void select_scene(uint8_t mode) {
    if (scene != mode) {
        prism_reset();
        scene    = mode;
        fn_layer = 0;
    }
}

// Store only positions bound to GUI. A source-layer or VIA mapping change
// during a chord must not prevent its physical release from clearing the light.
static matrix_row_t gui_held[MATRIX_ROWS];
static uint8_t      origin = NO_LED;
static uint32_t     pressed_at;

void suspend_power_down_user(void) {
    select_scene(0);
    memset(gui_held, 0, sizeof(gui_held));
    origin = NO_LED;
}

static bool gui_key(uint16_t code, const keyrecord_t *record) {
    // Keychron's Mac aliases register Command directly, before QMK's normal
    // processing. Do not light up for a macro that happens to send Win+E.
    if (code == KC_LCMMD || code == KC_RCMMD) return true;
#ifndef NO_ACTION_TAPPING
    if (IS_QK_MOD_TAP(code)) return !record->tap.count && (mod_config(QK_MOD_TAP_GET_MODS(code)) & MOD_LGUI);
#endif
    uint16_t mapped = keycode_config(code);
    return mapped == KC_LGUI || mapped == KC_RGUI;
}

static void gui_event(uint8_t led, uint16_t code, const keyrecord_t *record) {
    keypos_t key = record->event.key;
    matrix_row_t bit = (matrix_row_t)1 << key.col;
    if (record->event.pressed) {
        if (!gui_key(code, record)) return;
        gui_held[key.row] |= bit;
        origin = led;
        pressed_at = timer_read32();
    } else if (gui_held[key.row] & bit) {
        gui_held[key.row] &= ~bit;
        if (led != origin) return;
        origin = NO_LED;
        for (uint8_t row = 0; row < MATRIX_ROWS; ++row) {
            if (gui_held[row]) {
                origin = g_led_config.matrix_co[row][biton16(gui_held[row])];
                break;
            }
        }
    }
}

bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    uint8_t mode = rgb_matrix_get_mode();
    bool custom = rgb_matrix_is_enabled() && mode >= RGB_MATRIX_CUSTOM_PRISM_SHOCKWAVE && mode < RGB_MATRIX_EFFECT_MAX;
    select_scene(custom ? mode : 0);
    keyevent_t event = record->event;
    // Encoder events use synthetic row numbers, never index the matrix with them.
    if (IS_ENCODEREVENT(event) && event.pressed && custom) {
        // Follow the mapped volume direction, including reversed VIA knobs.
        bool volume = keycode == KC_VOLU || keycode == KC_VOLD;
        prism_sweep(volume ? keycode == KC_VOLU : event.type == ENCODER_CW_EVENT);
    } else if (IS_KEYEVENT(event) && event.key.row < MATRIX_ROWS && event.key.col < MATRIX_COLS) {
        uint8_t led = g_led_config.matrix_co[event.key.row][event.key.col];
        if (led < RGB_MATRIX_LED_COUNT) {
            gui_event(led, keycode, record);
            if (custom) {
                if (event.pressed && (keycode == KC_VOLU || keycode == KC_VOLD)) prism_sweep(keycode == KC_VOLU);
                prism_key(g_led_config.point, led, event.pressed, mode == RGB_MATRIX_CUSTOM_PRISM_CHARGE);
            }
        }
    }
    return true; // Observe only. Keychron, VIA and QMK still handle the event.
}

bool rgb_matrix_indicators_user(void) {
    // Sample once per complete frame. Follow the host (including Caps toggled
    // by another keyboard), not an assumed toggle on a local Caps press.
    prism_signals(host_keyboard_led_state().caps_lock, origin, timer_elapsed32(pressed_at));
    return true; // Preserve Keychron's own lock LED, factory and reset indicators.
}

// Read the live VIA mapping on layer entry, not EEPROM on every LED update.
static void update_fn_mask(void) {
    uint8_t layer = get_highest_layer(layer_state | default_layer_state);
    if (layer != MAC_FN && layer != WIN_FN) layer = 0;
    if (layer == fn_layer) return;
    fn_layer = layer;
    if (!layer) return;

    for (uint8_t row = 0; row < MATRIX_ROWS; ++row) {
        for (uint8_t col = 0; col < MATRIX_COLS; ++col) {
            uint8_t led = g_led_config.matrix_co[row][col];
            if (led >= RGB_MATRIX_LED_COUNT) continue;
            uint16_t code = keymap_key_to_keycode(layer, MAKE_KEYPOS(row, col));
            assigned[led] = code != KC_TRNS && code != KC_NO;
        }
    }
}

bool prism_render(effect_params_t *params, prism_effect_t effect) {
    RGB_MATRIX_USE_LIMITS(led_min, led_max);
    if (params->iter == 0) {
        select_scene(rgb_matrix_get_mode());
        update_fn_mask();
        bool charge_caps = effect == prism_charge && host_keyboard_led_state().caps_lock;
        prism_begin(g_rgb_timer, &rgb_matrix_config, &g_last_hit_tracker, charge_caps);
    }
    for (uint8_t i = led_min; i < led_max; ++i) {
        RGB_MATRIX_TEST_LED_FLAGS();
        prism_layer_t layer = !fn_layer ? PRISM_BASE : (assigned[i] ? PRISM_FN_LIT : PRISM_FN_DARK);
        rgb_t rgb = prism_pixel(effect, g_led_config.point[i], i, layer);
        rgb_matrix_set_color(i, rgb.r, rgb.g, rgb.b);
    }
    return rgb_matrix_check_finished_leds(led_max);
}
