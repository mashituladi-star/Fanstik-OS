#include <fanstik/arch/gdt.h>
#include <fanstik/arch/tss.h>

#include <stddef.h>
#include <stdint.h>

_Static_assert(sizeof(struct tss) == 104u, "x86_64 TSS must be 104 bytes");

static uint64_t kernel_stack[512] __attribute__((aligned(16)));
struct tss tss;
static uint64_t kernel_stack_top;

void tss_init(void)
{
    uint16_t selector = (uint16_t)GDT_SEL_TSS;

    kernel_stack_top = (uint64_t)(uintptr_t)(kernel_stack + 512);
    for (size_t i = 0; i < sizeof(tss); i++) {
        ((uint8_t *)&tss)[i] = 0u;
    }

    tss.rsp0 = kernel_stack_top;
    tss.iomap_base = (uint16_t)sizeof(struct tss);

    gdt_set_tss_descriptor((uint64_t)(uintptr_t)&tss,
                           (uint32_t)(sizeof(struct tss) - 1u));
    __asm__ volatile("ltr %0" : : "r"(selector) : "memory");
}

void tss_set_rsp0(uint64_t rsp0)
{
    tss.rsp0 = rsp0;
}

uint64_t tss_get_rsp0(void)
{
    return tss.rsp0;
}

struct tss *tss_get_ptr(void)
{
    return &tss;
}

uint64_t tss_get_kernel_stack_top(void)
{
    return kernel_stack_top;
}
