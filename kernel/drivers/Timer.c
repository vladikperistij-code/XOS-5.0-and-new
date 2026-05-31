#include "Timer.h"
#include "IDT.h"

#define PIT_FREQUENCY 50
#define PIT_BASE_CLOCK 1193182

volatile unsigned int timer_ticks = 0;

void timer_init(void) {
    unsigned int divisor = PIT_BASE_CLOCK / PIT_FREQUENCY;
    outb(0x43, 0x36);
    outb(0x40, (uint8_t)(divisor & 0xFF));
    outb(0x40, (uint8_t)((divisor >> 8) & 0xFF));
}

unsigned int timer_get_ticks(void) {
    return timer_ticks;
}

void timer_delay_ms(unsigned int ms) {
    unsigned int start = timer_ticks;
    unsigned int target = ms / (1000 / PIT_FREQUENCY);
    while (timer_ticks - start < target);
}
