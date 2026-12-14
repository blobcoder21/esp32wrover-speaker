#include "wav.h"

#include <string.h>
#include <esp_log.h>

static const char *TAG = "wav";

/* Read a little-endian 16-bit value from unaligned memory. */
static uint16_t read_u16_le(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

/* Read a little-endian 32-bit value from unaligned memory. */
static uint32_t read_u32_le(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

esp_err_t wav_parse(const uint8_t *buf, size_t buf_len, wav_info_t *info)
{
    if (buf == NULL || info == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    /* Minimum viable RIFF/WAVE file: 12-byte container header +
     * at least one 8-byte chunk header. */
    if (buf_len < 12 + 8) {
        ESP_LOGE(TAG, "buffer too small (%d bytes)", buf_len);
        return ESP_ERR_NOT_FOUND;
    }

    /* Verify RIFF container: "RIFF" + size + "WAVE" */
    if (memcmp(buf + 0, "RIFF", 4) != 0) {
        ESP_LOGE(TAG, "missing RIFF magic");
        return ESP_ERR_NOT_FOUND;
    }
    if (memcmp(buf + 8, "WAVE", 4) != 0) {
        ESP_LOGE(TAG, "missing WAVE magic");
        return ESP_ERR_NOT_FOUND;
    }

    /* Clear output struct */
    memset(info, 0, sizeof(*info));

    size_t offset = 12; /* skip "RIFF" + ChunkSize + "WAVE" */
    bool found_fmt = false;
    bool found_data = false;

    while (offset + 8 <= buf_len) {
        const char *ckid = (const char *)(buf + offset);
        uint32_t cksize = read_u32_le(buf + offset + 4);
        offset += 8; /* move past chunk header */

        if (offset + cksize > buf_len) {
            ESP_LOGE(TAG, "chunk '%c%c%c%c' size %d exceeds buffer",
                     ckid[0], ckid[1], ckid[2], ckid[3], cksize);
            return ESP_ERR_NOT_FOUND;
        }

        if (memcmp(ckid, "fmt ", 4) == 0) {
            if (cksize < 16) {
                ESP_LOGE(TAG, "fmt chunk too small (%d)", cksize);
                return ESP_FAIL;
            }

            /* PCM format fields (first 16 bytes of fmt chunk) */
            uint16_t audio_format = read_u16_le(buf + offset + 0);  /* wFormatTag */
            uint16_t channels     = read_u16_le(buf + offset + 2);  /* wChannels */
            uint32_t sample_rate  = read_u32_le(buf + offset + 4);  /* dwSamplesPerSec */
            /* uint32_t byte_rate  = read_u32_le(buf + offset + 8); */ /* dwAvgBytesPerSec */
            /* uint16_t block_align = read_u16_le(buf + offset + 12); */ /* wBlockAlign */
            uint16_t bits         = read_u16_le(buf + offset + 14);  /* wBitsPerSample */

            if (audio_format != 1) {
                ESP_LOGE(TAG, "format tag %d is not PCM (1)", audio_format);
                return ESP_FAIL;
            }

            info->sample_rate    = sample_rate;
            info->channels       = channels;
            info->bits_per_sample = bits;
            found_fmt = true;

            ESP_LOGI(TAG, "fmt: tag=%u ch=%u rate=%u bits=%u",
                     audio_format, channels, sample_rate, bits);

        } else if (memcmp(ckid, "data", 4) == 0) {
            info->data_offset = offset;
            info->data_size   = cksize;
            info->data_ptr    = buf + offset;
            found_data = true;

            ESP_LOGI(TAG, "data: offset=%u size=%u", offset, cksize);
        }

        /* Advance past chunk payload + pad byte if size is odd */
        offset += cksize;
        if (cksize & 1) {
            offset += 1;
        }

        /* Stop early once we have both mandatory chunks */
        if (found_fmt && found_data) {
            break;
        }
    }

    if (!found_fmt) {
        ESP_LOGE(TAG, "missing 'fmt ' chunk");
        return ESP_ERR_NOT_FOUND;
    }
    if (!found_data) {
        ESP_LOGE(TAG, "missing 'data' chunk");
        return ESP_ERR_NOT_FOUND;
    }

    return ESP_OK;
}
