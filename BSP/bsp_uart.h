#ifndef BSP_UART_H
#define BSP_UART_H

#include <stdbool.h>
#include <stdint.h>

bool BSP_UART_TrySend(
    const char *data,
    uint16_t len
);

#endif
