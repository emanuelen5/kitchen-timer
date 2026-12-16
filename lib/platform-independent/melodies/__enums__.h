// Made by scripts/melody_source.py from __order__.json. Do not edit: change
// that file and run the script instead (the melody editor does it when
// saving).
#pragma once

// The melodies to choose from. The device saves the chosen ones by their
// positions here.
enum MelodyType
{
    beep,
    ten_beeps,
    volume_setting,
    saw,
    fur_elise,
    super_mario,
    last_christmas,
    melody_count,
};

// Short sounds that confirm an action. Kept apart from MelodyType so that
// they won't show up in the list of selectable melodies.
enum OtherSound
{
    timer_started,
    timer_stopped,
    timer_canceled,
    sound_count,
};
