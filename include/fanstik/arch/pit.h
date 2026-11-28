#ifndef FANSTIK_ARCH_PIT_H
#define FANSTIK_ARCH_PIT_H

#include <stdint.h>

/* 8253/8254 Programmable Interval Timer ports. */
#define PIT_PORT_CHANNEL0 0x40u
#define PIT_PORT_COMMAND 0x43u

/* Input clock frequency of the PIT in Hz. */
#define PIT_BASE_FREQUENCY 1193182ull

/* Command byte: channel 0, lo/hi byte access, mode 3 (square wave), binary. */
#define PIT_CMD_CH0_LOHI_MODE3 0x36u

/* Initialize the PIT to generate timer interrupts at approximately
 * `frequency` Hz. Returns the actual programmed frequency. */
uint64_t pit_init(uint64_t frequency);

/* Current tick counter, incremented by the timer IRQ handler. */
extern volatile uint64_t pit_ticks;

/* Read the tick counter in a race-safe way. */
uint64_t pit_ticks_read(void);

#endif /* FANSTIK_ARCH_PIT_H */
