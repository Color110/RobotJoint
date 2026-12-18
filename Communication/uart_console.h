#ifndef UART_CONSOLE_H
#define UART_CONSOLE_H

#include <stdbool.h>
#include <stdint.h>

bool Console_Init(void);
void Console_Poll(void);
const char *Console_TakeReply(void);

extern volatile uint32_t g_console_lines;
extern volatile uint32_t g_console_bad_lines;
extern volatile uint32_t g_console_reply_drop;

#endif
