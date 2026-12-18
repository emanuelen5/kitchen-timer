#ifndef LIB_SCHEDULED_TONE_H
#define LIB_SCHEDULED_TONE_H

#include <stdint.h>
#include "toneAC.h"

// A one-tone mailbox between the main loop and the 1 ms timer interrupt.
//
// The main loop does the slow part ahead of time (working out the Timer1
// settings of the next tone) and posts it here together with the millis()
// value when it should start. The interrupt then applies it on exactly that
// millisecond, so notes keep their timing however busy the main loop is.

struct scheduled_tone_t
{
    tone_registers_t registers;
    uint16_t due_at; // millis() value when the tone should start
};

extern volatile scheduled_tone_t scheduled_tone;
extern volatile bool scheduled_tone_is_ready;

// Main loop side
bool tone_is_scheduled(void);
void schedule_tone(uint16_t due_at, uint16_t frequency, uint8_t volume);
void cancel_scheduled_tone(void); // Also silences the buzzer right away

// Called from the 1 ms timer interrupt, after millis() has been incremented:
// whether change_tone_if_due() may have something to do. It runs on every
// tick, so it is only a quick look, which may say yes when the mailbox is not
// ready. schedule_tone() never leaves a due time in the past, so that looking
// for the exact millisecond is enough.
static inline __attribute__((always_inline)) bool tone_may_change(uint16_t now)
{
    return now == scheduled_tone.due_at;
}

// Called from a timer interrupt, when tone_may_change() has said so
static inline __attribute__((always_inline)) void change_tone_if_due(uint16_t now)
{
    // A signed difference, so that a time that has already passed also counts
    // as due, instead of waiting for millis() to wrap around to it
    const bool tone_is_due = (int16_t)(now - scheduled_tone.due_at) >= 0;
    if (tone_is_due && scheduled_tone_is_ready)
    {
        apply_tone_registers(scheduled_tone.registers);
        scheduled_tone_is_ready = false;
    }
}

#endif // LIB_SCHEDULED_TONE_H
