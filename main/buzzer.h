#ifndef BUZZER_H
#define BUZZER_H

#include <stdint.h>
#include "driver/ledc.h"

/*
 * Two passive piezo buzzers on GPIO 27 and GPIO 26, one LEDC timer/channel
 * each. 10-bit duty resolution on the 80 MHz APB clock gives ~76 Hz .. 78 kHz
 * (8-bit can't go below ~305 Hz, and ledc_set_freq() fails there).
 */

#define BUZZER_GPIO_1     27
#define BUZZER_GPIO_2     26

#define BUZZER_CHANNEL_1  LEDC_CHANNEL_0
#define BUZZER_CHANNEL_2  LEDC_CHANNEL_1

#define BUZZER_TIMER_1    LEDC_TIMER_0
#define BUZZER_TIMER_2    LEDC_TIMER_1

#define BUZZER_SPEED_MODE LEDC_HIGH_SPEED_MODE

#define BUZZER_DUTY_RES   LEDC_TIMER_10_BIT     /* 0-1023 */
#define BUZZER_DUTY_50PCT 512
#define BUZZER_DUTY_OFF   0

void buzzer_init(void);

/* Set a channel's tone immediately. 0 Hz = silence. Non-blocking. */
void buzzer_set_freq(uint8_t channel, uint32_t freq_hz);

void buzzer_stop_all(void);

#endif /* BUZZER_H */
