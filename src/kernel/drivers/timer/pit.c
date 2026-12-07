#include "pit.h"

#include <arch/i686/io.h>
#include <arch/i686/irq.h>

#define PIT_CHANNEL0 0x40
#define PIT_COMMAND  0x43

#define PIT_FREQUENCY 1193182

static volatile uint32_t g_Ticks = 0;

static void PIT_Handler(Registers* regs) {
    g_Ticks++;
}

void PIT_Initialize(uint32_t frequency) {
    if (frequency == 0)
        return;

    uint32_t divisor = PIT_FREQUENCY / frequency;

    // Configure channel 0
    // Channel 0, lobyte/hibyte, square wave mode
    i686_outb(PIT_COMMAND, 0x36);

    i686_outb(PIT_CHANNEL0, divisor & 0xFF);
    i686_outb(PIT_CHANNEL0, (divisor >> 8) & 0xFF);

    i686_IRQ_RegisterHandler(0, PIT_Handler);
}

uint32_t PIT_GetTicks() {
    return g_Ticks;
}