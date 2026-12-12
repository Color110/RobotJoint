#include "task_supervisor.h"
#include "cmsis_os2.h"
#include <stdint.h>

/* 今日实验观测变量 */
volatile uint32_t g_supervisor_count = 0;

void Task_Supervisor_Run(void)
{
    uint32_t next_tick =
        osKernelGetTickCount();

    for (;;)
    {
        g_supervisor_count++;

        /*
         * 后续在这里调用：
         * StateMachine_Update();
         * Joint_ProcessCommand();
         */

        next_tick += 2U;

        osDelayUntil(next_tick);
    }
}