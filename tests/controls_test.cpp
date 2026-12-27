#include "controls.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>

int main() {
    char root[] = "/tmp/tessel_controls_test_XXXXXX";
    assert(mkdtemp(root) != NULL);
    char path[512];
    snprintf(path, sizeof(path), "%s/controls.cfg", root);
    remove(path);
    ControlSettings c;
    controls_load(path, &c); // missing file -> defaults
    assert(c.look_sensitivity == 1 && c.invert_y == 0 && c.sprint_toggle == 0);
    assert(c.swap_triggers == 0 && c.swap_face == 0 && c.deadzone == 1);
    assert(c.ime_chat_confirm == 0);
    assert(c.mouse_keyboard == 0 && c.mouse_sensitivity == 1);

    controls_cycle(&c, CTRL_OPT_LOOK);
    controls_cycle(&c, CTRL_OPT_INVERT_Y);
    controls_cycle(&c, CTRL_OPT_SPRINT);
    controls_cycle(&c, CTRL_OPT_SWAP_TRIGGERS);
    controls_cycle(&c, CTRL_OPT_SWAP_FACE);
    controls_cycle(&c, CTRL_OPT_DEADZONE);
    controls_cycle(&c, CTRL_OPT_IME_CHAT_CONFIRM);
    controls_cycle(&c, CTRL_OPT_MOUSE_KEYBOARD);
    controls_cycle(&c, CTRL_OPT_MOUSE_SENSITIVITY);
    controls_cycle(&c, CTRL_OPT_MOUSE_SENSITIVITY);
    assert(c.look_sensitivity == 2 && c.invert_y == 1 && c.sprint_toggle == 1);
    assert(c.swap_triggers == 1 && c.swap_face == 1 && c.deadzone == 2);
    assert(c.ime_chat_confirm == 1);
    assert(c.mouse_keyboard == 1 && c.mouse_sensitivity == 0);
    // Cycle high -> low wraps.
    controls_cycle(&c, CTRL_OPT_MOUSE_SENSITIVITY);
    controls_cycle(&c, CTRL_OPT_MOUSE_SENSITIVITY);
    assert(c.mouse_sensitivity == 2);
    assert(controls_save(path, &c));

    ControlSettings r;
    assert(controls_load(path, &r));
    assert(r.look_sensitivity == 2 && r.invert_y == 1 && r.sprint_toggle == 1);
    assert(r.swap_triggers == 1 && r.swap_face == 1 && r.deadzone == 2);
    assert(r.ime_chat_confirm == 1);
    assert(r.mouse_keyboard == 1 && r.mouse_sensitivity == 2);
    {
        FILE *cf = std::fopen(path, "rb");
        assert(cf);
        char cfg[1024];
        size_t cn = std::fread(cfg, 1, sizeof(cfg) - 1, cf);
        std::fclose(cf);
        cfg[cn] = '\0';
        assert(std::strstr(cfg, "ime_chat_confirm=1\n") != NULL);
        assert(std::strstr(cfg, "mouse_keyboard=1\n") != NULL);
        assert(std::strstr(cfg, "mouse_sensitivity=high\n") != NULL);
    }
    assert(std::strcmp(controls_option_label(CTRL_OPT_SPRINT), "Sprint mode") == 0);
    assert(std::strcmp(controls_option_value(&r, CTRL_OPT_SPRINT), "Toggle L3") == 0);
    assert(std::strcmp(controls_option_label(CTRL_OPT_MOUSE_KEYBOARD),
                       "Mouse and keyboard") == 0);
    assert(std::strcmp(controls_option_value(&r, CTRL_OPT_MOUSE_KEYBOARD), "On") == 0);
    assert(std::strcmp(controls_option_label(CTRL_OPT_MOUSE_SENSITIVITY),
                       "Mouse sensitivity") == 0);
    assert(std::strcmp(controls_option_value(&r, CTRL_OPT_MOUSE_SENSITIVITY),
                       "High") == 0);

    // Cycling wraps at both ends and reports matching values.
    controls_cycle(&r, CTRL_OPT_LOOK);
    assert(r.look_sensitivity == 0);
    assert(std::strcmp(controls_option_value(&r, CTRL_OPT_LOOK), "Low") == 0);
    controls_cycle(&r, CTRL_OPT_LOOK);
    assert(r.look_sensitivity == 1);
    assert(std::strcmp(controls_option_value(&r, CTRL_OPT_LOOK), "Normal") == 0);
    controls_cycle(&r, CTRL_OPT_DEADZONE);
    assert(r.deadzone == 0);
    assert(std::strcmp(controls_option_value(&r, CTRL_OPT_DEADZONE), "Small") == 0);
    assert(std::strcmp(controls_option_label(CTRL_OPT_LOOK), "Look sensitivity") == 0);
    assert(std::strcmp(controls_option_label(CTRL_OPT_INVERT_Y), "Invert Y axis") == 0);
    assert(std::strcmp(controls_option_label(CTRL_OPT_SWAP_TRIGGERS), "Swap L2 / R2") == 0);
    assert(std::strcmp(controls_option_label(CTRL_OPT_SWAP_FACE), "Swap Triangle / Square") == 0);
    assert(std::strcmp(controls_option_label(CTRL_OPT_DEADZONE), "Stick deadzone") == 0);
    assert(std::strcmp(controls_option_label(CTRL_OPT_IME_CHAT_CONFIRM),
                       "IME chat confirm mode") == 0);
    assert(std::strcmp(controls_option_value(&r, CTRL_OPT_IME_CHAT_CONFIRM), "On") == 0);
    controls_cycle(&r, CTRL_OPT_IME_CHAT_CONFIRM);
    assert(r.ime_chat_confirm == 0);
    assert(std::strcmp(controls_option_value(&r, CTRL_OPT_IME_CHAT_CONFIRM), "Off") == 0);
    assert(std::strcmp(controls_option_label(999), "") == 0);
    assert(std::strcmp(controls_option_value(&r, 999), "") == 0);
    assert(std::strcmp(controls_option_value(NULL, CTRL_OPT_LOOK), "") == 0);

    // Null argument handling.
    controls_defaults(NULL);
    controls_cycle(NULL, CTRL_OPT_LOOK);
    assert(!controls_load(NULL, &r));
    assert(!controls_load(path, NULL));
    assert(!controls_save(NULL, &r));
    assert(!controls_save(path, NULL));
    assert(!controls_save("", &r));

    // Whitespace/CRLF config parsing.
    char ws_path[512];
    snprintf(ws_path, sizeof(ws_path), "%s/controls_ws.cfg", root);
    FILE *wf = std::fopen(ws_path, "wb");
    assert(wf);
    std::fputs("  look_sensitivity = high \r\ninvert_y = on\r\ndeadzone=small\r\n"
               "ime_chat_confirm = on\r\nmouse_keyboard = on\r\n"
               "mouse_sensitivity = low\r\n", wf);
    std::fclose(wf);
    ControlSettings w;
    assert(controls_load(ws_path, &w));
    assert(w.look_sensitivity == 2 && w.invert_y == 1 && w.deadzone == 0);
    assert(w.ime_chat_confirm == 1);
    assert(w.mouse_keyboard == 1 && w.mouse_sensitivity == 0);
    remove(ws_path);

    // Existing 1.14/1.15 controls.cfg files without the new keys stay
    // default-off (confirmed IME/chat and pad-only behavior).
    char old_path[512];
    snprintf(old_path, sizeof(old_path), "%s/controls_old.cfg", root);
    FILE *of = std::fopen(old_path, "wb");
    assert(of);
    std::fputs("look_sensitivity=normal\ninvert_y=0\nsprint_toggle=0\n"
               "swap_triggers=0\nswap_face=0\ndeadzone=normal\n", of);
    std::fclose(of);
    ControlSettings oldc;
    assert(controls_load(old_path, &oldc));
    assert(oldc.ime_chat_confirm == 0);
    assert(oldc.mouse_keyboard == 0 && oldc.mouse_sensitivity == 1);
    assert(oldc.look_sensitivity == 1 && oldc.deadzone == 1);
    remove(old_path);

    // Explicit off values stay off; unknown/invalid values default off.
    char off_path[512];
    snprintf(off_path, sizeof(off_path), "%s/controls_off.cfg", root);
    FILE *ff = std::fopen(off_path, "wb");
    assert(ff);
    std::fputs("ime_chat_confirm=0\n", ff);
    std::fclose(ff);
    assert(controls_load(off_path, &oldc) && oldc.ime_chat_confirm == 0);
    ff = std::fopen(off_path, "wb");
    assert(ff);
    std::fputs("ime_chat_confirm=off\n", ff);
    std::fclose(ff);
    assert(controls_load(off_path, &oldc) && oldc.ime_chat_confirm == 0);
    remove(off_path);

    // Saving clamps out-of-range values.
    char clamp_path[512];
    snprintf(clamp_path, sizeof(clamp_path), "%s/controls_clamp.cfg", root);
    ControlSettings cl;
    controls_defaults(&cl);
    cl.look_sensitivity = 99;
    cl.deadzone = -3;
    cl.mouse_sensitivity = 99;
    assert(controls_save(clamp_path, &cl));
    ControlSettings cr;
    assert(controls_load(clamp_path, &cr));
    assert(cr.look_sensitivity == 2 && cr.deadzone == 0);
    assert(cr.mouse_sensitivity == 2);
    remove(clamp_path);
    remove(path);
    rmdir(root);
    std::printf("controls self-check OK\n");
    return 0;
}
