#include "controls.h"

#include <cassert>
#include <cstdio>
#include <cstring>

int main() {
    const char *path = "/tmp/tessel_controls_test.cfg";
    remove(path);
    ControlSettings c;
    controls_load(path, &c); // missing file -> defaults
    assert(c.look_sensitivity == 1 && c.invert_y == 0 && c.sprint_toggle == 0);
    assert(c.swap_triggers == 0 && c.swap_face == 0 && c.deadzone == 1);

    controls_cycle(&c, CTRL_OPT_LOOK);
    controls_cycle(&c, CTRL_OPT_INVERT_Y);
    controls_cycle(&c, CTRL_OPT_SPRINT);
    controls_cycle(&c, CTRL_OPT_SWAP_TRIGGERS);
    controls_cycle(&c, CTRL_OPT_SWAP_FACE);
    controls_cycle(&c, CTRL_OPT_DEADZONE);
    assert(c.look_sensitivity == 2 && c.invert_y == 1 && c.sprint_toggle == 1);
    assert(c.swap_triggers == 1 && c.swap_face == 1 && c.deadzone == 2);
    assert(controls_save(path, &c));

    ControlSettings r;
    assert(controls_load(path, &r));
    assert(r.look_sensitivity == 2 && r.invert_y == 1 && r.sprint_toggle == 1);
    assert(r.swap_triggers == 1 && r.swap_face == 1 && r.deadzone == 2);
    assert(std::strcmp(controls_option_label(CTRL_OPT_SPRINT), "Sprint mode") == 0);
    assert(std::strcmp(controls_option_value(&r, CTRL_OPT_SPRINT), "Toggle L3") == 0);
    remove(path);
    std::printf("controls self-check OK\n");
    return 0;
}
