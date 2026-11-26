#include "core/camera.h"
#include "types.h"
#include "core/game.h"
#include "global.h"
#include <raymath.h>

#define CAMERA_SENSITIVITY 0.003f
#define CAMERA_PITCH_LIMIT (89.0f * DEG2RAD)
#define CAMERA_EYE_OFFSET  0.7f

ECS_COMPONENT_DECLARE(CameraComp);

static Vector3 forwardFromAngles(f32 yaw, f32 pitch) {
    return (Vector3){sinf(yaw) * cosf(pitch), sinf(pitch), cosf(yaw) * cosf(pitch)};
}

static void applyMouseLook(CameraComp* cam) {
    Vector2 mouseDelta = GetMouseDelta();
    cam->yaw -= mouseDelta.x * CAMERA_SENSITIVITY;
    cam->pitch -= mouseDelta.y * CAMERA_SENSITIVITY;
    cam->pitch = Clamp(cam->pitch, -CAMERA_PITCH_LIMIT, CAMERA_PITCH_LIMIT);
}

void moveCamera(ecs_iter_t* it) {
    CameraComp* cam = ecs_field(it, CameraComp, 0);
    TransformComp* transform = ecs_field(it, TransformComp, 1);

    for (int i = 0; i < it->count; ++i) {
        if (g_Ctx.game.mouseLocked) {
            applyMouseLook(&cam[i]);
        }

        cam[i].forward = forwardFromAngles(cam[i].yaw, cam[i].pitch);
        cam[i].right = Vector3Normalize(Vector3CrossProduct(cam[i].forward, cam[i].cam.up));

        cam[i].cam.position =
            Vector3Add(transform[i].position, (Vector3){0.0f, CAMERA_EYE_OFFSET, 0.0f});
        cam[i].cam.target = Vector3Add(cam[i].cam.position, cam[i].forward);
    }
}

CameraComp cameraInit(void) {
    CameraComp camera = {0};
    camera.cam.position = (Vector3){0.0f, 2.0f, 0.0f};
    camera.cam.up = (Vector3){0.0f, 1.0f, 0.0f};
    camera.cam.fovy = 60.0f;
    camera.cam.projection = CAMERA_PERSPECTIVE;
    camera.forward = forwardFromAngles(0.0f, 0.0f);
    camera.right = Vector3Normalize(Vector3CrossProduct(camera.forward, camera.cam.up));
    camera.cam.target = Vector3Add(camera.cam.position, camera.forward);
    return camera;
}