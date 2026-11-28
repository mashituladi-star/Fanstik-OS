.section .text
.global exception_handler_common
.global irq_handler_common

/* Common dispatch for CPU exceptions: RDI = vector, RSI = error_code.
 * exception_handler_common returns 1 in EAX if the exception is benign
 * and execution can resume (iretq), 0 if fatal (hlt). */
exception_dispatch:
    cli
    cld
    call exception_handler_common
    test %eax, %eax
    jz .fatal
    /* Benign exception: drop the return address pushed by 'call' and
     * return to the interrupted context via iretq. Note: if the
     * exception is truly re-triggering (e.g. #XF from a persistent
     * instruction), this will loop; such cases are treated as known
     * limitations during development. */
    add $8, %rsp
    iretq
.fatal:
    hlt
    jmp exception_dispatch

/* Common dispatch for IRQs: RDI = vector. Saves clobbered registers,
 * calls the C handler, then returns via iretq. */
irq_dispatch:
    cli
    cld
    push %rax
    push %rcx
    push %rdx
    push %rsi
    push %rdi
    push %r8
    push %r9
    push %r10
    push %r11
    push %r12
    push %r13
    push %r14
    push %r15
    call irq_handler_common
    pop %r15
    pop %r14
    pop %r13
    pop %r12
    pop %r11
    pop %r10
    pop %r9
    pop %r8
    pop %rdi
    pop %rsi
    pop %rdx
    pop %rcx
    pop %rax
    iretq

/* ------------------------------------------------------------------ */
/* Exceptions without error code                                      */
/* ------------------------------------------------------------------ */

.macro exc_no_err vec
    .global exception_stub_\vec
    .type exception_stub_\vec, @function
exception_stub_\vec:
    movq $0x\vec, %rdi
    xorq %rsi, %rsi
    jmp exception_dispatch
.size exception_stub_\vec, . - exception_stub_\vec
.endm

/* ------------------------------------------------------------------ */
/* Exceptions with error code                                         */
/* ------------------------------------------------------------------ */

.macro exc_with_err vec
    .global exception_stub_\vec
    .type exception_stub_\vec, @function
exception_stub_\vec:
    movq $0x\vec, %rdi
    movq (%rsp), %rsi
    jmp exception_dispatch
.size exception_stub_\vec, . - exception_stub_\vec
.endm

/* Vector 0: Divide Error                                            */
exc_no_err 0
/* Vector 1: Debug                                                   */
exc_no_err 1
/* Vector 2: NMI                                                     */
exc_no_err 2
/* Vector 3: Breakpoint                                              */
exc_no_err 3
/* Vector 4: Overflow                                                */
exc_no_err 4
/* Vector 5: Bound Range Exceeded                                    */
exc_no_err 5
/* Vector 6: Invalid Opcode                                          */
exc_no_err 6
/* Vector 7: Device Not Available                                    */
exc_no_err 7
/* Vector 8: Double Fault (error code)                               */
exc_with_err 8
/* Vector 9: Coprocessor Segment Overrun                             */
exc_no_err 9
/* Vector 10: Invalid TSS (error code)                               */
exc_with_err 10
/* Vector 11: Segment Not Present (error code)                       */
exc_with_err 11
/* Vector 12: Stack Segment Fault (error code)                       */
exc_with_err 12
/* Vector 13: General Protection Fault (error code)                  */
exc_with_err 13
/* Vector 14: Page Fault (error code)                                */
exc_with_err 14
/* Vector 15: Reserved                                               */
exc_no_err 15
/* Vector 16: x87 Floating-Point Exception                           */
exc_no_err 16
/* Vector 17: Alignment Check (error code)                           */
exc_with_err 17
/* Vector 18: Machine Check                                          */
exc_no_err 18
/* Vector 19: SIMD Floating-Point Exception                          */
exc_no_err 19
/* Vector 20: Virtualization Exception (error code)                  */
exc_with_err 20
/* Vector 21-29: Reserved                                            */
exc_no_err 21
exc_no_err 22
exc_no_err 23
exc_no_err 24
exc_no_err 25
exc_no_err 26
exc_no_err 27
exc_no_err 28
exc_no_err 29
/* Vector 30: Security Exception (error code)                        */
exc_with_err 30
/* Vector 31: Reserved                                               */
exc_no_err 31

/* ------------------------------------------------------------------ */
/* IRQ handlers (vectors 32-47, no error code)                        */
/* ------------------------------------------------------------------ */

.macro irq_no_err vec
    .global exception_stub_\vec
    .type exception_stub_\vec, @function
exception_stub_\vec:
    movq $0x\vec, %rdi
    xorq %rsi, %rsi
    jmp irq_dispatch
.size exception_stub_\vec, . - exception_stub_\vec
.endm

/* Vector 32: IRQ0  (timer)                                          */
irq_no_err 32
/* Vector 33: IRQ1  (keyboard)                                       */
irq_no_err 33
/* Vector 34: IRQ2  (cascade)                                        */
irq_no_err 34
/* Vector 35: IRQ3  (serial port 2)                                  */
irq_no_err 35
/* Vector 36: IRQ4  (serial port 1)                                  */
irq_no_err 36
/* Vector 37: IRQ5  (parallel port 2)                                */
irq_no_err 37
/* Vector 38: IRQ6  (floppy disk)                                    */
irq_no_err 38
/* Vector 39: IRQ7  (parallel port 1)                                */
irq_no_err 39
/* Vector 40: IRQ8  (RTC)                                            */
irq_no_err 40
/* Vector 41: IRQ9  (ACPI / SCI)                                     */
irq_no_err 41
/* Vector 42: IRQ10                                                  */
irq_no_err 42
/* Vector 43: IRQ11                                                  */
irq_no_err 43
/* Vector 44: IRQ12  (mouse)                                         */
irq_no_err 44
/* Vector 45: IRQ13  (FPU exception)                                 */
irq_no_err 45
/* Vector 46: IRQ14  (primary ATA)                                   */
irq_no_err 46
/* Vector 47: IRQ15  (secondary ATA)                                 */
irq_no_err 47
