#ifndef FANSTIK_ARCH_PIC_H
#define FANSTIK_ARCH_PIC_H

#include <stdint.h>

/* Legacy 8259A Programmable Interrupt Controller ports. */
#define PIC1_PORT_COMMAND 0x20u
#define PIC1_PORT_DATA 0x21u
#define PIC2_PORT_COMMAND 0xA0u
#define PIC2_PORT_DATA 0xA1u

/* ICW1: initialization, edge-triggered, ICW4 required. */
#define PIC_ICW1_INIT 0x11u
/* ICW4: 8086/88 mode, normal EOI. */
#define PIC_ICW4_8086 0x01u
/* EOI command sent to a PIC command port. */
#define PIC_EOI 0x20u

/* First interrupt vector for the master PIC (IRQ0-7 -> 32-39). */
#define PIC_IRQ_BASE 32u
/* Slave PIC is cascaded on master IRQ2. */
#define PIC_SLAVE_IRQ 2u

/* Initialize both PICs and remap IRQs to vectors 32..47. */
void pic_init(void);

/* Mask (disable) or unmask (enable) a specific IRQ line 0..15. */
void pic_mask_irq(uint8_t irq);
void pic_unmask_irq(uint8_t irq);

/* Send End Of Interrupt to the PIC(s) that handled the given IRQ. */
void pic_eoi(uint8_t irq);

/* Read the current 16-bit IRQ mask (master in low byte, slave in high). */
uint16_t pic_get_mask(void);

#endif /* FANSTIK_ARCH_PIC_H */
