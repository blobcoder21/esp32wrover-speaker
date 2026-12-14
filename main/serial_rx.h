#ifndef SERIAL_RX_H
#define SERIAL_RX_H

#include <stdint.h>
#include <stddef.h>
#include <esp_err.h>

/*
 * Receive a WAV file over UART0 (default pins: GPIO 3 = RX, GPIO 1 = TX)
 * into PSRAM, then play it back.
 *
 * Wire your CH340G: TX -> GPIO 3, RX -> GPIO 1, GND -> GND.
 * UART baud = CONFIG_ESP_CONSOLE_UART_BAUDRATE (sender and monitor must use it too).
 */

#define SERIAL_RX_MAX_SIZE   (8 * 1024 * 1024) /* upper bound; real cap = largest free PSRAM block - 64 KiB */
#define SERIAL_RX_UART_BUF   (16 * 1024)       /* HW FIFO is 128 B; 1 KiB overran during PSRAM writes */
#define SERIAL_STOP_MARKER   "STOP\n"
#define SERIAL_STOP_LEN      5

/*
 * Initialise UART0 driver. Allocate PSRAM buffer.
 */
esp_err_t serial_rx_init(void);

/*
 * Blocking receive. Reads UART until SERIAL_STOP_MARKER is seen or the
 * PSRAM buffer fills. Returns buffer pointer (in PSRAM) and byte count
 * excluding the STOP marker. Caller frees with serial_rx_free().
 */
esp_err_t serial_rx_receive(uint8_t **out_buf, size_t *out_len);

/* Free the PSRAM buffer allocated by serial_rx_receive(). */
void serial_rx_free(uint8_t *buf);

#endif /* SERIAL_RX_H */
