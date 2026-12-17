#include "system_sync.h"


/* 静态事件组控制块 */

static StaticEventGroup_t sync_cb;


/* 事件组句柄 */

static EventGroupHandle_t sync_group;


/* 初始化 */

bool SystemSync_Init(void)
{
    sync_group =
        xEventGroupCreateStatic(
            &sync_cb
        );

    return sync_group != NULL;
}


/* 设置就绪事件 */

void SystemSync_Mark(EventBits_t bits)
{
    configASSERT(sync_group != NULL);

    configASSERT(
        (bits & ~SYNC_ALL_READY) == 0U
    );

    (void)xEventGroupSetBits(
        sync_group,
        bits
    );
}


/* 等待所有模块就绪 */

EventBits_t SystemSync_WaitStartup(
    TickType_t timeout)
{
    configASSERT(sync_group != NULL);

    return xEventGroupWaitBits(
        sync_group,
        SYNC_ALL_READY,
        pdFALSE,
        pdTRUE,
        timeout
    );
}
