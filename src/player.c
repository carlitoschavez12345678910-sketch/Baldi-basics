#include <math.h>
#include "common.h"
#include "map.h"
#include "player.h"

#define WALK_SPEED    6.0f
#define RUN_SPEED     9.5f
#define TURN_SPEED    2.6f
#define PLAYER_RADIUS 0.7f
#define DEADZONE      0.18f

static float axis(unsigned char v)
{
    float a = ((int)v - 128) / 128.0f;
    return (fabsf(a) < DEADZONE) ? 0.0f : a;
}

void player_init(Player *p)
{
    p->x = (START_C + 0.5f) * TILE;
    p->z = (START_R + 0.5f) * TILE;
    p->yaw = 0.0f;
    p->notebooks = 0;
    p->stamina = 100.0f;
    p->tired = p->running = 0;
    p->frozen = p->noise = 0.0f;
    p->inv[0] = p->inv[1] = p->inv[2] = -1;
    p->sel = 0;
    p->keys = p->coins = 0;
    p->hidden = 0;
    p->hid_t = p->hid_cd = 0.0f;
}

void player_update(Player *p, const SceCtrlData *pad, float dt, int exit_open)
{
    float turn = axis(pad->Lx), fwd = -axis(pad->Ly), side = 0.0f;
    float fx, fz, rx, rz, vx, vz, len, nx, nz, speed;
    int moving, want_run;

    p->noise = 0.0f;
    p->running = 0;
    if (p->hidden) {                       /* escondido: quieto y en silencio */
        p->stamina += 14.0f * dt;
        if (p->stamina > 100.0f) p->stamina = 100.0f;
        return;
    }
    if (p->frozen > 0.0f) { p->frozen -= dt; return; }

    if (pad->Buttons & PSP_CTRL_LEFT)     turn = -1.0f;
    if (pad->Buttons & PSP_CTRL_RIGHT)    turn =  1.0f;
    if (pad->Buttons & PSP_CTRL_UP)       fwd  =  1.0f;
    if (pad->Buttons & PSP_CTRL_DOWN)     fwd  = -1.0f;
    if (pad->Buttons & PSP_CTRL_RTRIGGER) side =  1.0f;
    if (pad->Buttons & PSP_CTRL_LTRIGGER) side = -1.0f;

    p->yaw -= turn * TURN_SPEED * dt;
    moving = (fabsf(fwd) + fabsf(side)) > 0.05f;

    want_run = (pad->Buttons & PSP_CTRL_SQUARE) && moving && !p->tired;
    if (want_run && p->stamina > 0.0f) {
        p->running = 1;
        p->stamina -= 28.0f * dt;
        if (p->stamina <= 0.0f) { p->stamina = 0.0f; p->tired = 1; }
    } else {
        p->stamina += 14.0f * dt;
        if (p->stamina > 100.0f) p->stamina = 100.0f;
        if (p->tired && p->stamina >= 30.0f) p->tired = 0;
    }

    speed = p->running ? RUN_SPEED : WALK_SPEED;
    if (moving) p->noise = p->running ? 24.0f : 9.0f;

    fx = sinf(p->yaw);  fz = cosf(p->yaw);
    rx = -cosf(p->yaw); rz = sinf(p->yaw);
    vx = fx * fwd + rx * side;
    vz = fz * fwd + rz * side;
    len = sqrtf(vx * vx + vz * vz);
    if (len > 1.0f) { vx /= len; vz /= len; }

    nx = p->x + vx * speed * dt;
    if (!map_blocked(nx, p->z, PLAYER_RADIUS, exit_open)) p->x = nx;
    nz = p->z + vz * speed * dt;
    if (!map_blocked(p->x, nz, PLAYER_RADIUS, exit_open)) p->z = nz;
}
