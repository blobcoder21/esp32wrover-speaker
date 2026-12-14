#include "buzzer.h"

#include "esp_log.h"
#include "driver/gpio.h"
#include "driver/ledc.h"

static const char *TAG = "buzzer";

static uint32_t s_cur_freq[2];

static ledc_timer_t timer_of(uint8_t ch)
{
    return (ch == BUZZER_CHANNEL_1) ? BUZZER_TIMER_1 : BUZZER_TIMER_2;
}

static void buzzer_channel_init(uint8_t channel, ledc_timer_t timer, gpio_num_t gpio)
{
    ledc_timer_config_t timer_cfg = {
        .speed_mode      = BUZZER_SPEED_MODE,
        .duty_resolution = BUZZER_DUTY_RES,
        .timer_num       = timer,
        .freq_hz         = 1000,
        .clk_cfg         = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer_cfg));

    ledc_channel_config_t ch_cfg = {
        .gpio_num   = gpio,
        .speed_mode = BUZZER_SPEED_MODE,
        .channel    = channel,
        .intr_type  = LEDC_INTR_DISABLE,
        .timer_sel  = timer,
        .duty       = BUZZER_DUTY_OFF,
        .hpoint     = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&ch_cfg));
}

void buzzer_set_freq(uint8_t channel, uint32_t freq_hz)
{
    uint8_t idx = (channel == BUZZER_CHANNEL_1) ? 0 : 1;
    if (freq_hz == s_cur_freq[idx]) {
        return;                              /* avoid pointless timer resets */
    }
    s_cur_freq[idx] = freq_hz;

    if (freq_hz == 0) {
        ledc_set_duty(BUZZER_SPEED_MODE, channel, BUZZER_DUTY_OFF);
    } else {
        /* Soft-fail: a bad frequency must not abort() mid-song. */
        if (ledc_set_freq(BUZZER_SPEED_MODE, timer_of(channel), freq_hz) != ESP_OK) {
            ESP_LOGD(TAG, "ledc_set_freq(%u) failed", (unsigned)freq_hz);
            return;
        }
        ledc_set_duty(BUZZER_SPEED_MODE, channel, BUZZER_DUTY_50PCT);
    }
    ledc_update_duty(BUZZER_SPEED_MODE, channel);
}

void buzzer_init(void)
{
    buzzer_channel_init(BUZZER_CHANNEL_1, BUZZER_TIMER_1, GPIO_NUM_27);
    buzzer_channel_init(BUZZER_CHANNEL_2, BUZZER_TIMER_2, GPIO_NUM_26);
    ESP_LOGI(TAG, "buzzers ready (GPIO27=ch0, GPIO26=ch1)");
}

void buzzer_stop_all(void)
{
    buzzer_set_freq(BUZZER_CHANNEL_1, 0);
    buzzer_set_freq(BUZZER_CHANNEL_2, 0);
}
