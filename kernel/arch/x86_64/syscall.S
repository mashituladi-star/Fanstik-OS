.section .text
.global syscall_entry
.type syscall_entry, @function

/* syscall_entry
 *
 * Entry point for the SYSCALL instruction. The CPU automatically:
 *   - Saves RIP of the instruction after SYSCALL into RCX
 *   - Saves RFLAGS into R11
 *   - Loads CS and SS from the STAR MSR (kernel segments)
 *   - Clears RFLAGS according to FMASK
 *   - Jumps to the address in LSTAR MSR
 *
 * We need to save all caller-saved registers, call the C handler,
 * restore registers, and execute SYSRET to return to user mode.
 *
 * Syscall ABI (similar to Linux x86_64):
 *   RAX = syscall number
 *   RDI, RSI, RDX, R10, R8, R9 = arguments
 *   Return value in RAX
 */

syscall_entry:
    /* Save caller-saved registers that the C clobber. */
    push %rax           /* Save syscall number (will be restored below) */
    push %rcx           /* Save return RIP */
    push %r11           /* Saved RFLAGS */
    push %rdi
    push %rsi
    push %rdx
    push %r10
    push %r8
    push %r9

    /* Arguments are already in RDI, RSI, RDX, R10, R8, R9.
     * RAX has the syscall number. Call the C handler. */
    call syscall_handler_common

    /* Return value is in RAX. Restore registers. */
    pop %r9
    pop %r8
    pop %r10
    pop %rdx
    pop %rsi
    pop %rdi
    pop %r11            /* Restore RFLAGS */
    pop %rcx            /* Restore return RIP */
    pop %rax            /* Restore RAX (not strictly needed, but tidy) */

    /* SYSRET returns to user mode:
     *   RIP = RCX
     *   RFLAGS = R11
     *   CS = STAR[63:48] | 3 (user code segment)
     *   SS = STAR[63:48] + 8 | 3 (user stack segment)
     */
    sysretq

.size syscall_entry, . - syscall_entry
