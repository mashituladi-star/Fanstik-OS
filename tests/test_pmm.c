#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <fanstik/boot_info.h>
#include <fanstik/mm/pmm.h>

uint8_t kernel_end[4096];

#define TEST_PAGE_SIZE 0x1000ull
#define EFI_CONVENTIONAL_MEMORY 7u

struct test_efi_memory_descriptor {
    uint32_t type;
    uint32_t pad;
    uint64_t physical_start;
    uint64_t virtual_start;
    uint64_t number_of_pages;
    uint64_t attribute;
};

int main(void)
{
    uint64_t total_pages = (256ull * 1024ull * 1024ull) / TEST_PAGE_SIZE;
    uint8_t bitmap_buf[8192];

    pmm_test_setup(bitmap_buf, sizeof(bitmap_buf), total_pages);
    assert(pmm_is_initialized());

    pmm_test_reserve_page(2u);
    assert(pmm_total_pages() == total_pages);
    assert(pmm_free_pages() == total_pages - 2u);
    assert(pmm_used_pages() == 2u);
    pmm_free((void *)(uintptr_t)(2u * TEST_PAGE_SIZE));
    assert(pmm_free_pages() == total_pages - 2u);
    assert(pmm_used_pages() == 2u);

    void *contiguous = pmm_alloc_contiguous(4u);
    assert(contiguous != 0);
    assert(((uintptr_t)contiguous & (TEST_PAGE_SIZE - 1u)) == 0u);
    assert(pmm_used_pages() == 6u);
    for (uint64_t i = 0; i < 4u; i++) {
        pmm_free((void *)((uintptr_t)contiguous + i * TEST_PAGE_SIZE));
    }
    assert(pmm_used_pages() == 2u);

    void *page1 = pmm_alloc();
    assert(page1 != 0);
    assert(((uintptr_t)page1 & (TEST_PAGE_SIZE - 1u)) == 0u);
    assert(pmm_free_pages() == total_pages - 3u);
    assert(pmm_used_pages() == 3u);

    pmm_free(page1);
    assert(pmm_free_pages() == total_pages - 2u);
    assert(pmm_used_pages() == 2u);

    void *pages[100];
    for (int i = 0; i < 100; i++) {
        pages[i] = pmm_alloc();
        assert(pages[i] != 0);
        assert(((uintptr_t)pages[i] & (TEST_PAGE_SIZE - 1u)) == 0u);
        for (int j = 0; j < i; j++) {
            assert(pages[i] != pages[j]);
        }
    }
    assert(pmm_free_pages() == total_pages - 102u);
    assert(pmm_used_pages() == 102u);

    for (int i = 0; i < 100; i++) {
        pmm_free(pages[i]);
    }
    assert(pmm_free_pages() == total_pages - 2u);
    assert(pmm_used_pages() == 2u);

    pmm_free(0);
    pmm_free(page1);
    pmm_free((void *)(uintptr_t)(2u * TEST_PAGE_SIZE));
    assert(pmm_free_pages() == total_pages - 2u);
    assert(pmm_used_pages() == 2u);

    /* A realistic memory map must keep firmware-reserved regions unavailable. */
    {
        struct test_efi_memory_descriptor descriptors[2];
        struct fanstik_boot_info info;
        uint8_t map_bitmap[TEST_PAGE_SIZE];

        memset(descriptors, 0, sizeof(descriptors));
        descriptors[0].type = EFI_CONVENTIONAL_MEMORY;
        descriptors[0].physical_start = 0u;
        descriptors[0].number_of_pages = 32u;
        descriptors[1].type = 0u; /* Reserved memory. */
        descriptors[1].physical_start = 32u * TEST_PAGE_SIZE;
        descriptors[1].number_of_pages = 2u;

        memset(&info, 0, sizeof(info));
        info.memory_map = (uint64_t)(uintptr_t)descriptors;
        info.memory_map_size = sizeof(descriptors);
        info.memory_descriptor_size = sizeof(descriptors[0]);

        pmm_init_with_bitmap(&info, map_bitmap, sizeof(map_bitmap));
        assert(pmm_is_initialized());
        void *allocated[31];

        assert(pmm_total_pages() == 34u);
        assert(pmm_used_pages() == 3u); /* Page zero plus two reserved pages. */

        for (uint64_t i = 0; i < 31u; i++) {
            allocated[i] = pmm_alloc();
            assert(allocated[i] != 0);
        }
        assert(pmm_alloc() == 0);
        assert(pmm_used_pages() == 34u);
        assert(pmm_free_pages() == 0u);

        /* The allocator must ignore attempts to free firmware-reserved pages. */
        pmm_free((void *)(uintptr_t)(32u * TEST_PAGE_SIZE));
        assert(pmm_used_pages() == 34u);
        assert(pmm_free_pages() == 0u);

        for (uint64_t i = 0; i < 31u; i++) {
            pmm_free(allocated[i]);
        }
        assert(pmm_used_pages() == 3u);
        assert(pmm_free_pages() == 31u);

        /* Reserved pages remain occupied even after all owned pages are freed. */
        pmm_free((void *)(uintptr_t)(32u * TEST_PAGE_SIZE));
        assert(pmm_used_pages() == 3u);
        assert(pmm_free_pages() == 31u);
    }

    puts("pmm tests: all checks passed");
    return 0;
}
