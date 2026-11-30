#ifndef FANSTIK_ARCH_GDT_H
#define FANSTIK_ARCH_GDT_H

#include <stdint.h>

struct gdt_entry {
    uint16_t limit_low;
    uint16_t base_low;
    uint8_t base_middle;
    uint8_t access;
    uint8_t granularity;
    uint8_t base_high;
} __attribute__((packed));

struct gdt_ptr {
    uint16_t limit;
    uint64_t base;
} __attribute__((packed));

#define GDT_ENTRIES 7u
#define GDT_SEL_KERNEL_CODE 0x08u
#define GDT_SEL_KERNEL_DATA 0x10u
#define GDT_SEL_USER_DATA 0x18u
#define GDT_SEL_USER_CODE 0x20u
#define GDT_SEL_TSS 0x28u

void gdt_init(void);
void gdt_set_tss_descriptor(uint64_t base, uint32_t limit);

#endif /* FANSTIK_ARCH_GDT_H */
