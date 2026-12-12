#include "task_supervisor.h"
#include "FreeRTOS.h"
#include "task.h"
#include <stdint.h>


volatile uint32_t g_supervisor_count;

volatile uint32_t g_supervisor_overruns;


void Task_Supervisor_Run(void)
{
    const TickType_t period =
        pdMS_TO_TICKS(2);

    TickType_t last =
        xTaskGetTickCount();

    for (;;)
    {
        ++g_supervisor_count;

        /*
         * 后续增加：
         * StateMachine_Update();
         * Joint_ProcessCommand();
         */

        if (xTaskDelayUntil(&last, period)
                == pdFALSE)
        {
            ++g_supervisor_overruns;

            last = xTaskGetTickCount();

            vTaskDelay(period);

            last = xTaskGetTickCount();
        }
    }
}