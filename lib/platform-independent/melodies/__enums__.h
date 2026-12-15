// Made by scripts/melody_source.py from the melody files. Do not edit: run
// that script instead (the melody editor does it when saving). It keeps the
// order here, adds new melody files at the end of MelodyType and drops the
// names whose file is gone.
#pragma once

// The melodies to choose from. The device saves the chosen one by its
// position here.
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
