#ifndef FANSTIK_SCHED_THREAD_H
#define FANSTIK_SCHED_THREAD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Thread states. */
#define THREAD_STATE_RUNNABLE 0u
#define THREAD_STATE_RUNNING 1u
#define THREAD_STATE_BLOCKED 2u
#define THREAD_STATE_TERMINATED 3u

/* Maximum number of kernel threads supported by the early scheduler. */
#define THREAD_MAX 8

/* Default time slice in timer ticks for round-robin scheduling. */
#define THREAD_TIME_SLICE_TICKS 10u

/* Saved CPU context for a thread switch. The layout must match switch.S. */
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

/* Thread control block. */
struct thread {
    uint64_t id;
    uint8_t state;
    uint8_t priority;
    uint64_t time_slice_remaining;
    struct thread_context ctx;
    /* Kernel stack for this thread, allocated by the scheduler. */
    uint8_t *kstack;
    uint64_t kstack_size;
    struct thread *next;
};

/* Function prototype for a thread entry point. */
typedef void (*thread_entry_t)(void *arg);

/* Trampoline for new threads (defined in switch.S). Declared extern so
 * sched.c can take its address. */
extern void thread_trampoline(void);

/* Create a new thread. Returns the thread id on success, or -1 on failure. */
int thread_create(thread_entry_t entry, void *arg, uint8_t priority);

/* Yield the CPU voluntarily from the current thread. */
void thread_yield(void);

/* Terminate the current kernel thread and schedule another runnable thread. */
void thread_exit(void);

/* Scheduler entry point called from the timer IRQ handler. */
void sched_tick(void);

/* Initialise the scheduler and start the first thread. Does not return. */
void sched_start(void);

/* Initialise the scheduler state (idle thread). Called before sched_start. */
void sched_init(void);

/* Get the currently running thread. */
struct thread *sched_current(void);

/* Get the total number of created threads. */
uint64_t sched_thread_count(void);

#endif /* FANSTIK_SCHED_THREAD_H */
