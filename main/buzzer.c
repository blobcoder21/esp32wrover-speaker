#include "buzzer.h"

#include "esp_log.h"
#include "driver/gpio.h"
#include "driver/ledc.h"

static const char *TAG = "buzzer";

static StaticRingbuffer_t buzzer_rb_static;
static uint8_t            buzzer_rb_storage[BUZZER_RINGBUF_SIZE * sizeof(buzzer_note_t)];
static RingbufHandle_t    buzzer_rb;

/* Configure one LEDC timer + channel on a GPIO, duty starts at 0 (off). */
static void buzzer_channel_init(uint8_t channel, ledc_timer_t timer, gpio_num_t gpio)
{
    ledc_timer_config_t timer_cfg = {
        .speed_mode      = BUZZER_SPEED_MODE,
        .duty_resolution = BUZZER_DUTY_RES,
        .timer_num       = timer,
        .freq_hz         = 1000,          /* placeholder; set per note */
        .clk_cfg         = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer_cfg));

    ledc_channel_config_t ch_cfg = {
        .gpio_num       = gpio,
        .speed_mode     = BUZZER_SPEED_MODE,
        .channel        = channel,
        .intr_type      = LEDC_INTR_DISABLE,
        .timer_sel      = timer,
        .duty           = BUZZER_DUTY_OFF,
        .hpoint         = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&ch_cfg));
}

static void buzzer_set_tone(uint8_t channel, uint32_t freq_hz)
{
    if (freq_hz == 0) {
        ESP_ERROR_CHECK(ledc_set_duty(BUZZER_SPEED_MODE, channel, BUZZER_DUTY_OFF));
    } else {
        ESP_ERROR_CHECK(ledc_set_freq(BUZZER_SPEED_MODE,
                                      (channel == BUZZER_CHANNEL_1) ? BUZZER_TIMER_1 : BUZZER_TIMER_2,
                                      freq_hz));
        ESP_ERROR_CHECK(ledc_set_duty(BUZZER_SPEED_MODE, channel, BUZZER_DUTY_50PCT));
    }
    ESP_ERROR_CHECK(ledc_update_duty(BUZZER_SPEED_MODE, channel));
}

static void buzzer_playback_task(void *pv)
{
    buzzer_note_t *note;
    size_t         item_size;

    for (;;) {
        note = (buzzer_note_t *)xRingbufferReceive(buzzer_rb, &item_size, portMAX_DELAY);
        if (note == NULL) {
            continue;
        }

        if (item_size != sizeof(buzzer_note_t)) {
            ESP_LOGW(TAG, "ringbuf item size mismatch (%d vs %d)", item_size, sizeof(buzzer_note_t));
            vRingbufferReturnItem(buzzer_rb, note);
            continue;
        }

        buzzer_set_tone(note->channel, note->freq_hz);

        if (note->freq_hz > 0) {
            vTaskDelay(pdMS_TO_TICKS(note->duration_ms));
            buzzer_set_tone(note->channel, 0); /* silence after duration */
        }

        vRingbufferReturnItem(buzzer_rb, note);
    }
}

void buzzer_init(void)
{
    buzzer_rb = xRingbufferCreateStatic(BUZZER_RINGBUF_SIZE * sizeof(buzzer_note_t),
                                        RINGBUF_TYPE_NOSPLIT,
                                        buzzer_rb_storage,
                                        &buzzer_rb_static);
    if (buzzer_rb == NULL) {
        ESP_LOGE(TAG, "failed to create ring buffer");
        return;
    }

    buzzer_channel_init(BUZZER_CHANNEL_1, BUZZER_TIMER_1, GPIO_NUM_27);
    buzzer_channel_init(BUZZER_CHANNEL_2, BUZZER_TIMER_2, GPIO_NUM_26);

    /* All outputs start OFF */
    buzzer_set_tone(BUZZER_CHANNEL_1, 0);
    buzzer_set_tone(BUZZER_CHANNEL_2, 0);

    xTaskCreatePinnedToCore(buzzer_playback_task, "buzzer_playback", 2048, NULL,
                            configMAX_PRIORITIES - 1, NULL, tskNO_AFFINITY);
    ESP_LOGI(TAG, "buzzer subsystem initialised (GPIO27=ch0, GPIO26=ch1)");
}

BaseType_t buzzer_play(uint8_t channel, uint32_t freq_hz, uint32_t duration_ms)
{
    buzzer_note_t note = {
        .channel    = channel,
        .freq_hz    = freq_hz,
        .duration_ms = duration_ms,
    };

    if (xRingbufferSend(buzzer_rb, &note, sizeof(note), pdMS_TO_TICKS(10)) != pdTRUE) {
        ESP_LOGW(TAG, "ring buffer full, dropping note (ch=%u freq=%lu ms=%lu)",
                 channel, freq_hz, duration_ms);
        return pdFALSE;
    }
    return pdTRUE;
}

void buzzer_stop_all(void)
{
    buzzer_set_tone(BUZZER_CHANNEL_1, 0);
    buzzer_set_tone(BUZZER_CHANNEL_2, 0);
}
