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

static void print_hex64(uint64_t value)
{
    static const char hex[] = "0123456789ABCDEF";
    char buf[17];
    for (int i = 0; i < 16; i++) {
        buf[15 - i] = hex[(value >> (i * 4)) & 0xFu];
    }
    buf[16] = '\0';
    serial_write_string(buf);
}

void kernel_main(const struct fanstik_boot_info *boot_info)
{
    /* Keep the early kernel free of compiler-generated SIMD instructions.
     * Clear CR0.EM and CR0.TS, and disable OS support for SSE exceptions.
     * Full FPU/SSE state management must be implemented before userspace. */
    __asm__ volatile("clts");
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
    serial_write_string("TSS structure initialized (descriptor/TR loading pending).\r\n");

    syscall_init();
    serial_write_string("Syscall handlers registered; hardware entry remains disabled.\r\n");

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
    print_hex64(timer_hz);
    serial_write_string(" Hz (hex).\r\n");

    sched_init();
    serial_write_string("Scheduler initialized.\r\n");

    /* Enable the timer IRQ (IRQ0 = vector 32). */
    pic_unmask_irq(0);

    serial_write_string("Early kernel initialization complete.\r\n");
    serial_write_string("Total pages: ");
    print_hex64(pmm_total_pages());
    serial_write_string("\r\nFree pages: ");
    print_hex64(pmm_free_pages());
    serial_write_string("\r\n");

    /* Enable interrupts and start the scheduler (does not return). */
    __asm__ volatile("sti");
    serial_write_string("Interrupts enabled. Starting scheduler...\r\n");

    sched_start();

    for (;;) {
        __asm__ volatile("hlt");
    }
}
