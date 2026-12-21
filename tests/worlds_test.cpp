#include "worlds.h"
#include "disk_space.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>
#include <string>

static void mkdir_p(const char *p) {
    char buf[1024];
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
    size_t n = strlen(data);
    if (n) assert(fwrite(data, 1, n, f) == n);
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

static void put_u16(std::vector<unsigned char> &v, unsigned x) {
    v.push_back((unsigned char)(x >> 8));
    v.push_back((unsigned char)x);
}
static void put_u64(std::vector<unsigned char> &v, unsigned long long x) {
    for (int i = 7; i >= 0; i--) v.push_back((unsigned char)(x >> (i * 8)));
}
static void put_str(std::vector<unsigned char> &v, const char *s) {
    put_u16(v, (unsigned)strlen(s));
    for (const char *p = s; *p; p++) v.push_back((unsigned char)*p);
}
static void write_level_dat(const char *world_dir, const char *name, long long last) {
    std::vector<unsigned char> p;
    p.push_back(10); put_str(p, "");
    p.push_back(10); put_str(p, "Data");
    if (name) { p.push_back(8); put_str(p, "LevelName"); put_str(p, name); }
    if (last) { p.push_back(4); put_str(p, "LastPlayed"); put_u64(p, (unsigned long long)last); }
    p.push_back(0); p.push_back(0);
    std::vector<unsigned char> gz = {0x1f,0x8b,0x08,0x00,0,0,0,0,0,0xff};
    size_t off = 0;
    while (off < p.size()) {
        size_t n = p.size() - off;
        if (n > 65535) n = 65535;
        bool lastb = off + n == p.size();
        gz.push_back(lastb ? 1 : 0);
        gz.push_back((unsigned char)(n & 0xff));
        gz.push_back((unsigned char)((n >> 8) & 0xff));
        unsigned nl = (~(unsigned)n) & 0xffff;
        gz.push_back((unsigned char)(nl & 0xff));
        gz.push_back((unsigned char)((nl >> 8) & 0xff));
        gz.insert(gz.end(), p.begin() + off, p.begin() + off + n);
        off += n;
    }
    unsigned isz = (unsigned)p.size();
    gz.push_back(0); gz.push_back(0); gz.push_back(0); gz.push_back(0);
    gz.push_back((unsigned char)isz); gz.push_back((unsigned char)(isz >> 8));
    gz.push_back((unsigned char)(isz >> 16)); gz.push_back((unsigned char)(isz >> 24));
    char path[1024];
    snprintf(path, sizeof(path), "%s/level.dat", world_dir);
    FILE *f = fopen(path, "wb");
    assert(f);
    assert(fwrite(gz.data(), 1, gz.size(), f) == gz.size());
    fclose(f);
}

static bool space_ok(const char *, long long *out) { *out = 1LL << 40; return true; }
static bool space_low(const char *, long long *out) { *out = 10; return true; }
static bool space_fail(const char *, long long *out) { *out = -1; return false; }

struct ProgressCtx { int calls; long long last_done; };
static void progress_cb(void *p, const WorldProgress *pr) {
    ProgressCtx *c = (ProgressCtx *)p;
    c->calls++;
    c->last_done = pr->done_bytes;
}
struct CancelCtx { int calls; bool cancel_now; };
static bool cancel_cb(void *p) {
    CancelCtx *c = (CancelCtx *)p;
    c->calls++;
    return c->cancel_now;
}

static void write_u64le(unsigned char *p, unsigned long long v) {
    for (int i = 0; i < 8; i++) p[i] = (unsigned char)(v >> (i * 8));
}

int main(void) {
    // PS4 statfs parser (synthetic 472-byte FreeBSD-9 buffer).
    unsigned char sbuf[472];
    memset(sbuf, 0, sizeof(sbuf));
    write_u64le(sbuf + 16, 4096);
    write_u64le(sbuf + 32, 1000);
    write_u64le(sbuf + 48, 500);
    long long free_b = -1;
    assert(tessel_parse_ps4_statfs(sbuf, sizeof(sbuf), &free_b));
    assert(free_b == 500LL * 4096LL);
    write_u64le(sbuf + 48, (unsigned long long)-1);
    assert(tessel_parse_ps4_statfs(sbuf, sizeof(sbuf), &free_b) && free_b == 0);
    write_u64le(sbuf + 48, 500);
    write_u64le(sbuf + 32, 0);
    assert(!tessel_parse_ps4_statfs(sbuf, sizeof(sbuf), &free_b));
    write_u64le(sbuf + 32, 1000000000000ULL);
    write_u64le(sbuf + 16, 1ULL << 20);
    write_u64le(sbuf + 48, 1000000000000ULL);
    assert(tessel_parse_ps4_statfs(sbuf, sizeof(sbuf), &free_b) && free_b > 0);
    assert(!tessel_parse_ps4_statfs(sbuf, 55, &free_b));
    assert(!tessel_parse_ps4_statfs(NULL, sizeof(sbuf), &free_b));
    // Host stub query on /tmp.
    long long host_free = -1;
    assert(tessel_disk_free_bytes("/tmp", &host_free) && host_free >= 0);
    assert(!tessel_disk_free_bytes("/tmp/tessel_no_such_path_xyz", &host_free));
    assert(!tessel_disk_free_bytes(NULL, &host_free));

    // Validators / manifest / timestamp helpers.
    assert(worlds_valid_folder_name("World One"));
    assert(worlds_valid_folder_name("World %20"));
    assert(!worlds_valid_folder_name(""));
    assert(!worlds_valid_folder_name("."));
    assert(!worlds_valid_folder_name(".."));
    assert(!worlds_valid_folder_name(".hidden"));
    assert(!worlds_valid_folder_name("a/b"));
    assert(!worlds_valid_folder_name("a\\b"));
    assert(!worlds_valid_folder_name("bad\nname"));
    char longname[WORLD_FOLDER_MAX + 8];
    memset(longname, 'a', sizeof(longname));
    longname[WORLD_FOLDER_MAX] = '\0';
    assert(!worlds_valid_folder_name(longname));
    assert(worlds_valid_backup_id("20231114-221320"));
    assert(worlds_valid_backup_id("20231114-221320-01"));
    assert(!worlds_valid_backup_id("20231114-221320-1"));
    assert(!worlds_valid_backup_id("../20231114-221320"));
    assert(!worlds_valid_backup_id("20231114-221320-000"));
    assert(!worlds_valid_backup_id(""));

    char enc[256], dec[256];
    worlds_manifest_encode("A b%2F/\n", enc, sizeof(enc));
    assert(worlds_manifest_decode(enc, dec, sizeof(dec)));
    assert(strcmp(dec, "A b%2F/\n") == 0);
    assert(!worlds_manifest_decode("bad%2", dec, sizeof(dec)));
    assert(!worlds_manifest_decode("%00", dec, sizeof(dec)));
    char small[2];
    assert(!worlds_manifest_decode("ab", small, sizeof(small)));

    char ts[32];
    assert(worlds_format_utc_timestamp(1700000000LL, ts, sizeof(ts)));
    assert(strcmp(ts, "20231114-221320") == 0);
    assert(worlds_format_utc_timestamp(0, ts, sizeof(ts)));
    assert(strcmp(ts, "19700101-000000") == 0);
    worlds_format_utc_datetime(1700000000LL, ts, sizeof(ts));
    assert(strcmp(ts, "2023-11-14 22:13") == 0);
    worlds_format_utc_datetime(0, ts, sizeof(ts));
    assert(strcmp(ts, "Unknown") == 0);

    char root[] = "/tmp/tessel_worlds_test_XXXXXX";
    assert(mkdtemp(root) != NULL);
    char game[512], saves[600], backups[600], external[600];
    snprintf(game, sizeof(game), "%s/game", root);
    snprintf(saves, sizeof(saves), "%s/saves", game);
    snprintf(backups, sizeof(backups), "%s/backups", root);
    snprintf(external, sizeof(external), "%s/external", root);
    mkdir_p(saves);
    mkdir_p(backups);
    mkdir_p(external);
    write_file((std::string(external) + "/keep.txt").c_str(), "KEEP");

    // World fixtures.
    char alpha[600], beta[600], percent[600], hidden[600], region[700];
    snprintf(alpha, sizeof(alpha), "%s/Alpha", saves);
    snprintf(beta, sizeof(beta), "%s/Beta", saves);
    snprintf(percent, sizeof(percent), "%s/World %%20", saves);
    snprintf(hidden, sizeof(hidden), "%s/.hidden", saves);
    mkdir_p(alpha); mkdir_p(beta); mkdir_p(percent); mkdir_p(hidden);
    write_level_dat(alpha, "My Alpha", 1700000000000LL);
    snprintf(region, sizeof(region), "%s/region", alpha);
    mkdir_p(region);
    write_file((std::string(region) + "/r.0.0.mca").c_str(), "1234567890");
    write_file((std::string(alpha) + "/session.lock").c_str(), "x");
    write_file((std::string(alpha) + "/extra.txt").c_str(), "extra");
    // Larger than the 64 KiB copy chunk to exercise heap-buffered copying.
    std::string big_payload(150000, 'A');
    big_payload[0] = 'S';
    big_payload[big_payload.size() - 1] = 'E';
    write_file((std::string(alpha) + "/large.bin").c_str(), big_payload.c_str());
    write_file((std::string(beta) + "/data.bin").c_str(), "12345");
    write_file((std::string(percent) + "/level.dat").c_str(), "not gzip");
    write_file((std::string(saves) + "/notadir").c_str(), "x");
    char linkw[700];
    snprintf(linkw, sizeof(linkw), "%s/Link", saves);
    assert(symlink("Alpha", linkw) == 0);

    WorldList wl;
    memset(&wl, 0x7f, sizeof(wl));
    assert(worlds_list(game, &wl) == 3);
    assert(strcmp(wl.items[0].folder, "Alpha") == 0);
    assert(strcmp(wl.items[0].display_name, "My Alpha") == 0);
    assert(wl.items[0].last_played_ms == 1700000000000LL);
    assert(wl.items[0].size_bytes >= 12 + 1 + 5);
    assert(strcmp(wl.items[1].folder, "Beta") == 0);
    assert(strcmp(wl.items[1].display_name, "Beta") == 0);
    assert(wl.items[1].last_played_ms == 0);
    assert(wl.items[1].size_bytes == 5);
    assert(strcmp(wl.items[2].folder, "World %20") == 0);
    assert(strcmp(wl.items[2].display_name, "World %20") == 0);
    assert(wl.items[2].last_played_ms == 0);
    assert(worlds_list("/tmp/tessel_worlds_no_such_game", &wl) == 0);
    assert(worlds_list(NULL, &wl) == 0);

    // Path builders reject traversal.
    char out[1024];
    assert(worlds_world_dir(game, "Alpha", out, sizeof(out)));
    assert(strstr(out, "/game/saves/Alpha") != NULL);
    assert(!worlds_world_dir(game, "../Alpha", out, sizeof(out)));
    assert(!worlds_world_dir(game, "a/b", out, sizeof(out)));
    assert(!worlds_world_dir(NULL, "Alpha", out, sizeof(out)));
    assert(worlds_backup_dir(backups, "20231114-221320", out, sizeof(out)));
    assert(!worlds_backup_dir(backups, "../x", out, sizeof(out)));
    assert(worlds_backup_root_default(out, sizeof(out)));
    assert(strcmp(out, "/data/tessel/backups") == 0);

    // Preflight result table.
    long long free_out = -1;
    assert(worlds_backup_preflight(backups, 100, space_ok, &free_out) == WORLD_SPACE_OK);
    assert(worlds_backup_preflight(backups, 100, space_low, &free_out) == WORLD_SPACE_INSUFFICIENT);
    assert(worlds_backup_preflight(backups, 100, space_fail, &free_out) == WORLD_SPACE_UNKNOWN);
    assert(worlds_backup_preflight(backups, 100, NULL, &free_out) == WORLD_SPACE_UNKNOWN);
    assert(worlds_backup_preflight(NULL, 100, space_ok, &free_out) == WORLD_SPACE_UNKNOWN);

    // Backup create/list.
    char err[192] = "";
    char id[WORLD_BACKUP_ID_MAX] = "";
    ProgressCtx pctx = {0, 0};
    assert(worlds_backup_create(game, "Alpha", "Profile A", backups,
                                1700000000LL, space_ok, id, sizeof(id), err,
                                sizeof(err), progress_cb, &pctx, NULL, NULL));
    assert(strcmp(id, "20231114-221320") == 0);
    assert(pctx.calls > 0);
    std::string b1 = std::string(backups) + "/" + id + "/world/region/r.0.0.mca";
    assert(read_file(b1.c_str()) == "1234567890");
    assert(read_file((std::string(backups) + "/" + id + "/world/extra.txt").c_str()) == "extra");
    std::string copied_big = read_file((std::string(backups) + "/" + id + "/world/large.bin").c_str());
    assert(copied_big == big_payload);
    WorldBackupList bl;
    memset(&bl, 0x7f, sizeof(bl));
    assert(worlds_list_backups(backups, "Alpha", &bl) == 1);
    assert(strcmp(bl.items[0].id, "20231114-221320") == 0);
    assert(strcmp(bl.items[0].profile, "Profile A") == 0);
    assert(strcmp(bl.items[0].display_name, "My Alpha") == 0);
    assert(bl.items[0].created_unix == 1700000000LL);
    assert(bl.items[0].size_bytes >= 18);
    assert(worlds_list_backups(backups, "Beta", &bl) == 0);
    assert(worlds_list_backups(backups, "../x", &bl) == 0);

    // Second backup in same second gets a suffix; newest first.
    assert(worlds_backup_create(game, "Alpha", "Profile A", backups,
                                1700000000LL, space_ok, id, sizeof(id), err,
                                sizeof(err), NULL, NULL, NULL, NULL));
    assert(strcmp(id, "20231114-221320-01") == 0);
    assert(worlds_list_backups(backups, "Alpha", &bl) == 2);
    assert(strcmp(bl.items[0].id, "20231114-221320-01") == 0);
    assert(strcmp(bl.items[1].id, "20231114-221320") == 0);

    // Insufficient space and cancellation leave no new backup/staging dirs.
    assert(!worlds_backup_create(game, "Alpha", "Profile A", backups,
                                 1700000001LL, space_low, id, sizeof(id), err,
                                 sizeof(err), NULL, NULL, NULL, NULL));
    assert(strstr(err, "space") != NULL);
    CancelCtx cctx = {0, true};
    assert(!worlds_backup_create(game, "Alpha", "Profile A", backups,
                                 1700000002LL, space_ok, id, sizeof(id), err,
                                 sizeof(err), NULL, NULL, cancel_cb, &cctx));
    assert(cctx.calls > 0);
    assert(strstr(err, "cancel") != NULL);
    assert(worlds_list_backups(backups, "Alpha", &bl) == 2);
    {
        DIR *d = opendir(backups);
        assert(d);
        int dirs = 0;
        struct dirent *e;
        while ((e = readdir(d)) != NULL) {
            if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
            assert(strncmp(e->d_name, ".tessel-", 8) != 0);
            dirs++;
        }
        closedir(d);
        assert(dirs == 2);
    }

    // Unknown free space is allowed (staged copy is ENOSPC-safe).
    assert(worlds_backup_create(game, "Alpha", "Profile A", backups,
                                1700000005LL, space_fail, id, sizeof(id), err,
                                sizeof(err), NULL, NULL, NULL, NULL));
    assert(strcmp(id, "20231114-221325") == 0);
    assert(worlds_list_backups(backups, "Alpha", &bl) == 3);

    // Percent/space world name manifest round-trip.
    assert(worlds_backup_create(game, "World %20", "Odd Profile", backups,
                                1700000010LL, space_ok, id, sizeof(id), err,
                                sizeof(err), NULL, NULL, NULL, NULL));
    assert(strcmp(id, "20231114-221330") == 0);
    assert(worlds_list_backups(backups, "World %20", &bl) == 1);
    assert(strcmp(bl.items[0].profile, "Odd Profile") == 0);
    assert(strcmp(bl.items[0].world_folder, "World %20") == 0);

    // Restore replaces the world folder and drops post-backup files.
    std::string regfile = std::string(region) + "/r.0.0.mca";
    write_file(regfile.c_str(), "MODIFIED");
    write_file((std::string(alpha) + "/new.txt").c_str(), "new");
    assert(!worlds_backup_restore(game, "Alpha", backups, "20231114-221320",
                                  space_low, err, sizeof(err), NULL, NULL, NULL, NULL));
    assert(read_file(regfile.c_str()) == "MODIFIED");
    assert(worlds_backup_restore(game, "Alpha", backups, "20231114-221320",
                                 space_ok, err, sizeof(err), NULL, NULL, NULL, NULL));
    assert(read_file(regfile.c_str()) == "1234567890");
    assert(access((std::string(alpha) + "/new.txt").c_str(), F_OK) != 0);
    assert(access((std::string(alpha) + "/extra.txt").c_str(), F_OK) == 0);
    // Backup itself still exists after restore.
    assert(worlds_list_backups(backups, "Alpha", &bl) == 3);
    // Mismatched world folder and traversal/invalid IDs fail without changes.
    assert(!worlds_backup_restore(game, "Beta", backups, "20231114-221320",
                                  space_ok, err, sizeof(err), NULL, NULL, NULL, NULL));
    assert(read_file((std::string(beta) + "/data.bin").c_str()) == "12345");
    assert(!worlds_backup_restore(game, "Alpha", backups, "../evil",
                                  space_ok, err, sizeof(err), NULL, NULL, NULL, NULL));
    assert(!worlds_backup_restore(game, "Alpha", backups, "20231114-000000",
                                  space_ok, err, sizeof(err), NULL, NULL, NULL, NULL));

    // Restore refuses a symlink world path and leaves the target untouched.
    char game_sym[600], saves_sym[700], symworld[800];
    snprintf(game_sym, sizeof(game_sym), "%s/game_sym", root);
    snprintf(saves_sym, sizeof(saves_sym), "%s/saves", game_sym);
    snprintf(symworld, sizeof(symworld), "%s/Sym", saves_sym);
    mkdir_p(saves_sym);
    mkdir_p(symworld);
    write_file((std::string(symworld) + "/file.txt").c_str(), "orig");
    assert(worlds_backup_create(game_sym, "Sym", "P", backups, 1700000020LL,
                                space_ok, id, sizeof(id), err, sizeof(err),
                                NULL, NULL, NULL, NULL));
    assert(remove((std::string(symworld) + "/file.txt").c_str()) == 0);
    assert(rmdir(symworld) == 0);
    assert(symlink(external, symworld) == 0);
    assert(!worlds_backup_restore(game_sym, "Sym", backups, id, space_ok,
                                  err, sizeof(err), NULL, NULL, NULL, NULL));
    assert(read_file((std::string(external) + "/keep.txt").c_str()) == "KEEP");
    assert(unlink(symworld) == 0);

    // Corrupt/missing manifest backups are ignored by listing and cannot restore.
    char badb[800];
    snprintf(badb, sizeof(badb), "%s/20231114-235959", backups);
    mkdir_p(badb);
    mkdir_p((std::string(badb) + "/world").c_str());
    assert(worlds_list_backups(backups, "Alpha", &bl) == 3);
    assert(!worlds_backup_restore(game, "Alpha", backups, "20231114-235959",
                                  space_ok, err, sizeof(err), NULL, NULL, NULL, NULL));

    // Delete: recursive, no symlink following, refuses traversal/symlink roots.
    char victim[700], victim_sub[800];
    snprintf(victim, sizeof(victim), "%s/Victim", saves);
    snprintf(victim_sub, sizeof(victim_sub), "%s/sub", victim);
    mkdir_p(victim_sub);
    write_file((std::string(victim_sub) + "/f.bin").c_str(), "abc");
    char escape[800];
    snprintf(escape, sizeof(escape), "%s/escape", victim);
    assert(symlink((std::string(external) + "/keep.txt").c_str(), escape) == 0);
    ProgressCtx dctx = {0, 0};
    assert(worlds_delete(game, "Victim", err, sizeof(err), progress_cb, &dctx,
                         NULL, NULL));
    assert(access(victim, F_OK) != 0);
    assert(read_file((std::string(external) + "/keep.txt").c_str()) == "KEEP");
    assert(dctx.calls > 0);
    assert(!worlds_delete(game, "../Alpha", err, sizeof(err), NULL, NULL, NULL, NULL));
    assert(!worlds_delete(game, "notadir", err, sizeof(err), NULL, NULL, NULL, NULL));
    char symdelete[700];
    snprintf(symdelete, sizeof(symdelete), "%s/SymDel", saves);
    assert(symlink(external, symdelete) == 0);
    assert(!worlds_delete(game, "SymDel", err, sizeof(err), NULL, NULL, NULL, NULL));
    assert(read_file((std::string(external) + "/keep.txt").c_str()) == "KEEP");
    assert(unlink(symdelete) == 0);
    // Other worlds and backups remain.
    assert(access(alpha, F_OK) == 0);
    assert(access(beta, F_OK) == 0);
    assert(worlds_list_backups(backups, "Alpha", &bl) == 3);

    char cmd[700];
    snprintf(cmd, sizeof(cmd), "rm -rf %s", root);
    assert(system(cmd) == 0);
    std::printf("worlds_test OK\n");
    return 0;
}
