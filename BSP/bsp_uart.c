#include "bsp_uart.h"
#include "usart.h"
#include "FreeRTOS.h"
#include "task.h"
#include <stdbool.h>
#include <string.h>
#include "ring_buffer.h"

#define RX_DMA_SIZE 256U
#define RX_DMA_MASK (RX_DMA_SIZE - 1U)
#define RX_READ_MAX 64U

/* DMA硬件接收缓冲区 */
static uint8_t rx_dma[RX_DMA_SIZE];

/* 软件环形缓冲区 */
static RingBuffer_t rx_ring;

/* DMA上一次处理的位置 */
static uint32_t rx_pos;

/* 接收状态 */
static volatile bool rx_running;
static bool rx_attempted;
static bool rx_abort_attempted;

/* 接收诊断变量 */
volatile uint32_t g_uart_rx_fault;
volatile uint32_t g_uart_rx_bytes;
volatile uint32_t g_uart_rx_events;
volatile uint32_t g_uart_rx_abort_fail;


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


static void RxFail(uint32_t bits)
{
    g_uart_rx_fault |= bits;
    rx_running = false;
}
/* UART错误回调 */

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart != &huart1) return;

    uint32_t error = huart->ErrorCode;

    if ((error & HAL_UART_ERROR_DMA) != 0U) {
        if (rx_running) RxFail(UART_RX_FAULT_DMA);

        NotifyTxFromISR(UART_TX_ERROR);
    }
    else if (error != HAL_UART_ERROR_NONE) {
        if (rx_running) RxFail(UART_RX_FAULT_LINE);
    }
}


void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
    (void)Size;

    if (huart != &huart1 || !rx_running) return;

    ++g_uart_rx_events;

    /* 1. 获取DMA当前剩余传输数量 */
    uint32_t remaining = __HAL_DMA_GET_COUNTER(huart->hdmarx);

    if (remaining > RX_DMA_SIZE) {
        RxFail(UART_RX_FAULT_COUNTER);
        return;
    }

    /* 2. 计算当前位置及新增数据量 */
    uint32_t pos = (RX_DMA_SIZE - remaining) & RX_DMA_MASK;
    uint32_t n = (pos - rx_pos) & RX_DMA_MASK;

    if (n == 0U) return;

    /* 3. 检查软件环形缓冲区空间 */
    if (n > RingBuffer_Free(&rx_ring)) {
        RxFail(UART_RX_FAULT_OVERFLOW);
        return;
    }

    __DMB();

    /* 4. 计算到DMA缓冲区末尾的数据长度 */
    uint32_t first = RX_DMA_SIZE - rx_pos;

    if (first > n) first = n;

    /* 5. 分段转存数据 */
    if (!RingBuffer_Write(&rx_ring, &rx_dma[rx_pos], first) ||
        !RingBuffer_Write(&rx_ring, rx_dma, n - first)) {
        RxFail(UART_RX_FAULT_OVERFLOW);
        return;
    }

    /* 6. 更新接收位置和统计信息 */
    rx_pos = pos;
    g_uart_rx_bytes += n;
}


bool BSP_UART_RxStart(void)
{
    if (rx_attempted) return false;

    rx_attempted = true;

    if (huart1.hdmarx == NULL) {
        RxFail(UART_RX_FAULT_START);
        return false;
    }

    taskENTER_CRITICAL();

    rx_pos = 0U;
    rx_running = true;

    taskEXIT_CRITICAL();

    if (HAL_UARTEx_ReceiveToIdle_DMA(&huart1, rx_dma, RX_DMA_SIZE) != HAL_OK) {
        taskENTER_CRITICAL();
        RxFail(UART_RX_FAULT_START);
        taskEXIT_CRITICAL();
        return false;
    }

    return g_uart_rx_fault == 0U;
}

uint32_t BSP_UART_RxRead(uint8_t *dst, uint32_t len)
{
    if (dst == NULL) return 0U;

    if (len > RX_READ_MAX) len = RX_READ_MAX;

    taskENTER_CRITICAL();

    uint32_t n = g_uart_rx_fault == 0U ? RingBuffer_Read(&rx_ring, dst, len) : 0U;

    taskEXIT_CRITICAL();

    return n;
}
void BSP_UART_RxServiceFault(void)
{
    if (g_uart_rx_fault == 0U || rx_abort_attempted) return;

    rx_abort_attempted = true;

    if (HAL_UART_AbortReceive(&huart1) != HAL_OK)
        ++g_uart_rx_abort_fail;
}
