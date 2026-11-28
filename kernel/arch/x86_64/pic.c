#include <fanstik/arch/pic.h>

/* I/O port helpers. */

static inline uint8_t inb(uint16_t port)
{
    uint8_t value;
    __asm__ volatile("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static inline void outb(uint16_t port, uint8_t value)
{
    __asm__ volatile("outb %0, %1" : : "a"(value), "Nd"(port));
}

static inline void io_wait(void)
{
    /* Small delay so the PIC can register the command. */
    __asm__ volatile("jmp 1f\n1: jmp 1f\n1:");
}

/* Initialize the master and slave 8259A PICs. IRQ0-7 map to vectors 32-39,
 * IRQ8-15 map to vectors 40-47. All IRQs are initially masked. */
void pic_init(void)
{
    uint8_t mask1 = inb(PIC1_PORT_DATA);
    uint8_t mask2 = inb(PIC2_PORT_DATA);

    /* ICW1: start initialization on both PICs. */
    outb(PIC1_PORT_COMMAND, PIC_ICW1_INIT);
    io_wait();
    outb(PIC2_PORT_COMMAND, PIC_ICW1_INIT);
    io_wait();

    /* ICW2: vector offsets. */
    outb(PIC1_PORT_DATA, (uint8_t)PIC_IRQ_BASE);
    io_wait();
    outb(PIC2_PORT_DATA, (uint8_t)(PIC_IRQ_BASE + 8u));
    io_wait();

    /* ICW3: cascade configuration. Master tells slave is on IRQ2,
     * slave tells its cascade identity (2). */
    outb(PIC1_PORT_DATA, (uint8_t)(1u << PIC_SLAVE_IRQ));
    io_wait();
    outb(PIC2_PORT_DATA, PIC_SLAVE_IRQ);
    io_wait();

    /* ICW4: 8086 mode, normal EOI. */
    outb(PIC1_PORT_DATA, PIC_ICW4_8086);
    io_wait();
    outb(PIC2_PORT_DATA, PIC_ICW4_8086);
    io_wait();

    /* Restore saved masks: all IRQs masked by default. */
    outb(PIC1_PORT_DATA, mask1);
    outb(PIC2_PORT_DATA, mask2);
}

/* Mask (disable) a specific IRQ line. */
void pic_mask_irq(uint8_t irq)
{
    uint16_t port;
    uint8_t value;

    if (irq < 8u) {
        port = PIC1_PORT_DATA;
    } else {
        port = PIC2_PORT_DATA;
        irq -= 8u;
    }

    value = inb(port) | (uint8_t)(1u << irq);
    outb(port, value);
}

/* Unmask (enable) a specific IRQ line. */
void pic_unmask_irq(uint8_t irq)
{
    uint16_t port;
    uint8_t value;

    if (irq < 8u) {
        port = PIC1_PORT_DATA;
    } else {
        port = PIC2_PORT_DATA;
        irq -= 8u;
    }

    value = inb(port) & (uint8_t)~(1u << irq);
    outb(port, value);
}

/* Send EOI to the PIC(s). For slave IRQs both PICs need EOI. */
void pic_eoi(uint8_t irq)
{
    if (irq >= 8u) {
        outb(PIC2_PORT_COMMAND, PIC_EOI);
    }
    outb(PIC1_PORT_COMMAND, PIC_EOI);
}

uint16_t pic_get_mask(void)
{
    uint8_t mask1 = inb(PIC1_PORT_DATA);
    uint8_t mask2 = inb(PIC2_PORT_DATA);
    return (uint16_t)((uint16_t)mask2 << 8u) | (uint16_t)mask1;
}
