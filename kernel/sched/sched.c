#include <fanstik/arch/spinlock.h>
#include <fanstik/mm/heap.h>
#include <fanstik/sched/thread.h>
#include <fanstik/serial.h>

#include <limits.h>
#include <stddef.h>
#include <stdint.h>

_Static_assert(offsetof(struct thread_context, r15) == 0u, "switch context r15 offset");
_Static_assert(offsetof(struct thread_context, r14) == 8u, "switch context r14 offset");
_Static_assert(offsetof(struct thread_context, r13) == 16u, "switch context r13 offset");
_Static_assert(offsetof(struct thread_context, r12) == 24u, "switch context r12 offset");
_Static_assert(offsetof(struct thread_context, rbp) == 32u, "switch context rbp offset");
_Static_assert(offsetof(struct thread_context, rbx) == 40u, "switch context rbx offset");
_Static_assert(offsetof(struct thread_context, rflags) == 48u, "switch context rflags offset");
_Static_assert(offsetof(struct thread_context, rip) == 56u, "switch context rip offset");
_Static_assert(offsetof(struct thread_context, rsp) == 64u, "switch context rsp offset");
_Static_assert(sizeof(struct thread_context) == 72u, "switch context size");

static struct thread *current_thread;
static struct thread *ready_queue_head;
static struct thread *ready_queue_tail;
static struct thread *terminated_queue_head;
static struct thread *terminated_queue_tail;
static uint64_t next_thread_id = 1u;
static uint64_t thread_count;
static struct spinlock sched_lock;

static struct thread idle_thread;
static uint8_t idle_stack[4096] __attribute__((aligned(16)));

static void ready_queue_push(struct thread *thread)
{
    thread->next = 0;
    if (ready_queue_tail == 0) {
        ready_queue_head = thread;
        ready_queue_tail = thread;
    } else {
        ready_queue_tail->next = thread;
        ready_queue_tail = thread;
    }
}

static struct thread *ready_queue_pop(void)
{
    struct thread *thread = ready_queue_head;
    if (thread != 0) {
        ready_queue_head = thread->next;
        if (ready_queue_head == 0) {
            ready_queue_tail = 0;
        }
        thread->next = 0;
    }
    return thread;
}

static void terminated_queue_push(struct thread *thread)
{
    thread->next = 0;
    if (terminated_queue_tail == 0) {
        terminated_queue_head = thread;
        terminated_queue_tail = thread;
    } else {
        terminated_queue_tail->next = thread;
        terminated_queue_tail = thread;
    }
}

/* Reap only threads that have already switched away from their own stacks. */
static void reap_terminated_locked(void)
{
    while (terminated_queue_head != 0) {
        struct thread *thread = terminated_queue_head;
        uint8_t *stack = thread->kstack;

        terminated_queue_head = thread->next;
        if (terminated_queue_head == 0) {
            terminated_queue_tail = 0;
        }
        thread->next = 0;

        heap_free(stack);
        heap_free(thread);
    }
}

static void thread_init_context(struct thread_context *ctx,
                                thread_entry_t entry, void *arg,
                                uint8_t *stack, uint64_t stack_size)
{
    uint64_t stack_top =
        ((uint64_t)(uintptr_t)(stack + stack_size)) & ~0xFull;

    for (size_t i = 0; i < sizeof(*ctx) / sizeof(uint64_t); i++) {
        ((uint64_t *)ctx)[i] = 0u;
    }

    ctx->r15 = (uint64_t)(uintptr_t)entry;
    ctx->r14 = (uint64_t)(uintptr_t)arg;
    ctx->rflags = 0x202ull; /* Reserved bit 1 and IF; DF remains clear. */
    ctx->rip = (uint64_t)(uintptr_t)thread_trampoline;
    ctx->rsp = stack_top - sizeof(uint64_t);
}

/* Caller holds sched_lock and interrupts are disabled. The lock is released
 * without restoring IF; switch_threads restores the target context's flags.
 * When this thread is later resumed, restore this call's original IF state.
 */
static void sched_switch_locked(struct thread *previous,
                                struct thread *next,
                                uint64_t saved_flags)
{
    current_thread = next;
    next->state = THREAD_STATE_RUNNING;
    next->time_slice_remaining = THREAD_TIME_SLICE_TICKS;

    spinlock_unlock(&sched_lock);
    switch_threads(&previous->ctx, &next->ctx);
    spinlock_restore_interrupts(saved_flags);
}

int thread_create(thread_entry_t entry, void *arg, uint8_t priority)
{
    struct thread *thread;
    uint8_t *stack;
    uint64_t id;
    uint64_t flags;

    if (entry == 0) {
        return -1;
    }

    flags = spinlock_acquire(&sched_lock);
    reap_terminated_locked();

    if (current_thread == 0 || thread_count >= THREAD_MAX ||
        next_thread_id > (uint64_t)INT_MAX) {
        spinlock_release(&sched_lock, flags);
        return -1;
    }

    thread = (struct thread *)heap_alloc(sizeof(*thread));
    if (thread == 0) {
        spinlock_release(&sched_lock, flags);
        return -1;
    }

    stack = (uint8_t *)heap_alloc(4096u);
    if (stack == 0) {
        heap_free(thread);
        spinlock_release(&sched_lock, flags);
        return -1;
    }

    for (size_t i = 0; i < sizeof(*thread); i++) {
        ((uint8_t *)thread)[i] = 0u;
    }

    id = next_thread_id++;
    thread->id = id;
    thread->state = THREAD_STATE_RUNNABLE;
    thread->priority = priority;
    thread->time_slice_remaining = THREAD_TIME_SLICE_TICKS;
    thread->kstack = stack;
    thread->kstack_size = 4096u;
    thread_init_context(&thread->ctx, entry, arg, stack, thread->kstack_size);
    ready_queue_push(thread);
    thread_count++;

    spinlock_release(&sched_lock, flags);

    /* Do not dereference the TCB after releasing the lock: a timer tick may
     * run and terminate the new thread before this diagnostic is printed. */
    serial_write_string("[sched] thread created: id=");
    {
        char buffer[24];
        static const char hex[] = "0123456789ABCDEF";
        uint64_t value = id;
        for (int i = 0; i < 16; i++) {
            buffer[15 - i] = hex[(value >> (i * 4)) & 0xFu];
        }
        buffer[16] = '\0';
        serial_write_string("0x");
        serial_write_string(buffer);
        serial_write_string("\r\n");
    }

    return (int)id;
}

void thread_yield(void)
{
    uint64_t flags = spinlock_acquire(&sched_lock);
    struct thread *previous;
    struct thread *next;

    reap_terminated_locked();

    if (current_thread == 0) {
        spinlock_release(&sched_lock, flags);
        return;
    }

    if (current_thread == &idle_thread) {
        next = ready_queue_pop();
        if (next == 0) {
            spinlock_release(&sched_lock, flags);
            return;
        }
        previous = current_thread;
        sched_switch_locked(previous, next, flags);
        return;
    }

    if (current_thread->state != THREAD_STATE_RUNNING ||
        ready_queue_head == 0) {
        if (current_thread->state == THREAD_STATE_RUNNING) {
            current_thread->time_slice_remaining = THREAD_TIME_SLICE_TICKS;
        }
        spinlock_release(&sched_lock, flags);
        return;
    }

    previous = current_thread;
    previous->state = THREAD_STATE_RUNNABLE;
    ready_queue_push(previous);
    next = ready_queue_pop();

    if (next == previous) {
        previous->state = THREAD_STATE_RUNNING;
        previous->time_slice_remaining = THREAD_TIME_SLICE_TICKS;
        spinlock_release(&sched_lock, flags);
        return;
    }

    sched_switch_locked(previous, next, flags);
}

void thread_exit(void)
{
    uint64_t flags;
    struct thread *previous;
    struct thread *next;

    if (current_thread == 0 || current_thread == &idle_thread) {
        return;
    }

    flags = spinlock_acquire(&sched_lock);
    reap_terminated_locked();

    previous = current_thread;
    previous->state = THREAD_STATE_TERMINATED;
    terminated_queue_push(previous);
    if (thread_count > 1u) {
        thread_count--;
    }

    next = ready_queue_pop();
    if (next == 0) {
        next = &idle_thread;
    }

    sched_switch_locked(previous, next, flags);
    /* A terminated thread is never enqueued again. */
}

void sched_tick(void)
{
    uint64_t flags = spinlock_acquire(&sched_lock);
    struct thread *previous;
    struct thread *next;

    reap_terminated_locked();

    if (current_thread == 0) {
        spinlock_release(&sched_lock, flags);
        return;
    }

    if (current_thread == &idle_thread) {
        next = ready_queue_pop();
        if (next == 0) {
            spinlock_release(&sched_lock, flags);
            return;
        }
        previous = current_thread;
        sched_switch_locked(previous, next, flags);
        return;
    }

    if (current_thread->state != THREAD_STATE_RUNNING) {
        spinlock_release(&sched_lock, flags);
        return;
    }

    if (current_thread->time_slice_remaining > 0u) {
        current_thread->time_slice_remaining--;
    }

    if (current_thread->time_slice_remaining != 0u) {
        spinlock_release(&sched_lock, flags);
        return;
    }

    /* Do not enqueue and select the only runnable thread: that would leave it
     * marked RUNNABLE with a zero-length time slice forever. */
    if (ready_queue_head == 0) {
        current_thread->time_slice_remaining = THREAD_TIME_SLICE_TICKS;
        spinlock_release(&sched_lock, flags);
        return;
    }

    previous = current_thread;
    previous->state = THREAD_STATE_RUNNABLE;
    ready_queue_push(previous);
    next = ready_queue_pop();
    sched_switch_locked(previous, next, flags);
}

void sched_init(void)
{
    spinlock_init(&sched_lock);
    current_thread = &idle_thread;
    ready_queue_head = 0;
    ready_queue_tail = 0;
    terminated_queue_head = 0;
    terminated_queue_tail = 0;
    next_thread_id = 1u;
    thread_count = 1u;

    for (size_t i = 0; i < sizeof(idle_thread); i++) {
        ((uint8_t *)&idle_thread)[i] = 0u;
    }
    idle_thread.id = 0u;
    idle_thread.state = THREAD_STATE_RUNNING;
    idle_thread.priority = 0u;
    idle_thread.time_slice_remaining = THREAD_TIME_SLICE_TICKS;
    idle_thread.kstack = idle_stack;
    idle_thread.kstack_size = sizeof(idle_stack);

    serial_write_string("[sched] scheduler initialised.\r\n");
}

void sched_start(void)
{
    uint64_t flags = spinlock_acquire(&sched_lock);
    struct thread *next;

    reap_terminated_locked();
    next = ready_queue_pop();
    if (next == 0) {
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
    next->time_slice_remaining = THREAD_TIME_SLICE_TICKS;

    /* Keep interrupts disabled until switch_threads has installed the new
     * stack. The idle context is saved here and resumed when all workers exit.
     */
    spinlock_unlock(&sched_lock);
    switch_threads(&idle_thread.ctx, &next->ctx);
    spinlock_restore_interrupts(flags);

    for (;;) {
        __asm__ volatile("sti; hlt");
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
