#include <fanstik/arch/gdt.h>
#include <fanstik/arch/syscall.h>
#include <fanstik/arch/tss.h>
#include <fanstik/sched/thread.h>
#include <fanstik/serial.h>

#include <stddef.h>
#include <stdint.h>

/* Registered syscall handlers. */
static syscall_handler_t syscall_handlers[SYSCALL_MAX];

/* Current thread ID (for SYSCALL_GETPID). */
static uint64_t current_tid = 0u;

static uint64_t syscall_write(uint64_t arg0, uint64_t arg1, uint64_t arg2,
                              uint64_t arg3, uint64_t arg4, uint64_t arg5)
{
    (void)arg3;
    (void)arg4;
    (void)arg5;
    /* arg0 = file descriptor (1 = serial console)
     * arg1 = pointer to buffer
     * arg2 = length */
    const char *buf = (const char *)(uintptr_t)arg1;
    uint64_t len = arg2;
    if (arg0 == 1u && buf != 0) {
        for (uint64_t i = 0; i < len; i++) {
            serial_write_char(buf[i]);
        }
        return len;
    }
    return 0;
}

static uint64_t syscall_exit(uint64_t arg0, uint64_t arg1, uint64_t arg2,
                             uint64_t arg3, uint64_t arg4, uint64_t arg5)
{
    (void)arg0;
    (void)arg1;
    (void)arg2;
    (void)arg3;
    (void)arg4;
    (void)arg5;
    /* Terminate the current thread. */
    if (sched_current() != 0) {
        sched_current()->state = THREAD_STATE_TERMINATED;
        thread_yield();
    }
    return 0;
}

static uint64_t syscall_getpid(uint64_t arg0, uint64_t arg1, uint64_t arg2,
                               uint64_t arg3, uint64_t arg4, uint64_t arg5)
{
    (void)arg0;
    (void)arg1;
    (void)arg2;
    (void)arg3;
    (void)arg4;
    (void)arg5;
    if (sched_current() != 0) {
        return sched_current()->id;
    }
    return 0u;
}

static uint64_t syscall_yield(uint64_t arg0, uint64_t arg1, uint64_t arg2,
                              uint64_t arg3, uint64_t arg4, uint64_t arg5)
{
    (void)arg0;
    (void)arg1;
    (void)arg2;
    (void)arg3;
    (void)arg4;
    (void)arg5;
    thread_yield();
    return 0;
}

/* Default handlers for the first few syscalls. */
static void register_default_syscalls(void)
{
    syscall_register(SYSCALL_WRITE, syscall_write);
    syscall_register(SYSCALL_EXIT, syscall_exit);
    syscall_register(SYSCALL_GETPID, syscall_getpid);
    syscall_register(SYSCALL_YIELD, syscall_yield);
}

/* MSR read/write helpers. */

/* MSR read/write helpers temporarily disabled. */
#if 0
static inline uint64_t rdmsr(uint32_t msr)
{
    uint32_t lo, hi;
    __asm__ volatile("rdmsr" : "=a"(lo), "=d"(hi) : "c"(msr));
    return ((uint64_t)hi << 32) | lo;
}

static inline void wrmsr(uint32_t msr, uint64_t value)
{
    __asm__ volatile("wrmsr" : : "c"(msr),
                     "a"((uint32_t)(value & 0xFFFFFFFFull)),
                     "d"((uint32_t)((value >> 32) & 0xFFFFFFFFull)));
}
#endif

void syscall_init(void)
{
    register_default_syscalls();

    /* SYSCALL MSR setup temporarily disabled to debug triple fault. */
    // uint64_t star = 0;
    // star |= (uint64_t)(GDT_SEL_KERNEL_CODE & 0xFFFFu) << 32;
    // star |= (uint64_t)((GDT_SEL_USER_CODE | 3u) & 0xFFFFu) << 48;
    // star |= (uint64_t)(GDT_SEL_KERNEL_DATA & 0xFFFFu) << 16;
    // star |= (uint64_t)((GDT_SEL_USER_DATA | 3u) & 0xFFFFu) << 48;
    // wrmsr(MSR_IA32_STAR, star);
    //
    // wrmsr(MSR_IA32_LSTAR, (uint64_t)(uintptr_t)syscall_entry);
    // wrmsr(MSR_IA32_FMASK, 0x200u);
    //
    // uint64_t efer = read_efer();
    // efer |= EFER_SCE;
    // write_efer(efer);
    //
    // current_tid = 1u;
    serial_write_string("[syscall] syscall interface initialised.\r\n");
}

int syscall_register(uint8_t num, syscall_handler_t handler)
{
    if (num >= SYSCALL_MAX || handler == 0) {
        return -1;
    }
    syscall_handlers[num] = handler;
    return 0;
}

uint64_t syscall_handler_common(uint64_t num, uint64_t arg0, uint64_t arg1,
                                uint64_t arg2, uint64_t arg3, uint64_t arg4,
                                uint64_t arg5)
{
    if (num >= SYSCALL_MAX || syscall_handlers[num] == 0) {
        serial_write_string("[syscall] unknown syscall: ");
        {
            char buf[24];
            static const char hex[] = "0123456789ABCDEF";
            uint64_t val = num;
            for (int i = 0; i < 16; i++) {
                buf[15 - i] = hex[(val >> (i * 4)) & 0xF];
            }
            buf[16] = '\0';
            serial_write_string("0x");
            serial_write_string(buf);
            serial_write_string("\r\n");
        }
        return 0xFFFFFFFFFFFFFFFFull; /* -1 */
    }

    return syscall_handlers[num](arg0, arg1, arg2, arg3, arg4, arg5);
}

void syscall_set_current_tid(uint64_t tid)
{
    current_tid = tid;
    if (sched_current() != 0) {
        sched_current()->id = tid;
    }
}

uint64_t syscall_get_current_tid(void)
{
    return current_tid;
}
