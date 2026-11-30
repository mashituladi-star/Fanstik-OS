.section .text
.global exception_handler_common
.global irq_handler_common

/* CPU exceptions are currently fatal. Align the stack before entering C;
 * the diagnostic handler terminates via kernel_panic. */
exception_dispatch:
    cli
    cld
    andq $-16, %rsp
    call exception_handler_common
1:
    cli
    hlt
    jmp 1b

.macro exc_no_err vec
    .global exception_stub_\vec
    .type exception_stub_\vec, @function
exception_stub_\vec:
    movq $0x\vec, %rdi
    xorq %rsi, %rsi
    jmp exception_dispatch
.size exception_stub_\vec, . - exception_stub_\vec
.endm

.macro exc_with_err vec
    .global exception_stub_\vec
    .type exception_stub_\vec, @function
exception_stub_\vec:
    movq $0x\vec, %rdi
    movq (%rsp), %rsi
    jmp exception_dispatch
.size exception_stub_\vec, . - exception_stub_\vec
.endm

exc_no_err 0
exc_no_err 1
exc_no_err 2
exc_no_err 3
exc_no_err 4
exc_no_err 5
exc_no_err 6
exc_no_err 7
exc_with_err 8
exc_no_err 9
exc_with_err 10
exc_with_err 11
exc_with_err 12
exc_with_err 13
exc_with_err 14
exc_no_err 15
exc_no_err 16
exc_with_err 17
exc_no_err 18
exc_no_err 19
exc_with_err 20
exc_no_err 21
exc_no_err 22
exc_no_err 23
exc_no_err 24
exc_no_err 25
exc_no_err 26
exc_no_err 27
exc_no_err 28
exc_no_err 29
exc_with_err 30
exc_no_err 31

.macro irq_no_err vec
    .global exception_stub_\vec
    .type exception_stub_\vec, @function
exception_stub_\vec:
    movq $0x\vec, %rdi
    xorq %rsi, %rsi
    jmp irq_dispatch
.size exception_stub_\vec, . - exception_stub_\vec
.endm

irq_no_err 32
irq_no_err 33
irq_no_err 34
irq_no_err 35
irq_no_err 36
irq_no_err 37
irq_no_err 38
irq_no_err 39
irq_no_err 40
irq_no_err 41
irq_no_err 42
irq_no_err 43
irq_no_err 44
irq_no_err 45
irq_no_err 46
irq_no_err 47

/* Save caller-clobbered registers and align the C-call stack. */
irq_dispatch:
    cli
    cld
    push %rbx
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
    movq %rsp, %rbx
    andq $-16, %rsp
    call irq_handler_common
    movq %rbx, %rsp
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
    pop %rbx
    iretq
