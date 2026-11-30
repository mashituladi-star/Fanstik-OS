#ifndef FANSTIK_ARCH_SYSCALL_H
#define FANSTIK_ARCH_SYSCALL_H

#include <stdint.h>

#define MSR_IA32_EFER 0xC0000080u
#define EFER_SCE (1ull << 0)
#define MSR_IA32_LSTAR 0xC0000082u
#define MSR_IA32_STAR 0xC0000083u
#define MSR_IA32_FMASK 0xC0000084u

#define SYSCALL_WRITE 1u
#define SYSCALL_EXIT 2u
#define SYSCALL_GETPID 3u
#define SYSCALL_YIELD 4u
#define SYSCALL_MAX 32u

typedef uint64_t (*syscall_handler_t)(uint64_t arg0, uint64_t arg1,
                                      uint64_t arg2, uint64_t arg3,
                                      uint64_t arg4, uint64_t arg5);

/* Registers the kernel-side handler table; hardware SYSCALL remains disabled. */
void syscall_init(void);
int syscall_register(uint8_t num, syscall_handler_t handler);
uint64_t syscall_handler_common(uint64_t num, uint64_t arg0, uint64_t arg1,
                                uint64_t arg2, uint64_t arg3, uint64_t arg4,
                                uint64_t arg5);

/* Dormant fail-closed entry point. Do not enable EFER.SCE yet. */
extern void syscall_entry(void);

#endif /* FANSTIK_ARCH_SYSCALL_H */
