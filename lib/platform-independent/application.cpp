#include "application.h"
#include "melody.h"
#include "settings.h"
#include "settings_menu.h"
#include <stdio.h>
#include "battery_measure.h"

// Prototypes for functions defined in platform-specific files
void minimize_battery_voltage_jitter(void);
uint16_t battery_centivolts(void);
uint16_t millis(void);
void save_byte_setting(uint8_t setting, eeprom_address address);
void max72xx_set_intensity(uint8_t intensity_level);
constexpr uint8_t max72xx_max_brightness = 10;

// Should be called while the display is off, so that the battery is close to
// its resting voltage
static void check_battery_voltage(application_t *app)
{
    battery_measurement_t measurement;
    init_battery_measurement(&measurement);
    while (!battery_measurement_is_complete(&measurement))
        add_battery_measurement(&measurement, battery_centivolts());

    app->showing_low_battery_warning = get_average_battery_voltage(&measurement) < LOW_BATTERY_CENTIVOLTS;
    app->millis_of_low_battery_warning = millis();
}

void init_application(application_t *app)
{
    app->current_view = ACTIVE_TIMER_VIEW;
    app->timer_transitions.init(app->timer_transition_buffer, app->timer_transition_buffer_size);
    app->frame_in_progress = false;

    for (int8_t i = 0; i < MAX_TIMERS; i++)
    {
        app->state_machines[i].init(&app->timer_transitions, i);
    }

    uint8_t last_brightness_setting;
    load_byte_setting(&last_brightness_setting, EEPROM_BRIGHTNESS_ADDR);
    app->brightness = last_brightness_setting > max72xx_max_brightness ? max72xx_max_brightness : last_brightness_setting;

    uint8_t last_volume_setting;
    load_byte_setting(&last_volume_setting, EEPROM_VOLUME_ADDR);
    app->buzzer.set_volume(last_volume_setting);

    uint8_t last_melody_setting;
    load_byte_setting(&last_melody_setting, EEPROM_MELODY_ADDR);
    bool melody_in_eeprom_is_invalid = last_melody_setting >= (uint8_t)melody_count;
    if (melody_in_eeprom_is_invalid)
    {
        app->selected_melody = ten_beeps;
    }
    else
    {
        app->selected_melody = (MelodyType)last_melody_setting;
    }

    app->power_save.init(&app->brightness);

    app->current_active_sm = 0;
    app->state_machines[0].set_state(SET_TIME);

    init_settings_menu(&app->settings_menu);
    init_battery_measurement(&app->battery_measurement);
    check_battery_voltage(app);
}

static bool any_timer_has_state(application_t *app, state_t state)
{
    for (int i = 0; i < MAX_TIMERS; i++)
    {
        if (app->state_machines[i].state == state)
            return true;
    }
    return false;
}

void application_process_timer_transitions(application_t *app)
{
    TimerTransition transition;
    uint8_t first_new_ringing = MAX_TIMERS;
    bool stopped_ringing = false;
    bool started = false;

    while (app->timer_transitions.pop(transition))
    {
        if (transition.to == RINGING &&
            app->state_machines[transition.timer_index].state == RINGING &&
            transition.timer_index < first_new_ringing)
            first_new_ringing = transition.timer_index;
        if (transition.from == RINGING)
            stopped_ringing = true;
        if (transition.to == RUNNING)
            started = true;
    }

    if (first_new_ringing < MAX_TIMERS)
    {
        app->current_active_sm = first_new_ringing;
        app->buzzer.start_melody(app->selected_melody);
        app->power_save.handle_event(activity);
    }
    else if (stopped_ringing && !any_timer_has_state(app, RINGING))
    {
        app->buzzer.stop();
    }
    else if (stopped_ringing && app->state_machines[app->current_active_sm].state != RINGING)
    {
        for (uint8_t index = 0; index < MAX_TIMERS; index++)
        {
            if (app->state_machines[index].state == RINGING)
            {
                app->current_active_sm = index;
                break;
            }
        }
    }

    if (started && !any_timer_has_state(app, RINGING))
        app->buzzer.start_melody(get_other_sound(timer_started), 0);
}

void service_application(application_t *app)
{
    application_process_timer_transitions(app);
    for (uint8_t i = 0; i < MAX_TIMERS; i++)
        app->state_machines[i].service();

    application_process_timer_transitions(app);

    app->buzzer.service();
    if (app->current_view == SNAKE_VIEW)
    {
        service_snake_game(&app->snake_game, millis());
    }

    if (app->current_view == BATTERY_CHARGE_VIEW && !battery_measurement_is_complete(&app->battery_measurement))
    {
        uint8_t brightness = app->brightness;
        minimize_battery_voltage_jitter();
        add_battery_measurement(&app->battery_measurement, battery_centivolts());
        max72xx_set_intensity(brightness);
    }

    if (app->showing_low_battery_warning)
    {
        uint16_t time_since_low_battery_warning = millis() - app->millis_of_low_battery_warning;
        if (time_since_low_battery_warning >= LOW_BATTERY_WARNING_DURATION)
        {
            app->showing_low_battery_warning = false;
        }
    }

}

static void select_previous_state_machine(application_t *app)
{
    const uint8_t first_sm = 0;
    for (int8_t i = app->current_active_sm - 1; i >= first_sm; i--)
    {
        if (!app->state_machines[i].is_idle())
        {
            app->current_active_sm = i;
            break;
        }
    }
}

static void select_next_state_machine(application_t *app)
{
    const uint8_t last_sm = MAX_TIMERS - 1;
    for (uint8_t i = app->current_active_sm + 1; i <= last_sm; i++)
    {
        if (!app->state_machines[i].is_idle())
        {
            app->current_active_sm = i;
            break;
        }
    }
}

static void pass_event_to_all_state_machines(application_t *app, event_t event)
{
    for (int8_t i = 0; i < MAX_TIMERS; i++)
        app->state_machines[i].handle_event(event);
}

static void try_to_open_new_timer(application_t *app)
{
    for (int i = 0; i < MAX_TIMERS; i++)
    {
        if (app->state_machines[i].is_idle())
        {
            app->current_active_sm = i;
            app->state_machines[i].set_state(SET_TIME);
            return;
        }
    }
}

void init_settings_menu(settings_menu_t *settings_menu)
{
    settings_menu->current_menu_position = BRIGHTNESS;
}

static void next_settings_menu_option(settings_menu_t *settings_menu)
{
    if (settings_menu->current_menu_position < (settings_t)(SETTINGS_COUNT - 1))
    {
        settings_menu->current_menu_position = (settings_t)(settings_menu->current_menu_position + 1);
    }
}

static void previous_setting_menu_option(settings_menu_t *settings_menu)
{
    if (settings_menu->current_menu_position > BRIGHTNESS)
    {
        settings_menu->current_menu_position = (settings_t)(settings_menu->current_menu_position - 1);
    }
}

static void going_back_to_setting_menu_from_submenu(application_t *app, settings_menu_t *settings_menu)
{
    settings_menu->current_menu_position = settings_menu->selected_setting;
    app->current_view = SETTINGS_MENU_VIEW;
}

static void settings_menu_event_handling(application_t *app, event_t event)
{
    settings_menu_t *settings_menu = &app->settings_menu;
    switch (event)
    {
    case CW_ROTATION:
    case CW_ROTATION_FAST:
        next_settings_menu_option(settings_menu);
        break;

    case CCW_ROTATION:
    case CCW_ROTATION_FAST:
        previous_setting_menu_option(settings_menu);
        break;

    case SINGLE_PRESS:
        settings_menu->selected_setting = settings_menu->current_menu_position;
        switch (settings_menu->selected_setting)
        {
        case BACK:
            app->current_view = ACTIVE_TIMER_VIEW;
            break;

        case BRIGHTNESS:
            app->current_view = BRIGHTNESS_SETTING_VIEW;
            break;

        case VOLUME:
            app->current_view = VOLUME_SETTING_VIEW;
            break;

        case BATTERY_V:
            app->current_view = BATTERY_CHARGE_VIEW;
            init_battery_measurement(&app->battery_measurement);
            break;

        case MELODY:
            app->current_view = MELODY_SELECT_VIEW;
            break;

        case SNAKE:
            snake_restart(&app->snake_game, millis());
            app->current_view = SNAKE_VIEW;
            break;

        default:
            break;
        }
        break;

    case LONG_PRESS:
        app->current_view = ACTIVE_TIMER_VIEW;

    default:
        break;
    }
}

void brightness_setting_event_handling(application_t *app, event_t event)
{
    switch (event)
    {
    case CW_ROTATION:
    case CW_ROTATION_FAST:
        if (app->brightness < max72xx_max_brightness)
            app->brightness++;
        max72xx_set_intensity(app->brightness);
        break;

    case CCW_ROTATION:
    case CCW_ROTATION_FAST:
        if (app->brightness > 0)
            app->brightness--;
        max72xx_set_intensity(app->brightness);
        break;

    case SINGLE_PRESS:
        save_byte_setting(app->brightness, EEPROM_BRIGHTNESS_ADDR);
        going_back_to_setting_menu_from_submenu(app, &app->settings_menu);
        break;

    default:
        break;
    }
}

void volume_setting_event_handling(application_t *app, event_t event)
{
    uint8_t volume = app->buzzer.get_volume();

    switch (event)
    {
    case CW_ROTATION:
    case CW_ROTATION_FAST:
        volume += 1;
        app->buzzer.set_volume(volume);
        app->buzzer.start_melody(volume_setting, 0);
        break;

    case CCW_ROTATION:
    case CCW_ROTATION_FAST:
        if (volume > 0)
        {
            volume -= 1;
            app->buzzer.set_volume(volume);
            app->buzzer.start_melody(volume_setting, 0);
        }
        break;

    case SINGLE_PRESS:
        save_byte_setting(app->buzzer.get_volume(), EEPROM_VOLUME_ADDR);
        going_back_to_setting_menu_from_submenu(app, &app->settings_menu);
        break;

    default:
        break;
    }
}

void handle_battery_event(application_t *app, event_t event)
{
    switch (event)
    {
    case SINGLE_PRESS:
        going_back_to_setting_menu_from_submenu(app, &app->settings_menu);
        break;

    default:
        break;
    }
}

void melody_setting_event_handling(application_t *app, event_t event)
{
    uint8_t max_melody_count = (uint8_t)melody_count;
    uint8_t selected_index = (uint8_t)app->selected_melody;

    switch (event)
    {
    case CW_ROTATION:
    case CW_ROTATION_FAST:
        selected_index = (selected_index + 1) % max_melody_count;
        app->selected_melody = (MelodyType)selected_index;
        app->buzzer.start_melody(app->selected_melody, 0);
        break;

    case CCW_ROTATION:
    case CCW_ROTATION_FAST:
        selected_index = (selected_index + max_melody_count - 1) % max_melody_count; // negative modulo 1 does not seem to work.
        app->selected_melody = (MelodyType)selected_index;
        app->buzzer.start_melody(app->selected_melody, 0);
        break;

    case SINGLE_PRESS:
        app->buzzer.stop();
        save_byte_setting((uint8_t)app->selected_melody, EEPROM_MELODY_ADDR);
        going_back_to_setting_menu_from_submenu(app, &app->settings_menu);
        break;

    default:
        break;
    }
}

static void snake_view_event_handling(application_t *app, event_t event)
{
    switch (app->snake_game.status)
    {
    case SNAKE_RUNNING:
        switch (event)
        {
        case CW_ROTATION:
        case CW_ROTATION_FAST:
            snake_turn_right(&app->snake_game);
            break;

        case CCW_ROTATION:
        case CCW_ROTATION_FAST:
            snake_turn_left(&app->snake_game);
            break;

        case SINGLE_PRESS:
            app->snake_game.status = SNAKE_PAUSED;
            break;

        case LONG_PRESS:
            going_back_to_setting_menu_from_submenu(app, &app->settings_menu);
            break;

        default:
            break;
        }
        break;

    case SNAKE_PAUSED:
    {
        switch (event)
        {
        case SINGLE_PRESS:
            app->snake_game.status = SNAKE_RUNNING;
            break;

        case LONG_PRESS:
            going_back_to_setting_menu_from_submenu(app, &app->settings_menu);
            break;

        default:
            break;
        }
    }
    break;

    case SNAKE_GAME_OVER:
    case SNAKE_WON:
        switch (event)
        {
        case SINGLE_PRESS:
            snake_restart(&app->snake_game, millis());
            break;

        case LONG_PRESS:
            going_back_to_setting_menu_from_submenu(app, &app->settings_menu);
            break;

        default:
            break;
        }

        break;

    default:
        break;
    }
}

void application_handle_event(application_t *app, event_t event)
{
    application_process_timer_transitions(app);
    state_machine_t *active_sm = &app->state_machines[app->current_active_sm];

    if (is_interactive_event(event))
    {
        // The first event after sleeping only wakes the device up, so that e.g.
        // the press that wakes it doesn't also start the timer
        const bool is_waking_up = app->power_save.is_asleep();
        if (is_waking_up)
        {
            // Measure before the display is turned on and loads the battery
            check_battery_voltage(app);
            app->power_save.handle_event(PowerSaveEvent::activity);
            return;
        }

        app->showing_low_battery_warning = false;
        app->power_save.handle_event(PowerSaveEvent::activity);
    }

    if (event == SECOND_TICK)
    {
        pass_event_to_all_state_machines(app, event);
        if (any_timer_has_state(app, RINGING))
            app->power_save.handle_event(PowerSaveEvent::activity);
        else if (!any_timer_has_state(app, RUNNING))
            app->power_save.handle_event(PowerSaveEvent::nothing_running_last_second);
        else
            app->power_save.handle_event(PowerSaveEvent::no_activity_last_second);
    }
    else
    {
        switch (app->current_view)
        {
        case ACTIVE_TIMER_VIEW:
            if (event == DOUBLE_PRESS && !active_sm->is_idle() && active_sm->state != RINGING)
            {
                try_to_open_new_timer(app);
            }
            else if (event == DOUBLE_PRESS && active_sm->is_idle())
            {
                app->settings_menu.current_menu_position = BRIGHTNESS;
                app->current_view = SETTINGS_MENU_VIEW;
            }
            else if (event == CW_PRESSED_ROTATION)
            {
                select_next_state_machine(app);
            }
            else if (event == CCW_PRESSED_ROTATION)
            {
                select_previous_state_machine(app);
            }
            else
            {
                active_sm->handle_event(event);
            }
            break;

        case SETTINGS_MENU_VIEW:
            settings_menu_event_handling(app, event);
            break;

        case BRIGHTNESS_SETTING_VIEW:
            brightness_setting_event_handling(app, event);
            break;

        case VOLUME_SETTING_VIEW:
            volume_setting_event_handling(app, event);
            break;

        case BATTERY_CHARGE_VIEW:
            handle_battery_event(app, event);
            break;

        case MELODY_SELECT_VIEW:
            melody_setting_event_handling(app, event);
            break;

        case SNAKE_VIEW:
            snake_view_event_handling(app, event);
            break;

        default:
            // Do nothing
            break;
        }
    }
    application_process_timer_transitions(app);
}
