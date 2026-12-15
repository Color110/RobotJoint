#include "bsp_uart.h"
#include "usart.h"

#include <string.h>

static uint8_t tx_buffer[256];

bool BSP_UART_TrySend(
    const char *data,
    uint16_t len)
{
    if (data == NULL ||
        len == 0U ||
        len > sizeof(tx_buffer))
    {
        return false;
    }

    /* 上一次发送尚未结束 */
    if (HAL_UART_GetState(&huart1)
            != HAL_UART_STATE_READY)
    {
        return false;
    }

    /* 复制到长期有效的发送缓冲区 */
    memcpy(tx_buffer, data, len);

    return HAL_UART_Transmit_IT(
        &huart1,
        tx_buffer,
        len
    ) == HAL_OK;
}
