#pragma once
#include "__init__.h"

constexpr uint16_t timer_started_beat_ms = BPM(188);

PROGMEM const Note timer_started_notes[] = {
    {NoteC7, 1},
    {NoteC8, 2},
    end_of_melody,
};
