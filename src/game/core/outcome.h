#pragma once

#include "character/health.h"
#include "player/collector.h"

// End-of-round decision (requirement FR-5), pure so it can be unit tested
// (tests/test_game_outcome.c). Either component may be missing (NULL).
typedef enum GameOutcome {
    OUTCOME_NONE,
    OUTCOME_WIN,
    OUTCOME_DEATH,
} GameOutcome;

GameOutcome gameOutcome(const HealthComp* health, const CollectorComp* collector);

// Keeps the first result until restart, when `prev` goes back to OUTCOME_NONE
// (FR-5, fixes D3).
GameOutcome gameOutcomeLatch(GameOutcome prev, const HealthComp* health,
                             const CollectorComp* collector);
