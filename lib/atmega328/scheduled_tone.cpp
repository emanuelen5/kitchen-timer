#include "scheduled_tone.h"
#include "millis.h"
#include <avr/io.h>
#include <avr/interrupt.h>
#include "util.h"

volatile scheduled_tone_t scheduled_tone = {};
volatile bool scheduled_tone_is_ready = false;
arpeggio_t arpeggio = {};

bool tone_is_scheduled(void)
{
    return scheduled_tone_is_ready;
}

void schedule_tone(uint16_t due_at, uint16_t frequency, uint16_t chord_frequency, uint8_t volume)
{
    // The slow part, done before touching the mailbox. With volume 0 both
    // are silence, so there is no chord either.
    const tone_registers_t registers = toneAC_registers(frequency, volume);
    const tone_registers_t chord = toneAC_registers(chord_frequency, volume);
    DDRB |= bit(DDB1) | bit(DDB2); // Timer1 PWM pins as outputs

    // The interrupt leaves the mailbox alone while it isn't ready, so it can
    // be filled without disabling interrupts. The fields are volatile, which
    // keeps the compiler from moving their writes past the ready flag.
    scheduled_tone_is_ready = false;
    scheduled_tone.registers.top = registers.top;
    scheduled_tone.registers.duty = registers.duty;
    scheduled_tone.registers.tccr1a = registers.tccr1a;
    scheduled_tone.registers.tccr1b = registers.tccr1b;
    scheduled_tone.chord_top = registers.top != 0 ? chord.top : 0;
    scheduled_tone.chord_duty = chord.duty;

    // The interrupt looks for the millisecond when the tone is due, so a due
    // time that has already passed (the main loop was late) becomes the next
    // millisecond. With interrupts off, so that it can't pass in between.
    uint8_t sreg = SREG;
    cli();
    const uint16_t now = millis();
    const bool has_passed = (int16_t)(now - due_at) >= 0;
    scheduled_tone.due_at = has_passed ? now + 1 : due_at;
    scheduled_tone_is_ready = true;
    SREG = sreg;
}

void cancel_scheduled_tone(void)
{
    // Atomic, so that the interrupt can't start the tone in between, and so
    // that noToneAC()'s read-modify-write of PORTB can't lose the SPI chip
    // select that the SPI interrupt sets in the same port
    uint8_t sreg = SREG;
    cli();
    scheduled_tone_is_ready = false;
    arpeggio.is_playing = false;
    noToneAC();
    SREG = sreg;
}
