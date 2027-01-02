#include "controls.h"
#include "fs_util.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

static const char *const k_button_names[CTRL_BTN_COUNT] = {
    "cross", "circle", "square", "triangle",
    "up", "down", "left", "right",
    "l1", "r1", "l2", "r2",
    "l3", "r3", "options", "touchpad",
};

static const char *const k_menu_keys[CTRL_MENU_ACTION_COUNT] = {
    "menu_click", "menu_back", "menu_keyboard", "menu_secondary",
    "menu_cursor_up", "menu_cursor_down", "menu_cursor_left",
    "menu_cursor_right", "menu_quick_move", "menu_inventory",
    "menu_offhand", "menu_scroll_up", "menu_scroll_down",
    "menu_chat_tab", "menu_chat_send",
};

static const char *const k_menu_labels[CTRL_MENU_ACTION_COUNT] = {
    "Click (left mouse)", "Back / close (Escape)",
    "Open on-screen keyboard", "Right click",
    "Cursor up", "Cursor down", "Cursor left", "Cursor right",
    "Quick move (Shift)", "Inventory (E)", "Off-hand (F)",
    "Scroll up", "Scroll down", "Chat suggestions (Tab)",
    "Chat send (Enter)",
};

static const char *const k_game_keys[CTRL_GAME_ACTION_COUNT] = {
    "game_pause", "game_attack", "game_use", "game_jump", "game_sneak",
    "game_inventory", "game_offhand", "game_pick_block", "game_drop",
    "game_chat", "game_perspective", "game_sprint", "game_debug",
    "game_tab", "game_scroll_up", "game_scroll_down",
};

static const char *const k_game_labels[CTRL_GAME_ACTION_COUNT] = {
    "Pause / back (Escape)", "Attack (left click)", "Use / place (right click)",
    "Jump / fly up (Space)", "Sneak / fly down (Shift)",
    "Inventory (E)", "Off-hand (F)", "Pick block (middle click)",
    "Drop item (Q)", "Open chat (T)", "Change perspective (F5)",
    "Sprint (Ctrl)", "Debug overlay (F3)", "Player list (Tab)",
    "Hotbar scroll up", "Hotbar scroll down",
};

static int *binding_array(ControlSettings *c, int profile) {
    if (!c) return NULL;
    if (profile == CTRL_PROFILE_MENU) return c->menu_bind;
    if (profile == CTRL_PROFILE_GAME) return c->game_bind;
    return NULL;
}

static const int *const_binding_array(const ControlSettings *c, int profile) {
    if (!c) return NULL;
    if (profile == CTRL_PROFILE_MENU) return c->menu_bind;
    if (profile == CTRL_PROFILE_GAME) return c->game_bind;
    return NULL;
}

void controls_defaults(ControlSettings *c) {
    if (!c) return;
    c->look_sensitivity = 1;
    c->invert_y = 0;
    c->sprint_toggle = 0;
    c->swap_triggers = 0;
    c->swap_face = 0;
    c->deadzone = 1;
    c->ime_chat_confirm = 0;
    c->mouse_keyboard = 0;
    c->mouse_sensitivity = 1;
    for (int i = 0; i < CTRL_MENU_ACTION_COUNT; i++)
        c->menu_bind[i] = CTRL_BIND_DEFAULT;
    for (int i = 0; i < CTRL_GAME_ACTION_COUNT; i++)
        c->game_bind[i] = CTRL_BIND_DEFAULT;
}

int controls_action_count(int profile) {
    if (profile == CTRL_PROFILE_MENU) return CTRL_MENU_ACTION_COUNT;
    if (profile == CTRL_PROFILE_GAME) return CTRL_GAME_ACTION_COUNT;
    return 0;
}

const char *controls_action_key(int profile, int action) {
    if (profile == CTRL_PROFILE_MENU && action >= 0 &&
        action < CTRL_MENU_ACTION_COUNT)
        return k_menu_keys[action];
    if (profile == CTRL_PROFILE_GAME && action >= 0 &&
        action < CTRL_GAME_ACTION_COUNT)
        return k_game_keys[action];
    return "";
}

const char *controls_action_label(int profile, int action) {
    if (profile == CTRL_PROFILE_MENU && action >= 0 &&
        action < CTRL_MENU_ACTION_COUNT)
        return k_menu_labels[action];
    if (profile == CTRL_PROFILE_GAME && action >= 0 &&
        action < CTRL_GAME_ACTION_COUNT)
        return k_game_labels[action];
    return "";
}

bool controls_action_protected(int profile, int action) {
    if (profile == CTRL_PROFILE_MENU)
        return action >= CTRL_MENU_CLICK && action <= CTRL_MENU_SECONDARY;
    if (profile == CTRL_PROFILE_GAME)
        return action >= CTRL_GAME_PAUSE && action <= CTRL_GAME_USE;
    return false;
}

const char *controls_button_name(int button) {
    if (button < 0 || button >= CTRL_BTN_COUNT) return "";
    return k_button_names[button];
}

int controls_button_from_name(const char *name) {
    if (!name) return -1;
    for (int i = 0; i < CTRL_BTN_COUNT; i++)
        if (strcmp(name, k_button_names[i]) == 0) return i;
    return -1;
}

int controls_default_binding(const ControlSettings *c, int profile, int action) {
    if (!c) return -1;
    bool swap_face = c->swap_face != 0;
    bool swap_triggers = c->swap_triggers != 0;
    if (profile == CTRL_PROFILE_MENU) {
        switch (action) {
        case CTRL_MENU_CLICK: return CTRL_BTN_CROSS;
        case CTRL_MENU_BACK: return CTRL_BTN_OPTIONS;
        case CTRL_MENU_IME: return CTRL_BTN_TOUCHPAD;
        case CTRL_MENU_SECONDARY: return CTRL_BTN_CIRCLE;
        case CTRL_MENU_CURSOR_UP: return CTRL_BTN_UP;
        case CTRL_MENU_CURSOR_DOWN: return CTRL_BTN_DOWN;
        case CTRL_MENU_CURSOR_LEFT: return CTRL_BTN_LEFT;
        case CTRL_MENU_CURSOR_RIGHT: return CTRL_BTN_RIGHT;
        case CTRL_MENU_QUICK_MOVE: return CTRL_BTN_L2;
        case CTRL_MENU_INVENTORY: return swap_face ? CTRL_BTN_SQUARE : CTRL_BTN_TRIANGLE;
        case CTRL_MENU_OFFHAND: return swap_face ? CTRL_BTN_TRIANGLE : CTRL_BTN_SQUARE;
        case CTRL_MENU_SCROLL_UP: return CTRL_BTN_L1;
        case CTRL_MENU_SCROLL_DOWN: return CTRL_BTN_R1;
        case CTRL_MENU_CHAT_TAB: return CTRL_BTN_R3;
        case CTRL_MENU_CHAT_SEND: return CTRL_BTN_R2;
        default: return -1;
        }
    }
    if (profile == CTRL_PROFILE_GAME) {
        switch (action) {
        case CTRL_GAME_PAUSE: return CTRL_BTN_OPTIONS;
        case CTRL_GAME_ATTACK: return swap_triggers ? CTRL_BTN_L2 : CTRL_BTN_R2;
        case CTRL_GAME_USE: return swap_triggers ? CTRL_BTN_R2 : CTRL_BTN_L2;
        case CTRL_GAME_JUMP: return CTRL_BTN_CROSS;
        case CTRL_GAME_SNEAK: return CTRL_BTN_CIRCLE;
        case CTRL_GAME_INVENTORY: return swap_face ? CTRL_BTN_SQUARE : CTRL_BTN_TRIANGLE;
        case CTRL_GAME_OFFHAND: return swap_face ? CTRL_BTN_TRIANGLE : CTRL_BTN_SQUARE;
        case CTRL_GAME_PICK_BLOCK: return CTRL_BTN_LEFT;
        case CTRL_GAME_DROP: return CTRL_BTN_DOWN;
        case CTRL_GAME_CHAT: return CTRL_BTN_RIGHT;
        case CTRL_GAME_PERSPECTIVE: return CTRL_BTN_UP;
        case CTRL_GAME_SPRINT: return CTRL_BTN_L3;
        case CTRL_GAME_DEBUG: return CTRL_BTN_R3;
        case CTRL_GAME_TAB: return CTRL_BTN_TOUCHPAD;
        case CTRL_GAME_SCROLL_UP: return CTRL_BTN_L1;
        case CTRL_GAME_SCROLL_DOWN: return CTRL_BTN_R1;
        default: return -1;
        }
    }
    return -1;
}

int controls_binding(const ControlSettings *c, int profile, int action) {
    if (!c) return -1;
    int count = controls_action_count(profile);
    if (action < 0 || action >= count) return -1;
    const int *arr = const_binding_array(c, profile);
    int raw = arr ? arr[action] : CTRL_BIND_DEFAULT;
    if (raw >= 0 && raw < CTRL_BTN_COUNT) return raw;
    return controls_default_binding(c, profile, action);
}

static int binding_conflict_other(const ControlSettings *c, int profile,
                                  int action, int button) {
    int count = controls_action_count(profile);
    for (int other = 0; other < count; other++) {
        if (other == action) continue;
        /* Protected actions always own their button: no other action (protected
         * or not) may take it. A protected action may take a non-protected
         * action's button; it remains first in table order (wins) and the UI
         * shows the explicit conflict warning. */
        if (!controls_action_protected(profile, other)) continue;
        if (controls_binding(c, profile, other) == button) return other;
    }
    return -1;
}

bool controls_binding_allowed(const ControlSettings *c, int profile, int action,
                              int button) {
    if (!c || button < 0 || button >= CTRL_BTN_COUNT) return false;
    if (action < 0 || action >= controls_action_count(profile)) return false;
    return binding_conflict_other(c, profile, action, button) < 0;
}

bool controls_set_binding(ControlSettings *c, int profile, int action,
                          int button, char *err, size_t err_sz) {
    if (err && err_sz) err[0] = '\0';
    if (!c || button < 0 || button >= CTRL_BTN_COUNT ||
        action < 0 || action >= controls_action_count(profile)) {
        if (err && err_sz) snprintf(err, err_sz, "Invalid controller button");
        return false;
    }
    int other = binding_conflict_other(c, profile, action, button);
    if (other >= 0) {
        if (err && err_sz) {
            if (controls_action_protected(profile, action))
                snprintf(err, err_sz, "%s is already assigned to protected %s",
                         controls_button_name(button),
                         controls_action_label(profile, other));
            else
                snprintf(err, err_sz, "%s is protected for %s",
                         controls_button_name(button),
                         controls_action_label(profile, other));
        }
        return false;
    }
    int *arr = binding_array(c, profile);
    if (!arr) return false;
    int def = controls_default_binding(c, profile, action);
    arr[action] = (button == def) ? CTRL_BIND_DEFAULT : button;
    return true;
}

void controls_reset_bindings(ControlSettings *c) {
    if (!c) return;
    for (int i = 0; i < CTRL_MENU_ACTION_COUNT; i++)
        c->menu_bind[i] = CTRL_BIND_DEFAULT;
    for (int i = 0; i < CTRL_GAME_ACTION_COUNT; i++)
        c->game_bind[i] = CTRL_BIND_DEFAULT;
}

void controls_sanitize_bindings(ControlSettings *c) {
    if (!c) return;
    for (int profile = 0; profile < CTRL_PROFILE_COUNT; profile++) {
        int count = controls_action_count(profile);
        int *arr = binding_array(c, profile);
        if (!arr) continue;
        for (int a = 0; a < count; a++)
            if (arr[a] < 0 || arr[a] >= CTRL_BTN_COUNT)
                arr[a] = CTRL_BIND_DEFAULT;
        bool conflict = false;
        for (int i = 0; i < count && !conflict; i++) {
            if (!controls_action_protected(profile, i)) continue;
            for (int j = i + 1; j < count; j++) {
                if (!controls_action_protected(profile, j)) continue;
                if (controls_binding(c, profile, i) ==
                    controls_binding(c, profile, j)) {
                    conflict = true;
                    break;
                }
            }
        }
        if (conflict) {
            for (int a = 0; a < count; a++)
                if (controls_action_protected(profile, a))
                    arr[a] = CTRL_BIND_DEFAULT;
        }
    }
}

bool controls_action_has_conflict(const ControlSettings *c, int profile,
                                  int action) {
    if (!c || action < 0 || action >= controls_action_count(profile))
        return false;
    int button = controls_binding(c, profile, action);
    int count = controls_action_count(profile);
    for (int other = 0; other < count; other++) {
        if (other == action) continue;
        if (controls_binding(c, profile, other) == button) return true;
    }
    return false;
}

bool controls_binding_conflict_desc(const ControlSettings *c, int profile,
                                    char *out, size_t out_sz) {
    if (out && out_sz) out[0] = '\0';
    if (!c) return false;
    int count = controls_action_count(profile);
    int first_a = -1, first_b = -1, more = 0;
    for (int i = 0; i < count; i++) {
        for (int j = i + 1; j < count; j++) {
            if (controls_binding(c, profile, i) !=
                controls_binding(c, profile, j))
                continue;
            if (first_a < 0) {
                first_a = i;
                first_b = j;
            } else {
                more++;
            }
        }
    }
    if (first_a < 0) return false;
    if (out && out_sz) {
        int btn = controls_binding(c, profile, first_a);
        if (more > 0)
            snprintf(out, out_sz,
                     "%s and %s share %s (+%d more); first listed wins",
                     controls_action_label(profile, first_a),
                     controls_action_label(profile, first_b),
                     controls_button_name(btn), more);
        else
            snprintf(out, out_sz,
                     "%s and %s share %s; first listed wins",
                     controls_action_label(profile, first_a),
                     controls_action_label(profile, first_b),
                     controls_button_name(btn));
    }
    return true;
}

void controls_cycle(ControlSettings *c, int option) {
    if (!c) return;
    switch (option) {
    case CTRL_OPT_LOOK:
        c->look_sensitivity = (c->look_sensitivity + 1) % 3;
        break;
    case CTRL_OPT_INVERT_Y:
        c->invert_y = !c->invert_y;
        break;
    case CTRL_OPT_SPRINT:
        c->sprint_toggle = !c->sprint_toggle;
        break;
    case CTRL_OPT_SWAP_TRIGGERS:
        c->swap_triggers = !c->swap_triggers;
        controls_sanitize_bindings(c);
        break;
    case CTRL_OPT_SWAP_FACE:
        c->swap_face = !c->swap_face;
        controls_sanitize_bindings(c);
        break;
    case CTRL_OPT_DEADZONE:
        c->deadzone = (c->deadzone + 1) % 3;
        break;
    case CTRL_OPT_IME_CHAT_CONFIRM:
        c->ime_chat_confirm = !c->ime_chat_confirm;
        break;
    case CTRL_OPT_MOUSE_KEYBOARD:
        c->mouse_keyboard = !c->mouse_keyboard;
        break;
    case CTRL_OPT_MOUSE_SENSITIVITY:
        c->mouse_sensitivity = (c->mouse_sensitivity + 1) % 3;
        break;
    default:
        break;
    }
}

static char *trim(char *s) {
    if (!s) return s;
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++;
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' ||
                     s[n - 1] == '\r' || s[n - 1] == '\n'))
        s[--n] = '\0';
    return s;
}

static bool parse_tristate(const char *v, const char *lo, const char *hi, int *out) {
    if (strcmp(v, lo) == 0 || strcmp(v, "0") == 0) { *out = 0; return true; }
    if (strcmp(v, "1") == 0 || strcmp(v, "normal") == 0) { *out = 1; return true; }
    if (strcmp(v, hi) == 0 || strcmp(v, "2") == 0) { *out = 2; return true; }
    return false;
}

bool controls_load(const char *path, ControlSettings *c) {
    if (!path) return false;
    if (!c) return false;
    controls_defaults(c);
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    char line[256];
    int good = 0;
    while (fgets(line, sizeof(line), f)) {
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        char *key = trim(line);
        char *val = trim(eq + 1);
        int v;
        if (strcmp(key, "look_sensitivity") == 0) {
            if (parse_tristate(val, "low", "high", &v)) { c->look_sensitivity = v; good++; }
        } else if (strcmp(key, "invert_y") == 0) {
            c->invert_y = (strcmp(val, "1") == 0 || strcmp(val, "on") == 0) ? 1 : 0;
            good++;
        } else if (strcmp(key, "sprint_toggle") == 0) {
            c->sprint_toggle = (strcmp(val, "1") == 0 || strcmp(val, "on") == 0) ? 1 : 0;
            good++;
        } else if (strcmp(key, "swap_triggers") == 0) {
            c->swap_triggers = (strcmp(val, "1") == 0 || strcmp(val, "on") == 0) ? 1 : 0;
            good++;
        } else if (strcmp(key, "swap_face") == 0) {
            c->swap_face = (strcmp(val, "1") == 0 || strcmp(val, "on") == 0) ? 1 : 0;
            good++;
        } else if (strcmp(key, "deadzone") == 0) {
            if (parse_tristate(val, "small", "large", &v)) { c->deadzone = v; good++; }
        } else if (strcmp(key, "ime_chat_confirm") == 0) {
            c->ime_chat_confirm = (strcmp(val, "1") == 0 || strcmp(val, "on") == 0) ? 1 : 0;
            good++;
        } else if (strcmp(key, "mouse_keyboard") == 0) {
            c->mouse_keyboard = (strcmp(val, "1") == 0 || strcmp(val, "on") == 0) ? 1 : 0;
            good++;
        } else if (strcmp(key, "mouse_sensitivity") == 0) {
            if (parse_tristate(val, "low", "high", &v)) { c->mouse_sensitivity = v; good++; }
        } else {
            for (int profile = 0; profile < CTRL_PROFILE_COUNT; profile++) {
                int n = controls_action_count(profile);
                int *arr = binding_array(c, profile);
                bool matched = false;
                for (int a = 0; a < n; a++) {
                    if (strcmp(key, controls_action_key(profile, a)) != 0)
                        continue;
                    matched = true;
                    int btn = controls_button_from_name(val);
                    if (btn >= 0) {
                        arr[a] = btn;
                        good++;
                    }
                    break;
                }
                if (matched) break;
            }
        }
    }
    fclose(f);
    controls_sanitize_bindings(c);
    return good > 0;
}

bool controls_save(const char *path, const ControlSettings *c) {
    if (!path || !path[0] || !c) return false;
    char tmp[560];
    int tfd = tessel_open_atomic_temp(path, tmp, sizeof(tmp), 0644);
    if (tfd < 0) return false;
    FILE *f = fdopen(tfd, "wb");
    if (!f) {
        close(tfd);
        unlink(tmp);
        return false;
    }
    static const char *look[] = {"low", "normal", "high"};
    static const char *dz[] = {"small", "normal", "large"};
    int look_i = c->look_sensitivity < 0 ? 0 : (c->look_sensitivity > 2 ? 2 : c->look_sensitivity);
    int dz_i = c->deadzone < 0 ? 0 : (c->deadzone > 2 ? 2 : c->deadzone);
    int ms_i = c->mouse_sensitivity < 0 ? 0 : (c->mouse_sensitivity > 2 ? 2 : c->mouse_sensitivity);
    bool ok = fprintf(f,
        "look_sensitivity=%s\n"
        "invert_y=%d\n"
        "sprint_toggle=%d\n"
        "swap_triggers=%d\n"
        "swap_face=%d\n"
        "deadzone=%s\n"
        "ime_chat_confirm=%d\n"
        "mouse_keyboard=%d\n"
        "mouse_sensitivity=%s\n",
        look[look_i], c->invert_y ? 1 : 0, c->sprint_toggle ? 1 : 0,
        c->swap_triggers ? 1 : 0, c->swap_face ? 1 : 0, dz[dz_i],
        c->ime_chat_confirm ? 1 : 0, c->mouse_keyboard ? 1 : 0,
        look[ms_i]) > 0;
    ControlSettings safe = *c;
    controls_sanitize_bindings(&safe);
    for (int profile = 0; profile < CTRL_PROFILE_COUNT && ok; profile++) {
        int n = controls_action_count(profile);
        const int *arr = const_binding_array(&safe, profile);
        for (int a = 0; a < n; a++) {
            int b = arr ? arr[a] : CTRL_BIND_DEFAULT;
            if (b < 0 || b >= CTRL_BTN_COUNT) continue;
            if (fprintf(f, "%s=%s\n", controls_action_key(profile, a),
                        controls_button_name(b)) < 0) {
                ok = false;
                break;
            }
        }
    }
    if (fflush(f) != 0) ok = false;
    if (fclose(f) != 0) ok = false;
    if (!ok || rename(tmp, path) != 0) {
        remove(tmp);
        return false;
    }
    return true;
}

const char *controls_option_label(int option) {
    switch (option) {
    case CTRL_OPT_LOOK: return "Look sensitivity";
    case CTRL_OPT_INVERT_Y: return "Invert Y axis";
    case CTRL_OPT_SPRINT: return "Sprint mode";
    case CTRL_OPT_SWAP_TRIGGERS: return "Swap L2 / R2";
    case CTRL_OPT_SWAP_FACE: return "Swap Triangle / Square";
    case CTRL_OPT_DEADZONE: return "Stick deadzone";
    case CTRL_OPT_IME_CHAT_CONFIRM: return "IME chat confirm mode";
    case CTRL_OPT_MOUSE_KEYBOARD: return "Mouse and keyboard";
    case CTRL_OPT_MOUSE_SENSITIVITY: return "Mouse sensitivity";
    default: return "";
    }
}

const char *controls_option_value(const ControlSettings *c, int option) {
    if (!c) return "";
    switch (option) {
    case CTRL_OPT_LOOK:
        return c->look_sensitivity <= 0 ? "Low" : (c->look_sensitivity >= 2 ? "High" : "Normal");
    case CTRL_OPT_INVERT_Y:
        return c->invert_y ? "On" : "Off";
    case CTRL_OPT_SPRINT:
        return c->sprint_toggle ? "Toggle L3" : "Hold L3";
    case CTRL_OPT_SWAP_TRIGGERS:
        return c->swap_triggers ? "On" : "Off";
    case CTRL_OPT_SWAP_FACE:
        return c->swap_face ? "On" : "Off";
    case CTRL_OPT_DEADZONE:
        return c->deadzone <= 0 ? "Small" : (c->deadzone >= 2 ? "Large" : "Normal");
    case CTRL_OPT_IME_CHAT_CONFIRM:
        return c->ime_chat_confirm ? "On" : "Off";
    case CTRL_OPT_MOUSE_KEYBOARD:
        return c->mouse_keyboard ? "On" : "Off";
    case CTRL_OPT_MOUSE_SENSITIVITY:
        return c->mouse_sensitivity <= 0 ? "Low" : (c->mouse_sensitivity >= 2 ? "High" : "Normal");
    default:
        return "";
    }
}
