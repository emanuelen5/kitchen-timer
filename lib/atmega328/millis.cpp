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

    // The tones change from the timer interrupts rather than from the main
    // loop, so that melodies keep their rhythm however long the main loop is
    // busy (e.g. rendering a frame). Only a quick look here, on every tick:
    // the work happens in TIMER0_COMPB_vect, so that the registers it needs
    // are saved only when there is something to do.
    if (tone_may_change(now))
        TIMSK0 = bit(OCIE0A) | bit(OCIE0B);
}

// Runs a quarter of a millisecond after TIMER0_COMPA_vect when that enables
// it. (Or right after: its flag is also set when it is off.)
ISR(TIMER0_COMPB_vect)
{
    TIMSK0 = bit(OCIE0A);
    change_tone_if_due(timer0_millis);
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
    OCR0B = timer0_ticks_in_a_ms / 4; // For TIMER0_COMPB_vect, after TIMER0_COMPA_vect has enabled it
    TIMSK0 = bit(OCIE0A); // Timer compare interrupt

    SREG = sreg;
}

void deinit_millis(void)
{
    TCCR0A = 0;
    TCCR0B = 0;
    TIMSK0 = 0;
}
