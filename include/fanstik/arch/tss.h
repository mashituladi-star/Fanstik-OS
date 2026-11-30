#ifndef FANSTIK_ARCH_TSS_H
#define FANSTIK_ARCH_TSS_H

#include <stdint.h>

struct tss {
    uint32_t reserved0;
    uint64_t rsp0;
    uint64_t rsp1;
    uint64_t rsp2;
    uint64_t reserved1;
    uint64_t ist1;
    uint64_t ist2;
    uint64_t ist3;
    uint64_t ist4;
    uint64_t ist5;
    uint64_t ist6;
    uint64_t ist7;
    uint64_t reserved2;
    uint16_t reserved3;
    uint16_t iomap_base;
} __attribute__((packed));

#define TSS_SIZE sizeof(struct tss)

void tss_init(void);
void tss_set_rsp0(uint64_t rsp0);
uint64_t tss_get_rsp0(void);
struct tss *tss_get_ptr(void);
uint64_t tss_get_kernel_stack_top(void);

#endif /* FANSTIK_ARCH_TSS_H */
