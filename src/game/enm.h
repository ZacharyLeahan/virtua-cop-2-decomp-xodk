/* Lane ACT: enemies (the gameplay actors).  See docs/decomp-act.md section "Enemies".
 *
 * g_actors (0x52bbe0) is a static array of 10 Enemy records of 0x5d0 bytes (0x52bbe0..0x52f600).  Enemy_SpawnWave
 * (0x4146b0) walks the stage's spawn list (0x52b330, EnemySpawnEntry[g_enemySpawnCount]) and calls Enemy_Spawn (0x414830)
 * on records of the current wave; Enemy_UpdateAll (0x414b10) runs 7 per-enemy steps every tick for every active slot.
 * Field names are [G] unless the comment says what reads them. */
#ifndef VC2_ENM_H
#define VC2_ENM_H
#include "act.h"

typedef struct Enemy Enemy;
typedef void (__cdecl *EnemyFn)(Enemy *);

/* 0x14-byte hit sphere: bone index, centre in bone space, radius (world units, projected by g_focal / z). Used by
 * Shot_HitSphere (0x431df0) against a decoded gun port (aim at port+0x14/+0x16 in screen units, tolerance port+0x30). */
typedef struct EnemyHitPart {
    int8_t bone;           /* 0x00: index into Enemy.bone[] */
    uint8_t pad[3];
    float c[3];            /* 0x04 */
    float r;               /* 0x10 */
} EnemyHitPart;

/* Per-type info, tbl 0x4927f0[rec->type] -> Enemy.type */
typedef struct EnemyType {
    const float *skel;            /* 0x00: bone offsets (translate per bone, +0xc..), read by Enemy_BuildBones 0x40acc0 */
    const EnemyHitPart *hitParts; /* 0x04: 21 hit spheres (Enemy_HitTestParts) */
    void ***models;               /* 0x08: **models = the 15 body-part model pointers copied to Enemy.partModel */
    uint8_t flags;                /* 0x0c: -> Enemy.typeFlags (bit 2: "counts as alive" for the wave test) */
    uint8_t pad0d[3];
    void *weapon;                 /* 0x10: weapon model set (0x40bb50 picks parts by Enemy.weapon) */
} EnemyType;

struct Enemy {
    uint8_t active;        /* 0x000: slot in use (Enemy_UpdateAll / Spawn test this byte) */
    uint8_t slot;          /* 0x001: index in g_actors */
    uint8_t pad002[2];
    EnemyFn fn;            /* 0x004: per-tick state function, = tbl_EnemyState[state] (0x46d8a8) via Enemy_SetStateFn */
    int8_t state;          /* 0x008: index into tbl_EnemyState (0..0x2x; 8 = detached / falling, 0x1c ...) */
    uint8_t b09;
    uint8_t prio;          /* 0x00a: spawn-list index; the camera targets the smallest */
    uint8_t shootable;     /* 0x00b: 1 = Enemy_HitTest runs (0 for kind 5) */
    uint32_t flags;        /* 0x00c: 0xe = dying/down (no prev-pos copy), 0x10 = detached from its stage object, 0x14 no push */
    int16_t rot[3];        /* 0x010: x, y, z angles of the root (rot[1] = heading from the spawn record) */
    uint8_t pad016[2];
    float pos[3];          /* 0x018: position (world; = attachObj matrix x attachOfs when attached, Enemy_Attach 0x415f50) */
    uint32_t w024[6];      /* 0x024..0x038: zeroed on spawn */
    void *motion;          /* 0x03c: running motion (0x431af0 applies it when non-zero) */
    const uint8_t *motEvents; /* 0x040: motion event stream {frame, op, arg}: sound / muzzle flash (0x40b970) */
    uint16_t frame;        /* 0x044: motion frame, += motSpeed + 1 per tick */
    int16_t h046;
    uint16_t motRepeat;    /* 0x048 */
    int16_t motReq;        /* 0x04a: requested motion id (0x40ac10 starts it) */
    int16_t motCur;        /* 0x04c */
    int16_t motPending;    /* 0x04e */
    uint32_t w050[2];
    float rootOfs[3];      /* 0x058: motion root offset, translated after pos/rot (0x426e50) */
    float worldVel[3];     /* 0x064: worldPos delta of this tick */
    float worldPos[3];     /* 0x070: root position in world space = rootMtx translation (0x426e50) */
    float prevWorldPos[3]; /* 0x07c: worldPos copy, only while (flags & 0xe) == 0 (Enemy_SavePrevPos 0x414b90) */
    float viewPos[3];      /* 0x088: root in view space (0x426f40) */
    float projScale;       /* 0x094: g_focal / viewPos.z */
    float screen[2];       /* 0x098: projected root; |x| <= 186, |y| <= 130 -> onScreen */
    uint8_t onScreen;      /* 0x0a0: bone build, draw and hit test run only when set */
    uint8_t a1;
    uint8_t alwaysOn;      /* 0x0a2: rec[0xb] & 0x80: onScreen forced */
    uint8_t drawKind;      /* 0x0a3: rec[0xb] & 0x7f; & 0xf (or 2 if & 0x10) selects the Enemy_Draw pair (0x459478) */
    float rootMtx[12];     /* 0x0a4: world matrix of the root (0x426e50): the enemy's world transform */
    uint8_t motStep, d5, noShadow, d7; /* 0x0d4 */
    const EnemyType *type; /* 0x0d8 */
    int16_t joint[16][3];  /* 0x0dc: joint angles (z, y, x per bone), written by the motion player */
    float bone[16][12];    /* 0x13c: bone matrices (world), built each tick by Enemy_BuildBones (0x40acc0) */
    uint8_t pad43c[4];
    void *partModel[15];   /* 0x440: body-part models, drawn with bone[1+i] (0x40b3a0); [4], [7] = weapon parts (0x40bb50) */
    uint8_t pad47c[0x4bc - 0x47c];
    const uint8_t *script; /* 0x4bc: rec->script + 2 (first byte = weapon) */
    uint32_t w4c0;
    const struct EnemySpawnRec *rec; /* 0x4c4 */
    int32_t hitPart;       /* 0x4c8: index of the nearest hit sphere this tick (Enemy_HitTestParts), else 0 */
    uint8_t hitBone;       /* 0x4cc: bone of that sphere (1 = forced by debug port bit) */
    uint8_t b4cd;
    uint8_t kind;          /* 0x4ce: rec[0]; & 0x38 = AI class (8, 0x10, 0x18, 0x20: Enemy_RunAi), & 0xc0 = no hit-fx / dead */
    uint8_t b4cf;          /* 0x4cf: rec[8] */
    int16_t h4d0;          /* 0x4d0: rec + 0x1a */
    uint8_t b4d2;          /* 0x4d2: rec[7] */
    uint8_t pad4d3;
    int16_t h4d4;
    uint8_t noDraw;        /* 0x4d6: skips Enemy_Draw and the hit fx */
    uint8_t hp;            /* 0x4d7: rec[3], scaled by tbl 0x46d898[g_stageCtx[0xc]] when 0x52b32c */
    uint8_t group;         /* 0x4d8: rec[0xa]; the camera frames two targets of different groups */
    uint8_t motSpeed;      /* 0x4d9 */
    int16_t h4da;
    uint32_t w4dc;         /* 0x4dc: rec + 0x20 */
    uint32_t w4e0;
    uint8_t b4e4, b4e5, b4e6;
    uint8_t aim;           /* 0x4e7: rec[9] * 4 | rec[9]; bits 0..1 head tracking, cleared to & 0xc each tick */
    int16_t headX, headY;  /* 0x4e8: head angles towards the camera (0x427040) */
    int16_t h4ec, h4ee;
    uint8_t b4f0;
    uint8_t weapon;        /* 0x4f1: first byte of rec->script */
    uint8_t typeFlags;     /* 0x4f2: type->flags */
    uint8_t b4f3;          /* 0x4f3: rec[5] */
    uint32_t w4f4;
    uint8_t pad4f8[6];
    int16_t h4fe;
    uint8_t attachObj;     /* 0x500: g_stageObjs slot the enemy rides on (0xff = none); 0x415f50 builds attachMtx from it */
    uint8_t pad501;
    int16_t attachRot;     /* 0x502: heading relative to that object (0x8000 - rot[1] on spawn) */
    float attachOfs[3];    /* 0x504: position in the object's frame (= spawn pos) */
    int16_t h510;
    uint8_t pad512[2];
    uint32_t w514;
    uint8_t b518[4];
    int8_t muzzle;         /* 0x51c: muzzle-flash ticks left (drawn by 0x40bb00 with muzzleMtx) */
    uint8_t b51d;
    uint8_t hitFx[21];     /* 0x51e: per hit sphere spark age (0x40b830) */
    uint8_t b533[21];
    uint32_t hitFxMask;    /* 0x548: live sparks */
    int16_t h54c, h54e;
    uint8_t targetable;    /* 0x550: camera may target it (Camera_SelectTargets) */
    uint8_t hasHp;         /* 0x551: rec[3] != 0 */
    uint8_t b552;
    uint8_t hitBits;       /* 0x553: shot results of this tick: 1/2 coarse hit by P1/P2, 0x10/0x20 part hit by P1/P2 */
    uint8_t b554;          /* 0x554: rec[0xb] & 0xf */
    uint8_t b555;
    uint8_t pad556[2];
    float muzzleMtx[12];   /* 0x558 */
    uint32_t w588;         /* 0x588: spark style bits */
    uint8_t pad58c[4];
    uint8_t camTarget;     /* 0x590: set by Camera_SelectTargets */
    uint8_t b591, b592;
    uint8_t pad593[5];
    float attachMtx[12];   /* 0x598: world matrix of the attach point (0x415f50), used instead of pos/rot by 0x426e50 */
    struct EnemySpawnEntry *entry; /* 0x5c8 */
    uint8_t pad5cc[4];
};
_Static_assert(sizeof(Enemy) == 0x5d0, "Enemy size");
_Static_assert(offsetof(Enemy, rootMtx) == 0xa4, "rootMtx");
_Static_assert(offsetof(Enemy, bone) == 0x13c, "bone");
_Static_assert(offsetof(Enemy, partModel) == 0x440, "partModel");
_Static_assert(offsetof(Enemy, hitPart) == 0x4c8, "hitPart");
_Static_assert(offsetof(Enemy, attachObj) == 0x500, "attachObj");
_Static_assert(offsetof(Enemy, hitFxMask) == 0x548, "hitFxMask");
_Static_assert(offsetof(Enemy, hitBits) == 0x553, "hitBits");
_Static_assert(offsetof(Enemy, attachMtx) == 0x598, "attachMtx");

/* 0x24-byte enemy spawn record (Enemy_Spawn) */
typedef struct EnemySpawnRec {
    uint8_t kind;          /* 0x00 -> Enemy.kind */
    uint8_t wave;          /* 0x01: spawned while g_stageCtx[0] == wave */
    uint8_t delay;         /* 0x02: -> g_stageCtx +0x10 / +0x12 (ticks before the next spawn) */
    uint8_t hp;            /* 0x03 */
    uint8_t type;          /* 0x04: index into tbl 0x4927f0 */
    uint8_t b5;            /* 0x05 -> 0x4f3 */
    uint8_t attach;        /* 0x06: stage-object id (StageObj +0xb) to ride on, 0xff = none */
    uint8_t b7;            /* 0x07 -> 0x4d2 */
    uint8_t b8;            /* 0x08 -> 0x4cf */
    uint8_t aim;           /* 0x09 -> 0x4e7 = aim * 4 | aim */
    int8_t group;          /* 0x0a -> 0x4d8; also skipped while (int8)g_stageCtx[4] < group */
    uint8_t draw;          /* 0x0b -> 0xa2 / 0xa3 / 0x554 */
    uint32_t pos[3];       /* 0x0c (float bits) */
    int16_t rotY;          /* 0x18 */
    int16_t h1a;           /* 0x1a -> 0x4d0 */
    const uint8_t *script; /* 0x1c */
    uint32_t w20;          /* 0x20 -> 0x4dc */
} EnemySpawnRec;

/* 8-byte entry of the stage's spawn list (0x52b330, count int16 at 0x52b43e) */
typedef struct EnemySpawnEntry {
    uint8_t live;          /* 0x0: 1 = still to spawn or alive */
    int8_t slot;           /* 0x1: g_actors slot, -1 = not spawned yet */
    uint8_t pad[2];
    const EnemySpawnRec *rec;
} EnemySpawnEntry;

#define ENEMIES ((Enemy *)(uintptr_t)VA_g_actors)
#define ENEMY_SPAWN_LIST ((EnemySpawnEntry *)(uintptr_t)0x52b330)
#define ENEMY_SPAWN_COUNT MEM(int16_t, 0x52b43e)

#endif
