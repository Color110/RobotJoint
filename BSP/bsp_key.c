#include "bsp_key.h"
#include "board_config.h"

#define DEBOUNCE_MS 20U

// typedef struct {
//     GPIO_TypeDef *port;
//     uint16_t      pin;
// } Led_Hw;

// static const Led_Hw s_led_hw[LED_NUM] = {
//     [LED1] = { LED1_GPIO_Port, LED1_Pin },  /* ← main.h 的宏只用在这里 */
//     [LED2] = { LED2_GPIO_Port, LED2_Pin },
// };

// static inline void led_write(ledId id, GPIO_PinState lv)
// {
//     if (id < LED_NUM)
//         HAL_GPIO_WritePin(s_led_hw[id].port, s_led_hw[id].pin, lv);
// }

typedef struct
{
    bool candidate;
    bool stable;
    uint32_t since;

} KeyState_t;

static KeyState_t keys[KEY_COUNT];

/* 读取原始按键逻辑状态 */
static bool ReadPressed(KeyId_t id)
{
    if (id == KEY_1)
    {
        return HAL_GPIO_ReadPin(
            KEY1_GPIO_Port,
            KEY1_Pin
        ) == KEY1_ACTIVE_LEVEL;
    }

    return HAL_GPIO_ReadPin(
        KEY2_GPIO_Port,
        KEY2_Pin
    ) == KEY2_ACTIVE_LEVEL;
}


/* 初始化所有按键 */
void BSP_Key_Init(uint32_t now_ms)
{
    for (unsigned i = 0; i < KEY_COUNT; ++i)
    {
        bool raw = ReadPressed((KeyId_t)i);

        keys[i] = (KeyState_t){
            raw,
            raw,
            now_ms
        };
    }
}


/* 单次按键扫描 */
KeyEvent_t BSP_Key_Poll(
    KeyId_t id,
    uint32_t now_ms)
{
    if ((unsigned)id >= KEY_COUNT)
    {
        return KEY_EVENT_NONE;
    }

    KeyState_t *s = &keys[id];

    bool raw = ReadPressed(id);

    /* 原始输入发生变化，重新计时 */
    if (raw != s->candidate)
    {
        s->candidate = raw;
        s->since = now_ms;
    }

    /* 确认新的稳定状态 */
    if (s->candidate != s->stable &&
        (uint32_t)(now_ms - s->since)
            >= DEBOUNCE_MS)
    {
        s->stable = s->candidate;

        return s->stable
            ? KEY_EVENT_PRESS
            : KEY_EVENT_RELEASE;
    }

    return KEY_EVENT_NONE;
}


/* 获取稳定状态 */
bool BSP_Key_IsPressed(KeyId_t id)
{
    return (unsigned)id < KEY_COUNT
           && keys[id].stable;
}
