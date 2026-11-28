#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#include <fanstik/mm/heap.h>
#include <fanstik/mm/vmm.h>

static uint8_t arena[16 * VMM_PAGE_SIZE] __attribute__((aligned(4096)));
static uint64_t next_page;
static uint64_t alloc_count;

void *vmm_alloc_pages(uint64_t count)
{
    if (count == 0 || next_page + count > 16) {
        return 0;
    }
    void *result = &arena[next_page * VMM_PAGE_SIZE];
    next_page += count;
    alloc_count += count;
    return result;
}

void vmm_free_pages(void *address, uint64_t count)
{
    (void)address;
    alloc_count -= count;
}

int main(void)
{
    heap_init();
    assert(heap_used() == 0 && heap_total() == 0);
    assert(heap_alloc(0) == 0);

    void *a = heap_alloc(1);
    void *b = heap_alloc(VMM_PAGE_SIZE + 10);
    assert(a != 0 && b != 0 && a != b);
    assert(((uintptr_t)a & 7u) == 0);
    assert(heap_used() == 3 * VMM_PAGE_SIZE);
    assert(heap_total() == 3 * VMM_PAGE_SIZE);

    heap_free(a);
    assert(heap_used() == 2 * VMM_PAGE_SIZE);
    heap_free(a);
    assert(heap_used() == 2 * VMM_PAGE_SIZE);
    heap_free(b);
    assert(heap_used() == 0 && heap_total() == 0);
    assert(alloc_count == 0);
    assert(heap_alloc(SIZE_MAX) == 0);

    puts("heap tests: all checks passed");
    return 0;
}
