#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "buzzer.h"
#include "wav.h"
#include "pitch.h"
#include "serial_rx.h"

static const char *TAG = "main";

/*
 * Walk the WAV data in windows, extract the dominant frequency from each
 * window, and queue it as a buzzer note. Alternates between buzzer 1 and 2.
 */
static void play_wav_through_buzzers(const wav_info_t *wav)
{
    const uint8_t *pcm = wav->data_ptr;
    uint32_t data_size = wav->data_size;
    uint32_t sample_rate = wav->sample_rate;

    /* Window = 64 samples (8 ms at 8 kHz), hop = 32 samples (4 ms) */
    const size_t window = 64;
    const size_t hop = 32;
    uint32_t t_ms = 0;
    uint8_t channel = BUZZER_CHANNEL_1;

    for (size_t off = 0; off + window <= data_size; off += hop) {
        uint32_t freq = pitch_detect(pcm + off, window, sample_rate,
                                     200, 4000); /* 200 Hz – 4 kHz */

        if (freq > 0) {
            /* Each note lasts one hop period (4 ms) — the playback task
             * will silence the channel after duration_ms. */
            BaseType_t ok = buzzer_play(channel, freq, 8); /* 8 ms with overlap */
            if (ok != pdTRUE) {
                ESP_LOGW(TAG, "ring buffer full, dropping frame at %lu ms", t_ms);
                break;
            }
            ESP_LOGD(TAG, "frame %lu ms: freq=%u Hz → ch=%u", t_ms, freq, channel);
        }

        /* Alternate buzzers each frame so both get activity */
        channel = (channel == BUZZER_CHANNEL_1) ? BUZZER_CHANNEL_2 : BUZZER_CHANNEL_1;
        t_ms += (uint32_t)((uint64_t)hop * 1000 / sample_rate);
    }

    ESP_LOGI(TAG, "finished streaming %lu ms of audio to buzzers", t_ms);
}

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
    ESP_LOGI(TAG, "received %d bytes over serial", wav_len);

    /* 3. Parse RIFF/WAVE (safe chunk iteration, no fixed-header assumption) */
    wav_info_t wav;
    err = wav_parse(wav_buf, wav_len, &wav);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "WAV parse failed: %s", esp_err_to_name(err));
        serial_rx_free(wav_buf);
        return;
    }
    ESP_LOGI(TAG, "parsed WAV: rate=%u ch=%u bits=%u data=%u bytes @ offset %u",
             wav.sample_rate, wav.channels, wav.bits_per_sample,
             wav.data_size, wav.data_offset);

    /* 4. Initialise buzzer subsystem (LEDC + ring buffer + playback task) */
    buzzer_init();

    /* 5. Stream WAV through pitch detector → buzzer notes */
    play_wav_through_buzzers(&wav);

    /* 6. Free the PSRAM buffer */
    serial_rx_free(wav_buf);

    ESP_LOGI(TAG, "playback queued; playback task running autonomously");

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
