#ifndef TIMING_DWT_H
#define TIMING_DWT_H
#include <stdint.h>

#define TIMING_REPORT_N  100     /* print min/avg/max every 100 samples (10 s at a 100 ms cycle) */

typedef struct {
    uint32_t min_cyc, max_cyc, count;
    uint64_t sum_cyc;
} Timing_Stat_t;

/* DWT cycle counter (Cortex-M4). Resolution = 1 / core clock. */
void     Timing_Init(void);
uint32_t Timing_Now(void);                       /* free-running 32-bit cycle counter */
void     Timing_Add(Timing_Stat_t *s, uint32_t cycles);
void     Timing_Reset(Timing_Stat_t *s);
void     Timing_Print(const char *name, const Timing_Stat_t *s);   /* "TIMING name n min avg max us" */

/* Marker pins for the logic analyzer: PC0 = read cycle (high while reading). */
void Timing_MarkInit(void);
void Timing_MarkReadHigh(void);
void Timing_MarkReadLow(void);

/* Pure helper, host-testable */
uint32_t Timing_CyclesToNs(uint32_t cycles, uint32_t core_hz);

#endif
