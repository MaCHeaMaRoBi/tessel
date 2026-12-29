#include "usb_import_manager.h"
#include "async_job.h"
#include "log.h"

#include <cstdio>
#include <cstring>
#include <mutex>
#include <new>
#include <string>

namespace {

AsyncJob g_job;
std::mutex g_mu;
UsbImportStatus g_pub;
UsbImportPlan g_plan;
bool g_plan_valid = false;
bool g_event_pending = false;

UsbImportStatus make_status(int op, const char *msg) {
    UsbImportStatus st;
    memset(&st, 0, sizeof(st));
    st.op = op;
    st.phase = USB_IMPORT_PHASE_RUNNING;
    if (msg) snprintf(st.message, sizeof(st.message), "%s", msg);
    return st;
}

void finish_publish(const UsbImportStatus &st) {
    std::lock_guard<std::mutex> lk(g_mu);
    g_pub = st;
    g_event_pending = true;
}

struct WorkerCtx {
    AsyncJob *job;
    uint64_t gen;
};

void worker_progress(void *p, const UsbImportProgress *pr) {
    WorkerCtx *ctx = (WorkerCtx *)p;
    if (!ctx || !pr || !ctx->job->current(ctx->gen)) return;
    std::lock_guard<std::mutex> lk(g_mu);
    if (!ctx->job->current(ctx->gen)) return;
    g_pub.stage = pr->stage;
    g_pub.done_bytes = pr->done_bytes;
    g_pub.total_bytes = pr->total_bytes;
    g_pub.done_files = pr->done_files;
    g_pub.total_files = pr->total_files;
    g_pub.done_items = pr->done_items;
    g_pub.total_items = pr->total_items;
    snprintf(g_pub.item, sizeof(g_pub.item), "%s", pr->item);
    if (pr->stage == 0)
        snprintf(g_pub.message, sizeof(g_pub.message), "Scanning USB...");
    else if (pr->stage == 2)
        snprintf(g_pub.message, sizeof(g_pub.message), "Finishing import...");
    else
        snprintf(g_pub.message, sizeof(g_pub.message), "Copying from USB...");
}

bool worker_cancelled(void *p) {
    WorkerCtx *ctx = (WorkerCtx *)p;
    if (!ctx) return true;
    return !ctx->job->current(ctx->gen);
}

void run_scan(AsyncJob &job, uint64_t gen, const std::string &game_dir) {
    UsbImportStatus st = make_status(USB_IMPORT_OP_SCAN, "Scanning USB...");
    UsbImportPlan *plan = new (std::nothrow) UsbImportPlan;
    if (!plan) {
        st.phase = USB_IMPORT_PHASE_ERROR;
        snprintf(st.message, sizeof(st.message), "Scan failed: out of memory");
        finish_publish(st);
        return;
    }
    memset(plan, 0, sizeof(*plan));
    char root[USB_IMPORT_PATH_MAX] = "";
    char err[USB_IMPORT_ERROR_MAX] = "";
    bool ok = false;
    UsbDiscovery disc;
    memset(&disc, 0, sizeof(disc));
    bool found = usb_import_find_usb_ex(&disc);
    logf("usb: sandbox probe /mnt exists=%d is_dir=%d errno=%d(%s)",
         disc.mnt_exists ? 1 : 0, disc.mnt_is_dir ? 1 : 0,
         disc.mnt_errno,
         disc.mnt_errno >= 0 ? usb_import_errno_name(disc.mnt_errno)
                             : "unprobed");
    for (int i = 0; i < disc.check_count; i++) {
        const UsbMountCheck &c = disc.checks[i];
        logf("usb: probe mount=%s mount_exists=%d is_dir=%d symlink=%d "
             "mount_errno=%d(%s) tessel=%s tessel_exists=%d is_dir=%d "
             "symlink=%d tessel_errno=%d(%s)",
             c.mount, c.mount_exists ? 1 : 0, c.mount_is_dir ? 1 : 0,
             c.mount_is_symlink ? 1 : 0, c.mount_errno,
             usb_import_errno_name(c.mount_errno), c.tessel,
             c.tessel_exists ? 1 : 0, c.tessel_is_dir ? 1 : 0,
             c.tessel_is_symlink ? 1 : 0, c.tessel_errno,
             usb_import_errno_name(c.tessel_errno));
    }
    if (!found) {
        usb_import_format_not_found(&disc, err, sizeof(err));
        logf("usb: not found: %s", err);
    } else {
        snprintf(root, sizeof(root), "%s", disc.root);
        WorkerCtx ctx = {&job, gen};
        ok = usb_import_scan(root, game_dir.c_str(), plan, err, sizeof(err),
                             worker_progress, &ctx, worker_cancelled, &ctx);
    }
    if (!job.current(gen)) {
        delete plan;
        st.phase = USB_IMPORT_PHASE_CANCELLED;
        snprintf(st.message, sizeof(st.message), "USB scan cancelled");
        finish_publish(st);
        return;
    }
    int valid_count = plan->valid_count;
    int invalid_count = plan->invalid_count;
    int conflict_count = plan->conflict_count;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_plan = *plan;
        g_plan_valid = ok;
        delete plan;
        g_pub = st;
        if (ok) {
            snprintf(g_pub.message, sizeof(g_pub.message),
                     "Found %d item%s (%d skipped, %d existing)",
                     valid_count, valid_count == 1 ? "" : "s",
                     invalid_count, conflict_count);
            g_pub.phase = USB_IMPORT_PHASE_DONE;
        } else {
            snprintf(g_pub.message, sizeof(g_pub.message), "%s",
                     err[0] ? err : "USB scan failed");
            g_pub.phase = USB_IMPORT_PHASE_ERROR;
        }
        g_event_pending = true;
    }
    logf("usb: scan ok=%d root=%s game=%s valid=%d skipped=%d conflicts=%d %s",
         ok ? 1 : 0, root, game_dir.c_str(), valid_count, invalid_count,
         conflict_count, err[0] ? err : "");
}

void run_copy(AsyncJob &job, uint64_t gen, UsbImportPlan *plan,
              bool overwrite_conflicts) {
    UsbImportStatus st = make_status(USB_IMPORT_OP_COPY, "Copying from USB...");
    st.total_bytes = plan->total_bytes;
    st.total_files = plan->total_files;
    st.total_items = plan->valid_count;
    WorkerCtx ctx = {&job, gen};
    char err[USB_IMPORT_ERROR_MAX] = "";
    bool ok = usb_import_copy(plan, overwrite_conflicts, err, sizeof(err),
                              worker_progress, &ctx, worker_cancelled, &ctx);
    if (ok) {
        st.phase = USB_IMPORT_PHASE_DONE;
        st.stage = 3;
        st.done_bytes = st.total_bytes;
        st.done_files = st.total_files;
        st.done_items = st.total_items;
        snprintf(st.message, sizeof(st.message), "Imported %d item%s",
                 plan->valid_count, plan->valid_count == 1 ? "" : "s");
    } else if (!job.current(gen)) {
        st.phase = USB_IMPORT_PHASE_CANCELLED;
        snprintf(st.message, sizeof(st.message),
                 "USB import cancelled; no files were changed");
    } else {
        st.phase = USB_IMPORT_PHASE_ERROR;
        snprintf(st.message, sizeof(st.message), "Import failed: %s",
                 err[0] ? err : "unknown error");
    }
    logf("usb: copy ok=%d overwrite=%d items=%d %s", ok ? 1 : 0,
         overwrite_conflicts ? 1 : 0, plan->valid_count, err);
    delete plan;
    finish_publish(st);
}

int start_job(const UsbImportStatus &initial, AsyncJob::Task task) {
    g_job.poll();
    if (g_job.active() || g_job.running()) return -1;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_pub = initial;
        g_event_pending = false;
    }
    if (!g_job.start(task)) {
        std::lock_guard<std::mutex> lk(g_mu);
        g_pub.phase = USB_IMPORT_PHASE_ERROR;
        snprintf(g_pub.message, sizeof(g_pub.message),
                 "could not start background USB job");
        return -1;
    }
    return 0;
}

} // namespace

int usb_import_manager_scan_begin(const char *game_dir) {
    if (!game_dir || !game_dir[0]) return -1;
    std::string gd(game_dir);
    UsbImportStatus st = make_status(USB_IMPORT_OP_SCAN, "Scanning USB...");
    return start_job(st, [gd](AsyncJob &job, uint64_t gen) {
        run_scan(job, gen, gd);
    });
}

int usb_import_manager_copy_begin(const UsbImportPlan *plan,
                                  bool overwrite_conflicts) {
    if (!plan) return -1;
    UsbImportPlan *copy = new (std::nothrow) UsbImportPlan;
    if (!copy) return -1;
    *copy = *plan;
    UsbImportStatus st = make_status(USB_IMPORT_OP_COPY, "Copying from USB...");
    st.total_bytes = copy->total_bytes;
    st.total_files = copy->total_files;
    st.total_items = copy->valid_count;
    int rc = start_job(st, [copy, overwrite_conflicts](AsyncJob &job,
                                                       uint64_t gen) {
        run_copy(job, gen, copy, overwrite_conflicts);
    });
    if (rc != 0) delete copy;
    return rc;
}

int usb_import_manager_tick(void) {
    g_job.poll();
    if (g_job.running()) return 1;
    bool pending = false;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        if (g_event_pending) {
            g_event_pending = false;
            pending = true;
        }
    }
    return pending ? 2 : 0;
}

bool usb_import_manager_busy(void) {
    return g_job.running() || g_job.active();
}

void usb_import_manager_snapshot(UsbImportStatus *out) {
    if (!out) return;
    std::lock_guard<std::mutex> lk(g_mu);
    *out = g_pub;
}

bool usb_import_manager_result_plan(UsbImportPlan *out) {
    if (!out) return false;
    std::lock_guard<std::mutex> lk(g_mu);
    if (!g_plan_valid) return false;
    *out = g_plan;
    return true;
}

void usb_import_manager_cancel(void) {
    g_job.cancel();
}

void usb_import_manager_stop(void) {
    g_job.stop();
    std::lock_guard<std::mutex> lk(g_mu);
    g_event_pending = false;
    g_plan_valid = false;
    g_pub.phase = USB_IMPORT_PHASE_IDLE;
}
