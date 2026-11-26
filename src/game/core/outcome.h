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

// Latched decision used by the game loop: once a round has a result it can no
// longer change (FR-5, fixes D3 where a hit after the 13th pickup turned a win
// into a death). A restart resets `prev` to OUTCOME_NONE.
GameOutcome gameOutcomeLatch(GameOutcome prev, const HealthComp* health,
                             const CollectorComp* collector);
