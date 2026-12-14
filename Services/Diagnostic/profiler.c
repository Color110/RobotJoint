#include "profiler.h"
#include "bsp_time.h"

uint32_t Profiler_Begin(
    volatile ProfilerStats_t *s,
    uint32_t nominal_cycles)
{
    uint32_t now = BSP_Time_Cycles();

    /* 统计相邻两次任务启动的时间 */
    if (s->has_previous)
    {
        uint32_t dt = now - s->last_start;

        s->last_interval = dt;

        if (s->min_interval == 0U ||
            dt < s->min_interval)
        {
            s->min_interval = dt;
        }

        if (dt > s->max_interval)
        {
            s->max_interval = dt;
        }

        /* 计算实际周期与名义周期的绝对差值 */
        uint32_t err =
            dt >= nominal_cycles
            ? dt - nominal_cycles
            : nominal_cycles - dt;

        if (err > s->max_period_error)
        {
            s->max_period_error = err;
        }
    }

    s->last_start = now;

    s->has_previous = 1U;

    return now;
}


void Profiler_End(
    volatile ProfilerStats_t *s,
    uint32_t start)
{
    uint32_t elapsed =
        BSP_Time_Cycles() - start;

    s->last_elapsed = elapsed;

    if (elapsed > s->max_elapsed)
    {
        s->max_elapsed = elapsed;
    }

    ++s->samples;
}
