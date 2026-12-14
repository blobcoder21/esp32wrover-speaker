#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "buzzer.h"
#include "wav.h"
#include "pitch.h"
#include "serial_rx.h"
#include "dac_out.h"

/* 1 = play the real waveform through the DAC (GPIO26); 0 = old pitch->buzzer mode */
#define USE_DAC 1

static const char *TAG = "main";

#if !USE_DAC
#if CONFIG_FREERTOS_HZ < 1000
#error "Set CONFIG_FREERTOS_HZ=1000: playback hops are ~10 ms and vTaskDelay(1) must be 1 ms"
#endif

/* Sleep until esp_timer reaches t_us; spin for the last ~2 ms for accuracy. */
static void wait_until(int64_t t_us)
{
    for (;;) {
        int64_t d = t_us - esp_timer_get_time();
        if (d <= 0) return;
        if (d > 2000) vTaskDelay(1);   /* yield so the idle task feeds the WDT */
    }
}

/*
 * Real-time playback: every hop, find the dominant pitch of the next window
 * and set both buzzers to it, then wait for the hop deadline. No queue, so
 * timing can't run ahead of or behind the audio.
 */
static void play_wav_through_buzzers(const wav_info_t *wav)
{
    const uint8_t *pcm  = wav->data_ptr;
    const size_t   n    = wav->data_size;
    const uint32_t rate = wav->sample_rate;

    size_t window = rate / 50;                 /* 20 ms */
    if (window > PITCH_MAX_WINDOW) window = PITCH_MAX_WINDOW;
    const size_t  hop    = window / 2;         /* 10 ms */
    const int64_t hop_us = (int64_t)hop * 1000000 / rate;

    int64_t deadline = esp_timer_get_time();
    for (size_t off = 0; off + window <= n; off += hop) {
        uint32_t f = pitch_detect(pcm + off, window, rate, 250, 3500);
        buzzer_set_freq(BUZZER_CHANNEL_1, f);
        buzzer_set_freq(BUZZER_CHANNEL_2, f);
        deadline += hop_us;
        wait_until(deadline);
    }
    buzzer_stop_all();
    ESP_LOGI(TAG, "finished playback (%u ms)",
             (unsigned)((uint64_t)n * 1000 / rate));
}
#endif /* !USE_DAC */

void app_main(void)
{
    /* Give yourself ~2 s to start the Python sender after flashing/reset.
     * Otherwise the CH340G blasts WAV bytes before UART0 is installed and
     * they get lost on the wire. */
    vTaskDelay(pdMS_TO_TICKS(2000));

    ESP_LOGI(TAG, "ESP32-WROVER speaker — Serial WAV → pitch → dual passive buzzer");
    ESP_LOGI(TAG, "GPIO 27 = buzzer 1 (LEDC ch0/timer0)");
    ESP_LOGI(TAG, "GPIO 26 = buzzer 2 (LEDC ch1/timer1)");
    ESP_LOGI(TAG, "UART0: RX=GPIO3 ← CH340G TX, TX=GPIO1 → CH340G RX");

    /* 1. Initialise serial receiver (UART + PSRAM buffer) */
    esp_err_t err = serial_rx_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "serial RX init failed: %s", esp_err_to_name(err));
        return;
    }

    /* 2. Blocking receive: wait for WAV file over UART, terminated by "STOP\n" */
    uint8_t *wav_buf = NULL;
    size_t   wav_len = 0;
    err = serial_rx_receive(&wav_buf, &wav_len);
    if (err != ESP_OK || wav_buf == NULL || wav_len == 0) {
        ESP_LOGE(TAG, "serial RX failed: %s", esp_err_to_name(err));
        serial_rx_free(wav_buf);
        return;
    }
    ESP_LOGI(TAG, "received %u bytes over serial", (unsigned)wav_len);

    /* 3. Parse RIFF/WAVE (safe chunk iteration, no fixed-header assumption) */
    wav_info_t wav;
    err = wav_parse(wav_buf, wav_len, &wav);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "WAV parse failed: %s", esp_err_to_name(err));
        serial_rx_free(wav_buf);
        return;
    }
    ESP_LOGI(TAG, "parsed WAV: rate=%u ch=%u bits=%u data=%u bytes @ offset %u",
             (unsigned)wav.sample_rate, wav.channels, wav.bits_per_sample,
             (unsigned)wav.data_size, (unsigned)wav.data_offset);

    /* pitch_detect() assumes unsigned 8-bit mono. */
    if (wav.bits_per_sample != 8 || wav.channels != 1) {
        ESP_LOGE(TAG, "need 8-bit mono WAV, e.g. ffmpeg -i in.mp3 -ac 1 -ar 8000 -c:a pcm_u8 out.wav");
        serial_rx_free(wav_buf);
        return;
    }

    /* 4. Initialise buzzer subsystem (LEDC + ring buffer + playback task) */
#if USE_DAC
    err = dac_out_play(wav.data_ptr, wav.data_size, wav.sample_rate);
    if (err != ESP_OK) ESP_LOGE(TAG, "dac playback failed: %s", esp_err_to_name(err));
#else
    buzzer_init();

    /* 5. Stream WAV through pitch detector → buzzer notes */
    play_wav_through_buzzers(&wav);
#endif

    /* 6. Free the PSRAM buffer */
    serial_rx_free(wav_buf);

    ESP_LOGI(TAG, "done");

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
