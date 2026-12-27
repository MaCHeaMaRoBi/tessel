#include "controls.h"
#include "fs_util.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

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
        break;
    case CTRL_OPT_SWAP_FACE:
        c->swap_face = !c->swap_face;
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
        }
    }
    fclose(f);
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
