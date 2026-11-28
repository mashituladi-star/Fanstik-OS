#ifndef FANSTIK_ARCH_TSS_H
#define FANSTIK_ARCH_TSS_H

#include <stdint.h>

/* x86_64 Task State Segment. Only the fields used for interrupt stack
 * switching are populated. */
struct tss {
    uint32_t reserved0;
    uint64_t rsp0;   /* Stack pointer used when entering ring 0 from ring 3. */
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

/* GDT selectors for the TSS and user segments. */
#define GDT_SEL_TSS 0x28
#define GDT_SEL_USER_CODE 0x18
#define GDT_SEL_USER_DATA 0x20

/* TSS descriptor limits. */
#define TSS_SIZE sizeof(struct tss)

void tss_init(void);
void tss_set_rsp0(uint64_t rsp0);
uint64_t tss_get_rsp0(void);
struct tss *tss_get_ptr(void);
uint64_t tss_get_kernel_stack_top(void);

#endif /* FANSTIK_ARCH_TSS_H */
