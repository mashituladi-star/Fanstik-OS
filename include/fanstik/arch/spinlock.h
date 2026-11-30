#ifndef FANSTIK_ARCH_SPINLOCK_H
#define FANSTIK_ARCH_SPINLOCK_H

#include <stdint.h>

/* Single-CPU x86_64 spinlock.
 *
 * Interrupts are disabled before taking the lock so an interrupt handler on
 * this CPU cannot deadlock against code that it interrupted while holding it.
 * The saved RFLAGS value must be restored by the matching release operation.
 */
struct spinlock {
    volatile uint32_t locked;
};

static inline void spinlock_init(struct spinlock *lock)
{
    lock->locked = 0u;
}

/* Save the actual RFLAGS before CLI. CLI itself does not write a register. */
static inline uint64_t spinlock_acquire(struct spinlock *lock)
{
    uint64_t flags;
    uint32_t expected;

    __asm__ volatile("pushfq\n\tpopq %0\n\tcli"
                     : "=r"(flags)
                     :
                     : "memory");

    expected = 1u;
    do {
        __asm__ volatile("xchgl %0, %1"
                         : "+r"(expected), "+m"(lock->locked)
                         :
                         : "memory");
        if (expected != 0u) {
            __asm__ volatile("pause");
            expected = 1u;
        }
    } while (expected != 0u);

    return flags;
}

/* Release the lock without changing the current interrupt state. */
static inline void spinlock_unlock(struct spinlock *lock)
{
    __asm__ volatile("" : : : "memory");
    lock->locked = 0u;
    __asm__ volatile("" : : : "memory");
}

/* Restore IF only when it was set before the matching acquire. */
static inline void spinlock_restore_interrupts(uint64_t flags)
{
    if ((flags & (1ull << 9)) != 0u) {
        __asm__ volatile("sti" : : : "memory");
    }
}

static inline void spinlock_release(struct spinlock *lock, uint64_t flags)
{
    spinlock_unlock(lock);
    spinlock_restore_interrupts(flags);
}

#endif /* FANSTIK_ARCH_SPINLOCK_H */
