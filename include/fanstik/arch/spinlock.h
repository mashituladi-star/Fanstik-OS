#ifndef FANSTIK_ARCH_SPINLOCK_H
#define FANSTIK_ARCH_SPINLOCK_H

#include <stdint.h>

/* Simple x86_64 spinlock with interrupt state saving.
 *
 * A lock acquired in interrupt context must not deadlock against code
 * running on the same CPU outside interrupt context, so the acquire path
 * disables interrupts and the release path restores the previous state.
 */
struct spinlock {
    volatile uint32_t locked;
};

/* Initialize a spinlock to the unlocked state. */
static inline void spinlock_init(struct spinlock *lock)
{
    lock->locked = 0u;
}

/* Acquire the spinlock. Returns the previous interrupt flags so the caller
 * can pass them to spinlock_release(). */
static inline uint32_t spinlock_acquire(struct spinlock *lock)
{
    uint32_t flags;
    __asm__ volatile("cli" : "=a"(flags) : : "memory");
    uint32_t held = 1u;
    do {
        __asm__ volatile("xchg %0, %1"
                         : "=r"(held), "=m"(lock->locked)
                         : "0"(held)
                         : "memory");
        if (held) {
            __asm__ volatile("pause");
        }
    } while (held);
    return flags;
}

/* Release the spinlock and restore the saved interrupt flags. */
static inline void spinlock_release(struct spinlock *lock, uint32_t flags)
{
    lock->locked = 0u;
    __asm__ volatile("" : : : "memory");
    if (flags & 0x200u) {
        __asm__ volatile("sti");
    }
}

#endif /* FANSTIK_ARCH_SPINLOCK_H */
