// Genie frame layout follows Derek Jamison's Genie Recorder encoder:
// https://github.com/jamisonderek/flipper-zero-tutorials/tree/main/subghz/apps/genie-recorder
// See THIRD_PARTY_NOTICES.md for the upstream MIT license.
#include "genie_encoder.h"

#define GENIE_FRAME_PULSES 156U
#define GENIE_REPEAT 5U

LevelDuration genie_encoder_yield(void* context) {
    GenieEncoder* encoder = context;
    if(encoder->position >= GENIE_FRAME_PULSES * GENIE_REPEAT)
        return level_duration_reset();
    const uint16_t pulse = encoder->position++ % GENIE_FRAME_PULSES;
    const bool high = !(pulse & 1U);
    uint32_t duration;
    if(pulse < 23U) {
        duration = 200;
    } else if(pulse == 23U) {
        duration = 2000;
    } else if(pulse < 152U) {
        const uint16_t bit = (pulse - 24U) / 2U;
        const bool one = (encoder->key >> (63U - bit)) & 1U;
        duration = (one == high) ? 200 : 400;
    } else {
        // One status bit followed by the closing pulse and inter-frame gap.
        duration = high ? 200 : (pulse == 153U ? 400 : 8000);
    }
    return level_duration_make(high, duration);
}
