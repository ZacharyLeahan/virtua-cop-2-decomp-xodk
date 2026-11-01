/* Rigid-body helpers, 0x4041b0-0x404c90: forces queued on a body are integrated once per tick into
 * the owning actor's velocity/position and the body's orientation. See r3d.h for the FP rules. */
#include "r3d.h"

/* Actor fields the integrator writes (0x5d0-byte actor records). */
#define ACT_F(a, off) (*(float *)((uint8_t *)(a) + (off)))
enum { ACT_POS = 0x8c, ACT_VEL = 0x17c, ACT_ACC = 0x26c };
#define CAMERA_G ((const Camera *)VA_g_camera)

/* Queue a force f applied at point r (both 3 floats); the slot is chosen by the low byte of nForces. */
void __cdecl re_Body_AddForce(RigidBody *b, const float *f, const float *r)
{
    uint8_t n = *(uint8_t *)&b->nForces;
    uint32_t *pf = (uint32_t *)b->force[0] + 3 * n, *pr = (uint32_t *)b->at[0] + 3 * n;
    pf[0] = ((const uint32_t *)f)[0]; pf[1] = ((const uint32_t *)f)[1]; pf[2] = ((const uint32_t *)f)[2];
    pr[0] = ((const uint32_t *)r)[0]; pr[1] = ((const uint32_t *)r)[1]; pr[2] = ((const uint32_t *)r)[2];
    b->nForces++;
    b->dirty = 1;
}

/* Set up a body from its parameter block and the actor's current angles (actor +0x278/27a/27c). */
void __cdecl re_Body_Init(const uint8_t *actor, RigidBody *b, const uint32_t *params)
{
    uint32_t *d = (uint32_t *)b;
    d[0x74 / 4] = params[0];
    d[0x78 / 4] = params[4];
    d[0x7c / 4] = params[5];
    d[0x80 / 4] = params[6];
    d[0x6c / 4] = params[1];
    d[0x70 / 4] = params[2];
    b->kind = (uint8_t)params[3];
    for (int i = 0; i < 24; i++) ((uint32_t *)b->points)[i] = params[7 + i];
    b->_122 = 0;
    b->dirty = 0;
    b->nForces = 0;
    ((uint32_t *)b->angVel)[2] = ((uint32_t *)b->angVel)[1] = ((uint32_t *)b->angVel)[0] = 0;
    Mat_PushUnit();
    Mat_RotZ(*(const int16_t *)(actor + 0x27c));
    Mat_RotY(*(const int16_t *)(actor + 0x27a));
    Mat_RotX(*(const int16_t *)(actor + 0x278));
    Mat_GetCurrent(b->rot);
    Mat_InvertRotation();
    Mat_GetCurrent(b->invRot);
    Mat_Pop();
}

/* One tick: sum the queued forces (consuming them) and their torques r x F, turn the force into
 * world space with the body matrix, divide by mass / inertia*mass, add gravity, integrate the actor's
 * velocity and position and the body's angular velocity, then rotate the body by it. */
void __cdecl re_Body_Step(uint8_t *actor, RigidBody *b)
{
    float acc[3] = { 0, 0, 0 };
    float alpha[3] = { 0, 0, 0 };
    float rotm[12];
    if (b->nForces != 0) {
        float fs[3] = { 0, 0, 0 }, tq[3] = { 0, 0, 0 };
        const float *f = b->force[0], *r = b->at[0];
        do {
            float sx = (long double)f[0] + fs[0];
            float sy = (long double)f[1] + fs[1];
            float sz = (long double)f[2] + fs[2];
            fs[0] = sx; fs[2] = sz; fs[1] = sy;
            tq[0] = ((long double)f[2] * r[1] - (long double)f[1] * r[2]) + tq[0];
            tq[1] = ((long double)r[2] * f[0] - (long double)f[2] * r[0]) + tq[1];
            tq[2] = ((long double)f[1] * r[0] - (long double)r[1] * f[0]) + tq[2];
            f += 3; r += 3;
        } while (--b->nForces != 0);
        Mat_Push();
        Camera_CopyToRender((const uint32_t *)b->rot);       /* slLoadMatrix(body->rot) */
        Mat_TransformPoint(fs[0], fs[1], fs[2], acc);
        Mat_Pop();
        acc[0] = acc[0] / (long double)b->mass;
        acc[1] = acc[1] / (long double)b->mass;
        acc[2] = acc[2] / (long double)b->mass;
        alpha[0] = tq[0] / ((long double)b->inertia[0] * b->mass);
        alpha[1] = tq[1] / ((long double)b->inertia[1] * b->mass);
        alpha[2] = tq[2] / ((long double)b->inertia[2] * b->mass);
    }
    const float kGravity = r3d_bitsf(0x3c32674fu);          /* .rdata 0x44d144: 0.0108889 */
    ACT_F(actor, ACT_ACC + 4) = (long double)acc[1] - kGravity;
    ACT_F(actor, ACT_VEL) = (long double)ACT_F(actor, ACT_VEL) + acc[0];
    float vy = (long double)ACT_F(actor, ACT_ACC + 4) + ACT_F(actor, ACT_VEL + 4);
    float vz = (long double)ACT_F(actor, ACT_VEL + 8) + acc[2];
    float px = (long double)ACT_F(actor, ACT_VEL) + ACT_F(actor, ACT_POS);
    ACT_F(actor, ACT_VEL + 4) = vy;
    ACT_F(actor, ACT_VEL + 8) = vz;
    ACT_F(actor, ACT_POS) = px;
    float py = (long double)ACT_F(actor, ACT_VEL + 4) + ACT_F(actor, ACT_POS + 4);
    float pz = (long double)ACT_F(actor, ACT_VEL + 8) + ACT_F(actor, ACT_POS + 8);
    ACT_F(actor, ACT_POS + 4) = py;
    ACT_F(actor, ACT_POS + 8) = pz;
    ACT_F(actor, ACT_ACC) = acc[0];
    ACT_F(actor, ACT_ACC + 8) = acc[2];
    float wx = (long double)b->angVel[0] + alpha[0];
    float wy = (long double)b->angVel[1] + alpha[1];
    float wz = (long double)b->angVel[2] + alpha[2];
    b->angVel[0] = wx; b->angVel[1] = wy; b->angVel[2] = wz;
    Mat_Push();
    Camera_CopyToRender((const uint32_t *)b->rot);
    Mat_FromRotVec(b->angVel, rotm);
    Mat_Multiply(rotm);
    Mat_GetCurrent(b->rot);
    Mat_InvertRotation();
    Mat_GetCurrent(b->invRot);
    Mat_Pop();
}

/* Per-tick body update with ground contact (the ground plane is actor +0x24, y up = +0x90):
 * 1. transform the 8 body points; points at or below the ground are contacts (bit mask in +0x122),
 *    and the actor is lifted by the deepest penetration;
 * 2. the direction from the camera to the actor, the body's up vector and the actor's velocity are
 *    expressed in body space (the camera direction is kept at body +0xe4);
 * 3. with contacts, the contact centroid (weighted by up . point) goes to Body_Collide (0x404220);
 * 4. Body_Step integrates; a body that has come to rest with all `kind` points down is put to sleep
 *    (dirty = 0) once its velocities flush to zero. */
void __cdecl re_Body_Update(uint8_t *actor, RigidBody *b)
{
    const float *pts = b->points[0];
    uint16_t mask = 0;
    uint8_t contacts = 0;
    float maxPen = 0.0f;
    float off = (long double)ACT_F(actor, ACT_POS + 4) - ACT_F(actor, 0x24);
    float t[3], up[3], velB[3], w[8], centroid[3];
    Mat_Push();
    Camera_CopyToRender((const uint32_t *)b->rot);
    for (int i = 0; i < 8; i++) {
        Mat_TransformPoint(pts[3 * i], pts[3 * i + 1], pts[3 * i + 2], t);
        long double y = (long double)off + t[1];
        t[1] = y;
        if (!(y > 0.0f)) {
            float pen = -t[1];
            contacts++;
            mask |= (uint16_t)(1u << i);
            if (pen > maxPen)
                maxPen = pen;
        }
    }
    Mat_Pop();
    ACT_F(actor, ACT_POS + 4) = (long double)ACT_F(actor, ACT_POS + 4) + maxPen;
    b->_122 = (int16_t)mask;
    float dx = (long double)ACT_F(actor, ACT_POS) - CAMERA_G->pos[0];
    float dy = (long double)ACT_F(actor, ACT_POS + 4) - CAMERA_G->pos[1];
    float dz = (long double)ACT_F(actor, ACT_POS + 8) - CAMERA_G->pos[2];
    float d2 = (long double)dy * dy + (long double)dz * dz + (long double)dx * dx;
    long double len = Math_Sqrtf(d2);
    dx = dx / len;
    dy = dy / len;
    dz = dz / len;
    Mat_Push();
    Camera_CopyToRender((const uint32_t *)b->invRot);
    Mat_TransformPoint(0.0f, 1.0f, 0.0f, up);
    float *vel = &ACT_F(actor, ACT_VEL);
    Mat_TransformPoint(vel[0], vel[1], vel[2], velB);
    Mat_TransformPoint(dx, dy, dz, (float *)((uint8_t *)b + 0xe4));
    Mat_Pop();
    if (mask != 0) {
        float sum = 0.0f;
        for (int i = 0; i < 8; i++) {
            if (mask & (1u << i)) {
                long double d = Vec_Dot(up, &pts[3 * i]);
                w[i] = d;
                sum = d + sum;
            }
        }
        centroid[0] = centroid[1] = centroid[2] = 0.0f;
        for (int i = 0; i < 8; i++) {
            if (mask & (1u << i)) {
                long double k = w[i] / (long double)sum;
                centroid[0] = pts[3 * i] * k + centroid[0];
                centroid[1] = pts[3 * i + 1] * k + centroid[1];
                centroid[2] = k * pts[3 * i + 2] + centroid[2];
            }
        }
        Body_Collide(actor, centroid, velB, up, b);
    }
    if (b->kind == 0) {
        Body_Step(actor, b);
        return;
    }
    if (!b->dirty)
        return;
    Body_Step(actor, b);
    if (b->kind != contacts)
        return;
    Vec_ZeroSmall(b->angVel, r3d_bitsf(0x3d4ccccdu));       /* 0.05 */
    Vec_ZeroSmall(vel, r3d_bitsf(0x3d4ccccdu));
    long double s = (long double)b->angVel[1] + b->angVel[2] + vel[1] + vel[2] + vel[0] + b->angVel[0];
    if (s == 0.0f || s != s)
        b->dirty = 0;
}

/* 0x408a50: the contact matrix K = 1 + [r]x^T diag(1/I) [r]x for a contact point r (body space), with
 * I the body's inertia diagonal. Symmetric; each off-diagonal is computed once and stored twice. */
void __cdecl re_Body_ContactK(const RigidBody *b, float *out, const float *r)
{
    static const float one = 1.0f;                          /* .rdata 0x44d164 */
    long double ix = one / b->inertia[0];
    long double iy = one / b->inertia[1];
    long double iz = one / b->inertia[2];
    long double t;
    t = -((long double)r[1] * r[0] * iz); out[3] = t; out[1] = t;
    t = -((long double)r[2] * r[0] * iy); out[6] = t; out[2] = t;
    t = -((long double)r[1] * r[2] * ix); out[7] = t; out[5] = t;
    out[0] = ((long double)r[1] * r[1] * iz + (long double)r[2] * r[2] * iy) + one;
    out[4] = ((long double)r[2] * r[2] * ix + (long double)r[0] * r[0] * iz) + one;
    out[8] = ((long double)r[1] * r[1] * ix + (long double)r[0] * r[0] * iy) + one;
}

/* 0x404220: contact response at point r (body space). The contact-point velocity v (in/out) gets
 * w x r added and is scaled by the mass; the impulse j solving K j = -v is found by Cramer's rule.
 * If j points along up (d = j.up > 0), the queued force at r is d(1 + p70) * (up + mu * t/|t|), with
 * t = j - d*up the tangential part and mu = min(|t| / (d(1 + p70)), p6c) the friction (p6c the cap). */
void __cdecl re_Body_Collide(uint8_t *actor, const float *r, float *v, const float *up, RigidBody *b)
{
    static const float zero = 0.0f, one = 1.0f;             /* .rdata 0x44d138, 0x44d13c */
    float K[9], k[3], j[3], n[3], fv[3], F[3];
    const float *w = b->angVel;
    (void)actor;
    v[0] = ((long double)w[1] * r[2] - (long double)w[2] * r[1]) + v[0];
    v[1] = ((long double)r[0] * w[2] - (long double)w[0] * r[2]) + v[1];
    v[2] = ((long double)w[0] * r[1] - (long double)r[0] * w[1]) + v[2];
    Body_ContactK(b, K, r);
    v[0] = (long double)v[0] * b->mass;
    v[1] = (long double)v[1] * b->mass;
    v[2] = (long double)b->mass * v[2];
    float det = Mat3_Det(K);
    k[0] = K[0]; k[1] = K[1]; k[2] = K[2];
    K[0] = -v[0]; K[1] = -v[1]; K[2] = -v[2];
    float d0 = Mat3_Det(K);
    K[0] = k[0]; K[1] = k[1]; K[2] = k[2];
    k[0] = K[3]; k[1] = K[4]; k[2] = K[5];
    K[3] = -v[0]; K[4] = -v[1]; K[5] = -v[2];
    float d1 = Mat3_Det(K);
    K[3] = k[0]; K[4] = k[1]; K[5] = k[2];
    K[6] = -v[0]; K[7] = -v[1]; K[8] = -v[2];
    long double d2 = Mat3_Det(K);
    j[0] = d0 / det;
    j[2] = d2 / det;
    j[1] = d1 / det;
    long double dl = Vec_Dot(j, up);
    float dot = dl;
    if (!(dl > zero)) return;
    n[0] = j[0] - (long double)up[0] * dot;
    n[1] = j[1] - (long double)up[1] * dot;
    n[2] = j[2] - (long double)up[2] * dot;
    float len = Math_Sqrtf((float)(((long double)n[1] * n[1] + (long double)n[2] * n[2]) + (long double)n[0] * n[0]));
    float e = (long double)b->p70 + one;
    long double m = ((long double)len / dot) * (one / (long double)e);
    float mu = m;
    if (m > b->p6c) mu = b->p6c;
    if ((int32_t)r3d_fbits(len) > 0) mu = (long double)mu / len;
    else mu = 0.0f;
    fv[0] = (long double)n[0] * mu + up[0];
    fv[1] = (long double)n[1] * mu + up[1];
    long double f2 = (long double)n[2] * mu + up[2];
    long double de = (long double)dot * e;
    long double F0 = fv[0] * de, F1 = fv[1] * de;
    fv[2] = f2;
    F[0] = F0; F[1] = F1;
    F[2] = de * fv[2];
    Body_AddForce(b, F, r);
}
