#ifndef SG_INPUT_H
#define SG_INPUT_H

/* Keyboard, mouse and gamepad to sg_action routing, shared by the terminal
 * and GPU front ends. Keys use kitty keyboard codes (the GPU window
 * translates its keysyms). A key can drive a held player control and a
 * pulsed menu action at once; the app decides which one matters. On
 * terminals that never report releases, held controls time out and button
 * presses become short pulses. */

#include "sg_app.h"
#include "kitty_input_posix.h"

#include <stdbool.h>
#include <stdint.h>

typedef enum sg_key_phase { SG_KEY_PRESS = 1, SG_KEY_REPEAT, SG_KEY_RELEASE } sg_key_phase;

#define SG_INPUT_TRACKED 24u
#define SG_KEY_ACTIONS 3u

/* What one key does right now. */
typedef struct sg_key_map {
    uint8_t hold[SG_KEY_ACTIONS];    /* held player actions, SG_ACT_COUNT = none */
    uint8_t pulse;                   /* menu/system action, SG_ACT_COUNT = none */
    bool repeat_pulse;               /* pulse again on auto-repeat (navigation) */
} sg_key_map;

typedef struct sg_input_router {
    bool legacy;                               /* no release events */
    uint32_t key_down[SG_INPUT_TRACKED];       /* key + 1, by slot */
    sg_key_map key_map[SG_INPUT_TRACKED];
    double legacy_timer[SG_ACT_COUNT];         /* auto-release countdowns */
    int holders[SG_ACT_COUNT];                 /* sources holding each action */
    kittyin_gamepads pads;
    bool pads_ready;
    bool pad_button[2][16];
    int16_t pad_axis[2][8];
} sg_input_router;

void sg_input_router_init(sg_input_router *r, bool legacy, bool gamepads);
void sg_input_router_close(sg_input_router *r);
void sg_input_key(sg_input_router *r, sg_app *app, uint32_t key, uint32_t text, sg_key_phase phase);
/* button: 1 left, 2 middle, 3 right. */
void sg_input_mouse(sg_input_router *r, sg_app *app, unsigned button, bool down);
void sg_input_release_all(sg_input_router *r, sg_app *app);
/* Advances legacy timers and polls gamepads; call every tick. */
void sg_input_step(sg_input_router *r, sg_app *app, double seconds, int64_t now_ms);
/* Gamepad events (also used by tests). */
void sg_input_pad_button(sg_input_router *r, sg_app *app, unsigned pad, unsigned control, bool down);
void sg_input_pad_axis(sg_input_router *r, sg_app *app, unsigned pad, unsigned axis, int16_t value);
/* What a key does in the app's current state. */
sg_key_map sg_input_map_key(const sg_app *app, uint32_t key);

#endif
