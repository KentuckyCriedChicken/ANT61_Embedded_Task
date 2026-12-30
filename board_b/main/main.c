#include <stdbool.h>
#include <string.h>
#include "driver/uart.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define LINK UART_NUM_1
static const char *TAG = "board_b";

static void init_uart(void)
{
    const uart_config_t config = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    ESP_ERROR_CHECK(uart_param_config(LINK, &config));
    ESP_ERROR_CHECK(uart_set_pin(LINK, 17, 18, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
    ESP_ERROR_CHECK(uart_driver_install(LINK, 256, 0, 0, NULL, 0));
}

void app_main(void)
{
    init_uart();
    char line[16];
    size_t length = 0;
    bool oversized = false;
    for (;;) {
        char byte;
        if (uart_read_bytes(LINK, &byte, 1, portMAX_DELAY) != 1) {
            continue;
        }
        if (byte == '\n') {
            if (!oversized && length == 4 && memcmp(line, "PING", 4) == 0) {
                ESP_LOGI(TAG, "RX PING");
                if (uart_write_bytes(LINK, "PONG\n", 5) == 5) {
                    ESP_LOGI(TAG, "TX PONG");
                } else {
                    ESP_LOGE(TAG, "PONG write failed");
                }
            } else {
                ESP_LOGW(TAG, "Rejected %s request", oversized ? "oversized" : "invalid");
            }
            length = 0;
            oversized = false;
        } else if (length < sizeof(line)) {
            line[length++] = byte;
        } else {
            // Discard through the delimiter so a suffix cannot become a new request.
            oversized = true;
        }
    }
}
