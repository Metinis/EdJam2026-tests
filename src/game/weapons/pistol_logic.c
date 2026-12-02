#include "weapons/pistol_logic.h"

#include <math.h>

PistolComp pistolInit(void) {
    return (PistolComp){
        .ammo = PISTOL_MAG,
        .magCapacity = PISTOL_MAG,
        .magCount = PISTOL_MAG_COUNT,
    };
}

PistolEvent pistolTick(PistolComp* p, PistolInput in, f32 dt) {
    p->cooldown = fmaxf(p->cooldown - dt, 0.0f);

    bool canReload = p->magCount > 0 && p->ammo < p->magCapacity;
    if (in.fire && p->ammo > 0 && p->cooldown <= 0.0f && in.animCanFire) {
        p->ammo--;
        p->cooldown = PISTOL_FIRE_INTERVAL;
        return PISTOL_EVENT_FIRED;
    }
    if ((in.reload || p->ammo <= 0) && canReload && !in.animBusy) {
        p->magCount--;
        p->ammo = p->magCapacity;
        return PISTOL_EVENT_RELOADED;
    }
    return PISTOL_EVENT_NONE;
}
