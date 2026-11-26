#include "core/outcome.h"

GameOutcome gameOutcome(const HealthComp* health, const CollectorComp* collector) {
    if (health && health->health <= 0.0f) {
        return OUTCOME_DEATH;
    }
    if (collector && collector->cigarettes >= CIGARETTES_TO_WIN) {
        return OUTCOME_WIN;
    }
    return OUTCOME_NONE;
}
