#ifndef TASK_MANAGER_H
#define TASK_MANAGER_H

#include "FreeRTOS.h"
#include "task.h"

#include <stdbool.h>
#include <stdint.h>

typedef enum
{
    TASK_SERVICE = 0,
    TASK_SUPERVISOR,
    TASK_SAFETY,
    TASK_TELEMETRY,
    TASK_COUNT

} TaskId_t;


typedef struct
{
    eTaskState state;

    UBaseType_t priority;

    uint32_t min_free_bytes;

} TaskDiag_t;

typedef struct
{
    TaskDiag_t tasks[TASK_COUNT];

    uint32_t samples;

} TaskDiagSnapshot_t;


/* 读取一份完整诊断快照 */

bool TaskManager_ReadSnapshot(
    TaskDiagSnapshot_t *out
);


/* 发布失败次数 */

extern volatile uint32_t
    g_task_diag_publish_drop;

/* 调试诊断数据 */

extern volatile TaskDiag_t
    g_task_diag[TASK_COUNT];

extern volatile uint32_t
    g_task_diag_samples;


/* 创建所有正式任务 */
bool TaskManager_Init(void);


/* 获取指定任务句柄 */
TaskHandle_t TaskManager_GetHandle(
    TaskId_t id
);


/* 采集任务诊断信息 */
void TaskManager_Sample(void);

#endif
