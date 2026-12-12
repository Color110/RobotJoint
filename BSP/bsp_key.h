#ifndef BSP_KEY_H
#define BSP_KEY_H

#include <stdbool.h>
#include <stdint.h>

typedef enum
{
    KEY_1 = 0,
    KEY_2,
    KEY_COUNT
} KeyId_t;

typedef enum
{
    KEY_EVENT_NONE = 0,
    KEY_EVENT_PRESS,
    KEY_EVENT_RELEASE
} KeyEvent_t;

/* 初始化按键驱动 */
void BSP_Key_Init(uint32_t now_ms);

/* 扫描一个按键并返回本次事件 */
KeyEvent_t BSP_Key_Poll(
    KeyId_t id,
    uint32_t now_ms
);

/* 获取消抖后的稳定状态 */
bool BSP_Key_IsPressed(KeyId_t id);

#endif
