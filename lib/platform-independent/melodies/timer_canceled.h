#pragma once
#include "__init__.h"

constexpr uint16_t timer_canceled_beat_ms = BPM(188);

PROGMEM const Note timer_canceled_notes[] = {
    {NoteC8, 1},
    {NotePause, 1},
    {NoteC8, 1},
    end_of_melody,
};
