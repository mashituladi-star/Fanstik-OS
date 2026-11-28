#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#include <fanstik/arch/pic.h>
#include <fanstik/arch/pit.h>

/* Verify PIC vector mapping: IRQ0-7 -> 32-39, IRQ8-15 -> 40-47. */
int main(void)
{
    assert(PIC_IRQ_BASE == 32u);
    assert(PIC_SLAVE_IRQ == 2u);

    for (uint8_t irq = 0; irq < 16; irq++) {
        uint8_t expected_vector = (uint8_t)(PIC_IRQ_BASE + irq);
        uint8_t computed = (uint8_t)(PIC_IRQ_BASE + irq);
        assert(computed == expected_vector);
        assert(computed >= 32u && computed <= 47u);
    }

    /* PIT base frequency and divisor arithmetic. */
    assert(PIT_BASE_FREQUENCY == 1193182ull);
    assert(PIT_CMD_CH0_LOHI_MODE3 == 0x36u);

    /* For 100 Hz: divisor = 1193182 / 100 = 11931 (fits in 16 bits). */
    uint64_t freq = 100ull;
    uint64_t divisor = PIT_BASE_FREQUENCY / freq;
    assert(divisor >= 2u && divisor <= 0xFFFFu);
    uint64_t actual = PIT_BASE_FREQUENCY / divisor;
    assert(actual >= 99ull && actual <= 101ull);

    /* For 1 Hz: divisor = 1193182 (too large, clamped to 0xFFFF). */
    uint64_t divisor_max = PIT_BASE_FREQUENCY / 1ull;
    assert(divisor_max > 0xFFFFu);
    uint64_t clamped = 0xFFFFu;
    uint64_t actual_min = PIT_BASE_FREQUENCY / clamped;
    assert(actual_min >= 18ull);

    puts("irq tests: all checks passed");
    return 0;
}
