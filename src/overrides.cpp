#include "overrides.h"
#include "fs_util.h"
#include "profile_jvm.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

std::string trim_ws(const std::string &in) {
    size_t a = 0;
    size_t b = in.size();
    while (a < b && (in[a] == ' ' || in[a] == '\t' || in[a] == '\r' ||
                     in[a] == '\n'))
        a++;
    while (b > a && (in[b - 1] == ' ' || in[b - 1] == '\t' ||
                     in[b - 1] == '\r' || in[b - 1] == '\n'))
        b--;
    return in.substr(a, b - a);
}

std::string clean_key(const std::string &raw) {
    std::string out;
    out.reserve(raw.size());
    for (unsigned char c : raw) {
        bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                  (c >= '0' && c <= '9') || c == '-' || c == '_' ||
                  c == '.' || c == ':' || c == '+' || c == '@' ||
                  c == '(' || c == ')';
        out.push_back(ok ? (char)c : '_');
    }
    if (out.size() > 64) {
        out.resize(61);
        out += "...";
    }
    if (out.empty()) out = "?";
    return out;
}

void add_unique(std::vector<std::string> &keys, const std::string &raw) {
    if (raw.empty()) return;
    std::string k = clean_key(raw);
    for (const std::string &existing : keys)
        if (existing == k) return;
    keys.push_back(k);
}

enum ReadResult {
    READ_MISSING = 0,
    READ_OK,
    READ_UNREADABLE,
    READ_NOT_REGULAR,
    READ_TOO_LARGE
};

ReadResult read_text_bounded(const std::string &path, size_t max_bytes,
                             std::string *out) {
    if (out) out->clear();
    unsigned short mode = 0;
    if (!tessel_lstat_mode(path.c_str(), &mode)) {
        if (errno == ENOENT) return READ_MISSING;
        return READ_UNREADABLE;
    }
    if (!S_ISREG((mode_t)mode)) return READ_NOT_REGULAR;
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return READ_UNREADABLE;
    std::string data;
    char buf[4096];
    bool too_large = false;
    for (;;) {
        size_t n = fread(buf, 1, sizeof(buf), f);
        if (n > 0) {
            if (data.size() + n > max_bytes) {
                too_large = true;
                break;
            }
            data.append(buf, n);
        }
        if (n < sizeof(buf)) {
            if (ferror(f)) {
                fclose(f);
                return READ_UNREADABLE;
            }
            break;
        }
    }
    if (fclose(f) != 0) return READ_UNREADABLE;
    if (too_large) return READ_TOO_LARGE;
    if (out) *out = std::move(data);
    return READ_OK;
}

std::string jvm_arg_key(const std::string &raw) {
    std::string tok = trim_ws(raw);
    size_t ws = tok.find_first_of(" \t");
    if (ws != std::string::npos) tok.resize(ws);
    if (tok.empty()) return "";
    static const char *const colon_prefixes[] = {
        "-javaagent:", "-agentlib:", "-agentpath:", "-Xlog:", "-Xrun",
    };
    for (size_t i = 0;
         i < sizeof(colon_prefixes) / sizeof(colon_prefixes[0]); i++) {
        size_t n = strlen(colon_prefixes[i]);
        if (tok.compare(0, n, colon_prefixes[i]) == 0) {
            size_t plen = n;
            if (plen > 0 && colon_prefixes[i][plen - 1] == ':') plen--;
            return tok.substr(0, plen);
        }
    }
    static const char *const heap_prefixes[] = {
        "-Xmx", "-Xms", "-Xmn", "-Xss",
    };
    for (size_t i = 0;
         i < sizeof(heap_prefixes) / sizeof(heap_prefixes[0]); i++) {
        size_t n = strlen(heap_prefixes[i]);
        if (tok.compare(0, n, heap_prefixes[i]) == 0)
            return heap_prefixes[i];
    }
    size_t eq = tok.find('=');
    if (eq != std::string::npos) tok.resize(eq);
    if (tok.rfind("-XX:", 0) != 0 && tok.rfind("-X", 0) == 0) {
        size_t colon = tok.find(':');
        if (colon != std::string::npos) tok.resize(colon);
    }
    return tok;
}

std::string format_category(const char *name,
                            const std::vector<std::string> &keys) {
    std::string out = name;
    out += "=[";
    for (size_t i = 0; i < keys.size(); i++) {
        if (i) out += ",";
        out += keys[i];
    }
    out += "]";
    return out;
}

void set_err(char *err, size_t err_sz, const std::string &msg) {
    if (!err || err_sz == 0) return;
    int n = snprintf(err, err_sz, "%s", msg.c_str());
    if (n < 0 || (size_t)n >= err_sz) {
        if (err_sz > 4)
            memcpy(err + err_sz - 4, "...", 4);
        else
            err[err_sz - 1] = '\0';
    }
}

} // namespace

void overrides_scan(const char *root_dir, const char *profile_jvm_args,
                    AdvancedOverrides *out) {
    if (!out) return;
    *out = AdvancedOverrides();
    std::string root = (root_dir && root_dir[0]) ? root_dir : "/data/tessel";
    while (root.size() > 1 && root.back() == '/') root.pop_back();

    const size_t kMaxFile = 256 * 1024;
    const std::string env_path = root + "/runtime_env.cfg";
    std::string data;
    ReadResult rr = read_text_bounded(env_path, kMaxFile, &data);
    if (rr != READ_MISSING) {
        out->runtime_env = true;
        if (rr == READ_TOO_LARGE) {
            out->runtime_env_error = true;
            add_unique(out->runtime_keys, "(too-large)");
        } else if (rr == READ_UNREADABLE) {
            out->runtime_env_error = true;
            add_unique(out->runtime_keys, "(unreadable)");
        } else if (rr == READ_NOT_REGULAR) {
            out->runtime_env_error = true;
            add_unique(out->runtime_keys, "(not-regular)");
        } else {
            size_t pos = 0;
            while (pos < data.size()) {
                size_t nl = data.find('\n', pos);
                std::string line = data.substr(
                    pos, nl == std::string::npos ? std::string::npos
                                                 : nl - pos);
                pos = (nl == std::string::npos) ? data.size() : nl + 1;
                if (!line.empty() && line.back() == '\r') line.pop_back();
                size_t start = 0;
                while (start < line.size() &&
                       (line[start] == ' ' || line[start] == '\t'))
                    start++;
                line.erase(0, start);
                while (!line.empty() &&
                       (line.back() == ' ' || line.back() == '\t'))
                    line.pop_back();
                if (line.empty() || line[0] == '#') continue;
                size_t eq = line.find('=');
                if (eq == std::string::npos) continue;
                std::string key = line.substr(0, eq);
                while (!key.empty() &&
                       (key.back() == ' ' || key.back() == '\t'))
                    key.pop_back();
                if (key.empty() || key.find(' ') != std::string::npos ||
                    key.find('\t') != std::string::npos)
                    continue;
                add_unique(out->runtime_keys, key);
            }
        }
    }

    const std::string extra_path = root + "/jvm_extra.txt";
    data.clear();
    rr = read_text_bounded(extra_path, kMaxFile, &data);
    if (rr == READ_TOO_LARGE || rr == READ_UNREADABLE ||
        rr == READ_NOT_REGULAR) {
        out->jvm_extra = true;
        out->jvm_extra_error = true;
        add_unique(out->jvm_keys,
                   rr == READ_TOO_LARGE ? "(too-large)"
                   : rr == READ_UNREADABLE ? "(unreadable)"
                                           : "(not-regular)");
    } else if (rr == READ_OK) {
        static const char required_jdknet[] =
            "--patch-module=jdk.net=/data/tessel/jdkpatch";
        static const char required_java_base[] =
            "--patch-module=java.base=/data/tessel/jdkpatch/base";
        size_t pos = 0;
        while (pos < data.size()) {
            size_t nl = data.find('\n', pos);
            std::string line = data.substr(
                pos, nl == std::string::npos ? std::string::npos : nl - pos);
            pos = (nl == std::string::npos) ? data.size() : nl + 1;
            line = trim_ws(line);
            if (line.empty() || line[0] == '#') continue;
            if (line == required_jdknet || line == required_java_base) continue;
            out->jvm_extra = true;
            std::string key = jvm_arg_key(line);
            if (key.empty())
                add_unique(out->jvm_keys, "(line)");
            else
                add_unique(out->jvm_keys, key);
        }
    }

    if (profile_jvm_args && profile_jvm_args[0]) {
        std::string s = profile_jvm_args;
        size_t pos = 0;
        while (pos < s.size()) {
            while (pos < s.size() && (s[pos] == ' ' || s[pos] == '\t')) pos++;
            if (pos >= s.size()) break;
            size_t end = pos;
            while (end < s.size() && s[end] != ' ' && s[end] != '\t') end++;
            std::string tok = s.substr(pos, end - pos);
            pos = end;
            out->profile_jvm = true;
            std::string key = jvm_arg_key(tok);
            add_unique(out->profile_keys, key.empty() ? "(option)" : key);
        }
    }
}

std::string overrides_summary(const AdvancedOverrides &o) {
    if (!o.any()) return "none";
    std::string out;
    if (o.runtime_env) {
        if (!out.empty()) out += "; ";
        out += format_category("runtime_env.cfg", o.runtime_keys);
    }
    if (o.jvm_extra) {
        if (!out.empty()) out += "; ";
        out += format_category("jvm_extra.txt", o.jvm_keys);
    }
    if (o.profile_jvm) {
        if (!out.empty()) out += "; ";
        out += format_category("profile JVM", o.profile_keys);
    }
    // Keep a single log/issue line bounded without silently dropping keys.
    const size_t kMaxSummary = 360;
    if (out.size() > kMaxSummary) {
        out.resize(kMaxSummary);
        size_t comma = out.rfind(',');
        if (comma != std::string::npos && comma > 40) out.resize(comma);
        out += ",+more";
    }
    return out;
}

bool overrides_disable_runtime_env(const char *root_dir, char *err,
                                   size_t err_sz) {
    if (err && err_sz) err[0] = '\0';
    if (!root_dir || !root_dir[0]) {
        set_err(err, err_sz, "data folder missing");
        return false;
    }
    std::string root = root_dir;
    while (root.size() > 1 && root.back() == '/') root.pop_back();
    const std::string src = root + "/runtime_env.cfg";
    const std::string dst = root + "/runtime_env.cfg.disabled";
    unsigned short smode = 0;
    if (!tessel_lstat_mode(src.c_str(), &smode)) {
        if (errno == ENOENT) {
            set_err(err, err_sz, "runtime_env.cfg not present");
        } else {
            set_err(err, err_sz,
                    std::string("could not inspect runtime_env.cfg: ") +
                        strerror(errno));
        }
        return false;
    }
    if (!S_ISREG((mode_t)smode)) {
        set_err(err, err_sz, "runtime_env.cfg is not a regular file");
        return false;
    }
    unsigned short dmode = 0;
    if (tessel_lstat_mode(dst.c_str(), &dmode)) {
        set_err(err, err_sz, "runtime_env.cfg.disabled already exists");
        return false;
    } else if (errno != ENOENT) {
        set_err(err, err_sz,
                std::string("could not inspect runtime_env.cfg.disabled: ") +
                    strerror(errno));
        return false;
    }
    if (rename(src.c_str(), dst.c_str()) != 0) {
        set_err(err, err_sz,
                std::string("could not rename runtime_env.cfg: ") +
                    strerror(errno));
        return false;
    }
    return true;
}
