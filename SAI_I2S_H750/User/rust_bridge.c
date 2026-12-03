#include "main.h"
#include "usart.h"

int32_t rust_uart_write(const uint8_t *data, uint16_t length)
{
    return (int32_t)HAL_UART_Transmit(&huart2, data, length, 1000U);
}

int32_t rust_uart_write2(const uint8_t *data, uint16_t length)
{
    return (int32_t)HAL_UART_Transmit(&huart2, data, length, 1000U);
}
