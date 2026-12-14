#ifndef PITCH_H
#define PITCH_H

#include <stdint.h>
#include <stddef.h>

/*
 * Dominant-frequency extraction from 8-bit unsigned PCM samples.
 *
 * Uses autocorrelation (lightweight, no FFT tables needed) to find the
 * fundamental period of a windowed block of samples. Best suited to
 * tonal/melodic content — exactly what passive piezo buzzers reproduce
 * best near their ~2–4 kHz resonance.
 *
 * Input samples are unsigned 8-bit (0–255, silence = 128). They are
 * centred by subtracting 128 internally.
 */

/*
 * Analyse one block of PCM samples and return the dominant frequency.
 *
 * samples   – pointer to count uint8_t samples (0–255, unsigned PCM)
 * count     – number of samples in the block
 * sample_rate – Hz (e.g., 8000)
 * min_freq  – lowest frequency to consider (Hz)
 * max_freq  – highest frequency to consider (Hz)
 *
 * Returns dominant frequency in Hz, or 0 if no clear pitch is found.
 */
uint32_t pitch_detect(const uint8_t *samples, size_t count,
                      uint32_t sample_rate,
                      uint32_t min_freq, uint32_t max_freq);

#endif /* PITCH_H */
