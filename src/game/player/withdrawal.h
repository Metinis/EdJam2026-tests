#pragma once

#include <stdbool.h>

#include "types.h"

void withdrawalReset(void);
void withdrawalUpdate(f32 timerFrac, bool active, f32 dt);
void withdrawalOnSmoke(void);
