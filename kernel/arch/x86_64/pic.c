#include <fanstik/arch/pic.h>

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
    __asm__ volatile("jmp 1f\n1: jmp 1f\n1:");
}

void pic_init(void)
{
    outb(PIC1_PORT_COMMAND, PIC_ICW1_INIT);
    io_wait();
    outb(PIC2_PORT_COMMAND, PIC_ICW1_INIT);
    io_wait();

    outb(PIC1_PORT_DATA, (uint8_t)PIC_IRQ_BASE);
    io_wait();
    outb(PIC2_PORT_DATA, (uint8_t)(PIC_IRQ_BASE + 8u));
    io_wait();

    outb(PIC1_PORT_DATA, (uint8_t)(1u << PIC_SLAVE_IRQ));
    io_wait();
    outb(PIC2_PORT_DATA, PIC_SLAVE_IRQ);
    io_wait();

    outb(PIC1_PORT_DATA, PIC_ICW4_8086);
    io_wait();
    outb(PIC2_PORT_DATA, PIC_ICW4_8086);
    io_wait();

    /* Start from a known-safe state instead of inheriting firmware masks. */
    outb(PIC1_PORT_DATA, 0xFFu);
    outb(PIC2_PORT_DATA, 0xFFu);
}

void pic_mask_irq(uint8_t irq)
{
    uint16_t port;
    uint8_t line;

    if (irq >= 16u) {
        return;
    }

    if (irq < 8u) {
        port = PIC1_PORT_DATA;
        line = irq;
    } else {
        port = PIC2_PORT_DATA;
        line = (uint8_t)(irq - 8u);
    }

    outb(port, (uint8_t)(inb(port) | (uint8_t)(1u << line)));

    /* The cascade line is needed while any slave IRQ is enabled. */
    if (irq >= 8u && inb(PIC2_PORT_DATA) == 0xFFu) {
        outb(PIC1_PORT_DATA,
             (uint8_t)(inb(PIC1_PORT_DATA) | (uint8_t)(1u << PIC_SLAVE_IRQ)));
    }
}

void pic_unmask_irq(uint8_t irq)
{
    uint16_t port;
    uint8_t line;

    if (irq >= 16u) {
        return;
    }

    if (irq < 8u) {
        port = PIC1_PORT_DATA;
        line = irq;
    } else {
        port = PIC2_PORT_DATA;
        line = (uint8_t)(irq - 8u);
        outb(PIC1_PORT_DATA,
             (uint8_t)(inb(PIC1_PORT_DATA) & (uint8_t)~(1u << PIC_SLAVE_IRQ)));
    }

    outb(port, (uint8_t)(inb(port) & (uint8_t)~(1u << line)));
}

void pic_eoi(uint8_t irq)
{
    if (irq >= 8u && irq < 16u) {
        outb(PIC2_PORT_COMMAND, PIC_EOI);
    }
    if (irq < 16u) {
        outb(PIC1_PORT_COMMAND, PIC_EOI);
    }
}

uint16_t pic_get_mask(void)
{
    uint8_t master = inb(PIC1_PORT_DATA);
    uint8_t slave = inb(PIC2_PORT_DATA);
    return (uint16_t)(((uint16_t)slave << 8u) | (uint16_t)master);
}
