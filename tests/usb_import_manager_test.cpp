#include "usb_import_manager.h"

#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

static std::string g_log;

void logf(const char *fmt, ...) {
    char buf[768];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    g_log += buf;
    g_log += "\n";
}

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

static void put16(std::vector<unsigned char> &b, unsigned v) {
    b.push_back((unsigned char)(v & 0xff));
    b.push_back((unsigned char)((v >> 8) & 0xff));
}
static void put32(std::vector<unsigned char> &b, unsigned v) {
    put16(b, v & 0xffff);
    put16(b, (v >> 16) & 0xffff);
}

static std::vector<unsigned char> make_zip(void) {
    const char *name = "fabric.mod.json";
    const char *data = "{}";
    std::vector<unsigned char> b;
    put32(b, 0x04034b50); put16(b, 20); put16(b, 0); put16(b, 0);
    put16(b, 0); put16(b, 0); put32(b, 0); put32(b, 2); put32(b, 2);
    put16(b, (unsigned)strlen(name)); put16(b, 0);
    b.insert(b.end(), name, name + strlen(name));
    b.insert(b.end(), data, data + strlen(data));
    size_t cd_off = b.size();
    put32(b, 0x02014b50); put16(b, 20); put16(b, 20); put16(b, 0); put16(b, 0);
    put16(b, 0); put16(b, 0); put32(b, 0); put32(b, 2); put32(b, 2);
    put16(b, (unsigned)strlen(name)); put16(b, 0); put16(b, 0); put16(b, 0);
    put16(b, 0); put32(b, 0); put32(b, 0);
    b.insert(b.end(), name, name + strlen(name));
    unsigned cd_size = (unsigned)(b.size() - cd_off);
    put32(b, 0x06054b50); put16(b, 0); put16(b, 0); put16(b, 1); put16(b, 1);
    put32(b, cd_size); put32(b, (unsigned)cd_off); put16(b, 0);
    return b;
}

int main() {
    char tmpl[] = "/tmp/tessel_usb_mgr_test_XXXXXX";
    char *root = mkdtemp(tmpl);
    assert(root);
    std::string base(root);
    std::string tessel = base + "/usb/tessel";
    std::string game = base + "/game";
    mkdir_p((tessel + "/mods").c_str());
    mkdir_p(game.c_str());
    std::vector<unsigned char> zip = make_zip();
    std::string mod = tessel + "/mods/mgr.jar";
    FILE *f = fopen(mod.c_str(), "wb");
    assert(f);
    assert(fwrite(zip.data(), 1, zip.size(), f) == zip.size());
    fclose(f);
    // A scan of the fixed /mnt/usb0..7 mounts logs each probe with errno and
    // reports what was checked when nothing is found.
    assert(usb_import_manager_scan_begin(game.c_str()) == 0);
    int t = 0;
    int spins = 0;
    while (spins++ < 5000) {
        t = usb_import_manager_tick();
        if (t == 2) break;
        usleep(1000);
    }
    assert(t == 2);
    UsbImportStatus scan_st;
    usb_import_manager_snapshot(&scan_st);
    assert(g_log.find("usb: sandbox probe /mnt") != std::string::npos);
    for (int i = 0; i < 8; i++) {
        char needle[64];
        snprintf(needle, sizeof(needle), "usb: probe mount=/mnt/usb%d ", i);
        assert(g_log.find(needle) != std::string::npos);
    }
    assert(g_log.find("tessel=/mnt/usb0/tessel") != std::string::npos);
    assert(g_log.find("tessel_errno=") != std::string::npos);
    if (scan_st.phase == USB_IMPORT_PHASE_ERROR) {
        assert(strstr(scan_st.message, "Checked /mnt/usb0..7/tessel") != NULL);
    }
    usb_import_manager_stop();

    UsbImportPlan plan;
    char err[256] = "";
    assert(usb_import_scan(tessel.c_str(), game.c_str(), &plan, err,
                           sizeof(err), NULL, NULL, NULL, NULL));
    assert(plan.valid_count == 1);
    assert(usb_import_manager_copy_begin(&plan, false) == 0);
    assert(usb_import_manager_busy());
    t = 0;
    spins = 0;
    while (spins++ < 5000) {
        t = usb_import_manager_tick();
        if (t == 2) break;
        usleep(1000);
    }
    assert(t == 2);
    UsbImportStatus st;
    usb_import_manager_snapshot(&st);
    assert(st.op == USB_IMPORT_OP_COPY);
    assert(st.phase == USB_IMPORT_PHASE_DONE);
    assert(strstr(st.message, "Imported 1 item") != NULL);
    std::string out = game + "/mods/mgr.jar";
    assert(access(out.c_str(), F_OK) == 0);
    usb_import_manager_stop();
    char cmd[512];
    snprintf(cmd, sizeof(cmd), "rm -rf %s", root);
    assert(system(cmd) == 0);
    printf("usb_import_manager_test OK\n");
    return 0;
}
