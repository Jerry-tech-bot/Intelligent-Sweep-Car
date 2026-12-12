#include "system.h"

/**
 * @brief  微秒级硬件高精度延时函数（基于 Cortex-M3 DWT 计数器）
 * @param  us: 延时微秒数
 * @retval None
 */
void Delay_us(uint32_t us)
{
    if (us == 0)
    {
        return;
    }

    // 确保 DWT 跟踪与周期计数器使能
    if (!(CoreDebug->DEMCR & CoreDebug_DEMCR_TRCENA_Msk))
    {
        CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    }
    if (!(DWT->CTRL & DWT_CTRL_CYCCNTENA_Msk))
    {
        DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    }

    uint32_t start = DWT->CYCCNT;
    uint32_t ticks = us * (SystemCoreClock / 1000000UL);
    while ((DWT->CYCCNT - start) < ticks);
}