#include "async_job.h"

#include <chrono>

AsyncJob::AsyncJob()
    : running_(false), cancel_(false), generation_(0) {}

AsyncJob::~AsyncJob() {
    stop();
}

bool AsyncJob::start(Task task) {
    poll();
    if (thread_.joinable()) return false;
    if (!task) return false;

    uint64_t gen = generation_.fetch_add(1, std::memory_order_acq_rel) + 1;
    cancel_.store(false, std::memory_order_release);
    running_.store(true, std::memory_order_release);
    try {
        thread_ = std::thread([this, task, gen]() {
            // Keep a local copy so Task destruction happens on the worker
            // before running_ is cleared.
            Task fn = task;
            run_task(fn, gen);
        });
    } catch (...) {
        running_.store(false, std::memory_order_release);
        return false;
    }
    return true;
}

void AsyncJob::run_task(Task task, uint64_t gen) {
    task(*this, gen);
    running_.store(false, std::memory_order_release);
}

bool AsyncJob::running() const {
    return running_.load(std::memory_order_acquire);
}

bool AsyncJob::active() const {
    return thread_.joinable();
}

uint64_t AsyncJob::generation() const {
    return generation_.load(std::memory_order_acquire);
}

bool AsyncJob::cancelled() const {
    return cancel_.load(std::memory_order_acquire);
}

bool AsyncJob::current(uint64_t gen) const {
    if (cancel_.load(std::memory_order_acquire)) return false;
    return generation_.load(std::memory_order_acquire) == gen;
}

void AsyncJob::cancel() {
    cancel_.store(true, std::memory_order_release);
    generation_.fetch_add(1, std::memory_order_acq_rel);
}

bool AsyncJob::poll() {
    if (!thread_.joinable()) return false;
    if (running_.load(std::memory_order_acquire)) return false;
    thread_.join();
    return true;
}

void AsyncJob::stop() {
    cancel();
    if (thread_.joinable()) {
        // A worker might be between its final result publish and returning;
        // join waits for it without detaching.
        thread_.join();
    }
}

bool AsyncJob::sleep_ms(uint64_t gen, int ms) {
    if (ms <= 0) return !current(gen);
    int remaining = ms;
    while (remaining > 0) {
        if (!current(gen)) return true;
        int slice = remaining > 25 ? 25 : remaining;
        std::this_thread::sleep_for(std::chrono::milliseconds(slice));
        remaining -= slice;
    }
    return !current(gen);
}
