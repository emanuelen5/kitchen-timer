#include <avr/io.h>
#include <avr/interrupt.h>
#include "util.h"
#include "scheduled_tone.h"

#if F_CPU != 1000000UL
#error The library can only handle a CPU frequency of 1MHz at the moment
#endif

static volatile uint16_t timer0_millis = 0;

ISR(TIMER0_COMPA_vect)
{
    const uint16_t now = timer0_millis + 1;
    timer0_millis = now;

    // Here rather than in the main loop, so that melodies keep their rhythm
    // however long the main loop is busy (e.g. rendering a frame)
    start_scheduled_tone_if_due(now);
}

uint16_t millis(void)
{
    uint16_t m;
    uint8_t oldSREG = SREG;

    // disable interrupts while we read timer0_millis or we might get an
    // inconsistent value (e.g. in the middle of a write to timer0_millis)
    cli();
    m = timer0_millis;
    SREG = oldSREG;

    return m;
}

void init_hw_millis(void)
{
    const uint8_t timer0_ticks_in_a_ms = 125;

    uint8_t sreg = SREG;
    cli();

    TCCR0A = bit(WGM01); // CTC mode (count up to OCR0A)
    TCCR0B = bit(CS01); // clk_IO / 8 prescaler
    OCR0A = timer0_ticks_in_a_ms - 1;
    TIMSK0 = bit(OCIE0A); // Timer compare interrupt

    SREG = sreg;
}

void deinit_millis(void)
{
    TCCR0A = 0;
    TCCR0B = 0;
    TIMSK0 = 0;
}
