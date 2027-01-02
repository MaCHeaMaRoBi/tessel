#include "auth.h"
#include "auth_codec.h"
#include "mc_launch.h"

#include <cassert>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

// Host test for fresh offline profile identity generation: unique valid name
// and RFC 4122 v4 UUID, existing profile preservation, and rename preserving
// the stored UUID. Paths are redirected to /tmp by the Makefile.
static const char *ROOT = "/tmp/tessel_offline_profile_test";
static const char *PROFILES = "/tmp/tessel_offline_profile_test/profiles";
static const char *PROFILE_PATH =
    "/tmp/tessel_offline_profile_test/profiles/default_offline.json";
static const char *OLD_FIXED_UUID = "06d83ff4-0129-4a4b-b97c-5c0e8f7d1234";

void logf(const char *fmt, ...) { (void)fmt; }

void mc_account_clear(McAccount *a) {
    if (a) memset(a, 0, sizeof(*a));
}

int http_request(bool post, const char *url, const char *body,
                 const char *const *headers, int nheaders,
                 char **out_body, size_t *out_bytes, int *status, int *err) {
    (void)post; (void)url; (void)body; (void)headers; (void)nheaders;
    if (out_body) *out_body = NULL;
    if (out_bytes) *out_bytes = 0;
    if (status) *status = 0;
    if (err) *err = 0;
    return -1;
}

static void mkdir_p(const char *p) {
    char buf[256];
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
    assert(fclose(f) == 0);
}

static std::string read_file(const char *path) {
    FILE *f = fopen(path, "rb");
    assert(f);
    std::string out;
    char buf[256];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, n);
    fclose(f);
    return out;
}

static int dir_count(const char *dir) {
    DIR *d = opendir(dir);
    assert(d != NULL);
    int count = 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
            continue;
        count++;
    }
    closedir(d);
    return count;
}

static bool valid_uuid_v4(const char *s) {
    if (!s || strlen(s) != 36) return false;
    for (int i = 0; i < 36; i++) {
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            if (s[i] != '-') return false;
        } else if (!isxdigit((unsigned char)s[i])) {
            return false;
        }
    }
    if (s[14] != '4') return false;
    return s[19] == '8' || s[19] == '9' || s[19] == 'a' || s[19] == 'b';
}

int main(void) {
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", ROOT);
    assert(system(cmd) == 0);
    mkdir_p(PROFILES);

    // Fresh profile: generated valid unique name and v4 UUID, persisted once.
    McAccount a;
    assert(auth_load_offline_profile(&a));
    assert(offline_name_valid(a.name));
    assert(strcmp(a.name, "OfflinePlayer") != 0);
    assert(valid_uuid_v4(a.id));
    assert(strcmp(a.id, OLD_FIXED_UUID) != 0);
    std::string raw = read_file(PROFILE_PATH);
    assert(raw.find(a.name) != std::string::npos);
    assert(raw.find(a.id) != std::string::npos);
    assert(raw.find("\"userType\":\"offline\"") != std::string::npos);
    assert(dir_count(PROFILES) == 1); // no leftover temp file
    char first_name[64], first_id[64];
    snprintf(first_name, sizeof(first_name), "%s", a.name);
    snprintf(first_id, sizeof(first_id), "%s", a.id);

    // Another fresh creation (file absent again) must differ.
    assert(unlink(PROFILE_PATH) == 0);
    McAccount b;
    assert(auth_load_offline_profile(&b));
    assert(offline_name_valid(b.name));
    assert(valid_uuid_v4(b.id));
    assert(strcmp(b.id, OLD_FIXED_UUID) != 0);
    assert(strcmp(b.name, first_name) != 0);
    assert(strcmp(b.id, first_id) != 0);
    assert(dir_count(PROFILES) == 1);

    // Existing world files outside the profile are never touched by fresh
    // profile creation or rename.
    mkdir_p("/tmp/tessel_offline_profile_test/game/saves/World");
    write_file("/tmp/tessel_offline_profile_test/game/saves/World/level.dat",
               "WORLD-LEVEL-DATA");

    // Existing profile: name, UUID and file bytes are untouched. This also
    // covers upgrading a profile created by older builds with the old fixed
    // shared UUID: it must keep that exact identity.
    assert(unlink(PROFILE_PATH) == 0);
    const char *old_fixed =
        "{\"name\":\"OfflinePlayer\",\"id\":\"06d83ff4-0129-4a4b-b97c-5c0e8f7d1234\","
        "\"userType\":\"offline\",\"accessToken\":\"\"}";
    write_file(PROFILE_PATH, old_fixed);
    McAccount oldp;
    assert(auth_load_offline_profile(&oldp));
    assert(strcmp(oldp.name, "OfflinePlayer") == 0);
    assert(strcmp(oldp.id, OLD_FIXED_UUID) == 0);
    assert(read_file(PROFILE_PATH) == old_fixed);

    // Existing profile: name, UUID and file bytes are untouched.
    assert(unlink(PROFILE_PATH) == 0);
    const char *existing =
        "{\"name\":\"Steve_123\",\"id\":\"11111111-2222-4333-8444-555555555555\","
        "\"userType\":\"offline\",\"accessToken\":\"\"}";
    write_file(PROFILE_PATH, existing);
    McAccount c;
    assert(auth_load_offline_profile(&c));
    assert(strcmp(c.name, "Steve_123") == 0);
    assert(strcmp(c.id, "11111111-2222-4333-8444-555555555555") == 0);
    assert(read_file(PROFILE_PATH) == existing);

    // Rename preserves the stored UUID; OfflinePlayer stays a valid name.
    char err[160] = "";
    assert(auth_offline_rename("Renamed_1", err, sizeof(err)));
    McAccount d;
    assert(auth_load_offline_profile(&d));
    assert(strcmp(d.name, "Renamed_1") == 0);
    assert(strcmp(d.id, "11111111-2222-4333-8444-555555555555") == 0);
    assert(dir_count(PROFILES) == 1);
    assert(auth_offline_rename("OfflinePlayer", err, sizeof(err)));
    assert(auth_load_offline_profile(&d));
    assert(strcmp(d.name, "OfflinePlayer") == 0);
    assert(strcmp(d.id, "11111111-2222-4333-8444-555555555555") == 0);

    // Rename with no existing profile still mints a unique UUID, not the old
    // shared fixed UUID.
    assert(unlink(PROFILE_PATH) == 0);
    assert(auth_offline_rename("FreshRenamed", err, sizeof(err)));
    McAccount e;
    assert(auth_load_offline_profile(&e));
    assert(strcmp(e.name, "FreshRenamed") == 0);
    assert(valid_uuid_v4(e.id));
    assert(strcmp(e.id, OLD_FIXED_UUID) != 0);
    assert(strcmp(e.id, "11111111-2222-4333-8444-555555555555") != 0);
    assert(dir_count(PROFILES) == 1);

    // Invalid rename is rejected and leaves the existing file untouched.
    std::string saved = read_file(PROFILE_PATH);
    assert(!auth_offline_rename("bad name", err, sizeof(err)));
    assert(read_file(PROFILE_PATH) == saved);
    assert(read_file("/tmp/tessel_offline_profile_test/game/saves/World/level.dat") ==
           "WORLD-LEVEL-DATA");

    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", ROOT);
    assert(system(cmd) == 0);
    printf("offline_profile_test OK\n");
    return 0;
}
