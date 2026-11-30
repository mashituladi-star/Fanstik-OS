.section .text
.global switch_threads
.global thread_trampoline
.type switch_threads, @function
.type thread_trampoline, @function

/* void switch_threads(old_ctx, new_ctx)
 *
 * This is a normal System V AMD64 function call. The old context stores:
 *   0 r15, 8 r14, 16 r13, 24 r12, 32 rbp, 40 rbx,
 *   48 rflags, 56 resume RIP, 64 caller RSP.
 *
 * The saved RSP points to the caller's stack immediately after the CALL
 * return address. Resumption is a JMP to that return address, so the C
 * function appears to return normally when this thread is scheduled again.
 */
switch_threads:
    movq %r15, 0(%rdi)
    movq %r14, 8(%rdi)
    movq %r13, 16(%rdi)
    movq %r12, 24(%rdi)
    movq %rbp, 32(%rdi)
    movq %rbx, 40(%rdi)

    pushfq
    popq %rax
    movq %rax, 48(%rdi)

    movq (%rsp), %rax
    movq %rax, 56(%rdi)
    leaq 8(%rsp), %rax
    movq %rax, 64(%rdi)

    /* R10 is caller-saved and is used only as a temporary context pointer. */
    movq %rsi, %r10
    movq 0(%r10), %r15
    movq 8(%r10), %r14
    movq 16(%r10), %r13
    movq 24(%r10), %r12
    movq 32(%r10), %rbp
    movq 40(%r10), %rbx

    movq 56(%r10), %r11
    movq 48(%r10), %rax
    movq 64(%r10), %rsp

    /* Restore IF only after the target stack and registers are in place. */
    pushq %rax
    popfq
    jmp *%r11

.size switch_threads, . - switch_threads

/* A new thread starts with RSP % 16 == 8, as required by the AMD64 ABI.
 * Align RSP before each CALL. R15 carries entry and R14 carries arg.
 */
thread_trampoline:
    movq %r15, %rax
    movq %r14, %rdi
    subq $8, %rsp
    call *%rax
    call thread_exit

.Lthread_trampoline_halt:
    cli
    hlt
    jmp .Lthread_trampoline_halt

.size thread_trampoline, . - thread_trampoline
