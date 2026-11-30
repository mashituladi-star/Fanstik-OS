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

#include <stdint.h>

static void cpu_fpu_init(void)
{
    uint64_t cr0;
    uint64_t cr4;
    const uint32_t default_mxcsr = 0x1F80u;

    __asm__ volatile("mov %%cr0, %0" : "=r"(cr0));
    cr0 &= ~((1ull << 2) | (1ull << 3)); /* Clear EM and TS. */
    cr0 |= (1ull << 1) | (1ull << 5);   /* Set MP and NE. */
    __asm__ volatile("mov %0, %%cr0" : : "r"(cr0) : "memory");

    __asm__ volatile("mov %%cr4, %0" : "=r"(cr4));
    cr4 |= (1ull << 9) | (1ull << 10); /* OSFXSR and OSXMMEXCPT. */
    __asm__ volatile("mov %0, %%cr4" : : "r"(cr4) : "memory");

    /* Reset x87 and mask/clear SSE exceptions. Kernel C is built with
     * -mno-sse/-mno-mmx and must not use floating point until per-thread
     * FPU/SSE context management is implemented.
     */
    __asm__ volatile("fninit");
    __asm__ volatile("ldmxcsr %0" : : "m"(default_mxcsr));
}

#ifdef FANSTIK_ENABLE_SCHED_SELFTEST
static void scheduler_selftest_timer_worker(void *arg)
{
    uint64_t start_ticks;
    (void)arg;

    serial_write_string("[sched-test] timer worker started.\\r\\n");
    start_ticks = pit_ticks_read();
    {
        uint64_t spin_budget = 100000000ull;
        while ((pit_ticks_read() - start_ticks) <
                   (THREAD_TIME_SLICE_TICKS + 2u) &&
               spin_budget != 0u) {
            __asm__ volatile("pause");
            spin_budget--;
        }
    }

    if ((pit_ticks_read() - start_ticks) <
        (THREAD_TIME_SLICE_TICKS + 2u)) {
        kernel_panic("PIT ticks did not advance during scheduler self-test");
    }

    /* The peer should have run only after timer preemption. Once it exits,
     * yielding with a single runnable thread must remain safe.
     */
    thread_yield();
    serial_write_string("[sched-test] timer-preempted worker resumed.\r\n");
}

static void scheduler_selftest_peer(void *arg)
{
    (void)arg;
    serial_write_string("[sched-test] peer ran after timer preemption.\r\n");
}
#endif

void kernel_main(const struct fanstik_boot_info *boot_info)
{
    cpu_fpu_init();

    serial_init();
    serial_write_string("\r\nFanstik-OS kernel entry reached.\r\n");
    if (!fanstik_boot_info_valid(boot_info)) {
        kernel_panic("Invalid or missing boot information");
    }
    serial_write_string("Boot information validated.\r\n");

    gdt_init();
    serial_write_string("GDT initialized.\r\n");

    tss_init();
    serial_write_string("TSS descriptor loaded.\r\n");

    /* Kernel-side handler table only. Hardware SYSCALL remains disabled. */
    syscall_init();
    idt_init();
    serial_write_string("IDT initialized.\r\n");

    pmm_init(boot_info);
    if (!pmm_is_initialized()) {
        kernel_panic("Physical memory manager initialization failed");
    }
    serial_write_string("PMM initialized.\r\n");

    vmm_init();
    serial_write_string("VMM initialized.\r\n");

    heap_init();
    serial_write_string("Heap initialized.\r\n");

    pic_init();
    {
        uint64_t timer_hz = pit_init(100ull);
        char buffer[24];
        static const char hex[] = "0123456789ABCDEF";
        uint64_t value = timer_hz;

        for (int i = 0; i < 16; i++) {
            buffer[15 - i] = hex[(value >> (i * 4)) & 0xFu];
        }
        buffer[16] = '\0';
        serial_write_string("PIT initialized at 0x");
        serial_write_string(buffer);
        serial_write_string(" Hz\r\n");
    }

    sched_init();
#ifdef FANSTIK_ENABLE_SCHED_SELFTEST
    if (thread_create(scheduler_selftest_timer_worker, 0, 0u) < 0 ||
        thread_create(scheduler_selftest_peer, 0, 0u) < 0) {
        kernel_panic("Scheduler self-test thread creation failed");
    }
    serial_write_string("[sched-test] timer preemption test armed.\r\n");
#endif

    serial_write_string("Early kernel initialization complete.\r\n");
    {
        char buffer[24];
        static const char hex[] = "0123456789ABCDEF";
        uint64_t value = pmm_total_pages();

        for (int i = 0; i < 16; i++) {
            buffer[15 - i] = hex[(value >> (i * 4)) & 0xFu];
        }
        buffer[16] = '\0';
        serial_write_string("Total pages: 0x");
        serial_write_string(buffer);
        serial_write_string("\r\n");

        value = pmm_free_pages();
        for (int i = 0; i < 16; i++) {
            buffer[15 - i] = hex[(value >> (i * 4)) & 0xFu];
        }
        buffer[16] = '\0';
        serial_write_string("Free pages: 0x");
        serial_write_string(buffer);
        serial_write_string("\r\n");
    }

    /* Keep IF clear until sched_start installs a valid thread stack.
     * Newly-created thread contexts set IF in their saved RFLAGS.
     */
    pic_unmask_irq(0u);
    serial_write_string("Starting scheduler (interrupts remain disabled until a thread context is installed)...\r\n");

    sched_start();

    for (;;) {
        __asm__ volatile("hlt");
    }
}
