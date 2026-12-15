#pragma once
#include "__init__.h"

constexpr uint16_t beep_beat_ms = BPM(188);

PROGMEM const Note beep_notes[] = {
    {NoteC8, 8},
    {NotePause, 8},
    end_of_melody,
};
