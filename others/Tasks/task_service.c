#include "task_service.h"
#include "bsp_led.h"
#include "cmsis_os2.h"

void Task_Service_Run(void)
{
    BSP_LED_Init();

    uint32_t next_tick =
        osKernelGetTickCount();

    for (;;)
    {
        BSP_LED_Toggle(LED1);

        next_tick += 500U;

        osDelayUntil(next_tick);
    }
}