#ifndef FANSTIK_MM_HEAP_H
#define FANSTIK_MM_HEAP_H

#include <stddef.h>
#include <stdint.h>

void heap_init(void);
void *heap_alloc(size_t size);
void heap_free(void *ptr);
size_t heap_used(void);
size_t heap_total(void);

#endif /* FANSTIK_MM_HEAP_H */
