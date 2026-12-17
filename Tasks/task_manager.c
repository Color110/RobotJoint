#include "task_manager.h"

#include "task_service.h"
#include "task_supervisor.h"

#include <stddef.h>
#include "task_diagnostics.h"

#include "semphr.h"
#include "system_sync.h"

static StaticSemaphore_t diag_mutex_cb;

static SemaphoreHandle_t diag_mutex;

static bool diag_valid;

volatile uint32_t g_task_diag_publish_drop;

/* 任务句柄 */

static TaskHandle_t handles[TASK_COUNT];


/* 静态任务控制块 */

static StaticTask_t service_tcb;

static StaticTask_t supervisor_tcb;

static StaticTask_t safety_tcb;

static StaticTask_t telemetry_tcb;

/* 静态任务栈 */

static StackType_t service_stack[256];

static StackType_t supervisor_stack[512];

static StaticTask_t xIdleTaskTCB;
static StackType_t uxIdleTaskStack[configMINIMAL_STACK_SIZE];
static StackType_t safety_stack[256];

static StackType_t telemetry_stack[512];

/* 任务诊断信息 */

volatile TaskDiag_t g_task_diag[TASK_COUNT];

volatile uint32_t g_task_diag_samples;

void vApplicationGetIdleTaskMemory(StaticTask_t **ppxIdleTaskTCBBuffer,
                                   StackType_t **ppxIdleTaskStackBuffer,
                                   uint32_t *pulIdleTaskStackSize)
{
    *ppxIdleTaskTCBBuffer = &xIdleTaskTCB;
    *ppxIdleTaskStackBuffer = uxIdleTaskStack;
    *pulIdleTaskStackSize = configMINIMAL_STACK_SIZE;
}

/* 定义定时器任务的 TCB 和 堆栈 */
static StaticTask_t xTimerTaskTCB;
static StackType_t xTimerTaskStack[configTIMER_TASK_STACK_DEPTH];

/* 实现定时器任务内存分配回调 */
void vApplicationGetTimerTaskMemory(StaticTask_t **ppxTimerTaskTCBBuffer,
                                    StackType_t **ppxTimerTaskStackBuffer,
                                    uint32_t *pulTimerTaskStackSize)
{
    *ppxTimerTaskTCBBuffer = &xTimerTaskTCB;
    *ppxTimerTaskStackBuffer = xTimerTaskStack;
    *pulTimerTaskStackSize = configTIMER_TASK_STACK_DEPTH;
}
/* Service任务入口 */

static void ServiceEntry(void *arg)
{
    (void)arg;

    Task_Service_Run();

    configASSERT(0);

    for (;;)
    {
    }
}


/* Supervisor任务入口 */

static void SupervisorEntry(void *arg)
{
    (void)arg;

    Task_Supervisor_Run();

    configASSERT(0);

    for (;;)
    {
    }
}
static void SafetyEntry(void *arg)
{
    (void)arg;

    Task_Safety_Run(arg);

    configASSERT(0);

    for (;;)
    {
    }
}
static void TelemetryEntry(void *arg)
{
    (void)arg;

    Task_Telemetry_Run(arg);

    configASSERT(0);

    for (;;)
    {
    }
}

/* 创建所有业务任务 */

bool TaskManager_Init(void)
{
    diag_mutex = xSemaphoreCreateMutexStatic(
        &diag_mutex_cb
    );

    if (diag_mutex == NULL)
    {
        return false;
    }
    handles[TASK_SERVICE] =
        xTaskCreateStatic(
            ServiceEntry,
            "Service",
            256,
            NULL,
            1,
            service_stack,
            &service_tcb
        );

    handles[TASK_SUPERVISOR] =
        xTaskCreateStatic(
            SupervisorEntry,
            "Supervisor",
            512,
            NULL,
            5,
            supervisor_stack,
            &supervisor_tcb
        );
    handles[TASK_SAFETY] =
    xTaskCreateStatic(
            SafetyEntry,
            "Safety",
            256,
            NULL,
            6,
            safety_stack,
            &safety_tcb
        );

    handles[TASK_TELEMETRY] =
        xTaskCreateStatic(
            TelemetryEntry,
            "Telemetry",
            512,
            NULL,
            2,
            telemetry_stack,
            &telemetry_tcb
        );

    return handles[TASK_SERVICE] != NULL &&
           handles[TASK_SUPERVISOR] != NULL&&
           handles[TASK_SAFETY] != NULL &&
           handles[TASK_TELEMETRY] != NULL;
}




/* 获取任务句柄 */

TaskHandle_t TaskManager_GetHandle(TaskId_t id)
{
    if ((unsigned)id >= TASK_COUNT)
    {
        return NULL;
    }

    return handles[id];
}


void TaskManager_Sample(void)
{
    TaskDiag_t local[TASK_COUNT] = {0};

    /* 1. 在锁外采集诊断数据 */

    for (unsigned i = 0; i < TASK_COUNT; ++i)
    {
        TaskHandle_t h = handles[i];

        if (h == NULL)
            continue;

        local[i].state =
            eTaskGetState(h);

        local[i].priority =
            uxTaskPriorityGet(h);

        local[i].min_free_bytes =
            (uint32_t)(
                uxTaskGetStackHighWaterMark(h)
                * sizeof(StackType_t)
            );
    }


    /* 2. 尝试获取互斥锁 */

    if (xSemaphoreTake(diag_mutex, 0)
            != pdTRUE)
    {
        ++g_task_diag_publish_drop;

        return;
    }


    /* 3. 发布完整诊断数据 */

    for (unsigned i = 0; i < TASK_COUNT; ++i)
    {
        g_task_diag[i] = local[i];
    }

    ++g_task_diag_samples;
    bool first = !diag_valid;

    diag_valid = true;


    /* 4. 释放互斥锁 */

    BaseType_t ok = xSemaphoreGive(diag_mutex);

    configASSERT(ok == pdTRUE);

    (void)ok;
    if (first && ok == pdTRUE)
    {
        SystemSync_Mark(
            SYNC_DIAG_READY
        );
    }
}
bool TaskManager_ReadSnapshot(
    TaskDiagSnapshot_t *out)
{
    if (out == NULL ||
        diag_mutex == NULL)
    {
        return false;
    }


    /* 1. 获取互斥锁 */

    if (xSemaphoreTake(diag_mutex, 0)
            != pdTRUE)
    {
        return false;
    }


    /* 2. 复制共享诊断数据 */

    bool valid = diag_valid;

    if (valid)
    {
        for (unsigned i = 0; i < TASK_COUNT; ++i)
        {
            out->tasks[i] = g_task_diag[i];
        }

        out->samples = g_task_diag_samples;
    }


    /* 3. 释放互斥锁 */

    BaseType_t ok = xSemaphoreGive(diag_mutex);

    configASSERT(ok == pdTRUE);

    (void)ok;

    return valid;
}