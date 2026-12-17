#include "health_monitor.h"
#include "task.h"
#include "system_sync.h"

static HealthSnapshot_t g_health;

static bool grace_done;

void Health_Report(
    HealthId_t id,
    uint32_t elapsed,
    uint32_t period_error,
    uint32_t no_delay,
    uint32_t state,
    uint32_t faults)
{
    if ((unsigned)id >= HEALTH_COUNT)
        return;

    TickType_t now = xTaskGetTickCount();

    bool first;

    taskENTER_CRITICAL();

    HealthSlot_t *s =
        &g_health.slots[id];


    /* 判断是否首次报告心跳 */

    first = !s->seen;

    s->seen = true;
    s->last = now;

    ++s->completed;

    s->max_elapsed = elapsed;
    s->max_period_error = period_error;
    s->no_delay = no_delay;

    s->state = state;
    s->faults = faults;

    taskEXIT_CRITICAL();


    /* 首次完成业务后设置就绪事件 */

    if (first)
    {
        SystemSync_Mark(
            id == HEALTH_SERVICE
            ? SYNC_SERVICE_READY
            : SYNC_SUPERVISOR_READY
        );
    }
}


void Health_Read(HealthSnapshot_t *out)
{
    configASSERT(out != NULL);

    taskENTER_CRITICAL();

    *out = g_health;

    taskEXIT_CRITICAL();
}


uint32_t Health_Faults(void)
{
    uint32_t bits;

    taskENTER_CRITICAL();

    bits = g_health.latched;

    taskEXIT_CRITICAL();

    return bits;
}


void Health_Check(
    TickType_t now,
    TickType_t boot)
{
    if (!grace_done) {
        if ((TickType_t)(now - boot)
            < pdMS_TO_TICKS(100))
            return;

        grace_done = true;
    }

    HealthSnapshot_t snap;

    Health_Read(&snap);

    uint32_t bits = 0U;

    const HealthSlot_t *service =
        &snap.slots[HEALTH_SERVICE];

    const HealthSlot_t *supervisor =
        &snap.slots[HEALTH_SUPERVISOR];

    if (!service->seen ||
        (TickType_t)(now - service->last)
            >= pdMS_TO_TICKS(30)) {

        bits |= HEALTH_FAULT_SERVICE;
    }

    if (!supervisor->seen ||
        (TickType_t)(now - supervisor->last)
            >= pdMS_TO_TICKS(10)) {
        bits |= HEALTH_FAULT_SUPERVISOR;
    }

    taskENTER_CRITICAL();

    g_health.active = bits;
    g_health.latched |= bits;

    taskEXIT_CRITICAL();
}
