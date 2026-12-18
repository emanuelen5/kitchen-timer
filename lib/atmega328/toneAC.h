/* ---------------------------------------------------------------------------
toneAC Library

AUTHOR/LICENSE:
Created by Tim Eckel - tim@leethost.com
Copyright 2019 License: GNU GPL v3 http://www.gnu.org/licenses/gpl-3.0.html
--------------------------------------------------------------------------- */

#ifndef toneAC_h
#define toneAC_h

#include <stdint.h>
#include <avr/io.h>
#include "util.h"

#define NOTONEAC 0

// Timer1 settings for one tone. Working them out takes over a millisecond at
// 1 MHz (32-bit divisions), while applying them is a handful of register
// writes, so the two steps are kept apart.
//
// A tone is phase and frequency correct PWM with ICR1 as the top of the
// counter (mode 8), on OC1B (PB2, the buzzer) and inverted on OC1A (PB1), for
// a buzzer between the two pins. A new tone starts when the period that plays
// ends, so changing from one tone to the next never cuts a period short. That
// lets a timer interrupt switch between the tones of a chord.
struct tone_registers_t
{
    uint16_t top;   // Top of the counter (ICR1), sets the pitch. 0 means silence
    uint16_t duty;  // OCR1A and OCR1B, sets the volume
    uint8_t tccr1a; // Output mode
    uint8_t tccr1b; // Waveform mode and prescaler
};

void toneAC(unsigned long frequency = NOTONEAC, uint8_t volume = 10);
void noToneAC();
tone_registers_t toneAC_registers(unsigned long frequency, uint8_t volume);

// The top for TIMER1_OVF_vect to write
extern volatile uint16_t next_tone_top;

// Changes the pitch and volume of the tone that plays, when its period ends.
// The timer takes OCR1A and OCR1B over from their buffers at BOTTOM, but ICR1
// has no buffer, so TIMER1_OVF_vect writes it just after BOTTOM. Should the
// period end just among these writes, that one period plays the new volume
// with the old pitch, or the other way round: a few cycles out of over 200.
static inline __attribute__((always_inline)) void set_tone_top_and_duty(uint16_t top, uint16_t duty)
{
    TIFR1 = bit(TOV1); // Clears the flag of an earlier BOTTOM
    OCR1A = duty;
    OCR1B = duty;
    next_tone_top = top;
    TIMSK1 |= bit(TOIE1);
}

// Fast enough to run in an interrupt. Must not race with other code that
// writes the 16-bit Timer1 registers, since they share the TEMP register.
static inline __attribute__((always_inline)) void apply_tone_registers(const volatile tone_registers_t &registers)
{
    const uint16_t top = registers.top;
    const uint8_t tccr1a = registers.tccr1a;
    const uint8_t tccr1b = registers.tccr1b;
    const bool is_silence = top == 0;
    const bool is_playing = TCCR1A == tccr1a && TCCR1B == tccr1b;
    if (is_silence || !is_playing)
        TIMSK1 &= ~bit(TOIE1); // A top for a tone before it, if any, no longer
    if (is_silence)
    {
        TCCR1B = tccr1b;
        TCCR1A = tccr1a;
        return;
    }
    const uint16_t duty = registers.duty;
    if (is_playing)
    {
        set_tone_top_and_duty(top, duty);
        return;
    }

    // Start a period from BOTTOM. Stopped and in normal mode, OCR1A and OCR1B
    // are written directly rather than to their buffers.
    TCCR1B = 0;
    TCCR1A = 0;
    OCR1A = duty;
    OCR1B = duty;
    ICR1 = top;
    TCNT1 = 0;
    const uint8_t clock_select = bit(CS12) | bit(CS11) | bit(CS10);
    TCCR1B = tccr1b & ~clock_select;
    TCCR1A = tccr1a;
    // Into the buffers too, or BOTTOM would bring back what they had
    OCR1A = duty;
    OCR1B = duty;
    TCCR1B = tccr1b;
}

#endif
