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

#define NOTONEAC 0

// Timer1 settings for one tone. Working them out takes over a millisecond at
// 1 MHz (32-bit divisions), while applying them is a handful of register
// writes, so the two steps are kept apart.
struct tone_registers_t
{
    uint16_t icr1;  // Top of the counter, sets the pitch. 0 means silence
    uint16_t ocr1;  // Duty cycle, sets the volume
    uint8_t tccr1a; // Output mode
    uint8_t tccr1b; // Waveform mode and prescaler
};

void toneAC(unsigned long frequency = NOTONEAC, uint8_t volume = 10);
void noToneAC();
tone_registers_t toneAC_registers(unsigned long frequency, uint8_t volume);

// Fast enough to run in an interrupt. Must not race with other code that
// writes the 16-bit Timer1 registers, since they share the TEMP register.
static inline __attribute__((always_inline)) void apply_tone_registers(const volatile tone_registers_t &registers)
{
    const uint16_t top = registers.icr1;
    const bool is_silence = top == 0;
    if (!is_silence)
    {
        ICR1 = top;
        if (TCNT1 > top)
            TCNT1 = top; // Counter over the top, put within range.
        const uint16_t duty = registers.ocr1;
        OCR1A = duty;
        OCR1B = duty;
    }
    TCCR1B = registers.tccr1b;
    TCCR1A = registers.tccr1a;
}

#endif
