/*
 * PROFE LITE v5 - juego 3D original para PSP (2000/3000/1000)
 * Stick: mover/girar | L/R: de lado | CUADRADO: correr | X: accion | TRIANGULO: usar item
 * SELECT: cambiar casilla | O: responder | START: pausa
 */
#include <pspkernel.h>
#include <pspctrl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "common.h"
#include "gfx.h"
#include "audio.h"
#include "map.h"
#include "player.h"
#include "enemy.h"
#include "npc.h"
#include "quiz.h"
#include "menu.h"

PSP_MODULE_INFO("ProfeLite", PSP_MODULE_USER, 1, 0);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER | PSP_THREAD_ATTR_VFPU);

#define TXT_WHITE  C_WHITE
#define TXT_YELLOW C_YELLOW
#define TXT_RED    C_RED
#define TXT_GREEN  C_GREEN
#define TXT_GRAY   C_GRAY
#define TXT_CYAN   C_CYAN

/* los estados de fondo (menus) van primero */
typedef enum { S_MENU, S_MODES, S_OPTS, S_HELP, S_STORY, S_INTRO, S_IQ, S_BROKEN,
               S_PLAY, S_QUIZ, S_PAUSE, S_WIN, S_LOSE, S_SCR, S_ROPE } State;

static Player P;
static Enemy  T, MASC;
static Npc    NPS[2][3];
static int    NNP[2];
static Quiz   Q;
static State  st = S_MENU;
static SceCtrlData pad;
static unsigned int pressed = 0, lastb = 0;

static float g_time = 0.0f, tick_t = 0.0f, scr_t = 0.0f, msg_t = 0.0f, fade_t = 0.0f, det = 0.0f, fail_t = 0.0f;
static char  msg[72] = "";
static unsigned int msg_c = TXT_WHITE;
static int mode = 0, diff = 1, opt_snd = 1, opt_scare = 1, opt_ruler = 1;
static int sel = 0, story_pg = 0, door_sel = 0, id_done = 0, seen = 0, best = 0, red = 0;
static int clk_on = 0; static float clk_x, clk_z, clk_t, clk_r, clk_b;
static struct { float a, lp, v, jmp; int sc; char m[40]; } rp;

#define beep(f, ms) audio_soft((f), (ms), 0.5f)

/* ---------- notas en cola (jingles suaves) ---------- */
static int jf[16]; static float jt[16];
static void jingle(int n, const int *f, float gap)
{
    int i, k = 0;
    for (i = 0; i < 16 && k < n; i++)
        if (jf[i] == 0) { jf[i] = f[k]; jt[i] = k * gap; k++; }
}
static void jingle_update(float dt)
{
    int i;
    for (i = 0; i < 16; i++) {
        if (jf[i] == 0) continue;
        jt[i] -= dt;
        if (jt[i] <= 0.0f) { beep(jf[i], 70); jf[i] = 0; }
    }
}
static void jingle3(int a, int b, int c) { int f[3]; f[0] = a; f[1] = b; f[2] = c; jingle(3, f, 0.1f); }

/* ---------- guardado: historia vista y record ---------- */
static void load_save(void)
{
    FILE *f = fopen("ProfeLite.sav", "rb");
    if (f) { int v[2] = { 0, 0 }; if (fread(v, sizeof(int), 2, f) == 2) { seen = v[0]; best = v[1]; } fclose(f); }
}
static void write_save(void)
{
    FILE *f = fopen("ProfeLite.sav", "wb");
    if (f) { int v[2]; v[0] = seen; v[1] = best; fwrite(v, sizeof(int), 2, f); fclose(f); }
}

/* ---------- HOME ---------- */
static int exit_callback(int a1, int a2, void *arg) { (void)a1; (void)a2; (void)arg; sceKernelExitGame(); return 0; }
static int callback_thread(SceSize args, void *argp)
{
    int cb = sceKernelCreateCallback("Exit Callback", exit_callback, NULL);
    (void)args; (void)argp;
    sceKernelRegisterExitCallback(cb);
    sceKernelSleepThreadCB();
    return 0;
}
static void setup_callbacks(void)
{
    int th = sceKernelCreateThread("cb_thread", callback_thread, 0x11, 0xFA0, 0, NULL);
    if (th >= 0) sceKernelStartThread(th, 0, NULL);
}

/* ---------- utilidades ---------- */
static void set_msg(const char *s, unsigned int c) { snprintf(msg, sizeof(msg), "%s", s); msg_c = c; msg_t = 2.8f; }
static int is_bg(void) { return st <= S_BROKEN; }
static int rnd(int lo, int hi) { return lo + rand() % (hi - lo + 1); }

static void reset_game(void)
{
    map_reset();
    map_set_floor(0);
    player_init(&P);
    enemy_init(&T, &P);
    enemy_set_difficulty(diff);
    NNP[0] = 3;
    npc_init(&NPS[0][0], NPC_DIRECTOR, 16, 7);
    npc_init(&NPS[0][1], NPC_JANITOR, 16, 18);
    npc_init(&NPS[0][2], NPC_GIRL, 8, 18);
    NNP[1] = 2;
    npc_init(&NPS[1][0], NPC_JANITOR, 16, 18);
    npc_init(&NPS[1][1], NPC_GIRL, 24, 7);
    red = 0; det = 0.0f; clk_on = 0; id_done = 0; msg_t = 0.0f; fade_t = 0.0f; tick_t = 0.0f;
    gfx_clear = 0xFF1E1812;
}

static void goto_menu(void)
{
    audio_music(0, 0);
    reset_game();
    sel = 0;
    st = S_MENU;
}

static void start_game(void)
{
    reset_game();
    audio_enable(opt_snd, opt_ruler);
    audio_music(1, 0);
    if (mode) {
        st = S_PLAY; T.grace = 3.0f;
        set_msg("MODO INFINITO: reune cuadernos sin parar", TXT_YELLOW);
    } else if (!seen) {
        story_pg = 0; st = S_STORY;
    } else {
        door_sel = 0; st = S_INTRO;
    }
}

/* ---------- acciones del juego ---------- */
static void go_floor(int n)
{
    static const int steps[5] = { 200, 240, 280, 320, 360 };
    map_set_floor(n);
    P.x = STAIRS_X; P.z = 8.5f * TILE;
    enemy_arrive(&T, &P);
    fade_t = 0.7f;
    jingle(5, steps, 0.1f);
    set_msg(n ? "Subes al piso 2" : "Bajas al piso 1", TXT_YELLOW);
}

static void to_office(void)
{
    float x, z;
    map_zone_center(5, &x, &z);
    P.x = x; P.z = z;
    map_door_set_open(5, 0);
    det = 9.0f;
    set_msg("DIRECTOR: A MI OFICINA! Te quedas 9 s", TXT_RED);
    enemy_hear(&T, P.x, P.z, 56.0f);
    beep(200, 300);
}

static void steal_item(void)
{
    static const char *NAME[4] = { "Galleta", "Reloj", "Borrador", "Refresco" };
    int slots[3], n = 0, i;
    char b[72];
    P.frozen = 2.0f;
    for (i = 0; i < 3; i++) if (P.inv[i] >= 0) slots[n++] = i;
    if (n) {
        int s = slots[rnd(0, n - 1)];
        snprintf(b, sizeof(b), "El conserje te quito: %s!", NAME[P.inv[s]]);
        set_msg(b, TXT_RED);
        P.inv[s] = -1;
    } else set_msg("El conserje te empuja y te detiene!", TXT_YELLOW);
    beep(250, 200);
}

static void rope_start(void)
{
    st = S_ROPE;
    rp.a = 0; rp.lp = 0; rp.sc = 0; rp.v = 3.0f; rp.jmp = 0;
    snprintf(rp.m, sizeof(rp.m), "Salta cuando la cuerda baje!");
    beep(600, 80);
}

static void rope_update(void)
{
    float ph;
    if ((pressed & PSP_CTRL_CROSS) && rp.jmp <= 0.0f) { rp.jmp = 0.5f; beep(800, 40); }
    rp.a += rp.v * DT;
    if (rp.jmp > 0.0f) rp.jmp -= DT;
    ph = fmodf(rp.a, 2.0f * PI_F);
    if (rp.lp < PI_F && ph >= PI_F) {
        if (rp.jmp > 0.1f) {
            rp.sc++; rp.v = 3.0f + rp.sc * 0.55f;
            snprintf(rp.m, sizeof(rp.m), "Bien! %d/4", rp.sc);
            beep(900, 60);
            if (rp.sc >= 4) { st = S_PLAY; set_msg("Luci te deja ir!", TXT_GREEN); jingle3(784, 988, 1319); }
        } else {
            snprintf(rp.m, sizeof(rp.m), "La cuerda te golpeo!");
            enemy_hear(&T, P.x, P.z, 80.0f);
            beep(140, 220);
        }
    }
    rp.lp = ph;
}

static void use_item(void)
{
    int s = P.sel, it = P.inv[s];
    float d = enemy_distance(&T, &P);
    if (it < 0) { set_msg("Casilla vacia", TXT_GRAY); return; }
    if (it == ITEM_COOKIE) {
        P.stamina = 100.0f; P.tired = 0;
        set_msg("Galleta! Energia al maximo", TXT_GREEN); beep(1100, 80);
    } else if (it == ITEM_CLOCK) {
        if (clk_on) { set_msg("Ya hay un reloj puesto", TXT_GRAY); return; }
        clk_on = 1; clk_x = P.x; clk_z = P.z; clk_t = 5.0f; clk_r = 0.0f; clk_b = 0.0f;
        set_msg("Reloj puesto: sonara en 5 s. Aleja al profe!", TXT_YELLOW); beep(700, 80);
    } else if (it == ITEM_SODA) {
        if (d < 16.0f && map_los(T.x, T.z, P.x, P.z)) {
            float dx = T.x - P.x, dz = T.z - P.z, l = sqrtf(dx * dx + dz * dz);
            int i;
            if (l < 0.01f) l = 0.01f;
            for (i = 0; i < 16; i++) {
                float nx = T.x + dx / l, nz = T.z + dz / l;
                if (map_blocked(nx, nz, 0.0f, 0)) break;
                T.x = nx; T.z = nz;
            }
            enemy_stun(&T, 4.0f);
            audio_soft(2500, 400, 0.7f);
            set_msg("Refresco! El profe sale despedido", TXT_GREEN);
        } else { set_msg("Muy lejos o no lo ves", TXT_GRAY); return; }
    } else {
        if (d < 14.0f && map_los(T.x, T.z, P.x, P.z)) {
            enemy_stun(&T, 5.0f);
            set_msg("Borrador! Profe paralizado 5 s", TXT_GREEN); beep(1400, 150);
        } else { set_msg("Muy lejos o no lo ves", TXT_GRAY); return; }
    }
    P.inv[s] = -1;
}

static void do_action(void)
{
    Notebook *nb;
    Machine *m;
    int near_st, di, near_m, near_d, i, f;

    if (P.hidden) { P.hidden = 0; P.hid_cd = 3.0f; set_msg("Sales del casillero", TXT_GRAY); beep(300, 60); return; }

    nb = map_nb_near(P.x, P.z, 4.0f);
    if (nb) {
        nb->taken = 1;
        P.notebooks++;
        enemy_set_level(&T, P.notebooks);
        enemy_hear(&T, P.x, P.z, 14.0f);
        if (mode) map_nb_relocate(nb, P.x, P.z);
        quiz_start(&Q, P.notebooks);
        jingle3(784, 988, 1319);
        st = S_QUIZ;
        return;
    }

    near_st = map_stairs_near(P.x, P.z);
    m = map_machine_near(P.x, P.z, 6.8f);
    near_m = (m != NULL);
    di = map_door_near(P.x, P.z, 6.8f);
    near_d = (di >= 0);

    /* esconderse (si no hay escaleras, maquina o puerta mas importantes cerca) */
    if (P.hid_cd <= 0.0f && map_hide_near(P.x, P.z) && !near_st && !near_m && !near_d) {
        P.hidden = 1; P.hid_t = 0.0f;
        set_msg("Escondido: el profe no te ve", TXT_GREEN); beep(200, 80);
        return;
    }
    if (near_st) { go_floor(1 - map_floor()); return; }

    m = map_machine_near(P.x, P.z, 5.2f);
    if (m) {
        f = -1;
        for (i = 0; i < 3; i++) if (P.inv[i] < 0) { f = i; break; }
        if (m->cd > 0.0f) { set_msg("La maquina se recarga", TXT_GRAY); return; }
        if (f < 0) { set_msg("Inventario lleno (3 casillas)", TXT_YELLOW); return; }
        if (P.coins < 1) { set_msg("La maquina cuesta 1 moneda", TXT_YELLOW); return; }
        P.coins--; P.inv[f] = ITEM_SODA; m->cd = 25.0f;
        set_msg("Sacaste un refresco!", TXT_GREEN);
        jingle3(300, 200, 500);
        return;
    }

    di = map_door_near(P.x, P.z, 6.8f);
    if (di >= 0) {
        if (!map_door_is_open(di) && map_door_is_locked(di)) {
            if (P.keys > 0) {
                P.keys--; map_door_unlock(di); map_door_set_open(di, 1);
                enemy_hear(&T, P.x, P.z, 14.0f);
                jingle3(600, 900, 250);
                set_msg("Usaste una llave", TXT_GREEN);
            } else set_msg("Puerta con candado: busca una llave", TXT_YELLOW);
            return;
        }
        if (map_floor() == 0 && di == 5 && det > 0.0f) { set_msg("Cerrada por el Director", TXT_RED); return; }
        if (map_door_is_open(di) && map_door_in_frame(di, P.x, P.z)) { set_msg("Estas en el marco: sal para cerrar", TXT_GRAY); return; }
        map_door_set_open(di, !map_door_is_open(di));
        enemy_hear(&T, P.x, P.z, 14.0f);
        jingle3(180, 240, 200);
    }
}

static void quiz_input(void)
{
    if (pressed & PSP_CTRL_UP)    quiz_digit(&Q, 1);
    if (pressed & PSP_CTRL_DOWN)  quiz_digit(&Q, -1);
    if (pressed & PSP_CTRL_LEFT)  Q.pos = 0;
    if (pressed & PSP_CTRL_RIGHT) Q.pos = 1;
}

static void end_lose(void)
{
    audio_music(0, 0);
    if (mode && P.notebooks > best) { best = P.notebooks; write_save(); }
    st = S_LOSE;
}

static void scream_start(void)
{
    if (!opt_scare) { end_lose(); return; }
    audio_music(0, 0);
    audio_scream();
    st = S_SCR; scr_t = 1.9f;
}

/* ---------- actualizacion del juego ---------- */
static void update_play(void)
{
    int exit_open = (mode == 0 && P.notebooks >= TOTAL_NB);
    int i, ev, fl = map_floor();
    float d;
    Pickup *pk;

    if (pressed & PSP_CTRL_START) { audio_music(0, 0); st = S_PAUSE; return; }

    player_update(&P, &pad, DT, exit_open);
    if (P.noise > 0.0f) enemy_hear(&T, P.x, P.z, P.noise);       /* te oye caminar o correr */
    enemy_update(&T, &P, DT);
    map_update(DT);

    for (i = 0; i < NNP[fl]; i++) {
        ev = npc_update(&NPS[fl][i], &P, DT);
        if (ev == 1) to_office();
        else if (ev == 2) steal_item();
        else if (ev == 3) { rope_start(); return; }
    }

    if (clk_on) {                                              /* reloj despertador: distrae al profe */
        if (clk_t > 0.0f) { clk_t -= DT; if (clk_t <= 0.0f) clk_r = 6.0f; }
        else {
            clk_r -= DT;
            enemy_hear(&T, clk_x, clk_z, 999.0f);
            clk_b -= DT; if (clk_b <= 0.0f) { beep(600, 80); clk_b = 0.5f; }
            if (clk_r <= 0.0f) clk_on = 0;
        }
    }
    if (fade_t > 0.0f) fade_t -= DT;
    if (det > 0.0f && fl == 0) { det -= DT; if (det <= 0.0f) { map_door_set_open(5, 1); set_msg("El Director te dejo salir", TXT_YELLOW); } }
    if (P.hidden) { P.hid_t += DT; if (P.hid_t >= 10.0f) { P.hidden = 0; P.hid_cd = 5.0f; set_msg("Se acabo el aire: sales", TXT_YELLOW); } }
    if (P.hid_cd > 0.0f && !P.hidden) P.hid_cd -= DT;

    /* golpe de regla: mas rapido cuanto mas cerca esta el profe */
    d = enemy_distance(&T, &P);
    if (T.grace <= 0.0f && d < 160.0f) {
        tick_t -= DT;
        if (tick_t <= 0.0f) {
            float iv = d * 0.035f;
            if (d < 48.0f && !P.hidden) audio_slap(1.0f - d / 48.0f);
            if (iv < 0.5f) iv = 0.5f;
            if (iv > 1.6f) iv = 1.6f;
            tick_t = iv;
        }
    }

    pk = map_pk_near(P.x, P.z, 2.4f);
    if (pk) {
        static const char *NAME[4] = { "Galleta", "Reloj", "Borrador", "Refresco" };
        char b[72];
        if (pk->type == ITEM_COIN) { pk->taken = 1; P.coins++; snprintf(b, sizeof(b), "Moneda! (%d)", P.coins); set_msg(b, TXT_YELLOW); jingle3(988, 1319, 1319); }
        else if (pk->type == ITEM_KEY) { pk->taken = 1; P.keys++; snprintf(b, sizeof(b), "Llave! (%d)", P.keys); set_msg(b, TXT_GREEN); jingle3(700, 1000, 1000); }
        else {
            int f = -1;
            for (i = 0; i < 3; i++) if (P.inv[i] < 0) { f = i; break; }
            if (f < 0) { if (msg_t <= 0.0f) set_msg("Inventario lleno (3 casillas)", TXT_YELLOW); }
            else { pk->taken = 1; P.inv[f] = pk->type; snprintf(b, sizeof(b), "Recogiste: %s", NAME[pk->type]); set_msg(b, TXT_GREEN); beep(1300, 60); }
        }
    }

    if (pressed & PSP_CTRL_SELECT)   P.sel = (P.sel + 1) % 3;
    if (pressed & PSP_CTRL_TRIANGLE) use_item();
    if (pressed & PSP_CTRL_CROSS)    { do_action(); if (st != S_PLAY) return; }

    if (enemy_caught(&T, &P)) { scream_start(); return; }
    if (exit_open && map_is_exit(P.x, P.z)) { audio_music(0, 0); beep(1500, 300); st = S_WIN; }
}

static void update_quiz(void)
{
    quiz_input();
    if (pressed & PSP_CTRL_CIRCLE) {
        if (quiz_answer(&Q)) { set_msg("Correcto!", TXT_GREEN); beep(900, 80); }
        else { enemy_alert(&T, &P, 1); set_msg("Mal! El profe se enoja y sabe donde estas!", TXT_RED); beep(150, 300); }
        if (Q.idx >= QUIZ_QUESTIONS) {
            if (P.notebooks >= TOTAL_NB && mode == 0) {
                red = 1;
                gfx_clear = 0xFF10104A;
                audio_music(1, 1);
                enemy_alert(&T, &P, 0);
                set_msg("Ultimo cuaderno! Corre a la puerta VERDE!", TXT_YELLOW);
            }
            st = S_PLAY;
        }
    }
}

static void menu_nav(int n)
{
    if (pressed & PSP_CTRL_UP)   { sel = (sel + n - 1) % n; beep(700, 40); }
    if (pressed & PSP_CTRL_DOWN) { sel = (sel + 1) % n; beep(700, 40); }
}

static void update(void)
{
    int ok = (pressed & (PSP_CTRL_CROSS | PSP_CTRL_CIRCLE | PSP_CTRL_START)) != 0;
    g_time += DT;
    if (msg_t > 0.0f) msg_t -= DT;
    jingle_update(DT);

    switch (st) {
    case S_MENU:
        menu_nav(4);
        if (ok) {
            beep(1100, 70);
            if (sel == 0) { st = S_MODES; sel = 0; }
            else if (sel == 1) { st = S_OPTS; sel = 0; }
            else if (sel == 2) st = S_HELP;
            else sceKernelExitGame();
        }
        break;
    case S_MODES:
        menu_nav(3);
        if (ok) {
            beep(1100, 70);
            if (sel == 0) { mode = 0; start_game(); }
            else if (sel == 1) { mode = 1; start_game(); }
            else { st = S_MENU; sel = 0; }
        }
        break;
    case S_OPTS:
        menu_nav(5);
        if ((pressed & (PSP_CTRL_LEFT | PSP_CTRL_RIGHT | PSP_CTRL_CROSS | PSP_CTRL_CIRCLE)) != 0) {
            if (sel == 0) diff = (diff + ((pressed & PSP_CTRL_LEFT) ? 2 : 1)) % 3;
            else if (sel == 1) opt_snd = !opt_snd;
            else if (sel == 2) opt_scare = !opt_scare;
            else if (sel == 3) { opt_ruler = !opt_ruler; audio_enable(opt_snd, opt_ruler); if (opt_ruler) audio_slap(0.8f); }
            else if (pressed & (PSP_CTRL_CROSS | PSP_CTRL_CIRCLE)) { st = S_MENU; sel = 1; }
            audio_enable(opt_snd, opt_ruler);
            enemy_set_difficulty(diff);
            if (sel < 4) beep(900, 40);
        }
        if (pressed & PSP_CTRL_START) { st = S_MENU; sel = 1; }
        break;
    case S_HELP:
        if (ok) { st = S_MENU; sel = 2; }
        break;
    case S_STORY:
        if (pressed & (PSP_CTRL_CROSS | PSP_CTRL_CIRCLE)) {
            beep(800, 50);
            if (++story_pg >= 3) { seen = 1; write_save(); door_sel = 0; st = S_INTRO; }
        }
        break;
    case S_INTRO:
        if (pressed & (PSP_CTRL_LEFT | PSP_CTRL_RIGHT)) { door_sel = !door_sel; beep(700, 40); }
        if (pressed & (PSP_CTRL_CROSS | PSP_CTRL_CIRCLE)) {
            if (door_sel == 0 && (id_done & 1)) break;
            quiz_start(&Q, 1);
            if (door_sel == 0) { Q.a = rnd(2, 5); Q.b = rnd(2, 5); Q.op = '+'; Q.result = Q.a + Q.b; st = S_IQ; }
            else { Q.a = 7; Q.b = 0; Q.result = -1; fail_t = 0.0f; st = S_BROKEN; beep(90, 200); }
            Q.digit[0] = Q.digit[1] = 0; Q.pos = 1;
        }
        break;
    case S_IQ:
        quiz_input();
        if (pressed & PSP_CTRL_CIRCLE) {
            if (Q.digit[0] * 10 + Q.digit[1] == Q.result) {
                P.coins++; id_done |= 1; jingle3(880, 1175, 1568); set_msg("Correcto! Toma una moneda", TXT_YELLOW);
            } else { beep(150, 300); set_msg("Mmm... intentalo otra vez", TXT_GRAY); }
            st = S_INTRO;
        }
        if (pressed & PSP_CTRL_TRIANGLE) st = S_INTRO;
        break;
    case S_BROKEN:
        if (fail_t > 0.0f) {                       /* el profe grita y empieza la persecucion */
            fail_t -= DT;
            if (fail_t <= 0.0f) {
                st = S_PLAY; T.grace = 0.0f; enemy_alert(&T, &P, 1);
                set_msg("CORRE! El profe te persigue. Reune 7 cuadernos", TXT_RED);
            }
            break;
        }
        if (pressed & (PSP_CTRL_UP | PSP_CTRL_DOWN)) { Q.digit[Q.pos] = rnd(0, 9); beep(rnd(80, 600), 60); }
        if (pressed & PSP_CTRL_LEFT)  Q.pos = 0;
        if (pressed & PSP_CTRL_RIGHT) Q.pos = 1;
        if (pressed & PSP_CTRL_CIRCLE) {
            int i;
            for (i = 0; i < 4; i++) beep(rnd(60, 900), 60);
            fail_t = 2.2f;
        }
        break;
    case S_PLAY:  update_play(); break;
    case S_QUIZ:  update_quiz(); break;
    case S_PAUSE:
        if (pressed & PSP_CTRL_START) { audio_music(1, red); st = S_PLAY; }
        else if (pressed & PSP_CTRL_SELECT) goto_menu();
        break;
    case S_WIN:
    case S_LOSE:
        if (pressed & PSP_CTRL_START) { start_game(); }
        else if (pressed & PSP_CTRL_SELECT) goto_menu();
        break;
    case S_SCR:
        scr_t -= DT;
        if (scr_t <= 0.0f) end_lose();
        break;
    case S_ROPE:
        rope_update();
        break;
    }
}

/* ---------- dibujo ---------- */
static void bg_scene(void)
{
    map_set_floor(0);
    gfx_begin(14.0f, EYE_H, 29.6f, PI_F / 2.0f + 0.1f * sinf(g_time * 0.6f));
    map_draw(0, g_time);
    enemy_draw(&MASC, g_time);
}

static void world_scene(void)
{
    int exit_open = (mode == 0 && P.notebooks >= TOTAL_NB), i, fl = map_floor();
    gfx_begin(P.x, EYE_H, P.z, P.yaw);
    map_draw(exit_open, g_time);
    enemy_draw(&T, g_time);
    for (i = 0; i < NNP[fl]; i++) npc_draw(&NPS[fl][i], g_time);
    if (clk_on) {
        float k = (clk_t <= 0.0f && ((int)(g_time * 8.0f) & 1)) ? 1.0f : 0.6f;
        gfx_billboard(clk_x, clk_z, 0.0f, 0.6f, 1.0f, gfx_shade(WHITE, k), TEX_CLOCK);
    }
}

static void TC(int y, int sc, unsigned int c, const char *t)   /* texto centrado que se achica si no cabe */
{
    while (sc > 1 && gfx_text_w(t, sc) > SCR_W - 16) sc--;
    gfx_text_center(y, sc, c, t);
}
static void PT(int x, int y, int sc, unsigned int c, const char *t) { gfx_text_px(x, y, sc, c, t); }

static void draw_slots(void)
{
    static const int IT[4] = { TEX_COOKIE, TEX_CLOCK, TEX_ERASER, TEX_SODA };
    int sl;
    for (sl = 0; sl < 3; sl++) {
        int x = 170 + sl * 46, y = 218;
        gfx_rect(x - 2, y - 2, 40, 40, sl == P.sel ? RGBA(255, 210, 60, 255) : RGBA(255, 255, 255, 90));
        gfx_rect(x, y, 36, 36, RGBA(0, 0, 0, 200));
        if (P.inv[sl] >= 0 && P.inv[sl] < 4) gfx_icon(x + 2, y + 2, 32, 32, IT[P.inv[sl]]);
    }
}

static void draw_rope(void)
{
    int gy = SCR_H - 60, i, jh;
    float a = fmodf(rp.a, 2.0f * PI_F), cy = gy - 50 - cosf(a) * 110.0f;
    gfx_rect(0, 0, SCR_W, SCR_H, RGBA(20, 10, 40, 235));
    gfx_rect(0, gy, SCR_W, 60, RGBA(58, 42, 90, 255));
    /* Luci */
    gfx_rect(60, gy - 110, 44, 110, RGBA(255, 210, 60, 255));
    gfx_rect(66, gy - 150, 32, 40, RGBA(242, 211, 176, 255));
    gfx_rect(62, gy - 160, 40, 14, RGBA(122, 47, 176, 255));
    gfx_rect(54, gy - 160, 14, 14, RGBA(122, 47, 176, 255));
    gfx_rect(96, gy - 160, 14, 14, RGBA(122, 47, 176, 255));
    gfx_rect(72, gy - 135, 4, 4, RGBA(20, 20, 20, 255));
    gfx_rect(84, gy - 135, 4, 4, RGBA(20, 20, 20, 255));
    /* jugador */
    jh = rp.jmp > 0.0f ? (int)(sinf(rp.jmp / 0.5f * PI_F) * 50.0f) : 0;
    gfx_rect(SCR_W - 120, gy - 60 - jh, 22, 38, RGBA(70, 170, 220, 255));
    gfx_rect(SCR_W - 119, gy - 82 - jh, 20, 20, RGBA(240, 200, 160, 255));
    gfx_rect(SCR_W - 118, gy - 22 - jh, 8, 16, RGBA(34, 34, 34, 255));
    gfx_rect(SCR_W - 106, gy - 22 - jh, 8, 16, RGBA(34, 34, 34, 255));
    /* cuerda: curva entre las manos */
    for (i = 0; i <= 28; i++) {
        float u = i / 28.0f, x0 = 110.0f, x1 = (float)(SCR_W - 110), y0 = (float)(gy - 70), y1 = y0;
        float x = (1 - u) * (1 - u) * x0 + 2 * (1 - u) * u * (SCR_W / 2) + u * u * x1;
        float y = (1 - u) * (1 - u) * y0 + 2 * (1 - u) * u * cy + u * u * y1;
        gfx_rect((int)x, (int)y, 4, 4, RGBA(232, 176, 74, 255));
    }
}

static void draw_scream(void)
{
    float t = 1.9f - scr_t;
    int sx = (rand() % 21) - 10, sy = (rand() % 15) - 7, s = (int)(150 + t * 80), i;
    int cx = SCR_W / 2 + sx, cy = SCR_H / 2 + sy;
    gfx_rect(cx - s / 2, cy - s / 2, s, s, RGBA(235, 110, 90, 255));
    gfx_rect(cx - s / 2 - 6, cy - s / 2 - 22, s + 12, 28, RGBA(50, 30, 20, 255));
    gfx_rect(cx - s / 3, cy - s / 5, s / 5, s / 6, RGBA(255, 255, 255, 255));
    gfx_rect(cx + s / 8, cy - s / 5, s / 5, s / 6, RGBA(255, 255, 255, 255));
    gfx_rect(cx - s / 4, cy - s / 7, s / 12, s / 10, RGBA(255, 0, 0, 255));
    gfx_rect(cx + s / 5, cy - s / 7, s / 12, s / 10, RGBA(255, 0, 0, 255));
    gfx_rect(cx - s / 4, cy + s / 8, s / 2, s / 5, RGBA(110, 15, 15, 255));
    gfx_rect(cx - s / 6, cy + s / 8, s / 3, s / 24, RGBA(255, 255, 255, 255));
    if (((int)(t * 5.0f)) & 1) gfx_rect(0, 0, SCR_W, SCR_H, RGBA(255, 40, 40, 110));
    for (i = 0; i < 40; i++) gfx_rect(rand() % SCR_W, rand() % SCR_H, 2 + rand() % 60, 1, RGBA(255, 255, 255, 140));
}

static void render(void)
{
    char line[100], b2[100];
    int i, fl = map_floor();

    if (is_bg()) bg_scene(); else world_scene();

    gfx_begin2d();
    /* ---- capas 2D ---- */
    if (st == S_PLAY) {
        float d = enemy_distance(&T, &P);
        if (d < 56.0f) {
            unsigned int c = RGBA(200, 0, 0, (int)((56.0f - d) / 56.0f * 150.0f));
            gfx_rect(0, 0, SCR_W, 10, c); gfx_rect(0, SCR_H - 10, SCR_W, 10, c);
            gfx_rect(0, 0, 10, SCR_H, c); gfx_rect(SCR_W - 10, 0, 10, SCR_H, c);
        }
    }
    if (red && st != S_MENU) gfx_rect(0, 0, SCR_W, SCR_H, RGBA(255, 0, 0, 30 + (int)(25.0f * (1.0f + sinf(g_time * 6.0f)))));
    if (st == S_PLAY || st == S_QUIZ || st == S_PAUSE) {
        gfx_rect(8, 244, 104, 10, RGBA(0, 0, 0, 170));
        gfx_rect(10, 246, (int)P.stamina, 6, P.tired ? RGBA(230, 60, 60, 240) : RGBA(70, 220, 90, 240));
        draw_slots();
    }
    if (P.hidden && st == S_PLAY) {
        int y;
        for (y = 0; y < SCR_H; y += 50) gfx_rect(0, y + 5, SCR_W, 45, RGBA(0, 0, 0, 238));
    }
    if (fade_t > 0.0f && st == S_PLAY) { float a = fade_t * 2.2f; if (a > 1.0f) a = 1.0f; gfx_rect(0, 0, SCR_W, SCR_H, RGBA(0, 0, 0, (int)(a * 255.0f))); }

    switch (st) {
    case S_MENU:  menu_draw_title(g_time); menu_draw_panel(4, sel); break;
    case S_MODES: menu_draw_title(g_time); menu_draw_panel(3, sel); break;
    case S_OPTS:  menu_draw_title(g_time); menu_draw_panel(5, sel); break;
    case S_HELP:  gfx_rect(0, 0, SCR_W, SCR_H, RGBA(0, 0, 0, 215)); break;
    case S_STORY: case S_INTRO: case S_IQ: case S_BROKEN:
        gfx_rect(0, 0, SCR_W, SCR_H, RGBA(0, 0, 0, 120));
        gfx_rect(30, 40, 420, 190, (st == S_BROKEN && fail_t > 0.0f) ? RGBA(60, 8, 8, 240) : RGBA(20, 16, 48, 235));
        gfx_rect(30, 40, 420, 3, RGBA(255, 255, 255, 255)); gfx_rect(30, 227, 420, 3, RGBA(255, 255, 255, 255));
        break;
    case S_QUIZ:
        gfx_rect(30, 40, 420, 190, RGBA(20, 16, 48, 235));
        gfx_rect(30, 40, 420, 3, RGBA(255, 255, 255, 255)); gfx_rect(30, 227, 420, 3, RGBA(255, 255, 255, 255));
        break;
    case S_PAUSE: gfx_rect(0, 0, SCR_W, SCR_H, RGBA(0, 0, 0, 150)); break;
    case S_WIN:   gfx_rect(0, 0, SCR_W, SCR_H, RGBA(10, 80, 20, 190)); break;
    case S_LOSE:  gfx_rect(0, 0, SCR_W, SCR_H, RGBA(110, 10, 10, 190)); break;
    case S_SCR:   draw_scream(); break;
    case S_ROPE:  draw_rope(); break;
    default: break;
    }

    /* ---- texto (fuente propia en la GPU: se ve igual en la consola y en PPSSPP) ---- */
    switch (st) {
    case S_MENU: {
        static const char *N[4] = { "INICIAR", "OPCIONES", "COMO JUGAR", "SALIR" };
        gfx_text_center(64, 1, C_WHITE, "- escapa de la escuela -");
        PT(24, 108, 1, C_GREEN, "== MENU PRINCIPAL ==");
        for (i = 0; i < 4; i++) { snprintf(line, sizeof(line), "%s%s", i == sel ? "> " : "  ", N[i]); PT(28, 118 + 16 * i, 2, i == sel ? C_CYAN : C_WHITE, line); }
        PT(28, 222, 1, C_GRAY, "Arriba/Abajo + X");
        PT(6, 260, 1, C_CYAN, "v5.1 - 2 pisos - 7 cuadernos");
        break; }
    case S_MODES:
        PT(24, 108, 1, C_GREEN, "== ELIGE MODO ==");
        PT(28, 118, 2, sel == 0 ? C_CYAN : C_WHITE, sel == 0 ? "> NORMAL" : "  NORMAL");
        PT(28, 134, 2, sel == 1 ? C_CYAN : C_WHITE, sel == 1 ? "> INFINITO" : "  INFINITO");
        PT(28, 150, 2, sel == 2 ? C_CYAN : C_WHITE, sel == 2 ? "> VOLVER" : "  VOLVER");
        if (sel == 0) { PT(28, 192, 1, C_GRAY, "Historia: reune 7 cuadernos"); PT(28, 204, 1, C_GRAY, "y escapa por la puerta verde."); }
        if (sel == 1) { PT(28, 192, 1, C_GRAY, "Sin salida: cuadernos sin parar."); snprintf(line, sizeof(line), "Record: %d", best); PT(28, 206, 2, C_YELLOW, line); }
        break;
    case S_OPTS: {
        static const char *DN[3] = { "FACIL", "NORMAL", "DIFICIL" };
        PT(24, 108, 1, C_GREEN, "== OPCIONES ==");
        snprintf(line, sizeof(line), "%sNIVEL: %s", sel == 0 ? "> " : "  ", DN[diff]); PT(28, 118, 2, sel == 0 ? C_CYAN : C_WHITE, line);
        snprintf(line, sizeof(line), "%sSONIDO: %s", sel == 1 ? "> " : "  ", opt_snd ? "SI" : "NO"); PT(28, 134, 2, sel == 1 ? C_CYAN : C_WHITE, line);
        snprintf(line, sizeof(line), "%sSUSTO: %s", sel == 2 ? "> " : "  ", opt_scare ? "SI" : "NO"); PT(28, 150, 2, sel == 2 ? C_CYAN : C_WHITE, line);
        snprintf(line, sizeof(line), "%sREGLA: %s", sel == 3 ? "> " : "  ", opt_ruler ? "SI" : "NO"); PT(28, 166, 2, sel == 3 ? C_CYAN : C_WHITE, line);
        PT(28, 182, 2, sel == 4 ? C_CYAN : C_WHITE, sel == 4 ? "> VOLVER" : "  VOLVER");
        break; }
    case S_HELP: {
        static const char *H[14] = {
            "Reune 7 cuadernos y escapa", "por la puerta VERDE.", "3 problemas por cuaderno:",
            "si fallas, el profe te oye.", "Correr hace mucho ruido.", "Puertas con candado: llave.",
            "Escaleras (arriba): piso 2.", "Casillero verde: escondete.", "Monedas: maquina de refrescos.",
            "Director: oficina si corres.", "Conserje: te quita un objeto.", "Luci: cuerda, 4 saltos.",
            "X accion  TRI item  SEL casilla", "Stick mover  L/R lado  CUAD correr" };
        TC(6, 2, C_YELLOW, "COMO JUGAR");
        for (i = 0; i < 14; i++) TC(28 + i * 16, 2, i < 3 ? C_WHITE : (i >= 12 ? C_GRAY : C_WHITE), H[i]);
        TC(254, 1, C_GREEN, "Pulsa X para volver");
        break; }
    case S_STORY: {
        static const char *PG[3][4] = {
            { "Es tu primer dia en el", "Colegio Lite. Dicen que,", "pasada la tarde, las aulas", "cambian de lugar..." },
            { "El profe te espera en la", "entrada. Es amable...", "mientras respondas bien.", "" },
            { "Hay dos puertas.", "Elige una y empecemos", "tu practica.", "" } };
        TC(54, 2, C_YELLOW, "HISTORIA");
        for (i = 0; i < 4; i++) TC(92 + i * 22, 2, C_WHITE, PG[story_pg][i]);
        TC(200, 2, C_GREEN, "Pulsa X para continuar");
        break; }
    case S_INTRO:
        TC(54, 2, C_YELLOW, "PROFE:");
        TC(80, 2, C_WHITE, "Hola, alumno! Soy el profe.");
        TC(98, 2, C_WHITE, "Hoy practicaremos matematicas.");
        TC(116, 2, C_WHITE, "Elige una puerta.");
        snprintf(line, sizeof(line), "%sPUERTA 1", door_sel == 0 ? ">" : " "); PT(70, 148, 2, door_sel == 0 ? C_CYAN : C_WHITE, line);
        if (id_done & 1) PT(86, 166, 1, C_GREEN, "(hecha)");
        snprintf(line, sizeof(line), "%sPUERTA 2", door_sel == 1 ? ">" : " "); PT(280, 148, 2, door_sel == 1 ? C_CYAN : C_WHITE, line);
        snprintf(line, sizeof(line), "Monedas: %d", P.coins); TC(178, 2, C_YELLOW, line);
        if (msg_t > 0.0f) TC(198, 2, msg_c, msg);
        TC(214, 1, C_GRAY, "< > elegir    X entrar");
        break;
    case S_IQ:
        TC(54, 2, C_YELLOW, "PUERTA 1");
        snprintf(line, sizeof(line), "%d %c %d = ?", Q.a, Q.op, Q.b); TC(88, 4, C_WHITE, line);
        snprintf(line, sizeof(line), "%c%d%c    %c%d%c", Q.pos == 0 ? '>' : ' ', Q.digit[0], Q.pos == 0 ? '<' : ' ', Q.pos == 1 ? '>' : ' ', Q.digit[1], Q.pos == 1 ? '<' : ' ');
        TC(134, 4, C_GREEN, line);
        TC(184, 1, C_GRAY, "ARRIBA/ABAJO: numero   IZQ/DER: casilla   O: responder");
        TC(204, 1, C_GRAY, "TRIANGULO: volver");
        break;
    case S_BROKEN:
        if (fail_t > 0.0f) {
            TC(96, 3, C_RED, "PROFE: INCORRECTO!");
            TC(136, 3, C_RED, "TE DIJE QUE PENSARAS!!");
        } else {
            static const char GL[] = "#@?&%$!";
            TC(54, 2, C_YELLOW, "PUERTA 2");
            snprintf(line, sizeof(line), "7 + %c%c%c = ?%c", GL[rnd(0, 6)], GL[rnd(0, 6)], GL[rnd(0, 6)], GL[rnd(0, 6)]);
            TC(88, 4, C_RED, line);
            snprintf(line, sizeof(line), "%c%d%c    %c%d%c", Q.pos == 0 ? '>' : ' ', Q.digit[0], Q.pos == 0 ? '<' : ' ', Q.pos == 1 ? '>' : ' ', Q.digit[1], Q.pos == 1 ? '<' : ' ');
            TC(134, 4, C_GREEN, line);
            TC(182, 2, C_RED, "Error: no se puede corregir!");
            TC(208, 1, C_GRAY, "O: responder");
        }
        break;
    case S_QUIZ:
        snprintf(line, sizeof(line), "CUADERNO %d/%d - PREGUNTA %d/%d", P.notebooks, TOTAL_NB, Q.idx + 1, QUIZ_QUESTIONS);
        TC(54, 2, C_YELLOW, line);
        snprintf(line, sizeof(line), "%d %c %d = ?", Q.a, Q.op, Q.b); TC(88, 4, C_WHITE, line);
        snprintf(line, sizeof(line), "%c%d%c    %c%d%c", Q.pos == 0 ? '>' : ' ', Q.digit[0], Q.pos == 0 ? '<' : ' ', Q.pos == 1 ? '>' : ' ', Q.digit[1], Q.pos == 1 ? '<' : ' ');
        TC(134, 4, C_GREEN, line);
        TC(184, 1, C_GRAY, "ARRIBA/ABAJO: numero   IZQ/DER: casilla   O: responder");
        if (msg_t > 0.0f) TC(200, 2, msg_c, msg);
        break;
    case S_PLAY: {
        int exit_open = (mode == 0 && P.notebooks >= TOTAL_NB);
        float dx = STAIRS_X - P.x, dz = STAIRS_Z - P.z, a;
        const char *ar;
        Notebook *nb = map_nb_near(P.x, P.z, 4.0f);

        if (mode) snprintf(line, sizeof(line), "Piso %d  Cuadernos: %d  Record: %d", fl + 1, P.notebooks, best);
        else snprintf(line, sizeof(line), "Piso %d  Cuadernos: %d/%d", fl + 1, P.notebooks, TOTAL_NB);
        PT(6, 6, 2, C_YELLOW, line);
        snprintf(line, sizeof(line), "Monedas: %d    Llaves: %d", P.coins, P.keys);
        PT(6, 24, 1, C_YELLOW, line);
        a = atan2f(dx, dz) - P.yaw; a = atan2f(sinf(a), cosf(a));
        ar = (fabsf(a) < 0.6f) ? "^" : ((a > 2.5f || a < -2.5f) ? "v" : (a > 0.0f ? "<" : ">"));
        snprintf(line, sizeof(line), "Escaleras %s %d m", ar, (int)(sqrtf(dx * dx + dz * dz) / TILE));
        PT(SCR_W - gfx_text_w(line, 1) - 8, 24, 1, C_YELLOW, line);
        if ((T.mode == ENEMY_CHASE)) { snprintf(line, sizeof(line), "EL PROFE TE VE!  vel %.1f", T.speed); PT(6, 38, 2, C_RED, line); }
        else if (T.mode == ENEMY_INVESTIGATE && T.grace <= 0.0f) PT(6, 38, 2, C_YELLOW, "El profe escucho algo...");
        if (P.frozen > 0.0f) { snprintf(line, sizeof(line), "DETENIDO %.0f s", P.frozen + 0.5f); PT(6, 58, 1, C_RED, line); }
        if (det > 0.0f && fl == 0) { snprintf(line, sizeof(line), "OFICINA DEL DIRECTOR: %.0f s", det + 0.5f); PT(6, 58, 1, C_RED, line); }
        if (msg_t > 0.0f) TC(84, 2, msg_c, msg);
        if (exit_open) TC(106, 2, C_GREEN, "Puerta VERDE abierta: al este!");
        if (P.hidden) { snprintf(line, sizeof(line), "Escondido (%d s) - X para salir", (int)(10.0f - P.hid_t) + 1); TC(190, 2, C_GREEN, line); }
        else if (nb) TC(190, 2, C_WHITE, "[X] Agarrar cuaderno");
        else if (map_stairs_near(P.x, P.z)) TC(190, 2, C_WHITE, "[X] Escaleras (subir/bajar)");
        else if (map_machine_near(P.x, P.z, 5.2f)) TC(190, 2, C_WHITE, "[X] Refrescos (1 moneda)");
        else if (map_door_near(P.x, P.z, 6.8f) >= 0) TC(190, 2, C_WHITE, "[X] Puerta");
        else if (map_hide_near(P.x, P.z)) TC(190, 2, C_WHITE, "[X] Esconderte");
        PT(8, 232, 1, P.tired ? C_RED : C_GRAY, P.tired ? "AGOTADO!" : "ENERGIA");
        PT(4, 262, 1, C_GRAY, "X:accion  TRI:usar  SELECT:casilla  CUAD:correr");
        (void)b2;
        break; }
    case S_PAUSE:
        TC(96, 4, C_YELLOW, "PAUSA");
        TC(146, 2, C_WHITE, "START para continuar");
        TC(172, 2, C_GRAY, "SELECT: volver al menu");
        break;
    case S_WIN:
        TC(84, 4, C_GREEN, "ESCAPASTE!");
        TC(130, 2, C_WHITE, "Eres un genio de las matematicas");
        TC(168, 2, C_WHITE, "START para jugar otra vez");
        TC(192, 2, C_GRAY, "SELECT: menu principal");
        break;
    case S_LOSE:
        TC(80, 3, C_RED, "EL PROFE TE ALCANZO!");
        if (mode) { snprintf(line, sizeof(line), "Reuniste %d cuadernos. Record: %d", P.notebooks, best); TC(118, 2, C_YELLOW, line); }
        TC(160, 2, C_WHITE, "START para intentarlo otra vez");
        TC(186, 2, C_GRAY, "SELECT: menu principal");
        break;
    case S_ROPE:
        snprintf(line, sizeof(line), "LUCI: A saltar la cuerda!  %d/4", rp.sc);
        TC(10, 2, C_YELLOW, line);
        TC(34, 2, C_WHITE, rp.m);
        TC(250, 2, C_WHITE, "Pulsa X para saltar");
        break;
    default: break;
    }
    gfx_end2d();
    gfx_end();
    gfx_flip();
}

int main(void)
{
    setup_callbacks();
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    srand(sceKernelGetSystemTimeLow());
    load_save();

    gfx_init();
    audio_init();
    map_build();
    reset_game();
    memset(&MASC, 0, sizeof(MASC));
    MASC.x = 30.0f; MASC.z = 33.2f; MASC.yaw = atan2f(14.0f - 30.0f, 29.6f - 33.2f);
    MASC.mode = ENEMY_WANDER;
    audio_enable(opt_snd, opt_ruler);

    for (;;) {
        sceCtrlPeekBufferPositive(&pad, 1);
        pressed = pad.Buttons & ~lastb;
        lastb = pad.Buttons;
        update();
        render();
    }
    return 0;
}
