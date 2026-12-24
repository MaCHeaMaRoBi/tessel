#include "profile_perms.h"
#include "fs_util.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>

static unsigned short mode_of(const char *path) {
    unsigned short mode = 0;
    assert(tessel_stat_mode(path, &mode));
    return mode;
}

static void mkdir_mode(const char *path, mode_t mode) {
    assert(mkdir(path, mode) == 0);
    assert(chmod(path, mode) == 0);
}

static void write_file_mode(const char *path, const char *data, mode_t mode) {
    FILE *f = fopen(path, "wb");
    assert(f);
    if (data && data[0]) assert(fwrite(data, 1, strlen(data), f) == strlen(data));
    assert(fclose(f) == 0);
    assert(chmod(path, mode) == 0);
}

int main(void) {
    mode_t saved_umask = umask(022);
    char root[] = "/tmp/tessel_profile_perms_test_XXXXXX";
    assert(mkdtemp(root) != NULL);
    char data[512];
    snprintf(data, sizeof(data), "%s/data", root);
    mkdir_mode(data, 0755);

    char game[600], games[600], named[600], rel[600];
    snprintf(game, sizeof(game), "%s/game", data);
    snprintf(games, sizeof(games), "%s/games", data);
    snprintf(named, sizeof(named), "%s/games/Profile_A", data);

    // Path/root validation.
    assert(profile_perms_rel_safe("mods"));
    assert(profile_perms_rel_safe("mods/fabric-api.jar"));
    assert(!profile_perms_rel_safe(""));
    assert(!profile_perms_rel_safe("/mods"));
    assert(!profile_perms_rel_safe("../mods"));
    assert(!profile_perms_rel_safe("mods/../saves"));
    assert(!profile_perms_rel_safe("mods//saves"));
    assert(!profile_perms_rel_safe("mods/"));
    assert(!profile_perms_rel_safe("mods\\x"));
    assert(profile_perms_path_within(data, game));
    assert(profile_perms_path_within(data, data));
    assert(profile_perms_path_within(data, games));
    assert(!profile_perms_path_within(game, games));
    assert(!profile_perms_path_within(game, data));

    assert(profile_perms_game_root_valid(data, game));
    assert(profile_perms_game_root_valid(data, named)); // missing games allowed
    char bad[700];
    snprintf(bad, sizeof(bad), "%s/game/extra", data);
    assert(!profile_perms_game_root_valid(data, bad));
    snprintf(bad, sizeof(bad), "%s/games/../evil", data);
    assert(!profile_perms_game_root_valid(data, bad));
    snprintf(bad, sizeof(bad), "%s/games/.hidden", data);
    assert(!profile_perms_game_root_valid(data, bad));
    snprintf(bad, sizeof(bad), "%s/games/Bad Name", data);
    assert(!profile_perms_game_root_valid(data, bad));
    snprintf(bad, sizeof(bad), "%s/other", root);
    assert(!profile_perms_game_root_valid(data, bad));

    // Directory creation is 0777 independent of umask; the /games parent stays
    // 0755 and is never chmodded.
    umask(077);
    char err[192] = "";
    assert(profile_perms_ensure_dir(data, game, NULL, err, sizeof(err)));
    assert(profile_perms_ensure_dir(data, game, "mods", err, sizeof(err)));
    assert(profile_perms_ensure_dir(data, game, "logs", err, sizeof(err)));
    assert(profile_perms_ensure_dir(data, named, NULL, err, sizeof(err)));
    assert(profile_perms_ensure_dir(data, named, "resourcepacks", err,
                                    sizeof(err)));
    umask(saved_umask);
    assert((mode_of(game) & 0777) == 0777);
    assert((mode_of(named) & 0777) == 0777);
    snprintf(rel, sizeof(rel), "%s/mods", game);
    assert((mode_of(rel) & 0777) == 0777);
    snprintf(rel, sizeof(rel), "%s/logs", game);
    assert((mode_of(rel) & 0777) == 0777);
    snprintf(rel, sizeof(rel), "%s/resourcepacks", named);
    assert((mode_of(rel) & 0777) == 0777);
    assert((mode_of(games) & 0777) == 0755);

    // Existing 0700/0755 dirs are tightened; symlinks are rejected and their
    // targets are never modified.
    snprintf(rel, sizeof(rel), "%s/saves", game);
    mkdir_mode(rel, 0700);
    assert(profile_perms_ensure_dir(data, game, "saves", err, sizeof(err)));
    assert((mode_of(rel) & 0777) == 0777);

    char outside[600], linkpath[700];
    snprintf(outside, sizeof(outside), "%s/outside", root);
    mkdir_mode(outside, 0755);
    snprintf(linkpath, sizeof(linkpath), "%s/mods_link", game);
    assert(symlink(outside, linkpath) == 0);
    assert(!profile_perms_ensure_dir(data, game, "mods_link", err,
                                     sizeof(err)));
    assert((mode_of(outside) & 0777) == 0755);
    assert(!profile_perms_ensure_dir(data, game, "../outside", err,
                                     sizeof(err)));
    assert((mode_of(outside) & 0777) == 0755);

    // A symlink at the profile root is rejected without touching its target.
    char symlink_game[600];
    snprintf(symlink_game, sizeof(symlink_game), "%s/game_link", data);
    assert(symlink(outside, symlink_game) == 0);
    char bad_rel[600];
    snprintf(bad_rel, sizeof(bad_rel), "%s/game_link", data);
    assert(!profile_perms_ensure_dir(data, bad_rel, NULL, err, sizeof(err)));
    assert((mode_of(outside) & 0777) == 0755);

    // Launcher-created files: existing regular files become 0666, symlinks and
    // directories are rejected, parent dirs are created 0777.
    char sub[700], file[800], out[800];
    snprintf(sub, sizeof(sub), "%s/config", game);
    snprintf(file, sizeof(file), "%s/options.txt", game);
    assert(profile_perms_prepare_file(data, game, "options.txt", out,
                                      sizeof(out), err, sizeof(err)));
    assert(strcmp(out, file) == 0);
    write_file_mode(file, "x", 0600);
    assert(profile_perms_prepare_file(data, game, "options.txt", out,
                                      sizeof(out), err, sizeof(err)));
    assert((mode_of(file) & 0777) == 0666);
    assert(profile_perms_prepare_file(data, game, "config/mod.conf", out,
                                      sizeof(out), err, sizeof(err)));
    assert((mode_of(sub) & 0777) == 0777);
    assert(!profile_perms_prepare_file(data, game, "config", out, sizeof(out),
                                       err, sizeof(err))); // dir leaf
    char symfile[700];
    snprintf(symfile, sizeof(symfile), "%s/options_link.txt", game);
    char targetfile[700];
    snprintf(targetfile, sizeof(targetfile), "%s/outside_target", root);
    write_file_mode(targetfile, "keep", 0644);
    assert(symlink(targetfile, symfile) == 0);
    assert(!profile_perms_prepare_file(data, game, "options_link.txt", out,
                                       sizeof(out), err, sizeof(err)));
    assert((mode_of(targetfile) & 0777) == 0644);
    assert(!profile_perms_prepare_file(data, game, "../escape.txt", out,
                                       sizeof(out), err, sizeof(err)));

    // Generic root-scoped operations used by restore code.
    char groot[600], gchild[700], gff[800];
    snprintf(groot, sizeof(groot), "%s/generic_root", root);
    mkdir_mode(groot, 0700);
    snprintf(gchild, sizeof(gchild), "%s/sub", groot);
    assert(profile_perms_ensure_dir_under(groot, gchild, 0777, true, true, err,
                                          sizeof(err)));
    assert((mode_of(groot) & 0777) == 0700); // root itself not touched
    assert((mode_of(gchild) & 0777) == 0777);
    snprintf(gff, sizeof(gff), "%s/file.bin", gchild);
    write_file_mode(gff, "data", 0644);
    assert(profile_perms_chmod_file_under(groot, gff, 0666, err, sizeof(err)));
    assert((mode_of(gff) & 0777) == 0666);
    // Outside root and symlink targets are rejected.
    assert(!profile_perms_chmod_file_under(groot, targetfile, 0666, err,
                                           sizeof(err)));
    assert((mode_of(targetfile) & 0777) == 0644);
    snprintf(linkpath, sizeof(linkpath), "%s/link.bin", gchild);
    assert(symlink(targetfile, linkpath) == 0);
    assert(!profile_perms_chmod_file_under(groot, linkpath, 0666, err,
                                           sizeof(err)));
    assert((mode_of(targetfile) & 0777) == 0644);

    // Recursive migration: dirs -> 0777, regular files -> 0666, symlinks and
    // specials skipped untouched, nothing outside the profile root touched.
    char mgame[700], msub[800], mfile[900], mlink[900], dlink[900], outdir[700];
    snprintf(mgame, sizeof(mgame), "%s/games/Migrate", data);
    mkdir_mode(mgame, 0755);
    char msub_parent[800];
    snprintf(msub_parent, sizeof(msub_parent), "%s/saves", mgame);
    mkdir_mode(msub_parent, 0755);
    snprintf(msub, sizeof(msub), "%s/World", msub_parent);
    mkdir_mode(msub, 0755);
    snprintf(mfile, sizeof(mfile), "%s/level.dat", msub);
    write_file_mode(mfile, "level", 0644);
    snprintf(mlink, sizeof(mlink), "%s/mod_link.jar", mgame);
    assert(symlink(targetfile, mlink) == 0);
    snprintf(outdir, sizeof(outdir), "%s/outdir", root);
    mkdir_mode(outdir, 0755);
    snprintf(dlink, sizeof(dlink), "%s/dir_link", mgame);
    assert(symlink(outdir, dlink) == 0);
    assert(profile_perms_migrate_root(data, mgame, true, err, sizeof(err)));
    assert((mode_of(mgame) & 0777) == 0777);
    assert((mode_of(msub_parent) & 0777) == 0777);
    assert((mode_of(msub) & 0777) == 0777);
    assert((mode_of(mfile) & 0777) == 0666);
    assert((mode_of(targetfile) & 0777) == 0644);
    assert((mode_of(outdir) & 0777) == 0755);
    unsigned short lmode = 0;
    assert(tessel_lstat_mode(mlink, &lmode) && S_ISLNK((mode_t)lmode));

    // Migration on an existing profile path.
    char mig2[700], mig2file[800];
    snprintf(mig2, sizeof(mig2), "%s/game", data);
    snprintf(mig2file, sizeof(mig2file), "%s/mod.jar", mig2);
    write_file_mode(mig2file, "mod", 0600);
    assert(profile_perms_migrate_root(data, mig2, true, err, sizeof(err)));
    assert((mode_of(mig2) & 0777) == 0777);
    assert((mode_of(mig2file) & 0777) == 0666);
    // Missing profile folder is a successful no-op.
    char missing[700];
    snprintf(missing, sizeof(missing), "%s/games/Missing", data);
    assert(profile_perms_migrate_root(data, missing, true, err, sizeof(err)));
    // Symlink profile root is rejected, target untouched.
    assert(!profile_perms_migrate_root(data, bad_rel, true, err, sizeof(err)));
    assert((mode_of(outside) & 0777) == 0755);

    // Migration stamp: exact version content, regular file only, atomic write.
    char stamp[700];
    snprintf(stamp, sizeof(stamp), "%s/.tessel_profile_perms_version", data);
    assert(!profile_perms_stamp_matches(stamp, "1"));
    assert(profile_perms_stamp_write(stamp, "1"));
    assert((mode_of(stamp) & 0777) == 0644);
    assert(profile_perms_stamp_matches(stamp, "1"));
    assert(!profile_perms_stamp_matches(stamp, "2"));
    write_file_mode(stamp, "1\n", 0644);
    assert(profile_perms_stamp_matches(stamp, "1"));
    write_file_mode(stamp, "2\n", 0644);
    assert(!profile_perms_stamp_matches(stamp, "1"));
    char stamp_target[700], stamp_link[700];
    snprintf(stamp_target, sizeof(stamp_target), "%s/stamp_target", root);
    write_file_mode(stamp_target, "1\n", 0644);
    snprintf(stamp_link, sizeof(stamp_link), "%s/stamp_link", data);
    assert(symlink(stamp_target, stamp_link) == 0);
    assert(!profile_perms_stamp_matches(stamp_link, "1"));
    assert(profile_perms_stamp_write(stamp_link, "1"));
    assert(profile_perms_stamp_matches(stamp_link, "1"));
    assert((mode_of(stamp_target) & 0777) == 0644);
    lmode = 0;
    assert(tessel_lstat_mode(stamp_link, &lmode) && S_ISREG((mode_t)lmode));

    char cmd[700];
    snprintf(cmd, sizeof(cmd), "rm -rf %s", root);
    assert(system(cmd) == 0);
    (void)umask(saved_umask);
    return 0;
}
