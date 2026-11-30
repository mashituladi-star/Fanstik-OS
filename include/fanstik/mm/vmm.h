#ifndef FANSTIK_MM_VMM_H
#define FANSTIK_MM_VMM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VMM_PAGE_SIZE 0x1000ull
#define VMM_PAGE_SHIFT 12

/* x86_64 4-level paging: PML4 -> PDPT -> PD -> PT */
#define VMM_PML4_INDEX(addr)  (((uint64_t)(addr) >> 39) & 0x1FFull)
#define VMM_PDPT_INDEX(addr)  (((uint64_t)(addr) >> 30) & 0x1FFull)
#define VMM_PD_INDEX(addr)    (((uint64_t)(addr) >> 21) & 0x1FFull)
#define VMM_PT_INDEX(addr)    (((uint64_t)(addr) >> 12) & 0x1FFull)

#define VMM_PAGE_PRESENT  (1ull << 0)
#define VMM_PAGE_RW       (1ull << 1)
#define VMM_PAGE_USER     (1ull << 2)
#define VMM_PAGE_PWT      (1ull << 3)
#define VMM_PAGE_PCD      (1ull << 4)
#define VMM_PAGE_ACCESSED (1ull << 5)
#define VMM_PAGE_DIRTY    (1ull << 6)
#define VMM_PAGE_HUGE     (1ull << 7) /* 2 MiB pages in PD */
#define VMM_PAGE_NX       (1ull << 63)

/* CR0 bits */
#define CR0_PG (1ull << 31)
#define CR0_WP (1ull << 16)

/* CR4 bits */
#define CR4_PAE (1ull << 5)

/* IA32_EFER MSR */
#ifndef MSR_IA32_EFER
#define MSR_IA32_EFER 0xC0000080u
#endif
#define EFER_LME (1ull << 8)
#define EFER_NXE (1ull << 11)

void vmm_init(void);
uint64_t vmm_get_cr3(void);
void vmm_enable_paging(void);
void *vmm_map_page(uint64_t vaddr, uint64_t paddr, uint64_t flags);
void vmm_unmap_page(uint64_t vaddr);
void *vmm_identity_map_range(uint64_t start, uint64_t end, uint64_t flags);
void *vmm_alloc_pages(uint64_t count);
void vmm_free_pages(void *addr, uint64_t count);

#endif /* FANSTIK_MM_VMM_H */
