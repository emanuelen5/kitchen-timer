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
void application_t::check_battery_voltage()
{
    battery_measurement_t measurement;
    init_battery_measurement(&measurement);
    while (!battery_measurement_is_complete(&measurement))
        add_battery_measurement(&measurement, battery_centivolts());

    this->showing_low_battery_warning = get_average_battery_voltage(&measurement) < LOW_BATTERY_CENTIVOLTS;
    this->millis_of_low_battery_warning = millis();
}

// Unwritten EEPROM reads 0xff, so a set with a bit for a melody that doesn't
// exist was never saved. Older versions saved a single melody in the low byte
// and left the high byte unwritten, so what they saved isn't a valid set either.
static_assert(melody_count < 16, "An unwritten saved set must have a bit that is not a melody");
static MelodySet load_ringing_melodies(void)
{
    uint8_t low, high;
    load_byte_setting(&low, EEPROM_RINGING_MELODIES_LOW_ADDR);
    load_byte_setting(&high, EEPROM_RINGING_MELODIES_HIGH_ADDR);
    const MelodySet saved = (MelodySet)((MelodySet)high << 8 | low);
    const bool saved_set_is_valid = saved != 0 && (saved & ~all_melodies) == 0;
    return saved_set_is_valid ? saved : melody_set_of(ten_beeps);
}

static void save_ringing_melodies(MelodySet melodies)
{
    save_byte_setting((uint8_t)melodies, EEPROM_RINGING_MELODIES_LOW_ADDR);
    save_byte_setting((uint8_t)(melodies >> 8), EEPROM_RINGING_MELODIES_HIGH_ADDR);
}

void application_t::init()
{
    this->current_view = ACTIVE_TIMER_VIEW;
    this->timer_transitions.init(this->timer_transition_buffer, this->timer_transition_buffer_size);
    this->frame_in_progress = false;
    this->inactive_selection_seconds = 0;

    for (int8_t i = 0; i < MAX_TIMERS; i++)
    {
        this->state_machines[i].init(&this->timer_transitions, i);
    }

    uint8_t last_brightness_setting;
    load_byte_setting(&last_brightness_setting, EEPROM_BRIGHTNESS_ADDR);
    this->brightness = last_brightness_setting > max72xx_max_brightness ? max72xx_max_brightness : last_brightness_setting;

    uint8_t last_volume_setting;
    load_byte_setting(&last_volume_setting, EEPROM_VOLUME_ADDR);
    this->buzzer.set_volume(last_volume_setting);

    this->ringing_melodies = load_ringing_melodies();
    this->melody_in_picker = pick_melody(this->ringing_melodies, 0);

    this->power_save.init(&this->brightness);

    this->current_active_sm = 0;
    this->state_machines[0].set_state(SET_TIME);

    init_settings_menu(&this->settings_menu);
    init_battery_measurement(&this->battery_measurement);
    this->check_battery_voltage();
}

bool application_t::any_timer_has_state(state_t state)
{
    for (int i = 0; i < MAX_TIMERS; i++)
    {
        if (this->state_machines[i].state == state)
            return true;
    }
    return false;
}

void application_t::process_timer_transitions()
{
    TimerTransition transition;
    uint8_t first_new_ringing = MAX_TIMERS;
    bool stopped_ringing = false;
    bool started = false;

    while (this->timer_transitions.pop(transition))
    {
        if (transition.to == RINGING &&
            this->state_machines[transition.timer_index].state == RINGING &&
            transition.timer_index < first_new_ringing)
            first_new_ringing = transition.timer_index;
        if (transition.from == RINGING)
            stopped_ringing = true;
        if (transition.to == RUNNING)
            started = true;
    }

    if (first_new_ringing < MAX_TIMERS)
    {
        this->current_active_sm = first_new_ringing;
        // millis() depends on when, to the millisecond, the buttons were
        // pressed to set up the timer, so it is random enough
        this->buzzer.start_melody(pick_melody(this->ringing_melodies, millis()));
        this->power_save.handle_event(activity);
    }
    else if (stopped_ringing && !this->any_timer_has_state(RINGING))
    {
        this->buzzer.stop();
    }
    else if (stopped_ringing && this->state_machines[this->current_active_sm].state != RINGING)
    {
        for (uint8_t index = 0; index < MAX_TIMERS; index++)
        {
            if (this->state_machines[index].state == RINGING)
            {
                this->current_active_sm = index;
                break;
            }
        }
    }

    if (started && !this->any_timer_has_state(RINGING))
        this->buzzer.start_melody(get_other_sound(timer_started), 0);
}

void application_t::service()
{
    this->process_timer_transitions();
    for (uint8_t i = 0; i < MAX_TIMERS; i++)
        this->state_machines[i].service();

    this->process_timer_transitions();

    this->buzzer.service();
    if (this->current_view == SNAKE_VIEW)
    {
        service_snake_game(&this->snake_game, millis());
    }

    if (this->current_view == BATTERY_CHARGE_VIEW && !battery_measurement_is_complete(&this->battery_measurement))
    {
        uint8_t saved_brightness = this->brightness;
        minimize_battery_voltage_jitter();
        add_battery_measurement(&this->battery_measurement, battery_centivolts());
        max72xx_set_intensity(saved_brightness);
    }

    if (this->showing_low_battery_warning)
    {
        uint16_t time_since_low_battery_warning = millis() - this->millis_of_low_battery_warning;
        if (time_since_low_battery_warning >= LOW_BATTERY_WARNING_DURATION)
        {
            this->showing_low_battery_warning = false;
        }
    }

}

void application_t::select_previous_state_machine()
{
    const uint8_t first_sm = 0;
    for (int8_t i = this->current_active_sm - 1; i >= first_sm; i--)
    {
        if (!this->state_machines[i].is_idle())
        {
            this->current_active_sm = i;
            break;
        }
    }
}

void application_t::select_next_state_machine()
{
    const uint8_t last_sm = MAX_TIMERS - 1;
    for (uint8_t i = this->current_active_sm + 1; i <= last_sm; i++)
    {
        if (!this->state_machines[i].is_idle())
        {
            this->current_active_sm = i;
            break;
        }
    }
}

void application_t::pass_event_to_all_state_machines(event_t event)
{
    for (int8_t i = 0; i < MAX_TIMERS; i++)
        this->state_machines[i].handle_event(event);
}

void application_t::try_to_open_new_timer()
{
    for (int i = 0; i < MAX_TIMERS; i++)
    {
        if (this->state_machines[i].is_idle())
        {
            this->current_active_sm = i;
            this->state_machines[i].set_state(SET_TIME);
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

void application_t::going_back_to_setting_menu_from_submenu()
{
    this->settings_menu.current_menu_position = this->settings_menu.selected_setting;
    this->current_view = SETTINGS_MENU_VIEW;
}

void application_t::settings_menu_event_handling(event_t event)
{
    settings_menu_t *menu = &this->settings_menu;
    switch (event)
    {
    case CW_ROTATION:
    case CW_ROTATION_FAST:
        next_settings_menu_option(menu);
        break;

    case CCW_ROTATION:
    case CCW_ROTATION_FAST:
        previous_setting_menu_option(menu);
        break;

    case SINGLE_PRESS:
        menu->selected_setting = menu->current_menu_position;
        switch (menu->selected_setting)
        {
        case BACK:
            this->current_view = ACTIVE_TIMER_VIEW;
            break;

        case BRIGHTNESS:
            this->current_view = BRIGHTNESS_SETTING_VIEW;
            break;

        case VOLUME:
            this->current_view = VOLUME_SETTING_VIEW;
            break;

        case BATTERY_V:
            this->current_view = BATTERY_CHARGE_VIEW;
            init_battery_measurement(&this->battery_measurement);
            break;

        case MELODY:
            this->current_view = MELODY_SELECT_VIEW;
            break;

        case SNAKE:
            snake_restart(&this->snake_game, millis());
            this->current_view = SNAKE_VIEW;
            break;

        default:
            break;
        }
        break;

    case LONG_PRESS:
        this->current_view = ACTIVE_TIMER_VIEW;

    default:
        break;
    }
}

void application_t::brightness_setting_event_handling(event_t event)
{
    switch (event)
    {
    case CW_ROTATION:
    case CW_ROTATION_FAST:
        if (this->brightness < max72xx_max_brightness)
            this->brightness++;
        max72xx_set_intensity(this->brightness);
        break;

    case CCW_ROTATION:
    case CCW_ROTATION_FAST:
        if (this->brightness > 0)
            this->brightness--;
        max72xx_set_intensity(this->brightness);
        break;

    case SINGLE_PRESS:
        save_byte_setting(this->brightness, EEPROM_BRIGHTNESS_ADDR);
        this->going_back_to_setting_menu_from_submenu();
        break;

    default:
        break;
    }
}

void application_t::volume_setting_event_handling(event_t event)
{
    uint8_t volume = this->buzzer.get_volume();

    switch (event)
    {
    case CW_ROTATION:
    case CW_ROTATION_FAST:
        volume += 1;
        this->buzzer.set_volume(volume);
        this->buzzer.start_melody(volume_setting, 0);
        break;

    case CCW_ROTATION:
    case CCW_ROTATION_FAST:
        if (volume > 0)
        {
            volume -= 1;
            this->buzzer.set_volume(volume);
            this->buzzer.start_melody(volume_setting, 0);
        }
        break;

    case SINGLE_PRESS:
        save_byte_setting(this->buzzer.get_volume(), EEPROM_VOLUME_ADDR);
        this->going_back_to_setting_menu_from_submenu();
        break;

    default:
        break;
    }
}

void application_t::handle_battery_event(event_t event)
{
    switch (event)
    {
    case SINGLE_PRESS:
        this->going_back_to_setting_menu_from_submenu();
        break;

    default:
        break;
    }
}

void application_t::melody_setting_event_handling(event_t event)
{
    uint8_t max_melody_count = (uint8_t)melody_count;
    uint8_t selected_index = (uint8_t)this->melody_in_picker;

    switch (event)
    {
    case CW_ROTATION:
    case CW_ROTATION_FAST:
        selected_index = (selected_index + 1) % max_melody_count;
        this->melody_in_picker = (MelodyType)selected_index;
        this->buzzer.start_melody(this->melody_in_picker, 0);
        break;

    case CCW_ROTATION:
    case CCW_ROTATION_FAST:
        selected_index = (selected_index + max_melody_count - 1) % max_melody_count; // negative modulo 1 does not seem to work.
        this->melody_in_picker = (MelodyType)selected_index;
        this->buzzer.start_melody(this->melody_in_picker, 0);
        break;

    case SINGLE_PRESS:
    {
        // Adds the shown melody to the ringing ones, or takes it away, but
        // leaves at least one
        const MelodySet shown = melody_set_of(this->melody_in_picker);
        const MelodySet toggled = this->ringing_melodies ^ shown;
        if (toggled != 0)
            this->ringing_melodies = toggled;

        if (this->ringing_melodies & shown)
            this->buzzer.start_melody(this->melody_in_picker, 0);
        else
            this->buzzer.stop();
        break;
    }

    case LONG_PRESS:
        this->buzzer.stop();
        save_ringing_melodies(this->ringing_melodies);
        this->going_back_to_setting_menu_from_submenu();
        break;

    default:
        break;
    }
}

void application_t::snake_view_event_handling(event_t event)
{
    switch (this->snake_game.status)
    {
    case SNAKE_RUNNING:
        switch (event)
        {
        case CW_ROTATION:
        case CW_ROTATION_FAST:
            snake_turn_right(&this->snake_game);
            break;

        case CCW_ROTATION:
        case CCW_ROTATION_FAST:
            snake_turn_left(&this->snake_game);
            break;

        case SINGLE_PRESS:
            this->snake_game.status = SNAKE_PAUSED;
            break;

        case LONG_PRESS:
            this->going_back_to_setting_menu_from_submenu();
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
            this->snake_game.status = SNAKE_RUNNING;
            break;

        case LONG_PRESS:
            this->going_back_to_setting_menu_from_submenu();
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
            snake_restart(&this->snake_game, millis());
            break;

        case LONG_PRESS:
            this->going_back_to_setting_menu_from_submenu();
            break;

        default:
            break;
        }

        break;

    default:
        break;
    }
}

void application_t::handle_event(event_t event)
{
    this->process_timer_transitions();
    state_machine_t *active_sm = &this->state_machines[this->current_active_sm];

    if (is_interactive_event(event))
    {
        this->inactive_selection_seconds = 0;
        // The first event after sleeping only wakes the device up, so that e.g.
        // the press that wakes it doesn't also start the timer
        const bool is_waking_up = this->power_save.is_asleep();
        if (is_waking_up)
        {
            // Measure before the display is turned on and loads the battery
            this->check_battery_voltage();
            this->power_save.handle_event(PowerSaveEvent::activity);
            return;
        }

        this->showing_low_battery_warning = false;
        this->power_save.handle_event(PowerSaveEvent::activity);
    }

    if (event == SECOND_TICK)
    {
        this->pass_event_to_all_state_machines(event);
        uint8_t fallback_timer = MAX_TIMERS;
        for (uint8_t index = 0; index < MAX_TIMERS; index++)
        {
            if (this->state_machines[index].state == RUNNING)
            {
                fallback_timer = index;
                break;
            }
            if (active_sm->is_idle() && fallback_timer == MAX_TIMERS &&
                this->state_machines[index].timer.original_time != 0)
                fallback_timer = index;
        }
        if (this->current_view == ACTIVE_TIMER_VIEW &&
            active_sm->state != RUNNING && active_sm->state != RINGING &&
            fallback_timer < MAX_TIMERS && !this->any_timer_has_state(RINGING))
        {
            if (++this->inactive_selection_seconds >= 10)
            {
                active_sm->reset();
                this->current_active_sm = fallback_timer;
                this->inactive_selection_seconds = 0;
            }
        }
        else
            this->inactive_selection_seconds = 0;

        if (this->any_timer_has_state(RINGING))
            this->power_save.handle_event(PowerSaveEvent::activity);
        else if (!this->any_timer_has_state(RUNNING))
            this->power_save.handle_event(PowerSaveEvent::nothing_running_last_second);
        else
            this->power_save.handle_event(PowerSaveEvent::no_activity_last_second);

        if (this->power_save.is_asleep())
        {
            this->current_active_sm = 0;
            this->current_view = ACTIVE_TIMER_VIEW;
            this->inactive_selection_seconds = 0;
        }
    }
    else
    {
        switch (this->current_view)
        {
        case ACTIVE_TIMER_VIEW:
            if (event == DOUBLE_PRESS && !active_sm->is_idle() && active_sm->state != RINGING)
            {
                this->try_to_open_new_timer();
            }
            else if (event == DOUBLE_PRESS && active_sm->is_idle())
            {
                this->settings_menu.current_menu_position = BRIGHTNESS;
                this->current_view = SETTINGS_MENU_VIEW;
            }
            // A ringing timer uses it to choose what it shows
            else if (event == CW_PRESSED_ROTATION && active_sm->state != RINGING)
            {
                this->select_next_state_machine();
            }
            else if (event == CCW_PRESSED_ROTATION && active_sm->state != RINGING)
            {
                this->select_previous_state_machine();
            }
            else
            {
                active_sm->handle_event(event);
            }
            break;

        case SETTINGS_MENU_VIEW:
            this->settings_menu_event_handling(event);
            break;

        case BRIGHTNESS_SETTING_VIEW:
            this->brightness_setting_event_handling(event);
            break;

        case VOLUME_SETTING_VIEW:
            this->volume_setting_event_handling(event);
            break;

        case BATTERY_CHARGE_VIEW:
            this->handle_battery_event(event);
            break;

        case MELODY_SELECT_VIEW:
            this->melody_setting_event_handling(event);
            break;

        case SNAKE_VIEW:
            this->snake_view_event_handling(event);
            break;

        default:
            // Do nothing
            break;
        }
    }
    this->process_timer_transitions();
}
