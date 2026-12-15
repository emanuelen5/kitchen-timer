#include "scheduled_tone.h"
#include <avr/io.h>
#include <avr/interrupt.h>
#include "util.h"

volatile scheduled_tone_t scheduled_tone = {};
volatile bool scheduled_tone_is_ready = false;

bool tone_is_scheduled(void)
{
    return scheduled_tone_is_ready;
}

void schedule_tone(uint16_t due_at, uint16_t frequency, uint8_t volume)
{
    // The slow part, done before touching the mailbox
    const tone_registers_t registers = toneAC_registers(frequency, volume);
    DDRB |= bit(DDB1) | bit(DDB2); // Timer1 PWM pins as outputs

    // The interrupt leaves the mailbox alone while it isn't ready, so it can
    // be filled without disabling interrupts. The fields are volatile, which
    // keeps the compiler from moving their writes past the ready flag.
    scheduled_tone_is_ready = false;
    scheduled_tone.registers.icr1 = registers.icr1;
    scheduled_tone.registers.ocr1 = registers.ocr1;
    scheduled_tone.registers.tccr1a = registers.tccr1a;
    scheduled_tone.registers.tccr1b = registers.tccr1b;
    scheduled_tone.due_at = due_at;
    scheduled_tone_is_ready = true;
}

void cancel_scheduled_tone(void)
{
    // Atomic, so that the interrupt can't start the tone in between, and so
    // that noToneAC()'s read-modify-write of PORTB can't lose the SPI chip
    // select that the SPI interrupt sets in the same port
    uint8_t sreg = SREG;
    cli();
    scheduled_tone_is_ready = false;
    noToneAC();
    SREG = sreg;
}
