#ifndef DAC_OUT_H
#define DAC_OUT_H

#include <stdint.h>
#include <stddef.h>
#include <esp_err.h>

/*
 * Play unsigned 8-bit mono PCM through the ESP32's built-in 8-bit DAC (DMA).
 *   DAC_BRIDGE 0: GPIO26 only (piezo/speaker between GPIO26 and GND)
 *   DAC_BRIDGE 1: GPIO25 = signal, GPIO26 = inverted signal; wire ONE piezo or
 *                 speaker between GPIO25 and GPIO26 for ~2x the voltage swing.
 * The DAC DMA needs >= 19.6 kHz, so low sample rates are linearly upsampled.
 * Blocks until the whole clip has been queued to the DMA.
 */
#ifndef DAC_BRIDGE
#define DAC_BRIDGE 0
#endif

/* Pure helper (host-testable): expand one input chunk into DAC bytes.
 * *prev carries the last input sample between calls. Returns bytes written. */
size_t dac_expand(const uint8_t *in, size_t n, uint32_t k, int gain_q8,
                  int *prev, uint8_t *out);

esp_err_t dac_out_play(const uint8_t *pcm, size_t n, uint32_t rate);

#endif
