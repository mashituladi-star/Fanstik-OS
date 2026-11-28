#include <fanstik/arch/tss.h>
#include <fanstik/mm/heap.h>
#include <stddef.h>
#include <stdint.h>

/* Kernel stack used when entering ring 0 from ring 3 (e.g. via syscall). */
static uint64_t kernel_stack[512] __attribute__((aligned(16)));
struct tss tss;

/* Kernel stack top (grows down). */
static uint64_t kernel_stack_top;

void tss_init(void)
{
    kernel_stack_top = (uint64_t)(uintptr_t)(kernel_stack + 512);

    for (size_t i = 0; i < sizeof(tss) / sizeof(uint64_t); i++) {
        ((uint64_t *)&tss)[i] = 0;
    }

    tss.rsp0 = kernel_stack_top;
    tss.iomap_base = (uint16_t)sizeof(struct tss);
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
