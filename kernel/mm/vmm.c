#include <fanstik/mm/vmm.h>
#include <fanstik/mm/pmm.h>
#include <fanstik/serial.h>

/* Bootstrap identity map: 2 MiB leaves cover the first 4 GiB. A 4 KiB
 * table is allocated only when a page needs an individual mapping. */
#define VMM_EARLY_MAP_END (4ull * 1024ull * 1024ull * 1024ull)
#define VMM_PDPT_ENTRIES 4u

static uint64_t pml4_page[512] __attribute__((aligned(4096)));
static uint64_t pdpt_page[512] __attribute__((aligned(4096)));
static uint64_t pd_pages[VMM_PDPT_ENTRIES][512] __attribute__((aligned(4096)));
static uint64_t *pt_pages[VMM_PDPT_ENTRIES * 512u];
static bool paging_enabled;

static inline uint64_t read_cr0(void)
{
    uint64_t value;
    __asm__ volatile("mov %%cr0, %0" : "=r"(value));
    return value;
}

static inline void write_cr0(uint64_t value)
{
    __asm__ volatile("mov %0, %%cr0" : : "r"(value) : "memory");
}

static inline uint64_t read_cr3(void)
{
    uint64_t value;
    __asm__ volatile("mov %%cr3, %0" : "=r"(value));
    return value;
}

static inline void write_cr3(uint64_t value)
{
    __asm__ volatile("mov %0, %%cr3" : : "r"(value) : "memory");
}

static inline uint64_t read_cr4(void)
{
    uint64_t value;
    __asm__ volatile("mov %%cr4, %0" : "=r"(value));
    return value;
}

static inline void write_cr4(uint64_t value)
{
    __asm__ volatile("mov %0, %%cr4" : : "r"(value) : "memory");
}

static inline uint64_t read_efer(void)
{
    uint32_t low, high;
    __asm__ volatile("rdmsr" : "=a"(low), "=d"(high)
                     : "c"(MSR_IA32_EFER));
    return ((uint64_t)high << 32) | low;
}

static inline void write_efer(uint64_t value)
{
    __asm__ volatile("wrmsr" : : "c"(MSR_IA32_EFER),
                     "a"((uint32_t)value), "d"((uint32_t)(value >> 32))
                     : "memory");
}

static inline void invalidate_page(uint64_t address)
{
    __asm__ volatile("invlpg (%0)" : : "r"(address) : "memory");
}

static void clear_table(uint64_t *table, uint64_t entries)
{
    for (uint64_t i = 0; i < entries; i++) {
        table[i] = 0;
    }
}

static void build_identity_map(void)
{
    clear_table(pml4_page, 512);
    clear_table(pdpt_page, 512);
    clear_table(&pd_pages[0][0], 4 * 512);
    for (uint64_t i = 0; i < VMM_PDPT_ENTRIES * 512u; i++) {
        pt_pages[i] = 0;
    }

    pml4_page[0] = (uint64_t)(uintptr_t)pdpt_page |
                    VMM_PAGE_PRESENT | VMM_PAGE_RW;
    for (uint64_t gi = 0; gi < 4; gi++) {
        pdpt_page[gi] = (uint64_t)(uintptr_t)pd_pages[gi] |
                        VMM_PAGE_PRESENT | VMM_PAGE_RW;
        for (uint64_t di = 0; di < 512; di++) {
            uint64_t physical = (gi * 512 + di) * 0x200000ull;
            pd_pages[gi][di] = physical | VMM_PAGE_PRESENT | VMM_PAGE_RW |
                               VMM_PAGE_HUGE;
        }
    }
}

void vmm_init(void)
{
    build_identity_map();

    /* Page tables are identity-addressable before and after CR3 changes. */
    write_cr3((uint64_t)(uintptr_t)pml4_page);
    write_cr4(read_cr4() | CR4_PAE);
    write_efer(read_efer() | EFER_NXE);
    write_cr0(read_cr0() | CR0_PG | CR0_WP);
    paging_enabled = true;
    serial_write_string("Paging enabled (4 GiB identity map).\r\n");
}

uint64_t vmm_get_cr3(void)
{
    return read_cr3();
}

void vmm_enable_paging(void)
{
    if (!paging_enabled) {
        write_cr0(read_cr0() | CR0_PG | CR0_WP);
        paging_enabled = true;
    }
}

void *vmm_map_page(uint64_t vaddr, uint64_t paddr, uint64_t flags)
{
    if (vaddr >= VMM_EARLY_MAP_END || paddr >= VMM_EARLY_MAP_END ||
        (vaddr & (VMM_PAGE_SIZE - 1u)) != 0 ||
        (paddr & (VMM_PAGE_SIZE - 1u)) != 0) {
        return 0;
    }
    uint64_t table = (vaddr >> 21) & 0x7ffu;
    uint64_t pdpt_index = (vaddr >> 30) & 0x3u;
    uint64_t pd_index = VMM_PD_INDEX(vaddr);
    uint64_t *pt = pt_pages[table];
    if (pt == 0) {
        pt = pmm_alloc();
        if (pt == 0) {
            return 0;
        }
        if ((uint64_t)(uintptr_t)pt >= VMM_EARLY_MAP_END) {
            pmm_free(pt);
            return 0;
        }
        uint64_t huge_base = pd_pages[pdpt_index][pd_index] &
                             0x000fffffffe00000ull;
        for (uint64_t i = 0; i < 512; i++) {
            pt[i] = (huge_base + i * VMM_PAGE_SIZE) |
                    VMM_PAGE_PRESENT | VMM_PAGE_RW;
        }
        pt_pages[table] = pt;
        pd_pages[pdpt_index][pd_index] = (uint64_t)(uintptr_t)pt |
                                         VMM_PAGE_PRESENT | VMM_PAGE_RW;
    }
    pt[VMM_PT_INDEX(vaddr)] = paddr | flags | VMM_PAGE_PRESENT;
    invalidate_page(vaddr);
    return (void *)(uintptr_t)vaddr;
}

void vmm_unmap_page(uint64_t vaddr)
{
    if (vaddr >= VMM_EARLY_MAP_END ||
        (vaddr & (VMM_PAGE_SIZE - 1u)) != 0) {
        return;
    }
    uint64_t table = (vaddr >> 21) & 0x7ffu;
    uint64_t pdpt_index = (vaddr >> 30) & 0x3u;
    uint64_t pd_index = VMM_PD_INDEX(vaddr);
    uint64_t *pt = pt_pages[table];
    if (pt == 0) {
        pt = pmm_alloc();
        if (pt == 0) {
            return;
        }
        if ((uint64_t)(uintptr_t)pt >= VMM_EARLY_MAP_END) {
            pmm_free(pt);
            return;
        }
        uint64_t huge_base = pd_pages[pdpt_index][pd_index] &
                             0x000fffffffe00000ull;
        for (uint64_t i = 0; i < 512; i++) {
            pt[i] = (huge_base + i * VMM_PAGE_SIZE) |
                    VMM_PAGE_PRESENT | VMM_PAGE_RW;
        }
        pt_pages[table] = pt;
        pd_pages[pdpt_index][pd_index] = (uint64_t)(uintptr_t)pt |
                                         VMM_PAGE_PRESENT | VMM_PAGE_RW;
    }
    pt[VMM_PT_INDEX(vaddr)] = 0;
    invalidate_page(vaddr);
}

void *vmm_identity_map_range(uint64_t start, uint64_t end, uint64_t flags)
{
    if (start >= end || end > UINT64_MAX - (VMM_PAGE_SIZE - 1u)) {
        return 0;
    }
    start &= ~(VMM_PAGE_SIZE - 1u);
    end = (end + VMM_PAGE_SIZE - 1u) & ~(VMM_PAGE_SIZE - 1u);
    if (end > VMM_EARLY_MAP_END) {
        return 0;
    }
    for (uint64_t address = start; address < end; address += VMM_PAGE_SIZE) {
        if (vmm_map_page(address, address, flags) == 0) {
            return 0;
        }
    }
    return (void *)(uintptr_t)start;
}

void *vmm_alloc_pages(uint64_t count)
{
    if (count == 0) {
        return 0;
    }
    void *base = pmm_alloc_contiguous(count);
    if (base == 0) {
        return 0;
    }
    uint64_t start = (uint64_t)(uintptr_t)base;
    if (start >= VMM_EARLY_MAP_END ||
        count > (VMM_EARLY_MAP_END - start) / VMM_PAGE_SIZE) {
        for (uint64_t i = 0; i < count; i++) {
            pmm_free((void *)(uintptr_t)(start + i * VMM_PAGE_SIZE));
        }
        return 0;
    }
    return base;
}

void vmm_free_pages(void *addr, uint64_t count)
{
    if (addr == 0 || count == 0 ||
        ((uint64_t)(uintptr_t)addr & (VMM_PAGE_SIZE - 1u)) != 0) {
        return;
    }
    for (uint64_t i = 0; i < count; i++) {
        pmm_free((void *)(uintptr_t)((uint64_t)(uintptr_t)addr +
                                     i * VMM_PAGE_SIZE));
    }
}
