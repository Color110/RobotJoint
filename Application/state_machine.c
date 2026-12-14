#include "state_machine.h"

#define STOP_TIMEOUT_MS 500U
#define CMD_MAX_AGE_MS  100U

/* 统一执行状态切换 */
static void Enter(
    StateMachine_t *s,
    JointState_t next,
    uint32_t now)
{
    if (s->state != next) {
        s->state = next;
        s->entered = now;
        ++s->transitions;
    }
}

/* 锁定故障 */
static void Fault(
    StateMachine_t *s,
    uint32_t bits,
    uint32_t now)
{
    s->faults |= bits;

    Enter(s, JOINT_FAULT, now);
}

/* 判断是否满足使能条件 */
static bool CanArm(const SmInputs_t *in)
{
    return in->self_test_ok &&
           in->ready &&
           in->stopped &&
           in->fault_bits == 0U;
}

/* 初始化 */
void StateMachine_Init(
    StateMachine_t *s,
    uint32_t now)
{
    *s = (StateMachine_t){
        JOINT_BOOT,
        now,
        0U,
        0U
    };
}


/* 周期状态更新 */
void StateMachine_Update(
    StateMachine_t *s,
    const SmInputs_t *in,
    uint32_t now)
{
    /* 1. 故障优先处理 */

    if (in->fault_bits != 0U) {
        Fault(s, in->fault_bits, now);
        return;
    }


    /* 2. 运行条件检查 */

    if (s->state == JOINT_ARMED ||
        s->state == JOINT_RUNNING ||
        s->state == JOINT_STOPPING) {

        if (!in->ready ||
            !in->self_test_ok) {

            Fault(
                s,
                SM_FAULT_NOT_READY,
                now
            );

            return;
        }
    }


    /* 3. 自动状态转换 */

    switch (s->state) {

    case JOINT_BOOT:
        Enter(s, JOINT_SELF_TEST, now);
        break;

    case JOINT_SELF_TEST:

        if (in->self_test_ok)
            Enter(s, JOINT_IDLE, now);
        else
            Fault(
                s,
                SM_FAULT_SELF_TEST,
                now
            );

        break;

    case JOINT_STOPPING:

        if (in->stopped) {
            Enter(s, JOINT_IDLE, now);
        }

        else if (
            (uint32_t)(now - s->entered)
                >= STOP_TIMEOUT_MS) {

            Fault(
                s,
                SM_FAULT_STOP_TIMEOUT,
                now
            );
        }

        break;

    case JOINT_IDLE:
    case JOINT_ARMED:
    case JOINT_RUNNING:
    case JOINT_FAULT:
        break;

    default:

        /* 未实现或非法状态 */
        Fault(
            s,
            SM_FAULT_BAD_STATE,
            now
        );

        break;
    }
}


/* 处理外部请求 */

bool StateMachine_Request(
    StateMachine_t *s,
    SmEvent_t event,
    const SmInputs_t *in,
    uint32_t now)
{
    if (in->fault_bits != 0U)
        return false;

    switch (event) {

    case SM_ARM:

        if (s->state == JOINT_IDLE &&
            CanArm(in)) {

            Enter(s, JOINT_ARMED, now);
            return true;
        }

        break;

    case SM_START:

        if (s->state == JOINT_ARMED &&
            CanArm(in)) {

            Enter(s, JOINT_RUNNING, now);
            return true;
        }

        break;

    case SM_STOP:

        if (s->state == JOINT_ARMED) {
            Enter(s, JOINT_IDLE, now);
            return true;
        }

        if (s->state == JOINT_RUNNING) {
            Enter(s, JOINT_STOPPING, now);
            return true;
        }

        break;

    case SM_RESET:

        if (s->state == JOINT_FAULT &&
            CanArm(in)) {

            s->faults = 0U;

            Enter(s, JOINT_IDLE, now);

            return true;
        }

        break;

    default:
        break;
    }

    return false;
}


/* 检查指令是否过期 */

bool StateMachine_Fresh(
    const StateMachine_t *s,
    uint32_t cmd_tick,
    uint32_t now)
{
    uint32_t age = now - cmd_tick;

    return age <= CMD_MAX_AGE_MS &&
           age < (now - s->entered);
}
