#include "worlds.h"
#include "disk_space.h"
#include "fs_util.h"
#include "sha1.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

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

static void write_file_data(const char *path, const std::string &data) {
    FILE *f = fopen(path, "wb");
    assert(f);
    if (!data.empty()) assert(fwrite(data.data(), 1, data.size(), f) == data.size());
    fclose(f);
}

static void write_file(const char *path, const char *data) {
    write_file_data(path, std::string(data ? data : ""));
}

static std::string read_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return "";
    std::string s;
    char buf[1024];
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

static long long g_fixed_free = 0;
static bool space_fixed(const char *, long long *out) {
    *out = g_fixed_free;
    return true;
}

static int g_seq_calls = 0;
static int g_seq_high_calls = 0;
static long long g_seq_high = 1LL << 40;
static long long g_seq_low = 10;
static bool space_seq(const char *, long long *out) {
    g_seq_calls++;
    *out = g_seq_calls <= g_seq_high_calls ? g_seq_high : g_seq_low;
    return true;
}

static std::string sha1_hex_string(const std::string &data) {
    Sha1 c;
    sha1_init(&c);
    sha1_update(&c, data.data(), data.size());
    uint8_t d[20];
    sha1_final(&c, d);
    static const char hx[] = "0123456789abcdef";
    std::string out;
    for (int i = 0; i < 20; i++) {
        out.push_back(hx[d[i] >> 4]);
        out.push_back(hx[d[i] & 15]);
    }
    return out;
}

static long long tree_bytes(const char *path) {
    struct stat st;
    if (stat(path, &st) != 0) return 0;
    if (S_ISREG(st.st_mode)) return (long long)st.st_size;
    if (!S_ISDIR(st.st_mode)) return 0;
    long long total = 0;
    DIR *d = opendir(path);
    if (!d) return 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
        std::string full(path);
        full += '/';
        full += e->d_name;
        total += tree_bytes(full.c_str());
    }
    closedir(d);
    return total;
}

static void count_backup_staging(const char *root, int *regular, int *staging) {
    *regular = 0;
    *staging = 0;
    DIR *d = opendir(root);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
        if (strncmp(e->d_name, ".tessel-", 8) == 0) (*staging)++;
        else (*regular)++;
    }
    closedir(d);
}

static void replace_manifest_tree_hash(const char *manifest_path,
                                       const std::string &new_hash) {
    std::string s = read_file(manifest_path);
    size_t pos = s.find("tree_sha1=");
    assert(pos != std::string::npos);
    size_t start = pos + 10;
    size_t nl = s.find('\n', start);
    assert(nl != std::string::npos && nl - start == 40);
    s.replace(start, 40, new_hash);
    write_file_data(manifest_path, s);
}

struct ProgressCtx {
    int calls;
    long long last_done;
    bool stages[16];
    int last_stage;
    struct CancelCtx *cancel;
    int cancel_on_stage;
};
struct CancelCtx {
    int calls;
    bool cancel_now;
};
static void progress_cb(void *p, const WorldProgress *pr) {
    ProgressCtx *c = (ProgressCtx *)p;
    c->calls++;
    c->last_done = pr->done_bytes;
    c->last_stage = pr->stage;
    if (pr->stage >= 0 && pr->stage < 16) c->stages[pr->stage] = true;
    if (c->cancel && c->cancel_on_stage >= 0 &&
        pr->stage == c->cancel_on_stage && pr->done_files > 0)
        c->cancel->cancel_now = true;
}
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
    std::string big_payload(150000, 'A');
    big_payload[0] = 'S';
    big_payload[big_payload.size() - 1] = 'E';
    write_file_data((std::string(alpha) + "/large.bin").c_str(), big_payload);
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
    assert(strcmp(wl.items[2].folder, "World %20") == 0);
    assert(worlds_list("/tmp/tessel_worlds_no_such_game", &wl) == 0);
    assert(worlds_list(NULL, &wl) == 0);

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

    long long free_out = -1;
    assert(worlds_backup_preflight(backups, 100, space_ok, &free_out) == WORLD_SPACE_OK);
    assert(worlds_backup_preflight(backups, 100, space_low, &free_out) == WORLD_SPACE_INSUFFICIENT);
    assert(worlds_backup_preflight(backups, 100, space_fail, &free_out) == WORLD_SPACE_UNKNOWN);
    assert(worlds_backup_preflight(backups, 100, NULL, &free_out) == WORLD_SPACE_UNKNOWN);
    assert(worlds_backup_preflight(NULL, 100, space_ok, &free_out) == WORLD_SPACE_UNKNOWN);

    // Backup create v2 manifest + sidecar.
    char err[192] = "";
    char id[WORLD_BACKUP_ID_MAX] = "";
    ProgressCtx pctx;
    memset(&pctx, 0, sizeof(pctx));
    pctx.cancel_on_stage = -1;
    assert(worlds_backup_create(game, "Alpha", "Profile A", backups,
                                1700000000LL, space_ok, id, sizeof(id), err,
                                sizeof(err), progress_cb, &pctx, NULL, NULL));
    assert(strcmp(id, "20231114-221320") == 0);
    assert(pctx.calls > 0);
    assert(pctx.stages[WORLD_STAGE_MEASURE] && pctx.stages[WORLD_STAGE_COPY]);
    std::string b1dir = std::string(backups) + "/" + id;
    std::string manifest = read_file((b1dir + "/manifest.txt").c_str());
    assert(manifest.find("version=2\n") != std::string::npos);
    assert(manifest.find("world=Alpha\n") != std::string::npos);
    assert(manifest.find("origin=manual\n") != std::string::npos);
    std::string sidecar = read_file((b1dir + "/files.sha1").c_str());
    assert(sidecar.find("tessel-world-files=1\n") == 0);
    assert(sidecar.back() == '\n');
    size_t tpos = manifest.find("tree_sha1=");
    assert(tpos != std::string::npos);
    std::string tree_hash = manifest.substr(tpos + 10, 40);
    assert(tree_hash == sha1_hex_string(sidecar));
    assert(manifest.find("bytes=" + std::to_string(tree_bytes((b1dir + "/world").c_str())) + "\n") !=
           std::string::npos);
    assert(manifest.find("files=5\n") != std::string::npos);
    // Every sidecar line has a matching copied file and digest; paths sorted.
    size_t lstart = sidecar.find('\n') + 1;
    std::string prev_key;
    int line_count = 0;
    while (lstart < sidecar.size()) {
        size_t nl = sidecar.find('\n', lstart);
        assert(nl != std::string::npos);
        std::string line = sidecar.substr(lstart, nl - lstart);
        assert(line.size() > 44);
        std::string hex = line.substr(0, 40);
        size_t sp2 = line.find(' ', 41);
        assert(sp2 != std::string::npos);
        long long sz = strtoll(line.substr(41, sp2 - 41).c_str(), NULL, 10);
        std::string key = line.substr(sp2 + 1);
        assert(prev_key.empty() || prev_key < key);
        prev_key = key;
        char decoded[1024];
        assert(worlds_manifest_decode(key.c_str(), decoded, sizeof(decoded)));
        std::string fpath = b1dir + "/world/" + decoded;
        std::string data = read_file(fpath.c_str());
        assert((long long)data.size() == sz);
        assert(sha1_hex_string(data) == hex);
        line_count++;
        lstart = nl + 1;
    }
    assert(line_count == 5);
    assert(read_file((b1dir + "/world/region/r.0.0.mca").c_str()) == "1234567890");
    assert(read_file((b1dir + "/world/extra.txt").c_str()) == "extra");
    assert(read_file((b1dir + "/world/large.bin").c_str()) == big_payload);

    WorldBackupList bl;
    memset(&bl, 0x7f, sizeof(bl));
    assert(worlds_list_backups(backups, "Alpha", &bl) == 1);
    assert(strcmp(bl.items[0].id, "20231114-221320") == 0);
    assert(strcmp(bl.items[0].profile, "Profile A") == 0);
    assert(strcmp(bl.items[0].display_name, "My Alpha") == 0);
    assert(bl.items[0].created_unix == 1700000000LL);
    assert(bl.items[0].manifest_version == 2);
    assert(bl.items[0].has_hashes && !bl.items[0].legacy);
    assert(bl.items[0].origin == WORLD_BACKUP_ORIGIN_MANUAL);
    assert(worlds_list_backups(backups, "Beta", &bl) == 0);
    assert(worlds_list_backups(backups, "../x", &bl) == 0);

    // Same-second collision suffix; newest first.
    assert(worlds_backup_create(game, "Alpha", "Profile A", backups,
                                1700000000LL, space_ok, id, sizeof(id), err,
                                sizeof(err), NULL, NULL, NULL, NULL));
    assert(strcmp(id, "20231114-221320-01") == 0);
    assert(worlds_list_backups(backups, "Alpha", &bl) == 2);
    assert(strcmp(bl.items[0].id, "20231114-221320-01") == 0);

    // Insufficient space and cancellation leave no new backup/staging dirs.
    assert(!worlds_backup_create(game, "Alpha", "Profile A", backups,
                                 1700000001LL, space_low, id, sizeof(id), err,
                                 sizeof(err), NULL, NULL, NULL, NULL));
    assert(strstr(err, "space") != NULL);
    CancelCtx cctx = {0, true};
    ProgressCtx cc;
    memset(&cc, 0, sizeof(cc));
    cc.cancel_on_stage = -1;
    assert(!worlds_backup_create(game, "Alpha", "Profile A", backups,
                                 1700000002LL, space_ok, id, sizeof(id), err,
                                 sizeof(err), progress_cb, &cc, cancel_cb, &cctx));
    assert(cctx.calls > 0);
    assert(strstr(err, "cancel") != NULL);
    assert(worlds_list_backups(backups, "Alpha", &bl) == 2);
    {
        int regular = 0, staging = 0;
        count_backup_staging(backups, &regular, &staging);
        assert(regular == 2 && staging == 0);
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

    // Give Alpha sentinel content we must never lose on rejected restores.
    std::string regfile = std::string(region) + "/r.0.0.mca";
    write_file(regfile.c_str(), "MODIFIED");
    write_file((std::string(alpha) + "/new.txt").c_str(), "new");

    // Helper to create a valid Alpha backup at a timestamp then tamper it.
    auto make_backup = [&](long long when, char *out_id, size_t out_sz) {
        char e[192] = "";
        assert(worlds_backup_create(game, "Alpha", "Profile A", backups, when,
                                    space_ok, out_id, out_sz, e, sizeof(e), NULL,
                                    NULL, NULL, NULL));
    };
    auto restore_fail = [&](const char *bid, const char *needle) {
        char e[192] = "";
        char sid[WORLD_BACKUP_ID_MAX] = "";
        bool legacy = false;
        ProgressCtx pc;
        memset(&pc, 0, sizeof(pc));
        pc.cancel_on_stage = -1;
        bool ok = worlds_backup_restore(game, "Alpha", "Profile A", backups, bid,
                                        1700001000LL, space_ok, sid, sizeof(sid),
                                        &legacy, e, sizeof(e), progress_cb, &pc,
                                        NULL, NULL);
        assert(!ok);
        if (needle) assert(strstr(e, needle) != NULL);
        assert(read_file(regfile.c_str()) == "MODIFIED");
        assert(read_file((std::string(alpha) + "/new.txt").c_str()) == "new");
        return std::string(e);
    };

    // Same-size content tamper: per-file checksum mismatch.
    {
        char tamper_id[WORLD_BACKUP_ID_MAX] = "";
        make_backup(1700000100LL, tamper_id, sizeof(tamper_id));
        std::string p = std::string(backups) + "/" + tamper_id + "/world/extra.txt";
        write_file(p.c_str(), "EXTRA");
        restore_fail(tamper_id, "checksum");
        char sid[WORLD_BACKUP_ID_MAX] = "";
        bool legacy = false;
        char e[192] = "";
        assert(!worlds_backup_restore(game, "Alpha", "Profile A", backups,
                                      tamper_id, 1700001001LL, space_ok, sid,
                                      sizeof(sid), &legacy, e, sizeof(e), NULL,
                                      NULL, NULL, NULL));
        assert(sid[0] == '\0');
    }
    // Extra file and missing file and size change.
    {
        char bid[WORLD_BACKUP_ID_MAX] = "";
        make_backup(1700000101LL, bid, sizeof(bid));
        write_file((std::string(backups) + "/" + bid + "/world/extra2.txt").c_str(), "x");
        restore_fail(bid, "verification failed");
    }
    {
        char bid[WORLD_BACKUP_ID_MAX] = "";
        make_backup(1700000102LL, bid, sizeof(bid));
        unlink((std::string(backups) + "/" + bid + "/world/extra.txt").c_str());
        restore_fail(bid, "verification failed");
    }
    {
        char bid[WORLD_BACKUP_ID_MAX] = "";
        make_backup(1700000103LL, bid, sizeof(bid));
        std::string p = std::string(backups) + "/" + bid + "/world/extra.txt";
        write_file(p.c_str(), "extra-longer");
        restore_fail(bid, "size");
    }
    // Per-file tamper with matching tree_sha1 proves hash check, not just
    // manifest binding.
    {
        char bid[WORLD_BACKUP_ID_MAX] = "";
        make_backup(1700000104LL, bid, sizeof(bid));
        std::string sp = std::string(backups) + "/" + bid + "/files.sha1";
        std::string sc = read_file(sp.c_str());
        size_t pos = sc.find('\n') + 1;
        assert(pos < sc.size());
        sc[pos] = (sc[pos] == '0') ? '1' : '0';
        write_file_data(sp.c_str(), sc);
        replace_manifest_tree_hash(
            (std::string(backups) + "/" + bid + "/manifest.txt").c_str(),
            sha1_hex_string(sc));
        restore_fail(bid, "checksum");
    }
    // Truncated sidecar / bad manifest / missing sidecar / symlink sidecar.
    {
        char bid[WORLD_BACKUP_ID_MAX] = "";
        make_backup(1700000105LL, bid, sizeof(bid));
        std::string sp = std::string(backups) + "/" + bid + "/files.sha1";
        std::string sc = read_file(sp.c_str());
        write_file_data(sp.c_str(), sc.substr(0, sc.size() - 3));
        restore_fail(bid, "corrupt");
        assert(worlds_list_backups(backups, "Alpha", &bl) > 0);
        bool found = false;
        for (int i = 0; i < bl.count; i++)
            if (strcmp(bl.items[i].id, bid) == 0) found = true;
        assert(found); // structural quick check passes; restore rejects fully
    }
    {
        char bid[WORLD_BACKUP_ID_MAX] = "";
        make_backup(1700000106LL, bid, sizeof(bid));
        std::string mp = std::string(backups) + "/" + bid + "/manifest.txt";
        std::string m = read_file(mp.c_str());
        size_t pos = m.find("tree_sha1=");
        assert(pos != std::string::npos);
        size_t nl = m.find('\n', pos);
        m.erase(pos, nl - pos + 1);
        write_file_data(mp.c_str(), m);
        restore_fail(bid, "manifest");
        assert(worlds_list_backups(backups, "Alpha", &bl) > 0);
        for (int i = 0; i < bl.count; i++) assert(strcmp(bl.items[i].id, bid) != 0);
    }
    {
        char bid[WORLD_BACKUP_ID_MAX] = "";
        make_backup(1700000107LL, bid, sizeof(bid));
        std::string sp = std::string(backups) + "/" + bid + "/files.sha1";
        unlink(sp.c_str());
        restore_fail(bid, "hash manifest");
        assert(worlds_list_backups(backups, "Alpha", &bl) > 0);
        for (int i = 0; i < bl.count; i++) assert(strcmp(bl.items[i].id, bid) != 0);
    }
    {
        char bid[WORLD_BACKUP_ID_MAX] = "";
        make_backup(1700000108LL, bid, sizeof(bid));
        std::string sp = std::string(backups) + "/" + bid + "/files.sha1";
        std::string outside = std::string(external) + "/moved.sha1";
        assert(rename(sp.c_str(), outside.c_str()) == 0);
        assert(symlink(outside.c_str(), sp.c_str()) == 0);
        restore_fail(bid, "hash manifest");
    }
    // Malformed path entry (traversal) with a matching tree_sha1.
    {
        char bid[WORLD_BACKUP_ID_MAX] = "";
        make_backup(1700000109LL, bid, sizeof(bid));
        std::string sp = std::string(backups) + "/" + bid + "/files.sha1";
        std::string sc = read_file(sp.c_str());
        size_t nl1 = sc.find('\n');
        size_t nl2 = sc.find('\n', nl1 + 1);
        assert(nl2 != std::string::npos);
        std::string line = sc.substr(nl1 + 1, nl2 - nl1 - 1);
        size_t sp2 = line.find(' ', 41);
        assert(sp2 != std::string::npos);
        line = line.substr(0, sp2 + 1) + "%2e%2e%2Fevil";
        sc = sc.substr(0, nl1 + 1) + line + sc.substr(nl2);
        write_file_data(sp.c_str(), sc);
        replace_manifest_tree_hash(
            (std::string(backups) + "/" + bid + "/manifest.txt").c_str(),
            sha1_hex_string(sc));
        restore_fail(bid, "hash manifest");
    }
    // Symlink inside payload is rejected strictly.
    {
        char bid[WORLD_BACKUP_ID_MAX] = "";
        make_backup(1700000110LL, bid, sizeof(bid));
        assert(symlink((std::string(external) + "/keep.txt").c_str(),
                       (std::string(backups) + "/" + bid + "/world/link.txt").c_str()) == 0);
        restore_fail(bid, "symlink");
    }

    // Oversized sidecar is rejected by listing and restore.
    {
        char bid[WORLD_BACKUP_ID_MAX] = "";
        make_backup(1700000111LL, bid, sizeof(bid));
        std::string sp = std::string(backups) + "/" + bid + "/files.sha1";
        int fd = open(sp.c_str(), O_WRONLY);
        assert(fd >= 0);
        assert(ftruncate(fd, (off_t)WORLD_BACKUP_SIDECAR_MAX + 1) == 0);
        close(fd);
        restore_fail(bid, "hash manifest");
        assert(worlds_list_backups(backups, "Alpha", &bl) > 0);
        for (int i = 0; i < bl.count; i++) assert(strcmp(bl.items[i].id, bid) != 0);
    }

    // Restore still exists untouched target on every previous failure and no
    // staging directories were left behind.
    {
        char staging_parent[700];
        snprintf(staging_parent, sizeof(staging_parent), "%s", saves);
        DIR *d = opendir(staging_parent);
        assert(d);
        struct dirent *e;
        while ((e = readdir(d)) != NULL)
            assert(strncmp(e->d_name, ".tessel-", 8) != 0);
        closedir(d);
    }

    // Legacy v1 backup: listed legacy, restore unverified with warning + safety.
    char legacy_backup[800], legacy_world[800];
    snprintf(legacy_backup, sizeof(legacy_backup), "%s/20231114-230000", backups);
    snprintf(legacy_world, sizeof(legacy_world), "%s/Legacy", saves);
    mkdir_p(legacy_world);
    write_file((std::string(legacy_world) + "/current.txt").c_str(), "current");
    mkdir_p((std::string(legacy_backup) + "/world").c_str());
    write_file((std::string(legacy_backup) + "/world/data.bin").c_str(), "legacy-data");
    write_file((std::string(legacy_backup) + "/manifest.txt").c_str(),
               "version=1\nworld=Legacy\ndisplay=Legacy\nprofile=P\n"
               "created=1700000000\nbytes=11\nfiles=1\n");
    assert(worlds_list_backups(backups, "Legacy", &bl) == 1);
    assert(bl.items[0].manifest_version == 1);
    assert(bl.items[0].legacy && !bl.items[0].has_hashes);
    {
        char sid[WORLD_BACKUP_ID_MAX] = "";
        char e[192] = "";
        bool legacy = false;
        ProgressCtx pc;
        memset(&pc, 0, sizeof(pc));
        pc.cancel_on_stage = -1;
        assert(worlds_backup_restore(game, "Legacy", "P", backups,
                                     "20231114-230000", 1700000200LL, space_ok,
                                     sid, sizeof(sid), &legacy, e, sizeof(e),
                                     progress_cb, &pc, NULL, NULL));
        assert(legacy);
        assert(sid[0] != '\0');
        assert(read_file((std::string(legacy_world) + "/data.bin").c_str()) == "legacy-data");
        assert(access((std::string(legacy_world) + "/current.txt").c_str(), F_OK) != 0);
        std::string sid_dir = std::string(backups) + "/" + sid;
        assert(read_file((sid_dir + "/world/current.txt").c_str()) == "current");
        std::string sm = read_file((sid_dir + "/manifest.txt").c_str());
        assert(sm.find("version=2\n") != std::string::npos);
        assert(sm.find("origin=safety-restore\n") != std::string::npos);
        assert(read_file((sid_dir + "/files.sha1").c_str()).find("tessel-world-files=1\n") == 0);
    }
    // Legacy backup with a symlink payload is still rejected strictly.
    {
        char lb[800];
        snprintf(lb, sizeof(lb), "%s/20231114-230001", backups);
        mkdir_p((std::string(lb) + "/world").c_str());
        write_file((std::string(lb) + "/manifest.txt").c_str(),
                   "version=1\nworld=LegacySym\ncreated=1700000000\nbytes=4\nfiles=1\n");
        write_file((std::string(lb) + "/world/a.txt").c_str(), "data");
        assert(symlink((std::string(external) + "/keep.txt").c_str(),
                       (std::string(lb) + "/world/link").c_str()) == 0);
        char e[192] = "";
        char sid[WORLD_BACKUP_ID_MAX] = "";
        bool legacy = false;
        assert(!worlds_backup_restore(game, "LegacySym", "P", backups,
                                      "20231114-230001", 1700000201LL, space_ok,
                                      sid, sizeof(sid), &legacy, e, sizeof(e),
                                      NULL, NULL, NULL, NULL));
        assert(strstr(e, "symlink") != NULL);
    }

    // Normal v2 restore: verifies, creates safety backup, replaces world.
    {
        char sid[WORLD_BACKUP_ID_MAX] = "";
        char e[192] = "";
        bool legacy = true;
        ProgressCtx pc;
        memset(&pc, 0, sizeof(pc));
        pc.cancel_on_stage = -1;
        assert(worlds_backup_restore(game, "Alpha", "Profile A", backups,
                                     "20231114-221320", 1700000300LL, space_ok,
                                     sid, sizeof(sid), &legacy, e, sizeof(e),
                                     progress_cb, &pc, NULL, NULL));
        assert(!legacy);
        assert(sid[0] != '\0');
        assert(pc.stages[WORLD_STAGE_VERIFY] &&
               pc.stages[WORLD_STAGE_SAFETY_BACKUP] &&
               pc.stages[WORLD_STAGE_SWAP]);
        assert(read_file(regfile.c_str()) == "1234567890");
        assert(access((std::string(alpha) + "/new.txt").c_str(), F_OK) != 0);
        assert(access((std::string(alpha) + "/extra.txt").c_str(), F_OK) == 0);
        // Restored dirs/files under the profile game folder use 0777/0666.
        unsigned short mds = 0;
        assert(tessel_lstat_mode(alpha, &mds) && (mds & 0777) == 0777);
        assert(tessel_lstat_mode(saves, &mds) && (mds & 0777) == 0777);
        std::string a_region = std::string(alpha) + "/region";
        assert(tessel_lstat_mode(a_region.c_str(), &mds) &&
               (mds & 0777) == 0777);
        assert(tessel_lstat_mode(regfile.c_str(), &mds) &&
               (mds & 0777) == 0666);
        std::string a_extra = std::string(alpha) + "/extra.txt";
        assert(tessel_lstat_mode(a_extra.c_str(), &mds) &&
               (mds & 0777) == 0666);
        // Backup itself still exists; safety backup has old sentinel content.
        assert(worlds_list_backups(backups, "Alpha", &bl) >= 4);
        std::string sid_dir = std::string(backups) + "/" + sid;
        // Backup tree outside profile game folders stays 0755/0644.
        assert(tessel_lstat_mode(sid_dir.c_str(), &mds) &&
               (mds & 0777) == 0755);
        std::string sid_world = sid_dir + "/world";
        assert(tessel_lstat_mode(sid_world.c_str(), &mds) &&
               (mds & 0777) == 0755);
        std::string sid_new = sid_world + "/new.txt";
        assert(tessel_lstat_mode(sid_new.c_str(), &mds) &&
               (mds & 0777) == 0644);
        assert(read_file((sid_dir + "/world/region/r.0.0.mca").c_str()) == "MODIFIED");
        assert(read_file((sid_dir + "/world/new.txt").c_str()) == "new");
        std::string sm = read_file((sid_dir + "/manifest.txt").c_str());
        assert(sm.find("origin=safety-restore\n") != std::string::npos);
        bool saw_safety = false;
        for (int i = 0; i < bl.count; i++)
            if (strcmp(bl.items[i].id, sid) == 0) {
                saw_safety = true;
                assert(bl.items[i].origin == WORLD_BACKUP_ORIGIN_SAFETY_RESTORE);
                assert(bl.items[i].has_hashes);
            }
        assert(saw_safety);
    }

    // Mismatched world folder and traversal/invalid IDs fail without changes.
    {
        char e[192] = "";
        char sid[WORLD_BACKUP_ID_MAX] = "";
        bool legacy = false;
        assert(!worlds_backup_restore(game, "Beta", "P", backups,
                                      "20231114-221320", 1700000301LL, space_ok,
                                      sid, sizeof(sid), &legacy, e, sizeof(e),
                                      NULL, NULL, NULL, NULL));
        assert(read_file((std::string(beta) + "/data.bin").c_str()) == "12345");
        assert(!worlds_backup_restore(game, "Alpha", "P", backups, "../evil",
                                      1700000301LL, space_ok, sid, sizeof(sid),
                                      &legacy, e, sizeof(e), NULL, NULL, NULL, NULL));
        assert(!worlds_backup_restore(game, "Alpha", "P", backups,
                                      "20231114-000000", 1700000301LL, space_ok,
                                      sid, sizeof(sid), &legacy, e, sizeof(e),
                                      NULL, NULL, NULL, NULL));
    }

    // Restore when the target world does not exist: no safety backup created.
    {
        char beta_backup_id[WORLD_BACKUP_ID_MAX] = "";
        char e[192] = "";
        assert(worlds_backup_create(game, "Beta", "P", backups, 1700000400LL,
                                    space_ok, beta_backup_id,
                                    sizeof(beta_backup_id), e, sizeof(e), NULL,
                                    NULL, NULL, NULL));
        char victim_beta[600];
        snprintf(victim_beta, sizeof(victim_beta), "%s/Beta", saves);
        char cmd[700];
        snprintf(cmd, sizeof(cmd), "rm -rf \"%s\"", victim_beta);
        assert(system(cmd) == 0);
        int before = worlds_list_backups(backups, "Beta", &bl);
        char sid[WORLD_BACKUP_ID_MAX] = "";
        bool legacy = true;
        assert(worlds_backup_restore(game, "Beta", "P", backups,
                                     beta_backup_id, 1700000401LL, space_ok,
                                     sid, sizeof(sid), &legacy, e, sizeof(e),
                                     NULL, NULL, NULL, NULL));
        assert(!legacy && sid[0] == '\0');
        assert(read_file((std::string(victim_beta) + "/data.bin").c_str()) == "12345");
        assert(worlds_list_backups(backups, "Beta", &bl) == before);
    }

    // Restore preflight must include payload + existing target + reserve.
    {
        char bid[WORLD_BACKUP_ID_MAX] = "";
        char e[192] = "";
        assert(worlds_backup_create(game, "Alpha", "Profile A", backups,
                                    1700000410LL, space_ok, bid, sizeof(bid), e,
                                    sizeof(e), NULL, NULL, NULL, NULL));
        long long payload_bytes = tree_bytes((std::string(backups) + "/" + bid + "/world").c_str());
        assert(payload_bytes > 0);
        // Allows payload-only + reserve but rejects payload+target+reserve.
        g_fixed_free = payload_bytes + WORLD_BACKUP_RESERVE_BYTES + 1;
        char sid[WORLD_BACKUP_ID_MAX] = "";
        bool legacy = false;
        assert(!worlds_backup_restore(game, "Alpha", "Profile A", backups, bid,
                                      1700000411LL, space_fixed, sid,
                                      sizeof(sid), &legacy, e, sizeof(e), NULL,
                                      NULL, NULL, NULL));
        assert(strstr(e, "space") != NULL);
        assert(sid[0] == '\0');
        assert(read_file(regfile.c_str()) == "1234567890");
    }
    // Safety backup failure after staging leaves world untouched and cleans
    // restore staging. Calls: save/bk preflight=2 high, safety backup=low.
    {
        char bid[WORLD_BACKUP_ID_MAX] = "";
        char e[192] = "";
        assert(worlds_backup_create(game, "Alpha", "Profile A", backups,
                                    1700000420LL, space_ok, bid, sizeof(bid), e,
                                    sizeof(e), NULL, NULL, NULL, NULL));
        g_seq_calls = 0;
        g_seq_high_calls = 2;
        g_seq_high = 1LL << 40;
        g_seq_low = 10;
        char sid[WORLD_BACKUP_ID_MAX] = "";
        bool legacy = false;
        assert(!worlds_backup_restore(game, "Alpha", "Profile A", backups, bid,
                                      1700000421LL, space_seq, sid, sizeof(sid),
                                      &legacy, e, sizeof(e), NULL, NULL, NULL, NULL));
        assert(strstr(e, "safety backup") != NULL);
        assert(sid[0] == '\0');
        assert(read_file(regfile.c_str()) == "1234567890");
        DIR *d = opendir(saves);
        assert(d);
        struct dirent *de;
        while ((de = readdir(d)) != NULL)
            assert(strncmp(de->d_name, ".tessel-", 8) != 0);
        closedir(d);
    }
    // Cancel during restore staging leaves target untouched and cleans staging.
    {
        char bid[WORLD_BACKUP_ID_MAX] = "";
        char e[192] = "";
        assert(worlds_backup_create(game, "Alpha", "Profile A", backups,
                                    1700000430LL, space_ok, bid, sizeof(bid), e,
                                    sizeof(e), NULL, NULL, NULL, NULL));
        CancelCtx cancel = {0, false};
        ProgressCtx pc;
        memset(&pc, 0, sizeof(pc));
        pc.cancel = &cancel;
        pc.cancel_on_stage = WORLD_STAGE_VERIFY;
        char sid[WORLD_BACKUP_ID_MAX] = "";
        bool legacy = false;
        assert(!worlds_backup_restore(game, "Alpha", "Profile A", backups, bid,
                                      1700000431LL, space_ok, sid, sizeof(sid),
                                      &legacy, e, sizeof(e), progress_cb, &pc,
                                      cancel_cb, &cancel));
        assert(strstr(e, "cancel") != NULL);
        assert(read_file(regfile.c_str()) == "1234567890");
        DIR *d = opendir(saves);
        assert(d);
        struct dirent *de;
        while ((de = readdir(d)) != NULL)
            assert(strncmp(de->d_name, ".tessel-", 8) != 0);
        closedir(d);
    }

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
    {
        char sid[WORLD_BACKUP_ID_MAX] = "";
        bool legacy = false;
        assert(!worlds_backup_restore(game_sym, "Sym", "P", backups, id,
                                      1700000021LL, space_ok, sid, sizeof(sid),
                                      &legacy, err, sizeof(err), NULL, NULL,
                                      NULL, NULL));
    }
    assert(read_file((std::string(external) + "/keep.txt").c_str()) == "KEEP");
    assert(unlink(symworld) == 0);

    // Corrupt/missing manifest backups are ignored by listing and cannot restore.
    char badb[800];
    snprintf(badb, sizeof(badb), "%s/20231114-235959", backups);
    mkdir_p(badb);
    mkdir_p((std::string(badb) + "/world").c_str());
    {
        int before = worlds_list_backups(backups, "Alpha", &bl);
        assert(worlds_list_backups(backups, "Alpha", &bl) == before);
        char sid[WORLD_BACKUP_ID_MAX] = "";
        bool legacy = false;
        assert(!worlds_backup_restore(game, "Alpha", "P", backups,
                                      "20231114-235959", 1700000022LL, space_ok,
                                      sid, sizeof(sid), &legacy, err,
                                      sizeof(err), NULL, NULL, NULL, NULL));
    }

    // Delete: safety backup created before delete; no symlink following;
    // safety backup and existing backups remain.
    char victim[700], victim_sub[800];
    snprintf(victim, sizeof(victim), "%s/Victim", saves);
    snprintf(victim_sub, sizeof(victim_sub), "%s/sub", victim);
    mkdir_p(victim_sub);
    write_file((std::string(victim_sub) + "/f.bin").c_str(), "abc");
    char escape[800];
    snprintf(escape, sizeof(escape), "%s/escape", victim);
    assert(symlink((std::string(external) + "/keep.txt").c_str(), escape) == 0);
    ProgressCtx dctx;
    memset(&dctx, 0, sizeof(dctx));
    dctx.cancel_on_stage = -1;
    char delete_sid[WORLD_BACKUP_ID_MAX] = "";
    assert(worlds_delete(game, "Victim", "P", backups, 1700000500LL, space_ok,
                         delete_sid, sizeof(delete_sid), err, sizeof(err),
                         progress_cb, &dctx, NULL, NULL));
    assert(delete_sid[0] != '\0');
    assert(access(victim, F_OK) != 0);
    assert(read_file((std::string(external) + "/keep.txt").c_str()) == "KEEP");
    assert(dctx.calls > 0);
    assert(dctx.stages[WORLD_STAGE_SAFETY_BACKUP] &&
           dctx.stages[WORLD_STAGE_DELETE]);
    assert(read_file((std::string(backups) + "/" + delete_sid + "/world/sub/f.bin").c_str()) == "abc");
    std::string dm = read_file((std::string(backups) + "/" + delete_sid + "/manifest.txt").c_str());
    assert(dm.find("origin=safety-delete\n") != std::string::npos);
    assert(worlds_list_backups(backups, "Victim", &bl) == 1);
    assert(bl.items[0].origin == WORLD_BACKUP_ORIGIN_SAFETY_DELETE);

    // Delete low space aborts before deleting; no safety backup left.
    {
        char vl[700], vlfile[800];
        snprintf(vl, sizeof(vl), "%s/VictimLow", saves);
        snprintf(vlfile, sizeof(vlfile), "%s/keep.txt", vl);
        mkdir_p(vl);
        write_file(vlfile, "keep");
        char sid[WORLD_BACKUP_ID_MAX] = "";
        assert(!worlds_delete(game, "VictimLow", "P", backups, 1700000510LL,
                              space_low, sid, sizeof(sid), err, sizeof(err),
                              NULL, NULL, NULL, NULL));
        assert(strstr(err, "space") != NULL);
        assert(sid[0] == '\0');
        assert(read_file(vlfile) == "keep");
        assert(worlds_list_backups(backups, "VictimLow", &bl) == 0);
    }
    // Delete cancellation during safety backup leaves world intact.
    {
        char vc[700], vcfile[800];
        snprintf(vc, sizeof(vc), "%s/VictimCancel", saves);
        snprintf(vcfile, sizeof(vcfile), "%s/keep.txt", vc);
        mkdir_p(vc);
        write_file(vcfile, "keep");
        CancelCtx cancel = {0, true};
        char sid[WORLD_BACKUP_ID_MAX] = "";
        assert(!worlds_delete(game, "VictimCancel", "P", backups, 1700000511LL,
                              space_ok, sid, sizeof(sid), err, sizeof(err),
                              NULL, NULL, cancel_cb, &cancel));
        assert(strstr(err, "cancel") != NULL);
        assert(sid[0] == '\0');
        assert(read_file(vcfile) == "keep");
        assert(worlds_list_backups(backups, "VictimCancel", &bl) == 0);
    }
    // Safety backup collision with an existing user backup gets a suffix and
    // never overwrites it.
    {
        char vs[700], vsfile[800];
        snprintf(vs, sizeof(vs), "%s/VictimSuffix", saves);
        snprintf(vsfile, sizeof(vsfile), "%s/keep.txt", vs);
        mkdir_p(vs);
        write_file(vsfile, "first");
        char manual_id[WORLD_BACKUP_ID_MAX] = "";
        assert(worlds_backup_create(game, "VictimSuffix", "P", backups,
                                    1700000600LL, space_ok, manual_id,
                                    sizeof(manual_id), err, sizeof(err), NULL,
                                    NULL, NULL, NULL));
        assert(strcmp(manual_id, "20231114-222320") == 0);
        write_file(vsfile, "second");
        char sid[WORLD_BACKUP_ID_MAX] = "";
        assert(worlds_delete(game, "VictimSuffix", "P", backups, 1700000600LL,
                             space_ok, sid, sizeof(sid), err, sizeof(err),
                             NULL, NULL, NULL, NULL));
        assert(strcmp(sid, "20231114-222320-01") == 0);
        assert(read_file((std::string(backups) + "/" + manual_id + "/world/keep.txt").c_str()) == "first");
        assert(read_file((std::string(backups) + "/" + sid + "/world/keep.txt").c_str()) == "second");
        assert(worlds_list_backups(backups, "VictimSuffix", &bl) == 2);
    }
    // Delete commits by moving the world aside in one rename; once that has
    // happened cancel is no longer allowed and the delete must complete whole.
    // The safety backup remains complete and no hidden leftover folder stays.
    {
        char vd[700], vd1[800], vd2[800];
        snprintf(vd, sizeof(vd), "%s/VictimDeleteCancel", saves);
        snprintf(vd1, sizeof(vd1), "%s/a.bin", vd);
        snprintf(vd2, sizeof(vd2), "%s/b.bin", vd);
        mkdir_p(vd);
        write_file(vd1, "aaa");
        write_file(vd2, "bbb");
        CancelCtx cancel = {0, false};
        ProgressCtx pc;
        memset(&pc, 0, sizeof(pc));
        pc.cancel = &cancel;
        pc.cancel_on_stage = WORLD_STAGE_DELETE;
        char sid[WORLD_BACKUP_ID_MAX] = "";
        bool ok = worlds_delete(game, "VictimDeleteCancel", "P", backups,
                                1700000700LL, space_ok, sid, sizeof(sid), err,
                                sizeof(err), progress_cb, &pc, cancel_cb,
                                &cancel);
        assert(ok);
        assert(sid[0] != '\0');
        assert(access(vd, F_OK) != 0);
        assert(read_file((std::string(backups) + "/" + sid + "/world/a.bin").c_str()) == "aaa");
        assert(read_file((std::string(backups) + "/" + sid + "/world/b.bin").c_str()) == "bbb");
        assert(worlds_list_backups(backups, "VictimDeleteCancel", &bl) == 1);
        DIR *sd = opendir(saves);
        assert(sd);
        struct dirent *se;
        while ((se = readdir(sd)) != NULL)
            assert(strncmp(se->d_name, ".tessel-delete-", 15) != 0);
        closedir(sd);
    }
    // Leftover hidden folders from interrupted operations are cleaned on the
    // next start: delete/backup staging is removed; a restore interrupted
    // between moving the old world aside and installing the replacement gets
    // its original world back; unrelated files and symlink targets are safe.
    {
        char ldel[700], lres[700], lold[720], lmeta[760], lres_target[760];
        char lbackup[700], lunknown[700], llworld[760], llmeta[800], llink[800];
        snprintf(ldel, sizeof(ldel), "%s/.tessel-delete-999-1", saves);
        mkdir_p((std::string(ldel) + "/sub").c_str());
        write_file((std::string(ldel) + "/sub/part.bin").c_str(), "partial");
        snprintf(lres, sizeof(lres), "%s/.tessel-restore-999-2", saves);
        snprintf(lold, sizeof(lold), "%s/old", lres);
        snprintf(lmeta, sizeof(lmeta), "%s/target", lres);
        snprintf(lres_target, sizeof(lres_target), "%s/RestoreRecover", saves);
        mkdir_p(lold);
        write_file((std::string(lold) + "/keep.txt").c_str(), "original");
        write_file(lmeta, "RestoreRecover");
        snprintf(lbackup, sizeof(lbackup), "%s/.tessel-backup-999-3", backups);
        mkdir_p(lbackup);
        write_file((std::string(lbackup) + "/junk").c_str(), "junk");
        snprintf(lunknown, sizeof(lunknown), "%s/.tessel-user-keep", saves);
        mkdir_p(lunknown);
        write_file((std::string(lunknown) + "/keep").c_str(), "keep");
        snprintf(llworld, sizeof(llworld), "%s/.tessel-restore-999-4", saves);
        snprintf(llmeta, sizeof(llmeta), "%s/target", llworld);
        mkdir_p(llworld);
        write_file(llmeta, "LeftoverNoWorld");
        write_file((std::string(llworld) + "/sym").c_str(), "x");
        unlink((std::string(llworld) + "/sym").c_str());
        snprintf(llink, sizeof(llink), "%s/sym", llworld);
        assert(symlink((std::string(external) + "/keep.txt").c_str(), llink) == 0);
        int cleaned = worlds_cleanup_leftovers(game, backups);
        assert(cleaned >= 4);
        assert(access(ldel, F_OK) != 0);
        assert(access(lres, F_OK) != 0);
        assert(access(lbackup, F_OK) != 0);
        assert(access(llworld, F_OK) != 0);
        assert(read_file((std::string(lres_target) + "/keep.txt").c_str()) == "original");
        assert(access(lunknown, F_OK) == 0);
        assert(read_file((std::string(external) + "/keep.txt").c_str()) == "KEEP");
        char cmd2[800];
        snprintf(cmd2, sizeof(cmd2), "rm -rf %s %s", lres_target, lunknown);
        assert(system(cmd2) == 0);
    }

    // Traversal/symlink delete roots fail without safety backups.
    {
        int before = worlds_list_backups(backups, "Alpha", &bl);
        char sid[WORLD_BACKUP_ID_MAX] = "";
        assert(!worlds_delete(game, "../Alpha", "P", backups, 1700000800LL,
                              space_ok, sid, sizeof(sid), err, sizeof(err),
                              NULL, NULL, NULL, NULL));
        assert(!worlds_delete(game, "notadir", "P", backups, 1700000800LL,
                              space_ok, sid, sizeof(sid), err, sizeof(err),
                              NULL, NULL, NULL, NULL));
        char symdelete[700];
        snprintf(symdelete, sizeof(symdelete), "%s/SymDel", saves);
        assert(symlink(external, symdelete) == 0);
        assert(!worlds_delete(game, "SymDel", "P", backups, 1700000800LL,
                              space_ok, sid, sizeof(sid), err, sizeof(err),
                              NULL, NULL, NULL, NULL));
        assert(read_file((std::string(external) + "/keep.txt").c_str()) == "KEEP");
        assert(unlink(symdelete) == 0);
        assert(worlds_list_backups(backups, "Alpha", &bl) == before);
    }
    // Other worlds remain after all operations.
    assert(access(alpha, F_OK) == 0);
    assert(worlds_list_backups(backups, "Alpha", &bl) >= 4);

    char cmd[700];
    snprintf(cmd, sizeof(cmd), "rm -rf %s", root);
    assert(system(cmd) == 0);
    std::printf("worlds_test OK\n");
    return 0;
}
