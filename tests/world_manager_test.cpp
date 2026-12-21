#include "world_manager.h"
#include "worlds.h"

#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>

void logf(const char *fmt, ...) {
    (void)fmt;
}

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
    if (*data) assert(fwrite(data, 1, strlen(data), f) == strlen(data));
    fclose(f);
}

static void wait_event(void) {
    for (int i = 0; i < 1000; i++) {
        int t = world_manager_tick();
        if (t == 2) return;
        usleep(5000);
    }
    assert(false && "world job timed out");
}

static void check_no_job(void) {
    int loops = 0;
    while (world_manager_tick() == 1 && loops++ < 1000) usleep(5000);
}

int main(void) {
    char root[] = "/tmp/tessel_world_manager_test_XXXXXX";
    assert(mkdtemp(root) != NULL);
    char game[512], saves[600], world[700], file[800], backups[600];
    snprintf(game, sizeof(game), "%s/game", root);
    snprintf(saves, sizeof(saves), "%s/saves", game);
    snprintf(world, sizeof(world), "%s/World1", saves);
    snprintf(file, sizeof(file), "%s/data.bin", world);
    snprintf(backups, sizeof(backups), "%s/backups", root);
    mkdir_p(world);
    write_file(file, "payload");

    world_manager_stop();
    world_manager_snapshot(NULL);
    WorldJobStatus st;
    world_manager_snapshot(&st);
    assert(st.phase == WORLD_JOB_IDLE);

    // Scan worlds on the worker.
    assert(world_manager_scan_worlds(game) == 0);
    assert(world_manager_busy());
    assert(world_manager_scan_worlds(game) == -1); // one job at a time
    wait_event();
    assert(!world_manager_busy());
    world_manager_snapshot(&st);
    assert(st.op == WORLD_OP_SCAN_WORLDS && st.phase == WORLD_JOB_DONE);
    WorldList wl;
    assert(world_manager_result_worlds(&wl));
    assert(wl.count == 1 && strcmp(wl.items[0].folder, "World1") == 0);
    WorldBackupList bl;
    assert(!world_manager_result_backups(&bl));

    // Backup through the manager (host free-space stub is available).
    assert(world_manager_backup(game, "World1", "Profile", backups) == 0);
    wait_event();
    world_manager_snapshot(&st);
    assert(st.op == WORLD_OP_BACKUP && st.phase == WORLD_JOB_DONE);
    assert(st.backup_id[0] != '\0');
    assert(strstr(st.message, "Backup created") != NULL);
    char saved_id[WORLD_BACKUP_ID_MAX];
    snprintf(saved_id, sizeof(saved_id), "%s", st.backup_id);

    // Scan backups result.
    assert(world_manager_scan_backups(backups, "World1") == 0);
    wait_event();
    assert(world_manager_result_backups(&bl));
    assert(bl.count == 1 && strcmp(bl.items[0].id, saved_id) == 0);

    // Invalid arguments are rejected before starting a job.
    assert(world_manager_scan_worlds(NULL) == -1);
    assert(world_manager_backup(game, "../bad", "P", backups) == -1);
    assert(world_manager_restore(game, "World1", backups, "../bad") == -1);
    assert(world_manager_delete(game, "") == -1);

    // Delete then restore via manager; world content round-trips.
    assert(world_manager_delete(game, "World1") == 0);
    wait_event();
    world_manager_snapshot(&st);
    assert(st.op == WORLD_OP_DELETE && st.phase == WORLD_JOB_DONE);
    assert(access(world, F_OK) != 0);
    assert(world_manager_restore(game, "World1", backups, saved_id) == 0);
    wait_event();
    world_manager_snapshot(&st);
    assert(st.op == WORLD_OP_RESTORE && st.phase == WORLD_JOB_DONE);
    FILE *f = fopen(file, "rb");
    assert(f);
    char buf[32] = "";
    assert(fread(buf, 1, sizeof(buf) - 1, f) > 0);
    fclose(f);
    assert(strcmp(buf, "payload") == 0);

    // Error path: manager runs a restore of a missing backup and reports error.
    assert(world_manager_restore(game, "World1", backups, "20231114-000000") == 0);
    wait_event();
    world_manager_snapshot(&st);
    assert(st.phase == WORLD_JOB_ERROR);
    assert(strstr(st.message, "Restore failed") != NULL);

    // Stop cancels/joins an in-flight scan and returns to idle.
    check_no_job();
    assert(world_manager_scan_worlds(game) == 0);
    world_manager_stop();
    assert(!world_manager_busy());
    world_manager_snapshot(&st);
    assert(st.phase == WORLD_JOB_IDLE);

    char cmd[600];
    snprintf(cmd, sizeof(cmd), "rm -rf %s", root);
    assert(system(cmd) == 0);
    std::printf("world_manager_test OK\n");
    return 0;
}
