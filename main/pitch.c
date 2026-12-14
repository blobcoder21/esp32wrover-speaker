#include "pitch.h"

#include <string.h>
#include <esp_log.h>

static const char *TAG = "pitch";

/*
 * Autocorrelation-based pitch detector.
 *
 * For each candidate lag (sample_rate/max_freq .. sample_rate/min_freq),
 * compute the normalised autocorrelation:
 *     r(lag) = sum(x[i] * x[i+lag]) / sqrt(sum(x[i]^2) * sum(x[i+lag]^2))
 * The lag with the highest correlation above a threshold gives the
 * fundamental period; frequency = sample_rate / lag.
 *
 * Complexity: O(count * lag_range). For an 8 kHz block of ~100 samples
 * and a lag range of ~100, this is ~10k multiply-adds — trivial for
 * the ESP32 at 240 MHz.
 */

uint32_t pitch_detect(const uint8_t *samples, size_t count,
                      uint32_t sample_rate,
                      uint32_t min_freq, uint32_t max_freq)
{
    if (samples == NULL || count < 8 || sample_rate == 0 || min_freq == 0) {
        return 0;
    }

    /* Centre the unsigned 8-bit samples (subtract 128 bias) into int8_t. */
    static int8_t x[256]; /* fixed stack buffer; count must fit */
    if (count > sizeof(x)) {
        count = sizeof(x);
    }
    for (size_t i = 0; i < count; i++) {
        x[i] = (int8_t)samples[i] - 128;
    }

    /* Compute total energy for normalisation. */
    int32_t energy = 0;
    for (size_t i = 0; i < count; i++) {
        energy += x[i] * x[i];
    }
    if (energy == 0) {
        return 0; /* silence */
    }

    /* Lag range from frequency bounds. */
    int32_t min_lag = (int32_t)((int64_t)sample_rate * 1000 / max_freq);
    int32_t max_lag = (int32_t)((int64_t)sample_rate * 1000 / min_freq);
    if (min_lag < 1) min_lag = 1;
    if (max_lag > (int32_t)count - 1) max_lag = (int32_t)count - 1;
    if (min_lag > max_lag) {
        return 0;
    }

    int32_t best_lag = 0;
    int32_t best_corr = 0;
    /* Threshold: correlation must be at least 30% of energy to count as a pitch. */
    int32_t corr_threshold = energy * 30 / 100;

    for (int32_t lag = min_lag; lag <= max_lag; lag++) {
        int32_t sum = 0;
        int usable = count - lag;
        for (int i = 0; i < usable; i++) {
            sum += x[i] * x[i + lag];
        }
        if (sum > best_corr) {
            best_corr = sum;
            best_lag = lag;
        }
    }

    if (best_lag == 0 || best_corr < corr_threshold) {
        return 0; /* no clear pitch */
    }

    /* Frequency = sample_rate / lag. Use fixed-point to avoid float. */
    uint32_t freq = (uint32_t)((int64_t)sample_rate * 1000 / best_lag);
    ESP_LOGD(TAG, "pitch: lag=%d freq=%u Hz corr=%d energy=%d",
             best_lag, freq, best_corr, energy);
    return freq;
}
