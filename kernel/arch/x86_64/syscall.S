.section .text
.global syscall_entry
.type syscall_entry, @function

/* Deliberately fail closed. SYSCALL does not switch to a kernel stack;
 * this project has not yet implemented a safe per-thread entry stack,
 * user GDT selectors, TSS descriptor/TR loading, register ABI marshaling,
 * user-pointer validation, or SYSRET validation.
 *
 * Do not point IA32_LSTAR at this stub. It exists as a symbol while the
 * architecture work is incomplete, and traps if accidentally invoked. */
syscall_entry:
    cli
1:
    hlt
    jmp 1b

.size syscall_entry, . - syscall_entry
