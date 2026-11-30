#include <fanstik/mm/pmm.h>

extern uint8_t kernel_end[];

struct efi_memory_descriptor {
    uint32_t type;
    uint32_t pad;
    uint64_t physical_start;
    uint64_t virtual_start;
    uint64_t number_of_pages;
    uint64_t attribute;
};

#define EFI_CONVENTIONAL_MEMORY 7u
#define KERNEL_LOAD_ADDRESS 0x200000ull
#define EARLY_PHYSICAL_LIMIT 0x100000000ull

static uint8_t *bitmap;
static uint8_t *allocation_bitmap;
static uint64_t bitmap_size;
static uint64_t total_pages;
static uint64_t free_pages_count;
static uint64_t used_pages_count;
static bool pmm_ready;

#if defined(__STDC_HOSTED__) && __STDC_HOSTED__
#define PMM_TEST_BITMAP_MAX_BYTES 8192u
static uint8_t test_allocation_bitmap[PMM_TEST_BITMAP_MAX_BYTES];
#endif

static uint64_t align_up(uint64_t value, uint64_t alignment)
{
    uint64_t remainder = value & (alignment - 1u);
    if (remainder == 0u) {
        return value;
    }
    if (value > UINT64_MAX - (alignment - remainder)) {
        return UINT64_MAX;
    }
    return value + (alignment - remainder);
}

static void *page_addr(uint64_t index)
{
    return (void *)(uintptr_t)(index * PMM_PAGE_SIZE);
}

static void memset_bytes(void *ptr, uint8_t value, uint64_t count)
{
    uint8_t *bytes = (uint8_t *)ptr;
    for (uint64_t i = 0; i < count; i++) {
        bytes[i] = value;
    }
}

static bool bit_test(const uint8_t *map, uint64_t page)
{
    return (map[page / 8u] & (uint8_t)(1u << (page % 8u))) != 0u;
}

static void bit_set(uint8_t *map, uint64_t page)
{
    map[page / 8u] |= (uint8_t)(1u << (page % 8u));
}

static void bit_clear(uint8_t *map, uint64_t page)
{
    map[page / 8u] &= (uint8_t)~(1u << (page % 8u));
}

static uint64_t memory_map_max_addr(const struct fanstik_boot_info *info)
{
    const uint8_t *map;
    uint64_t max_addr = 0u;
    uint64_t descriptor_size;
    uint64_t descriptor_count;
    uintptr_t map_address;

    if (info == 0 || info->memory_map == 0 || info->memory_map_size == 0u) {
        return 0u;
    }

    descriptor_size = info->memory_descriptor_size;
    map_address = (uintptr_t)info->memory_map;
    if (descriptor_size < sizeof(struct efi_memory_descriptor) ||
        info->memory_map_size % descriptor_size != 0u ||
        info->memory_map_size > (uint64_t)(UINTPTR_MAX - map_address)) {
        return 0u;
    }

    map = (const uint8_t *)map_address;
    descriptor_count = info->memory_map_size / descriptor_size;

    for (uint64_t i = 0; i < descriptor_count; i++) {
        const struct efi_memory_descriptor *desc =
            (const struct efi_memory_descriptor *)(map + i * descriptor_size);
        uint64_t end;

        if ((desc->physical_start & (PMM_PAGE_SIZE - 1u)) != 0u ||
            desc->number_of_pages >
                (UINT64_MAX - desc->physical_start) / PMM_PAGE_SIZE) {
            return 0u;
        }

        end = desc->physical_start + desc->number_of_pages * PMM_PAGE_SIZE;
        if (end > max_addr) {
            max_addr = end;
        }
    }

    return max_addr;
}


/* Place both bitmaps inside a UEFI conventional-memory descriptor. The early
 * VMM identity map covers only [0, 4 GiB), so allocator metadata must reside
 * there until the kernel installs a wider virtual map.
 */
static bool find_bitmap_storage(const struct fanstik_boot_info *info,
                                uint64_t required_size,
                                uint64_t *out_start)
{
    const uint8_t *map = (const uint8_t *)(uintptr_t)info->memory_map;
    uint64_t descriptor_size = info->memory_descriptor_size;
    uint64_t descriptor_count = info->memory_map_size / descriptor_size;
    uint64_t minimum_start = align_up((uint64_t)(uintptr_t)kernel_end,
                                      PMM_PAGE_SIZE);
    uint64_t total_size;

    if (minimum_start == UINT64_MAX ||
        required_size > UINT64_MAX / 2u) {
        return false;
    }
    total_size = required_size * 2u;

    for (uint64_t i = 0; i < descriptor_count; i++) {
        const struct efi_memory_descriptor *desc =
            (const struct efi_memory_descriptor *)(map + i * descriptor_size);
        uint64_t region_end;
        uint64_t candidate;

        if (desc->type != EFI_CONVENTIONAL_MEMORY ||
            desc->number_of_pages >
                (UINT64_MAX - desc->physical_start) / PMM_PAGE_SIZE) {
            continue;
        }

        region_end = desc->physical_start +
                     desc->number_of_pages * PMM_PAGE_SIZE;
        candidate = desc->physical_start > minimum_start
                  ? desc->physical_start : minimum_start;
        candidate = align_up(candidate, PMM_PAGE_SIZE);

        if (candidate == UINT64_MAX || candidate >= region_end ||
            candidate >= EARLY_PHYSICAL_LIMIT ||
            total_size > region_end - candidate ||
            total_size > EARLY_PHYSICAL_LIMIT - candidate) {
            continue;
        }

        *out_start = candidate;
        return true;
    }

    return false;
}

static bool pmm_init_core(const struct fanstik_boot_info *info,
                          bool reserve_bitmap_storage)
{
    const uint8_t *map;
    uint64_t descriptor_size;
    uint64_t descriptor_count;
    uint64_t max_addr;
    uint64_t required_bytes;

    if (bitmap == 0 || allocation_bitmap == 0 || bitmap_size == 0u) {
        return false;
    }
    if (reserve_bitmap_storage && (bitmap_size % PMM_PAGE_SIZE) != 0u) {
        return false;
    }

    max_addr = memory_map_max_addr(info);
    if (max_addr == 0u) {
        return false;
    }

    total_pages = max_addr / PMM_PAGE_SIZE;
    if ((max_addr % PMM_PAGE_SIZE) != 0u) {
        total_pages++;
    }
    required_bytes = total_pages / 8u +
                     ((total_pages % 8u) != 0u ? 1u : 0u);
    if (required_bytes > bitmap_size || info->memory_map == 0 ||
        info->memory_descriptor_size < sizeof(struct efi_memory_descriptor)) {
        return false;
    }

    descriptor_size = info->memory_descriptor_size;
    descriptor_count = info->memory_map_size / descriptor_size;
    map = (const uint8_t *)(uintptr_t)info->memory_map;

    /* Validate every descriptor before changing the allocator state. */
    for (uint64_t i = 0; i < descriptor_count; i++) {
        const struct efi_memory_descriptor *desc =
            (const struct efi_memory_descriptor *)(map + i * descriptor_size);
        uint64_t start_page = desc->physical_start / PMM_PAGE_SIZE;
        uint64_t end_page;

        if (desc->number_of_pages > UINT64_MAX / PMM_PAGE_SIZE) {
            return false;
        }
        end_page = start_page + desc->number_of_pages;
        if (end_page < start_page || end_page > total_pages) {
            return false;
        }
    }

    memset_bytes(bitmap, 0xFFu, bitmap_size);
    memset_bytes(allocation_bitmap, 0u, bitmap_size);

    /* Only conventional memory is made allocatable. All other regions,
     * including UEFI loader data, remain reserved.
     */
    for (uint64_t i = 0; i < descriptor_count; i++) {
        const struct efi_memory_descriptor *desc =
            (const struct efi_memory_descriptor *)(map + i * descriptor_size);
        uint64_t start_page = desc->physical_start / PMM_PAGE_SIZE;

        for (uint64_t page = 0; page < desc->number_of_pages; page++) {
            uint64_t index = start_page + page;
            if (desc->type == EFI_CONVENTIONAL_MEMORY) {
                bit_clear(bitmap, index);
            } else {
                bit_set(bitmap, index);
            }
        }
    }

    if (total_pages != 0u) {
        bit_set(bitmap, 0u);
    }

    if (reserve_bitmap_storage) {
        uint64_t bitmap_pages = bitmap_size / PMM_PAGE_SIZE;
        uint64_t used_bitmap_first =
            (uint64_t)(uintptr_t)bitmap / PMM_PAGE_SIZE;
        uint64_t allocation_bitmap_first =
            (uint64_t)(uintptr_t)allocation_bitmap / PMM_PAGE_SIZE;

        if (used_bitmap_first > total_pages ||
            bitmap_pages > total_pages - used_bitmap_first ||
            allocation_bitmap_first > total_pages ||
            bitmap_pages > total_pages - allocation_bitmap_first) {
            return false;
        }

        for (uint64_t page = 0; page < bitmap_pages; page++) {
            bit_set(bitmap, used_bitmap_first + page);
            bit_set(bitmap, allocation_bitmap_first + page);
        }
    }

    {
        uint64_t kernel_end_addr = (uint64_t)(uintptr_t)kernel_end;
        if (kernel_end_addr >= KERNEL_LOAD_ADDRESS &&
            kernel_end_addr <= max_addr) {
            uint64_t kernel_first = KERNEL_LOAD_ADDRESS / PMM_PAGE_SIZE;
            uint64_t kernel_last = kernel_end_addr / PMM_PAGE_SIZE;
            if ((kernel_end_addr % PMM_PAGE_SIZE) != 0u) {
                kernel_last++;
            }
            if (kernel_last > total_pages) {
                kernel_last = total_pages;
            }
            for (uint64_t page = kernel_first; page < kernel_last; page++) {
                bit_set(bitmap, page);
            }
        }
    }

    free_pages_count = 0u;
    used_pages_count = 0u;
    for (uint64_t page = 0; page < total_pages; page++) {
        if (bit_test(bitmap, page)) {
            used_pages_count++;
        } else {
            free_pages_count++;
        }
    }

    pmm_ready = true;
    return true;
}

void pmm_init(const struct fanstik_boot_info *info)
{
    uint64_t max_addr;
    uint64_t pages;
    uint64_t bytes;
    uint64_t required_size;
    uint64_t bitmap_start;

    pmm_ready = false;
    bitmap = 0;
    allocation_bitmap = 0;
    bitmap_size = 0u;
    total_pages = 0u;
    free_pages_count = 0u;
    used_pages_count = 0u;

    max_addr = memory_map_max_addr(info);
    if (max_addr == 0u) {
        return;
    }

    pages = max_addr / PMM_PAGE_SIZE;
    if ((max_addr % PMM_PAGE_SIZE) != 0u) {
        pages++;
    }
    bytes = pages / 8u + ((pages % 8u) != 0u ? 1u : 0u);
    required_size = align_up(bytes, PMM_PAGE_SIZE);
    if (required_size == 0u || required_size == UINT64_MAX ||
        required_size > UINT64_MAX / 2u) {
        return;
    }

    if (!find_bitmap_storage(info, required_size, &bitmap_start)) {
        return;
    }

    bitmap = (uint8_t *)(uintptr_t)bitmap_start;
    allocation_bitmap = (uint8_t *)(uintptr_t)(bitmap_start + required_size);
    bitmap_size = required_size;

    if (!pmm_init_core(info, true)) {
        bitmap = 0;
        allocation_bitmap = 0;
        bitmap_size = 0u;
        total_pages = 0u;
        free_pages_count = 0u;
        used_pages_count = 0u;
        return;
    }
}

void pmm_init_with_bitmap(const struct fanstik_boot_info *info,
                          uint8_t *bitmap_buf, uint64_t buf_size)
{
    pmm_ready = false;
    bitmap = 0;
    allocation_bitmap = 0;
    bitmap_size = 0u;
#if defined(__STDC_HOSTED__) && __STDC_HOSTED__
    if (bitmap_buf == 0 || buf_size == 0u ||
        buf_size > PMM_TEST_BITMAP_MAX_BYTES) {
        return;
    }
    bitmap = bitmap_buf;
    allocation_bitmap = test_allocation_bitmap;
    bitmap_size = buf_size;
    if (!pmm_init_core(info, false)) {
        bitmap = 0;
        allocation_bitmap = 0;
        bitmap_size = 0u;
    }
#else
    (void)info;
    (void)bitmap_buf;
    (void)buf_size;
#endif
}

void pmm_test_setup(uint8_t *bitmap_buf, uint64_t bitmap_buf_size,
                    uint64_t total_pages_count)
{
    pmm_ready = false;
    bitmap = 0;
    allocation_bitmap = 0;
    bitmap_size = 0u;
    total_pages = 0u;
    free_pages_count = 0u;
    used_pages_count = 0u;
#if defined(__STDC_HOSTED__) && __STDC_HOSTED__
    uint64_t required = total_pages_count / 8u +
                        ((total_pages_count % 8u) != 0u ? 1u : 0u);
    if (bitmap_buf == 0 || bitmap_buf_size < required ||
        bitmap_buf_size > PMM_TEST_BITMAP_MAX_BYTES) {
        return;
    }

    bitmap = bitmap_buf;
    allocation_bitmap = test_allocation_bitmap;
    bitmap_size = bitmap_buf_size;
    total_pages = total_pages_count;
    memset_bytes(bitmap, 0u, bitmap_size);
    memset_bytes(allocation_bitmap, 0u, bitmap_size);

    if (total_pages != 0u) {
        bit_set(bitmap, 0u);
        used_pages_count = 1u;
    }
    free_pages_count = total_pages - used_pages_count;
    pmm_ready = true;
#else
    (void)bitmap_buf;
    (void)bitmap_buf_size;
    (void)total_pages_count;
#endif
}

void pmm_test_reserve_page(uint64_t page)
{
#if defined(__STDC_HOSTED__) && __STDC_HOSTED__
    if (!pmm_ready || page == 0u || page >= total_pages) {
        return;
    }
    if (!bit_test(bitmap, page)) {
        bit_set(bitmap, page);
        free_pages_count--;
        used_pages_count++;
    }
    bit_clear(allocation_bitmap, page);
#else
    (void)page;
#endif
}

void *pmm_alloc(void)
{
    if (!pmm_ready) {
        return 0;
    }
    for (uint64_t page = 1u; page < total_pages; page++) {
        if (!bit_test(bitmap, page)) {
            bit_set(bitmap, page);
            bit_set(allocation_bitmap, page);
            free_pages_count--;
            used_pages_count++;
            return page_addr(page);
        }
    }
    return 0;
}

void *pmm_alloc_contiguous(uint64_t count)
{
    uint64_t start = 0u;
    uint64_t length = 0u;

    if (!pmm_ready || count == 0u || count >= total_pages) {
        return 0;
    }

    for (uint64_t page = 1u; page < total_pages; page++) {
        if (!bit_test(bitmap, page)) {
            if (length == 0u) {
                start = page;
            }
            length++;
            if (length == count) {
                for (uint64_t allocated = start; allocated < start + count; allocated++) {
                    bit_set(bitmap, allocated);
                    bit_set(allocation_bitmap, allocated);
                }
                free_pages_count -= count;
                used_pages_count += count;
                return page_addr(start);
            }
        } else {
            length = 0u;
        }
    }

    return 0;
}

void pmm_free(void *addr)
{
    uint64_t page;

    if (!pmm_ready || addr == 0 ||
        (((uint64_t)(uintptr_t)addr & (PMM_PAGE_SIZE - 1u)) != 0u)) {
        return;
    }

    page = (uint64_t)(uintptr_t)addr / PMM_PAGE_SIZE;
    if (page == 0u || page >= total_pages ||
        !bit_test(bitmap, page) || !bit_test(allocation_bitmap, page)) {
        return;
    }

    bit_clear(allocation_bitmap, page);
    bit_clear(bitmap, page);
    free_pages_count++;
    used_pages_count--;
}

bool pmm_is_initialized(void)
{
    return pmm_ready;
}

uint64_t pmm_total_pages(void)
{
    return pmm_ready ? total_pages : 0u;
}

uint64_t pmm_free_pages(void)
{
    return pmm_ready ? free_pages_count : 0u;
}

uint64_t pmm_used_pages(void)
{
    return pmm_ready ? used_pages_count : 0u;
}
