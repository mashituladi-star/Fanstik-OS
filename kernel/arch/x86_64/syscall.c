#include <fanstik/arch/syscall.h>
#include <fanstik/sched/thread.h>
#include <fanstik/serial.h>

#include <stdint.h>

static syscall_handler_t syscall_handlers[SYSCALL_MAX];

static uint64_t syscall_write(uint64_t arg0, uint64_t arg1, uint64_t arg2,
                              uint64_t arg3, uint64_t arg4, uint64_t arg5)
{
    const char *buffer = (const char *)(uintptr_t)arg1;
    (void)arg3;
    (void)arg4;
    (void)arg5;

    if (arg0 != 1u || (buffer == 0 && arg2 != 0u)) {
        return (uint64_t)-1;
    }
    for (uint64_t i = 0; i < arg2; i++) {
        serial_write_char(buffer[i]);
    }
    return arg2;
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

    /* A terminated thread must leave the scheduler; yielding a thread after
     * marking it TERMINATED would leave it unscheduled but still executing.
     */
    thread_exit();
    return 0u;
}

static uint64_t syscall_getpid(uint64_t arg0, uint64_t arg1, uint64_t arg2,
                               uint64_t arg3, uint64_t arg4, uint64_t arg5)
{
    struct thread *current = sched_current();
    (void)arg0;
    (void)arg1;
    (void)arg2;
    (void)arg3;
    (void)arg4;
    (void)arg5;
    return current != 0 ? current->id : 0u;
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
    return 0u;
}

static void register_default_syscalls(void)
{
    (void)syscall_register(SYSCALL_WRITE, syscall_write);
    (void)syscall_register(SYSCALL_EXIT, syscall_exit);
    (void)syscall_register(SYSCALL_GETPID, syscall_getpid);
    (void)syscall_register(SYSCALL_YIELD, syscall_yield);
}

void syscall_init(void)
{
    register_default_syscalls();
    /* Deliberately do not set EFER.SCE yet. The assembly entry currently
     * fails closed until per-CPU kernel-stack switching, SWAPGS, user-pointer
     * validation and a complete ring-3 return path are implemented.
     */
    serial_write_string("[syscall] handler table prepared; hardware entry disabled.\r\n");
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
        return (uint64_t)-1;
    }

    return syscall_handlers[num](arg0, arg1, arg2, arg3, arg4, arg5);
}
