#include "crash_report.h"
#include "fs_util.h"

#include <algorithm>
#include <cerrno>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>
#include <vector>

static bool ci_eq_n(const char *a, const char *b, size_t n) {
    for (size_t i = 0; i < n; i++) {
        unsigned char ca = (unsigned char)a[i];
        unsigned char cb = (unsigned char)b[i];
        if (ca >= 'A' && ca <= 'Z') ca = (unsigned char)(ca - 'A' + 'a');
        if (cb >= 'A' && cb <= 'Z') cb = (unsigned char)(cb - 'A' + 'a');
        if (ca != cb) return false;
    }
    return true;
}

static bool starts_with(const char *s, const char *prefix) {
    return strncmp(s, prefix, strlen(prefix)) == 0;
}

static bool is_word_char(unsigned char c) {
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') ||
           (c >= 'a' && c <= 'z') || c == '_';
}

static const char *trim_left(const char *s) {
    while (*s == ' ' || *s == '\t') s++;
    return s;
}

static void trim_right_in_place(char *s) {
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t')) s[--n] = '\0';
}

bool crash_game_dir_valid(const char *game_dir) {
    if (!game_dir || !game_dir[0]) return false;
    if (strcmp(game_dir, "/data/tessel/game") == 0) return true;
    static const char prefix[] = "/data/tessel/games/";
    if (!starts_with(game_dir, prefix)) return false;
    const char *name = game_dir + sizeof(prefix) - 1;
    size_t n = strlen(name);
    if (n == 0 || n >= CRASH_NAME_MAX || name[0] == '.') return false;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)name[i];
        bool ok = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') ||
                  (c >= 'a' && c <= 'z') || c == '.' || c == '_' || c == '-';
        if (!ok) return false;
    }
    return true;
}

bool crash_safe_game_dir(const char *game_dir) {
    if (!game_dir || !game_dir[0] || game_dir[0] != '/') return false;
    size_t n = strlen(game_dir);
    if (n >= 256) return false;
    if (strstr(game_dir, "//") != NULL) return false;
    const char *p = game_dir;
    while (*p) {
        if (*p == '/') {
            p++;
            if (*p == '/') return false;  // no empty component
            continue;
        }
        const char *q = p;
        while (*q && *q != '/') q++;
        size_t len = (size_t)(q - p);
        if (len == 0) return false;
        if ((len == 1 && p[0] == '.') ||
            (len == 2 && p[0] == '.' && p[1] == '.'))
            return false;
        for (size_t i = 0; i < len; i++) {
            unsigned char c = (unsigned char)p[i];
            if (c < 0x20 || c == 0x7f || c == '\\') return false;
        }
        p = q;
        if (*p == '/') p++;
    }
    return true;
}

bool crash_latest_log_path(const char *game_dir, char *out, size_t out_sz) {
    if (!out || out_sz == 0) return false;
    out[0] = '\0';
    if (!crash_safe_game_dir(game_dir)) return false;
    int n = snprintf(out, out_sz, "%s/logs/latest.log", game_dir);
    return n > 0 && (size_t)n < out_sz;
}

bool crash_valid_report_name(const char *name) {
    if (!name || !name[0]) return false;
    size_t n = strlen(name);
    if (n <= 4 || n >= CRASH_NAME_MAX || name[0] == '.') return false;
    const char *ext = name + n - 4;
    if (ext[0] != '.' ||
        (ext[1] != 't' && ext[1] != 'T') ||
        (ext[2] != 'x' && ext[2] != 'X') ||
        (ext[3] != 't' && ext[3] != 'T'))
        return false;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)name[i];
        if (c < 0x20 || c == 0x7f || c == '/' || c == '\\') return false;
    }
    return true;
}

static bool is_dir_nofollow(const char *path) {
    unsigned short mode = 0;
    if (!tessel_lstat_mode(path, &mode)) return false;
    return S_ISDIR((mode_t)mode);
}

static bool is_regular_nofollow(const char *path) {
    unsigned short mode = 0;
    if (!tessel_lstat_mode(path, &mode)) return false;
    return S_ISREG((mode_t)mode);
}

bool crash_newest_report(const char *game_dir, char *name, size_t name_sz,
                         int *count_out) {
    if (name && name_sz) name[0] = '\0';
    if (count_out) *count_out = 0;
    if (!crash_safe_game_dir(game_dir)) return false;
    char dir[512];
    int dn = snprintf(dir, sizeof(dir), "%s/crash-reports", game_dir);
    if (dn <= 0 || (size_t)dn >= sizeof(dir) || !is_dir_nofollow(dir))
        return false;
    DIR *d = opendir(dir);
    if (!d) return false;
    std::vector<std::string> found;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (!crash_valid_report_name(e->d_name)) continue;
        char full[800];
        int fn = snprintf(full, sizeof(full), "%s/%s", dir, e->d_name);
        if (fn <= 0 || (size_t)fn >= sizeof(full)) continue;
        if (!is_regular_nofollow(full)) continue;
        if (found.size() < 256) found.push_back(e->d_name);
    }
    closedir(d);
    if (count_out) *count_out = (int)found.size();
    if (found.empty()) return false;
    // Minecraft crash-report names are timestamped; descending lexical order
    // selects the newest without relying on PS4 st_mtime.
    std::sort(found.begin(), found.end(),
              [](const std::string &a, const std::string &b) { return a > b; });
    if (name && name_sz)
        snprintf(name, name_sz, "%s", found[0].c_str());
    return true;
}

// ---------------------------------------------------------------------------
// Sanitizing / redaction
// ---------------------------------------------------------------------------

struct OutBuf {
    std::string s;
    size_t cap;
    OutBuf(size_t out_sz) : cap(out_sz > 1 ? out_sz - 1 : 0) {}
    void append(const char *p, size_t n) {
        if (!p || n == 0 || s.size() >= cap) return;
        size_t room = cap - s.size();
        if (n > room) n = room;
        s.append(p, n);
    }
    void append(const char *p) { append(p, strlen(p)); }
};

static std::string sanitize_input(const char *in) {
    std::string s;
    if (!in) return s;
    size_t n = strlen(in);
    if (n > 16384) n = 16384;  // bounded; visible output is capped far lower
    s.reserve(n);
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)in[i];
        if (c == 0x1b) {
            // Strip ANSI/CSI escape sequences.
            if (i + 1 < n && in[i + 1] == '[') {
                i += 2;
                while (i < n) {
                    unsigned char f = (unsigned char)in[i];
                    if (f >= 0x40 && f <= 0x7e) break;
                    i++;
                }
            } else if (i + 1 < n) {
                i++;
            }
            continue;
        }
        if (c == '\t') {
            s.append(4, ' ');
        } else if (c == '\r' || c == '\n') {
            s.push_back(' ');
        } else if (c < 0x20 || c == 0x7f) {
            s.push_back(' ');
        } else {
            s.push_back((char)c);
        }
    }
    return s;
}

static void redact_literals(std::string &s, const char *const *literals,
                            int n_literals) {
    if (!literals || n_literals <= 0) return;
    for (int li = 0; li < n_literals; li++) {
        const char *lit = literals[li];
        if (!lit) continue;
        size_t ln = strlen(lit);
        if (ln < 3) continue;
        size_t pos = 0;
        while (pos + ln <= s.size()) {
            bool match = ci_eq_n(s.data() + pos, lit, ln);
            if (match) {
                bool before_ok = (pos == 0) ||
                                 !is_word_char((unsigned char)s[pos - 1]);
                bool after_ok = (pos + ln == s.size()) ||
                                !is_word_char((unsigned char)s[pos + ln]);
                if (before_ok && after_ok) {
                    s.replace(pos, ln, "<redacted>");
                    pos += strlen("<redacted>");
                    continue;
                }
            }
            pos++;
        }
    }
}

struct SensitiveKey {
    const char *key;
    bool rest_of_line;
    bool allow_space_delim;
};

static const SensitiveKey SENSITIVE_KEYS[] = {
    {"mc_access_token", false, false},
    {"refresh_token", false, false},
    {"access_token", false, false},
    {"client_secret", false, false},
    {"device_code", false, false},
    {"profile_name", false, false},
    {"player_name", false, false},
    {"set-cookie", true, false},
    {"accessToken", false, true},
    {"refreshToken", false, false},
    {"clientSecret", false, false},
    {"client_id", false, false},
    {"clientId", false, true},
    {"deviceCode", false, false},
    {"profileName", false, false},
    {"playerName", false, false},
    {"user_code", false, false},
    {"userCode", false, false},
    {"authorization", true, false},
    {"username", false, true},
    {"password", true, false},
    {"secret", false, false},
    {"cookie", true, false},
    {"session", true, false},
    {"email", false, true},
    {"token", false, false},
    {"xuid", false, true},
    {"uuid", false, true},
    {"bearer", false, true},
    {"setting user", false, false},
    {"xbl3.0", false, true},
};

static void redact_keys(std::string &s) {
    std::string out;
    out.reserve(s.size());
    size_t i = 0;
    while (i < s.size()) {
        // URL query parameter ?code= / &code= (OAuth device/auth code).
        if ((s[i] == '?' || s[i] == '&') && i + 5 <= s.size() &&
            ci_eq_n(s.data() + i + 1, "code=", 5)) {
            out.push_back(s[i]);
            out.append("code=<redacted>");
            i += 6;
            while (i < s.size() && s[i] != '&' && s[i] != ' ' &&
                   s[i] != '\t' && s[i] != '"' && s[i] != '\'')
                i++;
            continue;
        }

        bool before_ok = (i == 0) || !is_word_char((unsigned char)s[i - 1]);
        size_t matched = 0;
        const SensitiveKey *sk = NULL;
        if (before_ok) {
            for (size_t k = 0; k < sizeof(SENSITIVE_KEYS) / sizeof(SENSITIVE_KEYS[0]);
                 k++) {
                const SensitiveKey &cand = SENSITIVE_KEYS[k];
                size_t klen = strlen(cand.key);
                if (i + klen > s.size()) continue;
                if (!ci_eq_n(s.data() + i, cand.key, klen)) continue;
                // Reject matches inside a longer word/key.
                if (i + klen < s.size() &&
                    is_word_char((unsigned char)s[i + klen]))
                    continue;
                matched = klen;
                sk = &cand;
                break;
            }
        }
        if (!sk) {
            out.push_back(s[i++]);
            continue;
        }

        size_t j = i + matched;
        if (j < s.size() && (s[j] == '"' || s[j] == '\'')) j++;
        size_t k = j;
        while (k < s.size() && (s[k] == ' ' || s[k] == '\t')) k++;
        bool has_sep = (k < s.size() && (s[k] == '=' || s[k] == ':'));
        bool after_dashdash = (i >= 2 && s[i - 1] == '-' && s[i - 2] == '-');
        bool space_delim =
            (sk->allow_space_delim || after_dashdash) &&
            (j < s.size() && (s[j] == ' ' || s[j] == '\t')) && !has_sep;
        if (!has_sep && !space_delim) {
            out.push_back(s[i++]);
            continue;
        }
        size_t vstart = has_sep ? k + 1 : k;
        // Append the key and punctuation/spacing up to the value.
        while (vstart < s.size() && (s[vstart] == ' ' || s[vstart] == '\t'))
            vstart++;
        out.append(s.data() + i, vstart - i);
        if (vstart >= s.size()) {
            i = s.size();
            break;
        }
        char q = s[vstart];
        if (q == '"' || q == '\'') {
            out.push_back(q);
            out.append("<redacted>");
            size_t end = vstart + 1;
            while (end < s.size() && s[end] != q) end++;
            if (end < s.size()) {
                out.push_back(q);
                end++;
            }
            i = end;
            continue;
        }
        if (sk->rest_of_line) {
            out.append("<redacted>");
            i = s.size();
            break;
        }
        size_t end = vstart;
        while (end < s.size()) {
            unsigned char c = (unsigned char)s[end];
            if (c == ' ' || c == '\t' || c == '&' || c == ',' || c == ';' ||
                c == '}' || c == ']' || c == ')' || c == '"' || c == '\'' ||
                c == '\r' || c == '\n')
                break;
            end++;
        }
        if (end == vstart) end = vstart + 1;  // always make progress
        out.append("<redacted>");
        i = end;
    }
    s.swap(out);
}

static void redact_jwt_shapes(std::string &s) {
    std::string out;
    out.reserve(s.size());
    size_t i = 0;
    while (i < s.size()) {
        if (i + 3 <= s.size() && s[i] == 'e' && s[i + 1] == 'y' &&
            s[i + 2] == 'J') {
            size_t j = i + 3;
            int dots = 0;
            while (j < s.size()) {
                unsigned char c = (unsigned char)s[j];
                if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                    (c >= '0' && c <= '9') || c == '.' || c == '_' ||
                    c == '-') {
                    if (c == '.') dots++;
                    j++;
                    continue;
                }
                break;
            }
            if (dots >= 1 && j - i >= 20) {
                out.append("<redacted>");
                i = j;
                continue;
            }
        }
        out.push_back(s[i++]);
    }
    s.swap(out);
}

bool crash_redact_line(const char *in, const char *const *literals,
                       int n_literals, char *out, size_t out_sz) {
    if (!out || out_sz == 0) return false;
    out[0] = '\0';
    if (!in) return false;
    std::string s = sanitize_input(in);
    redact_literals(s, literals, n_literals);
    redact_keys(s);
    redact_jwt_shapes(s);
    OutBuf ob(out_sz);
    ob.append(s.data(), s.size());
    snprintf(out, out_sz, "%s", ob.s.c_str());
    return true;
}

// ---------------------------------------------------------------------------
// Display-line assembly
// ---------------------------------------------------------------------------

static size_t utf8_char_len(const unsigned char *p, size_t avail) {
    if (avail == 0) return 0;
    unsigned char c = p[0];
    if (c < 0x80) return 1;
    if (c >= 0xC2 && c <= 0xDF && avail >= 2 && (p[1] & 0xC0) == 0x80)
        return 2;
    if (c >= 0xE0 && c <= 0xEF && avail >= 3 &&
        (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80)
        return 3;
    if (c >= 0xF0 && c <= 0xF4 && avail >= 4 &&
        (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80 &&
        (p[3] & 0xC0) == 0x80)
        return 4;
    return 1;
}

static void view_store_line(CrashReportView *v, unsigned char kind,
                            const char *text) {
    if (!v) return;
    if (v->line_count >= CRASH_MAX_LINES - 1) {
        if (v->truncated) return;
        CrashLine &ln = v->lines[CRASH_MAX_LINES - 1];
        snprintf(ln.text, sizeof(ln.text),
                 "... report truncated; see the full log file ...");
        ln.kind = (unsigned char)CRASH_LINE_TRUNCATED;
        v->line_count = CRASH_MAX_LINES;
        v->truncated = 1;
        return;
    }
    CrashLine &ln = v->lines[v->line_count++];
    snprintf(ln.text, sizeof(ln.text), "%s", text ? text : "");
    ln.kind = kind;
}

static void view_add_wrapped(CrashReportView *v, unsigned char kind,
                             const char *text) {
    if (!v || !text) return;
    if (v->line_count >= CRASH_MAX_LINES) return;
    const char *p = text;
    while (*p == ' ' || *p == '\t') p++;
    size_t len = strlen(p);
    while (len > 0 && (p[len - 1] == ' ' || p[len - 1] == '\t')) len--;
    if (len == 0) return;
    size_t pos = 0;
    bool first = true;
    while (pos < len) {
        if (v->line_count >= CRASH_MAX_LINES) break;
        if (v->line_count >= CRASH_MAX_LINES - 1 && !v->truncated) {
            view_store_line(v, kind, " ");
            break;
        }
        const char *prefix = first ? "" : "  ";
        size_t prefix_len = strlen(prefix);
        char buf[CRASH_LINE_MAX];
        size_t n = (size_t)snprintf(buf, sizeof(buf), "%s", prefix);
        if (n >= sizeof(buf)) n = sizeof(buf) - 1;
        int cols = first ? 0 : 2;
        size_t seg_start = pos;
        size_t last_space = 0;
        int last_space_cols = 0;
        size_t chunks_avail = len - pos;
        size_t chunk = 0;
        while (pos + chunk < len && cols < 92) {
            unsigned char c = (unsigned char)p[pos + chunk];
            size_t clen = utf8_char_len((const unsigned char *)p + pos + chunk,
                                        chunks_avail - chunk);
            if (clen == 0 || clen > chunks_avail - chunk) break;
            if (n + clen >= CRASH_LINE_MAX - 1) break;
            if (c == ' ') {
                last_space = pos + chunk;
                last_space_cols = cols;
            }
            memcpy(buf + n, p + pos + chunk, clen);
            n += clen;
            chunk += clen;
            cols++;
            if (c == '\n' || c == '\r') break;
        }
        if (chunk == 0) break;
        bool more = (pos + chunk < len);
        if (more && last_space > pos + 1 && last_space_cols > 24) {
            // Prefer word boundaries when the break is not too early.
            size_t cut = last_space - pos;
            chunk = cut;
            n = prefix_len;
            memcpy(buf, prefix, prefix_len);
            for (size_t k = 0; k < chunk; k++) buf[n + k] = p[pos + k];
            n += chunk;
        }
        buf[n] = '\0';
        trim_right_in_place(buf);
        if (buf[0]) view_store_line(v, kind, buf);
        pos += chunk;
        while (pos < len && p[pos] == ' ') pos++;
        first = false;
        (void)seg_start;
    }
}

static void view_add_truncated(CrashReportView *v) {
    if (!v || v->truncated) return;
    v->truncated = 1;
    if (v->line_count < CRASH_MAX_LINES - 1)
        view_store_line(v, CRASH_LINE_TRUNCATED,
                        "... report truncated; see the full log file ...");
    else
        view_store_line(v, CRASH_LINE_TRUNCATED, " ");
}

// ---------------------------------------------------------------------------
// File reading and extraction
// ---------------------------------------------------------------------------

static bool read_regular_text(const char *path, size_t max_bytes, bool tail,
                              std::string *out, bool *was_truncated) {
    if (out) out->clear();
    if (was_truncated) *was_truncated = false;
    if (!path || !path[0] || !out) return false;
    if (!is_regular_nofollow(path)) return false;
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    bool ok = fseek(f, 0, SEEK_END) == 0;
    long sz = ok ? ftell(f) : -1L;
    if (!ok || sz < 0) {
        fclose(f);
        return false;
    }
    size_t total = (size_t)sz;
    bool truncated = total > max_bytes;
    size_t start = (tail && truncated) ? total - max_bytes : 0;
    size_t want = total - start;
    if (want > max_bytes) want = max_bytes;
    if (fseek(f, (long)start, SEEK_SET) != 0) {
        fclose(f);
        return false;
    }
    out->resize(want);
    size_t got = want > 0 ? fread(&(*out)[0], 1, want, f) : 0;
    fclose(f);
    out->resize(got);
    if (start > 0) {
        size_t nl = out->find('\n');
        if (nl == std::string::npos)
            out->clear();
        else
            out->erase(0, nl + 1);
    }
    if (was_truncated) *was_truncated = truncated;
    return true;
}

static void split_lines(const std::string &data, std::vector<std::string> *lines) {
    if (!lines) return;
    lines->clear();
    size_t start = 0;
    while (start <= data.size()) {
        size_t end = data.find('\n', start);
        size_t len = (end == std::string::npos) ? data.size() - start
                                                : end - start;
        if (len > 0 && data[start + len - 1] == '\r') len--;
        lines->emplace_back(data.data() + start, len);
        if (end == std::string::npos) break;
        start = end + 1;
    }
}

static bool line_has_crash_header(const char *s) {
    return s && strstr(s, "---- Minecraft Crash Report ----") != NULL;
}

static bool line_has_fatal_marker(const char *s) {
    if (!s) return false;
    return strstr(s, "A fatal error has been detected by the Java Runtime Environment") ||
           strstr(s, "# Problematic frame:") ||
           strstr(s, "# EXCEPTION_ACCESS_VIOLATION") ||
           strstr(s, "# EXCEPTION_STACK_OVERFLOW") ||
           strstr(s, "FATAL ERROR in native method");
}

static bool line_has_exception_class(const char *s) {
    if (!s) return false;
    if (strstr(s, "Exception in thread") || strstr(s, "Uncaught exception") ||
        strstr(s, "Caused by:"))
        return true;
    size_t i = 0;
    while (s[i]) {
        unsigned char c = (unsigned char)s[i];
        if (is_word_char(c) || c == '.' || c == '$') {
            size_t start = i;
            bool has_dot = false;
            while (s[i]) {
                unsigned char t = (unsigned char)s[i];
                if (t == '.') has_dot = true;
                if (!is_word_char(t) && t != '.' && t != '$') break;
                i++;
            }
            size_t len = i - start;
            if (has_dot && len >= 8) {
                const char *tok = s + start;
                size_t slen = strlen("Exception");
                if (len > slen &&
                    memcmp(tok + len - slen, "Exception", slen) == 0)
                    return true;
                size_t elen = strlen("Error");
                if (len > elen && memcmp(tok + len - elen, "Error", elen) == 0)
                    return true;
            }
        } else {
            i++;
        }
    }
    return false;
}

static bool line_has_timestamp_prefix(const char *s) {
    return s && s[0] == '[' && strstr(s, "] [") != NULL;
}

// Some Minecraft/OSHI warnings are logged as handled multiline Java stacks
// (a timestamped WARN/ERROR line followed by unprefixed exception/stack lines).
// Treat the whole block as benign noise rather than crash evidence; otherwise a
// normal shutdown-hook relaunch (e.g. 1.20.1) would open a false crash page for
// the JNA version-check / offline-auth / narrator warnings.
static bool line_is_benign_log_block_start(const char *s) {
    if (!line_has_timestamp_prefix(s)) return false;
    return strstr(s, "Incompatible Java and native library versions detected.") ||
           strstr(s, "Unsupported JNI version detected, this may result in a crash.") ||
           strstr(s, "Could not authorize you against Realms server:") ||
           strstr(s, "Failed retrieving info for group ") ||
           strstr(s, "Failed retrieving storage space for ") ||
           strstr(s, "Failed to verify authentication") ||
           strstr(s, "Failed to fetch user properties") ||
           strstr(s, "Couldn't connect to realms") ||
           strstr(s, "Couldn't open url '") ||
           strstr(s, "Error while loading the narrator");
}

static bool line_is_known_benign(const char *s) {
    if (!s) return false;
    // Known non-fatal noise from supported configurations:
    //  - LWJGL 3.2.2/3.3 on Orbis JDK 25 prints version-mismatch/JNI warnings.
    //  - Realms notification auth failures are handled INFO log lines.
    //  - OSHI hardware-info/JNA version warnings, offline auth 401 warnings and
    //    the unsupported FreeBSD narrator are handled and non-fatal.
    return strstr(s, "Incompatible Java and native library versions detected.") ||
           strstr(s, "Unsupported JNI version detected, this may result in a crash.") ||
           strstr(s, "Could not authorize you against Realms server:") ||
           strstr(s, "Failed retrieving info for group ") ||
           strstr(s, "Failed retrieving storage space for ") ||
           strstr(s, "Failed to verify authentication") ||
           strstr(s, "Failed to fetch user properties") ||
           strstr(s, "Couldn't connect to realms") ||
           strstr(s, "Couldn't open url '") ||
           strstr(s, "Error while loading the narrator");
}

// A normal 1.21.11 offline launch with Online skins on omits
// --offlineDeveloperMode. When joining a server the game tries to fetch a
// profile key pair without an account token; the handled 401 block below is
// logged even though the game exits cleanly. 1.21.11 logs
// "MinecraftClientHttpException: Status: 401"; 26.4.1 uses the same header
// with authlib 13's "MinecraftClientHttpException[type=HTTP_ERROR, status=401,
// ...]" wording. Only that exact block is ignored, and only when the launch
// marker records an offline Online-skins launch.
static bool line_is_online_skins_keypair_401(const char *s) {
    if (!s) return false;
    const char *t = trim_left(s);
    if (!strstr(t, "MinecraftClientHttpException")) return false;
    return strstr(t, "Status: 401") != NULL || strstr(t, "status=401") != NULL;
}

static bool online_skins_keypair_block_end(
    const std::vector<std::string> &lines, int start, int *end_out) {
    if (!end_out || start < 0 || start >= (int)lines.size()) return false;
    const char *header = lines[(size_t)start].c_str();
    if (!line_has_timestamp_prefix(header) ||
        !strstr(header, "/ERROR]: Failed to retrieve profile key pair"))
        return false;
    int i = start + 1;
    while (i < (int)lines.size()) {
        const char *raw = lines[(size_t)i].c_str();
        if (line_has_timestamp_prefix(raw)) return false;
        if (trim_left(raw)[0] != '\0') break;
        i++;
    }
    if (i >= (int)lines.size()) return false;
    if (!line_is_online_skins_keypair_401(lines[(size_t)i].c_str()))
        return false;
    bool saw_get_key_pair = false;
    int end = i;
    for (i++; i < (int)lines.size(); i++) {
        const char *raw = lines[(size_t)i].c_str();
        if (line_has_timestamp_prefix(raw)) break;
        const char *t = trim_left(raw);
        if (!t[0]) continue;
        if (starts_with(t, "at ")) {
            if (strstr(t, "getKeyPair(")) saw_get_key_pair = true;
            end = i;
            continue;
        }
        if (starts_with(t, "...")) {
            end = i;
            continue;
        }
        // Anything else is not the known handled block; keep it visible.
        return false;
    }
    if (!saw_get_key_pair) return false;
    *end_out = end;
    return true;
}

// Marks handled log blocks to omit from crash extraction: existing benign
// headers, plus (when the launch context allows it) the exact Online-skins
// profile-key-pair 401 block. A malformed or different exception block is
// never marked.
static void build_log_skip_map(const std::vector<std::string> &lines,
                               bool ignore_online_skins_key_pair,
                               std::vector<bool> *skip) {
    if (!skip) return;
    skip->assign(lines.size(), false);
    bool benign = false;
    for (int i = 0; i < (int)lines.size(); i++) {
        const char *s = lines[(size_t)i].c_str();
        if (line_has_timestamp_prefix(s)) {
            benign = line_is_benign_log_block_start(s);
            if (!benign && ignore_online_skins_key_pair) {
                int end = -1;
                if (online_skins_keypair_block_end(lines, i, &end)) {
                    for (int k = i; k <= end; k++)
                        (*skip)[(size_t)k] = true;
                    i = end;
                    continue;
                }
            }
        }
        if (benign) (*skip)[(size_t)i] = true;
    }
}

static bool line_is_info_or_warn_log(const char *s) {
    if (!s) return false;
    return strstr(s, "/INFO]:") || strstr(s, "/WARN]:");
}

static bool line_is_strong_crash(const char *s) {
    if (line_has_crash_header(s) || line_has_fatal_marker(s)) return true;
    if (line_is_known_benign(s)) return false;
    if (strstr(s, "Exception in thread") || strstr(s, "Uncaught exception") ||
        strstr(s, "Caused by:"))
        return true;
    // Handled exceptions and logging details inside INFO/WARN messages (for
    // example Realms notification failures) are normal log noise, not a crash.
    if (line_is_info_or_warn_log(s)) return false;
    return line_has_exception_class(s);
}

static bool line_has_error_log_tag(const char *s) {
    if (!s) return false;
    return strstr(s, "/ERROR]") || strstr(s, "/FATAL]") ||
           strstr(s, "[ERROR]") || strstr(s, "[FATAL]") ||
           strstr(s, "ERROR:") || strstr(s, "FATAL:");
}

static bool line_is_summary_relevant(const char *s) {
    if (!s || line_is_known_benign(s)) return false;
    const char *t = trim_left(s);
    if (starts_with(t, "Description:") || starts_with(t, "at ") ||
        starts_with(t, "Supplied") || starts_with(t, "Stacktrace") ||
        starts_with(t, "..."))
        return true;
    if (line_is_strong_crash(s) || line_has_error_log_tag(s)) return true;
    if (strstr(s, "Problematic frame") || strstr(s, "Crash report") ||
        strstr(s, "Caused by") || strstr(s, "Supplied") ||
        strstr(s, "Stacktrace"))
        return true;
    return false;
}

struct ExtractedSection {
    bool strong = false;
    bool truncated = false;
    char summary[CRASH_SUMMARY_MAX];
    // (kind, raw line) pairs to be redacted/wrapped by the caller.
    std::vector<std::pair<unsigned char, std::string>> entries;
};

static void extract_latest_log(const std::string &data, bool file_truncated,
                               bool ignore_online_skins_key_pair,
                               ExtractedSection *out) {
    if (!out) return;
    out->strong = false;
    out->truncated = file_truncated;
    out->summary[0] = '\0';
    out->entries.clear();
    std::vector<std::string> lines;
    split_lines(data, &lines);
    std::vector<bool> skip;
    build_log_skip_map(lines, ignore_online_skins_key_pair, &skip);
    int last_header = -1;
    int last_exception = -1;
    int last_strong = -1;
    for (int i = 0; i < (int)lines.size(); i++) {
        if (skip[(size_t)i]) continue;
        const char *s = lines[(size_t)i].c_str();
        if (line_has_crash_header(s)) last_header = i;
        if (line_is_strong_crash(s)) {
            last_strong = i;
            if (!line_has_crash_header(s)) last_exception = i;
        }
    }
    out->strong = last_strong >= 0;
    int start = 0;
    int end = (int)lines.size();
    bool tail_mode = false;
    if (last_header >= 0) {
        start = last_header;
        end = (int)lines.size();
    } else if (last_exception >= 0) {
        start = last_exception;
        while (start > 0 && last_exception - start < 3 &&
               line_is_summary_relevant(lines[(size_t)(start - 1)].c_str()))
            start--;
        end = (int)lines.size();
    } else {
        tail_mode = true;
        start = lines.size() > 12 ? (int)lines.size() - 12 : 0;
        end = (int)lines.size();
    }
    char red[2048];
    bool got_summary = false;
    for (int i = start; i < end; i++) {
        if (skip[(size_t)i]) continue;
        const char *raw = lines[(size_t)i].c_str();
        if (!raw[0] || line_is_known_benign(raw)) continue;
        if (!tail_mode && out->strong && !line_is_summary_relevant(raw))
            continue;
        if (!crash_redact_line(raw, NULL, 0, red, sizeof(red))) continue;
        trim_right_in_place(red);
        if (!red[0]) continue;
        unsigned char kind = CRASH_LINE_BODY;
        if (line_has_crash_header(raw)) kind = CRASH_LINE_HEADER;
        else if (starts_with(trim_left(raw), "Description:"))
            kind = CRASH_LINE_HEADER;
        else if (line_is_strong_crash(raw) || line_has_error_log_tag(raw))
            kind = CRASH_LINE_ERROR;
        else if (starts_with(trim_left(raw), "at "))
            kind = CRASH_LINE_BODY;
        else if (tail_mode)
            kind = CRASH_LINE_DIM;
        if (!got_summary) {
            snprintf(out->summary, sizeof(out->summary), "%s", red);
            got_summary = true;
        }
        out->entries.emplace_back(kind, std::string(red));
    }
    if (out->entries.empty() && out->strong) {
        out->entries.emplace_back(
            (unsigned char)CRASH_LINE_DIM,
            "Exception lines were not printable; see latest.log");
    }
}

static void extract_crash_report(const std::string &data, bool file_truncated,
                                 ExtractedSection *out) {
    if (!out) return;
    out->strong = false;
    out->truncated = file_truncated;
    out->summary[0] = '\0';
    out->entries.clear();
    std::vector<std::string> lines;
    split_lines(data, &lines);
    int header = -1;
    int description = -1;
    int first_strong = -1;
    int relevant_count = 0;
    for (int i = 0; i < (int)lines.size(); i++) {
        const char *s = lines[(size_t)i].c_str();
        if (line_has_crash_header(s) && header < 0) header = i;
        if (starts_with(trim_left(s), "Description:") && description < 0)
            description = i;
        if (line_is_strong_crash(s)) {
            out->strong = true;
            if (!line_has_crash_header(s) && first_strong < 0) first_strong = i;
        }
        if (line_is_summary_relevant(s)) relevant_count++;
    }
    int start = 0;
    if (header >= 0) start = header;
    else if (description >= 0) start = std::max(0, description - 1);
    else if (first_strong >= 0) start = first_strong;
    int end = (int)lines.size();
    char red[2048];
    bool got_summary = false;
    char description_red[CRASH_SUMMARY_MAX];
    description_red[0] = '\0';
    for (int i = start; i < end; i++) {
        const char *raw = lines[(size_t)i].c_str();
        if (!raw[0]) continue;
        bool relevant = line_is_summary_relevant(raw);
        if (relevant_count > 0 && !relevant) continue;
        if (!crash_redact_line(raw, NULL, 0, red, sizeof(red))) continue;
        trim_right_in_place(red);
        if (!red[0]) continue;
        unsigned char kind = CRASH_LINE_BODY;
        if (line_has_crash_header(raw)) kind = CRASH_LINE_HEADER;
        else if (starts_with(trim_left(raw), "Description:")) {
            kind = CRASH_LINE_HEADER;
            snprintf(description_red, sizeof(description_red), "%s", red);
        } else if (line_is_strong_crash(raw) || line_has_error_log_tag(raw)) {
            kind = CRASH_LINE_ERROR;
        } else if (starts_with(trim_left(raw), "at ")) {
            kind = CRASH_LINE_BODY;
        } else if (!relevant) {
            kind = CRASH_LINE_DIM;
        }
        if (!got_summary) {
            snprintf(out->summary, sizeof(out->summary), "%s", red);
            got_summary = true;
        }
        out->entries.emplace_back(kind, std::string(red));
    }
    if (description_red[0])
        snprintf(out->summary, sizeof(out->summary), "%s", description_red);
    if (out->entries.empty()) {
        out->entries.emplace_back(
            (unsigned char)CRASH_LINE_DIM,
            "Crash report file is present but had no printable summary lines");
    }
}

bool crash_has_latest_crash_signature(const char *game_dir,
                                      bool ignore_online_skins_key_pair) {
    char path[CRASH_PATH_MAX];
    if (!crash_latest_log_path(game_dir, path, sizeof(path))) return false;
    std::string data;
    bool trunc = false;
    if (!read_regular_text(path, CRASH_LATEST_MAX_BYTES, true, &data, &trunc))
        return false;
    (void)trunc;
    std::vector<std::string> lines;
    split_lines(data, &lines);
    std::vector<bool> skip;
    build_log_skip_map(lines, ignore_online_skins_key_pair, &skip);
    for (int i = 0; i < (int)lines.size(); i++) {
        if (skip[(size_t)i]) continue;
        if (line_is_strong_crash(lines[(size_t)i].c_str())) return true;
    }
    return false;
}

bool crash_report_load(const char *game_dir, const char *profile,
                       const char *version, const char *explicit_error,
                       const char *prev_crash,
                       const char *const *literals, int n_literals,
                       CrashReportView *out, const char *overrides_summary,
                       bool ignore_online_skins_key_pair) {
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    snprintf(out->profile, sizeof(out->profile), "%s", profile ? profile : "");
    snprintf(out->version, sizeof(out->version), "%s", version ? version : "");
    bool have_error = explicit_error && explicit_error[0];
    out->launch_failed = have_error ? 1 : 0;
    if (overrides_summary && overrides_summary[0]) {
        char clean[512];
        crash_redact_line(overrides_summary, literals, n_literals, clean,
                          sizeof(clean));
        std::string line = "Advanced overrides active: ";
        line += clean;
        view_add_wrapped(out, CRASH_LINE_BODY, line.c_str());
        out->overrides_active = 1;
    }
    if (have_error) {
        char clean[512];
        crash_redact_line(explicit_error, literals, n_literals, clean,
                          sizeof(clean));
        snprintf(out->launch_error, sizeof(out->launch_error), "%s", clean);
    }
    if (!crash_safe_game_dir(game_dir)) {
        if (have_error) {
            view_add_wrapped(out, CRASH_LINE_HEADER, "Launch failed");
            view_add_wrapped(out, CRASH_LINE_ERROR, out->launch_error);
        }
        view_add_wrapped(out, CRASH_LINE_DIM, "Invalid game folder path.");
        return out->line_count > 0 || have_error;
    }
    snprintf(out->game_dir, sizeof(out->game_dir), "%s", game_dir);
    crash_latest_log_path(game_dir, out->latest_log_path,
                          sizeof(out->latest_log_path));

    if (have_error) {
        view_add_wrapped(out, CRASH_LINE_HEADER, "Launch failed");
        view_add_wrapped(out, CRASH_LINE_ERROR, out->launch_error);
    }

    char report_name[CRASH_NAME_MAX];
    report_name[0] = '\0';
    int report_count = 0;
    bool have_report = crash_newest_report(game_dir, report_name,
                                           sizeof(report_name), &report_count);
    bool report_is_new = false;
    if (have_report) {
        report_is_new = !(prev_crash && prev_crash[0] &&
                          strcmp(prev_crash, report_name) == 0);
        snprintf(out->crash_report_name, sizeof(out->crash_report_name), "%s",
                 report_name);
        int pn = snprintf(out->crash_report_path, sizeof(out->crash_report_path),
                          "%s/crash-reports/%s", game_dir, report_name);
        if (pn <= 0 || (size_t)pn >= sizeof(out->crash_report_path))
            out->crash_report_path[0] = '\0';
        char rep_path[512];
        snprintf(rep_path, sizeof(rep_path), "%s/crash-reports/%s", game_dir,
                 report_name);
        std::string data;
        bool trunc = false;
        if (read_regular_text(rep_path, CRASH_REPORT_MAX_BYTES, false, &data,
                              &trunc)) {
            if (data.find("VK_ERROR_OUT_OF_DEVICE_MEMORY") != std::string::npos ||
                data.find("Failed to allocate descriptor pool") != std::string::npos)
                out->vulkan_oom_hint = 1;
            if (data.find("resetting preferred graphics API to Default") !=
                    std::string::npos ||
                data.find("SPVC_ERROR_OUT_OF_MEMORY") != std::string::npos)
                out->opengl_fallback_hint = 1;
            ExtractedSection sec;
            extract_crash_report(data, trunc, &sec);
            char head[220];
            if (report_count > 1)
                snprintf(head, sizeof(head), "Crash report: %s (%d reports, newest shown)",
                         report_name, report_count);
            else
                snprintf(head, sizeof(head), "Crash report: %s", report_name);
            view_add_wrapped(out, CRASH_LINE_HEADER, head);
            char raw[2048];
            for (const auto &e : sec.entries) {
                crash_redact_line(e.second.c_str(), literals, n_literals, raw,
                                  sizeof(raw));
                view_add_wrapped(out, e.first, raw);
                if (out->line_count >= CRASH_MAX_LINES) break;
            }
            if (sec.truncated) view_add_truncated(out);
            if (sec.summary[0]) {
                crash_redact_line(sec.summary, literals, n_literals,
                                  out->crash_summary,
                                  sizeof(out->crash_summary));
            }
        } else {
            view_add_wrapped(out, CRASH_LINE_HEADER, "Crash report");
            view_add_wrapped(out, CRASH_LINE_DIM,
                             "Crash report could not be read (missing or unreadable).");
        }
    }

    bool latest_strong = false;
    if (out->latest_log_path[0]) {
        std::string data;
        bool trunc = false;
        if (read_regular_text(out->latest_log_path, CRASH_LATEST_MAX_BYTES, true,
                              &data, &trunc)) {
            if (data.find("VK_ERROR_OUT_OF_DEVICE_MEMORY") != std::string::npos ||
                data.find("Failed to allocate descriptor pool") != std::string::npos)
                out->vulkan_oom_hint = 1;
            if (data.find("resetting preferred graphics API to Default") !=
                    std::string::npos ||
                data.find("SPVC_ERROR_OUT_OF_MEMORY") != std::string::npos)
                out->opengl_fallback_hint = 1;
            ExtractedSection sec;
            extract_latest_log(data, trunc, ignore_online_skins_key_pair, &sec);
            latest_strong = sec.strong;
            if (!have_report || sec.strong || out->line_count == 0) {
                view_add_wrapped(out, CRASH_LINE_HEADER, "Latest log");
                char raw[2048];
                for (const auto &e : sec.entries) {
                    crash_redact_line(e.second.c_str(), literals, n_literals,
                                      raw, sizeof(raw));
                    view_add_wrapped(out, e.first, raw);
                    if (out->line_count >= CRASH_MAX_LINES) break;
                }
                if (sec.truncated) view_add_truncated(out);
                if (sec.summary[0]) {
                    crash_redact_line(sec.summary, literals, n_literals,
                                      out->latest_summary,
                                      sizeof(out->latest_summary));
                }
            }
        } else if (!have_report) {
            view_add_wrapped(out, CRASH_LINE_DIM,
                             "No logs/latest.log found for this profile.");
        }
    }

    if (out->line_count == 0) {
        view_add_wrapped(out, CRASH_LINE_DIM,
                         "No crash report or log exception was found yet.");
    }
    out->has_crash_evidence = (report_is_new || latest_strong) ? 1 : 0;
    return out->line_count > 0 || have_error;
}

// ---------------------------------------------------------------------------
// Prefilled GitHub issue URL
// ---------------------------------------------------------------------------

static bool issue_url_unreserved(unsigned char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
           (c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_' ||
           c == '~';
}

static void issue_url_encode(std::string &out, const std::string &in) {
    static const char hex[] = "0123456789ABCDEF";
    for (unsigned char c : in) {
        if (issue_url_unreserved(c)) {
            out.push_back((char)c);
        } else {
            out.push_back('%');
            out.push_back(hex[c >> 4]);
            out.push_back(hex[c & 0x0f]);
        }
    }
}

static size_t issue_utf8_cut(const std::string &s, size_t max_bytes) {
    if (max_bytes >= s.size()) return s.size();
    size_t n = max_bytes;
    while (n > 0 && ((unsigned char)s[n] & 0xC0) == 0x80) n--;
    return n;
}

static bool issue_boundary(unsigned char c) {
    return c == ' ' || c == '\t' || c == '(' || c == ')' || c == '[' ||
           c == ']' || c == '{' || c == '}' || c == '"' || c == '\'' ||
           c == ',' || c == ';' || c == ':' || c == '=';
}

static bool issue_email_char(unsigned char c, bool local) {
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
        (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '+' ||
        c == '-')
        return true;
    return local && c == '%';
}

static bool issue_ipv4_at(const std::string &s, size_t i, size_t *end_out) {
    size_t p = i;
    for (int g = 0; g < 4; g++) {
        size_t start = p;
        int val = 0;
        while (p < s.size() && s[p] >= '0' && s[p] <= '9' &&
               p - start < 3) {
            val = val * 10 + (s[p] - '0');
            p++;
        }
        if (p == start || val > 255) return false;
        if (g < 3) {
            if (p >= s.size() || s[p] != '.') return false;
            p++;
        }
    }
    if (p < s.size() &&
        ((s[p] >= '0' && s[p] <= '9') || s[p] == '.'))
        return false;
    if (end_out) *end_out = p;
    return true;
}

static bool issue_path_char(unsigned char c) {
    return c > 0x20 && c != 0x7f && c != '"' && c != '\'' && c != ')' &&
           c != ']' && c != '}' && c != ',' && c != ';' && c != '<' &&
           c != '>' && c != '|';
}

// Extra privacy scrub applied only to issue-URL text: removes email
// addresses, IPv4 addresses and absolute filesystem paths in addition to the
// viewer's token/account redaction, so a prefilled public issue does not leak
// console paths or unrelated identifiers.
static std::string issue_scrub_extras(const std::string &s) {
    static const char *path_roots[] = {
        "/data/", "/app0/", "/tmp/", "/home/", "/mnt/",
        "/var/", "/usr/", "/etc/", "/sdcard/",
    };
    std::string out;
    out.reserve(s.size());
    size_t i = 0;
    while (i < s.size()) {
        if (issue_email_char((unsigned char)s[i], true)) {
            size_t at = i;
            while (at < s.size() &&
                   issue_email_char((unsigned char)s[at], true))
                at++;
            if (at > i && at < s.size() && s[at] == '@') {
                size_t j = at + 1;
                bool dot = false;
                while (j < s.size() &&
                       (issue_email_char((unsigned char)s[j], false) ||
                        s[j] == '.')) {
                    if (s[j] == '.') dot = true;
                    j++;
                }
                if (j > at + 1 && dot && j - (at + 1) <= 253 &&
                    (j == s.size() ||
                     !issue_email_char((unsigned char)s[j], true))) {
                    out += "<redacted>";
                    i = j;
                    continue;
                }
            }
        }
        if (s[i] >= '0' && s[i] <= '9' &&
            (i == 0 ||
             (!(s[i - 1] >= '0' && s[i - 1] <= '9') && s[i - 1] != '.'))) {
            size_t end = 0;
            if (issue_ipv4_at(s, i, &end)) {
                out += "<redacted>";
                i = end;
                continue;
            }
        }
        if (s[i] == '/' && i + 1 < s.size() && s[i + 1] != '/' &&
            (i == 0 || issue_boundary((unsigned char)s[i - 1]))) {
            size_t j = i + 1;
            while (j < s.size() && issue_path_char((unsigned char)s[j]))
                j++;
            std::string tok = s.substr(i, j - i);
            bool is_path = tok.find('/', 1) != std::string::npos;
            if (!is_path) {
                for (const char *root : path_roots) {
                    if (tok.compare(0, strlen(root), root) == 0) {
                        is_path = true;
                        break;
                    }
                }
            }
            if (is_path) {
                out += "<path>";
                i = j;
                continue;
            }
        }
        out.push_back(s[i]);
        i++;
    }
    return out;
}

static void issue_collapse_spaces(std::string &s) {
    std::string out;
    out.reserve(s.size());
    bool space = false;
    for (unsigned char c : s) {
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            space = true;
        } else {
            if (space && !out.empty()) out.push_back(' ');
            space = false;
            out.push_back((char)c);
        }
    }
    s.swap(out);
}

static std::string issue_clean_text(const char *in, size_t max_bytes) {
    if (!in || !in[0] || max_bytes == 0) return std::string();
    char clean[1024];
    if (!crash_redact_line(in, NULL, 0, clean, sizeof(clean))) return std::string();
    std::string s = issue_scrub_extras(clean);
    issue_collapse_spaces(s);
    s.resize(issue_utf8_cut(s, max_bytes));
    while (!s.empty() && s.back() == ' ') s.pop_back();
    return s;
}

bool crash_build_issue_url(const CrashReportView *view,
                           const char *launcher_version, char *out,
                           size_t out_sz, const char *overrides_summary) {
    if (!out || out_sz == 0) return false;
    out[0] = '\0';
    const std::string base(CRASH_ISSUE_URL);
    size_t cap = out_sz - 1;
    if (cap > CRASH_ISSUE_URL_MAX) cap = CRASH_ISSUE_URL_MAX;
    if (cap < base.size() + 16) return false;

    std::string lv = issue_clean_text(
        (launcher_version && launcher_version[0]) ? launcher_version
                                                  : "unknown",
        24);
    if (lv.empty()) lv = "unknown";
    std::string mcver;
    if (view && view->version[0])
        mcver = issue_clean_text(view->version, 40);

    std::string problem;
    if (view) {
        if (view->launch_error[0])
            problem = issue_clean_text(view->launch_error, 96);
        if (problem.empty() && view->crash_summary[0])
            problem = issue_clean_text(view->crash_summary, 96);
        if (problem.empty() && view->latest_summary[0])
            problem = issue_clean_text(view->latest_summary, 96);
        if (problem.empty()) {
            for (int i = 0; i < view->line_count && i < CRASH_MAX_LINES;
                 i++) {
                if (view->lines[i].kind != CRASH_LINE_ERROR &&
                    view->lines[i].kind != CRASH_LINE_HEADER)
                    continue;
                std::string c = issue_clean_text(view->lines[i].text, 96);
                if (c.empty() || c == "Launch failed" || c == "Latest log" ||
                    c == "Crash report" ||
                    c.rfind("Crash report:", 0) == 0)
                    continue;
                problem = c;
                break;
            }
        }
    }

    std::string title;
    if (!problem.empty() && !mcver.empty())
        title = "Crash in Minecraft " + mcver + ": " + problem;
    else if (!problem.empty())
        title = "Crash: " + problem;
    else if (!mcver.empty())
        title = "Crash in Minecraft " + mcver;
    else
        title = "Tessel " + lv + " bug report";
    title.resize(issue_utf8_cut(title, CRASH_ISSUE_TITLE_MAX));
    while (!title.empty() && title.back() == ' ') title.pop_back();

    std::string url(base);
    url += "?title=";
    issue_url_encode(url, title);
    if (url.size() >= cap) return false;

    std::vector<std::string> summary_lines;
    if (view) {
        for (int i = 0;
             i < view->line_count && i < CRASH_MAX_LINES &&
             (int)summary_lines.size() < CRASH_ISSUE_MAX_LINES;
             i++) {
            std::string line =
                issue_clean_text(view->lines[i].text, CRASH_ISSUE_LINE_MAX);
            if (line.empty()) continue;
            summary_lines.push_back(line);
        }
    }
    bool have_crash = !summary_lines.empty();
    std::string overrides;
    if (overrides_summary && overrides_summary[0])
        overrides = issue_clean_text(overrides_summary, 180);
    bool have_override_line = false;
    for (const std::string &line : summary_lines) {
        if (line.rfind("Advanced overrides active:", 0) == 0) {
            have_override_line = true;
            break;
        }
    }

    std::vector<std::string> body_lines;
    body_lines.push_back("Tessel " + lv + " on PS4");
    if (!mcver.empty()) body_lines.push_back("Minecraft " + mcver);
    if (!overrides.empty() && !have_override_line)
        body_lines.push_back("Advanced overrides active: " + overrides);
    body_lines.push_back("");
    if (have_crash) {
        body_lines.push_back("What I was doing / expected:");
        body_lines.push_back("(Add a short note here.)");
        body_lines.push_back("");
        body_lines.push_back("Redacted crash/log summary:");
        body_lines.push_back("```");
        for (const std::string &line : summary_lines)
            body_lines.push_back(line);
        body_lines.push_back("```");
    } else {
        body_lines.push_back("What happened:");
        body_lines.push_back("(Describe the problem and what you expected.)");
        body_lines.push_back("");
        body_lines.push_back("Steps to reproduce:");
        body_lines.push_back("1. ");
    }

    if (url.size() + 6 <= cap) {
        url += "&body=";
        bool first = true;
        size_t content_end =
            have_crash ? body_lines.size() - 1 : body_lines.size();
        // Reserve room for the closing fence ("\n```" -> %0A%60%60%60).
        const size_t closing_fence_encoded = 3 + 3 * 3;
        for (size_t i = 0; i < content_end; i++) {
            std::string enc;
            if (!first) enc += "%0A";
            issue_url_encode(enc, body_lines[i]);
            size_t limit = cap;
            if (have_crash) {
                if (limit > closing_fence_encoded)
                    limit -= closing_fence_encoded;
                else
                    limit = 0;
            }
            if (url.size() + enc.size() > limit) break;
            url += enc;
            first = false;
        }
        if (have_crash) {
            std::string close_enc = "%0A";
            issue_url_encode(close_enc, "```");
            if (url.size() + close_enc.size() <= cap) url += close_enc;
        }
    }
    if (url.size() > cap) return false;
    memcpy(out, url.data(), url.size());
    out[url.size()] = '\0';
    return true;
}

// ---------------------------------------------------------------------------
// Launch marker persistence
// ---------------------------------------------------------------------------

static void single_line(const char *in, char *out, size_t out_sz) {
    if (!out || out_sz == 0) return;
    if (!in) {
        out[0] = '\0';
        return;
    }
    size_t n = 0;
    for (size_t i = 0; in[i] && n + 1 < out_sz; i++) {
        unsigned char c = (unsigned char)in[i];
        if (c == '\r' || c == '\n' || c == '\t' || c < 0x20 || c == 0x7f)
            c = ' ';
        out[n++] = (char)c;
    }
    out[n] = '\0';
    trim_right_in_place(out);
}

bool crash_marker_write(const char *path, const CrashLaunchMarker *m) {
    if (!path || !path[0] || !m) return false;
    if (m->state != CRASH_LAUNCH_STARTED && m->state != CRASH_LAUNCH_FAILED)
        return false;
    if (!crash_game_dir_valid(m->game_dir)) return false;
    char tmp[560];
    int tfd = tessel_open_atomic_temp(path, tmp, sizeof(tmp), 0644);
    if (tfd < 0) return false;
    FILE *f = fdopen(tfd, "wb");
    if (!f) {
        close(tfd);
        unlink(tmp);
        return false;
    }
    char profile[CRASH_PROFILE_MAX], version[CRASH_VERSION_MAX];
    char game_dir[256], prev[CRASH_NAME_MAX], err[CRASH_ERROR_MAX];
    single_line(m->profile, profile, sizeof(profile));
    single_line(m->version, version, sizeof(version));
    single_line(m->game_dir, game_dir, sizeof(game_dir));
    single_line(m->prev_crash, prev, sizeof(prev));
    crash_redact_line(m->error, NULL, 0, err, sizeof(err));
    single_line(err, err, sizeof(err));
    bool ok = fprintf(f, "state=%s\n",
                      m->state == CRASH_LAUNCH_FAILED ? "failed" : "started") > 0;
    if (ok) ok = fprintf(f, "profile=%s\n", profile) > 0;
    if (ok) ok = fprintf(f, "version=%s\n", version) > 0;
    if (ok) ok = fprintf(f, "game_dir=%s\n", game_dir) > 0;
    if (ok) ok = fprintf(f, "prev_crash=%s\n", prev) > 0;
    if (ok) ok = fprintf(f, "error=%s\n", err) > 0;
    if (ok) ok = fprintf(f, "offline=%d\n", m->offline ? 1 : 0) > 0;
    if (ok) ok = fprintf(f, "online_skins=%d\n", m->online_skins ? 1 : 0) > 0;
    if (ok && fflush(f) != 0) ok = false;
    if (fclose(f) != 0) ok = false;
    if (!ok || rename(tmp, path) != 0) {
        remove(tmp);
        return false;
    }
    return true;
}

static char *trim_ws(char *s) {
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++;
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r' ||
                     s[n - 1] == '\n'))
        s[--n] = '\0';
    return s;
}

bool crash_marker_read(const char *path, CrashLaunchMarker *out) {
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    out->state = CRASH_LAUNCH_STARTED;
    if (!path || !path[0]) return false;
    std::string data;
    bool trunc = false;
    if (!read_regular_text(path, 4096, false, &data, &trunc)) return false;
    if (trunc) return false;
    bool have_state = false;
    size_t pos = 0;
    while (pos < data.size()) {
        size_t nl = data.find('\n', pos);
        size_t len = (nl == std::string::npos) ? data.size() - pos : nl - pos;
        std::string line = data.substr(pos, len);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t eq = line.find('=');
        if (eq != std::string::npos) {
            std::string key = line.substr(0, eq);
            std::string val = line.substr(eq + 1);
            char *v = trim_ws(val.data());
            if (key == "state") {
                if (strcmp(v, "started") == 0) {
                    out->state = CRASH_LAUNCH_STARTED;
                    have_state = true;
                } else if (strcmp(v, "failed") == 0) {
                    out->state = CRASH_LAUNCH_FAILED;
                    have_state = true;
                } else {
                    return false;
                }
            } else if (key == "profile") {
                single_line(v, out->profile, sizeof(out->profile));
            } else if (key == "version") {
                single_line(v, out->version, sizeof(out->version));
            } else if (key == "game_dir") {
                single_line(v, out->game_dir, sizeof(out->game_dir));
            } else if (key == "prev_crash") {
                char clean[CRASH_NAME_MAX];
                single_line(v, clean, sizeof(clean));
                if (clean[0] == '-' || clean[0] == '\0')
                    out->prev_crash[0] = '\0';
                else if (crash_valid_report_name(clean))
                    snprintf(out->prev_crash, sizeof(out->prev_crash), "%s", clean);
            } else if (key == "error") {
                char clean[CRASH_ERROR_MAX * 2];
                crash_redact_line(v, NULL, 0, clean, sizeof(clean));
                single_line(clean, out->error, sizeof(out->error));
            } else if (key == "offline") {
                out->offline = strcmp(v, "1") == 0 ? 1 : 0;
            } else if (key == "online_skins") {
                out->online_skins = strcmp(v, "1") == 0 ? 1 : 0;
            }
        }
        if (nl == std::string::npos) break;
        pos = nl + 1;
    }
    if (!have_state || !crash_game_dir_valid(out->game_dir)) return false;
    return true;
}

bool crash_marker_consume(const char *path, CrashLaunchMarker *out) {
    bool ok = crash_marker_read(path, out);
    if (path && path[0]) unlink(path);
    return ok;
}

bool crash_marker_clear(const char *path) {
    if (!path || !path[0]) return false;
    if (unlink(path) == 0) return true;
    return errno == ENOENT;
}

int crash_scroll_clamp(int total_lines, int visible_lines, int offset) {
    if (visible_lines < 1) visible_lines = 1;
    int max_off = total_lines - visible_lines;
    if (max_off < 0) max_off = 0;
    if (offset < 0) return 0;
    if (offset > max_off) return max_off;
    return offset;
}
