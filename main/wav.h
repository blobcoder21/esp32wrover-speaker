#ifndef WAV_H
#define WAV_H

#include <stdint.h>
#include <stdbool.h>
#include <esp_err.h>

/*
 * RIFF/WAVE parser — safe chunk-based iteration.
 * Does NOT assume a fixed 44-byte header. Walks chunks until it finds
 * "fmt " and "data", validating PCM format along the way.
 */

typedef struct {
    uint32_t sample_rate;     /* samples per second (dwSamplesPerSec) */
    uint16_t channels;        /* number of channels (wChannels) */
    uint16_t bits_per_sample; /* bits per sample (wBitsPerSample) */
    uint32_t data_offset;     /* byte offset into buf where 'data' payload starts */
    uint32_t data_size;       /* size of 'data' chunk payload in bytes */
    const uint8_t *data_ptr;  /* pointer into buf at data chunk start */
} wav_info_t;

/*
 * Parse a RIFF/WAVE file from a memory buffer.
 *
 * Returns ESP_OK on success and fills *info.
 * Returns ESP_ERR_INVALID_ARG if buf/info is NULL.
 * Returns ESP_ERR_NOT_FOUND if RIFF/WAVE/fmt/data structure is missing.
 * Returns ESP_ERR_INVALID_FORMAT if format tag is not PCM (1).
 */
esp_err_t wav_parse(const uint8_t *buf, size_t buf_len, wav_info_t *info);

#endif /* WAV_H */
