#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include <fanstik/sched/thread.h>

static void thread_entry(void *arg)
{
    (void)arg;
}

int main(void)
{
    assert(THREAD_STATE_RUNNABLE == 0u);
    assert(THREAD_STATE_RUNNING == 1u);
    assert(THREAD_STATE_BLOCKED == 2u);
    assert(THREAD_STATE_TERMINATED == 3u);
    assert(THREAD_MAX == 8u);
    assert(THREAD_TIME_SLICE_TICKS == 10u);

    /* Keep the C context layout synchronized with switch.S offsets. */
    assert(offsetof(struct thread_context, r15) == 0u);
    assert(offsetof(struct thread_context, r14) == 8u);
    assert(offsetof(struct thread_context, r13) == 16u);
    assert(offsetof(struct thread_context, r12) == 24u);
    assert(offsetof(struct thread_context, rbp) == 32u);
    assert(offsetof(struct thread_context, rbx) == 40u);
    assert(offsetof(struct thread_context, rflags) == 48u);
    assert(offsetof(struct thread_context, rip) == 56u);
    assert(offsetof(struct thread_context, rsp) == 64u);
    assert(sizeof(struct thread_context) == 72u);

    {
        int (*create_fn)(thread_entry_t, void *, uint8_t) = thread_create;
        void (*yield_fn)(void) = thread_yield;
        void (*exit_fn)(void) = thread_exit;
        void (*tick_fn)(void) = sched_tick;
        void (*start_fn)(void) = sched_start;
        void (*init_fn)(void) = sched_init;
        struct thread *(*current_fn)(void) = sched_current;
        uint64_t (*count_fn)(void) = sched_thread_count;
        thread_entry_t entry = thread_entry;

        (void)create_fn;
        (void)yield_fn;
        (void)exit_fn;
        (void)tick_fn;
        (void)start_fn;
        (void)init_fn;
        (void)current_fn;
        (void)count_fn;
        (void)entry;
    }

    puts("sched tests: all checks passed");
    return 0;
}
