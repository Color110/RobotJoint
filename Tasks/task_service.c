#include "task_service.h"

#include "bsp_led.h"
#include "bsp_key.h"

#include "task_manager.h"
#include "profiler.h"
#include "command_buffer.h"

#include "main.h"
#include "FreeRTOS.h"
#include "task.h"
#include "health_monitor.h"
#include "uart_console.h"
/* 仅用于断电故障注入实验 */
volatile uint32_t g_demo_skip_service_beat;

/* 按键事件统计 */

volatile uint32_t g_key1_press;
volatile uint32_t g_key1_release;

volatile uint32_t g_key2_press;
volatile uint32_t g_key2_release;


/* 实时性诊断 */

volatile uint32_t g_service_overruns;

volatile ProfilerStats_t g_service_perf;


/* 指令发送诊断 */

volatile uint32_t g_cmd_tx_ok;

volatile uint32_t g_cmd_tx_fail;

//linshi
volatile uint32_t g_test_notify_count;

static uint32_t seq;


/* 生成并发送按键指令 */

static void SendKey(
    CommandType_t type,
    TickType_t now)
{
    Command_t cmd = {
        type,
        now,
        ++seq
    };

    if (CommandBuffer_Send(&cmd))
    {
        ++g_cmd_tx_ok;
    }
    else
    {
        ++g_cmd_tx_fail;
    }
}


void Task_Service_Run(void)
{
    const TickType_t period =
        pdMS_TO_TICKS(5);

    const uint32_t nominal =
        (SystemCoreClock / configTICK_RATE_HZ)
        * (uint32_t)period;

    TickType_t last =
        xTaskGetTickCount();

    TickType_t blink = last;
    TickType_t diag = last;

    DisplayMode_t mode = DISPLAY_OFF;

    DisplayMode_t next_mode;

    bool led_on = false;

    BSP_LED_Init();

    BSP_Key_Init(HAL_GetTick());


    for (;;)
    {
        /* 1. 开始性能统计 */

        uint32_t start = Profiler_Begin(
            &g_service_perf,
            nominal
        );

        TickType_t now =
            xTaskGetTickCount();

        uint32_t ms = HAL_GetTick();


        /* 2. 扫描按键 */

        KeyEvent_t e1 =
            BSP_Key_Poll(KEY_1, ms);

        KeyEvent_t e2 =
            BSP_Key_Poll(KEY_2, ms);

        /* 3. 发送按键事件 */

        if (e1 == KEY_EVENT_PRESS)
        {
            ++g_key1_press;

            SendKey(CMD_KEY1_PRESS, now);
        }

        if (e2 == KEY_EVENT_PRESS)
        {
            ++g_key2_press;

            SendKey(CMD_KEY2_PRESS, now);
        }

        if (e1 == KEY_EVENT_RELEASE)
        {
            ++g_key1_release;
        }

        if (e2 == KEY_EVENT_RELEASE)
        {
            ++g_key2_release;
        }


        /* 接收最新状态 */

        if (Display_Read(&next_mode) &&
            next_mode != mode)
        {
            mode = next_mode;

            led_on = (mode == DISPLAY_ON);

            blink = now;
        }

        else
        {
            TickType_t interval = 0;

            /* 根据当前模式确定闪烁周期 */

            switch (mode)
            {
                case DISPLAY_HEARTBEAT:

                    interval =
                        pdMS_TO_TICKS(500);

                    break;


                case DISPLAY_ARMED:

                    interval =
                        pdMS_TO_TICKS(250);

                    break;


                case DISPLAY_STOPPING:

                    interval =
                        pdMS_TO_TICKS(50);

                    break;


                case DISPLAY_FAULT:

                    interval =
                        pdMS_TO_TICKS(100);

                    break;


                default:
                    break;
            }


            /* 非阻塞LED闪烁 */

            if (interval != 0 &&
                (TickType_t)(now - blink)
                    >= interval)
            {
                led_on = !led_on;

                blink = now;
            }
        }

        /* 6. 执行LED硬件操作 */

        if (led_on)
        {
            BSP_LED_On(LED1);
        }
        else
        {
            BSP_LED_Off(LED1);
        }


        /* 7. 任务诊断 */

        if ((TickType_t)(now - diag)
                >= pdMS_TO_TICKS(1000))
        {
            TaskManager_Sample();

            diag = now;
        }
        
        /* 处理串口接收数据 */
        Console_Poll();

        /* 8. 结束性能统计 */

        Profiler_End(
            &g_service_perf,
            start
        );

        if (!g_demo_skip_service_beat)
        {
            Health_Report(
                HEALTH_SERVICE,
                g_service_perf.max_elapsed,
                g_service_perf.max_period_error,
                g_service_overruns,
                0U,
                0U
            );
        }

        /* 9. 周期调度 */

        if (xTaskDelayUntil(&last, period)
                == pdFALSE)
        {
            ++g_service_overruns;

            vTaskDelay(period);

            last = xTaskGetTickCount();
        }
    }
}
