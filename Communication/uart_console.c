#include "uart_console.h"
#include "bsp_uart.h"
#include "FreeRTOS.h"
#include "queue.h"
#include <string.h>

#define REPLY_CAPACITY 32U

/* 回复消息类型 */
typedef enum {
    REPLY_PONG,
    REPLY_HELP,
    REPLY_CMD,
    REPLY_LINE
} Reply_t;

/* 静态回复队列 */
static StaticQueue_t reply_cb;
static uint8_t reply_mem[REPLY_CAPACITY * sizeof(Reply_t)];
static QueueHandle_t reply_q;

/* 指令解析状态 */
static char line[32];
static uint32_t length;
static bool bad;

/* 诊断变量 */
volatile uint32_t g_console_lines;
volatile uint32_t g_console_bad_lines;
volatile uint32_t g_console_reply_drop;


/* 初始化回复队列 */
bool Console_Init(void)
{
    reply_q = xQueueCreateStatic(REPLY_CAPACITY, sizeof(Reply_t), reply_mem, &reply_cb);

    return reply_q != NULL;
}


/* 将回复消息加入队列 */
static void Reply(Reply_t r)
{
    if (xQueueSend(reply_q, &r, 0) != pdPASS)
        ++g_console_reply_drop;
}


/* 逐字节解析指令 */
static void Feed(uint8_t ch)
{
    /* 收到换行符，一条指令结束 */
    if (ch == '\n') {
        if (bad) {
            ++g_console_bad_lines;
            Reply(REPLY_LINE);
        }
        else {
            /* 兼容CRLF换行 */
            if (length > 0U && line[length - 1U] == '\r')
                --length;

            line[length] = '\0';

            /* 忽略空行 */
            if (length > 0U) {
                ++g_console_lines;

                if (strcmp(line, "PING") == 0)
                    Reply(REPLY_PONG);
                else if (strcmp(line, "HELP") == 0)
                    Reply(REPLY_HELP);
                else
                    Reply(REPLY_CMD);
            }
        }

        /* 为下一条指令做好准备 */
        length = 0U;
        bad = false;
        return;
    }

    /* 当前指令已经异常，丢弃后续字符 */
    if (bad) return;

    /* 检查非法字符、错误的CR位置和长度 */
    if ((length > 0U && line[length - 1U] == '\r') ||
        (ch != '\r' && (ch < 0x20U || ch > 0x7EU)) ||
        length >= sizeof(line) - 1U) {
        bad = true;
        return;
    }

    /* 保存当前字符 */
    line[length++] = (char)ch;
}


/* 由ServiceTask周期调用 */
void Console_Poll(void)
{
    uint8_t buf[64];

    for (unsigned k = 0; k < 3U; ++k) {
        uint32_t n = BSP_UART_RxRead(buf, sizeof(buf));

        if (g_uart_rx_fault != 0U) {
            length = 0U;
            bad = false;
            return;
        }

        if (n == 0U) break;

        for (uint32_t i = 0; i < n; ++i)
            Feed(buf[i]);
    }
}


/* 由TelemetryTask读取待发送的回复 */
const char *Console_TakeReply(void)
{
    Reply_t r;

    if (xQueueReceive(reply_q, &r, 0) != pdPASS)
        return NULL;

    switch (r) {
        case REPLY_PONG: return "PONG\r\n";
        case REPLY_HELP: return "OK PING HELP\r\n";
        case REPLY_CMD:  return "ERR CMD\r\n";
        default:         return "ERR LINE\r\n";
    }
}

