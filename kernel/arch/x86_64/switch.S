.section .text
.global switch_threads
.global thread_trampoline
.type switch_threads, @function
.type thread_trampoline, @function

/* switch_threads(old_ctx, new_ctx)
 *
 * Saves the current CPU context into old_ctx and restores new_ctx,
 * then transfers control to new_ctx->rip via ret.
 *
 * Arguments (System V AMD64 ABI):
 *   %rdi = old_ctx  (struct thread_context *) - where to save current state
 *   %rsi = new_ctx  (struct thread_context *) - state to restore
 *
 * Returns in %rax the old_ctx pointer.
 *
 * Context layout (offsets must match struct thread_context in thread.h):
 *   0  r15
 *   8  r14
 *   16 r13
 *   24 r12
 *   32 rbp
 *   40 rbx
 *   48 rflags
 *   56 rip
 *   64 rsp
 *
 * The new thread's entry point (thread_trampoline) reads its entry
 * function and argument from %r15 and %r14 respectively, which are
 * restored from the new context by this routine.
 */

switch_threads:
    /* --- Save old context into %rdi (old_ctx) --- */
    movq %r15, 0(%rdi)
    movq %r14, 8(%rdi)
    movq %r13, 16(%rdi)
    movq %r12, 24(%rdi)
    movq %rbp, 32(%rdi)
    movq %rbx, 40(%rdi)

    pushfq
    popq %rax
    movq %rax, 48(%rdi)        /* rflags */

    /* RIP = return address to the caller of switch_threads in the old
     * thread, so switching back resumes right after the call. */
    movq 8(%rsp), %rax
    movq %rax, 56(%rdi)        /* rip */

    movq %rsp, 64(%rdi)        /* rsp */

    /* --- Restore new context from %rsi (new_ctx) --- */
    movq %rsi, %rdi            /* %rdi = new_ctx for the loads below */

    movq 0(%rdi), %r15         /* entry (passed to trampoline) */
    movq 8(%rdi), %r14         /* arg  (passed to trampoline) */
    movq 16(%rdi), %r13
    movq 24(%rdi), %r12
    movq 32(%rdi), %rbp
    movq 40(%rdi), %rbx
    movq 48(%rdi), %rax
    pushq %rax
    popfq                      /* rflags (restores IF) */

    /* Switch stack pointer to the new thread's kernel stack. */
    movq 64(%rdi), %rsp

    /* Push new_ctx->rip onto the new stack so that 'ret' transfers
     * control to the new thread's resume point. */
    movq 56(%rdi), %rax        /* new_ctx->rip */
    pushq %rax
    ret

.size switch_threads, . - switch_threads

/* thread_trampoline
 *
 * First function executed on a newly created thread's stack.
 * Entry function is in %r15, argument in %r14 (restored from the
 * thread context by switch_threads).
 *
 * Calls entry(arg), then thread_exit() when entry returns.
 * Does not return.
 */

thread_trampoline:
    /* %r15 = entry, %r14 = arg */
    movq %r15, %rdi            /* entry -> %rdi (first arg) */
    movq %r14, %rsi            /* arg   -> %rsi (second arg) */
    call *%rdi                 /* call entry(arg) */

    /* Entry returned: terminate the thread. */
    call thread_exit

    hlt
    jmp thread_trampoline

.size thread_trampoline, . - thread_trampoline
