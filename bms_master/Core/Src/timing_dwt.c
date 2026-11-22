#include "timing_dwt.h"

uint32_t Timing_CyclesToNs(uint32_t cycles, uint32_t core_hz)
{
    return (uint32_t)(((uint64_t)cycles * 1000000000ull) / core_hz);
}

void Timing_Reset(Timing_Stat_t *s)
{
    s->min_cyc = 0xFFFFFFFFu; s->max_cyc = 0; s->count = 0; s->sum_cyc = 0;
}

void Timing_Add(Timing_Stat_t *s, uint32_t cycles)
{
    if (cycles < s->min_cyc) s->min_cyc = cycles;
    if (cycles > s->max_cyc) s->max_cyc = cycles;
    s->sum_cyc += cycles;
    s->count++;
}

#ifndef HOST_TEST
#include "main.h"
#include <stdio.h>

void Timing_Init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL  |= DWT_CTRL_CYCCNTENA_Msk;
}

uint32_t Timing_Now(void) { return DWT->CYCCNT; }

void Timing_Print(const char *name, const Timing_Stat_t *s)
{
    if (s->count == 0) return;
    uint32_t hz  = SystemCoreClock;
    uint32_t avg = (uint32_t)(s->sum_cyc / s->count);
    printf("TIMING %-10s n=%lu min=%lu us avg=%lu us max=%lu us (core %lu Hz)\r\n",
           name, (unsigned long)s->count,
           (unsigned long)(Timing_CyclesToNs(s->min_cyc, hz) / 1000),
           (unsigned long)(Timing_CyclesToNs(avg, hz) / 1000),
           (unsigned long)(Timing_CyclesToNs(s->max_cyc, hz) / 1000),
           (unsigned long)hz);
}

/* PC0, push-pull, fast. Free on the Devebox; change here if your board uses it. */
void Timing_MarkInit(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOCEN;
    GPIOC->MODER   &= ~(3U << 0);
    GPIOC->MODER   |=  (1U << 0);
    GPIOC->OSPEEDR |=  (3U << 0);
    GPIOC->BSRR = (1U << 16);
}
void Timing_MarkReadHigh(void) { GPIOC->BSRR = (1U << 0); }
void Timing_MarkReadLow(void)  { GPIOC->BSRR = (1U << 16); }
#endif
