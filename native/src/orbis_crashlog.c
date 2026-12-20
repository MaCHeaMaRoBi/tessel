/* Minimal diagnostic crash logger for the legacy LWJGL 3.2.2 native set.
 * Enabled only when /data/tessel/crashlog_enable exists. Logs signal, fault
 * address, FreeBSD/Orbis mcontext RIP/RSP and loaded module ranges to
 * /data/tessel/crash.log, then chains to the previous handler and returns. */
#define _GNU_SOURCE
#include <orbis/libkernel.h>
#include <signal.h>
#include <ucontext.h>
#include <stdint.h>
#include <stddef.h>
#include <unistd.h>

#define CRASH_LOG "/data/tessel/crash.log"

static void append_str(char *b, size_t cap, size_t *n, const char *s) {
    while (s && *s && *n + 1 < cap) b[(*n)++] = *s++;
}
static void append_hex(char *b, size_t cap, size_t *n, uint64_t v) {
    static const char hx[] = "0123456789abcdef";
    char tmp[17];
    int i = 0;
    if (!v) tmp[i++] = '0';
    while (v) { tmp[i++] = hx[v & 15]; v >>= 4; }
    if (*n + 2 < cap) { b[(*n)++] = '0'; b[(*n)++] = 'x'; }
    while (i > 0 && *n + 1 < cap) b[(*n)++] = tmp[--i];
}
static void append_dec(char *b, size_t cap, size_t *n, unsigned long v) {
    char tmp[24];
    int i = 0;
    if (!v) tmp[i++] = '0';
    while (v && i < (int)sizeof(tmp)) { tmp[i++] = (char)('0' + v % 10); v /= 10; }
    while (i > 0 && *n + 1 < cap) b[(*n)++] = tmp[--i];
}
static void flush_log(const char *b, size_t n) {
    if (!n) return;
    int fd = sceKernelOpen(CRASH_LOG, 0x1 | 0x8 | 0x200, 0666);
    if (fd >= 0) {
        sceKernelWrite(fd, b, n);
        sceKernelClose(fd);
    }
}

static struct sigaction g_prev[8];
static int g_have_prev[8];
static const int g_sigs[] = { SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT };
static int g_installed;
static volatile int g_in_handler;

static int sig_index(int sig) {
    for (int i = 0; i < (int)(sizeof(g_sigs) / sizeof(g_sigs[0])); i++)
        if (g_sigs[i] == sig) return i;
    return -1;
}

/* FreeBSD/Orbis amd64 mcontext layout: locate the cs=0x43 / ss=0x3b pair to
 * find the start of the mcontext inside the raw kernel context words. */
static int find_mcontext(const uint64_t *w, int words) {
    for (int i = 21; i + 3 < words; i++) {
        if (w[i] == 0x43u && w[i + 3] == 0x3bu) return i - 21;
    }
    return -1;
}

static void log_map(const char *what, uint64_t a) {
    OrbisKernelVirtualQueryInfo vq;
    for (size_t i = 0; i < sizeof(vq); i++) ((char *)&vq)[i] = 0;
    if (sceKernelVirtualQuery((const void *)(uintptr_t)a, 0, &vq, sizeof(vq)) != 0) {
        char b[160]; size_t n = 0;
        append_str(b, sizeof b, &n, "[map] "); append_str(b, sizeof b, &n, what);
        append_str(b, sizeof b, &n, " "); append_hex(b, sizeof b, &n, a);
        append_str(b, sizeof b, &n, " NOT MAPPED\n");
        flush_log(b, n);
        return;
    }
    char b[320]; size_t n = 0;
    append_str(b, sizeof b, &n, "[map] "); append_str(b, sizeof b, &n, what);
    append_str(b, sizeof b, &n, " "); append_hex(b, sizeof b, &n, a);
    append_str(b, sizeof b, &n, " range "); append_hex(b, sizeof b, &n, (uint64_t)(uintptr_t)vq.unk01);
    append_str(b, sizeof b, &n, ".."); append_hex(b, sizeof b, &n, (uint64_t)(uintptr_t)vq.unk02);
    append_str(b, sizeof b, &n, " prot="); append_hex(b, sizeof b, &n, (uint64_t)(uint32_t)vq.unk04);
    append_str(b, sizeof b, &n, " pool=");
    append_str(b, sizeof b, &n, vq.isDirectMemory ? "direct" : vq.isFlexibleMemory ? "flexible" :
                                      vq.isPooledMemory ? "pooled" : vq.isStack ? "stack" : "other");
    append_str(b, sizeof b, &n, vq.isCommitted ? " committed name=" : " UNCOMMITTED name=");
    char nm[33]; for (int i = 0; i < 32; i++) nm[i] = vq.name[i]; nm[32] = 0;
    append_str(b, sizeof b, &n, nm);
    append_str(b, sizeof b, &n, "\n");
    flush_log(b, n);
}

static void dump_code(uint64_t rip) {
    OrbisKernelVirtualQueryInfo vq;
    for (size_t i = 0; i < sizeof(vq); i++) ((char *)&vq)[i] = 0;
    if (sceKernelVirtualQuery((const void *)(uintptr_t)rip, 0, &vq, sizeof(vq)) != 0) return;
    if (!vq.isCommitted || !(vq.unk04 & 0x01)) return;
    uint64_t lo = (uint64_t)(uintptr_t)vq.unk01;
    uint64_t hi = (uint64_t)(uintptr_t)vq.unk02;
    if (rip < lo || rip >= hi) return;
    uint64_t from = (rip - lo >= 8) ? rip - 8 : lo;
    if (hi - from > 32) hi = from + 32;
    const unsigned char *p = (const unsigned char *)(uintptr_t)from;
    char b[256]; size_t n = 0;
    append_str(b, sizeof b, &n, "[code] ");
    append_hex(b, sizeof b, &n, from);
    append_str(b, sizeof b, &n, ":");
    for (uint64_t a = from; a < hi; a++) {
        append_str(b, sizeof b, &n, " ");
        static const char hx[] = "0123456789abcdef";
        if (n + 2 < sizeof b) { b[n++] = hx[p[a - from] >> 4]; b[n++] = hx[p[a - from] & 15]; }
    }
    append_str(b, sizeof b, &n, "\n");
    flush_log(b, n);
}

static void handler(int sig, siginfo_t *si, void *ctx) {
    if (g_in_handler) _exit(128 + sig);
    g_in_handler = 1;

    char b[2048];
    size_t n = 0;
    uint64_t fault = si ? (uint64_t)(uintptr_t)si->si_addr : 0;
    int code = si ? si->si_code : -1;
    uint64_t rip = 0, rsp = 0, mctx_addr = 0, trapno = 0, err = 0;
    int mc = -1;
    if (ctx) {
        const uint64_t *w = (const uint64_t *)ctx;
        mc = find_mcontext(w, 128);
        if (mc >= 0) {
            /* FreeBSD amd64 mcontext_t word offsets (from orbis-compat). */
            trapno    = w[mc + 16] & 0xffffffffu;
            mctx_addr = w[mc + 17];
            err       = w[mc + 19];
            rip       = w[mc + 20];
            rsp       = w[mc + 23];
        }
    }
    append_str(b, sizeof b, &n, "[crash] sig=");
    append_dec(b, sizeof b, &n, (unsigned long)sig);
    append_str(b, sizeof b, &n, " code=");
    append_dec(b, sizeof b, &n, (unsigned long)(code < 0 ? 0 : code));
    append_str(b, sizeof b, &n, " addr="); append_hex(b, sizeof b, &n, fault);
    append_str(b, sizeof b, &n, " rip="); append_hex(b, sizeof b, &n, rip);
    append_str(b, sizeof b, &n, " rsp="); append_hex(b, sizeof b, &n, rsp);
    append_str(b, sizeof b, &n, " maddr="); append_hex(b, sizeof b, &n, mctx_addr);
    append_str(b, sizeof b, &n, " trapno="); append_dec(b, sizeof b, &n, (unsigned long)trapno);
    append_str(b, sizeof b, &n, " err="); append_hex(b, sizeof b, &n, err);
    append_str(b, sizeof b, &n, " mc="); append_dec(b, sizeof b, &n, (unsigned long)(mc < 0 ? 0 : mc));
    append_str(b, sizeof b, &n, "\n");
    flush_log(b, n);
    n = 0;

    log_map("rip", rip);
    log_map("addr", fault);
    dump_code(rip);

    if (mc < 0 && ctx) {
        const uint64_t *w = (const uint64_t *)ctx;
        for (int i = 0; i < 96 && n < sizeof(b) - 96; i += 4) {
            append_str(b, sizeof b, &n, "[ctx] ");
            for (int j = 0; j < 4 && i + j < 96; j++) {
                append_hex(b, sizeof b, &n, w[i + j]);
                append_str(b, sizeof b, &n, " ");
            }
            append_str(b, sizeof b, &n, "\n");
            if (n > sizeof(b) - 300) { flush_log(b, n); n = 0; }
        }
        flush_log(b, n);
        n = 0;
    }

    OrbisKernelModule mods[160];
    size_t avail = 0;
    if (sceKernelGetModuleList(mods, 160, &avail) >= 0) {
        size_t m = avail < 160 ? avail : 160;
        for (size_t i = 0; i < m; i++) {
            OrbisKernelModuleInfo info;
            for (size_t j = 0; j < sizeof(info); j++) ((char *)&info)[j] = 0;
            info.size = sizeof(info);
            if (sceKernelGetModuleInfo(mods[i], &info) < 0) continue;
            info.name[sizeof(info.name) - 1] = '\0';
            append_str(b, sizeof b, &n, "[mod] ");
            append_str(b, sizeof b, &n, info.name);
            for (uint32_t s = 0; s < info.segmentCount && s < 4; s++) {
                uint64_t base = (uint64_t)(uintptr_t)info.segmentInfo[s].address;
                uint64_t sz = (uint64_t)info.segmentInfo[s].size;
                append_str(b, sizeof b, &n, " s");
                append_dec(b, sizeof b, &n, s);
                append_str(b, sizeof b, &n, "=");
                append_hex(b, sizeof b, &n, base);
                append_str(b, sizeof b, &n, "+");
                append_hex(b, sizeof b, &n, sz);
                if (rip >= base && rip < base + sz) {
                    append_str(b, sizeof b, &n, " rip+");
                    append_hex(b, sizeof b, &n, rip - base);
                }
                if (fault >= base && fault < base + sz) {
                    append_str(b, sizeof b, &n, " addr+");
                    append_hex(b, sizeof b, &n, fault - base);
                }
            }
            append_str(b, sizeof b, &n, "\n");
            if (n > sizeof(b) - 300) { flush_log(b, n); n = 0; }
        }
    }
    flush_log(b, n);
    n = 0;

    int idx = sig_index(sig);
    int chain = (idx >= 0 && g_have_prev[idx]);
    if (chain) {
        const struct sigaction *prev = &g_prev[idx];
        if (prev->sa_flags & SA_SIGINFO) {
            if (prev->sa_sigaction) {
                g_in_handler = 0;
                prev->sa_sigaction(sig, si, ctx);
                char m[64]; size_t mn = 0;
                append_str(m, sizeof m, &mn, "[crash] prev returned sig=");
                append_dec(m, sizeof m, &mn, (unsigned long)sig);
                append_str(m, sizeof m, &mn, "\n");
                flush_log(m, mn);
                return;
            }
        } else if (prev->sa_handler && prev->sa_handler != SIG_IGN &&
                   prev->sa_handler != SIG_DFL) {
            g_in_handler = 0;
            prev->sa_handler(sig);
            char m[64]; size_t mn = 0;
            append_str(m, sizeof m, &mn, "[crash] old returned sig=");
            append_dec(m, sizeof m, &mn, (unsigned long)sig);
            append_str(m, sizeof m, &mn, "\n");
            flush_log(m, mn);
            return;
        }
    }
    _exit(128 + sig);
}

__attribute__((constructor)) static void crashlog_init(void) {
    if (g_installed) return;
    g_installed = 1;
    int fd = sceKernelOpen("/data/tessel/crashlog_enable", 0, 0);
    if (fd < 0) return;
    sceKernelClose(fd);
    for (int i = 0; i < (int)(sizeof(g_sigs) / sizeof(g_sigs[0])); i++) {
        struct sigaction sa;
        for (size_t j = 0; j < sizeof(sa); j++) ((char *)&sa)[j] = 0;
        sa.sa_sigaction = handler;
        sa.sa_flags = SA_SIGINFO | SA_NODEFER | SA_ONSTACK;
        sigemptyset(&sa.sa_mask);
        int32_t rc = sigaction(g_sigs[i], &sa, &g_prev[i]);
        if (rc == 0) g_have_prev[i] = 1;
        char b[160];
        size_t n = 0;
        append_str(b, sizeof b, &n, "[crash] install sig=");
        append_dec(b, sizeof b, &n, (unsigned long)g_sigs[i]);
        append_str(b, sizeof b, &n, " rc=");
        append_dec(b, sizeof b, &n, (unsigned long)(rc < 0 ? 0 : rc));
        append_str(b, sizeof b, &n, " prev=");
        append_hex(b, sizeof b, &n, (uint64_t)(uintptr_t)g_prev[i].sa_handler);
        append_str(b, sizeof b, &n, " flags=");
        append_hex(b, sizeof b, &n, (uint64_t)(uint32_t)g_prev[i].sa_flags);
        append_str(b, sizeof b, &n, "\n");
        flush_log(b, n);
    }
}
