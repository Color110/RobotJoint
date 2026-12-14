#include "command_buffer.h"
#include "FreeRTOS.h"   // 必须放在 queue.h 之前
#include "queue.h"
#include <stddef.h>


/* 两个队列控制块 */
static StaticQueue_t cmd_cb;
static StaticQueue_t display_cb;


/* 两个队列数据存储区 */
static uint8_t cmd_mem[
    COMMAND_CAPACITY * sizeof(Command_t)
];

static uint8_t display_mem[
    sizeof(DisplayMode_t)
];


/* 队列句柄 */
static QueueHandle_t cmd_q;
static QueueHandle_t display_q;


/* 初始化 */
bool CommandBuffer_Init(void)
{
    cmd_q = xQueueCreateStatic(
        COMMAND_CAPACITY,
        sizeof(Command_t),
        cmd_mem,
        &cmd_cb
    );

    display_q = xQueueCreateStatic(
        1,
        sizeof(DisplayMode_t),
        display_mem,
        &display_cb
    );

    if (cmd_q == NULL ||
        display_q == NULL)
    {
        return false;
    }

    return Display_Publish(
        DISPLAY_OFF
    );
}


/* 发送指令 */
bool CommandBuffer_Send(
    const Command_t *cmd)
{
    return xQueueSend(
        cmd_q,
        cmd,
        0
    ) == pdPASS;
}


/* 接收指令 */
bool CommandBuffer_Receive(Command_t *cmd)
{
    return xQueueReceive(
        cmd_q,
        cmd,
        0
    ) == pdPASS;
}


/* 发布最新显示状态 */
bool Display_Publish(DisplayMode_t mode)
{
    return xQueueOverwrite(
        display_q,
        &mode
    ) == pdPASS;
}


/* 读取显示状态 */
bool Display_Read(DisplayMode_t *mode)
{
    return xQueueReceive(
        display_q,
        mode,
        0
    ) == pdPASS;
}
