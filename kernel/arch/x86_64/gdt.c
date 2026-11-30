#include <fanstik/arch/gdt.h>

struct gdt_entry gdt[GDT_ENTRIES];
struct gdt_ptr gdt_ptr;

static void gdt_set_entry(uint32_t index, uint32_t base, uint32_t limit,
                          uint8_t access, uint8_t granularity)
{
    gdt[index].limit_low = (uint16_t)(limit & 0xFFFFu);
    gdt[index].base_low = (uint16_t)(base & 0xFFFFu);
    gdt[index].base_middle = (uint8_t)((base >> 16) & 0xFFu);
    gdt[index].access = access;
    gdt[index].granularity = (uint8_t)((granularity & 0xF0u) |
                                      ((limit >> 16) & 0x0Fu));
    gdt[index].base_high = (uint8_t)((base >> 24) & 0xFFu);
}

void gdt_init(void)
{
    for (uint32_t i = 0; i < GDT_ENTRIES; i++) {
        gdt_set_entry(i, 0u, 0u, 0u, 0u);
    }

    gdt_set_entry(0u, 0u, 0u, 0u, 0u);
    gdt_set_entry(1u, 0u, 0xFFFFFu, 0x9Au, 0xA0u); /* Ring 0 code, 64-bit. */
    gdt_set_entry(2u, 0u, 0xFFFFFu, 0x92u, 0xC0u); /* Ring 0 data. */
    gdt_set_entry(3u, 0u, 0xFFFFFu, 0xF2u, 0xC0u); /* Ring 3 data. */
    gdt_set_entry(4u, 0u, 0xFFFFFu, 0xFAu, 0xA0u); /* Ring 3 code, 64-bit. */
    /* Entries 5-6 are reserved for the 16-byte TSS descriptor. */

    gdt_ptr.limit = (uint16_t)(sizeof(gdt) - 1u);
    gdt_ptr.base = (uint64_t)(uintptr_t)gdt;
    __asm__ volatile("lgdt %0" : : "m"(gdt_ptr) : "memory");

    /* Reload CS from the new GDT. */
    __asm__ volatile(
        "pushq $0x08\n\t"
        "leaq 1f(%%rip), %%rax\n\t"
        "pushq %%rax\n\t"
        "lretq\n"
        "1:"
        :
        :
        : "rax", "memory");

    {
        uint16_t data_selector = (uint16_t)GDT_SEL_KERNEL_DATA;
        __asm__ volatile("mov %0, %%ds" : : "r"(data_selector) : "memory");
        __asm__ volatile("mov %0, %%es" : : "r"(data_selector) : "memory");
        __asm__ volatile("mov %0, %%ss" : : "r"(data_selector) : "memory");
    }
}

/* A 64-bit TSS descriptor occupies two consecutive eight-byte GDT slots. */
void gdt_set_tss_descriptor(uint64_t base, uint32_t limit)
{
    struct gdt_entry *low = &gdt[5];
    struct gdt_entry *high = &gdt[6];

    low->limit_low = (uint16_t)(limit & 0xFFFFu);
    low->base_low = (uint16_t)(base & 0xFFFFu);
    low->base_middle = (uint8_t)((base >> 16) & 0xFFu);
    low->access = 0x89u; /* Present, DPL 0, available 64-bit TSS. */
    low->granularity = (uint8_t)((limit >> 16) & 0x0Fu);
    low->base_high = (uint8_t)((base >> 24) & 0xFFu);

    high->limit_low = (uint16_t)((base >> 32) & 0xFFFFu);
    high->base_low = (uint16_t)((base >> 48) & 0xFFFFu);
    high->base_middle = 0u;
    high->access = 0u;
    high->granularity = 0u;
    high->base_high = 0u;
}
