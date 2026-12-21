// Minimal single-worker async job for the launcher.
//
// One AsyncJob owns at most one std::thread at a time. The owner (UI thread)
// starts a task, optionally requests cooperative cancellation, polls for
// completion, and joins before teardown/relaunch. Workers never detach and
// never touch UI objects; they publish results through their own state and the
// generation/cancel predicates below so stale results can be discarded.
#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <thread>

class AsyncJob {
public:
    // Task receives this job plus the job generation captured at start().
    using Task = std::function<void(AsyncJob &job, uint64_t generation)>;

    AsyncJob();
    ~AsyncJob();

    AsyncJob(const AsyncJob &) = delete;
    AsyncJob &operator=(const AsyncJob &) = delete;

    // Starts `task` when no worker thread is live. A finished previous thread
    // is joined first. Returns false if the previous task is still running or
    // the thread cannot be created.
    bool start(Task task);

    // True while the task function is still executing (including while it is
    // observing a cancellation request).
    bool running() const;

    // True while a worker thread is still joinable (running or finished but
    // not yet polled/joined).
    bool active() const;

    uint64_t generation() const;
    bool cancelled() const;

    // Generation/cancel gate for workers publishing results: true only when
    // `gen` is still the active generation and no cancel was requested.
    bool current(uint64_t gen) const;

    // Requests cooperative cancellation and invalidates the current
    // generation. Does not block or join.
    void cancel();

    // Joins a finished worker if one is pending. Returns true when a join
    // happened. Never blocks on a running worker.
    bool poll();

    // Cancels and joins. May block until the task observes cancellation and
    // returns (for example, until an in-flight network request completes).
    // Call from the owner thread before launch/teardown, never from the worker.
    void stop();

    // Cooperative interruptible sleep used by polling workers. Returns true
    // early if cancellation was requested or the generation changed.
    bool sleep_ms(uint64_t gen, int ms);

private:
    void run_task(Task task, uint64_t gen);

    std::atomic<bool> running_;
    std::atomic<bool> cancel_;
    std::atomic<uint64_t> generation_;
    std::thread thread_;
};
