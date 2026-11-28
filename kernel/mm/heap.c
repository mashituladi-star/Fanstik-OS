#include <fanstik/mm/heap.h>
#include <fanstik/mm/pmm.h>
#include <fanstik/mm/vmm.h>
#include <stdint.h>

#define HEAP_MAGIC 0x46414E5348454150ull /* "FSHEAP" */
/* Page-granular allocator. Each allocation owns a contiguous run of
 * identity-mapped pages; small allocations may waste the remaining bytes. */
struct heap_header {
    uint64_t magic;
    uint64_t size;
    struct heap_header *next;
};

static struct heap_header *heap_list = 0;
static size_t heap_total_bytes = 0;
static size_t heap_used_bytes = 0;

void heap_init(void)
{
    heap_list = 0;
    heap_total_bytes = 0;
    heap_used_bytes = 0;
}

void *heap_alloc(size_t size)
{
    if (size == 0) {
        return 0;
    }

    if ((uint64_t)size > UINT64_MAX - sizeof(struct heap_header) -
                         (VMM_PAGE_SIZE - 1u)) {
        return 0;
    }
    uint64_t bytes_needed = (uint64_t)size + sizeof(struct heap_header);
    uint64_t pages_needed = (bytes_needed + VMM_PAGE_SIZE - 1ull) /
                            VMM_PAGE_SIZE;

    void *first_page = vmm_alloc_pages(pages_needed);
    if (first_page == 0) {
        return 0;
    }

    struct heap_header *hdr = (struct heap_header *)first_page;
    hdr->magic = HEAP_MAGIC;
    hdr->size = pages_needed * VMM_PAGE_SIZE;
    hdr->next = heap_list;
    heap_list = hdr;

    heap_total_bytes += hdr->size;
    heap_used_bytes += hdr->size;

    /* Return memory after the header. */
    return (void *)(hdr + 1);
}

void heap_free(void *ptr)
{
    if (ptr == 0) {
        return;
    }

    /* Validate by membership before dereferencing caller-provided memory. */
    struct heap_header *hdr = heap_list;
    struct heap_header *previous = 0;
    while (hdr != 0 && (void *)(hdr + 1) != ptr) {
        previous = hdr;
        hdr = hdr->next;
    }
    if (hdr == 0 || hdr->magic != HEAP_MAGIC) {
        return;
    }

    if (previous == 0) {
        heap_list = hdr->next;
    } else {
        previous->next = hdr->next;
    }

    heap_total_bytes -= hdr->size;
    heap_used_bytes -= hdr->size;

    uint64_t pages = hdr->size / VMM_PAGE_SIZE;
    vmm_free_pages((void *)hdr, pages);
}

size_t heap_used(void)
{
    return heap_used_bytes;
}

size_t heap_total(void)
{
    return heap_total_bytes;
}
