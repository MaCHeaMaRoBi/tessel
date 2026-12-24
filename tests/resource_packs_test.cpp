#include "resource_packs.h"
#include "fs_util.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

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

static void write_file(const char *path, const char *data, size_t len) {
    FILE *f = fopen(path, "wb");
    assert(f);
    if (len) assert(fwrite(data, 1, len, f) == len);
    assert(fclose(f) == 0);
}

static void write_text(const char *path, const char *data) {
    write_file(path, data, strlen(data));
}

static std::string read_file(const char *path) {
    FILE *f = fopen(path, "rb");
    assert(f);
    std::string out;
    char buf[1024];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, n);
    assert(!ferror(f));
    fclose(f);
    return out;
}

static bool path_exists(const char *path) {
    struct stat st;
    return lstat(path, &st) == 0;
}

static bool has_tmp_leftover(const char *dir) {
    DIR *d = opendir(dir);
    if (!d) return false;
    bool found = false;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strstr(e->d_name, ".tmp.") != NULL) {
            found = true;
            break;
        }
    }
    closedir(d);
    return found;
}

static void make_folder_pack(const char *game, const char *name, bool with_meta) {
    char dir[1200];
    snprintf(dir, sizeof(dir), "%s/resourcepacks/%s", game, name);
    mkdir_p(dir);
    if (with_meta) {
        char meta[1400];
        snprintf(meta, sizeof(meta), "%s/pack.mcmeta", dir);
        write_text(meta, "{\"pack\":{\"pack_format\":64,\"description\":\"test\"}}\n");
    }
}

static void make_zip_pack(const char *game, const char *name) {
    char dir[1200], path[1400];
    snprintf(dir, sizeof(dir), "%s/resourcepacks", game);
    mkdir_p(dir);
    snprintf(path, sizeof(path), "%s/%s", dir, name);
    write_text(path, "PK\x05\x06" "0123456789abcdefghij");
}

static const ResourcePackEntry *find_pack(const ResourcePackList &l,
                                          const char *name) {
    for (int i = 0; i < l.count; i++)
        if (strcmp(l.items[i].name, name) == 0) return &l.items[i];
    return NULL;
}

int main(void) {
    char root[] = "/tmp/tessel_resource_packs_test_XXXXXX";
    assert(mkdtemp(root) != NULL);
    char game[1024], p[1400], q[1400];

    // ---- name and path validation -------------------------------------
    assert(resource_packs_valid_name("Pack.zip"));
    assert(resource_packs_valid_name("My Pack Folder"));
    assert(resource_packs_valid_name("Quote\"Pack.zip"));
    assert(!resource_packs_valid_name(NULL));
    assert(!resource_packs_valid_name(""));
    assert(!resource_packs_valid_name(".hidden"));
    assert(!resource_packs_valid_name("a/b"));
    assert(!resource_packs_valid_name("a\\b"));
    assert(!resource_packs_valid_name("a\nb"));
    assert(!resource_packs_valid_name("a\x7f" "b"));
    char longname[RESOURCE_PACK_NAME_MAX + 8];
    memset(longname, 'a', sizeof(longname));
    longname[RESOURCE_PACK_NAME_MAX] = '\0';
    assert(!resource_packs_valid_name(longname));
    longname[RESOURCE_PACK_NAME_MAX - 1] = '\0';
    assert(resource_packs_valid_name(longname));

    snprintf(game, sizeof(game), "%s/pathgame", root);
    assert(resource_packs_path(game, "Pack.zip", p, sizeof(p)));
    assert(strstr(p, "/pathgame/resourcepacks/Pack.zip") != NULL);
    assert(!resource_packs_path(game, "../escape.zip", p, sizeof(p)));
    assert(!resource_packs_path(game, "sub/a.zip", p, sizeof(p)));
    assert(!resource_packs_path(NULL, "Pack.zip", p, sizeof(p)));
    assert(!resource_packs_path(game, "Pack.zip", p, 5));

    // ---- listing -------------------------------------------------------
    snprintf(game, sizeof(game), "%s/game1", root);
    mkdir_p(game);
    ResourcePackList list;
    memset(&list, 0x7f, sizeof(list));
    char lerr[160] = "dirty";
    assert(resource_packs_list(game, &list, lerr, sizeof(lerr)) == 0);
    assert(list.count == 0 && lerr[0] == '\0');
    assert(resource_packs_list(NULL, &list, lerr, sizeof(lerr)) == 0);
    assert(resource_packs_list(game, NULL, lerr, sizeof(lerr)) == 0);

    char packs[1200];
    snprintf(packs, sizeof(packs), "%s/resourcepacks", game);
    mkdir_p(packs);
    make_folder_pack(game, "FolderPack", true);
    make_folder_pack(game, "NoMeta", false);
    make_zip_pack(game, "Beta.zip");
    make_zip_pack(game, "Other.zip");
    // Uppercase extension is not discovered by Minecraft (case-sensitive).
    make_zip_pack(game, "Upper.ZIP");
    // Regular file with wrong extension.
    snprintf(p, sizeof(p), "%s/notes.txt", packs);
    write_text(p, "x");
    // Hidden entries skipped.
    snprintf(p, sizeof(p), "%s/.hidden.zip", packs);
    write_text(p, "x");
    // Symlinks skipped (both file and directory forms).
    snprintf(p, sizeof(p), "%s/LinkBeta.zip", packs);
    assert(symlink("Beta.zip", p) == 0);
    snprintf(p, sizeof(p), "%s/LinkFolder", packs);
    assert(symlink("FolderPack", p) == 0);
    // Directory with pack.mcmeta symlink must be skipped.
    char metalink[1200];
    snprintf(metalink, sizeof(metalink), "%s/MetaLink", packs);
    mkdir_p(metalink);
    snprintf(p, sizeof(p), "%s/pack.mcmeta", metalink);
    snprintf(q, sizeof(q), "%s/game1/resourcepacks/FolderPack/pack.mcmeta", root);
    assert(symlink(q, p) == 0);
    // FIFO skipped.
    snprintf(p, sizeof(p), "%s/Fifo.zip", packs);
    assert(mkfifo(p, 0600) == 0);
    // Directory named *.zip without pack.mcmeta skipped.
    char dirzip[1200];
    snprintf(dirzip, sizeof(dirzip), "%s/DirZip.zip", packs);
    mkdir_p(dirzip);

    assert(resource_packs_list(game, &list, lerr, sizeof(lerr)) == 3);
    assert(lerr[0] == '\0');
    // Sorted: Beta.zip, FolderPack, Other.zip.
    assert(strcmp(list.items[0].name, "Beta.zip") == 0 && list.items[0].is_zip);
    assert(strcmp(list.items[1].name, "FolderPack") == 0 && !list.items[1].is_zip);
    assert(strcmp(list.items[2].name, "Other.zip") == 0 && list.items[2].is_zip);
    assert(!list.items[0].enabled && !list.items[1].enabled && !list.items[2].enabled);

    // Selection state from options.txt (canonical and legacy bare ids).
    char opts[1200];
    snprintf(opts, sizeof(opts), "%s/options.txt", game);
    write_text(opts,
               "version:5136\n"
               "resourcePacks:[\"vanilla\",\"fabric\",\"file/FolderPack\",\"Other.zip\"]\n");
    assert(resource_packs_list(game, &list, lerr, sizeof(lerr)) == 3);
    assert(lerr[0] == '\0');
    assert(!find_pack(list, "Beta.zip")->enabled);
    assert(find_pack(list, "FolderPack")->enabled);
    assert(find_pack(list, "Other.zip")->enabled);

    // Malformed resourcePacks line warns but still lists packs disabled.
    write_text(opts, "resourcePacks:not-json\n");
    lerr[0] = '\0';
    assert(resource_packs_list(game, &list, lerr, sizeof(lerr)) == 3);
    assert(lerr[0] != '\0');
    for (int i = 0; i < list.count; i++) assert(!list.items[i].enabled);

    // Cap at MAX_RESOURCE_PACKS.
    snprintf(game, sizeof(game), "%s/capgame", root);
    mkdir_p(game);
    snprintf(packs, sizeof(packs), "%s/resourcepacks", game);
    mkdir_p(packs);
    for (int i = 0; i < MAX_RESOURCE_PACKS + 6; i++) {
        char name[64];
        snprintf(name, sizeof(name), "pack-%03d.zip", i);
        make_zip_pack(game, name);
    }
    assert(resource_packs_list(game, &list, lerr, sizeof(lerr)) == MAX_RESOURCE_PACKS);
    assert(strcmp(list.items[0].name, "pack-000.zip") == 0);
    assert(strcmp(list.items[MAX_RESOURCE_PACKS - 1].name,
                  "pack-063.zip") == 0);

    // ---- options.txt editing: preserve bytes/duplicates/CRLF -----------
    snprintf(game, sizeof(game), "%s/editgame", root);
    mkdir_p(game);
    make_zip_pack(game, "Beta.zip");
    make_zip_pack(game, "Other.zip");
    make_zip_pack(game, "Legacy.zip");
    snprintf(opts, sizeof(opts), "%s/options.txt", game);
    const char *orig_lf =
        "version:5136\n"
        "resourcePacks:[\"vanilla\",\"file/Beta.zip\",\"file/Other.zip\",\"Legacy.zip\"]\n"
        "gamma:0.5\n"
        "dup:1\n"
        "dup:2\n"
        "resourcePacks:[\"vanilla\",\"file/Beta.zip\",\"file/Other.zip\",\"Legacy.zip\"]";
    write_text(opts, orig_lf);
    char eerr[192] = "";
    assert(resource_packs_set_enabled(game, "Legacy.zip", false, eerr, sizeof(eerr)));
    std::string after_disable = read_file(opts);
    // Earlier duplicate line, unknown/duplicate keys and missing final newline
    // are preserved byte-for-byte; only the last resourcePacks line changes.
    const char *expect_disable =
        "version:5136\n"
        "resourcePacks:[\"vanilla\",\"file/Beta.zip\",\"file/Other.zip\",\"Legacy.zip\"]\n"
        "gamma:0.5\n"
        "dup:1\n"
        "dup:2\n"
        "resourcePacks:[\"vanilla\",\"file/Beta.zip\",\"file/Other.zip\"]";
    assert(after_disable == expect_disable);
    char bak[1200];
    snprintf(bak, sizeof(bak), "%s/options.txt.bak", game);
    assert(read_file(bak) == orig_lf);
    assert(!has_tmp_leftover(game));
    unsigned short fpm = 0;
    assert(tessel_stat_mode(opts, &fpm) && (fpm & 0777) == 0666);
    assert(tessel_stat_mode(bak, &fpm) && (fpm & 0777) == 0666);

    // Enabling appends canonical "file/<name>" at the end and keeps no-final-
    // newline; backup rolls to the state immediately before this edit.
    assert(resource_packs_set_enabled(game, "Legacy.zip", true, eerr, sizeof(eerr)));
    std::string after_enable = read_file(opts);
    const char *expect_enable =
        "version:5136\n"
        "resourcePacks:[\"vanilla\",\"file/Beta.zip\",\"file/Other.zip\",\"Legacy.zip\"]\n"
        "gamma:0.5\n"
        "dup:1\n"
        "dup:2\n"
        "resourcePacks:[\"vanilla\",\"file/Beta.zip\",\"file/Other.zip\",\"file/Legacy.zip\"]";
    assert(after_enable == expect_enable);
    assert(read_file(bak) == after_disable);

    // No-op enable/disable does not rewrite files or replace the backup.
    assert(resource_packs_set_enabled(game, "Legacy.zip", true, eerr, sizeof(eerr)));
    assert(read_file(opts) == after_enable);
    assert(read_file(bak) == after_disable);
    assert(resource_packs_set_enabled(game, "Beta.zip", true, eerr, sizeof(eerr)));
    assert(read_file(opts) == after_enable);
    assert(read_file(bak) == after_disable);

    // Disabling a canonical entry removes it while preserving other ids.
    assert(resource_packs_set_enabled(game, "Beta.zip", false, eerr, sizeof(eerr)));
    std::string after_beta = read_file(opts);
    assert(after_beta ==
        "version:5136\n"
        "resourcePacks:[\"vanilla\",\"file/Beta.zip\",\"file/Other.zip\",\"Legacy.zip\"]\n"
        "gamma:0.5\n"
        "dup:1\n"
        "dup:2\n"
        "resourcePacks:[\"vanilla\",\"file/Other.zip\",\"file/Legacy.zip\"]");
    assert(after_beta.find("dup:2\n") != std::string::npos);

    // CRLF + missing resourcePacks line appends one CRLF line.
    snprintf(game, sizeof(game), "%s/crlfgame", root);
    mkdir_p(game);
    make_zip_pack(game, "Crlf Pack.zip");
    snprintf(opts, sizeof(opts), "%s/options.txt", game);
    const char *crlf_orig =
        "version:5136\r\n"
        "renderDistance:6\r\n"
        "key_key.attack:key.mouse.left\r\n";
    write_text(opts, crlf_orig);
    assert(resource_packs_set_enabled(game, "Crlf Pack.zip", true, eerr, sizeof(eerr)));
    std::string crlf_new = read_file(opts);
    std::string crlf_expect = std::string(crlf_orig) +
        "resourcePacks:[\"file/Crlf Pack.zip\"]\r\n";
    assert(crlf_new == crlf_expect);

    // Missing line with no trailing newline: original bytes kept, newline
    // separator + appended LF line.
    snprintf(game, sizeof(game), "%s/nonlgame", root);
    mkdir_p(game);
    make_zip_pack(game, "NoNL.zip");
    snprintf(opts, sizeof(opts), "%s/options.txt", game);
    const char *nonl_orig = "version:5136\ngamma:0.5";
    write_text(opts, nonl_orig);
    assert(resource_packs_set_enabled(game, "NoNL.zip", true, eerr, sizeof(eerr)));
    std::string nonl_new = read_file(opts);
    assert(nonl_new == std::string(nonl_orig) +
                             "\nresourcePacks:[\"file/NoNL.zip\"]\n");

    // ---- missing options.txt ------------------------------------------
    snprintf(game, sizeof(game), "%s/missinggame", root);
    mkdir_p(game);
    make_folder_pack(game, "FreshPack", true);
    snprintf(opts, sizeof(opts), "%s/options.txt", game);
    snprintf(bak, sizeof(bak), "%s/options.txt.bak", game);
    // Disable on missing file is a no-op and creates nothing.
    assert(resource_packs_set_enabled(game, "FreshPack", false, eerr, sizeof(eerr)));
    assert(!path_exists(opts) && !path_exists(bak));
    // Enable creates minimal options with vanilla baseline, no backup.
    assert(resource_packs_set_enabled(game, "FreshPack", true, eerr, sizeof(eerr)));
    assert(read_file(opts) == "resourcePacks:[\"vanilla\",\"file/FreshPack\"]\n");
    assert(!path_exists(bak));
    assert(resource_packs_list(game, &list, lerr, sizeof(lerr)) == 1);
    assert(list.items[0].enabled);
    // Disable now backs up the created file.
    assert(resource_packs_set_enabled(game, "FreshPack", false, eerr, sizeof(eerr)));
    assert(read_file(opts) == "resourcePacks:[\"vanilla\"]\n");
    assert(read_file(bak) == "resourcePacks:[\"vanilla\",\"file/FreshPack\"]\n");

    // ---- JSON escaping, duplicate array entries, built-in guard --------
    snprintf(game, sizeof(game), "%s/escapegame", root);
    mkdir_p(game);
    make_zip_pack(game, "Quote\"Pack.zip");
    make_zip_pack(game, "Other.zip");
    make_folder_pack(game, "vanilla", true);
    snprintf(opts, sizeof(opts), "%s/options.txt", game);
    write_text(opts,
               "resourcePacks:[\"vanilla\",\"file/Quote\\\"Pack.zip\","
               "\"file/Quote\\\"Pack.zip\",\"mod:custom\",\"file/Other.zip\"]\n");
    assert(resource_packs_set_enabled(game, "Quote\"Pack.zip", false, eerr, sizeof(eerr)));
    std::string esc_off = read_file(opts);
    assert(esc_off ==
           "resourcePacks:[\"vanilla\",\"mod:custom\",\"file/Other.zip\"]\n");
    assert(resource_packs_set_enabled(game, "Quote\"Pack.zip", true, eerr, sizeof(eerr)));
    std::string esc_on = read_file(opts);
    assert(esc_on ==
           "resourcePacks:[\"vanilla\",\"mod:custom\",\"file/Other.zip\","
           "\"file/Quote\\\"Pack.zip\"]\n");
    // Local folder named "vanilla" must not match/remove the built-in id.
    assert(resource_packs_list(game, &list, lerr, sizeof(lerr)) == 3);
    assert(!find_pack(list, "vanilla")->enabled);
    assert(resource_packs_set_enabled(game, "vanilla", true, eerr, sizeof(eerr)));
    assert(read_file(opts) ==
           "resourcePacks:[\"vanilla\",\"mod:custom\",\"file/Other.zip\","
           "\"file/Quote\\\"Pack.zip\",\"file/vanilla\"]\n");
    assert(resource_packs_set_enabled(game, "vanilla", false, eerr, sizeof(eerr)));
    std::string vanilla_off = read_file(opts);
    assert(vanilla_off ==
           "resourcePacks:[\"vanilla\",\"mod:custom\",\"file/Other.zip\","
           "\"file/Quote\\\"Pack.zip\"]\n");

    // Empty resourcePacks value is treated as an empty list.
    write_text(opts, "resourcePacks:\n");
    assert(resource_packs_set_enabled(game, "Other.zip", true, eerr, sizeof(eerr)));
    assert(read_file(opts) == "resourcePacks:[\"file/Other.zip\"]\n");

    // ---- malformed/oversized/symlink options are refused --------------
    snprintf(game, sizeof(game), "%s/badgame", root);
    mkdir_p(game);
    make_zip_pack(game, "Pack.zip");
    snprintf(opts, sizeof(opts), "%s/options.txt", game);
    snprintf(bak, sizeof(bak), "%s/options.txt.bak", game);
    const char *bad_opts =
        "version:5136\n"
        "resourcePacks:not-json\n"
        "gamma:0.5\n";
    write_text(opts, bad_opts);
    eerr[0] = '\0';
    assert(!resource_packs_set_enabled(game, "Pack.zip", true, eerr, sizeof(eerr)));
    assert(eerr[0] != '\0');
    assert(read_file(opts) == bad_opts && !path_exists(bak));
    for (const char *bad_value : {"{\"a\":1}", "[\"ok\",1]", "[\"ok\"] trailing"}) {
        std::string s = std::string("resourcePacks:") + bad_value + "\n";
        write_text(opts, s.c_str());
        assert(!resource_packs_set_enabled(game, "Pack.zip", true, eerr, sizeof(eerr)));
        assert(read_file(opts) == s && !path_exists(bak));
        assert(!has_tmp_leftover(game));
    }

    write_text(opts, "resourcePacks:[]\n");
    FILE *big = fopen(opts, "wb");
    assert(big);
    assert(fseek(big, 4 * 1024 * 1024, SEEK_SET) == 0);
    fputc('\n', big);
    fclose(big);
    eerr[0] = '\0';
    assert(!resource_packs_set_enabled(game, "Pack.zip", true, eerr, sizeof(eerr)));
    assert(strstr(eerr, "large") != NULL);

    // Symlink options.txt must be rejected without modifying its target.
    snprintf(game, sizeof(game), "%s/symgame", root);
    mkdir_p(game);
    make_zip_pack(game, "Pack.zip");
    snprintf(p, sizeof(p), "%s/real_options.txt", game);
    write_text(p, "resourcePacks:[]\n");
    snprintf(opts, sizeof(opts), "%s/options.txt", game);
    assert(symlink("real_options.txt", opts) == 0);
    assert(!resource_packs_set_enabled(game, "Pack.zip", true, eerr, sizeof(eerr)));
    assert(read_file(p) == "resourcePacks:[]\n");

    // Backup failure (backup path is a directory) aborts before options edit.
    snprintf(game, sizeof(game), "%s/bakfailgame", root);
    mkdir_p(game);
    make_zip_pack(game, "Pack.zip");
    snprintf(opts, sizeof(opts), "%s/options.txt", game);
    write_text(opts, "resourcePacks:[]\n");
    snprintf(bak, sizeof(bak), "%s/options.txt.bak", game);
    assert(mkdir(bak, 0755) == 0);
    eerr[0] = '\0';
    assert(!resource_packs_set_enabled(game, "Pack.zip", true, eerr, sizeof(eerr)));
    assert(strstr(eerr, "options.txt.bak") != NULL);
    assert(read_file(opts) == "resourcePacks:[]\n");
    assert(!has_tmp_leftover(game));

    // Invalid/nonexistent packs are rejected without touching options.
    snprintf(game, sizeof(game), "%s/nopackgame", root);
    mkdir_p(game);
    snprintf(opts, sizeof(opts), "%s/options.txt", game);
    write_text(opts, "resourcePacks:[]\n");
    assert(!resource_packs_set_enabled(game, "../Pack.zip", true, eerr, sizeof(eerr)));
    assert(!resource_packs_set_enabled(game, "Missing.zip", true, eerr, sizeof(eerr)));
    assert(read_file(opts) == "resourcePacks:[]\n");

    // Separate profile game dirs are independent.
    char game_a[1024], game_b[1024];
    snprintf(game_a, sizeof(game_a), "%s/profileA", root);
    snprintf(game_b, sizeof(game_b), "%s/profileB", root);
    mkdir_p(game_a);
    mkdir_p(game_b);
    make_zip_pack(game_a, "Pack.zip");
    make_zip_pack(game_b, "Pack.zip");
    assert(resource_packs_set_enabled(game_a, "Pack.zip", true, eerr, sizeof(eerr)));
    char opt_a[1200], opt_b[1200];
    snprintf(opt_a, sizeof(opt_a), "%s/options.txt", game_a);
    snprintf(opt_b, sizeof(opt_b), "%s/options.txt", game_b);
    assert(read_file(opt_a) == "resourcePacks:[\"vanilla\",\"file/Pack.zip\"]\n");
    assert(!path_exists(opt_b));

    char cmd[1200];
    snprintf(cmd, sizeof(cmd), "rm -rf %s", root);
    assert(system(cmd) == 0);
    std::printf("resource_packs_test OK\n");
    return 0;
}
