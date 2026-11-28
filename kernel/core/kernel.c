#include <fanstik/arch/gdt.h>
#include <fanstik/arch/idt.h>
#include <fanstik/arch/pic.h>
#include <fanstik/arch/pit.h>
#include <fanstik/boot_info.h>
#include <fanstik/mm/heap.h>
#include <fanstik/mm/pmm.h>
#include <fanstik/mm/vmm.h>
#include <fanstik/panic.h>
#include <fanstik/serial.h>

void kernel_main(const struct fanstik_boot_info *boot_info)
{
    serial_init();
    serial_write_string("\r\nFanstik-OS kernel entry reached.\r\n");
    if (!fanstik_boot_info_valid(boot_info)) {
        kernel_panic("Invalid or missing boot information");
    }
    serial_write_string("Boot information validated.\r\n");

    gdt_init();
    serial_write_string("GDT initialized.\r\n");

    idt_init();
    serial_write_string("IDT initialized.\r\n");

    pmm_init(boot_info);
    serial_write_string("PMM initialized.\r\n");

    vmm_init();
    serial_write_string("VMM initialized.\r\n");

    heap_init();
    serial_write_string("Heap initialized.\r\n");

    void *heap_probe = heap_alloc(32);
    if (heap_probe == 0) {
        kernel_panic("Kernel heap allocation failed");
    }
    heap_free(heap_probe);
    serial_write_string("Heap allocation smoke test passed.\r\n");

    pic_init();
    serial_write_string("PIC initialized.\r\n");

    uint64_t timer_hz = pit_init(100ull);
    serial_write_string("PIT initialized at ");
    {
        char buf[24];
        static const char hex[] = "0123456789ABCDEF";
        uint64_t val = timer_hz;
        for (int i = 0; i < 16; i++) {
            buf[15 - i] = hex[(val >> (i * 4)) & 0xF];
        }
        buf[16] = '\0';
        serial_write_string("0x");
        serial_write_string(buf);
        serial_write_string(" Hz\r\n");
    }

    /* Enable the timer IRQ (IRQ0 = vector 32). */
    pic_unmask_irq(0);

    serial_write_string("Early kernel initialization complete.\r\n");

    /* Report memory stats. */
    serial_write_string("Total pages: ");
    {
        char buf[24];
        static const char hex[] = "0123456789ABCDEF";
        uint64_t val = pmm_total_pages();
        for (int i = 0; i < 16; i++) {
            buf[15 - i] = hex[(val >> (i * 4)) & 0xF];
        }
        buf[16] = '\0';
        serial_write_string("0x");
        serial_write_string(buf);
        serial_write_string("\r\nFree pages: ");
        val = pmm_free_pages();
        for (int i = 0; i < 16; i++) {
            buf[15 - i] = hex[(val >> (i * 4)) & 0xF];
        }
        buf[16] = '\0';
        serial_write_string("0x");
        serial_write_string(buf);
        serial_write_string("\r\n");
    }

    /* Enable interrupts and wait for timer ticks. */
    __asm__ volatile("sti");
    serial_write_string("Interrupts enabled. Waiting for timer ticks...\r\n");

    uint64_t last_ticks = 0;
    for (;;) {
        __asm__ volatile("hlt");
        uint64_t ticks = pit_ticks_read();
        if (ticks != last_ticks) {
            serial_write_string("Tick: ");
            {
                char buf[24];
                static const char hex[] = "0123456789ABCDEF";
                uint64_t val = ticks;
                for (int i = 0; i < 16; i++) {
                    buf[15 - i] = hex[(val >> (i * 4)) & 0xF];
                }
                buf[16] = '\0';
                serial_write_string("0x");
                serial_write_string(buf);
                serial_write_string("\r\n");
            }
            last_ticks = ticks;
        }
    }
}
