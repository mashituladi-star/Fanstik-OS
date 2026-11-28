#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#include <fanstik/mm/vmm.h>

int main(void)
{
    const uint64_t addresses[] = {
        0, 0x1000, 0x1fffff, 0x200000, 0x40000000,
        0x80000000, 0xffffffff
    };
    for (size_t i = 0; i < sizeof(addresses) / sizeof(addresses[0]); i++) {
        uint64_t address = addresses[i];
        assert(VMM_PML4_INDEX(address) == ((address >> 39) & 0x1ff));
        assert(VMM_PDPT_INDEX(address) == ((address >> 30) & 0x1ff));
        assert(VMM_PD_INDEX(address) == ((address >> 21) & 0x1ff));
        assert(VMM_PT_INDEX(address) == ((address >> 12) & 0x1ff));
    }
    assert(VMM_PT_INDEX(0x1000) == 1);
    assert(VMM_PD_INDEX(0x200000) == 1);
    assert(VMM_PDPT_INDEX(0x40000000) == 1);
    assert(VMM_PML4_INDEX(0x8000000000ull) == 1);
    puts("vmm tests: all checks passed");
    return 0;
}
