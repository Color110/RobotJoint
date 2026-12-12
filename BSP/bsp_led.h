#ifndef BSP_LED_H
#define BSP_LED_H

#include <stdint.h>

typedef enum {
    LED1 = 0,
    LED2,
    LED_NUM
} ledId;

void BSP_LED_Init(void);
void BSP_LED_On(ledId id);
void BSP_LED_Off(ledId id);
void BSP_LED_Toggle(ledId id);

#endif
