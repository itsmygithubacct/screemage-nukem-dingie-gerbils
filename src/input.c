#include "sg_input.h"

#include <string.h>

#define LEGACY_HOLD_FIRST 0.60   /* until the terminal's auto-repeat kicks in */
#define LEGACY_HOLD_REPEAT 0.14
#define LEGACY_BUTTON_PULSE 0.10
#define NONE ((uint8_t)SG_ACT_COUNT)

static sg_key_map empty_map(void)
{
    sg_key_map m;
    unsigned i;
    for (i = 0; i < SG_KEY_ACTIONS; ++i) m.hold[i] = NONE;
    m.pulse = NONE;
    m.repeat_pulse = false;
    return m;
}

static void add_hold(sg_key_map *m, sg_action a)
{
    unsigned i;
    for (i = 0; i < SG_KEY_ACTIONS; ++i)
        if (m->hold[i] == NONE) {
            m->hold[i] = (uint8_t)a;
            return;
        }
}

static sg_key_map player(unsigned p, unsigned control, sg_action pulse, bool nav)
{
    sg_key_map m = empty_map();
    add_hold(&m, (sg_action)(p * SG_PLAYER_ACTIONS + control));
    m.pulse = (uint8_t)pulse;
    m.repeat_pulse = nav;
    return m;
}

enum { C_LEFT = 0, C_RIGHT, C_UP, C_DOWN, C_ATTACK, C_JUMP, C_SPECIAL };

sg_key_map sg_input_map_key(const sg_app *app, uint32_t key)
{
    bool split = sg_app_split_keys(app);
    sg_key_map m = empty_map();
    if (key >= 'A' && key <= 'Z') key = key - 'A' + 'a';
    switch (key) {
    /* system */
    case KITTYKB_KEY_ENTER:
    case KITTYKB_KEY_KP_ENTER: m.pulse = SG_ACT_CONFIRM; return m;
    case KITTYKB_KEY_ESCAPE:
    case KITTYKB_KEY_BACKSPACE: m.pulse = SG_ACT_BACK; return m;
    case 'p': m.pulse = SG_ACT_PAUSE; return m;
    case KITTYKB_KEY_F1:
    case '?': m.pulse = SG_ACT_HELP; return m;
    case 'q': m.pulse = SG_ACT_QUIT; return m;
    case '2': m.pulse = SG_ACT_JOIN; return m;
    /* arrows: player 2 when sharing the keyboard, otherwise player 1 */
    case KITTYKB_KEY_LEFT: return player(split ? 1u : 0u, C_LEFT, SG_ACT_LEFT, true);
    case KITTYKB_KEY_RIGHT: return player(split ? 1u : 0u, C_RIGHT, SG_ACT_RIGHT, true);
    case KITTYKB_KEY_UP: return player(split ? 1u : 0u, C_UP, SG_ACT_UP, true);
    case KITTYKB_KEY_DOWN: return player(split ? 1u : 0u, C_DOWN, SG_ACT_DOWN, true);
    /* WASD always player 1 */
    case 'a': return player(0, C_LEFT, SG_ACT_LEFT, true);
    case 'd': return player(0, C_RIGHT, SG_ACT_RIGHT, true);
    case 'w': return player(0, C_UP, SG_ACT_UP, true);
    case 's': return player(0, C_DOWN, SG_ACT_DOWN, true);
    /* player 1 buttons */
    case 'f': return player(0, C_ATTACK, SG_ACT_CONFIRM, false);
    case 'g': return player(0, C_JUMP, SG_ACT_COUNT, false);
    case 'h': return player(0, C_SPECIAL, SG_ACT_COUNT, false);
    case 'c': return split ? player(0, C_ATTACK, SG_ACT_COUNT, false) : player(0, C_SPECIAL, SG_ACT_COUNT, false);
    case 'v': return split ? player(0, C_JUMP, SG_ACT_COUNT, false) : m;
    case 'b': return split ? player(0, C_SPECIAL, SG_ACT_COUNT, false) : m;
    case 'z': return player(0, C_ATTACK, SG_ACT_CONFIRM, false);
    case 'x': return player(0, C_JUMP, SG_ACT_BACK, false);
    case ' ': return player(0, C_JUMP, SG_ACT_CONFIRM, false);
    /* J K L: player 2 when sharing, otherwise player 1 */
    case 'j': return player(split ? 1u : 0u, C_ATTACK, SG_ACT_CONFIRM, false);
    case 'k': return player(split ? 1u : 0u, C_JUMP, SG_ACT_COUNT, false);
    case 'l': return player(split ? 1u : 0u, C_SPECIAL, SG_ACT_COUNT, false);
    case ',': return split ? player(1, C_ATTACK, SG_ACT_COUNT, false) : m;
    case '.': return split ? player(1, C_JUMP, SG_ACT_COUNT, false) : m;
    case '/': return split ? player(1, C_SPECIAL, SG_ACT_COUNT, false) : m;
    case KITTYKB_KEY_KP_1: return player(split ? 1u : 0u, C_ATTACK, SG_ACT_COUNT, false);
    case KITTYKB_KEY_KP_2: return player(split ? 1u : 0u, C_JUMP, SG_ACT_COUNT, false);
    case KITTYKB_KEY_KP_3: return player(split ? 1u : 0u, C_SPECIAL, SG_ACT_COUNT, false);
    default: return m;
    }
}

static bool is_direction(sg_action a)
{
    unsigned c = (unsigned)a % SG_PLAYER_ACTIONS;
    return a < SG_ACT_UP && c <= C_DOWN;
}

static void hold(sg_input_router *r, sg_app *app, unsigned a, bool down)
{
    if (a >= SG_ACT_COUNT) return;
    if (down) {
        if (r->holders[a]++ == 0) sg_app_action(app, (sg_action)a, true);
    } else if (r->holders[a] > 0) {
        if (--r->holders[a] == 0) sg_app_action(app, (sg_action)a, false);
    }
}

static void pulse(sg_app *app, unsigned a)
{
    if (a >= SG_ACT_COUNT) return;
    sg_app_action(app, (sg_action)a, true);
    sg_app_action(app, (sg_action)a, false);
}

void sg_input_router_init(sg_input_router *r, bool legacy, bool gamepads)
{
    memset(r, 0, sizeof(*r));
    r->legacy = legacy;
    if (gamepads) {
        kittyin_gamepads_init(&r->pads);
        r->pads_ready = true;
    }
}

void sg_input_router_close(sg_input_router *r)
{
    if (r->pads_ready) kittyin_gamepads_close(&r->pads);
    r->pads_ready = false;
}

void sg_input_release_all(sg_input_router *r, sg_app *app)
{
    unsigned a;
    for (a = 0; a < SG_ACT_COUNT; ++a) {
        if (r->holders[a] > 0) sg_app_action(app, (sg_action)a, false);
        r->holders[a] = 0;
        r->legacy_timer[a] = 0.0;
    }
    memset(r->key_down, 0, sizeof(r->key_down));
    memset(r->pad_button, 0, sizeof(r->pad_button));
    memset(r->pad_axis, 0, sizeof(r->pad_axis));
}

static void release_slot(sg_input_router *r, sg_app *app, unsigned slot)
{
    unsigned i;
    for (i = 0; i < SG_KEY_ACTIONS; ++i) {
        unsigned a = r->key_map[slot].hold[i];
        if (a < SG_ACT_COUNT) {
            r->legacy_timer[a] = 0.0;
            hold(r, app, a, false);
        }
    }
    r->key_down[slot] = 0;
}

void sg_input_key(sg_input_router *r, sg_app *app, uint32_t key, uint32_t text, sg_key_phase phase)
{
    sg_key_map m;
    unsigned i, slot = SG_INPUT_TRACKED;
    /* Initials take typed letters directly. */
    if (app->screen == SG_SCREEN_INITIALS && app->overlay == SG_OVERLAY_NONE && phase == SG_KEY_PRESS && text &&
        ((text >= 'a' && text <= 'z') || (text >= 'A' && text <= 'Z') || (text >= '0' && text <= '9')) &&
        text != '2') {
        sg_app_text(app, text);
        return;
    }
    /* A key already down keeps the actions it started with. */
    for (i = 0; i < SG_INPUT_TRACKED; ++i)
        if (r->key_down[i] == key + 1u) slot = i;
    if (slot < SG_INPUT_TRACKED) {
        m = r->key_map[slot];
        if (phase == SG_KEY_RELEASE) {
            release_slot(r, app, slot);
            return;
        }
        if (r->legacy) {
            bool direction = m.hold[0] < SG_ACT_COUNT && is_direction((sg_action)m.hold[0]);
            if (!direction && phase == SG_KEY_PRESS) {
                /* a fresh tap of a button: release and press again */
                release_slot(r, app, slot);
                goto fresh;
            }
            for (i = 0; i < SG_KEY_ACTIONS; ++i)
                if (m.hold[i] < SG_ACT_COUNT)
                    r->legacy_timer[m.hold[i]] = direction ? LEGACY_HOLD_REPEAT : LEGACY_BUTTON_PULSE;
        }
        if (m.repeat_pulse && sg_app_in_menu(app)) pulse(app, m.pulse);
        return;
    }
    if (phase == SG_KEY_RELEASE) return;
fresh:
    m = sg_input_map_key(app, key);
    if (m.pulse >= SG_ACT_COUNT && m.hold[0] >= SG_ACT_COUNT) return;
    for (i = 0; i < SG_INPUT_TRACKED; ++i) {
        if (r->key_down[i] == 0) {
            r->key_down[i] = key + 1u;
            r->key_map[i] = m;
            break;
        }
    }
    for (i = 0; i < SG_KEY_ACTIONS; ++i) {
        unsigned a = m.hold[i];
        if (a >= SG_ACT_COUNT) continue;
        hold(r, app, a, true);
        if (r->legacy) r->legacy_timer[a] = is_direction((sg_action)a) ? LEGACY_HOLD_FIRST : LEGACY_BUTTON_PULSE;
    }
    pulse(app, m.pulse);
}

void sg_input_mouse(sg_input_router *r, sg_app *app, unsigned button, bool down)
{
    (void)r;
    sg_app_click(app, button, down);
}

/* Gamepad layout (kitty-input codes): 0 A, 1 B, 2 X, 3 Y, 4 LB, 5 RB, 6 Back, 7 Start. */
void sg_input_pad_button(sg_input_router *r, sg_app *app, unsigned pad, unsigned control, bool down)
{
    bool menu = sg_app_in_menu(app);
    unsigned base = pad * SG_PLAYER_ACTIONS, held = SG_ACT_COUNT, pul = SG_ACT_COUNT;
    if (pad > 1u || control >= 16u) return;
    if (r->pad_button[pad][control] == down) return;
    r->pad_button[pad][control] = down;
    switch (control) {
    case 0: held = base + C_JUMP; pul = SG_ACT_CONFIRM; break;
    case 1: held = base + C_SPECIAL; pul = SG_ACT_BACK; break;
    case 2: case 3: held = base + C_ATTACK; break;
    case 4: held = base + C_SPECIAL; break;
    case 5: held = base + C_JUMP; break;
    case 6: pul = menu ? SG_ACT_BACK : SG_ACT_HELP; break;
    case 7:
        pul = app->screen == SG_SCREEN_SELECT && pad == 1u && !app->p2_joined ? SG_ACT_JOIN
            : menu ? SG_ACT_CONFIRM : SG_ACT_PAUSE;
        break;
    default: break;
    }
    if (held < SG_ACT_COUNT) hold(r, app, held, down);
    if (down && menu && pul < SG_ACT_COUNT) pulse(app, pul);
    else if (down && (control == 6u || control == 7u)) pulse(app, pul);
}

void sg_input_pad_axis(sg_input_router *r, sg_app *app, unsigned pad, unsigned axis, int16_t value)
{
    int16_t before;
    unsigned base = pad * SG_PLAYER_ACTIONS;
    bool horizontal = axis == 0u || axis == 6u, vertical = axis == 1u || axis == 7u;
    bool was_neg, was_pos, neg, pos;
    if (pad > 1u || axis >= 8u || (!horizontal && !vertical)) return;
    before = r->pad_axis[pad][axis];
    r->pad_axis[pad][axis] = value;
    was_neg = before < -16000;
    was_pos = before > 16000;
    neg = value < -16000;
    pos = value > 16000;
    if (neg != was_neg) {
        hold(r, app, base + (horizontal ? C_LEFT : C_UP), neg);
        if (neg && sg_app_in_menu(app)) pulse(app, horizontal ? SG_ACT_LEFT : SG_ACT_UP);
    }
    if (pos != was_pos) {
        hold(r, app, base + (horizontal ? C_RIGHT : C_DOWN), pos);
        if (pos && sg_app_in_menu(app)) pulse(app, horizontal ? SG_ACT_RIGHT : SG_ACT_DOWN);
    }
}

void sg_input_step(sg_input_router *r, sg_app *app, double seconds, int64_t now_ms)
{
    unsigned a;
    if (r->legacy) {
        for (a = 0; a < SG_ACT_COUNT; ++a) {
            if (r->legacy_timer[a] <= 0.0) continue;
            r->legacy_timer[a] -= seconds;
            if (r->legacy_timer[a] <= 0.0) {
                unsigned i, k;
                r->legacy_timer[a] = 0.0;
                for (i = 0; i < SG_INPUT_TRACKED; ++i) {
                    if (!r->key_down[i]) continue;
                    for (k = 0; k < SG_KEY_ACTIONS; ++k)
                        if (r->key_map[i].hold[k] == a) release_slot(r, app, i);
                }
            }
        }
    }
    if (r->pads_ready) {
        kittyin_gamepad_event e;
        kittyin_gamepads_poll(&r->pads, now_ms);
        while (kittyin_gamepads_next(&r->pads, &e)) {
            if (e.initial || e.gamepad >= 2u) continue;
            if (e.kind == KITTYIN_GAMEPAD_DISCONNECTED) {
                /* Release only the departing player's contributions. A
                 * keyboard or another button may still hold the action. */
                for (unsigned i = 0; i < 16u; ++i)
                    sg_input_pad_button(r, app, e.gamepad, i, false);
                for (unsigned i = 0; i < 8u; ++i)
                    sg_input_pad_axis(r, app, e.gamepad, i, 0);
            } else if (e.kind == KITTYIN_GAMEPAD_BUTTON) sg_input_pad_button(r, app, e.gamepad, e.control, e.value != 0);
            else if (e.kind == KITTYIN_GAMEPAD_AXIS) sg_input_pad_axis(r, app, e.gamepad, e.control, e.value);
        }
    }
}
