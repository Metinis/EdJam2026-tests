#pragma once

#include <stdbool.h>

#include "weapons/pistol.h"

// Pure pistol rules (requirements FR-2, QA-4): no raylib, sound or physics, so
// the fire/reload decision can be unit tested (tests/test_pistol.c).
#define PISTOL_MAG           13
#define PISTOL_MAG_COUNT     13
#define PISTOL_FIRE_INTERVAL 0.2f // seconds between shots

typedef enum PistolEvent {
    PISTOL_EVENT_NONE,
    PISTOL_EVENT_FIRED,
    PISTOL_EVENT_RELOADED,
} PistolEvent;

typedef struct PistolInput {
    bool fire;        // trigger held
    bool reload;      // reload key pressed this frame
    bool animCanFire; // fire animation can (re)start
    bool animBusy;    // an animation (e.g. reload) is still playing
} PistolInput;

// Advances the pistol by dt and applies at most one action; the caller plays
// the matching sound/animation (and raycasts on PISTOL_EVENT_FIRED).
PistolEvent pistolTick(PistolComp* p, PistolInput in, f32 dt);
