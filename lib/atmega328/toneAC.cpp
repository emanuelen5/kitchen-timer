/* ---------------------------------------------------------------------------
Created by Tim Eckel - teckel@leethost.com
Copyright 2019 License: GNU GPL v3 http://www.gnu.org/licenses/gpl-3.0.html
--------------------------------------------------------------------------- */

#include "toneAC.h"
#include <avr/io.h>
#include <avr/interrupt.h>

#include "util.h"

uint8_t _tAC_volume[] = {200, 100, 67, 50, 40, 33, 29, 22, 11, 2}; // Duty for linear volume control.

volatile uint16_t next_tone_top;

// Just after BOTTOM, when set_tone_top_and_duty() has changed the tone: the
// period that starts plays the new tone
ISR(TIMER1_OVF_vect)
{
    const uint16_t top = next_tone_top;
    ICR1 = top;
    if (TCNT1 > top)
        TCNT1 = top; // Counter over the top (this interrupt waited for another), put within range.
    TIMSK1 &= ~bit(TOIE1);
}

void toneAC(unsigned long frequency, uint8_t volume)
{
    if (frequency == NOTONEAC || volume == 0)
    {
        noToneAC();
        return;
    } // If frequency or volume are 0, turn off sound and return.

    const tone_registers_t registers = toneAC_registers(frequency, volume);
    DDRB |= bit(DDB1) | bit(DDB2); // Set timer 1 PWM pins to OUTPUT (because analogWrite does it too).

    // The 1 ms interrupt may also be writing Timer1 (see scheduled_tone.h)
    uint8_t sreg = SREG;
    cli();
    apply_tone_registers(registers);
    SREG = sreg;
}

tone_registers_t toneAC_registers(unsigned long frequency, uint8_t volume)
{
    if (frequency == NOTONEAC || volume == 0)
    {
        // Same timer settings as noToneAC()
        return {0, 0, bit(WGM10), bit(CS11)};
    }
    if (volume > 10)
        volume = 10; // Make sure volume is in range (1 to 10).

    uint8_t prescaler = bit(CS10);                 // Try using prescaler 1 first.
    unsigned long top = F_CPU / frequency / 2 - 1; // Calculate the top.
    if (top > 65535)
    {                          // If not in the range for prescaler 1, use prescaler 256 (122 Hz and lower @ 16 MHz).
        prescaler = bit(CS12); // Set the 256 prescaler bit.
        top = top / 256 - 1;   // Calculate the top using prescaler 256.
    }

    tone_registers_t registers;
    registers.top = top;
    registers.duty = top / _tAC_volume[volume - 1];           // Calculate the duty cycle (volume).
    registers.tccr1a = bit(COM1A1) | bit(COM1B1) | bit(COM1B0); // Inverted/non-inverted mode (AC).
    registers.tccr1b = bit(WGM13) | prescaler;                  // Set PWM, phase and frequency corrected (top=ICR1) and prescaler.
    return registers;
}

void noToneAC()
{
    TIMSK1 &= ~(bit(OCIE1A) | bit(TOIE1)); // Remove the timer interrupts.
    TCCR1B = bit(CS11);     // Default clock prescaler of 8.
    TCCR1A = bit(WGM10);    // Set to defaults so PWM can work like normal (PWM, phase corrected, 8bit).
    PORTB &= ~(bit(PORTB1) | bit(PORTB2));
}
