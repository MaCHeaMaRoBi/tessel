#include "async_job.h"

#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <thread>

static void test_basic_run_and_reap(void) {
    AsyncJob job;
    assert(!job.running());
    assert(!job.active());
    assert(job.generation() == 0);

    std::atomic<int> ran(0);
    uint64_t seen_gen = 0;
    bool seen_current = false;
    assert(job.start([&](AsyncJob &j, uint64_t gen) {
        seen_gen = gen;
        seen_current = j.current(gen);
        ran.store(1, std::memory_order_release);
        j.sleep_ms(gen, 10);
    }));
    assert(job.running());
    assert(job.active());
    assert(!job.start([](AsyncJob &, uint64_t) {}));
    assert(job.generation() == 1);
    for (int i = 0; i < 200 && job.running(); i++)
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    assert(job.poll());
    assert(!job.active());
    assert(!job.running());
    assert(ran.load() == 1);
    assert(seen_gen == 1);
    assert(seen_current);
}

static void test_cancel_and_stale_generation(void) {
    AsyncJob job;
    std::atomic<bool> started(false);
    std::atomic<bool> cancelled_observed(false);
    std::atomic<bool> published(false);
    std::atomic<uint64_t> saved(0);

    assert(job.start([&](AsyncJob &j, uint64_t gen) {
        started.store(true, std::memory_order_release);
        uint64_t start = j.generation();
        // Cancelling invalidates current(gen) and wakes sleep_ms early.
        while (!j.sleep_ms(gen, 1000)) {}
        if (start != gen || j.cancelled() || !j.current(gen)) {
            cancelled_observed.store(true, std::memory_order_release);
        }
        // A stale result must not be published after cancellation.
        if (j.current(gen)) {
            saved.store(42, std::memory_order_release);
            published.store(true, std::memory_order_release);
        }
    }));
    for (int i = 0; i < 200 && !started.load(); i++)
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    assert(started.load());
    uint64_t gen_before = job.generation();
    job.cancel();
    assert(job.cancelled());
    assert(job.generation() != gen_before);
    assert(!job.current(gen_before));
    for (int i = 0; i < 300 && job.running(); i++)
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    assert(!job.running());
    assert(job.poll());
    assert(cancelled_observed.load());
    assert(!published.load());
    assert(saved.load() == 0);
}

static void test_stop_then_restart(void) {
    AsyncJob job;
    std::atomic<int> progress(0);
    assert(job.start([&](AsyncJob &j, uint64_t gen) {
        while (!j.sleep_ms(gen, 500)) progress.fetch_add(1);
        progress.fetch_add(100);
    }));
    for (int i = 0; i < 200 && progress.load() == 0; i++)
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    uint64_t gen1 = job.generation();
    job.stop();
    assert(!job.active());
    assert(!job.running());
    assert(job.cancelled());
    assert(progress.load() >= 100);
    assert(job.generation() > gen1);

    // start() resets cancel and uses a fresh generation.
    uint64_t seen = 0;
    assert(job.start([&](AsyncJob &j, uint64_t gen) {
        seen = gen;
        assert(j.current(gen));
        assert(!j.cancelled());
    }));
    for (int i = 0; i < 300 && job.running(); i++)
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    assert(job.poll());
    assert(seen == job.generation());
    assert(seen > gen1 + 1);
}

int main() {
    test_basic_run_and_reap();
    test_cancel_and_stale_generation();
    test_stop_then_restart();
    std::printf("async_job self-check OK\n");
    return 0;
}
