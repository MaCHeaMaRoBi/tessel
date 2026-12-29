#include "usb_import.h"

#include <cassert>
#include <cerrno>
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

static void write_bytes(const char *path, const std::vector<unsigned char> &d) {
    FILE *f = fopen(path, "wb");
    assert(f);
    if (!d.empty()) assert(fwrite(d.data(), 1, d.size(), f) == d.size());
    fclose(f);
}

static void write_text(const char *path, const char *s) {
    write_bytes(path, std::vector<unsigned char>(s, s + strlen(s)));
}

static std::string read_text(const char *path) {
    FILE *f = fopen(path, "rb");
    assert(f);
    std::string out;
    char b[1024];
    size_t n;
    while ((n = fread(b, 1, sizeof(b), f)) > 0) out.append(b, n);
    fclose(f);
    return out;
}

static void put16(std::vector<unsigned char> &b, unsigned v) {
    b.push_back((unsigned char)(v & 0xff));
    b.push_back((unsigned char)((v >> 8) & 0xff));
}
static void put32(std::vector<unsigned char> &b, unsigned v) {
    put16(b, v & 0xffff);
    put16(b, (v >> 16) & 0xffff);
}

static std::vector<unsigned char> make_zip(const std::string &name,
                                          const std::string &data) {
    std::vector<unsigned char> b;
    put32(b, 0x04034b50); put16(b, 20); put16(b, 0); put16(b, 0);
    put16(b, 0); put16(b, 0); put32(b, 0);
    put32(b, (unsigned)data.size()); put32(b, (unsigned)data.size());
    put16(b, (unsigned)name.size()); put16(b, 0);
    b.insert(b.end(), name.begin(), name.end());
    b.insert(b.end(), data.begin(), data.end());
    size_t cd_off = b.size();
    put32(b, 0x02014b50); put16(b, 20); put16(b, 20); put16(b, 0); put16(b, 0);
    put16(b, 0); put16(b, 0); put32(b, 0);
    put32(b, (unsigned)data.size()); put32(b, (unsigned)data.size());
    put16(b, (unsigned)name.size()); put16(b, 0); put16(b, 0);
    put16(b, 0); put16(b, 0); put32(b, 0); put32(b, 0);
    b.insert(b.end(), name.begin(), name.end());
    unsigned cd_size = (unsigned)(b.size() - cd_off);
    put32(b, 0x06054b50); put16(b, 0); put16(b, 0); put16(b, 1); put16(b, 1);
    put32(b, cd_size); put32(b, (unsigned)cd_off); put16(b, 0);
    return b;
}

static bool has_staging_entries(const char *game_dir) {
    DIR *d = opendir(game_dir);
    assert(d);
    bool found = false;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strncmp(e->d_name, ".tessel-import-", 15) == 0) found = true;
    }
    closedir(d);
    return found;
}

int main() {
    char root_tmpl[] = "/tmp/tessel_usb_import_test_XXXXXX";
    char *root = mkdtemp(root_tmpl);
    assert(root);
    char cmd[512];
    snprintf(cmd, sizeof(cmd), "rm -rf %s/t", root);
    assert(system(cmd) == 0);

    std::string base(root);
    std::string mount = base + "/mount0";
    std::string usb = mount + "/tessel";
    std::string game = base + "/game";
    mkdir_p(mount.c_str());
    mkdir_p(usb.c_str());
    mkdir_p(game.c_str());
    const char *mods = "/mods";
    const char *rp = "/resourcepacks";
    const char *sp = "/shaderpacks";
    const char *wl = "/worlds";
    mkdir_p((usb + mods).c_str());
    mkdir_p((usb + rp).c_str());
    mkdir_p((usb + sp).c_str());
    mkdir_p((usb + wl).c_str());

    // Discovery through a mount list and rejection of a symlinked tessel.
    const char *mounts[] = {base.c_str(), mount.c_str()};
    char found[USB_IMPORT_PATH_MAX] = "";
    assert(usb_import_discover(mounts, 2, found, sizeof(found)));
    assert(usb == found);
    std::string badmount = base + "/badmount";
    mkdir_p(badmount.c_str());
    std::string badlink = badmount + "/tessel";
    assert(symlink(usb.c_str(), badlink.c_str()) == 0);
    const char *onlybad[] = {badmount.c_str()};
    assert(!usb_import_discover(onlybad, 1, found, sizeof(found)));

    // Per-mount discovery diagnostics record existence, type and errno for
    // both the mount and its tessel/ folder without requiring console paths.
    std::string missing_mount = base + "/missing_mount";
    const char *probe_mounts[] = {
        missing_mount.c_str(), mount.c_str(), badmount.c_str(),
    };
    UsbDiscovery disc;
    memset(&disc, 0x5a, sizeof(disc));
    assert(usb_import_discover_ex(probe_mounts, 3, &disc));
    assert(disc.found && strcmp(disc.root, usb.c_str()) == 0);
    assert(disc.check_count == 3);
    assert(strcmp(disc.checks[0].mount, missing_mount.c_str()) == 0);
    assert(strcmp(disc.checks[0].tessel, (missing_mount + "/tessel").c_str()) == 0);
    assert(!disc.checks[0].mount_exists && disc.checks[0].mount_errno == ENOENT);
    assert(!disc.checks[0].tessel_exists && disc.checks[0].tessel_errno == ENOENT);
    assert(disc.checks[1].mount_exists && disc.checks[1].mount_is_dir);
    assert(disc.checks[1].mount_errno == 0 && !disc.checks[1].mount_is_symlink);
    assert(disc.checks[1].tessel_exists && disc.checks[1].tessel_is_dir);
    assert(disc.checks[1].tessel_errno == 0 && !disc.checks[1].tessel_is_symlink);
    assert(disc.checks[2].mount_exists && disc.checks[2].mount_is_dir);
    assert(disc.checks[2].tessel_exists && disc.checks[2].tessel_is_symlink);
    assert(!disc.checks[2].tessel_is_dir && disc.checks[2].tessel_errno == 0);

    // The fixed mount list and /mnt probe fill all eight entries.
    UsbDiscovery sys_disc;
    memset(&sys_disc, 0, sizeof(sys_disc));
    (void)usb_import_find_usb_ex(&sys_disc);
    assert(sys_disc.check_count == USB_IMPORT_MAX_MOUNTS);
    assert(strcmp(sys_disc.checks[0].mount, "/mnt/usb0") == 0);
    assert(strcmp(sys_disc.checks[7].mount, "/mnt/usb7") == 0);
    assert(sys_disc.mnt_errno >= 0);

    // The not-found message names the exact paths checked and errno results.
    UsbDiscovery notfound;
    memset(&notfound, 0, sizeof(notfound));
    notfound.mnt_errno = -1;
    notfound.check_count = USB_IMPORT_MAX_MOUNTS;
    for (int i = 0; i < USB_IMPORT_MAX_MOUNTS; i++) {
        UsbMountCheck &mc = notfound.checks[i];
        snprintf(mc.mount, sizeof(mc.mount), "/mnt/usb%d", i);
        snprintf(mc.tessel, sizeof(mc.tessel), "/mnt/usb%d/tessel", i);
        mc.mount_errno = ENOENT;
        mc.tessel_errno = ENOENT;
    }
    notfound.mnt_errno = ENOENT;
    char nfmsg[USB_IMPORT_ERROR_MAX];
    usb_import_format_not_found(&notfound, nfmsg, sizeof(nfmsg));
    assert(strstr(nfmsg, "Checked /mnt/usb0..7/tessel") != NULL);
    assert(strstr(nfmsg, "/mnt=ENOENT(") != NULL);
    assert(strstr(nfmsg, "all tessel/ checks=ENOENT(") != NULL);
    assert(strstr(nfmsg, "not visible to the app sandbox") != NULL);

    UsbDiscovery one_missing;
    memset(&one_missing, 0, sizeof(one_missing));
    one_missing.mnt_errno = 0;
    one_missing.mnt_exists = true;
    one_missing.check_count = 1;
    snprintf(one_missing.checks[0].mount, sizeof(one_missing.checks[0].mount),
             "%s", missing_mount.c_str());
    snprintf(one_missing.checks[0].tessel, sizeof(one_missing.checks[0].tessel),
             "%s", (missing_mount + "/tessel").c_str());
    one_missing.checks[0].mount_errno = ENOENT;
    one_missing.checks[0].tessel_errno = ENOENT;
    usb_import_format_not_found(&one_missing, nfmsg, sizeof(nfmsg));
    assert(strstr(nfmsg, (missing_mount + "/tessel").c_str()) != NULL);
    assert(strstr(nfmsg, "/mnt=visible") != NULL);
    assert(strstr(nfmsg, "ENOENT(") != NULL);
    assert(strstr(nfmsg, "not visible") == NULL);
    usb_import_format_not_found(NULL, nfmsg, sizeof(nfmsg));
    assert(strstr(nfmsg, "no paths checked") != NULL);

    // Build a valid USB tessel layout plus bad/unsafe entries.
    std::string goodjar = usb + mods + "/good.jar";
    write_bytes(goodjar.c_str(), make_zip("fabric.mod.json", "{}"));
    std::string badjar = usb + mods + "/bad.jar";
    write_text(badjar.c_str(), "not a zip");
    write_text((usb + mods + "/readme.txt").c_str(), "ignored");
    std::string linkjar = usb + mods + "/link.jar";
    assert(symlink(goodjar.c_str(), linkjar.c_str()) == 0);
    std::string longname = usb + mods + "/";
    longname += std::string(140, 'a') + ".jar";
    write_bytes(longname.c_str(), make_zip("a", "a"));
    std::string nlname = usb + mods + "/bad\nname.jar";
    write_bytes(nlname.c_str(), make_zip("a", "a"));

    std::string goodpack = usb + rp + "/pack.zip";
    write_bytes(goodpack.c_str(), make_zip("pack.mcmeta", "{}"));
    std::string packdir = usb + rp + "/FolderPack";
    mkdir_p(packdir.c_str());
    write_text((packdir + "/pack.mcmeta").c_str(), "{}");
    write_text((packdir + "/.hidden").c_str(), "skip");
    std::string badpack = usb + rp + "/badpack.zip";
    write_bytes(badpack.c_str(), std::vector<unsigned char>({(unsigned char)'P',(unsigned char)'K',3,4,'t','r','u','n','c'}));

    std::string goodshader = usb + sp + "/shader.zip";
    write_bytes(goodshader.c_str(), make_zip("shaders/a.glsl", "void main(){}"));
    std::string shaderdir = usb + sp + "/ShaderFolder";
    mkdir_p((shaderdir + "/shaders").c_str());
    write_text((shaderdir + "/shaders/a.glsl").c_str(), "void main(){}");
    std::string badshader = usb + sp + "/NoShaders";
    mkdir_p(badshader.c_str());
    write_text((badshader + "/a.txt").c_str(), "x");

    std::string world = usb + wl + "/MyWorld";
    mkdir_p((world + "/region").c_str());
    write_text((world + "/level.dat").c_str(), "level-data");
    write_text((world + "/region/r.0.0.mca").c_str(), "region-data");
    write_text((world + "/.hidden").c_str(), "hidden");
    std::string badworld = usb + wl + "/NoLevel";
    mkdir_p(badworld.c_str());
    write_text((badworld + "/region.bin").c_str(), "x");
    // A world containing a symlink must be rejected rather than followed.
    std::string symworld = usb + wl + "/SymWorld";
    mkdir_p(symworld.c_str());
    write_text((symworld + "/level.dat").c_str(), "l");
    assert(symlink(goodjar.c_str(), (symworld + "/link.bin").c_str()) == 0);

    // Pre-existing destinations (file and world folder) trigger conflicts.
    mkdir_p((game + "/mods").c_str());
    write_text((game + "/mods/good.jar").c_str(), "OLD");
    mkdir_p((game + "/saves/MyWorld").c_str());
    write_text((game + "/saves/MyWorld/old.txt").c_str(), "OLDWORLD");

    UsbImportPlan plan;
    char err[256] = "";
    assert(usb_import_scan(usb.c_str(), game.c_str(), &plan, err, sizeof(err),
                           NULL, NULL, NULL, NULL));
    assert(!plan.error[0]);
    assert(plan.valid_count == 6); // good.jar, pack.zip, FolderPack, shader.zip, ShaderFolder, MyWorld
    assert(plan.invalid_count >= 8);
    assert(plan.conflict_count == 2);
    assert(plan.free_known && plan.space_ok);
    assert(plan.total_bytes > 0 && plan.total_files >= 5);
    bool saw_good = false, saw_bad = false, saw_sym = false, saw_unsafe = false;
    bool saw_world = false, saw_badworld = false, saw_symworld = false;
    for (int i = 0; i < plan.count; i++) {
        const UsbImportItem &it = plan.items[i];
        if (it.valid && strcmp(it.name, "good.jar") == 0) {
            saw_good = true;
            assert(it.conflict && it.kind == USB_IMPORT_KIND_MOD);
        }
        if (!it.valid && strcmp(it.name, "bad.jar") == 0) saw_bad = true;
        if (!it.valid && strcmp(it.name, "link.jar") == 0) {
            saw_sym = true;
            assert(strstr(it.error, "symlink") != NULL);
        }
        if (!it.valid && strstr(it.error, "unsafe") != NULL) saw_unsafe = true;
        if (it.valid && strcmp(it.name, "MyWorld") == 0) {
            saw_world = true;
            assert(it.kind == USB_IMPORT_KIND_WORLD && it.is_dir);
            // level.dat + region/r.0.0.mca; hidden file skipped.
            assert(it.file_count == 2);
        }
        if (!it.valid && strcmp(it.name, "NoLevel") == 0) saw_badworld = true;
        if (!it.valid && strcmp(it.name, "SymWorld") == 0) saw_symworld = true;
    }
    assert(saw_good && saw_bad && saw_sym && saw_unsafe);
    assert(saw_world && saw_badworld && saw_symworld);

    // Zip validator rejects corrupt/unsafe archives directly.
    char zerr[128] = "";
    assert(usb_import_validate_zip(goodpack.c_str(), 0, zerr, sizeof(zerr)));
    assert(!usb_import_validate_zip(badjar.c_str(), 0, zerr, sizeof(zerr)));
    std::vector<unsigned char> trav = make_zip("../evil", "x");
    std::string travpath = base + "/trav.zip";
    write_bytes(travpath.c_str(), trav);
    assert(!usb_import_validate_zip(travpath.c_str(), 0, zerr, sizeof(zerr)));

    // Without overwrite confirmation, conflict refuses and changes nothing.
    assert(!usb_import_copy(&plan, false, err, sizeof(err), NULL, NULL, NULL,
                            NULL));
    assert(strstr(err, "overwrite") != NULL);
    assert(read_text((game + "/mods/good.jar").c_str()) == "OLD");
    assert(!has_staging_entries(game.c_str()));

    // USB source snapshot: copy must never modify the stick.
    std::string good_before = read_text(goodjar.c_str());
    std::string world_before = read_text((world + "/region/r.0.0.mca").c_str());

    // Successful overwrite-copy of all valid items.
    assert(usb_import_copy(&plan, true, err, sizeof(err), NULL, NULL, NULL,
                           NULL));
    assert(read_text((game + "/mods/good.jar").c_str()) == good_before);
    assert(read_text((game + "/resourcepacks/pack.zip").c_str()) != "");
    assert(read_text((game + "/resourcepacks/FolderPack/pack.mcmeta").c_str()) == "{}");
    assert(access((game + "/resourcepacks/FolderPack/.hidden").c_str(), F_OK) != 0);
    assert(read_text((game + "/shaderpacks/ShaderFolder/shaders/a.glsl").c_str()) ==
           "void main(){}");
    assert(read_text((game + "/saves/MyWorld/level.dat").c_str()) == "level-data");
    assert(read_text((game + "/saves/MyWorld/region/r.0.0.mca").c_str()) ==
           "region-data");
    assert(access((game + "/saves/MyWorld/.hidden").c_str(), F_OK) != 0);
    assert(access((game + "/saves/MyWorld/old.txt").c_str(), F_OK) != 0);
    assert(!has_staging_entries(game.c_str()));
    assert(read_text(goodjar.c_str()) == good_before);
    assert(read_text((world + "/region/r.0.0.mca").c_str()) == world_before);

    // Cancel during copy leaves no staging/target partials and leaves the old
    // destination intact.
    std::string bigsrc = usb + mods + "/big.jar";
    std::vector<unsigned char> bigzip = make_zip("data.bin", std::string(200000, 'x'));
    write_bytes(bigsrc.c_str(), bigzip);
    UsbImportPlan plan2;
    assert(usb_import_scan(usb.c_str(), game.c_str(), &plan2, err, sizeof(err),
                           NULL, NULL, NULL, NULL));
    mkdir_p((game + "/mods").c_str());
    write_text((game + "/mods/big.jar").c_str(), "OLDBIG");
    struct CancelCtx { int calls; } cctx = {0};
    auto cancel_cb = [](void *p) -> bool {
        CancelCtx *c = (CancelCtx *)p;
        c->calls++;
        return c->calls > 2;
    };
    assert(!usb_import_copy(&plan2, true, err, sizeof(err), NULL, NULL,
                            cancel_cb, &cctx));
    assert(strstr(err, "cancel") != NULL);
    assert(read_text((game + "/mods/big.jar").c_str()) == "OLDBIG");
    assert(!has_staging_entries(game.c_str()));

    // Retry after restoring plan (cancel left no visible changes): copy works.
    assert(usb_import_copy(&plan2, true, err, sizeof(err), NULL, NULL, NULL,
                           NULL));
    assert(read_text((game + "/mods/big.jar").c_str()).size() == bigzip.size());

    // Missing/unsafe roots fail safely.
    UsbImportPlan badplan;
    std::string missing = base + "/missing_tessel";
    assert(!usb_import_scan(missing.c_str(), game.c_str(), &badplan, err,
                            sizeof(err), NULL, NULL, NULL, NULL));
    assert(!usb_import_copy(&plan, false, err, sizeof(err), NULL, NULL,
                            [](void *) { return true; }, NULL));
    assert(!usb_import_valid_name(""));
    assert(!usb_import_valid_name(".hidden"));
    assert(!usb_import_valid_name("a/b"));
    assert(!usb_import_valid_name("a\\b"));
    assert(!usb_import_valid_name("bad\nname"));
    assert(usb_import_valid_name("My World 1.20.1.zip"));

    snprintf(cmd, sizeof(cmd), "rm -rf %s", root);
    assert(system(cmd) == 0);
    printf("usb_import_test OK\n");
    return 0;
}
