#ifndef STATE_MACHINE_H
#define STATE_MACHINE_H

#include <stdbool.h>
#include <stdint.h>

/* 关节生命周期状态 */
typedef enum {
    JOINT_BOOT = 0,
    JOINT_SELF_TEST,
    JOINT_CALIBRATION,
    JOINT_IDLE,
    JOINT_ARMED,
    JOINT_RUNNING,
    JOINT_STOPPING,
    JOINT_FAULT,
    JOINT_SERVICE
} JointState_t;

/* 状态机事件 */
typedef enum {
    SM_ARM,
    SM_START,
    SM_STOP,
    SM_RESET
} SmEvent_t;

/* 故障码 */
enum {
    SM_FAULT_DEMO         = 1U << 0,
    SM_FAULT_SELF_TEST    = 1U << 1,
    SM_FAULT_NOT_READY    = 1U << 2,
    SM_FAULT_STOP_TIMEOUT = 1U << 3,
    SM_FAULT_BAD_STATE    = 1U << 4,
    SM_FAULT_TASK_HEALTH  = 1U << 5
};

/* 外部输入条件 */
typedef struct {
    bool self_test_ok;
    bool ready;
    bool stopped;
    uint32_t fault_bits;
} SmInputs_t;

/* 状态机内部数据 */
typedef struct {
    JointState_t state;
    uint32_t entered;
    uint32_t faults;
    uint32_t transitions;
} StateMachine_t;


/* 所有时间参数采用32位、1 ms节拍 */

void StateMachine_Init(
    StateMachine_t *s,
    uint32_t now
);

void StateMachine_Update(
    StateMachine_t *s,
    const SmInputs_t *in,
    uint32_t now
);

bool StateMachine_Request(
    StateMachine_t *s,
    SmEvent_t event,
    const SmInputs_t *in,
    uint32_t now
);

bool StateMachine_Fresh(
    const StateMachine_t *s,
    uint32_t cmd_tick,
    uint32_t now
);

#endif
