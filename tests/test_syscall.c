#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#include <fanstik/arch/syscall.h>

/* Function pointer types for verifying the API exists. */
typedef int (*syscall_register_t)(uint8_t num, syscall_handler_t handler);
typedef uint64_t (*syscall_handler_common_t)(uint64_t num, uint64_t arg0,
                                             uint64_t arg1, uint64_t arg2,
                                             uint64_t arg3, uint64_t arg4,
                                             uint64_t arg5);

int main(void)
{
    /* Verify syscall number constants. */
    assert(SYSCALL_WRITE == 1u);
    assert(SYSCALL_EXIT == 2u);
    assert(SYSCALL_GETPID == 3u);
    assert(SYSCALL_YIELD == 4u);
    assert(SYSCALL_MAX == 32u);

    /* Verify MSR constants. */
    assert(MSR_IA32_EFER == 0xC0000080u);
    assert(EFER_SCE == (1ull << 0));
    assert(MSR_IA32_LSTAR == 0xC0000082u);
    assert(MSR_IA32_STAR == 0xC0000083u);
    assert(MSR_IA32_FMASK == 0xC0000084u);

    /* Take addresses of API functions to verify they are declared. */
    syscall_register_t reg = syscall_register;
    syscall_handler_common_t common = syscall_handler_common;
    (void)reg;
    (void)common;

    puts("syscall tests: all checks passed");
    return 0;
}
