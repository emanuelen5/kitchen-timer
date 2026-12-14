#ifndef CONFIG_H
#define CONFIG_H

#define MAX_TIMERS 16
#define RINGING_TIMEOUT (5 * 60)

//UART configs
#define RX_BUFFER_SIZE 64

//DISPLAY configs
#define DISPLAY_DEFAULT_BRIGHTNESS 0x0a


//Active_Timer_View configs
#define TIMERS_INDICATOR_COLUMN 0
#define RINGING_INDICATOR_COLUMN 1
#define DIGITS_X_OFFSET 3
#define DIGITS_Y_OFFSET 0
#define ACTIVE_TIMER_INDICATOR_BLINK_RATE 100
#define TIMER_DIGITS_BLINK_RATE 500
#define RINGING_DISPLAY_LABEL_DURATION 1000

//Rotation configs
// Momentum gained per detent; it decays by 1 per ms, so turning faster than one
// detent per ROTATION_MOMENTUM_PER_DETENT ms builds up acceleration
#define ROTATION_MOMENTUM_PER_DETENT 90
#define ROTATION_MOMENTUM_PER_LEVEL 800
#define ROTATION_MAX_MULTIPLIER 3

//Battery configs
// Resting voltage below which the LiPo cell is due to be charged (~5-10% left)
#define LOW_BATTERY_CENTIVOLTS 360
#define LOW_BATTERY_WARNING_DURATION 2000

#endif // CONFIG_H
