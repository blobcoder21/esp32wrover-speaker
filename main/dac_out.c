#include "dac_out.h"

#include "esp_log.h"
#include "esp_heap_caps.h"
#include "driver/dac_continuous.h"

static const char *TAG = "dac_out";

#define IN_CHUNK 256

size_t dac_expand(const uint8_t *in, size_t n, uint32_t k, int gain_q8,
                  int *prev, uint8_t *out)
{
    size_t o = 0;
    for (size_t i = 0; i < n; i++) {
        int c = 128 + (((int)in[i] - 128) * gain_q8 >> 8);
        if (c < 0) c = 0;
        if (c > 255) c = 255;
        for (uint32_t j = 0; j < k; j++) {
            int v = *prev + (c - *prev) * (int)(j + 1) / (int)k;  /* linear interp */
            out[o++] = (uint8_t)v;
#if DAC_BRIDGE
            out[o++] = (uint8_t)(255 - v);
#endif
        }
        *prev = c;
    }
    return o;
}

esp_err_t dac_out_play(const uint8_t *pcm, size_t n, uint32_t rate)
{
    const uint32_t per = DAC_BRIDGE ? 2 : 1;
    uint32_t k = (20000 + rate * per - 1) / (rate * per);
    if (k < 1) k = 1;
    const uint32_t freq = rate * k * per;
    const size_t out_max = (size_t)IN_CHUNK * k * per;
    if (rate < 2000 || out_max > 4096) {
        ESP_LOGE(TAG, "unsupported sample rate %u", (unsigned)rate);
        return ESP_ERR_INVALID_ARG;
    }

    /* Normalise: scale so the loudest sample hits full DAC swing (max x8). */
    int peak = 1;
    for (size_t i = 0; i < n; i++) {
        int d = (int)pcm[i] - 128;
        if (d < 0) d = -d;
        if (d > peak) peak = d;
    }
    int gain_q8 = 127 * 256 / peak;
    if (gain_q8 > 8 * 256) gain_q8 = 8 * 256;
    ESP_LOGI(TAG, "rate=%u x%u -> %u Hz DMA, peak=%d gain=%d.%02d, %s",
             (unsigned)rate, (unsigned)k, (unsigned)freq, peak,
             gain_q8 >> 8, (gain_q8 & 255) * 100 / 256,
             DAC_BRIDGE ? "bridge GPIO25/26" : "GPIO26");

    uint8_t *buf = heap_caps_malloc(out_max, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!buf) return ESP_ERR_NO_MEM;

    dac_continuous_handle_t h;
    dac_continuous_config_t cfg = {
        .chan_mask = DAC_BRIDGE ? DAC_CHANNEL_MASK_ALL : DAC_CHANNEL_MASK_CH1,
        .desc_num  = 6,
        .buf_size  = 2048,
        .freq_hz   = freq,
        .offset    = 0,
        .clk_src   = DAC_DIGI_CLK_SRC_DEFAULT,
        .chan_mode = DAC_CHANNEL_MODE_ALTER,
    };
    esp_err_t err = dac_continuous_new_channels(&cfg, &h);
    if (err == ESP_OK) err = dac_continuous_enable(h);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "DAC init failed: %s", esp_err_to_name(err));
        free(buf);
        return err;
    }

    int prev = 128;
    for (size_t off = 0; off < n; off += IN_CHUNK) {
        size_t m = (n - off < IN_CHUNK) ? n - off : IN_CHUNK;
        size_t len = dac_expand(pcm + off, m, k, gain_q8, &prev, buf);
        err = dac_continuous_write(h, buf, len, NULL, -1);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "write failed: %s", esp_err_to_name(err));
            break;
        }
    }

    dac_continuous_disable(h);
    dac_continuous_del_channels(h);
    free(buf);
    return err;
}
