#include "task_diagnostics.h"
#include "health_monitor.h"
#include "task.h"

void Task_Safety_Run(void *arg)
{
    (void)arg;

    TickType_t boot =
        xTaskGetTickCount();

    TickType_t last = boot;

    const TickType_t period =
        pdMS_TO_TICKS(10);

    for (;;)
    {
        Health_Check(
            xTaskGetTickCount(),
            boot
        );

        if (xTaskDelayUntil(&last, period)
                == pdFALSE)
        {
            vTaskDelay(period);

            last = xTaskGetTickCount();
        }
    }
}
