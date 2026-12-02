#include "player/collector_logic.h"

bool collectorTick(CollectorComp* c, bool timerActive, f32 dt) {
    if (!timerActive) {
        return false;
    }
    c->timer -= dt;
    if (c->timer <= 0.0f) {
        c->timer = 0.0f;
        return true;
    }
    return false;
}

void collectorOnPickup(CollectorComp* c) {
    c->cigarettes++;
    c->timer = CIGARETTE_TIME_LIMIT;
}
