#include "player/withdrawal_stage.h"

Stage withdrawalStageFor(f32 timerFrac) {
    if (timerFrac > CRAVING_BELOW) {
        return STAGE_CALM;
    }
    if (timerFrac > TWEAKING_BELOW) {
        return STAGE_CRAVING;
    }
    if (timerFrac > HALLUCINATING_BELOW) {
        return STAGE_TWEAKING;
    }
    return STAGE_HALLUCINATING;
}
