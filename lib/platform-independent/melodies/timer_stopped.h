#pragma once
#include "__init__.h"

constexpr uint16_t timer_stopped_beat_ms = BPM(188);

PROGMEM const Note timer_stopped_notes[] = {
    {NoteC8, 2},
    {NotePause, 2},
    {NoteC7, 2},
    end_of_melody,
};
