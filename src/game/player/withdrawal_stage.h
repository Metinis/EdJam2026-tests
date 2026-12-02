#pragma once

#include "types.h"

// Withdrawal stages, chosen from the fraction of the cigarette timer left
// (requirement FR-3). Pure logic, no raylib - unit tested in tests/test_withdrawal.c.
typedef enum Stage {
    STAGE_CALM,
    STAGE_CRAVING,
    STAGE_TWEAKING,
    STAGE_HALLUCINATING,
    STAGE_RELIEF,
    STAGE_COUNT,
} Stage;

#define CRAVING_BELOW       0.6f
#define TWEAKING_BELOW      0.35f
#define HALLUCINATING_BELOW 0.15f

Stage withdrawalStageFor(f32 timerFrac);
