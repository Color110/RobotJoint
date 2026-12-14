#ifndef COMMAND_BUFFER_H
#define COMMAND_BUFFER_H

#include "FreeRTOS.h"
#include <stdbool.h>
#include <stdint.h>

#define COMMAND_CAPACITY 8U

/* 指令类型 */
typedef enum
{
    CMD_KEY1_PRESS = 0,
    CMD_KEY2_PRESS

} CommandType_t;


/* 指令数据结构 */
typedef struct
{
    CommandType_t type;

    TickType_t tick;

    uint32_t sequence;

} Command_t;


/* LED显示模式 */
typedef enum
{
    DISPLAY_HEARTBEAT = 0,
    DISPLAY_ON,
    DISPLAY_OFF,
    DISPLAY_ARMED,
    DISPLAY_STOPPING,
    DISPLAY_FAULT
} DisplayMode_t;

bool CommandBuffer_Init(void);

bool CommandBuffer_Send(
    const Command_t *cmd
);

bool CommandBuffer_Receive(
    Command_t *cmd
);

bool Display_Publish(DisplayMode_t mode);

bool Display_Read(DisplayMode_t *mode);

#endif
