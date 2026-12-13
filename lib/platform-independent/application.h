#ifndef LIB_APPLICTION_H
#define LIB_APPLICTION_H

#include <stdint.h>
#include "config.h"
#include "events.h"
#include "state-machine.h"
#include "settings_menu.h"
#include "buzzer.h"
#include "power-save.h"
#include "battery_measure.h"
#include "snake.h"

typedef enum {
    ACTIVE_TIMER_VIEW,
    SETTINGS_MENU_VIEW,
    BRIGHTNESS_SETTING_VIEW,
    VOLUME_SETTING_VIEW,
    BATTERY_CHARGE_VIEW,
    MELODY_SELECT_VIEW,
    SNAKE_VIEW,
    VIEW_COUNT
} application_view_t;

struct application_t
{
    application_view_t current_view;
    state_machine_t state_machines[MAX_TIMERS];
    static constexpr uint8_t timer_transition_buffer_size = MAX_TIMERS + 1;
    TimerTransition timer_transition_buffer[timer_transition_buffer_size];
    TimerTransitionQueue timer_transitions;
    uint8_t current_active_sm;
    settings_menu_t settings_menu;
    Buzzer buzzer;
    PowerSave power_save;
    uint8_t brightness; // [0, 0xf]
    MelodyType selected_melody;
    battery_measurement_t battery_measurement;
    bool showing_low_battery_warning;
    uint16_t millis_of_low_battery_warning;
    snake_game_t snake_game;
    bool frame_in_progress;
};

void init_application(application_t* app);
void application_handle_event(application_t* app, event_t event);
void application_process_timer_transitions(application_t* app);
void service_application(application_t* app);

#endif // LIB_APPLICTION_H
