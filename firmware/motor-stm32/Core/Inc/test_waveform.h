#ifndef TEST_WAVEFORM_H
#define TEST_WAVEFORM_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    WAVE_IDLE, WAVE_WAIT_FIRST, WAVE_TRACKING, WAVE_GAP, WAVE_RECOVERING
} WavePhase;

typedef enum {
    CASE1_NORMAL = 1, CASE2_NO_EDGE, CASE3_GAP_500, CASE_INCONCLUSIVE
} WaveResult;

typedef struct {
    WavePhase phase;
    uint32_t firstAt, lastEdgeAt, lastSampleAt, windowAt, windowCounts;
    uint32_t armEpoch;
    uint16_t gapMs;
    uint8_t armSequence, result;
    bool pending;
} WaveRun;

void Wave_Begin(WaveRun *run, uint32_t epoch, uint8_t seq);
void Wave_Cancel(WaveRun *run);
void Wave_Sample(WaveRun *run, uint32_t now, int32_t forwardCounts, bool active);

#endif
