#pragma once

#include <stdbool.h>

#include "player/collector.h"

// Pure cigarette-timer rules (requirements FR-4, FR-5), unit tested in
// tests/test_collector.c. collectorSystem supplies input, raycasts and effects.

// Runs the withdrawal timer down while `timerActive` (playing, not smoking, not
// paused). Clamps at 0 and returns true on the tick the timer is (or stays) empty,
// i.e. when the player must die.
bool collectorTick(CollectorComp* c, bool timerActive, f32 dt);

// A cigarette was collected: count it and refill the timer.
void collectorOnPickup(CollectorComp* c);
