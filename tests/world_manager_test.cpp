#include "world_manager.h"
#include "worlds.h"

#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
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

static std::string read_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return "";
    std::string s;
    char buf[256];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) s.append(buf, n);
    fclose(f);
    return s;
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

    // Backup through the manager produces a v2 manifest + files.sha1 sidecar.
    assert(world_manager_backup(game, "World1", "Profile", backups) == 0);
    wait_event();
    world_manager_snapshot(&st);
    assert(st.op == WORLD_OP_BACKUP && st.phase == WORLD_JOB_DONE);
    assert(st.backup_id[0] != '\0');
    assert(strstr(st.message, "Backup created") != NULL);
    char saved_id[WORLD_BACKUP_ID_MAX];
    snprintf(saved_id, sizeof(saved_id), "%s", st.backup_id);
    std::string saved_dir = std::string(backups) + "/" + saved_id;
    assert(read_file((saved_dir + "/manifest.txt").c_str()).find("version=2") !=
           std::string::npos);
    assert(read_file((saved_dir + "/files.sha1").c_str()).find(
               "tessel-world-files=1\n") == 0);

    // Scan backups result includes v2 metadata.
    assert(world_manager_scan_backups(backups, "World1") == 0);
    wait_event();
    assert(world_manager_result_backups(&bl));
    assert(bl.count == 1 && strcmp(bl.items[0].id, saved_id) == 0);
    assert(bl.items[0].manifest_version == 2 && bl.items[0].has_hashes &&
           !bl.items[0].legacy);

    // Invalid arguments are rejected before starting a job.
    assert(world_manager_scan_worlds(NULL) == -1);
    assert(world_manager_backup(game, "../bad", "P", backups) == -1);
    assert(world_manager_restore(game, "World1", "P", backups, "../bad") == -1);
    assert(world_manager_delete(game, "", "P", backups) == -1);

    // Delete via manager creates a safety backup first, then removes the world.
    assert(world_manager_delete(game, "World1", "Profile", backups) == 0);
    wait_event();
    world_manager_snapshot(&st);
    assert(st.op == WORLD_OP_DELETE && st.phase == WORLD_JOB_DONE);
    assert(access(world, F_OK) != 0);
    assert(strstr(st.message, "World deleted") != NULL);
    assert(strstr(st.message, "safety backup") != NULL);
    // Original manual backup plus automatic safety backup remain.
    assert(world_manager_scan_backups(backups, "World1") == 0);
    wait_event();
    assert(world_manager_result_backups(&bl));
    assert(bl.count == 2);
    bool saw_safety_delete = false;
    for (int i = 0; i < bl.count; i++) {
        if (bl.items[i].origin == WORLD_BACKUP_ORIGIN_SAFETY_DELETE) {
            saw_safety_delete = true;
            std::string sd = std::string(backups) + "/" + bl.items[i].id;
            assert(read_file((sd + "/world/data.bin").c_str()) == "payload");
            assert(read_file((sd + "/manifest.txt").c_str()).find(
                       "origin=safety-delete\n") != std::string::npos);
        }
    }
    assert(saw_safety_delete);

    // Restore via manager when target is absent: no safety backup needed.
    assert(world_manager_restore(game, "World1", "Profile", backups, saved_id) == 0);
    wait_event();
    world_manager_snapshot(&st);
    assert(st.op == WORLD_OP_RESTORE && st.phase == WORLD_JOB_DONE);
    assert(strstr(st.message, "Restored world from backup") != NULL);
    assert(strstr(st.message, "safety backup") == NULL);
    assert(read_file(file) == "payload");
    assert(world_manager_scan_backups(backups, "World1") == 0);
    wait_event();
    assert(world_manager_result_backups(&bl));
    assert(bl.count == 2); // still manual + prior safety-delete

    // Restore again with existing world: creates safety backup and reports it.
    write_file(file, "changed");
    assert(world_manager_restore(game, "World1", "Profile", backups, saved_id) == 0);
    wait_event();
    world_manager_snapshot(&st);
    assert(st.op == WORLD_OP_RESTORE && st.phase == WORLD_JOB_DONE);
    assert(strstr(st.message, "safety backup") != NULL);
    assert(read_file(file) == "payload");
    assert(world_manager_scan_backups(backups, "World1") == 0);
    wait_event();
    assert(world_manager_result_backups(&bl));
    assert(bl.count == 3);
    bool saw_safety_restore = false;
    for (int i = 0; i < bl.count; i++) {
        if (bl.items[i].origin == WORLD_BACKUP_ORIGIN_SAFETY_RESTORE) {
            saw_safety_restore = true;
            std::string sd = std::string(backups) + "/" + bl.items[i].id;
            assert(read_file((sd + "/world/data.bin").c_str()) == "changed");
        }
    }
    assert(saw_safety_restore);

    // Corrupt backup fails before touching world or creating a safety backup.
    char corrupt_id[WORLD_BACKUP_ID_MAX] = "";
    {
        char e[192] = "";
        assert(worlds_backup_create(game, "World1", "Profile", backups,
                                    1800000000LL, NULL, corrupt_id,
                                    sizeof(corrupt_id), e, sizeof(e), NULL, NULL,
                                    NULL, NULL));
        std::string cp = std::string(backups) + "/" + corrupt_id + "/world/data.bin";
        write_file(cp.c_str(), "PAYLOAD"); // same size, changed content
    }
    {
        int before = 0;
        assert(world_manager_scan_backups(backups, "World1") == 0);
        wait_event();
        assert(world_manager_result_backups(&bl));
        before = bl.count;
        assert(world_manager_restore(game, "World1", "Profile", backups,
                                     corrupt_id) == 0);
        wait_event();
        world_manager_snapshot(&st);
        assert(st.phase == WORLD_JOB_ERROR);
        assert(strstr(st.message, "Restore failed") != NULL);
        assert(read_file(file) == "payload");
        assert(world_manager_scan_backups(backups, "World1") == 0);
        wait_event();
        assert(world_manager_result_backups(&bl));
        assert(bl.count == before);
    }

    // Legacy v1 backup restores via manager with explicit unverified warning
    // and creates a safety backup.
    char legacy_id[] = "20231114-230000";
    char legacy_dir[800], legacy_world[700];
    snprintf(legacy_dir, sizeof(legacy_dir), "%s/%s", backups, legacy_id);
    snprintf(legacy_world, sizeof(legacy_world), "%s/Legacy", saves);
    mkdir_p(legacy_world);
    write_file((std::string(legacy_world) + "/old.txt").c_str(), "old");
    mkdir_p((std::string(legacy_dir) + "/world").c_str());
    write_file((std::string(legacy_dir) + "/world/data.bin").c_str(), "legacy");
    write_file((std::string(legacy_dir) + "/manifest.txt").c_str(),
               "version=1\nworld=Legacy\ncreated=1700000000\nbytes=6\nfiles=1\n");
    assert(world_manager_restore(game, "Legacy", "Profile", backups, legacy_id) == 0);
    wait_event();
    world_manager_snapshot(&st);
    assert(st.op == WORLD_OP_RESTORE && st.phase == WORLD_JOB_DONE);
    assert(strstr(st.message, "legacy") != NULL);
    assert(strstr(st.message, "unverified") != NULL);
    assert(strstr(st.message, "safety backup") != NULL);
    assert(read_file((std::string(legacy_world) + "/data.bin").c_str()) == "legacy");
    assert(world_manager_scan_backups(backups, "Legacy") == 0);
    wait_event();
    assert(world_manager_result_backups(&bl));
    bool saw_legacy = false, saw_legacy_safety = false;
    for (int i = 0; i < bl.count; i++) {
        if (strcmp(bl.items[i].id, legacy_id) == 0 && bl.items[i].legacy)
            saw_legacy = true;
        if (bl.items[i].origin == WORLD_BACKUP_ORIGIN_SAFETY_RESTORE)
            saw_legacy_safety = true;
    }
    assert(saw_legacy && saw_legacy_safety);

    // Error path: manager runs a restore of a missing backup and reports error.
    assert(world_manager_restore(game, "World1", "Profile", backups,
                                 "20231114-000000") == 0);
    wait_event();
    world_manager_snapshot(&st);
    assert(st.phase == WORLD_JOB_ERROR);
    assert(strstr(st.message, "Restore failed") != NULL);

    // Delete error path: missing world reports delete failure.
    assert(world_manager_delete(game, "NoSuchWorld", "Profile", backups) == 0);
    wait_event();
    world_manager_snapshot(&st);
    assert(st.op == WORLD_OP_DELETE && st.phase == WORLD_JOB_ERROR);
    assert(strstr(st.message, "Delete failed") != NULL);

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
