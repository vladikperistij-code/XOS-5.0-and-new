#ifndef TIMER_H
#define TIMER_H

void timer_init(void);
unsigned int timer_get_ticks(void);
void timer_delay_ms(unsigned int ms);

#endif
