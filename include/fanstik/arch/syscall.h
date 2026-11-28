#ifndef FANSTIK_ARCH_SYSCALL_H
#define FANSTIK_ARCH_SYSCALL_H

#include <stddef.h>
#include <stdint.h>

/* IA32_EFER MSR */
#define MSR_IA32_EFER 0xC0000080
#define EFER_SCE (1ull << 0)  /* SYSCALL/SYSRET enable */

/* MSRs for SYSCALL/SYSRET */
#define MSR_IA32_LSTAR 0xC0000082   /* Entry point for SYSCALL */
#define MSR_IA32_STAR 0xC0000083    /* Segment selectors */
#define MSR_IA32_FMASK 0xC0000084   /* Flags mask */

/* System call numbers (Fanstik-OS ABI). */
#define SYSCALL_WRITE 1
#define SYSCALL_EXIT 2
#define SYSCALL_GETPID 3
#define SYSCALL_YIELD 4

/* Maximum number of syscalls supported. */
#define SYSCALL_MAX 32

/* Function prototype for a syscall handler.
 * Returns the value placed in RAX to the caller. */
typedef uint64_t (*syscall_handler_t)(uint64_t arg0, uint64_t arg1,
                                      uint64_t arg2, uint64_t arg3,
                                      uint64_t arg4, uint64_t arg5);

/* Initialise SYSCALL/SYSRET MSRs and register the syscall handler. */
void syscall_init(void);

/* Register a handler for a specific syscall number. */
int syscall_register(uint8_t num, syscall_handler_t handler);

/* Common entry point called by the SYSCALL assembly stub. RAX = syscall
 * number, RDI-R9 = arguments. Returns value in RAX. */
uint64_t syscall_handler_common(uint64_t num, uint64_t arg0, uint64_t arg1,
                                uint64_t arg2, uint64_t arg3, uint64_t arg4,
                                uint64_t arg5);

/* Assembly entry point for the SYSCALL instruction. */
extern void syscall_entry(void);

#endif /* FANSTIK_ARCH_SYSCALL_H */
