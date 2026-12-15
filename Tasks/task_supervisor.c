#include "task_supervisor.h"

#include "FreeRTOS.h"
#include "task.h"

#include "main.h"
#include "profiler.h"
#include "command_buffer.h"
#include "state_machine.h"
#include "health_monitor.h"

/* 仅用于断电故障注入实验 */
volatile uint32_t g_demo_skip_supervisor_beat;

/* 原有实时性能诊断变量 */

volatile uint32_t g_supervisor_count;
volatile uint32_t g_supervisor_overruns;

volatile ProfilerStats_t g_supervisor_perf;


/* 通信诊断变量 */

volatile uint32_t g_cmd_rx;
volatile uint32_t g_cmd_invalid;
volatile uint32_t g_cmd_last_seq;
volatile uint32_t g_display_publish_fail;

volatile uint32_t g_cmd_rejected;


/* 模拟输入，仅用于当前断电实验 */

volatile uint32_t g_demo_selftest_ok = 1U;

volatile uint32_t g_demo_ready = 1U;

volatile uint32_t g_demo_fault_active = 0U;

volatile uint32_t g_demo_hold_stop = 0U;


/* 状态机诊断变量 */

volatile JointState_t g_joint_state;

volatile uint32_t g_joint_faults;

volatile uint32_t g_joint_transitions;


/* 根据状态生成LED显示模式 */

static DisplayMode_t ModeFor(
    JointState_t state)
{
    switch (state) {

    case JOINT_IDLE:
        return DISPLAY_HEARTBEAT;

    case JOINT_ARMED:
        return DISPLAY_ARMED;

    case JOINT_RUNNING:
        return DISPLAY_ON;

    case JOINT_STOPPING:
        return DISPLAY_STOPPING;

    case JOINT_FAULT:
        return DISPLAY_FAULT;

    default:
        return DISPLAY_OFF;
    }
}


/* 读取模拟输入 */

static SmInputs_t ReadDemo(
    const StateMachine_t *s,
    uint32_t now)
{
    SmInputs_t in;

    in.self_test_ok =
        g_demo_selftest_ok != 0U;

    in.ready =
        g_demo_ready != 0U;

    in.fault_bits =
        g_demo_fault_active
        ? SM_FAULT_DEMO
        : 0U;

    in.stopped =
        !g_demo_hold_stop &&
        s->state != JOINT_RUNNING &&
        (
            s->state != JOINT_STOPPING ||
            now - s->entered >= 100U
        );
    if (Health_Faults() != 0U)
    {
        in.fault_bits |= SM_FAULT_TASK_HEALTH;
    }

    return in;
}


/* SupervisorTask正式入口 */

void Task_Supervisor_Run(void)
{
    const TickType_t period =
        pdMS_TO_TICKS(2);

    const uint32_t nominal =
        (SystemCoreClock / configTICK_RATE_HZ)
        * (uint32_t)period;

    configASSERT(configTICK_RATE_HZ == 1000U);

    configASSERT(sizeof(TickType_t) == 4U);

    TickType_t last =
        xTaskGetTickCount();


    /* 初始化状态机 */

    StateMachine_t sm;

    StateMachine_Init(
        &sm,
        (uint32_t)last
    );

    DisplayMode_t shown =
        DISPLAY_OFF;

    bool published = false;


    for (;;)
    {
        /* 1. 性能统计 */

        uint32_t start = Profiler_Begin(
            &g_supervisor_perf,
            nominal
        );

        ++g_supervisor_count;


        /* 2. 更新系统输入 */

        uint32_t now =
            (uint32_t)xTaskGetTickCount();

        SmInputs_t in =
            ReadDemo(&sm, now);


        /* 3. 优先处理故障 */

        StateMachine_Update(
            &sm,
            &in,
            now
        );


        /* 4. 处理队列指令 */

        Command_t cmd;

        for (unsigned i = 0; i < 4U; ++i)
        {
            if (!CommandBuffer_Receive(&cmd))
                break;

            ++g_cmd_rx;

            g_cmd_last_seq = cmd.sequence;

            SmEvent_t event;


            /* 将按键事件转换为状态机请求 */

            if (cmd.type == CMD_KEY1_PRESS)
            {
                event = sm.state == JOINT_IDLE
                      ? SM_ARM
                      : SM_START;
            }

            else if (cmd.type == CMD_KEY2_PRESS)
            {
                event = sm.state == JOINT_FAULT
                      ? SM_RESET
                      : SM_STOP;
            }

            else
            {
                ++g_cmd_invalid;

                continue;
            }


            /* 检查指令时效和状态转移条件 */

            if ((event != SM_STOP &&
                !StateMachine_Fresh(
                    &sm,
                    (uint32_t)cmd.tick,
                    now
                )) ||
                !StateMachine_Request(
                    &sm,
                    event,
                    &in,
                    now
                ))
            {
                ++g_cmd_rejected;
            }
        }


        /* 5. 更新诊断数据 */

        g_joint_state = sm.state;

        g_joint_faults = sm.faults;

        g_joint_transitions = sm.transitions;


        /* 6. 发布最新显示状态 */

        DisplayMode_t mode =
            ModeFor(sm.state);

        if (!published || mode != shown)
        {
            published = Display_Publish(mode);

            if (published)
                shown = mode;
            else
                ++g_display_publish_fail;
        }


        /* 7. 结束性能统计 */

        Profiler_End(
            &g_supervisor_perf,
            start
        );
        if (!g_demo_skip_supervisor_beat)
        {
            Health_Report(
                HEALTH_SUPERVISOR,
                g_supervisor_perf.max_elapsed,
                g_supervisor_perf.max_period_error,
                g_supervisor_overruns,
                (uint32_t)sm.state,
                sm.faults
            );
        }


        /* 8. 固定周期调度 */

        if (xTaskDelayUntil(&last, period)
                == pdFALSE)
        {
            ++g_supervisor_overruns;

            vTaskDelay(period);

            last = xTaskGetTickCount();
        }
    }
}
