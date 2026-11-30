#include <fanstik/arch/syscall.h>
#include <fanstik/sched/thread.h>
#include <fanstik/serial.h>

#include <stdint.h>

static syscall_handler_t syscall_handlers[SYSCALL_MAX];
static uint64_t current_tid = 0u;

static uint64_t syscall_write(uint64_t arg0, uint64_t arg1, uint64_t arg2,
                              uint64_t arg3, uint64_t arg4, uint64_t arg5)
{
    (void)arg3;
    (void)arg4;
    (void)arg5;
    /* This kernel-only prototype accepts fd 1 and a kernel-valid buffer.
     * User-pointer validation must be added before enabling Ring 3. */
    const char *buf = (const char *)(uintptr_t)arg1;
    if (arg0 != 1u || buf == 0) {
        return 0;
    }
    for (uint64_t i = 0; i < arg2; i++) {
        serial_write_char(buf[i]);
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
    struct thread *current = sched_current();
    if (current != 0 && current->state != THREAD_STATE_TERMINATED) {
        current->state = THREAD_STATE_TERMINATED;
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
    struct thread *current = sched_current();
    return current != 0 ? current->id : current_tid;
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
    current_tid = 0u;
    /* SYSCALL MSRs remain disabled. The current GDT has no user descriptors,
     * the TSS descriptor/TR are not installed, and a per-thread kernel-stack
     * entry path is not yet available. Enabling Ring 3 now would be unsafe. */
    serial_write_string("[syscall] handlers registered; entry disabled pending Ring 3 support.\r\n");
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

void syscall_set_current_tid(uint64_t tid)
{
    current_tid = tid;
    struct thread *current = sched_current();
    if (current != 0) {
        current->id = tid;
    }
}

uint64_t syscall_get_current_tid(void)
{
    struct thread *current = sched_current();
    return current != 0 ? current->id : current_tid;
}
