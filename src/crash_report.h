#pragma once

#include <stddef.h>

// Crash/log report helpers for the launcher. Pure and host-testable: reads the
// selected profile's Minecraft logs/latest.log and newest crash-reports/ file,
// extracts a bounded, redacted exception summary, and persists a small launch
// outcome marker across the fresh-process relaunch.
//
// Security rules: only launcher-owned marker data and the game log/crash files
// are read here; never account.json, settings.cfg, launcher.log or java.log.
// Every displayed line passes through crash_redact_line() and secrets/account
// values are never written to the launch marker.

#define CRASH_MAX_LINES 240
#define CRASH_LINE_MAX 200
#define CRASH_VISIBLE_LINES 17
#define CRASH_PATH_MAX 400
#define CRASH_NAME_MAX 128
#define CRASH_ERROR_MAX 192
#define CRASH_PROFILE_MAX 64
#define CRASH_VERSION_MAX 64
#define CRASH_SUMMARY_MAX 200

#define CRASH_LATEST_MAX_BYTES (256 * 1024)
#define CRASH_REPORT_MAX_BYTES (512 * 1024)
#define CRASH_HS_ERR_SNAPSHOT_MAX 32
#define CRASH_MARKER_PATH "/data/tessel/last_launch.cfg"

#define CRASH_ISSUE_URL "https://github.com/MaCHeaMaRoBi/tessel/issues/new"
#define CRASH_ISSUE_URL_MAX 1800
#define CRASH_ISSUE_TITLE_MAX 110
#define CRASH_ISSUE_LINE_MAX 170
#define CRASH_ISSUE_MAX_LINES 30

enum CrashLineKind {
    CRASH_LINE_HEADER = 0,
    CRASH_LINE_ERROR = 1,
    CRASH_LINE_BODY = 2,
    CRASH_LINE_DIM = 3,
    CRASH_LINE_TRUNCATED = 4
};

struct CrashLine {
    char text[CRASH_LINE_MAX];
    unsigned char kind;
};

struct CrashReportView {
    int launch_failed;
    int has_crash_evidence;
    int clean_exit;
    int new_crash_report;
    int new_hs_err;
    int log_stopping;
    int normal_jvm_exit;
    int overrides_active;
    int vulkan_oom_hint;
    int opengl_fallback_hint;
    int truncated;
    int line_count;
    char profile[CRASH_PROFILE_MAX];
    char version[CRASH_VERSION_MAX];
    char game_dir[256];
    char latest_log_path[CRASH_PATH_MAX];
    char crash_report_path[CRASH_PATH_MAX];
    char crash_report_name[CRASH_NAME_MAX];
    char launch_error[CRASH_ERROR_MAX];
    char latest_summary[CRASH_SUMMARY_MAX];
    char crash_summary[CRASH_SUMMARY_MAX];
    CrashLine lines[CRASH_MAX_LINES];
};

enum CrashLaunchState {
    CRASH_LAUNCH_STARTED = 0,
    CRASH_LAUNCH_FAILED = 1
};

struct CrashLaunchMarker {
    CrashLaunchState state;
    char profile[CRASH_PROFILE_MAX];
    char version[CRASH_VERSION_MAX];
    char game_dir[256];
    char prev_crash[CRASH_NAME_MAX];
    char prev_hs_err[CRASH_HS_ERR_SNAPSHOT_MAX];
    char error[CRASH_ERROR_MAX];
    int normal_jvm_exit;
};

// Strict launcher game-dir validation used when consuming marker files:
// accepts only /data/tessel/game or /data/tessel/games/<safe-component>.
bool crash_game_dir_valid(const char *game_dir);

// General safe absolute path check used by the reader (host tests use /tmp
// roots too): non-empty, absolute, bounded, no control chars, no "." / ".."
// components.
bool crash_safe_game_dir(const char *game_dir);

bool crash_latest_log_path(const char *game_dir, char *out, size_t out_sz);
bool crash_newest_report(const char *game_dir, char *name, size_t name_sz,
                         int *count_out);

// Returns true when `name` is a safe direct child filename for crash-reports/.
bool crash_valid_report_name(const char *name);

// Sanitizes controls/ANSI/tabs and redacts token, secret and account-data
// patterns (plus optional literal strings such as the active profile id/name).
// Always NUL-terminates within out_sz; scans the whole input in > out_sz.
bool crash_redact_line(const char *in, const char *const *literals,
                       int n_literals, char *out, size_t out_sz);

// Loads the latest log/crash report for game_dir into out. `explicit_error` is
// shown prominently (and sets launch_failed) when non-empty; `prev_crash` is
// the crash-report snapshot taken before the launch (for new-crash evidence);
// `literals` are redacted literally throughout. Returns true if any source or
// error was loaded (out->line_count > 0 or launch_error non-empty).
bool crash_report_load(const char *game_dir, const char *profile,
                       const char *version, const char *explicit_error,
                       const char *prev_crash,
                       const char *const *literals, int n_literals,
                       CrashReportView *out,
                       const char *overrides_summary = NULL,
                       const char *hs_err_dir = NULL,
                       const char *prev_hs_err = NULL,
                       bool normal_jvm_exit = false);

bool crash_has_latest_crash_signature(const char *game_dir);

// Compact snapshot of direct regular hs_err_*.log files in an existing
// directory (for example /data/tessel). Changes when a new hs_err appears.
bool crash_hs_err_snapshot(const char *dir, char *out, size_t out_sz);

// Launch outcome marker persistence (atomic temp+rename, mode 0644).
bool crash_marker_write(const char *path, const CrashLaunchMarker *m);
bool crash_marker_read(const char *path, CrashLaunchMarker *out);
bool crash_marker_consume(const char *path, CrashLaunchMarker *out);
bool crash_marker_mark_normal_jvm_exit(const char *path);
bool crash_marker_clear(const char *path);

// Scroll clamp for the viewer (offset in logical display lines).
int crash_scroll_clamp(int total_lines, int visible_lines, int offset);

// Builds a bounded, prefilled GitHub new-issue URL (title=...&body=...)
// from a CrashReportView and launcher version. The view may be NULL for a
// generic bug report. Every included field is sanitized/redacted again
// (defense in depth), absolute paths/emails/IP addresses are scrubbed, and
// event/game paths and profile identifiers are omitted. Output is always
// <= CRASH_ISSUE_URL_MAX bytes (or shorter when out_sz is smaller); returns
// false and leaves out empty on invalid arguments or an unusably small buffer.
bool crash_build_issue_url(const CrashReportView *view,
                           const char *launcher_version, char *out,
                           size_t out_sz,
                           const char *overrides_summary = NULL);
