#include <fanstik/arch/idt.h>
#include <fanstik/arch/pic.h>
#include <fanstik/arch/pit.h>
#include <fanstik/sched/thread.h>
#include <fanstik/panic.h>
#include <fanstik/serial.h>

static const char *exception_names[32] = {
    [0] = "Divide Error",
    [1] = "Debug",
    [2] = "NMI",
    [3] = "Breakpoint",
    [4] = "Overflow",
    [5] = "Bound Range Exceeded",
    [6] = "Invalid Opcode",
    [7] = "Device Not Available",
    [8] = "Double Fault",
    [9] = "Coprocessor Segment Overrun",
    [10] = "Invalid TSS",
    [11] = "Segment Not Present",
    [12] = "Stack Segment Fault",
    [13] = "General Protection Fault",
    [14] = "Page Fault",
    [15] = "Reserved",
    [16] = "x87 Floating-Point Exception",
    [17] = "Alignment Check",
    [18] = "Machine Check",
    [19] = "SIMD Floating-Point Exception",
    [20] = "Virtualization Exception",
    [21] = "Control Protection Exception",
    [22] = "Reserved",
    [23] = "Reserved",
    [24] = "Reserved",
    [25] = "Reserved",
    [26] = "Reserved",
    [27] = "Reserved",
    [28] = "Hypervisor Injection Exception",
    [29] = "VMM Communication Exception",
    [30] = "Security Exception",
    [31] = "Reserved",
};

static void print_hex64(uint64_t value)
{
    static const char hex[] = "0123456789ABCDEF";
    char buf[19];
    buf[0] = '0';
    buf[1] = 'x';
    for (int i = 0; i < 16; i++) {
        buf[2 + i] = hex[(value >> (60 - i * 4)) & 0xF];
    }
    buf[18] = '\0';
    serial_write_string(buf);
}

/* IRQ handler: acknowledge the PIC and account for timer ticks. */
void irq_handler_common(uint8_t vector)
{
    if (vector < PIC_IRQ_BASE || vector >= PIC_IRQ_BASE + 16u) {
        return;
    }

    uint8_t irq = (uint8_t)(vector - PIC_IRQ_BASE);
    if (irq == 0u) {
        pit_ticks++;
        sched_tick();
    }

    pic_eoi(irq);
}

/* CPU exceptions are fatal until recovery and fault-context handling exist.
 * In particular, #XF is not assumed to be harmless or automatically resumed. */
void exception_handler_common(uint8_t vector, uint64_t error_code)
{
    __asm__ volatile("cli");
    serial_write_string("\r\n[FANSTIK EXCEPTION] ");
    serial_write_string((vector < 32u && exception_names[vector] != 0)
                            ? exception_names[vector]
                            : "Unknown");
    serial_write_string(" (vector ");
    print_hex64((uint64_t)vector);
    serial_write_string(")");
    if (vector == 8u || vector == 10u || vector == 11u || vector == 12u ||
        vector == 13u || vector == 14u || vector == 17u || vector == 20u ||
        vector == 21u || vector == 29u || vector == 30u) {
        serial_write_string(", error code: ");
        print_hex64(error_code);
    }
    serial_write_string("\r\n");

    kernel_panic("unhandled CPU exception");
}
