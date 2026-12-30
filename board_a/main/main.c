#include <stdbool.h>
#include <string.h>
#include "driver/uart.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define LINK UART_NUM_1
static const char *TAG = "board_a";

static bool receive_pong(void)
{
    static const char expected[] = "PONG\n";
    TickType_t remaining = pdMS_TO_TICKS(1000);
    TimeOut_t timeout;
    vTaskSetTimeOutState(&timeout);
    for (size_t i = 0; i < sizeof(expected) - 1; ++i) {
        char byte;
        if (xTaskCheckForTimeOut(&timeout, &remaining) ||
            uart_read_bytes(LINK, &byte, 1, remaining) != 1 || byte != expected[i]) {
            return false;
        }
    }
    return true;
}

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
    unsigned success = 0, failed = 0, streak = 0;
    TickType_t cycle = xTaskGetTickCount();
    for (;;) {
        ESP_ERROR_CHECK(uart_flush_input(LINK));
        int sent = uart_write_bytes(LINK, "PING\n", 5);
        if (sent == 5) {
            ESP_LOGI(TAG, "TX PING");
        }
        if (sent == 5 && receive_pong()) {
            ++success;
            ++streak;
            ESP_LOGI(TAG, "RX PONG success=%u failed=%u streak=%u", success, failed, streak);
        } else {
            ++failed;
            streak = 0;
            ESP_LOGW(TAG, "Invalid or missing reply success=%u failed=%u streak=0", success, failed);
        }
        xTaskDelayUntil(&cycle, pdMS_TO_TICKS(2000));
    }
}
