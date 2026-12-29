#include "screenshots.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>

static void mkdir_p(const char *p) {
    char buf[512];
    snprintf(buf, sizeof(buf), "%s", p);
    for (char *q = buf + 1; *q; q++) {
        if (*q == '/') {
            *q = '\0';
            mkdir(buf, 0755);
            *q = '/';
        }
    }
    mkdir(buf, 0755);
}

static void write_file(const char *path, const char *data) {
    FILE *f = fopen(path, "wb");
    assert(f);
    fwrite(data, 1, strlen(data), f);
    fclose(f);
}

int main(void) {
    char root[] = "/tmp/tessel_screenshots_test_XXXXXX";
    assert(mkdtemp(root) != NULL);
    char game[512], dir[600], p[700];
    snprintf(game, sizeof(game), "%s/game", root);
    snprintf(dir, sizeof(dir), "%s/screenshots", game);
    mkdir_p(dir);

    ScreenshotList list;
    memset(&list, 0x7f, sizeof(list));
    assert(screenshots_list(game, &list) == 0 && list.count == 0); // empty dir
    assert(screenshots_list("/tmp/tessel_screenshots_test_no_such", &list) == 0);
    assert(screenshots_list(NULL, &list) == 0);
    assert(screenshots_list(game, NULL) == 0);

    snprintf(p, sizeof(p), "%s/2024-01-01_10.00.00.png", dir);
    write_file(p, "x");
    snprintf(p, sizeof(p), "%s/2025-02-03_11.22.33.png", dir);
    write_file(p, "x");
    snprintf(p, sizeof(p), "%s/Upper.PNG", dir);
    write_file(p, "x");
    snprintf(p, sizeof(p), "%s/notes.txt", dir);
    write_file(p, "x");
    snprintf(p, sizeof(p), "%s/.hidden.png", dir);
    write_file(p, "x");
    snprintf(p, sizeof(p), "%s/dir.png", dir);
    mkdir_p(p);
    snprintf(p, sizeof(p), "%s/link.png", dir);
    assert(symlink("2024-01-01_10.00.00.png", p) == 0);

    assert(screenshots_list(game, &list) == 3);
    // Timestamped names descending, case-insensitive .PNG accepted; txt, dot,
    // directory and symlink entries are filtered out.
    assert(strcmp(list.names[0], "Upper.PNG") == 0);
    assert(strcmp(list.names[1], "2025-02-03_11.22.33.png") == 0);
    assert(strcmp(list.names[2], "2024-01-01_10.00.00.png") == 0);

    // Path and name validation.
    char out[700];
    assert(screenshots_path(game, "2025-02-03_11.22.33.png", out, sizeof(out)));
    assert(strstr(out, "/game/screenshots/2025-02-03_11.22.33.png") != NULL);
    assert(!screenshots_path(game, "../escape.png", out, sizeof(out)));
    assert(!screenshots_path(game, "sub/a.png", out, sizeof(out)));
    assert(!screenshots_path(game, "noext", out, sizeof(out)));
    assert(!screenshots_path(game, ".hidden.png", out, sizeof(out)));
    assert(!screenshots_path(NULL, "a.png", out, sizeof(out)));
    assert(!screenshots_path(game, "a.png", out, 5));
    char longname[SCREENSHOT_NAME_MAX + 8];
    memset(longname, 'a', sizeof(longname));
    memcpy(longname + sizeof(longname) - 5, ".png", 5);
    assert(!screenshots_path(game, longname, out, sizeof(out)));

    // Dimension caps.
    assert(screenshots_dims_safe(1920, 1080));
    assert(screenshots_dims_safe(3840, 2160));
    assert(!screenshots_dims_safe(4096, 4096));
    assert(!screenshots_dims_safe(0, 1080));
    assert(!screenshots_dims_safe(1920, -1));
    assert(!screenshots_dims_safe(SCREENSHOT_MAX_DIM + 1, 10));

    // Aspect-fit letterboxing math.
    int x, y, w, h;
    screenshot_fit(1920, 1080, 100, 50, 1000, 480, &x, &y, &w, &h);
    assert(w == 853 && h == 480 && x == 100 + (1000 - 853) / 2 && y == 50);
    screenshot_fit(1920, 1080, 100, 50, 1000, 562, &x, &y, &w, &h);
    assert(w == 999 && h == 562 && x == 100 && y == 50);
    screenshot_fit(1080, 1920, 0, 0, 1000, 480, &x, &y, &w, &h);
    assert(w == 270 && h == 480 && x == 365 && y == 0);
    screenshot_fit(640, 480, 10, 20, 100, 100, &x, &y, &w, &h);
    assert(w == 100 && h == 75 && x == 10 && y == 20 + 12);
    screenshot_fit(0, 1080, 0, 0, 100, 100, &x, &y, &w, &h);
    assert(x == 0 && y == 0 && w == 0 && h == 0);
    screenshot_fit(1920, 1080, 0, 0, 0, 100, &x, &y, &w, &h);
    assert(w == 0 && h == 0);
    screenshot_fit(1, 1, 5, 6, 100, 100, &x, &y, &w, &h);
    assert(w == 100 && h == 100 && x == 5 && y == 6);

    // Stale async completions are rejected by request token even when the
    // filename matches (for example the same screenshot name in another
    // profile, or after leaving and re-selecting while a decode was loading).
    assert(screenshot_request_matches(1, 1, "2025-02-03_11.22.33.png"));
    assert(!screenshot_request_matches(2, 1, "2025-02-03_11.22.33.png"));
    assert(!screenshot_request_matches(1, 2, "2025-02-03_11.22.33.png"));
    assert(!screenshot_request_matches(0, 0, "a.png"));
    assert(!screenshot_request_matches(1, 0, "a.png"));
    assert(!screenshot_request_matches(0, 1, "a.png"));
    assert(!screenshot_request_matches(1, 1, ""));
    assert(!screenshot_request_matches(1, 1, NULL));

    // Name validation rejects hidden/traversing/control names and accepts
    // case-insensitive .png extensions.
    assert(screenshots_valid_name("Screenshot.PNG"));
    assert(!screenshots_valid_name(".png"));
    assert(!screenshots_valid_name("a\\b.png"));
    assert(!screenshots_valid_name("a\x7f.png"));
    assert(!screenshots_valid_name("a\nb.png"));

    // Listing is capped at MAX_SCREENSHOTS, keeping the newest timestamp names.
    char capgame[600], capdir[660];
    snprintf(capgame, sizeof(capgame), "%s/capgame", root);
    snprintf(capdir, sizeof(capdir), "%s/screenshots", capgame);
    mkdir_p(capdir);
    for (int i = 0; i < MAX_SCREENSHOTS + 6; i++) {
        char capfile[760];
        snprintf(capfile, sizeof(capfile),
                 "%s/2025-03-01_10.00.%02d.png", capdir, i);
        write_file(capfile, "x");
    }
    ScreenshotList capped;
    assert(screenshots_list(capgame, &capped) == MAX_SCREENSHOTS);
    assert(capped.count == MAX_SCREENSHOTS);
    assert(strcmp(capped.names[0], "2025-03-01_10.00.69.png") == 0);
    assert(strcmp(capped.names[MAX_SCREENSHOTS - 1],
                  "2025-03-01_10.00.06.png") == 0);

    char cmd[600];
    snprintf(cmd, sizeof(cmd), "rm -rf %s", root);
    assert(system(cmd) == 0);
    std::printf("screenshots_test OK\n");
    return 0;
}
