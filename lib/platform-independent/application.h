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
    MelodySet ringing_melodies;  // A ringing timer plays one of these, at random
    MelodyType melody_in_picker; // The one shown in MELODY_SELECT_VIEW
    battery_measurement_t battery_measurement;
    bool showing_low_battery_warning;
    uint16_t millis_of_low_battery_warning;
    snake_game_t snake_game;
    bool frame_in_progress;

    void init();
    void handle_event(event_t event);
    void process_timer_transitions();
    void service();

private:
    uint8_t inactive_selection_seconds;
    void check_battery_voltage();
    bool any_timer_has_state(state_t state);
    void select_previous_state_machine();
    void select_next_state_machine();
    void pass_event_to_all_state_machines(event_t event);
    void try_to_open_new_timer();
    void going_back_to_setting_menu_from_submenu();
    void settings_menu_event_handling(event_t event);
    void brightness_setting_event_handling(event_t event);
    void volume_setting_event_handling(event_t event);
    void handle_battery_event(event_t event);
    void melody_setting_event_handling(event_t event);
    void snake_view_event_handling(event_t event);
};

#endif // LIB_APPLICTION_H
