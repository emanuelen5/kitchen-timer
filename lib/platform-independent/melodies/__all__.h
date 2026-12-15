// Made by scripts/melody_source.py from the melody files. Do not edit: run
// that script instead (the melody editor does it when saving).

#include "beep.h"
#include "ten_beeps.h"
#include "volume_setting.h"
#include "saw.h"
#include "fur_elise.h"
#include "super_mario.h"
#include "last_christmas.h"
#include "timer_started.h"
#include "timer_stopped.h"
#include "timer_canceled.h"

// In the order of MelodyType
PROGMEM const Melody melodies[] = {
    {beep_notes, beep_beat_ms},
    {ten_beeps_notes, ten_beeps_beat_ms},
    {volume_setting_notes, volume_setting_beat_ms},
    {saw_notes, saw_beat_ms},
    {fur_elise_notes, fur_elise_beat_ms},
    {super_mario_notes, super_mario_beat_ms},
    {last_christmas_notes, last_christmas_beat_ms},
};

// In the order of OtherSound
PROGMEM const Melody sounds[] = {
    {timer_started_notes, timer_started_beat_ms},
    {timer_stopped_notes, timer_stopped_beat_ms},
    {timer_canceled_notes, timer_canceled_beat_ms},
};
