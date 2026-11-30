.section .text
.global exception_handler_common
.global irq_handler_common

exception_dispatch:
    cli
    cld
    movq %rsp, %r12
    andq $-16, %rsp
    call exception_handler_common
    movq %r12, %rsp

.Lexception_halt:
    cli
    hlt
    jmp .Lexception_halt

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
exc_with_err 21
exc_no_err 22
exc_no_err 23
exc_no_err 24
exc_no_err 25
exc_no_err 26
exc_no_err 27
exc_no_err 28
exc_with_err 29
exc_with_err 30
exc_no_err 31

.macro irq_no_err vec
    .global exception_stub_\vec
    .type exception_stub_\vec, @function
exception_stub_\vec:
    /* Preserve interrupted RDI before using it for the vector number. */
    pushq %rdi
    movq $0x\vec, %rdi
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

irq_dispatch:
    cli
    cld
    pushq %rax
    pushq %rcx
    pushq %rdx
    pushq %rsi
    pushq %rdi
    pushq %r8
    pushq %r9
    pushq %r10
    pushq %r11
    pushq %r12
    pushq %r13
    pushq %r14
    pushq %r15

    movq %rsp, %r12
    andq $-16, %rsp
    call irq_handler_common
    movq %r12, %rsp

    popq %r15
    popq %r14
    popq %r13
    popq %r12
    popq %r11
    popq %r10
    popq %r9
    popq %r8
    popq %rdi
    popq %rsi
    popq %rdx
    popq %rcx
    popq %rax
    popq %rdi
    iretq
