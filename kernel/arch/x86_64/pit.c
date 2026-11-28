#include <fanstik/arch/pit.h>
#include <fanstik/arch/spinlock.h>

/* I/O port helpers. */

static inline void outb(uint16_t port, uint8_t value)
{
    __asm__ volatile("outb %0, %1" : : "a"(value), "Nd"(port));
}

static inline void io_wait(void)
{
    __asm__ volatile("jmp 1f\n1: jmp 1f\n1:");
}

/* Incremented by the timer IRQ handler. Access must be serialized with
 * pit_lock when read outside of interrupt context. */
volatile uint64_t pit_ticks = 0;

static struct spinlock pit_lock;

uint64_t pit_init(uint64_t frequency)
{
    spinlock_init(&pit_lock);

    if (frequency == 0 || frequency > PIT_BASE_FREQUENCY) {
        frequency = 100ull; /* default: 100 Hz */
    }

    uint64_t divisor = PIT_BASE_FREQUENCY / frequency;
    if (divisor < 2u) {
        divisor = 2u;
    }
    if (divisor > 0xFFFFu) {
        divisor = 0xFFFFu;
    }

    uint8_t low = (uint8_t)(divisor & 0xFFu);
    uint8_t high = (uint8_t)((divisor >> 8) & 0xFFu);

    outb(PIT_PORT_COMMAND, PIT_CMD_CH0_LOHI_MODE3);
    io_wait();
    outb(PIT_PORT_CHANNEL0, low);
    io_wait();
    outb(PIT_PORT_CHANNEL0, high);
    io_wait();

    uint64_t actual = PIT_BASE_FREQUENCY / divisor;
    return actual;
}

uint64_t pit_ticks_read(void)
{
    uint32_t flags = spinlock_acquire(&pit_lock);
    uint64_t ticks = pit_ticks;
    spinlock_release(&pit_lock, flags);
    return ticks;
}
