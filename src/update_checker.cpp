#include "update_checker.h"
#include "fs_util.h"
#include "http.h"
#include "log.h"
#include "cJSON.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

namespace {

const unsigned long kVersionComponentMax = 999999ul;
const char kCfgKey[] = "quiet_check";

bool ascii_digit(unsigned char c) { return c >= '0' && c <= '9'; }

void copy_bounded(char *dst, size_t dst_sz, const char *src) {
    if (!dst || dst_sz == 0) return;
    if (!src) src = "";
    size_t n = strlen(src);
    if (n >= dst_sz) n = dst_sz - 1;
    memcpy(dst, src, n);
    dst[n] = '\0';
}

bool parse_version(const char *s, unsigned long parts[3]) {
    if (!s || !s[0]) return false;
    size_t n = strlen(s);
    if (n >= UPDATE_CHECK_VERSION_MAX) return false;
    size_t i = 0;
    int comp = 0;
    unsigned long out[3] = {0, 0, 0};
    for (;;) {
        if (comp >= 3) return false;
        if (!ascii_digit((unsigned char)s[i])) return false;
        unsigned long v = 0;
        while (ascii_digit((unsigned char)s[i])) {
            unsigned long d = (unsigned long)(s[i] - '0');
            if (v > (kVersionComponentMax - d) / 10ul) return false;
            v = v * 10ul + d;
            i++;
        }
        out[comp++] = v;
        if (s[i] == '\0') break;
        if (s[i] != '.') return false;
        i++;
        if (!s[i] || s[i] == '.') return false;
    }
    if (comp < 2) return false;
    if (parts) {
        parts[0] = out[0];
        parts[1] = out[1];
        parts[2] = out[2];
    }
    return true;
}

char *trim_ws(char *s) {
    if (!s) return s;
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++;
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' ||
                     s[n - 1] == '\r' || s[n - 1] == '\n'))
        s[--n] = '\0';
    return s;
}

bool is_regular_no_follow(const char *path) {
    if (!path || !path[0]) return false;
    unsigned short mode = 0;
    if (!tessel_lstat_mode(path, &mode)) return false;
    return S_ISREG((mode_t)mode) != 0;
}

UpdateCheckPhase perform_network_check(AsyncJob &job, uint64_t gen,
                                       const char *current_version,
                                       UpdateCheckResult *out) {
    if (job.cancelled() || !job.current(gen)) return UPDATE_CHECK_CANCELLED;
    if (!update_version_valid(current_version)) return UPDATE_CHECK_FAILED;
    // Defense in depth: the constant URL must pass the dedicated update
    // allowlist (never the installer/download allowlist).
    if (!http_url_update_allowed(UPDATE_CHECK_API_URL))
        return UPDATE_CHECK_FAILED;

    char *body = NULL;
    size_t bytes = 0;
    int status = 0;
    int neterr = 0;
    // No auth headers/tokens/account data are sent; libSceHttp keeps default
    // TLS certificate verification enabled. http_request disables redirects.
    int rc = http_request(false, UPDATE_CHECK_API_URL, NULL, NULL, 0, &body,
                          &bytes, &status, &neterr);
    if (job.cancelled() || !job.current(gen)) {
        free(body);
        return UPDATE_CHECK_CANCELLED;
    }
    // Silent failure on offline/network error/non-200/oversized responses.
    if (rc != 0 || neterr != 0 || status != 200 || !body || bytes == 0 ||
        bytes > UPDATE_CHECK_MAX_RESPONSE_BYTES) {
        free(body);
        return UPDATE_CHECK_FAILED;
    }

    UpdateReleaseInfo info;
    memset(&info, 0, sizeof(info));
    bool parsed = update_parse_release_json(
        body, bytes, UPDATE_CHECK_REPO_OWNER, UPDATE_CHECK_REPO_NAME, &info);
    free(body);
    if (!parsed) return UPDATE_CHECK_FAILED;
    if (job.cancelled() || !job.current(gen)) return UPDATE_CHECK_CANCELLED;

    copy_bounded(out->latest_tag, sizeof(out->latest_tag), info.tag);
    copy_bounded(out->latest_version, sizeof(out->latest_version),
                 info.version);
    copy_bounded(out->release_url, sizeof(out->release_url),
                 info.release_url);
    out->decision = update_decide(current_version, &info);
    if (out->decision == UPDATE_CHECK_DECISION_NONE)
        return UPDATE_CHECK_FAILED;
    out->update_available =
        out->decision == UPDATE_CHECK_DECISION_AVAILABLE;
    return out->update_available ? UPDATE_CHECK_AVAILABLE
                                 : UPDATE_CHECK_UP_TO_DATE;
}

} // namespace

bool update_version_valid(const char *version) {
    return parse_version(version, NULL);
}

bool update_tag_normalize(const char *tag, char *out, size_t out_sz) {
    if (!tag || !tag[0]) return false;
    const char *v = tag;
    if (*v == 'v' || *v == 'V') v++;
    if (!update_version_valid(v)) return false;
    size_t n = strlen(v);
    if (n + 1 > out_sz) return false;
    if (out) {
        memcpy(out, v, n);
        out[n] = '\0';
    }
    return true;
}

int update_version_compare(const char *a, const char *b) {
    unsigned long ap[3] = {0, 0, 0}, bp[3] = {0, 0, 0};
    bool av = parse_version(a, ap);
    bool bv = parse_version(b, bp);
    if (!av || !bv) {
        if (av == bv) return 0;
        return av ? 1 : -1;
    }
    for (int i = 0; i < 3; i++) {
        if (ap[i] != bp[i]) return ap[i] < bp[i] ? -1 : 1;
    }
    return 0;
}

bool update_parse_release_json(const char *json, size_t json_len,
                               const char *owner, const char *repo,
                               UpdateReleaseInfo *out) {
    if (out) memset(out, 0, sizeof(*out));
    if (!out || !json || json_len == 0 ||
        json_len > UPDATE_CHECK_MAX_RESPONSE_BYTES)
        return false;
    // Reject embedded NUL bytes in the supplied slice.
    if (memchr(json, '\0', json_len) != NULL) return false;

    const char *end = NULL;
    cJSON *root = cJSON_ParseWithLengthOpts(json, json_len, &end, 0);
    if (!root) return false;
    if (!cJSON_IsObject(root)) {
        cJSON_Delete(root);
        return false;
    }
    // Require that only JSON whitespace follows the root value.
    if (!end || end < json || end > json + json_len) {
        cJSON_Delete(root);
        return false;
    }
    for (const char *p = end; p < json + json_len; p++) {
        char c = *p;
        if (c != ' ' && c != '\t' && c != '\r' && c != '\n') {
            cJSON_Delete(root);
            return false;
        }
    }

    const cJSON *tag_item =
        cJSON_GetObjectItemCaseSensitive(root, "tag_name");
    const cJSON *url_item =
        cJSON_GetObjectItemCaseSensitive(root, "html_url");
    if (!cJSON_IsString(tag_item) || !tag_item->valuestring ||
        !tag_item->valuestring[0] || !cJSON_IsString(url_item) ||
        !url_item->valuestring || !url_item->valuestring[0]) {
        cJSON_Delete(root);
        return false;
    }

    const char *tag = tag_item->valuestring;
    const char *url = url_item->valuestring;
    if (strlen(tag) >= UPDATE_CHECK_TAG_MAX ||
        strlen(url) >= UPDATE_CHECK_URL_MAX) {
        cJSON_Delete(root);
        return false;
    }
    char version[UPDATE_CHECK_VERSION_MAX];
    if (!update_tag_normalize(tag, version, sizeof(version)) ||
        !http_url_github_release_allowed(url, owner, repo)) {
        cJSON_Delete(root);
        return false;
    }
    copy_bounded(out->tag, sizeof(out->tag), tag);
    copy_bounded(out->version, sizeof(out->version), version);
    copy_bounded(out->release_url, sizeof(out->release_url), url);
    cJSON_Delete(root);
    return true;
}

UpdateCheckDecision update_decide(const char *current_version,
                                  const UpdateReleaseInfo *release) {
    if (!release || !update_version_valid(current_version) ||
        !update_version_valid(release->version))
        return UPDATE_CHECK_DECISION_NONE;
    int cmp = update_version_compare(release->version, current_version);
    return cmp > 0 ? UPDATE_CHECK_DECISION_AVAILABLE
                   : UPDATE_CHECK_DECISION_UP_TO_DATE;
}

void update_check_settings_defaults(UpdateCheckSettings *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->quiet_check = true;
}

bool update_check_settings_load(const char *path, UpdateCheckSettings *out) {
    UpdateCheckSettings def;
    update_check_settings_defaults(&def);
    if (!out) return false;
    *out = def;
    if (!path || !path[0]) return false;
    if (!is_regular_no_follow(path)) return false;
    long long sz = 0;
    if (!tessel_file_size(path, &sz) || sz <= 0 ||
        sz > (long long)UPDATE_CHECK_CFG_MAX_BYTES)
        return false;
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    char data[UPDATE_CHECK_CFG_MAX_BYTES + 1];
    size_t n = fread(data, 1, (size_t)sz, f);
    bool read_ok = !ferror(f);
    fclose(f);
    if (!read_ok || n != (size_t)sz || n == 0 ||
        n > UPDATE_CHECK_CFG_MAX_BYTES)
        return false;
    data[n] = '\0';
    if (strlen(data) != n) return false; // NUL byte in config

    bool found = false;
    bool enabled = true;
    char *cursor = data;
    while (*cursor) {
        char *nl = strpbrk(cursor, "\r\n");
        if (nl) *nl = '\0';
        char *eq = strchr(cursor, '=');
        if (eq) {
            *eq = '\0';
            char *key = trim_ws(cursor);
            char *val = trim_ws(eq + 1);
            if (strcmp(key, kCfgKey) == 0 &&
                (strcmp(val, "0") == 0 || strcmp(val, "1") == 0)) {
                enabled = val[0] == '1';
                found = true; // last valid line wins
            }
        }
        if (!nl) break;
        cursor = nl + 1;
        while (*cursor == '\r' || *cursor == '\n') cursor++;
    }
    if (!found) return false;
    out->quiet_check = enabled;
    return true;
}

bool update_check_settings_save(const char *path,
                                const UpdateCheckSettings *in) {
    if (!path || !path[0] || !in) return false;
    char tmp[600];
    int tfd = tessel_open_atomic_temp(path, tmp, sizeof(tmp), 0644);
    if (tfd < 0) return false;
    FILE *f = fdopen(tfd, "wb");
    if (!f) {
        close(tfd);
        unlink(tmp);
        return false;
    }
    bool ok = fprintf(f, "%s=%d\n", kCfgKey, in->quiet_check ? 1 : 0) > 0;
    if (ok && fflush(f) != 0) ok = false;
    if (ok && fsync(fileno(f)) != 0) ok = false;
    if (fclose(f) != 0) ok = false;
    if (!ok || rename(tmp, path) != 0) {
        unlink(tmp);
        return false;
    }
    return true;
}

bool update_check_settings_cycle(const char *path, UpdateCheckSettings *out) {
    UpdateCheckSettings s;
    update_check_settings_defaults(&s);
    (void)update_check_settings_load(path, &s);
    s.quiet_check = !s.quiet_check;
    if (out) *out = s;
    return update_check_settings_save(path, &s);
}

UpdateChecker::UpdateChecker()
    : phase_(UPDATE_CHECK_IDLE), event_pending_(false) {
    memset(&result_, 0, sizeof(result_));
}

UpdateChecker::~UpdateChecker() { stop(); }

bool UpdateChecker::start(const char *current_version) {
    if (!update_version_valid(current_version)) return false;
    if (!http_url_update_allowed(UPDATE_CHECK_API_URL)) return false;
    job_.poll();
    if (job_.active() || job_.running()) return false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        memset(&result_, 0, sizeof(result_));
        copy_bounded(result_.current_version, sizeof(result_.current_version),
                     current_version);
        result_.decision = UPDATE_CHECK_DECISION_NONE;
        result_.update_available = false;
        phase_ = UPDATE_CHECK_RUNNING;
        event_pending_ = false;
    }
    std::string ver(current_version);
    if (!job_.start([this, ver](AsyncJob &job, uint64_t gen) {
            worker_run(job, gen, ver.c_str());
        })) {
        std::lock_guard<std::mutex> lk(mu_);
        phase_ = UPDATE_CHECK_FAILED;
        result_.decision = UPDATE_CHECK_DECISION_NONE;
        result_.update_available = false;
        event_pending_ = false;
        return false;
    }
    return true;
}

void UpdateChecker::worker_run(AsyncJob &job, uint64_t gen,
                               const char *current_version) {
    UpdateCheckResult res;
    memset(&res, 0, sizeof(res));
    copy_bounded(res.current_version, sizeof(res.current_version),
                 current_version);
    res.decision = UPDATE_CHECK_DECISION_NONE;
    UpdateCheckPhase ph =
        perform_network_check(job, gen, current_version, &res);
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (ph != UPDATE_CHECK_CANCELLED &&
            (job.cancelled() || !job.current(gen)))
            ph = UPDATE_CHECK_CANCELLED;
        if (ph == UPDATE_CHECK_CANCELLED) {
            memset(&res, 0, sizeof(res));
            copy_bounded(res.current_version, sizeof(res.current_version),
                         current_version);
            res.decision = UPDATE_CHECK_DECISION_NONE;
            res.update_available = false;
        }
        phase_ = ph;
        result_ = res;
        event_pending_ = true;
    }
    if (ph == UPDATE_CHECK_AVAILABLE)
        logf("update: Tessel %s is available (installed %s)",
             res.latest_version, res.current_version);
}

int UpdateChecker::tick() {
    job_.poll();
    bool running = job_.running();
    bool pending = false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!running && event_pending_) {
            event_pending_ = false;
            pending = true;
        }
    }
    if (pending) return 2;
    if (running) return 1;
    return 0;
}

bool UpdateChecker::busy() const {
    return job_.running() || job_.active();
}

UpdateCheckPhase UpdateChecker::phase() const {
    std::lock_guard<std::mutex> lk(mu_);
    return phase_;
}

void UpdateChecker::snapshot(UpdateCheckResult *out) const {
    if (!out) return;
    std::lock_guard<std::mutex> lk(mu_);
    *out = result_;
}

void UpdateChecker::cancel() { job_.cancel(); }

void UpdateChecker::stop() {
    job_.stop();
    std::lock_guard<std::mutex> lk(mu_);
    phase_ = UPDATE_CHECK_IDLE;
    event_pending_ = false;
    memset(&result_, 0, sizeof(result_));
}
