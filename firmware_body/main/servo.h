#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Minimal safe MG90S driver for ESP-B: 50 Hz LEDC PWM on SERVO_1..4.
 * Walking gaits are M9; this only provides a tiny startle twitch. */
void buno_servo_init(void);
void buno_servo_startle_twitch(void);
void buno_servo_stop(void);

#ifdef __cplusplus
}
#endif
