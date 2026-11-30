.section .text
.global syscall_entry
.type syscall_entry, @function

/* Intentionally fail closed.
 *
 * EFER.SCE is not enabled by syscall_init(). SYSCALL does not switch RSP,
 * and this kernel does not yet have a per-CPU entry stack/SWAPGS protocol or
 * safe user-memory access. Enabling this stub before those pieces exist would
 * execute kernel code on an untrusted user stack.
 */
syscall_entry:
    ud2

.size syscall_entry, . - syscall_entry
