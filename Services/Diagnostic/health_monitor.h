#ifndef HEALTH_MONITOR_H
#define HEALTH_MONITOR_H

#include "FreeRTOS.h"
#include <stdbool.h>
#include <stdint.h>

typedef enum {
    HEALTH_SERVICE = 0,
    HEALTH_SUPERVISOR,
    HEALTH_COUNT
} HealthId_t;

enum {
    HEALTH_FAULT_SERVICE    = 1U << 0,
    HEALTH_FAULT_SUPERVISOR = 1U << 1
};

typedef struct {
    bool seen;

    TickType_t last;

    uint32_t completed;
    uint32_t max_elapsed;
    uint32_t max_period_error;
    uint32_t no_delay;

    uint32_t state;
    uint32_t faults;
} HealthSlot_t;

typedef struct {
    HealthSlot_t slots[HEALTH_COUNT];

    uint32_t active;
    uint32_t latched;
} HealthSnapshot_t;

/* 由被监测任务在业务完成后调用 */
void Health_Report(
    HealthId_t id,
    uint32_t elapsed,
    uint32_t period_error,
    uint32_t no_delay,
    uint32_t state,
    uint32_t faults
);

/* 仅由SafetyTask调用 */
void Health_Check(
    TickType_t now,
    TickType_t boot
);

/* 获取锁定健康故障 */
uint32_t Health_Faults(void);

/* 读取一致的诊断快照 */
void Health_Read(HealthSnapshot_t *out);

#endif
