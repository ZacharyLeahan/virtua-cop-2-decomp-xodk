/* Camera: CAMMOV rail playback, target tracking, view matrix. 0x408430-0x408a50, 0x4296d0-0x4298a0,
 * 0x403730. The camera is the struct g_camera (Camera, r3d.h); every tick Camera_Update steps the
 * rail / behaviour and Camera_ApplyView multiplies the view transform onto the matrix stack base
 * (which Game_Frame has loaded with the screen-scale matrix, see Camera_CopyToRender). */
#include "r3d.h"

#define CAM ((Camera *)VA_g_camera)

/* Camera-to-world matrix into g_cameraWorld (0x4db940): translate, yaw, pitch, roll, then the
 * inverse of the screen-scale base matrix (mirrored when g_cameraSelect). */
void __cdecl re_Camera_StoreWorld(const Camera *cam)
{
    Mat_PushUnit();
    Mat_Translate(cam->pos[0], cam->pos[1], cam->pos[2]);
    Mat_RotY(cam->ry);
    Mat_RotX(cam->rx);
    Mat_RotZ(cam->rz);
    const float *inv = g_cameraSelect ? (const float *)0x455e08 : (const float *)0x455df8;
    Mat_Scale(inv[0], inv[1], inv[2]);
    Mat_GetCurrent(g_cameraWorld);
    Mat_Pop();
}

/* World-to-view onto the current matrix: roll, pitch, yaw and position, all negated. */
void __cdecl re_Camera_ApplyView(const Camera *cam)
{
    Mat_RotZ((short)-cam->rz);
    Mat_RotX((short)-cam->rx);
    Mat_RotY((short)-cam->ry);
    Mat_Translate(-cam->pos[0], -cam->pos[1], -cam->pos[2]);
    Camera_StoreWorld(cam);
}

/* Half the vertical field of view as a binary angle: atan(halfH / focal). */
void __cdecl re_Camera_CalcHalfFovY(Camera *cam)
{
    float halfH = (long double)(uint16_t)g_winHalfH;
    cam->halfFovY = Math_Atan2(g_focal, halfH);
}

/* One tick of CAMMOV rail playback: take the next key (position + yaw/pitch). On alternate ticks of
 * one player state (g_playerState->+0x18 != 0, +0x1a == 1, odd g_4dcdb2) the camera instead moves
 * half-way towards the current key without consuming it. */
void __cdecl re_Camera_RailStep(Camera *cam)
{
    const CamKey *k = cam->key;
    int16_t pitch = k->rx, yaw = k->ry;
    float p[3] = { k->pos[0], k->pos[1], k->pos[2] };
    if (!cam->railActive)
        return;
    const uint8_t *ps = MEM(uint8_t *, 0x4cf164);
    uint16_t g = MEM(uint16_t, 0x4dcdb2);
    if (*(const int16_t *)(ps + 0x18) != 0 && *(const int16_t *)(ps + 0x1a) == 1 && g != 0 && (g & 1)) {
        float x = ((long double)p[0] - cam->pos[0]) * 0.5f + cam->pos[0];
        float y = ((long double)p[1] - cam->pos[1]) * 0.5f + cam->pos[1];
        float z = ((long double)p[2] - cam->pos[2]) * 0.5f + cam->pos[2];
        p[0] = x; p[1] = y; p[2] = z;
        yaw = (int16_t)((((int)yaw - cam->railRy) >> 1) + cam->railRy);
        pitch = (int16_t)((((int)pitch - cam->railRx) >> 1) + cam->railRx);
    } else {
        cam->keyIndex++;
        cam->key = k + 1;
    }
    cam->railRy = yaw;
    cam->railRx = pitch;
    cam->pos[0] = p[0]; cam->pos[1] = p[1]; cam->pos[2] = p[2];
    if ((cam->flags & 0xf) == 0) {
        cam->ry = yaw;
        cam->rx = pitch;
    }
    if (*cam->stops == cam->keyIndex) {
        cam->railActive = 0;
        cam->stops++;
    }
    if (cam->keyEnd < cam->keyIndex) {
        MEM(uint8_t, 0x4db8a6)++;
        Camera_LoadRail();               /* rail finished: start the next rail */
    }
}

/* Pitch/yaw from the camera to the tracked target (g_playerState->+0x2c, or the midpoint of the
 * two targets when +1 == 2). Nothing is written when there is no target. */
void __cdecl re_Camera_AimAngles(const Camera *cam, int16_t *outPitch, int16_t *outYaw)
{
    const uint8_t *ps = MEM(uint8_t *, 0x4cf164);
    int16_t basePitch = 0, baseYaw = 0;
    float t[3];
    uint8_t mode = ps[1];
    if (mode == 0)
        return;
    const uint8_t *a = *(uint8_t *const *)(ps + 0x2c);
    if (mode == 1) {
        t[0] = *(const float *)(a + 0x7c); t[1] = *(const float *)(a + 0x80); t[2] = *(const float *)(a + 0x84);
        if (*(const int16_t *)(ps + 0x18) != 7) {
            basePitch = (int16_t)-*(const int16_t *)(a + 0x54c);
            baseYaw = (int16_t)-*(const int16_t *)(a + 0x54e);
        }
    } else {
        const uint8_t *b = *(uint8_t *const *)(ps + 0x30);
        t[0] = ((long double)*(const float *)(b + 0x7c) + *(const float *)(a + 0x7c)) * 0.5f;
        t[1] = ((long double)*(const float *)(b + 0x80) + *(const float *)(a + 0x80)) * 0.5f;
        t[2] = ((long double)*(const float *)(b + 0x84) + *(const float *)(a + 0x84)) * 0.5f;
    }
    float dz = (long double)t[2] - cam->pos[2];
    float dx = (long double)t[0] - cam->pos[0];
    float dy = (long double)t[1] - cam->pos[1];
    *outYaw = (int16_t)(baseYaw + Math_Atan2(dz, dx));
    float d2 = (long double)dz * dz + (long double)dx * dx;
    float d = Math_Sqrtf(d2);
    *outPitch = (int16_t)(basePitch - Math_Atan2(d, dy));
}

/* Behaviour callback: look straight at the target. */
void __cdecl re_Camera_LookAtTarget(Camera *cam)
{
    int16_t pitch, yaw;
    Camera_AimAngles(cam, &pitch, &yaw);
    cam->rx = pitch;
    cam->ry = yaw;
}

/* Behaviour callback: turn towards the target over trackSteps ticks (16-bit integer steps), with the
 * remaining error tracked in g_camTrackErr while the rail runs. Then switch to Camera_LookAtTarget. */
void __cdecl re_Camera_TrackTarget(Camera *cam)
{
    int16_t pitch, yaw;
    Camera_ZoomToTarget();
    Camera_AimAngles(cam, &pitch, &yaw);
    if (cam->trackSteps <= cam->trackStep)
        return;
    int16_t n = (int16_t)(cam->trackSteps - cam->trackStep);
    int16_t ry0 = cam->ry, rx0 = cam->rx;
    int16_t dyaw = (int16_t)((int16_t)(yaw - ry0) / n);
    int16_t dpitch = (int16_t)((int16_t)(pitch - rx0) / n);
    int16_t rx = (int16_t)(rx0 + dpitch);
    int16_t ry = (int16_t)(dyaw + ry0);
    cam->trackLeft = n;
    cam->trackDRy = dyaw;
    cam->trackDRx = dpitch;
    cam->ry = ry;
    cam->rx = rx;
    cam->fov += cam->fovSpeed;
    if (cam->railActive) {
        int16_t ep = (int16_t)(pitch - rx), ey = (int16_t)(yaw - ry);
        int16_t *err = &MEM(int16_t, 0x4db970);
        int ae = ep > 0 ? ep : -ep, ag = err[0] > 0 ? err[0] : -err[0];
        if (ae > ag) cam->rx = (int16_t)(ep - err[0] + rx);
        else err[0] = ep;
        ae = ey > 0 ? ey : -ey; ag = err[2] > 0 ? err[2] : -err[2];
        if (ae > ag) cam->ry = (int16_t)(cam->ry + (int16_t)(ey - err[2]));
        else err[2] = ey;
    }
    cam->trackStep++;
    if (cam->trackSteps == cam->trackStep) {
        cam->update = (void (__cdecl *)(Camera *))VA_Camera_LookAtTarget;
        cam->flags = 2;
    }
}

/* When the tracked target(s) stop (actor +0x550), hand the camera to Camera_ScriptWait. */
void __cdecl re_Camera_CheckTargets(Camera *cam)
{
    if (cam->flags & 0xc)
        return;
    const uint8_t *ps = MEM(uint8_t *, 0x4cf164);
    uint8_t mode = ps[1];
    if (mode == 0)
        return;
    const uint8_t *a = *(uint8_t *const *)(ps + 0x2c);
    if (mode == 2) {
        const uint8_t *b = *(uint8_t *const *)(ps + 0x30);
        if (a[0x550] != 0 || b[0x550] != 0)
            return;
        cam->flags = 4;
        cam->update = (void (__cdecl *)(Camera *))VA_Camera_ScriptWait;
        cam->_22 = 5;
        return;
    }
    if (a[0x550] != 0)
        return;
    cam->update = (void (__cdecl *)(Camera *))VA_Camera_ScriptWait;
    cam->_22 = 5;
    cam->flags = 4;
}

/* Start tracking target t1 (or t2 if it is nearer: smaller +0x90): remember the initial aim error. */
void __cdecl re_Camera_StartTracking(const uint8_t *t1, const uint8_t *t2)
{
    int16_t pitch, yaw;
    Camera_AimAngles(CAM, &pitch, &yaw);
    MEM(int16_t, 0x4db970) = (int16_t)(pitch - CAM->rx);
    MEM(int16_t, 0x4db974) = (int16_t)(yaw - CAM->ry);
    MEM(const uint8_t *, 0x4db978) = t1;
    if (t2 != 0 && !(*(const float *)(t2 + 0x90) >= *(const float *)(t1 + 0x90)))
        MEM(const uint8_t *, 0x4db978) = t2;
    MEM(uint16_t, 0x4db8ce) = 0;
    MEM(uint16_t, 0x4db8cc) = MEM(const uint8_t *, 0x4db978)[0x4d7];
    Camera_ZoomToTarget();
}

/* Sprite scale constants that follow the focal length (HUD/effect records around 0x52b770). */
void __cdecl re_Hud_SyncFocal(void)
{
    int16_t v = (int16_t)r3d_ftol(g_focal * (long double)MEM(float, 0x44d0f4));
    MEM(int16_t, 0x52b808) = v;
    MEM(int16_t, 0x52b810) = v;
    MEM(uint32_t, 0x52b7e4) = 0x3f61743f;
    MEM(int16_t, 0x52b7a8) = v;
    MEM(int16_t, 0x52b7b0) = v;
    MEM(uint32_t, 0x52b784) = 0x3f61743f;
    MEM(float, 0x52b7d0) = (long double)MEM(int16_t, 0x52b80c) * MEM(float, 0x44d0f8);
    MEM(float, 0x52b770) = (long double)MEM(int16_t, 0x52b7ac) * MEM(float, 0x44d0f8);
}

/* Per-tick camera of the in-game state: pick targets, rail step, behaviour callback, then the
 * projection, the view matrix and the light direction (rotated into view space). */
void __cdecl re_Camera_Update(void)
{
    Camera_SelectTargets();
    Camera_CheckTargets(CAM);
    Camera_RailStep(CAM);
    CAM->update(CAM);
    Hud_SyncFocal();
    Gfx_SetPerspective(CAM->fov);
    Camera_ApplyView(CAM);
    Camera_CalcHalfFovY(CAM);
    Mat_PushUnit();
    Mat_RotX(CAM->rx);
    Mat_RotY(CAM->ry);
    Mat_RotZ(CAM->rz);
    Mat_TransformPoint(r3d_bitsf(0xbf3504f3u), r3d_bitsf(0xbf3504f3u), 0.0f, g_lightDir);  /* (-1/sqrt2, -1/sqrt2, 0) */
    Mat_Pop();
}

/* Same without the rail step and the light. */
void __cdecl re_Camera_UpdateNoRail(void)
{
    Camera_SelectTargets();
    Camera_CheckTargets(CAM);
    CAM->update(CAM);
    Hud_SyncFocal();
    Gfx_SetPerspective(CAM->fov);
    Camera_ApplyView(CAM);
    Camera_CalcHalfFovY(CAM);
}

/* Only rebuild projection and view from the current camera. */
void __cdecl re_Camera_Refresh(void)
{
    Hud_SyncFocal();
    Gfx_SetPerspective(CAM->fov);
    Camera_ApplyView(CAM);
    Camera_CalcHalfFovY(CAM);
}

/* Free camera drift: position += velocity, angles and fov += their per-tick steps, then refresh. */
void __cdecl re_Camera_Drift(void)
{
    Camera *c = CAM;
    float x = (long double)c->pos[0] + c->vel[0];
    float y = (long double)c->pos[1] + c->vel[1];
    float z = (long double)c->vel[2] + c->pos[2];
    c->pos[0] = x; c->pos[1] = y; c->pos[2] = z;
    c->rx += c->trackDRx;
    c->ry += c->trackDRy;
    c->fov += c->fovSpeed;
    Hud_SyncFocal();
    Gfx_SetPerspective(c->fov);
    Camera_ApplyView(c);
    Camera_CalcHalfFovY(c);
}

/* ---- rail selection, scripted moves, target selection (0x429020-0x429620) ---- */

#define CAM_RAIL_INDEX   MEM(int8_t, 0x4db8a6)      /* which CAMMOV rail of the scene is running */
#define CAM_TRACK_ERR_P  MEM(int16_t, 0x4db970)     /* tracking: remaining pitch / yaw error */
#define CAM_TRACK_ERR_Y  MEM(int16_t, 0x4db974)
#define CAM_TARGET       MEM(uint8_t *, 0x4db978)   /* actor the camera zooms on */
#define PLAYER_STATE     MEM(uint8_t *, 0x4cf164)   /* +1 target mode, +2/+3 target ids, +0xb scene, +0x18 stage, +0x2c/+0x30 targets */

/* CAMMOV rail descriptor (12 bytes) in the per-stage, per-scene tables at 0x4affd0. */
typedef struct CamRail {
    const CamKey *keys;
    int32_t count;                /* last key index (becomes keyEnd) */
    const uint16_t *stops;
} CamRail;

/* Actor yaw relative to the camera direction (actor +0x2bc), unless actor flag 0x800. */
void __cdecl re_Actor_FaceCamera(uint8_t *actor)
{
    if (*(const uint32_t *)(actor + 0x788) & 0x800)
        return;
    float dx = (long double)CAM->pos[0] - *(const float *)(actor + 0x8c);
    float dz = (long double)CAM->pos[2] - *(const float *)(actor + 0x94);
    int16_t a = Math_Atan2(dz, dx);
    *(int16_t *)(actor + 0x2bc) = (int16_t)((int16_t)(a - *(const int16_t *)(actor + 0x27a)) - 0x8000);
}

/* Camera to defaults: everything zero, fov and fov target 0x182d (about 34 degrees), behaviour
 * Camera_HoldFov, rail 0, no tracking. */
void __cdecl re_Camera_Reset(void)
{
    uint32_t *p = (uint32_t *)CAM;
    for (int i = 0; i < 0x23; i++) p[i] = 0;
    CAM->rx = 0; CAM->pos[0] = 0; CAM->ry = 0; CAM->rz = 0; CAM->pos[1] = 0;
    CAM->fov = 0x182d; CAM->pos[2] = 0; CAM->fovTarget = 0x182d;
    CAM->flags = 0; CAM->fovSpeed = 0; CAM->railActive = 0; CAM->trackStep = 0;
    CAM_RAIL_INDEX = 0;
    CAM_TRACK_ERR_P = 0;
    MEM(uint8_t, 0x4db97c) = 0;
    CAM_TRACK_ERR_Y = 0;
    CAM_TARGET = 0;
    MEM(uint16_t, 0x4db97e) = 0;
    CAM->update = (void (__cdecl *)(Camera *))VA_Camera_HoldFov;
    MEM(uint16_t, 0x4db972) = 0;
}

void __cdecl re_Camera_ResetAll(void)
{
    Camera_Reset();
    Camera_RestartRail();
}

/* Start the current rail from its first key. keyIndex is the stage's script clock (g_stageTimer). */
void __cdecl re_Camera_RestartRail(void)
{
    CAM->keyIndex = 0;
    Camera_LoadRail();
}

/* Load rail CAM_RAIL_INDEX of the current stage/scene: position and angles from key 0, then point
 * at key 1. */
void __cdecl re_Camera_LoadRail(void)
{
    const uint8_t *ps = PLAYER_STATE;
    const CamRail *const *scenes = MEM(const CamRail *const **, 0x4affd0 + 4 * *(const int16_t *)(ps + 0x18));
    const CamRail *r = &scenes[*(const int8_t *)(ps + 0xb)][CAM_RAIL_INDEX];
    const CamKey *k = r->keys;
    CAM->key = k;
    CAM->keyEnd = (uint16_t)r->count;
    CAM->stops = r->stops;
    CAM->pos[0] = k->pos[0]; CAM->pos[1] = k->pos[1]; CAM->pos[2] = k->pos[2];
    int16_t yaw = k->ry, pitch = k->rx;
    CAM->ry = yaw;
    CAM->key = k + 1;
    CAM->rx = pitch;
    CAM->railRy = yaw;
    CAM->railRx = pitch;
}

/* Default behaviour: snap the fov to its target. */
void __cdecl re_Camera_HoldFov(Camera *cam)
{
    (void)cam;
    CAM->fov = CAM->fovTarget;
}

/* Behaviour after the targets died (Camera_CheckTargets): wait `_22` ticks, then return to the rail
 * pose over 30 ticks (Camera_ReturnToRail). */
void __cdecl re_Camera_ScriptWait(Camera *cam)
{
    (void)cam;
    if (--CAM->_22 != 0)
        return;
    CAM->trackSteps = 30;
    CAM->trackStep = 30;
    Camera_CalcReturnSteps();
    CAM->flags = 8;
    CAM->update = (void (__cdecl *)(Camera *))VA_Camera_ReturnToRail;
}

/* Turn back towards the rail angles and the default fov, one step per tick; clear the targets at the end. */
void __cdecl re_Camera_ReturnToRail(Camera *cam)
{
    (void)cam;
    CAM->fov += CAM->fovSpeed;
    if (CAM->fovSpeed < 0) {
        if (CAM->fov < 0x182d) CAM->fov = 0x182d;
    } else {
        if (CAM->fov > 0x182d) CAM->fov = 0x182d;
    }
    Camera_CalcReturnSteps();
    CAM->ry += CAM->trackDRy;
    CAM->rx += CAM->trackDRx;
    if (--CAM->trackStep != 0)
        return;
    CAM->flags = 0;
    CAM->update = (void (__cdecl *)(Camera *))VA_Camera_HoldFov;
    PLAYER_STATE[1] = 0;
    PLAYER_STATE[2] = 0xff;
    PLAYER_STATE[3] = 0xff;
    *(uint8_t **)(PLAYER_STATE + 0x2c) = 0;
    *(uint8_t **)(PLAYER_STATE + 0x30) = 0;
}

/* Choose what the camera looks at: the live, targetable actors (record[0] == 1, +0x550 == 1) among
 * the 10 actor slots. Two actors of different groups (+0x4d8) are framed together; otherwise the one
 * with the smallest priority byte (+0xa). Starts Camera_TrackTarget. Skipped while flags & 3. */
void __cdecl re_Camera_SelectTargets(void)
{
    uint8_t *list[10];
    int16_t n = 0;
    if (CAM->flags & 3)
        return;
    for (int16_t i = 0; i < 10; i++) {
        uint8_t *a = (uint8_t *)VA_g_actors + i * 0x5d0;
        if (a[0] == 1 && a[0x550] == 1)
            list[n++] = a;
    }
    uint8_t *ps = PLAYER_STATE;
    if (n == 0) {
        ps[1] = 0;
        return;
    }
    uint8_t *t = list[0], *t2 = 0;
    if (n == 1) {
        PLAYER_STATE[1] = (uint8_t)n;
    } else if (n == 2) {
        uint8_t *b = list[1];
        if (b[0x4d8] != t[0x4d8]) {
            PLAYER_STATE[1] = (uint8_t)n;
            PLAYER_STATE[3] = b[1];
            *(uint8_t **)(PLAYER_STATE + 0x30) = b;
            b[0x590] = 1;
            t2 = b;
        } else {
            PLAYER_STATE[1] = 1;
            if ((int8_t)t[0xa] > (int8_t)b[0xa])
                t = b;
        }
    } else {
        for (int16_t i = 1; i < n; i++)
            if ((int8_t)t[0xa] > (int8_t)list[i][0xa])
                t = list[i];
        PLAYER_STATE[1] = 1;
    }
    PLAYER_STATE[2] = t[1];
    *(uint8_t **)(PLAYER_STATE + 0x2c) = t;
    t[0x590] = 1;
    CAM->trackDRy = 0;
    CAM->trackDRx = 0;
    CAM->flags = 1;
    CAM->update = (void (__cdecl *)(Camera *))VA_Camera_TrackTarget;
    Camera_StartTracking(t, t2);
}

/* Fov change per tick so the target (CAM_TARGET) fills the view: twice the angle subtended by a
 * fixed half-size (352, or 670.48 for type 0xff at +0x500) at its distance (+0x90), spread over the
 * remaining tracking ticks. Targets of state 6 (+0x4ce) freeze the fov. */
void __cdecl re_Camera_ZoomToTarget(void)
{
    const uint8_t *t = CAM_TARGET;
    if (t == 0)
        return;
    float halfSize = t[0x500] == 0xff ? 352.0f : r3d_bitsf(0x44279e7au);
    int16_t want = (int16_t)(Math_Atan2(*(const float *)(t + 0x90), halfSize) * 2);
    if (CAM->trackSteps > CAM->trackStep)
        CAM->fovSpeed = (int16_t)((int)(int16_t)(want - CAM->fov) / ((int)CAM->trackSteps - (int)CAM->trackStep));
    else
        CAM->fovSpeed = (int16_t)(want - CAM->fov);
    if (CAM_TARGET[0x4ce] == 6)
        CAM->fovSpeed = 0;
}

/* Per-tick steps (16-bit) to get from the current fov/pitch/yaw back to the rail's in trackStep ticks. */
void __cdecl re_Camera_CalcReturnSteps(void)
{
    int16_t n = CAM->trackStep;
    CAM->fovSpeed = (int16_t)((int16_t)(CAM->fovTarget - CAM->fov) / n);
    CAM->trackDRx = (int16_t)((int16_t)(CAM->railRx - CAM->rx) / n);
    CAM->trackDRy = (int16_t)((int16_t)(CAM->railRy - CAM->ry) / n);
}

/* Aim offsets for an actor looking at the camera from point obj+0x70: yaw / 11 into +0x54e and
 * pitch / 13 into +0x54c, relative to the camera angles. */
void __cdecl re_Camera_AimFromPoint(uint8_t *obj)
{
    float dx = (long double)*(const float *)(obj + 0x70) - CAM->pos[0];
    float dy = (long double)*(const float *)(obj + 0x74) - CAM->pos[1];
    float dz = (long double)*(const float *)(obj + 0x78) - CAM->pos[2];
    int16_t yaw = Math_Atan2(dz, dx);
    float h = dx / Math_SinLut(yaw);
    int16_t pitch = (int16_t)-Math_Atan2(h, dy);
    *(int16_t *)(obj + 0x54e) = (int16_t)((int16_t)(yaw - CAM->ry) / 11);
    *(int16_t *)(obj + 0x54c) = (int16_t)((int16_t)(pitch - CAM->rx) / 13);
}
