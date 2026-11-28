#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#include <fanstik/sched/thread.h>

static void thread_entry(void *arg)
{
    (void)arg;
    /* Thread entry just returns; thread_exit is called by trampoline. */
}

int main(void)
{
    /* sched_init is not callable on host directly without the full
     * scheduler state, but we can test the API constants and types. */
    assert(THREAD_STATE_RUNNABLE == 0u);
    assert(THREAD_STATE_RUNNING == 1u);
    assert(THREAD_STATE_BLOCKED == 2u);
    assert(THREAD_STATE_TERMINATED == 3u);
    assert(THREAD_MAX == 8u);
    assert(THREAD_TIME_SLICE_TICKS == 10u);

    /* thread_create should fail before sched_init on host (no heap
     * context), but we verify the symbol exists by taking its address. */
    int (*create_fn)(thread_entry_t, void *, uint8_t) = thread_create;
    void (*yield_fn)(void) = thread_yield;
    void (*tick_fn)(void) = sched_tick;
    void (*start_fn)(void) = sched_start;
    void (*init_fn)(void) = sched_init;
    struct thread *(*current_fn)(void) = sched_current;
    uint64_t (*count_fn)(void) = sched_thread_count;

    (void)create_fn;
    (void)yield_fn;
    (void)tick_fn;
    (void)start_fn;
    (void)init_fn;
    (void)current_fn;
    (void)count_fn;

    /* Verify thread_entry has the correct prototype. */
    thread_entry_t entry = thread_entry;
    (void)entry;

    puts("sched tests: all checks passed");
    return 0;
}
