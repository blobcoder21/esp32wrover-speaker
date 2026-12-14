#include "serial_rx.h"

#include <string.h>
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "driver/uart.h"
#include "driver/gpio.h"
#include "freertos/task.h"

static const char *TAG = "serial_rx";

static uint8_t *s_psram_buf = NULL;
static size_t   s_psram_len = 0;

esp_err_t serial_rx_init(void)
{
    uart_config_t uart_cfg = {
        .baud_rate   = 460800,
        .data_bits   = UART_DATA_8_BITS,
        .parity      = UART_PARITY_DISABLE,
        .stop_bits   = UART_STOP_BITS_1,
        .flow_ctrl   = UART_HW_FLOWCTRL_DISABLE,
        .source_clk  = UART_SCLK_APB,
    };

    ESP_ERROR_CHECK(uart_driver_install(UART_NUM_0, 1024, 0, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(UART_NUM_0, &uart_cfg));
    /* Default pins: GPIO 1 = TX, GPIO 3 = RX (UART0 on ESP32) */
    ESP_ERROR_CHECK(uart_set_pin(UART_NUM_0,
                                 GPIO_NUM_1, GPIO_NUM_3,
                                 UART_PIN_NO_CHANGE,
                                 UART_PIN_NO_CHANGE));
    ESP_ERROR_CHECK(uart_flush(UART_NUM_0));

    s_psram_buf = (uint8_t *)heap_caps_malloc(SERIAL_RX_MAX_SIZE,
                                              MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (s_psram_buf == NULL) {
        ESP_LOGE(TAG, "failed to allocate %d bytes in PSRAM", SERIAL_RX_MAX_SIZE);
        return ESP_ERR_NO_MEM;
    }

    ESP_LOGI(TAG, "serial RX ready on UART0 (RX=GPIO3, TX=GPIO1, baud=460800)");
    ESP_LOGI(TAG, "waiting for WAV file (max %d bytes, terminator 'STOP\\n')",
             SERIAL_RX_MAX_SIZE);
    return ESP_OK;
}

esp_err_t serial_rx_receive(uint8_t **out_buf, size_t *out_len)
{
    if (out_buf == NULL || out_len == NULL || s_psram_buf == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    uint8_t stage[256];   /* SRAM staging buffer */
    size_t  total = 0;

    uart_flush(UART_NUM_0);

    for (;;) {
        int len = uart_read_bytes(UART_NUM_0, stage, sizeof(stage),
                                  pdMS_TO_TICKS(200));
        if (len < 0) {
            ESP_LOGE(TAG, "uart_read_bytes error");
            return ESP_FAIL;
        }

        if (len > 0) {
            if (total + (size_t)len > SERIAL_RX_MAX_SIZE) {
                ESP_LOGW(TAG, "buffer full (%d bytes), truncating", total);
                break;
            }
            memcpy(s_psram_buf + total, stage, (size_t)len);
            total += (size_t)len;

            /* Check for terminator at end of accumulated buffer */
            if (total >= SERIAL_STOP_LEN &&
                memcmp(s_psram_buf + total - SERIAL_STOP_LEN,
                       SERIAL_STOP_MARKER, SERIAL_STOP_LEN) == 0) {
                total -= SERIAL_STOP_LEN;  /* strip the marker */
                ESP_LOGI(TAG, "received STOP marker; %d bytes of audio", total);
                break;
            }
        }

        if (len == 0 && total == 0) {
            /* still waiting for first byte; keep looping */
            continue;
        }
        if (len == 0 && total > 0) {
            /* brief gap mid-stream; keep waiting for more or STOP */
            continue;
        }
    }

    s_psram_len = total;
    *out_buf = s_psram_buf;
    *out_len = total;
    return ESP_OK;
}

void serial_rx_free(uint8_t *buf)
{
    if (buf == s_psram_buf) {
        heap_caps_free(s_psram_buf);
        s_psram_buf = NULL;
        s_psram_len = 0;
    }
}
