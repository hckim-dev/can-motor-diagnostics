#include "test_waveform.h"
#include <assert.h>
#include <stdio.h>

enum Input {
    NORMAL, NO_EDGE, GAP_500, GAP_300, ONE_RECOVERY_EDGE, DISCONNECTED,
    REVERSE, SLOW, EARLY_GAP, POLL_STALL, USER_STOP, NO_ACTIVE, REPEAT_GAP
};

/* Motor count starts near the TIM4 rollover. Count differences are sampled
 * exactly as in CAN_Com_Run. The generated quadrature rate is 80 counts/s. */
static uint16_t counter(enum Input input, uint32_t t)
{
    uint32_t rate = input == SLOW ? 30U : 80U;
    uint32_t counts = t * rate / 1000U;
    if (input == DISCONNECTED)
        counts = 0;
    if (input == EARLY_GAP && t >= 700U)
        counts = 55;
    if (t >= 1000U && (input == NO_EDGE || input == NO_ACTIVE ||
        input == GAP_500 || input == GAP_300 || input == ONE_RECOVERY_EDGE ||
        input == REPEAT_GAP)) {
        counts = 79;
        uint32_t resumeAt = input == GAP_300 ? 1300U : 1500U;
        if (t >= resumeAt && input != NO_EDGE && input != NO_ACTIVE) {
            counts++;
            if (input != ONE_RECOVERY_EDGE)
                counts += (t - resumeAt) * rate / 1000U;
            if (input == REPEAT_GAP && t >= 1525U)
                counts = 82;
        }
    }
    return (uint16_t)(65520U + (input == REVERSE ? 0U - counts : counts));
}

static void check(enum Input input, uint32_t start, unsigned sign, WaveResult expected)
{
    WaveRun run;
    Wave_Begin(&run, 0x10001U, 5U);
    uint16_t previous = counter(input, 0);
    for (uint32_t t = 0; t <= 5000U && !run.pending; t += 5U) {
        if (input == POLL_STALL && t >= 700U && t < 800U)
            continue;
        uint16_t count = counter(input, t);
        if (sign)
            count = (uint16_t)(2U * 65520U - count);
        int16_t delta = (int16_t)(count - previous);
        bool active = input != NO_ACTIVE && t >= 550U &&
                      (input == NORMAL || t < 1200U);
        Wave_Sample(&run, start + t, sign ? -(int32_t)delta : delta, active);
        previous = count;
        if (input == USER_STOP && t == 800U)
            Wave_Cancel(&run);
    }
    if (input == DISCONNECTED) {
        assert(!run.pending && run.phase == WAVE_WAIT_FIRST);
        Wave_Cancel(&run); /* ARM timeout in the calling MCU state machine */
    }
    assert(run.pending && run.phase == WAVE_IDLE && run.result == expected);
    assert(run.armEpoch == 0x10001U && run.armSequence == 5U);
    if (expected == CASE1_NORMAL) assert(run.gapMs == 0);
    if (expected == CASE2_NO_EDGE) assert(run.gapMs >= 1000);
    if (expected == CASE3_GAP_500) assert(run.gapMs >= 450 && run.gapMs <= 550);
    Wave_Cancel(&run);
    assert(run.result == expected);
    Wave_Begin(&run, 0x10002U, 6U);
    assert(!run.pending && !run.gapMs && run.phase == WAVE_WAIT_FIRST);
}

int main(void)
{
    const WaveResult expected[] = {
        CASE1_NORMAL, CASE2_NO_EDGE, CASE3_GAP_500, CASE_INCONCLUSIVE,
        CASE_INCONCLUSIVE, CASE_INCONCLUSIVE, CASE_INCONCLUSIVE, CASE_INCONCLUSIVE,
        CASE_INCONCLUSIVE, CASE_INCONCLUSIVE, CASE_INCONCLUSIVE, CASE_INCONCLUSIVE,
        CASE_INCONCLUSIVE
    };
    for (unsigned i = 0; i < sizeof(expected) / sizeof(expected[0]); ++i)
        for (unsigned sign = 0; sign < 2; ++sign) {
            check((enum Input)i, 0, sign, expected[i]);
            check((enum Input)i, UINT32_MAX - 999U, sign, expected[i]);
        }
    puts("52 waveform checks passed");
    return 0;
}
