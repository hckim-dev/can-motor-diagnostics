#include "test_waveform.h"

/* All intervals are in milliseconds on the MCU clock. gapMs measures time
 * between observed count changes, including encoder phase and polling jitter. */
enum {
    MAX_POLL_MS = 40, QUIET_MS = 60, RATE_WINDOW_MS = 100,
    BASELINE_MS = 1000, ONSET_TOLERANCE_MS = 65,
    GAP_MIN_MS = 450, GAP_MAX_MS = 550, NO_EDGE_MS = 1000,
    NORMAL_END_MS = BASELINE_MS + 2000
};

static void finish(WaveRun *run, WaveResult result)
{
    run->phase = WAVE_IDLE;
    run->result = result;
    run->pending = true;
}

void Wave_Begin(WaveRun *run, uint32_t epoch, uint8_t seq)
{
    *run = (WaveRun){.phase = WAVE_WAIT_FIRST, .armEpoch = epoch, .armSequence = seq};
}

void Wave_Cancel(WaveRun *run)
{
    if (run->phase != WAVE_IDLE)
        finish(run, CASE_INCONCLUSIVE);
}

void Wave_Sample(WaveRun *run, uint32_t now, int32_t forwardCounts, bool active)
{
    if (run->phase == WAVE_IDLE)
        return;
    if (forwardCounts < 0) {
        Wave_Cancel(run);
        return;
    }
    if (run->phase == WAVE_WAIT_FIRST) {
        if (forwardCounts > 0) {
            run->firstAt = run->lastEdgeAt = run->lastSampleAt = run->windowAt = now;
            run->phase = WAVE_TRACKING;
        }
        return;
    }
    if (now - run->lastSampleAt > MAX_POLL_MS) {
        Wave_Cancel(run);
        return;
    }
    run->lastSampleAt = now;
    uint32_t quiet = now - run->lastEdgeAt;
    if (run->phase == WAVE_TRACKING && quiet >= QUIET_MS) {
        uint32_t onset = run->lastEdgeAt - run->firstAt;
        if (!active || onset < BASELINE_MS - ONSET_TOLERANCE_MS ||
            onset > BASELINE_MS + ONSET_TOLERANCE_MS) {
            Wave_Cancel(run);
            return;
        }
        run->phase = WAVE_GAP;
    }
    if (run->phase == WAVE_GAP) {
        run->gapMs = (uint16_t)quiet;
        if (forwardCounts > 0) {
            if (quiet < GAP_MIN_MS || quiet > GAP_MAX_MS) {
                Wave_Cancel(run);
                return;
            }
            run->phase = WAVE_RECOVERING;
            run->lastEdgeAt = run->windowAt = now;
            run->windowCounts = 0;
        } else if (quiet >= NO_EDGE_MS) {
            finish(run, CASE2_NO_EDGE);
        }
        return;
    }
    if (run->phase == WAVE_RECOVERING && quiet >= QUIET_MS) {
        Wave_Cancel(run);
        return;
    }

    if (forwardCounts > 0) {
        run->lastEdgeAt = now;
        run->windowCounts += (uint32_t)forwardCounts;
        uint32_t elapsed = now - run->windowAt;
        if (elapsed >= RATE_WINDOW_MS) {
            uint32_t scaled = run->windowCounts * 1000U;
            if (scaled < 60U * elapsed || scaled > 100U * elapsed) {
                Wave_Cancel(run);
                return;
            }
            if (run->phase == WAVE_RECOVERING) {
                finish(run, CASE3_GAP_500);
                return;
            }
            run->windowCounts = 0;
            run->windowAt = now;
        }
    }
    if (run->phase == WAVE_TRACKING && active && now - run->firstAt >= NORMAL_END_MS &&
        now - run->lastEdgeAt <= MAX_POLL_MS && now - run->windowAt <= RATE_WINDOW_MS + 20U)
        finish(run, CASE1_NORMAL);
}
