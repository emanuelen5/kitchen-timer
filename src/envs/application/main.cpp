#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>

#include "util.h"
#include "rtc.h"
#include "millis.h"
#include "uint8-queue.h"
#include "UART.h"
#include "serial_commands.h"
#include "reboot.h"
#include "led-counter.h"

#include "max72xx.h"
#include "avr_button.h"
#include "rotary-encoder.h"
#include "application.h"
#include "render.h"

uint8_queue_t eventQueue;
static const uint8_t queue_buffer_size = 8;
uint8_t event_queue_buffer[queue_buffer_size];

application_t app;
state_machine_t* active_sm = &app.state_machines[app.current_active_sm];

void init_watchdog(void) __attribute__((naked)) __attribute__((section(".init3"))); //desables watchdog before main().

void rotation_cb(rotation_dir_t dir, rotation_speed_t speed, bool held_down)
{
    event_t event;
    if (held_down && dir == cw)
        event = CW_PRESSED_ROTATION;
    else if (held_down && dir == ccw)
        event = CCW_PRESSED_ROTATION;
    else if (!held_down && dir == cw && speed == fast)
        event = CW_ROTATION_FAST;
    else if (!held_down && dir == cw)
        event = CW_ROTATION;
    else if (!held_down && dir == ccw && speed == fast)
        event = CCW_ROTATION_FAST;
    else if (!held_down && dir == ccw)
        event = CCW_ROTATION;

    add_to_queue(&eventQueue, event);
}

void on_single_press(void)
{
    add_to_queue(&eventQueue, SINGLE_PRESS);
}

void on_double_press(void)
{
    add_to_queue(&eventQueue, DOUBLE_PRESS);
}

void on_long_press(void)
{
    add_to_queue(&eventQueue, LONG_PRESS);
}

void second_tick_cb(void)
{
    add_to_queue(&eventQueue, SECOND_TICK);
}


void on_line_received(char *line)
{
    handle_command(line, &command_callbacks, &app);
    application_process_timer_transitions(&app);
}

int main()
{
    AvrButton button(&on_single_press, &on_double_press, &on_long_press, &rotation_cb);

    init_hw_UART(on_line_received);
    init_hw_timer2_to_1s_interrupt(&second_tick_cb);
    init_hw_millis();
    init_hw_led_counter();
    init_hw_max72xx();
    init_queue(&eventQueue, event_queue_buffer, queue_buffer_size);
    init_hw_rotary_encoder(button);
    init_application(&app);
    max72xx_set_intensity(app.brightness);
    sei();

    init_max72xx();
    while (true)
    {
        for (uint8_t count = UART_received_char_count(); count != 0; count--)
        {
            service_receive_UART();
        }

        button.service();

        dequeue_return_t event;
        while ((event = dequeue(&eventQueue)).is_valid)
        {
            application_handle_event(&app, (event_t)event.value);
        }
        service_application(&app);

        render(&app);
        refresh_to_hw(&app);
    }

    return 0;
}
