#ifndef PROFILER_H
#define PROFILER_H

#include <stdint.h>

typedef struct
{
    uint32_t has_previous;
    uint32_t last_start;
    uint32_t samples;

    uint32_t last_interval;
    uint32_t min_interval;
    uint32_t max_interval;

    uint32_t max_period_error;

    uint32_t last_elapsed;
    uint32_t max_elapsed;

} ProfilerStats_t;

/* 记录任务开始时间 */
uint32_t Profiler_Begin(
    volatile ProfilerStats_t *s,
    uint32_t nominal_cycles
);

/* 记录任务结束时间 */
void Profiler_End(
    volatile ProfilerStats_t *s,
    uint32_t start
);

#endif
