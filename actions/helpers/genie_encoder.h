#pragma once

#include <stdbool.h>
#include <toolbox/level_duration.h>

typedef struct {
    uint64_t key;
    uint16_t position;
} GenieEncoder;

// Five complete frames, as in Genie Recorder; then return the async TX
// sentinel.
LevelDuration genie_encoder_yield(void* context);
