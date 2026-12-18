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
//
// A chord has a second tone. The buzzer plays one tone at a time, so the
// interrupt plays a chord as an arpeggio: it switches between the two tones
// every ARPEGGIO_MS, starting with the first (the highest).

// Much shorter, and each tone lasts only a few periods: the chord then sounds
// like another, lower note. The melody editor plays chords the same way.
#define ARPEGGIO_MS 20

// Timer1 takes a new tone over when the period that plays ends, so a switch
// must come after the longest period (NoteA3, 4.5 ms) for the one before it to
// have started
static_assert(ARPEGGIO_MS * 220UL > 1000, "A switch of the arpeggio could come before the previous one has started");

struct scheduled_tone_t
{
    tone_registers_t registers; // The only tone, or the first of a chord
    uint16_t chord_top;         // The other tone of a chord (see tone_registers_t). 0 for no chord
    uint16_t chord_duty;
    uint16_t due_at; // millis() value when the tone should start
};

// The chord that plays, which only the interrupt changes (but for
// cancel_scheduled_tone(), with interrupts off)
struct arpeggio_t
{
    bool is_playing;
    uint8_t tone;            // 0 or 1: the one of top and duty that plays
    uint16_t top[2];
    uint16_t duty[2];
    uint16_t next_switch_at; // millis()
};

extern volatile scheduled_tone_t scheduled_tone;
extern volatile bool scheduled_tone_is_ready;
extern arpeggio_t arpeggio;

// Main loop side. A chord_frequency of 0 (NotePause) is no chord.
bool tone_is_scheduled(void);
void schedule_tone(uint16_t due_at, uint16_t frequency, uint16_t chord_frequency, uint8_t volume);
void cancel_scheduled_tone(void); // Also silences the buzzer right away

// Called from the 1 ms timer interrupt, after millis() has been incremented:
// whether change_tone_if_due() may have something to do. It runs on every
// tick, so it is only a quick look, which may say yes when the mailbox is not
// ready or the switch time is stale. schedule_tone() never leaves a due time
// in the past, so that looking for the exact millisecond is enough.
static inline __attribute__((always_inline)) bool tone_may_change(uint16_t now)
{
    return now == scheduled_tone.due_at || now == arpeggio.next_switch_at;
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
        const uint16_t chord_top = scheduled_tone.chord_top;
        arpeggio.is_playing = chord_top != 0;
        if (arpeggio.is_playing)
        {
            arpeggio.tone = 0;
            arpeggio.top[0] = scheduled_tone.registers.top;
            arpeggio.duty[0] = scheduled_tone.registers.duty;
            arpeggio.top[1] = chord_top;
            arpeggio.duty[1] = scheduled_tone.chord_duty;
            // From the due time rather than now, which may be later
            arpeggio.next_switch_at = scheduled_tone.due_at + ARPEGGIO_MS;
        }
        scheduled_tone_is_ready = false;
        return;
    }

    const bool switch_is_due = arpeggio.is_playing && (int16_t)(now - arpeggio.next_switch_at) >= 0;
    if (switch_is_due)
    {
        const uint8_t next = arpeggio.tone ^ 1;
        arpeggio.tone = next;
        set_tone_top_and_duty(arpeggio.top[next], arpeggio.duty[next]);
        arpeggio.next_switch_at += ARPEGGIO_MS;
    }
}

#endif // LIB_SCHEDULED_TONE_H
