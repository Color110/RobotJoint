#include "bsp_led.h"
#include "main.h"

/* 假设LED为低电平点亮 */
#define LED_ON_LEVEL   GPIO_PIN_RESET
#define LED_OFF_LEVEL  GPIO_PIN_SET

typedef struct {
    GPIO_TypeDef *port;
    uint16_t      pin;
} Led_Hw;

static const Led_Hw s_led_hw[LED_NUM] = {
    [LED1] = { LED1_GPIO_Port, LED1_Pin },  /* ← main.h 的宏只用在这里 */
    [LED2] = { LED2_GPIO_Port, LED2_Pin },
};

static inline void led_write(ledId id, GPIO_PinState lv)
{
    if (id < LED_NUM)
        HAL_GPIO_WritePin(s_led_hw[id].port, s_led_hw[id].pin, lv);
}

void BSP_LED_Init(void)
{
    for (ledId i = LED1; i < LED_NUM; i++) {
        BSP_LED_Off(i);
    }
}

void BSP_LED_On(ledId id)
{
    led_write(id, LED_ON_LEVEL);
}

void BSP_LED_Off(ledId id)
{
    led_write(id, LED_OFF_LEVEL);
}

     

void BSP_LED_Toggle(ledId id)
{
    if (id < LED_NUM)
        HAL_GPIO_TogglePin(s_led_hw[id].port, s_led_hw[id].pin);
}
