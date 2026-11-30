#ifndef FANSTIK_SCHED_THREAD_H
#define FANSTIK_SCHED_THREAD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define THREAD_STATE_RUNNABLE 0u
#define THREAD_STATE_RUNNING 1u
#define THREAD_STATE_BLOCKED 2u
#define THREAD_STATE_TERMINATED 3u

/* Includes the always-present idle thread. */
#define THREAD_MAX 8u
#define THREAD_TIME_SLICE_TICKS 10u

/* Saved callee-preserved context. Offsets are shared with switch.S. */
struct thread_context {
    uint64_t r15;
    uint64_t r14;
    uint64_t r13;
    uint64_t r12;
    uint64_t rbp;
    uint64_t rbx;
    uint64_t rflags;
    uint64_t rip;
    uint64_t rsp;
} __attribute__((packed));

struct thread {
    uint64_t id;
    uint8_t state;
    uint8_t priority; /* Reserved for a future priority-aware scheduler. */
    uint64_t time_slice_remaining;
    struct thread_context ctx;
    uint8_t *kstack;
    uint64_t kstack_size;
    struct thread *next;
};

typedef void (*thread_entry_t)(void *arg);

extern void thread_trampoline(void);

/* Saves the current context and resumes the supplied context. */
void switch_threads(struct thread_context *old_ctx,
                    const struct thread_context *new_ctx);

int thread_create(thread_entry_t entry, void *arg, uint8_t priority);
void thread_yield(void);
void thread_exit(void);
void sched_tick(void);
void sched_start(void);
void sched_init(void);
struct thread *sched_current(void);
uint64_t sched_thread_count(void);

#endif /* FANSTIK_SCHED_THREAD_H */
