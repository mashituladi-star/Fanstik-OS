#include <fanstik/arch/gdt.h>
#include <fanstik/arch/idt.h>
#include <fanstik/arch/pic.h>
#include <fanstik/arch/pit.h>
#include <fanstik/arch/syscall.h>
#include <fanstik/arch/tss.h>
#include <fanstik/boot_info.h>
#include <fanstik/mm/heap.h>
#include <fanstik/mm/pmm.h>
#include <fanstik/mm/vmm.h>
#include <fanstik/panic.h>
#include <fanstik/sched/thread.h>
#include <fanstik/serial.h>

void kernel_main(const struct fanstik_boot_info *boot_info)
{
    /* --- FPU initialisation to avoid spurious #XF exceptions ---
     * CR0:  clear EM (bit 2) so FPU instructions are not trapped,
     *       clear TS (bit 3) via clts.
     * CR4:  clear OSFXSR (bit 9) and OSXMMEXCPT (bit 10) to disable
     *       SSE at hardware level. Kernel is compiled with -mno-sse,
     *       so no SSE instructions are ever executed.
     *       ldmxcsr is skipped because it is itself an SSE instruction
     *       and would #UD with OSFXSR=0. */
    __asm__ volatile("clts");                 /* clear CR0.TS */
    __asm__ volatile("mov %%cr0, %%rax; andq $0xFFFFFFFFFFFFFFFB, %%rax; mov %%rax, %%cr0" ::: "rax");
    __asm__ volatile("mov %%cr4, %%rax; andq $0xFFFFFFFFFFFFF9FF, %%rax; mov %%rax, %%cr4" ::: "rax");

    serial_init();
    serial_write_string("\r\nFanstik-OS kernel entry reached.\r\n");
    if (!fanstik_boot_info_valid(boot_info)) {
        kernel_panic("Invalid or missing boot information");
    }
    serial_write_string("Boot information validated.\r\n");

    gdt_init();
    serial_write_string("GDT initialized.\r\n");

    tss_init();
    serial_write_string("TSS initialized.\r\n");

    syscall_init();
    serial_write_string("Syscall initialized.\r\n");

    idt_init();
    serial_write_string("IDT initialized.\r\n");

    pmm_init(boot_info);
    serial_write_string("PMM initialized.\r\n");

    vmm_init();
    serial_write_string("VMM initialized.\r\n");

    heap_init();
    serial_write_string("Heap initialized.\r\n");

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

    sched_init();
    serial_write_string("Scheduler initialised.\r\n");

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

    /* Enable interrupts and start the scheduler (does not return). */
    __asm__ volatile("sti");
    serial_write_string("Interrupts enabled. Starting scheduler...\r\n");

    sched_start();

    /* Unreachable. */
    for (;;) {
        __asm__ volatile("hlt");
    }
}
