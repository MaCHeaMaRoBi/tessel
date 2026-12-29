#include "world_manager.h"
#include "async_job.h"
#include "disk_space.h"
#include "log.h"

#include <cstdio>
#include <cstring>
#include <ctime>
#include <mutex>
#include <new>
#include <string>

namespace {

AsyncJob g_job;
std::mutex g_mu;
WorldJobStatus g_pub;
WorldList g_res_worlds;
WorldBackupList g_res_backups;
bool g_event_pending = false;

void finish_publish(const WorldJobStatus &st, WorldJobOp op) {
    std::lock_guard<std::mutex> lk(g_mu);
    g_pub = st;
    g_pub.op = op;
    g_event_pending = true;
}

WorldJobStatus make_status(WorldJobOp op, const char *folder,
                           const char *backup_id, const char *msg) {
    WorldJobStatus st;
    memset(&st, 0, sizeof(st));
    st.op = op;
    st.phase = WORLD_JOB_RUNNING;
    if (folder) snprintf(st.world_folder, sizeof(st.world_folder), "%s", folder);
    if (backup_id) snprintf(st.backup_id, sizeof(st.backup_id), "%s", backup_id);
    if (msg) snprintf(st.message, sizeof(st.message), "%s", msg);
    return st;
}

struct WorkerCtx {
    AsyncJob *job;
    uint64_t gen;
};

const char *stage_message(WorldJobOp op, int stage) {
    if (stage == WORLD_STAGE_SAFETY_BACKUP) return "Creating safety backup...";
    if (op == WORLD_OP_BACKUP) {
        if (stage == WORLD_STAGE_MEASURE) return "Measuring world...";
        return "Backing up world...";
    }
    if (op == WORLD_OP_RESTORE) {
        if (stage == WORLD_STAGE_VERIFY) return "Verifying backup...";
        if (stage == WORLD_STAGE_COPY) return "Restoring legacy backup...";
        if (stage == WORLD_STAGE_SWAP) return "Restoring backup...";
    }
    if (op == WORLD_OP_DELETE && stage == WORLD_STAGE_DELETE)
        return "Deleting world...";
    return NULL;
}

void worker_progress(void *p, const WorldProgress *prog) {
    WorkerCtx *ctx = (WorkerCtx *)p;
    if (!ctx || !prog || !ctx->job->current(ctx->gen)) return;
    std::lock_guard<std::mutex> lk(g_mu);
    if (!ctx->job->current(ctx->gen)) return;
    g_pub.done_bytes = prog->done_bytes;
    g_pub.total_bytes = prog->total_bytes;
    g_pub.done_files = prog->done_files;
    g_pub.total_files = prog->total_files;
    g_pub.stage = prog->stage;
    const char *msg = stage_message(g_pub.op, prog->stage);
    if (msg) snprintf(g_pub.message, sizeof(g_pub.message), "%s", msg);
}

bool worker_cancelled(void *p) {
    WorkerCtx *ctx = (WorkerCtx *)p;
    if (!ctx) return true;
    return !ctx->job->current(ctx->gen);
}

void run_scan_worlds(AsyncJob &job, uint64_t gen, const std::string &game_dir) {
    WorldJobStatus st = make_status(WORLD_OP_SCAN_WORLDS, NULL, NULL,
                                    "Scanning worlds...");
    WorldList *list = new (std::nothrow) WorldList;
    int count = 0;
    if (list) count = worlds_list(game_dir.c_str(), list);
    if (!job.current(gen)) {
        delete list;
        st.phase = WORLD_JOB_CANCELLED;
        snprintf(st.message, sizeof(st.message), "Scan cancelled");
        finish_publish(st, WORLD_OP_SCAN_WORLDS);
        return;
    }
    {
        std::lock_guard<std::mutex> lk(g_mu);
        if (list) {
            g_res_worlds = *list;
            delete list;
        } else {
            memset(&g_res_worlds, 0, sizeof(g_res_worlds));
        }
        g_pub = st;
        g_pub.done_bytes = g_pub.total_bytes = 0;
        g_pub.done_files = g_pub.total_files = 0;
        g_pub.phase = WORLD_JOB_DONE;
        snprintf(g_pub.message, sizeof(g_pub.message), "%d world%s found",
                 count, count == 1 ? "" : "s");
        g_event_pending = true;
    }
    logf("worlds: scan count=%d dir=%s", count, game_dir.c_str());
}

void run_scan_backups(AsyncJob &job, uint64_t gen, const std::string &backup_root,
                      const std::string &world_folder) {
    WorldJobStatus st = make_status(WORLD_OP_SCAN_BACKUPS,
                                    world_folder.c_str(), NULL,
                                    "Loading backups...");
    WorldBackupList *list = new (std::nothrow) WorldBackupList;
    int count = 0;
    if (list) count = worlds_list_backups(backup_root.c_str(), world_folder.c_str(), list);
    if (!job.current(gen)) {
        delete list;
        st.phase = WORLD_JOB_CANCELLED;
        snprintf(st.message, sizeof(st.message), "Scan cancelled");
        finish_publish(st, WORLD_OP_SCAN_BACKUPS);
        return;
    }
    {
        std::lock_guard<std::mutex> lk(g_mu);
        if (list) {
            g_res_backups = *list;
            delete list;
        } else {
            memset(&g_res_backups, 0, sizeof(g_res_backups));
        }
        g_pub = st;
        g_pub.done_bytes = g_pub.total_bytes = 0;
        g_pub.done_files = g_pub.total_files = 0;
        g_pub.phase = WORLD_JOB_DONE;
        snprintf(g_pub.message, sizeof(g_pub.message), "%d backup%s found",
                 count, count == 1 ? "" : "s");
        g_event_pending = true;
    }
    logf("worlds: backups world=%s count=%d", world_folder.c_str(), count);
}

void run_backup(AsyncJob &job, uint64_t gen, const std::string &game_dir,
                const std::string &world_folder, const std::string &profile,
                const std::string &backup_root) {
    WorldJobStatus st = make_status(WORLD_OP_BACKUP, world_folder.c_str(), NULL,
                                    "Backing up world...");
    WorkerCtx ctx = {&job, gen};
    char id[WORLD_BACKUP_ID_MAX] = "";
    char err[192] = "";
    bool ok = worlds_backup_create(
        game_dir.c_str(), world_folder.c_str(), profile.c_str(),
        backup_root.c_str(), (long long)time(NULL), tessel_disk_free_bytes,
        id, sizeof(id), err, sizeof(err), worker_progress, &ctx,
        worker_cancelled, &ctx);
    if (!job.current(gen)) {
        st.phase = WORLD_JOB_CANCELLED;
        snprintf(st.message, sizeof(st.message), "Backup cancelled");
        finish_publish(st, WORLD_OP_BACKUP);
        return;
    }
    if (ok) {
        st.phase = WORLD_JOB_DONE;
        snprintf(st.backup_id, sizeof(st.backup_id), "%s", id);
        snprintf(st.message, sizeof(st.message), "Backup created: %s", id);
    } else {
        st.phase = WORLD_JOB_ERROR;
        snprintf(st.message, sizeof(st.message), "Backup failed: %s",
                 err[0] ? err : "unknown error");
    }
    finish_publish(st, WORLD_OP_BACKUP);
    logf("worlds: backup world=%s ok=%d id=%s %s", world_folder.c_str(),
         ok ? 1 : 0, id, err);
}

void run_restore(AsyncJob &job, uint64_t gen, const std::string &game_dir,
                 const std::string &world_folder, const std::string &profile,
                 const std::string &backup_root, const std::string &backup_id) {
    WorldJobStatus st = make_status(WORLD_OP_RESTORE, world_folder.c_str(),
                                    backup_id.c_str(), "Verifying backup...");
    WorkerCtx ctx = {&job, gen};
    char err[192] = "";
    char safety_id[WORLD_BACKUP_ID_MAX] = "";
    bool legacy = false;
    bool ok = worlds_backup_restore(
        game_dir.c_str(), world_folder.c_str(), profile.c_str(),
        backup_root.c_str(), backup_id.c_str(), (long long)time(NULL),
        tessel_disk_free_bytes, safety_id, sizeof(safety_id), &legacy,
        err, sizeof(err), worker_progress, &ctx, worker_cancelled, &ctx);
    if (ok) {
        // The swap is non-cancelable; once it completed, report success even
        // if a cancel arrived while finishing the commit.
        st.phase = WORLD_JOB_DONE;
        if (legacy && safety_id[0])
            snprintf(st.message, sizeof(st.message),
                     "Restored legacy backup %s (unverified; safety backup %s)",
                     backup_id.c_str(), safety_id);
        else if (legacy)
            snprintf(st.message, sizeof(st.message),
                     "Restored legacy backup %s (unverified)", backup_id.c_str());
        else if (safety_id[0])
            snprintf(st.message, sizeof(st.message),
                     "Restored world from backup %s (safety backup %s)",
                     backup_id.c_str(), safety_id);
        else
            snprintf(st.message, sizeof(st.message),
                     "Restored world from backup %s", backup_id.c_str());
    } else if (!job.current(gen)) {
        st.phase = WORLD_JOB_CANCELLED;
        if (safety_id[0])
            snprintf(st.message, sizeof(st.message),
                     "Restore cancelled; safety backup %s kept", safety_id);
        else
            snprintf(st.message, sizeof(st.message), "Restore cancelled");
        finish_publish(st, WORLD_OP_RESTORE);
        return;
    } else {
        st.phase = WORLD_JOB_ERROR;
        snprintf(st.message, sizeof(st.message), "Restore failed: %s",
                 err[0] ? err : "unknown error");
    }
    finish_publish(st, WORLD_OP_RESTORE);
    logf("worlds: restore world=%s backup=%s ok=%d legacy=%d safety=%s %s",
         world_folder.c_str(), backup_id.c_str(), ok ? 1 : 0, legacy ? 1 : 0,
         safety_id, err);
}

void run_delete(AsyncJob &job, uint64_t gen, const std::string &game_dir,
                const std::string &world_folder, const std::string &profile,
                const std::string &backup_root) {
    WorldJobStatus st = make_status(WORLD_OP_DELETE, world_folder.c_str(), NULL,
                                    "Creating safety backup...");
    WorkerCtx ctx = {&job, gen};
    char err[192] = "";
    char safety_id[WORLD_BACKUP_ID_MAX] = "";
    bool ok = worlds_delete(
        game_dir.c_str(), world_folder.c_str(), profile.c_str(),
        backup_root.c_str(), (long long)time(NULL), tessel_disk_free_bytes,
        safety_id, sizeof(safety_id), err, sizeof(err), worker_progress, &ctx,
        worker_cancelled, &ctx);
    if (ok) {
        // Delete commits at the move-aside rename; never report cancelled for
        // a world that is already gone.
        st.phase = WORLD_JOB_DONE;
        if (safety_id[0])
            snprintf(st.message, sizeof(st.message),
                     "World deleted (safety backup %s)", safety_id);
        else
            snprintf(st.message, sizeof(st.message), "World deleted");
    } else if (!job.current(gen)) {
        st.phase = WORLD_JOB_CANCELLED;
        if (safety_id[0])
            snprintf(st.message, sizeof(st.message),
                     "Delete cancelled; safety backup %s kept", safety_id);
        else
            snprintf(st.message, sizeof(st.message), "Delete cancelled");
        finish_publish(st, WORLD_OP_DELETE);
        return;
    } else {
        st.phase = WORLD_JOB_ERROR;
        snprintf(st.message, sizeof(st.message), "Delete failed: %s",
                 err[0] ? err : "unknown error");
    }
    finish_publish(st, WORLD_OP_DELETE);
    logf("worlds: delete world=%s ok=%d safety=%s %s", world_folder.c_str(),
         ok ? 1 : 0, safety_id, err);
}

int start_job(const WorldJobStatus &initial, AsyncJob::Task task) {
    g_job.poll();
    if (g_job.active() || g_job.running()) return -1;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_pub = initial;
        g_event_pending = false;
    }
    if (!g_job.start(task)) {
        std::lock_guard<std::mutex> lk(g_mu);
        g_pub.phase = WORLD_JOB_ERROR;
        snprintf(g_pub.message, sizeof(g_pub.message),
                 "could not start background job");
        return -1;
    }
    return 0;
}

} // namespace

int world_manager_scan_worlds(const char *game_dir) {
    if (!game_dir || !game_dir[0]) return -1;
    std::string gd(game_dir);
    WorldJobStatus st = make_status(WORLD_OP_SCAN_WORLDS, NULL, NULL,
                                    "Scanning worlds...");
    return start_job(st, [gd](AsyncJob &job, uint64_t gen) {
        run_scan_worlds(job, gen, gd);
    });
}

int world_manager_scan_backups(const char *backup_root, const char *world_folder) {
    if (!backup_root || !backup_root[0] ||
        !worlds_valid_folder_name(world_folder))
        return -1;
    std::string br(backup_root), wf(world_folder);
    WorldJobStatus st = make_status(WORLD_OP_SCAN_BACKUPS, world_folder, NULL,
                                    "Loading backups...");
    return start_job(st, [br, wf](AsyncJob &job, uint64_t gen) {
        run_scan_backups(job, gen, br, wf);
    });
}

int world_manager_backup(const char *game_dir, const char *world_folder,
                         const char *profile_name, const char *backup_root) {
    if (!game_dir || !game_dir[0] || !worlds_valid_folder_name(world_folder) ||
        !backup_root || !backup_root[0])
        return -1;
    std::string gd(game_dir), wf(world_folder);
    std::string prof(profile_name ? profile_name : "");
    std::string br(backup_root);
    WorldJobStatus st = make_status(WORLD_OP_BACKUP, world_folder, NULL,
                                    "Backing up world...");
    return start_job(st, [gd, wf, prof, br](AsyncJob &job, uint64_t gen) {
        run_backup(job, gen, gd, wf, prof, br);
    });
}

int world_manager_restore(const char *game_dir, const char *world_folder,
                          const char *profile_name, const char *backup_root,
                          const char *backup_id) {
    if (!game_dir || !game_dir[0] || !worlds_valid_folder_name(world_folder) ||
        !backup_root || !backup_root[0] || !worlds_valid_backup_id(backup_id))
        return -1;
    std::string gd(game_dir), wf(world_folder), br(backup_root), bi(backup_id);
    std::string prof(profile_name ? profile_name : "");
    WorldJobStatus st = make_status(WORLD_OP_RESTORE, world_folder, backup_id,
                                    "Verifying backup...");
    return start_job(st, [gd, wf, prof, br, bi](AsyncJob &job, uint64_t gen) {
        run_restore(job, gen, gd, wf, prof, br, bi);
    });
}

int world_manager_delete(const char *game_dir, const char *world_folder,
                         const char *profile_name, const char *backup_root) {
    if (!game_dir || !game_dir[0] || !worlds_valid_folder_name(world_folder) ||
        !backup_root || !backup_root[0])
        return -1;
    std::string gd(game_dir), wf(world_folder);
    std::string prof(profile_name ? profile_name : "");
    std::string br(backup_root);
    WorldJobStatus st = make_status(WORLD_OP_DELETE, world_folder, NULL,
                                    "Creating safety backup...");
    return start_job(st, [gd, wf, prof, br](AsyncJob &job, uint64_t gen) {
        run_delete(job, gen, gd, wf, prof, br);
    });
}

int world_manager_tick(void) {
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

bool world_manager_busy(void) {
    return g_job.running() || g_job.active();
}

void world_manager_snapshot(WorldJobStatus *out) {
    if (!out) return;
    std::lock_guard<std::mutex> lk(g_mu);
    *out = g_pub;
}

bool world_manager_result_worlds(WorldList *out) {
    if (!out) return false;
    std::lock_guard<std::mutex> lk(g_mu);
    if (g_pub.op != WORLD_OP_SCAN_WORLDS || g_pub.phase != WORLD_JOB_DONE)
        return false;
    *out = g_res_worlds;
    return true;
}

bool world_manager_result_backups(WorldBackupList *out) {
    if (!out) return false;
    std::lock_guard<std::mutex> lk(g_mu);
    if (g_pub.op != WORLD_OP_SCAN_BACKUPS || g_pub.phase != WORLD_JOB_DONE)
        return false;
    *out = g_res_backups;
    return true;
}

void world_manager_cancel(void) {
    g_job.cancel();
}

void world_manager_stop(void) {
    g_job.stop();
    std::lock_guard<std::mutex> lk(g_mu);
    g_event_pending = false;
    g_pub.phase = WORLD_JOB_IDLE;
}
