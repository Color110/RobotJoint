#ifndef SYSTEM_SYNC_H
#define SYSTEM_SYNC_H

#include "FreeRTOS.h"
#include "event_groups.h"

#include <stdbool.h>


#define SYNC_SERVICE_READY \
    ((EventBits_t)(1UL << 0))

#define SYNC_SUPERVISOR_READY \
    ((EventBits_t)(1UL << 1))

#define SYNC_DIAG_READY \
    ((EventBits_t)(1UL << 2))

#define SYNC_ALL_READY \
    (SYNC_SERVICE_READY | \
     SYNC_SUPERVISOR_READY | \
     SYNC_DIAG_READY)


/* 初始化事件组 */

bool SystemSync_Init(void);


/* 设置就绪事件 */

void SystemSync_Mark(
    EventBits_t bits
);


/* 等待全部启动就绪事件 */

EventBits_t SystemSync_WaitStartup(
    TickType_t timeout
);

#endif
