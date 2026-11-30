#include <fanstik/arch/spinlock.h>
#include <fanstik/mm/heap.h>
#include <fanstik/sched/thread.h>
#include <fanstik/serial.h>

#include <stddef.h>
#include <stdint.h>

extern void switch_threads(void *old_ctx, void *new_ctx);
extern void thread_exit(void);

/* Scheduler state. */
static struct thread *current_thread = 0;
static struct thread *ready_queue_head = 0;
static struct thread *ready_queue_tail = 0;
static uint64_t next_thread_id = 1u;
static uint64_t thread_count = 0;
static struct spinlock sched_lock;

/* The idle thread runs when no other thread is runnable. */
static struct thread idle_thread;
static uint8_t idle_stack[4096] __attribute__((aligned(16)));

/* Initialise a thread's saved context so that its first switch lands in
 * thread_trampoline with entry in %r15 and arg in %r14. */
static void thread_init_context(struct thread_context *ctx,
                                thread_entry_t entry, void *arg,
                                uint8_t *kstack, uint64_t kstack_size)
{
    /* Stack grows down; align the top of the stack to 16 bytes. */
    uint64_t stack_top = ((uint64_t)(uintptr_t)(kstack + kstack_size)) &
                         ~0xFull;

    for (size_t i = 0; i < sizeof(*ctx) / sizeof(uint64_t); i++) {
        ((uint64_t *)ctx)[i] = 0;
    }

    ctx->rip = (uint64_t)(uintptr_t)thread_trampoline;
    ctx->rflags = 0x00000202ull; /* Reserved bit 1 and IF enable interrupts. */
    ctx->rsp = stack_top - sizeof(uint64_t);

    /* Place thread_exit as a return address so that when entry() returns,
     * thread_trampoline's 'call thread_exit' path unwinds cleanly.
     * We store it just below the stack top. */
    uint64_t *stack = (uint64_t *)(uintptr_t)ctx->rsp;
    stack[0] = (uint64_t)(uintptr_t)thread_exit;

    /* Pass entry and arg via r15/r14, which switch_threads restores
     * before transferring to thread_trampoline. */
    ctx->r15 = (uint64_t)(uintptr_t)entry;
    ctx->r14 = (uint64_t)(uintptr_t)arg;
}

/* Enqueue a thread to the tail of the ready queue. */
static void ready_queue_push(struct thread *t)
{
    t->next = 0;
    if (ready_queue_tail == 0) {
        ready_queue_head = t;
        ready_queue_tail = t;
    } else {
        ready_queue_tail->next = t;
        ready_queue_tail = t;
    }
}

/* Dequeue the head of the ready queue. */
static struct thread *ready_queue_pop(void)
{
    struct thread *t = ready_queue_head;
    if (t != 0) {
        ready_queue_head = t->next;
        if (ready_queue_head == 0) {
            ready_queue_tail = 0;
        }
        t->next = 0;
    }
    return t;
}

/* Round-robin scheduler: pick the next runnable thread. */
static struct thread *sched_pick_next(void)
{
    struct thread *t = ready_queue_pop();
    if (t == 0) {
        return &idle_thread;
    }
    return t;
}

/* Context switch from prev to next. Must be called with sched_lock held. */
static void sched_switch(struct thread *prev, struct thread *next)
{
    if (prev == next) {
        return;
    }

    current_thread = next;
    next->state = THREAD_STATE_RUNNING;
    next->time_slice_remaining = THREAD_TIME_SLICE_TICKS;

    __asm__ volatile(
        "call switch_threads"
        : "=a"(prev)
        : "D"(prev), "S"(next)
        : "memory", "cc"
    );
}

/* Timer tick handler: called from PIT IRQ0. Implements round-robin. */
void sched_tick(void)
{
    uint32_t flags = spinlock_acquire(&sched_lock);

    if (current_thread == 0) {
        spinlock_release(&sched_lock, flags);
        return;
    }

    if (current_thread != &idle_thread &&
        current_thread->state == THREAD_STATE_RUNNING) {
        if (current_thread->time_slice_remaining > 0) {
            current_thread->time_slice_remaining--;
        }

        if (current_thread->time_slice_remaining == 0) {
            /* Preempt: move current thread to the back of the ready queue. */
            current_thread->state = THREAD_STATE_RUNNABLE;
            ready_queue_push(current_thread);

            struct thread *next = sched_pick_next();
            if (next != current_thread) {
                struct thread *prev = current_thread;
                current_thread = next;
                spinlock_release(&sched_lock, flags);
                sched_switch(prev, next);
                return;
            }
        }
    }

    spinlock_release(&sched_lock, flags);
}

/* Create a new kernel thread. */
int thread_create(thread_entry_t entry, void *arg, uint8_t priority)
{
    if (entry == 0 || thread_count >= THREAD_MAX) {
        return -1;
    }

    uint32_t flags = spinlock_acquire(&sched_lock);

    /* Allocate thread control block and kernel stack. */
    struct thread *t = (struct thread *)heap_alloc(sizeof(struct thread));
    if (t == 0) {
        spinlock_release(&sched_lock, flags);
        return -1;
    }

    uint8_t *kstack = (uint8_t *)heap_alloc(4096);
    if (kstack == 0) {
        heap_free(t);
        spinlock_release(&sched_lock, flags);
        return -1;
    }

    for (size_t i = 0; i < sizeof(*t); i++) {
        ((uint8_t *)t)[i] = 0;
    }

    t->id = next_thread_id++;
    t->state = THREAD_STATE_RUNNABLE;
    t->priority = priority;
    t->time_slice_remaining = THREAD_TIME_SLICE_TICKS;
    t->kstack = kstack;
    t->kstack_size = 4096;
    t->next = 0;

    thread_init_context(&t->ctx, entry, arg, kstack, 4096);

    ready_queue_push(t);
    thread_count++;

    spinlock_release(&sched_lock, flags);

    serial_write_string("[sched] thread created: id=");
    {
        char buf[24];
        static const char hex[] = "0123456789ABCDEF";
        uint64_t val = t->id;
        for (int i = 0; i < 16; i++) {
            buf[15 - i] = hex[(val >> (i * 4)) & 0xF];
        }
        buf[16] = '\0';
        serial_write_string("0x");
        serial_write_string(buf);
        serial_write_string("\r\n");
    }

    return (int)t->id;
}

/* Voluntary yield from the current thread. */
void thread_yield(void)
{
    if (current_thread == 0) {
        return;
    }

    uint32_t flags = spinlock_acquire(&sched_lock);

    if (current_thread != &idle_thread &&
        current_thread->state == THREAD_STATE_RUNNING) {
        current_thread->state = THREAD_STATE_RUNNABLE;
        current_thread->time_slice_remaining = THREAD_TIME_SLICE_TICKS;
        ready_queue_push(current_thread);

        struct thread *next = sched_pick_next();
        if (next != current_thread) {
            struct thread *prev = current_thread;
            current_thread = next;
            spinlock_release(&sched_lock, flags);
            sched_switch(prev, next);
            return;
        }
    }

    spinlock_release(&sched_lock, flags);
}

/* Mark the current thread as terminated and switch away. */
void thread_exit(void)
{
    if (current_thread == 0 || current_thread == &idle_thread) {
        return;
    }

    uint32_t flags = spinlock_acquire(&sched_lock);

    current_thread->state = THREAD_STATE_TERMINATED;
    thread_count--;

    struct thread *next = sched_pick_next();
    if (next != current_thread) {
        struct thread *prev = current_thread;
        current_thread = next;
        spinlock_release(&sched_lock, flags);
        sched_switch(prev, next);
        return;
    }

    spinlock_release(&sched_lock, flags);
}

/* Initialise the scheduler. The idle thread is always present. */
void sched_init(void)
{
    spinlock_init(&sched_lock);

    current_thread = &idle_thread;
    idle_thread.id = 0u;
    idle_thread.state = THREAD_STATE_RUNNING;
    idle_thread.priority = 0u;
    idle_thread.time_slice_remaining = THREAD_TIME_SLICE_TICKS;
    idle_thread.kstack = idle_stack;
    idle_thread.kstack_size = sizeof(idle_stack);
    idle_thread.next = 0;
    thread_count = 1u;

    serial_write_string("[sched] scheduler initialised.\r\n");
}

/* Start the scheduler: pick the first thread and switch to it.
 * Does not return. */
void sched_start(void)
{
    uint32_t flags = spinlock_acquire(&sched_lock);

    struct thread *next = sched_pick_next();
    if (next == &idle_thread && thread_count == 1u) {
        /* Only the idle thread exists; run it. */
        current_thread = &idle_thread;
        idle_thread.state = THREAD_STATE_RUNNING;
        spinlock_release(&sched_lock, flags);

        serial_write_string("[sched] no threads, running idle.\r\n");
        for (;;) {
            __asm__ volatile("sti; hlt");
        }
    }

    current_thread = next;
    next->state = THREAD_STATE_RUNNING;
    spinlock_release(&sched_lock, flags);

    /* First switch: from idle (current) to next. Use idle_thread.ctx as
     * the save area for the old context. */
    struct thread *prev = &idle_thread;
    __asm__ volatile(
        "call switch_threads"
        : "=a"(prev)
        : "D"(prev), "S"(next)
        : "memory", "cc"
    );

    /* Unreachable. */
    for (;;) {
        __asm__ volatile("hlt");
    }
}

struct thread *sched_current(void)
{
    return current_thread;
}

uint64_t sched_thread_count(void)
{
    return thread_count;
}
