#include <fanstik/arch/idt.h>
#include <fanstik/arch/pic.h>
#include <fanstik/arch/pit.h>
#include <fanstik/sched/thread.h>
#include <fanstik/panic.h>
#include <fanstik/serial.h>

static const char *exception_names[32] = {\n    "Divide Error",\n    "Debug",\n    "NMI",\n    "Breakpoint",\n    "Overflow",\n    "Bound Range Exceeded",\n    "Invalid Opcode",\n    "Device Not Available",\n    "Double Fault",\n    "Coprocessor Segment Overrun",\n    "Invalid TSS",\n    "Segment Not Present",\n    "Stack Segment Fault",\n    "General Protection Fault",\n    "Page Fault",\n    "Reserved",\n    "x87 Floating-Point Exception",\n    "Alignment Check",\n    "Machine Check",\n    "SIMD Floating-Point Exception",\n    "Virtualization Exception",\n    "Control Protection Exception",\n    "Reserved",\n    "Reserved",\n    "Reserved",\n    "Reserved",\n    "Reserved",\n    "Reserved",\n    "Reserved",\n    "VMM Communication Exception",\n    "Security Exception",\n    "Reserved"\n};

static void print_hex64(uint64_t value)
{
    static const char hex[] = "0123456789ABCDEF";
    char buffer[19];
    buffer[0] = '0';
    buffer[1] = 'x';
    for (int i = 0; i < 16; i++) {
        buffer[2 + i] = hex[(value >> (60 - i * 4)) & 0xFu];
    }
    buffer[18] = '\0';
    serial_write_string(buffer);
}

/* The interrupt gate has already cleared IF. Acknowledge the PIC before
 * scheduling so the next timer IRQ is not held in-service while a thread is
 * switched out from inside this handler.
 */
void irq_handler_common(uint8_t vector)
{
    uint8_t irq;

    if (vector < PIC_IRQ_BASE || vector >= (PIC_IRQ_BASE + 16u)) {
        return;
    }

    irq = (uint8_t)(vector - PIC_IRQ_BASE);
    pic_eoi(irq);

    if (irq == 0u) {
        pit_ticks++;
        sched_tick();
    }
}

void exception_handler_common(uint8_t vector, uint64_t error_code)
{
    __asm__ volatile("cli");
    serial_write_string("\r\n[FANSTIK EXCEPTION] ");
    serial_write_string(vector < 32u ? exception_names[vector] : "Unknown");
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
