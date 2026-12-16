#include "task_diagnostics.h"
#include "health_monitor.h"
#include "bsp_uart.h"
#include "task.h"

#include <stdio.h>
#include "task_manager.h"
volatile uint32_t g_uart_tx_started;

volatile uint32_t g_uart_tx_drop;


void Task_Telemetry_Run(void *arg)
{
    (void)arg;

    static char line[320];

    TickType_t last =
        xTaskGetTickCount();

    const TickType_t period =
        pdMS_TO_TICKS(1000);

    for (;;)
    {
        HealthSnapshot_t h;

        Health_Read(&h);
        TaskDiagSnapshot_t d = {0};

        bool valid =
            TaskManager_ReadSnapshot(&d);

        const HealthSlot_t *a =
            &h.slots[HEALTH_SUPERVISOR];

        const HealthSlot_t *b =
            &h.slots[HEALTH_SERVICE];


        /* 格式化诊断数据 */

        int n = snprintf(
            line,
            sizeof(line),

            "health=%08lX/%08lX "
            "state=%lu fault=%08lX "
            "cnt=%lu/%lu "
            "exec=%lu/%lu "
            "jitter=%lu/%lu "
            "late=%lu/%lu diag=%u/%lu "
            "stack=%lu/%lu/%lu/%lu\r\n",    

            (unsigned long)h.active,
            (unsigned long)h.latched,

            (unsigned long)a->state,
            (unsigned long)a->faults,

            (unsigned long)a->completed,
            (unsigned long)b->completed,

            (unsigned long)a->max_elapsed,
            (unsigned long)b->max_elapsed,

            (unsigned long)a->max_period_error,
            (unsigned long)b->max_period_error,

            (unsigned long)a->no_delay,
            (unsigned long)b->no_delay,
            (unsigned int)valid,

            (unsigned long)d.samples,

            (unsigned long)d.tasks[TASK_SERVICE].min_free_bytes,
            (unsigned long)d.tasks[TASK_SUPERVISOR].min_free_bytes,
            (unsigned long)d.tasks[TASK_SAFETY].min_free_bytes,
            (unsigned long)d.tasks[TASK_TELEMETRY].min_free_bytes
        );


        /* 异步发送 */

        if (n > 0 &&
            (size_t)n < sizeof(line) &&
            BSP_UART_TrySend(
                line,
                (uint16_t)n
            ))
        {
            ++g_uart_tx_started;
        }
        else
        {
            ++g_uart_tx_drop;
        }


        /* 固定周期调度 */

        if (xTaskDelayUntil(&last, period)
                == pdFALSE)
        {
            vTaskDelay(period);

            last = xTaskGetTickCount();
        }
    }
}
