#include "task_diagnostics.h"
#include "health_monitor.h"
#include "task_manager.h"
#include "system_sync.h"
#include "bsp_uart.h"
#include "task.h"
#include <stdio.h>
#include "uart_console.h"
#include <string.h>

/* 系统启动诊断 */
volatile uint32_t g_startup_seen;
volatile uint32_t g_startup_timeout;

/* UART DMA发送诊断 */
volatile uint32_t g_uart_tx_started;
volatile uint32_t g_uart_tx_drop;
volatile uint32_t g_uart_tx_done;
volatile uint32_t g_uart_tx_timeout;
volatile uint32_t g_uart_tx_error;
volatile uint32_t g_uart_tx_start_fail;
volatile uint32_t g_uart_tx_locked;

static void SendFrame(const char *data, uint16_t len)
{
    BspUartTxResult_t r = BSP_UART_SendWait(data, len);

    if (r == BSP_UART_TX_OK || r == BSP_UART_TX_TIMEOUT || r == BSP_UART_TX_IRQ_ERROR)
        ++g_uart_tx_started;

    if (r == BSP_UART_TX_OK) {
        ++g_uart_tx_done;
        return;
    }

    ++g_uart_tx_drop;

    if (r == BSP_UART_TX_TIMEOUT) ++g_uart_tx_timeout;
    if (r == BSP_UART_TX_IRQ_ERROR) ++g_uart_tx_error;
    if (r == BSP_UART_TX_START_FAIL) ++g_uart_tx_start_fail;
    if (r == BSP_UART_TX_LOCKED) ++g_uart_tx_locked;
}

void Task_Telemetry_Run(void *arg)
{
    (void)arg;

    static char line[320];

    /* 1. 系统启动同步 */
    (void)BSP_UART_RxStart();
    EventBits_t bits = SystemSync_WaitStartup(pdMS_TO_TICKS(1500));

    g_startup_seen = (uint32_t)(bits & SYNC_ALL_READY);
    g_startup_timeout = ((bits & SYNC_ALL_READY) != SYNC_ALL_READY);

    TickType_t last = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(1000);

    for (;;)
    {
        /* 处理异常接收 */
        BSP_UART_RxServiceFault();

        /* 每周期最多发送两条指令回复 */
        for (unsigned i = 0; i < 2U; ++i) {
            const char *reply = Console_TakeReply();

            if (reply == NULL) break;

            SendFrame(reply, (uint16_t)strlen(reply));
        }

        /* 2. 获取系统诊断快照 */
        HealthSnapshot_t h;
        Health_Read(&h);

        TaskDiagSnapshot_t d = {0};
        bool valid = TaskManager_ReadSnapshot(&d);

        const HealthSlot_t *a = &h.slots[HEALTH_SUPERVISOR];
        const HealthSlot_t *b = &h.slots[HEALTH_SERVICE];

        /* 3. 格式化串口数据 */
        int n = snprintf(line, sizeof(line),
            "health=%08lX/%08lX state=%lu fault=%08lX "
            "cnt=%lu/%lu exec=%lu/%lu jitter=%lu/%lu late=%lu/%lu "
            "diag=%u/%lu stack=%lu/%lu/%lu/%lu boot=%02lX/%lu tx=%lu/%lu\r\n",
            (unsigned long)h.active, (unsigned long)h.latched,
            (unsigned long)a->state, (unsigned long)a->faults,
            (unsigned long)a->completed, (unsigned long)b->completed,
            (unsigned long)a->max_elapsed, (unsigned long)b->max_elapsed,
            (unsigned long)a->max_period_error, (unsigned long)b->max_period_error,
            (unsigned long)a->no_delay, (unsigned long)b->no_delay,
            (unsigned int)valid, (unsigned long)d.samples,
            (unsigned long)d.tasks[TASK_SERVICE].min_free_bytes,
            (unsigned long)d.tasks[TASK_SUPERVISOR].min_free_bytes,
            (unsigned long)d.tasks[TASK_SAFETY].min_free_bytes,
            (unsigned long)d.tasks[TASK_TELEMETRY].min_free_bytes,
            (unsigned long)g_startup_seen, (unsigned long)g_startup_timeout,
            (unsigned long)g_uart_tx_done, (unsigned long)g_uart_tx_drop);

        /* 4. DMA发送 */
        if (n <= 0 || (size_t)n >= sizeof(line))
        {
            ++g_uart_tx_drop;
        }
        else
        {
            //SendFrame(line, (uint16_t)n);
        }

        /* 5. 固定周期调度 */
        if (xTaskDelayUntil(&last, period) == pdFALSE)
        {
            vTaskDelay(period);
            last = xTaskGetTickCount();
        }
    }
}
