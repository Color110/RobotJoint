#include "bsp_time.h"
#include "stm32g4xx_hal.h"

bool BSP_Time_Init(void)
{
    /* 使能Trace模块 */
    CoreDebug->DEMCR |=
        CoreDebug_DEMCR_TRCENA_Msk;

    /* 检查硬件是否支持周期计数器 */
    if ((DWT->CTRL &
         DWT_CTRL_NOCYCCNT_Msk) != 0U)
    {
        return false;
    }

    /* 清零并启动周期计数器 */
    DWT->CYCCNT = 0U;

    DWT->CTRL |=
        DWT_CTRL_CYCCNTENA_Msk;

    /* 检查计数器是否实际运行 */
    uint32_t before = DWT->CYCCNT;

    for (unsigned i = 0; i < 32U; ++i)
    {
        __NOP();
    }

    return DWT->CYCCNT != before;
}

uint32_t BSP_Time_Cycles(void)
{
    return DWT->CYCCNT;
}
