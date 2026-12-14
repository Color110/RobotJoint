#ifndef BSP_TIME_H
#define BSP_TIME_H

#include <stdbool.h>
#include <stdint.h>

/* 初始化DWT周期计数器 */
bool BSP_Time_Init(void);

/* 获取当前CPU周期计数 */
uint32_t BSP_Time_Cycles(void);

#endif
