#pragma once

#include <stdbool.h>

#include "player/collector.h"

// Pure cigarette-timer rules (requirements FR-4, FR-5), unit tested in
// tests/test_collector.c. collectorSystem supplies input, raycasts and effects.

// Runs the timer down while `timerActive`, clamped at 0. Returns true when the
// timer is empty, i.e. the player must die.
bool collectorTick(CollectorComp* c, bool timerActive, f32 dt);

// A cigarette was collected: count it and refill the timer.
void collectorOnPickup(CollectorComp* c);
