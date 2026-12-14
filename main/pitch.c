#include "pitch.h"

#include <math.h>

static int16_t s_x[PITCH_MAX_WINDOW];
static float   s_r[PITCH_MAX_WINDOW / 2 + 2];

uint32_t pitch_detect(const uint8_t *samples, size_t count,
                      uint32_t sample_rate,
                      uint32_t min_freq, uint32_t max_freq)
{
    if (samples == NULL || count < 8 || count > PITCH_MAX_WINDOW ||
        sample_rate == 0 || min_freq == 0 || max_freq <= min_freq) {
        return 0;
    }

    /* Remove DC (window mean) */
    int32_t sum = 0;
    for (size_t i = 0; i < count; i++) sum += samples[i];
    int32_t mean = sum / (int32_t)count;

    int32_t energy = 0;
    for (size_t i = 0; i < count; i++) {
        s_x[i] = (int16_t)((int32_t)samples[i] - mean);
        energy += (int32_t)s_x[i] * s_x[i];
    }
    if (energy < (int32_t)count * 16) {      /* RMS < 4/128: silence */
        return 0;
    }

    /* Lag range. Need >= half the window overlapping at the longest lag. */
    int32_t min_lag = (int32_t)(sample_rate / max_freq);
    int32_t max_lag = (int32_t)(sample_rate / min_freq);
    if (min_lag < 2) min_lag = 2;
    if (max_lag > (int32_t)count / 2 - 1) max_lag = (int32_t)count / 2 - 1;
    if (min_lag >= max_lag) return 0;

    /* r[lag] for lag in [min_lag-1, max_lag+1] (neighbours for interpolation) */
    int32_t lo = min_lag - 1, hi = max_lag + 1;
    float best = 0.0f;
    for (int32_t lag = lo; lag <= hi; lag++) {
        float ab = 0, aa = 0, bb = 0;
        for (int32_t i = 0; i < (int32_t)count - lag; i++) {
            float a = s_x[i], b = s_x[i + lag];
            ab += a * b; aa += a * a; bb += b * b;
        }
        float r = (aa > 0 && bb > 0) ? ab / sqrtf(aa * bb) : 0.0f;
        s_r[lag] = r;
        if (lag >= min_lag && lag <= max_lag && r > best) best = r;
    }
    if (best < 0.5f) return 0;               /* noise / unvoiced */

    /* First local maximum within 10% of the best: shortest period wins. */
    for (int32_t lag = min_lag; lag <= max_lag; lag++) {
        if (s_r[lag] >= 0.9f * best &&
            s_r[lag] >= s_r[lag - 1] && s_r[lag] >= s_r[lag + 1]) {
            float a = s_r[lag - 1], b = s_r[lag], c = s_r[lag + 1];
            float den = a - 2.0f * b + c;
            float delta = (den < -1e-6f) ? 0.5f * (a - c) / den : 0.0f;
            float period = (float)lag + delta;
            return (uint32_t)((float)sample_rate / period + 0.5f);
        }
    }
    return 0;
}
