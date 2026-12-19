#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <pspgum.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "common.h"
#include "gfx.h"

#define FRAME_SIZE (BUF_W * SCR_H * 4)

unsigned int gfx_clear = 0xFF1E1812;
float gfx_cam_yaw = 0.0f, gfx_cam_x = 0.0f, gfx_cam_z = 0.0f;
static unsigned int __attribute__((aligned(16))) list[262144];

void gfx_init(void)
{
    tex_init();
    sceGuInit();
    sceGuStart(GU_DIRECT, list);
    sceGuDrawBuffer(GU_PSM_8888, (void *)0, BUF_W);
    sceGuDispBuffer(SCR_W, SCR_H, (void *)FRAME_SIZE, BUF_W);
    sceGuDepthBuffer((void *)(FRAME_SIZE * 2), BUF_W);
    sceGuOffset(2048 - (SCR_W / 2), 2048 - (SCR_H / 2));
    sceGuViewport(2048, 2048, SCR_W, SCR_H);
    sceGuDepthRange(65535, 0);
    sceGuScissor(0, 0, SCR_W, SCR_H);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuDepthFunc(GU_GEQUAL);
    sceGuDepthMask(GU_FALSE); /* permitir escritura real en el Z-buffer */
    sceGuEnable(GU_DEPTH_TEST);
    sceGuDisable(GU_CULL_FACE);
    sceGuShadeModel(GU_SMOOTH);
    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
}

void gfx_begin(float ex, float ey, float ez, float yaw)
{
    ScePspFMatrix4 m;
    ScePspFVector3 eye, center, up;

    gfx_cam_yaw = yaw; gfx_cam_x = ex; gfx_cam_z = ez;
    sceGuStart(GU_DIRECT, list);
    sceGuClearColor(gfx_clear);
    sceGuClearDepth(0);
    sceGuDepthMask(GU_FALSE); /* paredes y objetos escriben profundidad */
    sceGuDepthFunc(GU_GEQUAL);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGuEnable(GU_DEPTH_TEST);
    sceGuDisable(GU_BLEND);
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    sceGuTexWrap(GU_REPEAT, GU_REPEAT);
    sceGuTexScale(1.0f, 1.0f);
    sceGuTexOffset(0.0f, 0.0f);
    sceGuEnable(GU_ALPHA_TEST);                 /* los sprites recortan su fondo transparente */
    sceGuAlphaFunc(GU_GREATER, 0x30, 0xFF);
    /* Sin niebla en el render de PSP: evita que las paredes cambien a tonos
       casi negros al acercarse/alejarse durante el movimiento. */
    sceGuDisable(GU_FOG);
    gfx_bind(TEX_WHITE);

    gumLoadIdentity(&m);
    gumPerspective(&m, 70.0f, (float)SCR_W / (float)SCR_H, 0.10f, 160.0f);
    sceGuSetMatrix(GU_PROJECTION, &m);
    eye.x = ex; eye.y = ey; eye.z = ez;
    center.x = ex + sinf(yaw); center.y = ey; center.z = ez + cosf(yaw);
    up.x = 0.0f; up.y = 1.0f; up.z = 0.0f;
    gumLoadIdentity(&m);
    gumLookAt(&m, &eye, &center, &up);
    sceGuSetMatrix(GU_VIEW, &m);
    gumLoadIdentity(&m);
    sceGuSetMatrix(GU_MODEL, &m);
}

void gfx_begin2d(void)
{
    ScePspFMatrix4 m;
    gumLoadIdentity(&m);
    gumOrtho(&m, 0.0f, (float)SCR_W, (float)SCR_H, 0.0f, -1.0f, 1.0f);   /* pixeles, origen arriba-izquierda */
    sceGuSetMatrix(GU_PROJECTION, &m);
    gumLoadIdentity(&m);
    sceGuSetMatrix(GU_VIEW, &m);
    sceGuSetMatrix(GU_MODEL, &m);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuDisable(GU_ALPHA_TEST);
    sceGuDisable(GU_FOG);
    sceGuEnable(GU_TEXTURE_2D);
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
}

void gfx_end2d(void) { sceGuDisable(GU_BLEND); }

void gfx_end(void)
{
    sceGuFinish();
    sceGuSync(0, 0);
}

void gfx_flip(void)
{
    sceDisplayWaitVblankStart();
    sceDisplayWaitVblankStart();
    sceGuSwapBuffers();
}

unsigned int gfx_shade(unsigned int c, float f)
{
    int r = (int)((c & 0xFF) * f);
    int g = (int)(((c >> 8) & 0xFF) * f);
    int b = (int)(((c >> 16) & 0xFF) * f);
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    return (c & 0xFF000000u) | ((unsigned)b << 16) | ((unsigned)g << 8) | (unsigned)r;
}

/* ---------- 2D ---------- */
static void put_quad(Vertex *v, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, unsigned int col)
{
    v[0].u = u0; v[0].v = v0; v[0].color = col; v[0].x = x0; v[0].y = y0; v[0].z = 0;
    v[1].u = u1; v[1].v = v0; v[1].color = col; v[1].x = x1; v[1].y = y0; v[1].z = 0;
    v[2].u = u1; v[2].v = v1; v[2].color = col; v[2].x = x1; v[2].y = y1; v[2].z = 0;
    v[3] = v[0];
    v[4] = v[2];
    v[5].u = u0; v[5].v = v1; v[5].color = col; v[5].x = x0; v[5].y = y1; v[5].z = 0;
}

void gfx_rect(int x, int y, int w, int h, unsigned int color)
{
    Vertex *v = (Vertex *)sceGuGetMemory(6 * sizeof(Vertex));
    gfx_bind(TEX_WHITE);
    put_quad(v, (float)x, (float)y, (float)(x + w), (float)(y + h), 0, 0, 1, 1, color);
    sceGuDrawArray(GU_TRIANGLES, GFX_VTYPE3D, 6, 0, v);
}

void gfx_icon(int x, int y, int w, int h, int tex)
{
    Vertex *v = (Vertex *)sceGuGetMemory(6 * sizeof(Vertex));
    gfx_bind(tex);
    put_quad(v, (float)x, (float)y, (float)(x + w), (float)(y + h), 0, 0, 1, 1, WHITE);
    sceGuDrawArray(GU_TRIANGLES, GFX_VTYPE3D, 6, 0, v);
}

int gfx_text_w(const char *s, int scale) { int n = (int)strlen(s); return n ? n * 6 * scale - scale : 0; }

/* fuente 5x7 propia (atlas 128x64, celdas de 8x8), con borde oscuro para que se lea en cualquier fondo */
void gfx_text_px(int x, int y, int scale, unsigned int color, const char *s)
{
    static Vertex tv[6 * 5 * 100];
    static const int OX[5] = { -1, 1, 0, 0, 0 }, OY[5] = { 0, 0, -1, 1, 0 };
    int n = 0, pass, i, len = (int)strlen(s), o = (scale >= 3) ? 2 : 1;
    Vertex *v;
    if (len > 100) len = 100;
    for (pass = 0; pass < 5; pass++) {
        unsigned int col = (pass < 4) ? RGBA(0, 0, 0, 235) : color;
        for (i = 0; i < len; i++) {
            int c = (unsigned char)s[i] - 32, cx, cy;
            float x0, y0, u0, v0;
            if (c < 0 || c > 95) c = '?' - 32;
            if (c == 0) continue;
            cx = c % 16; cy = c / 16;
            u0 = (cx * 8) / 128.0f; v0 = (cy * 8) / 64.0f;
            x0 = (float)(x + i * 6 * scale + OX[pass] * o);
            y0 = (float)(y + OY[pass] * o);
            put_quad(&tv[n], x0, y0, x0 + 5 * scale, y0 + 7 * scale, u0, v0, u0 + 5 / 128.0f, v0 + 7 / 64.0f, col);
            n += 6;
        }
    }
    if (n == 0) return;
    v = (Vertex *)sceGuGetMemory(n * sizeof(Vertex));
    memcpy(v, tv, n * sizeof(Vertex));
    gfx_bind(TEX_FONT);
    sceGuDrawArray(GU_TRIANGLES, GFX_VTYPE3D, n, 0, v);
}

void gfx_textf(int x, int y, int scale, unsigned int color, const char *fmt, ...)
{
    char buf[100];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    gfx_text_px(x, y, scale, color, buf);
}

void gfx_text_center(int y, int scale, unsigned int color, const char *s)
{
    gfx_text_px((SCR_W - gfx_text_w(s, scale)) / 2, y, scale, color, s);
}

/* ---------- 3D ---------- */
void gfx_quad(int tex, unsigned int col, float ax, float ay, float az, float bx, float by, float bz,
              float cx, float cy, float cz, float dx, float dy, float dz)
{
    Vertex *v = (Vertex *)sceGuGetMemory(6 * sizeof(Vertex));
    static const float U[4] = { 0, 1, 1, 0 }, W[4] = { 0, 0, 1, 1 };
    float px[4], py[4], pz[4];
    static const int T[6] = { 0, 1, 2, 0, 2, 3 };
    int i;
    px[0] = ax; py[0] = ay; pz[0] = az; px[1] = bx; py[1] = by; pz[1] = bz;
    px[2] = cx; py[2] = cy; pz[2] = cz; px[3] = dx; py[3] = dy; pz[3] = dz;
    for (i = 0; i < 6; i++) {
        v[i].u = U[T[i]]; v[i].v = W[T[i]]; v[i].color = col;
        v[i].x = px[T[i]]; v[i].y = py[T[i]]; v[i].z = pz[T[i]];
    }
    gfx_bind(tex);
    sceGuDrawArray(GU_TRIANGLES, GFX_VTYPE3D, 6, 0, v);
}

/* sprite que siempre mira a la camara; (x,z) centro, y0 = altura del borde de abajo */
static void bb_quad(Vertex *v, float x, float z, float y0, float h, float aspect, unsigned int col)
{
    float hw = h * aspect * 0.5f, rx = -cosf(gfx_cam_yaw) * hw, rz = sinf(gfx_cam_yaw) * hw;
    float xl = x - rx, zl = z - rz, xr = x + rx, zr = z + rz;
    v[0].u = 0; v[0].v = 0; v[0].color = col; v[0].x = xl; v[0].y = y0 + h; v[0].z = zl;
    v[1].u = 1; v[1].v = 0; v[1].color = col; v[1].x = xr; v[1].y = y0 + h; v[1].z = zr;
    v[2].u = 1; v[2].v = 1; v[2].color = col; v[2].x = xr; v[2].y = y0;     v[2].z = zr;
    v[3] = v[0]; v[4] = v[2];
    v[5].u = 0; v[5].v = 1; v[5].color = col; v[5].x = xl; v[5].y = y0;     v[5].z = zl;
}

void gfx_billboard(float x, float z, float y0, float h, float aspect, unsigned int col, int tex)
{
    Vertex *v = (Vertex *)sceGuGetMemory(6 * sizeof(Vertex));
    bb_quad(v, x, z, y0, h, aspect, col);
    gfx_bind(tex);
    sceGuDrawArray(GU_TRIANGLES, GFX_VTYPE3D, 6, 0, v);
}

#define BB_MAX 300
static Vertex bbv[6 * BB_MAX];
static int bbn = 0;
void gfx_bb_begin(void) { bbn = 0; }
void gfx_bb_add(float x, float z, float y0, float h, float aspect, unsigned int col)
{
    if (bbn < BB_MAX) { bb_quad(&bbv[bbn * 6], x, z, y0, h, aspect, col); bbn++; }
}
void gfx_bb_end(int tex)
{
    Vertex *v;
    if (!bbn) return;
    v = (Vertex *)sceGuGetMemory(bbn * 6 * sizeof(Vertex));
    memcpy(v, bbv, bbn * 6 * sizeof(Vertex));
    gfx_bind(tex);
    sceGuDrawArray(GU_TRIANGLES, GFX_VTYPE3D, bbn * 6, 0, v);
    bbn = 0;
}
