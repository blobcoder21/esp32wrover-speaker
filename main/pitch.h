#ifndef PITCH_H
#define PITCH_H

#include <stdint.h>
#include <stddef.h>

/* Largest window pitch_detect() accepts, in samples. */
#define PITCH_MAX_WINDOW 512

/*
 * Dominant-frequency estimate from unsigned 8-bit mono PCM (silence = 128).
 *
 * Normalised autocorrelation, first strong peak (avoids octave-down errors),
 * parabolic interpolation for sub-sample lag accuracy.
 * Not re-entrant (uses static scratch buffers).
 *
 * Returns Hz, or 0 for silence / no clear pitch.
 */
uint32_t pitch_detect(const uint8_t *samples, size_t count,
                      uint32_t sample_rate,
                      uint32_t min_freq, uint32_t max_freq);

#endif /* PITCH_H */
