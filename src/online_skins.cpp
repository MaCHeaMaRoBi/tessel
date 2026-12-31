#include "online_skins.h"
#include "http.h"
#include "mc_version.h"

#include <cstdlib>
#include <cstring>
#include <string>

const char *online_skins_probe_url(const char *version_id) {
    if (!mc_version_id_supports_online_skins(version_id)) return NULL;
    if (strcmp(version_id, "1.21.11") == 0)
        return TESSEL_SERVICES_PUBLIC_KEYS_URL;
    if (strcmp(version_id, "26.4.1") == 0)
        return TESSEL_SERVICES_DISCOVERY_URL;
    return NULL;
}

static bool probe_body_ok(const char *body, size_t bytes) {
    if (!body || bytes == 0 || bytes > ONLINE_SKINS_PROBE_MAX_BYTES)
        return false;
    size_t i = 0;
    while (i < bytes) {
        unsigned char c = (unsigned char)body[i];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            i++;
            continue;
        }
        return c == '{';
    }
    return false;
}

OnlineSkinsChecker::OnlineSkinsChecker()
    : phase_(ONLINE_SKINS_CHECK_IDLE), event_pending_(false) {}

OnlineSkinsChecker::~OnlineSkinsChecker() { stop(); }

bool OnlineSkinsChecker::start(const char *version_id) {
    const char *url = online_skins_probe_url(version_id);
    if (!url || !http_url_services_probe_allowed(url)) return false;
    job_.poll();
    if (job_.active() || job_.running()) return false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        phase_ = ONLINE_SKINS_CHECK_RUNNING;
        event_pending_ = false;
    }
    std::string url_copy(url);
    if (!job_.start([this, url_copy](AsyncJob &job, uint64_t gen) {
            worker_run(job, gen, url_copy.c_str());
        })) {
        std::lock_guard<std::mutex> lk(mu_);
        phase_ = ONLINE_SKINS_CHECK_UNREACHABLE;
        event_pending_ = false;
        return false;
    }
    return true;
}

void OnlineSkinsChecker::worker_run(AsyncJob &job, uint64_t gen,
                                    const char *url) {
    if (job.cancelled() || !job.current(gen)) {
        std::lock_guard<std::mutex> lk(mu_);
        phase_ = ONLINE_SKINS_CHECK_CANCELLED;
        event_pending_ = true;
        return;
    }
    char *body = NULL;
    size_t bytes = 0;
    int status = 0;
    int neterr = 0;
    // No auth headers/tokens/account data. libSceHttp keeps default TLS
    // certificate verification enabled and redirects disabled.
    int rc = http_services_probe_get(url, ONLINE_SKINS_PROBE_TIMEOUT_MS,
                                     &body, &bytes, &status, &neterr);
    bool ok = rc == 0 && neterr == 0 && status == 200 &&
              probe_body_ok(body, bytes);
    free(body);
    OnlineSkinsCheckPhase ph;
    if (job.cancelled() || !job.current(gen))
        ph = ONLINE_SKINS_CHECK_CANCELLED;
    else
        ph = ok ? ONLINE_SKINS_CHECK_REACHABLE : ONLINE_SKINS_CHECK_UNREACHABLE;
    std::lock_guard<std::mutex> lk(mu_);
    phase_ = ph;
    event_pending_ = true;
}

int OnlineSkinsChecker::tick() {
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

bool OnlineSkinsChecker::busy() const {
    return job_.running() || job_.active();
}

OnlineSkinsCheckPhase OnlineSkinsChecker::phase() const {
    std::lock_guard<std::mutex> lk(mu_);
    return phase_;
}

void OnlineSkinsChecker::cancel() { job_.cancel(); }

void OnlineSkinsChecker::stop() {
    job_.stop();
    std::lock_guard<std::mutex> lk(mu_);
    phase_ = ONLINE_SKINS_CHECK_IDLE;
    event_pending_ = false;
}
