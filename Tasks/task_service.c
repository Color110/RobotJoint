#include "task_service.h"

#include "bsp_led.h"
#include "bsp_key.h"
#include "task_manager.h"

#include "main.h"

#include <stdbool.h>
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"  // xTaskDelayUntil 的声明在这里

volatile uint32_t g_key1_press;
volatile uint32_t g_key1_release;

volatile uint32_t g_key2_press;
volatile uint32_t g_key2_release;

volatile uint32_t g_service_overruns;


void Task_Service_Run(void)
{
    const TickType_t period =
        pdMS_TO_TICKS(5);

    TickType_t last =
        xTaskGetTickCount();

    TickType_t blink = last;
    TickType_t diag = last;

    bool heartbeat = true;
    bool led_on = false;

    BSP_LED_Init();

    BSP_Key_Init(HAL_GetTick());


    for (;;)
    {
        TickType_t now =
            xTaskGetTickCount();

        uint32_t ms = HAL_GetTick();


        /* 1. 按键扫描 */

        KeyEvent_t e1 =
            BSP_Key_Poll(KEY_1, ms);

        KeyEvent_t e2 =
            BSP_Key_Poll(KEY_2, ms);


        /* 2. 按键事件统计 */

        if (e1 == KEY_EVENT_PRESS)
            ++g_key1_press;

        if (e1 == KEY_EVENT_RELEASE)
            ++g_key1_release;

        if (e2 == KEY_EVENT_PRESS)
            ++g_key2_press;

        if (e2 == KEY_EVENT_RELEASE)
            ++g_key2_release;


        /* 3. KEY2恢复心跳模式 */

        if (e2 == KEY_EVENT_PRESS)
        {
            heartbeat = true;

            led_on = false;

            blink = now;
        }


        /* 4. KEY1手动控制LED */

        else if (e1 == KEY_EVENT_PRESS)
        {
            led_on = heartbeat
                     ? true
                     : !led_on;

            heartbeat = false;
        }


        /* 5. LED心跳闪烁 */

        else if (heartbeat &&
            (TickType_t)(now - blink)
                >= pdMS_TO_TICKS(500))
        {
            led_on = !led_on;

            blink = now;
        }


        /* 6. 更新LED状态 */

        if (led_on)
            BSP_LED_On(LED1);
        else
            BSP_LED_Off(LED1);


        /* 7. 任务诊断 */

        if ((TickType_t)(now - diag)
                >= pdMS_TO_TICKS(1000))
        {
            TaskManager_Sample();

            diag = now;
        }


        /* 8. 周期调度 */

        if (xTaskDelayUntil(&last, period)
                == pdFALSE)
        {
            ++g_service_overruns;

            last = xTaskGetTickCount();

            vTaskDelay(period);

            last = xTaskGetTickCount();
        }
    }
}
