#ifndef BUZZER_H
#define BUZZER_H

#include <stdint.h>
#include "driver/ledc.h"
#include "soc/gpio_num.h"
#include "freertos/FreeRTOS.h"
#include "freertos/ringbuf.h"

/*
 * Two passive piezo buzzers on GPIO 27 and GPIO 26, each driven by an
 * independent LEDC channel/timer. A ring buffer queues note events so the
 * playback task can run at real-time priority without dropping events.
 */

#define BUZZER_GPIO_1     27
#define BUZZER_GPIO_2     26

#define BUZZER_CHANNEL_1  LEDC_CHANNEL_0
#define BUZZER_CHANNEL_2  LEDC_CHANNEL_1

#define BUZZER_TIMER_1    LEDC_TIMER_0
#define BUZZER_TIMER_2    LEDC_TIMER_1

#define BUZZER_SPEED_MODE LEDC_HIGH_SPEED_MODE

#define BUZZER_DUTY_RES   LEDC_TIMER_8_BIT      /* 0–255, 50 % = 128 */
#define BUZZER_DUTY_50PCT 128
#define BUZZER_DUTY_OFF   0

#define BUZZER_RINGBUF_SIZE 64   /* max queued note events */

typedef struct {
    uint8_t  channel;   /* BUZZER_CHANNEL_1 or BUZZER_CHANNEL_2 */
    uint32_t freq_hz;   /* 0 = silence / stop */
    uint32_t duration_ms;
} buzzer_note_t;

/* Initialise LEDC timers/channels, create ring buffer, start playback task.
 * All outputs initialised to OFF. */
void buzzer_init(void);

/* Queue a note event. Returns pdTRUE if accepted, pdFALSE if ring buffer full. */
BaseType_t buzzer_play(uint8_t channel, uint32_t freq_hz, uint32_t duration_ms);

/* Stop all buzzers immediately (duty = 0). */
void buzzer_stop_all(void);

#endif /* BUZZER_H */
