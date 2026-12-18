#ifndef BSP_UART_H
#define BSP_UART_H

#include <stdint.h>
#include <stdbool.h>

typedef enum {                                  /* 定义 UART 发送结果状态码枚举 */
    BSP_UART_TX_OK = 0,                         /* 发送成功，数据已完整发出 */
    BSP_UART_TX_INVALID,                        /* 参数非法，如指针为空、长度为 0 等 */
    BSP_UART_TX_LOCKED,                         /* 发送通道被占用，已有发送任务在进行（互斥保护） */
    BSP_UART_TX_START_FAIL,                     /* 启动发送失败，外设使能或 DMA/中断启动出错 */
    BSP_UART_TX_TIMEOUT,                        /* 发送超时，在限定时间内未传输完成 */
    BSP_UART_TX_IRQ_ERROR                       /* 中断中检测到错误标志，如帧错误、溢出、噪声等 */
} BspUartTxResult_t;                            /* 枚举类型别名：UART 发送结果类型 */

/* 阻塞式发送函数：将 data 指向的 len 字节数据通过 UART 发出，返回发送结果状态码
 * 参数 data：待发送数据缓冲区指针
 * 参数 len ：待发送数据长度（字节数）
 * 返回     ：BspUartTxResult_t 枚举值，指示发送成功或具体失败原因 */
BspUartTxResult_t BSP_UART_SendWait(const char *data, uint16_t len);

extern volatile uint32_t g_uart_tx_abort_fail;
/* 全局统计变量：记录 UART 发送中止（abort）失败的累计次数
 * volatile：该变量可能在中断服务程序中被修改，禁止编译器优化缓存 */

/* UART接收故障码 */
enum {
    UART_RX_FAULT_START    = 1U << 0,
    UART_RX_FAULT_OVERFLOW = 1U << 1,
    UART_RX_FAULT_LINE     = 1U << 2,
    UART_RX_FAULT_DMA      = 1U << 3,
    UART_RX_FAULT_COUNTER  = 1U << 4
};

/* 接收接口 */
bool BSP_UART_RxStart(void);
uint32_t BSP_UART_RxRead(uint8_t *dst, uint32_t len);
void BSP_UART_RxServiceFault(void);

/* 接收诊断变量 */
extern volatile uint32_t g_uart_rx_fault;
extern volatile uint32_t g_uart_rx_bytes;
extern volatile uint32_t g_uart_rx_events;
extern volatile uint32_t g_uart_rx_abort_fail;

#endif
