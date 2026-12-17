#include "bsp_uart.h"
#include "usart.h"
#include "FreeRTOS.h"
#include "task.h"
#include <stdbool.h>
#include <string.h>

#define UART_TX_DONE       (1UL << 0)   /* 发送完成事件位：bit0，DMA/中断发送结束时由 ISR 置位 */
#define UART_TX_ERROR      (1UL << 1)   /* 发送错误事件位：bit1，出现帧错误/溢出/中止等异常时由 ISR 置位 */
#define UART_TX_TIMEOUT_MS 50U          /* 发送超时时间：50 毫秒，传给 xEventGroupWaitBits 前需经 pdMS_TO_TICKS() 转换 */
/* DMA发送缓冲区 */
static uint8_t tx_buffer[320];

/* 发送任务及事务状态 */
static TaskHandle_t tx_owner;
static volatile bool tx_active;
static bool tx_locked;

/* 中止失败计数 */
volatile uint32_t g_uart_tx_abort_fail;


/* 锁定发送模块并尝试中止当前传输 */
static BspUartTxResult_t LockAndAbort(BspUartTxResult_t reason)
{
    taskENTER_CRITICAL();
    tx_active = false; /* 声明"当前没有正在进行的发送" */
    tx_locked = true;     /* 标记通道处于锁定/异常状态 */
    taskEXIT_CRITICAL();

    if (HAL_UART_AbortTransmit(&huart1) != HAL_OK)
        ++g_uart_tx_abort_fail;

    uint32_t ignored;
    (void)xTaskNotifyWait(UINT32_MAX, UINT32_MAX, &ignored, 0);//把之前发送过程中 ISR 可能已经置上、但还没被消费掉的通知位丢弃掉

    return reason;
}


/* DMA发送并等待结果，仅允许发送任务调用 */
BspUartTxResult_t BSP_UART_SendWait(const char *data, uint16_t len)
{
    /* 1. 参数检查 */
    if (data == NULL || len == 0U || len > sizeof(tx_buffer))
        return BSP_UART_TX_INVALID;

    /* 2. 绑定唯一发送任务 */
    TaskHandle_t self = xTaskGetCurrentTaskHandle();

    if (tx_owner == NULL)
        tx_owner = self;

    if (self != tx_owner)
        return BSP_UART_TX_INVALID;

    if (tx_locked)
        return BSP_UART_TX_LOCKED;

    /* 3. 清理专用通知槽 */
    uint32_t events = 0U;
    (void)xTaskNotifyWait(UINT32_MAX, UINT32_MAX, &events, 0);

    /* 4. 准备DMA发送缓冲区 */
    memcpy(tx_buffer, data, len);
    __DMB();

    /* 5. 开启本次传输的完成通知 */
    taskENTER_CRITICAL();
    tx_active = true;
    taskEXIT_CRITICAL();

    /* 6. 启动DMA发送 */
    if (HAL_UART_Transmit_DMA(&huart1, tx_buffer, len) != HAL_OK)
        return LockAndAbort(BSP_UART_TX_START_FAIL);

    /* 7. 阻塞等待发送完成或错误通知 */
    if (xTaskNotifyWait(0U, UINT32_MAX, &events, pdMS_TO_TICKS(UART_TX_TIMEOUT_MS)) != pdTRUE)
        return LockAndAbort(BSP_UART_TX_TIMEOUT);

    /* 8. 检查发送结果 */
    if ((events & UART_TX_ERROR) != 0U || (events & UART_TX_DONE) == 0U)
        return LockAndAbort(BSP_UART_TX_IRQ_ERROR);

    return BSP_UART_TX_OK;
}


/* ISR上下文中的终止事件通知 */
static void NotifyTxFromISR(uint32_t event)
{
    if (!tx_active || tx_owner == NULL)
        return;

    tx_active = false;

    BaseType_t woken = pdFALSE;

    (void)xTaskNotifyFromISR(tx_owner, event, eSetBits, &woken);
    portYIELD_FROM_ISR(woken);
}


/* UART发送完成回调 */
void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart == &huart1)
        NotifyTxFromISR(UART_TX_DONE);
}


/* UART错误回调 */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart == &huart1)
        NotifyTxFromISR(UART_TX_ERROR);
}
