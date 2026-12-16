#ifndef SETTINGS_H
#define SETTINGS_H

#include <stdio.h>
#include <stdint.h>

/* 
IMPORTANT: eeprom addresses should not be moved to avoid
backward-compatibility issues
*/
enum eeprom_address
{
    EEPROM_BRIGHTNESS_ADDR = 0,
    EEPROM_VOLUME_ADDR = 1,
    // The MelodySet, a byte at a time. Older versions saved a single
    // MelodyType in byte 2 instead.
    EEPROM_RINGING_MELODIES_LOW_ADDR = 2,
    EEPROM_RINGING_MELODIES_HIGH_ADDR = 3,
};

void save_byte_setting(uint8_t setting, enum eeprom_address address);
void load_byte_setting(uint8_t *setting, enum eeprom_address address);

#endif
