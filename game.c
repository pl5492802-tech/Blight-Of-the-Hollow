/* ARTHUR - O Resgate de Isabele  |  2D side-scroller para Xbox 360
 * Renderizacao por software em 640x360 (o backend escala para a tela). */
#include <math.h>
#include <string.h>
#include "game.h"
#include "music.h"
#include "sprites.h"
#include "sprites2.h"
#include "sprites3.h"
#include "sprites4.h"
#include "sprites5.h"
#include "sprites_bat.h"
#include "sprites_spider.h"
#include "sprites_wolf.h"
#include "sprites_golem.h"
#include "boss_arena_bg.h"
#include "inventory_cross.h"
#include "inventory_bg.h"
#include "hud.h"
#include "camp_bg.h"
#include "title_bg.h"
#include "online_bg.h"
#include "pause_bg.h"
#include "font.h"
#include "cave_texture.h"

#define TS 32
/* pulo: sobe rapido e cai ainda mais rapido (antes parecia flutuar) */
#define JUMP_V   -10.8f
#define GRAV_UP   0.60f
#define GRAV_DOWN 0.85f
#define MW 210
#define MH 14
#define MAXE 48
#define MAXP 160
#define MAXI 16

typedef uint32_t u32;

/* ---------- util ---------- */
static u32 rng_s = 2463534242u;
static u32 rnd(void){ rng_s ^= rng_s << 13; rng_s ^= rng_s >> 17; rng_s ^= rng_s << 5; return rng_s; }
static float frnd(void){ return (rnd() & 0xFFFF) / 65535.0f; }
static float clampf(float v, float a, float b){ return v < a ? a : (v > b ? b : v); }
static int imin(int a, int b){ return a < b ? a : b; }
static int imax(int a, int b){ return a > b ? a : b; }
static u32 hash2(int x, int y){ u32 h = (u32)x * 374761393u + (u32)y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return h ^ (h >> 16); }

/* ---------- desenho basico ---------- */
static u32 *FB;
static int flash_on = 0;
static int frame_cnt;   /* relogio global (quadros) */
static int camx, camy;

static u32 mix(u32 c, int r, int g, int b){
    int R = ((c >> 16) & 255) + r, G = ((c >> 8) & 255) + g, B = (c & 255) + b;
    R = R < 0 ? 0 : (R > 255 ? 255 : R); G = G < 0 ? 0 : (G > 255 ? 255 : G); B = B < 0 ? 0 : (B > 255 ? 255 : B);
    return 0xFF000000u | (R << 16) | (G << 8) | B;
}
static void rect(int x, int y, int w, int h, u32 c){
    if(flash_on) c = 0xFFFFFFFFu;
    int x0 = imax(x, 0), y0 = imax(y, 0), x1 = imin(x + w, SCR_W), y1 = imin(y + h, SCR_H);
    for(int j = y0; j < y1; j++) for(int i = x0; i < x1; i++) FB[j * SCR_W + i] = c;
}
/* retangulo espelhavel: off e w em relacao ao centro cx, dir = +1/-1 */
static void rectd(int cx, int y, int off, int w, int h, int dir, u32 c){
    rect(dir > 0 ? cx + off : cx - off - w, y, w, h, c);
}
static void disc(int cx, int cy, int r, u32 c){
    for(int j = -r; j <= r; j++) for(int i = -r; i <= r; i++) if(i * i + j * j <= r * r) rect(cx + i, cy + j, 1, 1, c);
}
static void line(int x0, int y0, int x1, int y1, u32 c){
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y1 - y0 : y0 - y1;
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx - dy;
    for(int n = 0; n < 400; n++){
        rect(x0, y0, 1, 1, c);
        if(x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if(e2 > -dy){ err -= dy; x0 += sx; }
        if(e2 < dx){ err += dx; y0 += sy; }
    }
}
static void text(const char *s, int x, int y, int sc, u32 c){
    for(; *s; s++, x += 6 * sc){
        const unsigned char *g = FONT5[font_index(*s)];
        for(int cx = 0; cx < 5; cx++) for(int cy = 0; cy < 7; cy++)
            if(g[cx] & (1 << cy)) { int f = flash_on; flash_on = 0; rect(x + cx * sc, y + cy * sc, sc, sc, c); flash_on = f; }
    }
}
static int text_w(const char *s, int sc){ return (int)strlen(s) * 6 * sc; }
static void text_c(const char *s, int y, int sc, u32 c){ text(s, (SCR_W - text_w(s, sc)) / 2, y, sc, c); }
static void text_shadow(const char *s, int x, int y, int sc, u32 c){ text(s, x + sc, y + sc, sc, 0xFF000000u); text(s, x, y, sc, c); }
static void text_cx(const char *s, int cx, int y, int sc, u32 c){ text_shadow(s, cx - text_w(s, sc) / 2, y, sc, c); }
static void blit(int frame, int x, int y, int dir, int sc){
    const u32 *s = SPR_FRAMES[frame];
    for(int j = 0; j < SPR_H; j++) for(int i = 0; i < SPR_W; i++){
        u32 p = s[j * SPR_W + i]; if(!p) continue;
        int sx = dir > 0 ? i : SPR_W - 1 - i;
        int dx = x + sx * sc, dy = y + j * sc;
        for(int b = 0; b < sc; b++) for(int a = 0; a < sc; a++){
            int px = dx + a, py = dy + b;
            if(px >= 0 && px < SCR_W && py >= 0 && py < SCR_H) FB[py * SCR_W + px] = flash_on ? 0xFFFFFFFFu : p;
        }
    }
}

/* imagens com alfa (esqueleto, graveto, arco do golpe). am: 0..256 */
static void put_px(int px, int py, u32 p, int am){
    if(px < 0 || px >= SCR_W || py < 0 || py >= SCR_H) return;
    int a = (int)((p >> 24) * am >> 8); if(a <= 0) return;
    if(flash_on) p = 0xFFFFFFFFu;
    if(a >= 250){ FB[py * SCR_W + px] = 0xFF000000u | (p & 0xFFFFFFu); return; }
    u32 d = FB[py * SCR_W + px];
    int r = (int)(((p >> 16) & 255) * a + ((d >> 16) & 255) * (255 - a)) / 255;
    int g = (int)(((p >> 8) & 255) * a + ((d >> 8) & 255) * (255 - a)) / 255;
    int b = (int)((p & 255) * a + (d & 255) * (255 - a)) / 255;
    FB[py * SCR_W + px] = 0xFF000000u | (r << 16) | (g << 8) | b;
}
/* (x,y) = ponto de apoio do desenho na tela; dir > 0: voltado para a direita (como na arte) */
static void img_draw(const Img *m, int x, int y, int dir, int am){
    for(int j = 0; j < m->h; j++) for(int i = 0; i < m->w; i++){
        u32 p = m->px[j * m->w + i]; if(!p) continue;
        int dx = dir > 0 ? i - m->ax : m->ax - i;
        put_px(x + dx, y + j - m->ay, p, am);
    }
}
/* gira a imagem em torno do ponto de apoio; (c, sn) = cosseno e seno da rotacao (sentido horario na tela) */
static void img_draw_fit(const Img *m, int x, int y, int w, int h, int am){
    if(!m || w <= 0 || h <= 0) return;
    for(int j = 0; j < h; j++) for(int i = 0; i < w; i++){
        int sx = i * m->w / w, sy = j * m->h / h;
        u32 p = m->px[sy * m->w + sx];
        if(p) put_px(x + i, y + j, p, am);
    }
}
static void img_draw_fit_dir(const Img *m, int cx, int cy, int w, int h, int dir, int am){
    if(!m || w <= 0 || h <= 0) return;
    for(int j = 0; j < h; j++) for(int i = 0; i < w; i++){
        int sx = (dir > 0 ? i : (w - 1 - i)) * m->w / w;
        int sy = j * m->h / h;
        u32 p = m->px[sy * m->w + sx];
        if(p) put_px(cx - w / 2 + i, cy - h / 2 + j, p, am);
    }
}
static void img_rot(const Img *m, int cx, int cy, float c, float sn, int am){
    int R = m->w + m->h + 2;
    for(int py = -R; py <= R; py++) for(int px = -R; px <= R; px++){
        float u = c * px + sn * py, v = -sn * px + c * py;
        int ix = (int)floorf(m->ax + u + 0.5f), iy = (int)floorf(m->ay + v + 0.5f);
        if(ix < 0 || iy < 0 || ix >= m->w || iy >= m->h) continue;
        u32 p = m->px[iy * m->w + ix]; if(!p) continue;
        put_px(cx + px, cy + py, p, am);
    }
}

/* ---------- tecido ao vento: a roupa do Arthur e a capa do esqueleto balancam ----------
   Cada pixel e classificado uma vez (pele/tinta/osso ficam parados; camisa, calca e capa se mexem).
   O tecido e redesenhado com deslocamento por linha: oscila sozinho e se arrasta contra o movimento. */
static float cl01(float v){ return v < 0 ? 0 : (v > 1 ? 1 : v); }

static unsigned char a_cls[34][SPR_W * SPR_H];   /* 0 parado, 1 camisa, 2 calca/pano escuro */
static short a_top[34], a_bot[34];
static int a_cls_ready;
static void cloth_init_arthur(void){
    for(int f = 0; f < 34; f++){
        const u32 *sp = SPR_FRAMES[f]; int top = SPR_H, bot = 0;
        for(int j = 0; j < SPR_H; j++) for(int i = 0; i < SPR_W; i++){
            u32 p = sp[j * SPR_W + i]; unsigned char c = 0;
            if(p){
                if(j < top) top = j;
                if(j > bot) bot = j;
                int r = (p >> 16) & 255, g = (p >> 8) & 255, b = p & 255, mx = imax(r, imax(g, b)), mn = imin(r, imin(g, b));
                int sat = mx ? (mx - mn) * 100 / mx : 0;
                if(mx >= 36 && !(sat >= 45 && mx >= 140)) c = mx >= 128 ? 1 : 2;   /* nao e tinta, cabelo nem pele */
            }
            a_cls[f][j * SPR_W + i] = c;
        }
        a_top[f] = (short)top; a_bot[f] = (short)(bot > top ? bot : top + 1);
    }
    a_cls_ready = 1;
}
static void cloth_put(int x, int y, int sc, u32 p){
    for(int b = 0; b < sc; b++) for(int a = 0; a < sc; a++){
        int px = x + a, py = y + b;
        if(px >= 0 && px < SCR_W && py >= 0 && py < SCR_H) FB[py * SCR_W + px] = flash_on ? 0xFFFFFFFFu : p;
    }
}
/* como blit(), mas a camisa e a calca balancam. vx, vy = velocidade do Arthur (o tecido se arrasta no sentido contrario) */
static void blit_cloth(int frame, int x, int y, int dir, int sc, float vx, float vy){
    if(!a_cls_ready) cloth_init_arthur();
    const u32 *sp = SPR_FRAMES[frame]; const unsigned char *cl = a_cls[frame];
    int top = a_top[frame]; float span = (float)(a_bot[frame] - top);
    float ph = frame_cnt * 0.11f, spd = fminf(fabsf(vx), 4.0f);
    float amp = 2.0f + spd * 0.3f, lean = -spd * 0.55f, lift = clampf(-vy * 0.22f, -2.0f, 2.0f);
    float rs[SPR_H], rd[SPR_H], gs[SPR_H], gd[SPR_H];
    for(int j = 0; j < SPR_H; j++){
        float f = (j - top) / span, sv = sinf(ph + j * 0.5f) * amp;
        gs[j] = cl01((f - 0.30f) / 0.22f);
        gd[j] = cl01((f - 0.45f) / 0.25f) * cl01((0.97f - f) / 0.12f) * 0.8f;
        rs[j] = (sv + lean) * gs[j]; rd[j] = (sv * 0.7f + lean * 0.8f) * gd[j];
    }
    for(int j = 0; j < SPR_H; j++) for(int i = -3; i < SPR_W + 3; i++){
        int inb = i >= 0 && i < SPR_W; u32 p = 0;
        if(inb && cl[j * SPR_W + i] == 0 && sp[j * SPR_W + i]) p = sp[j * SPR_W + i];       /* parado, por cima de tudo */
        else {
            float wx = 0.55f + 0.45f * cl01(fabsf((float)(i - 29)) / 12.0f);
            int sx = i - (int)lrintf(rs[j] * wx), sy = j - (int)lrintf(lift * gs[j]);
            if(sx >= 0 && sx < SPR_W && sy >= 0 && sy < SPR_H && cl[sy * SPR_W + sx] == 1) p = sp[sy * SPR_W + sx];
            else {
                sx = i - (int)lrintf(rd[j] * wx); sy = j - (int)lrintf(lift * gd[j] * 0.7f);
                if(sx >= 0 && sx < SPR_W && sy >= 0 && sy < SPR_H && cl[sy * SPR_W + sx] == 2) p = sp[sy * SPR_W + sx];
                else if(inb && cl[j * SPR_W + i]) p = sp[j * SPR_W + i];                      /* base sem deslocar: sem buracos */
            }
        }
        if(p) cloth_put(x + (dir > 0 ? i : SPR_W - 1 - i) * sc, y + j * sc, sc, p);
    }
}

static unsigned char sk_cls[16][110 * 80];   /* 1 = capa */
static short sk_top[16], sk_bot[16];
static int sk_cls_ready;
static void cloth_init_skel(void){
    for(int f = 0; f < 16; f++){
        const Img *m = &SK_IMG[f]; int top = m->h, bot = 0;
        for(int j = 0; j < m->h; j++) for(int i = 0; i < m->w; i++){
            u32 p = m->px[j * m->w + i]; unsigned char c = 0;
            if(p){
                if(j < top) top = j;
                if(j > bot) bot = j;
                int r = (p >> 16) & 255, g = (p >> 8) & 255, b = p & 255;
                if(b - g >= 7 && r < 120 && (r + g + b) / 3 < 110) c = 1;
            }
            sk_cls[f][j * m->w + i] = c;
        }
        sk_top[f] = (short)top; sk_bot[f] = (short)(bot > top ? bot : top + 1);
    }
    sk_cls_ready = 1;
}
/* esqueleto com a capa ao vento; t = relogio do esqueleto, vx = velocidade */
static void skel_draw(int f, int x, int y, int dir, int t, float vx){
    if(!sk_cls_ready) cloth_init_skel();
    const Img *m = &SK_IMG[f]; const unsigned char *cl = sk_cls[f];
    int top = sk_top[f]; float span = (float)(sk_bot[f] - top);
    float ph = t * 0.11f, spd = fminf(fabsf(vx), 3.0f), amp = 1.7f + spd * 0.7f, lean = -spd * 1.0f;
    float rowv[80], wyv[80], coly[110]; int W = m->w, H = m->h;
    for(int j = 0; j < H && j < 80; j++){ rowv[j] = sinf(ph + j * 0.28f) * amp + lean; wyv[j] = cl01(((j - top) / span) * 1.4f - 0.28f); }
    for(int i = 0; i < W && i < 110; i++) coly[i] = sinf(ph * 1.3f + i * 0.3f);
    for(int j = 0; j < H; j++) for(int i = -6; i < W + 6; i++){
        int inb = i >= 0 && i < W; u32 p = 0;
        if(inb && cl[j * W + i] == 0 && m->px[j * W + i]) p = m->px[j * W + i];             /* ossos, tinta, espada: parados */
        else {
            float w = cl01((m->ax + 4 - i) / 12.0f);                                        /* so a parte de tras balanca */
            float k = w * wyv[j];
            int sx = i - (int)lrintf(rowv[j] * k), sy = j - (int)lrintf((i >= 0 && i < W ? coly[i] : 0) * 1.0f * k);
            if(sx >= 0 && sx < W && sy >= 0 && sy < H && cl[sy * W + sx] == 1) p = m->px[sy * W + sx];
            else if(inb && cl[j * W + i] && w < 0.3f) p = m->px[j * W + i];
        }
        if(p) put_px(x + (dir > 0 ? i - m->ax : m->ax - i), y + j - m->ay, p, 256);
    }
}

/* ---------- mapa ---------- */
static char map[MH][MW + 1];
static int solid_at(int tx, int ty){
    if(tx < 0 || tx >= MW || ty < 0) return 1;
    if(ty >= MH) return 0;
    char c = map[ty][tx]; return c == '#' || c == 'G' || c == 'D' || c == 'B';
}
static int box_hits(float x, float y, float w, float h){
    int x0 = (int)floorf((x - w / 2) / TS), x1 = (int)floorf((x + w / 2 - 0.01f) / TS);
    int y0 = (int)floorf((y - h) / TS), y1 = (int)floorf((y - 0.01f) / TS);
    for(int ty = y0; ty <= y1; ty++) for(int tx = x0; tx <= x1; tx++) if(solid_at(tx, ty)) return 1;
    return 0;
}
static void move_box(float *x, float *y, float w, float h, float *vx, float *vy, int *ground){
    int n;
    *ground = 0;
    *x += *vx;
    if(box_hits(*x, *y, w, h)){ float s = *vx > 0 ? -0.25f : 0.25f; for(n = 0; n < 60 && box_hits(*x, *y, w, h); n++) *x += s; *vx = 0; }
    *y += *vy;
    if(box_hits(*x, *y, w, h)){ float s = *vy > 0 ? -0.25f : 0.25f; if(*vy > 0) *ground = 1;
        for(n = 0; n < 100 && box_hits(*x, *y, w, h); n++) *y += s; *vy = 0; }
}
static void add_pit(int x, int w){ for(int i = 0; i < w; i++){ map[12][x + i] = '.'; map[13][x + i] = 'S'; } }
static void add_plat(int x, int w, int row){ for(int i = 0; i < w; i++) map[row][x + i] = '#'; }
static void add_wall(int x, int h){ for(int i = 0; i < h; i++) map[11 - i][x] = '#'; }

#define TORCHES_MAX 16
static int torch_n; static int torch_tx[TORCHES_MAX];

static void build_map(void){
    for(int y = 0; y < MH; y++){
        for(int x = 0; x < MW; x++) map[y][x] = '.';
        map[y][MW] = 0;
    }
    for(int x = 0; x < MW; x++){ map[0][x] = map[1][x] = '#'; map[12][x] = map[13][x] = '#'; }
    for(int y = 0; y < MH; y++){ map[y][0] = map[y][1] = '#'; map[y][MW - 1] = map[y][MW - 2] = '#'; }
    /* estalactites no teto */
    for(int x = 4; x < MW - 4; x++) if(hash2(x, 7) % 5 == 0){ map[2][x] = '#'; if(hash2(x, 9) % 3 == 0) map[3][x] = '#'; }
    /* area de inicio e obstaculos */
    add_wall(40, 2); add_wall(70, 2); add_wall(100, 2); add_wall(134, 2);
    /* A espada fica no piso; removido o nicho suspenso que nao tinha funcao de salto. */
    /* Caminho de saltos: plataformas escalonadas sobre os fossos.
       Cada subida tem um apoio intermediario; as descidas voltam ao piso. */
    add_pit(24, 3); add_pit(52, 3); add_pit(84, 3); add_pit(110, 3); add_pit(140, 3); add_pit(158, 2);
    add_plat(21, 4, 10);
    add_plat(49, 4, 10); add_plat(57, 4, 9); add_plat(65, 5, 10);
    add_plat(81, 4, 10); add_plat(89, 4, 9); add_plat(97, 4, 10);
    add_plat(107, 4, 10); add_plat(115, 4, 9); add_plat(123, 5, 10);
    add_plat(137, 4, 10); add_plat(145, 4, 9); add_plat(153, 4, 10);
    add_plat(160, 3, 10);
    /* corredor curto antes da arena */
    add_wall(166, 2);
    /* tochas */
    torch_n = 0;
    for(int x = 8; x < 168 && torch_n < TORCHES_MAX; x += 11){ torch_tx[torch_n] = x; map[6][x] = 'T'; torch_n++; }
    int ax[] = { 176, 188, 199 };
    for(int i = 0; i < 3 && torch_n < TORCHES_MAX; i++){ torch_tx[torch_n++] = ax[i]; map[5][ax[i]] = 'T'; }
    /* portal de retorno ao acampamento, no extremo oposto da caverna */
    map[10][2] = 'R';
    /* gaiola de Isabele */
    for(int y = 2; y <= 11; y++) map[y][203] = 'G';
}

/* ---------- entidades ---------- */
enum { E_NONE, E_BAT, E_SPIDER, E_WOLF, E_BOSS, E_SKEL };
typedef struct { int type, alive, dir, hp, hurt, hitid, t, st, active, mhp, bar_t; float x, y, vx, vy, bx, by, trail; } Ent;
typedef struct { float x, y, vx, vy; int life; u32 col; } Part;
typedef struct { int kind; float x, y, vy; int on; } Item; /* 0 vazio 1 coracao 2 espada */

#define MAXB 16
typedef struct { float x, y, vx, vy; int w, h, skull, rest; } Bone;  /* pecas do esqueleto caindo */
static struct { int on, dir, t; float x, y; } corpse;   /* esqueleto caido: cai, fica deitado e vira pilha de ossos */
static Ent ents[MAXE]; static Part parts[MAXP]; static Item items[MAXI]; static Bone bones[MAXB];

static void add_ent(int type, int tx, float yoff){
    for(int i = 0; i < MAXE; i++) if(!ents[i].type){
        Ent *e = &ents[i]; memset(e, 0, sizeof(*e));
        e->type = type; e->alive = 1; e->dir = -1; e->x = tx * TS + TS / 2; e->y = 12 * TS + yoff;
        e->hp = type == E_BAT ? 1 : type == E_SPIDER ? 2 : type == E_WOLF ? 5 : type == E_SKEL ? 8 : 28;
        e->mhp = e->hp; e->trail = (float)e->hp;
        e->bx = e->x; e->by = e->y; e->t = (int)(rnd() % 100);
        if(type == E_BAT){ e->y = 8 * TS + (float)(rnd() % 50); e->by = e->y; }
        return;
    }
}
static void add_item(int kind, float x, float y){
    for(int i = 0; i < MAXI; i++) if(!items[i].kind){ items[i].kind = kind; items[i].x = x; items[i].y = y; items[i].vy = -3; items[i].on = 0; return; }
}
static void burst(float x, float y, int n, u32 col, float spd){
    for(int k = 0; k < n; k++) for(int i = 0; i < MAXP; i++) if(parts[i].life <= 0){
        float a = frnd() * 6.2832f, s = frnd() * spd;
        parts[i].x = x; parts[i].y = y; parts[i].vx = cosf(a) * s; parts[i].vy = sinf(a) * s - 1.0f;
        parts[i].life = 20 + (int)(rnd() % 25); parts[i].col = col; break;
    }
}

/* ---------- jogador ---------- */
enum { ST_TITLE, ST_LIE, ST_RISE, ST_PLAY, ST_DEAD, ST_OVER, ST_WIN, ST_CUT, ST_ABS, ST_SKILL, ST_CAMP, ST_TALK, ST_FADE, ST_SIT, ST_ONLINE, ST_BOSS_CUT };
typedef struct {
    float x, y, vx, vy; int dir, ground, hp, maxhp, sword, invul, hurt, atk, atkcd, swing, crouch, land, t;
    float safex, safey, chkx, chky; int kills, wasground, stick;
    int soda, drink;                /* refrigerantes DOLY (D-pad cima cura 2 coracoes), tempo da animacao de beber */
    int dash, dashing, dashcd, dashrec;     /* dash (RB): desbloqueado, tempo restante do impulso, recarga */
    int atype, alen, combo, combo_t, spincd;  /* golpes do graveto: 1-3 combo, 4 giro, 5 mergulho; espada: 6-9 */
    int sword_combo;
} Player;

static Player P;
static int state, st_t, msg_t; static const char *msg1, *msg2;
static int boss_dead, boss_started, hint_t, prev_btn, shake;
static int boss_cut_t, boss_gate_progress;
static int sword_pickup_t, sword_pickup_item;
static unsigned btn_press;
static int checkpoint_n;
static int abs_i; static float abs_x0, abs_y0;     /* chama roxa sendo absorvida pelo Arthur */
/* cutscene do esqueleto: cut_t = relogio da cena, skel_awake = olhos acesos, skel_active = ja pode lutar */
static int cut_t, cut_done, skel_awake, skel_active, att_t, story_shown;
/* acampamento do comeco: in_camp = cena do acampamento (o jogo comeca la), camp_talked = ja falou com o cavaleiro */
static int in_camp, camp_talked, talk_i, talk_t, got_soda, fade_in;
static int title_sel, title_msg_t, quit_flag, title_ready, online_sel, online_msg_t;
static int paused, pause_sel, pause_msg_t;   /* menu de pausa (Start) */
static int inventory_open, inventory_sel;   /* lobby: opcao escolhida, aviso "em breve", pedido de sair */
#define SKEL_TX 18
/* A cutscene comeca quando Arthur ja esta perto do esqueleto, mantendo os dois na mesma area da tela. */
#define CUT_TRIGGER_X (SKEL_TX * TS + 16 - 80)
#define CAVE_RETURN_X (2 * TS + 16)
#define SKEL_GATE_X 4
#define CAMP_FLOOR 307
#define DOOR_X 512
static int skel_gate_locked;

static void set_msg(const char *a, const char *b, int t){ msg1 = a; msg2 = b; msg_t = t; }

static void reset_world(void){
    build_map();
    memset(ents, 0, sizeof(ents)); memset(parts, 0, sizeof(parts)); memset(items, 0, sizeof(items)); memset(bones, 0, sizeof(bones)); memset(&corpse, 0, sizeof(corpse));
    int bats[] = { 10, 47, 62, 90, 106, 130, 148, 160 };
    int spiders[] = { 29, 45, 56, 76, 96, 116, 126, 144, 152, 163 };
    int brutes[] = { 78, 114, 150, 164 };
    for(unsigned i = 0; i < sizeof(bats) / sizeof(int); i++) add_ent(E_BAT, bats[i], 0);
    for(unsigned i = 0; i < sizeof(spiders) / sizeof(int); i++) add_ent(E_SPIDER, spiders[i], 0);
    for(unsigned i = 0; i < sizeof(brutes) / sizeof(int); i++) add_ent(E_WOLF, brutes[i], 0);
    add_ent(E_BOSS, 199, 0);
    boss_cut_t = 0; boss_gate_progress = 0;
    add_ent(E_SKEL, SKEL_TX, 0);
    sword_pickup_t = 0; sword_pickup_item = -1; cut_done = 0; skel_awake = 0; skel_active = 0; att_t = 0; skel_gate_locked = 0;
    items[0].kind = 2; items[0].x = 34.5f * TS + 16; items[0].y = 12 * TS - 14; items[0].on = 1; items[0].vy = 0;
    boss_dead = 0; boss_started = 0;
}

static void spawn_player(float x, float y, int rise){
    P.x = x; P.y = y; P.vx = P.vy = 0; P.dir = 1; P.ground = 0; P.invul = 0; P.hurt = 0; P.atk = 0; P.atkcd = 0;
    P.crouch = 0; P.land = 0; P.t = 0; P.safex = x; P.safey = y; P.wasground = 0;
    state = rise ? ST_LIE : ST_PLAY; st_t = 0;
}

/* ---------- estado do HUD de vida ---------- */
static float hud_trail = 5.0f;     /* vida "antiga": a faixa clara escorre ate a vida atual */
static float hud_stam = 100.0f;    /* folego 0..100 (correr gasta) */
static int hud_stam_lock;          /* 1 = folego esgotado: nao corre ate recuperar 30% */
static float hud_sword_charge;     /* carga especial: 0..100, somente com a espada equipada */
static void hud_reset(void){ hud_trail = (float)P.hp; hud_stam = 100.0f; hud_stam_lock = 0; hud_sword_charge = 0.0f; }
static void hud_tick(void){
    if(!P.sword) hud_sword_charge = 0.0f;
    if(hud_trail < (float)P.hp) hud_trail = (float)P.hp;
    else if(hud_trail > (float)P.hp){ if(P.hurt == 0) hud_trail -= 0.03f; if(hud_trail < (float)P.hp) hud_trail = (float)P.hp; }
}

void game_init(void){
    memset(&P, 0, sizeof(P)); paused = 0; pause_sel = 0; pause_msg_t = 0; inventory_open = 0; inventory_sel = 0;
    state = ST_TITLE; st_t = 0; frame_cnt = 0; prev_btn = 0;
    in_camp = 0; camp_talked = 0; talk_i = 0; talk_t = 0; got_soda = 0; fade_in = 0;
    title_sel = 0; title_msg_t = 0; quit_flag = 0; online_sel = 0; online_msg_t = 0;
    reset_world();
    P.maxhp = 5; P.hp = 5; P.sword = 0; P.kills = 0; hud_reset();
    P.chkx = 6 * TS + 16; P.chky = 12 * TS; checkpoint_n = 0;
    camx = 0; camy = 88;
}

static void start_game(void){
    reset_world();
    P.maxhp = 5; P.hp = 5; P.sword = 0; P.stick = 0; P.dash = 0; P.dashrec = 0; P.kills = 0; story_shown = 0; hud_reset();
    P.chkx = 6 * TS + 16; P.chky = 12 * TS; checkpoint_n = 0;
    P.soda = 0; P.drink = 0; got_soda = 0; camp_talked = 0; talk_i = 0; talk_t = 0; fade_in = 0;
    in_camp = 1; spawn_player(385, 307, 1); P.ground = 1;   /* comeca caido no acampamento */
    set_msg("ONDE ESTOU...?", "", 0);
}

#ifdef TEST
static int test_god;
#endif
static void hurt_player(int dmg, float fromx){
    if(P.invul > 0 || state != ST_PLAY) return;
#ifdef TEST
    if(test_god) return;
#endif
    P.hp -= dmg; P.invul = 75; P.hurt = 28; P.atk = 0; P.dashing = 0; P.dashrec = 0;
    P.vx = (P.x < fromx ? -3.0f : 3.0f); P.vy = -4.5f; P.ground = 0;
    burst(P.x, P.y - 40, 14, 0xFF9B1111u, 3.0f); shake = 8;
    if(P.hp <= 0){ P.hp = 0; state = ST_DEAD; st_t = 0; P.vx *= 0.6f; }
}

/* ---------- golpes do graveto ---------- */
#define SPIN_CD 100
/* X no chao: combo de 3 golpes (corte, golpe de volta, pancada final forte). X no ar: mergulho com quique. */
static void stick_attack(void){
    P.swing++;
    if(!P.ground){ P.atype = 5; P.alen = P.atk = 14; P.atkcd = 13; if(P.vy < 6) P.vy = 6; return; }
    int st = P.combo_t > 0 ? P.combo + 1 : 1; if(st > 3) st = 1;
    P.combo = st; P.atype = st;
    P.alen = P.atk = st == 1 ? 9 : st == 2 ? 8 : 16;
    P.atkcd = P.alen - 3 + (st == 3 ? 3 : 0);
    P.combo_t = P.alen + 22;
    P.vx += P.dir * (st == 3 ? 3.0f : 1.4f);
}

/* ---------- fogueiras: sentar ao lado recarrega os refrigerantes e vira ponto de controle ---------- */
#define FIRE_N 3
static const int FIRE_TX[FIRE_N] = { 12, 66, 124 };
static int near_fire(void){
    for(int i = 0; i < FIRE_N; i++) if(fabsf(P.x - (FIRE_TX[i] * TS + 16)) < 48) return i;
    return -1;
}
static void sit_start(int f){
    int fx = FIRE_TX[f] * TS + 16;
    P.dir = fx > P.x ? 1 : -1; P.x = fx - P.dir * 34; P.vx = P.vy = 0;
    P.atk = 0; P.dashing = 0; P.crouch = 0; P.ground = 1;
    state = ST_SIT; st_t = 0; hint_t = 0;
}
static void fire_fx(void){   /* fagulhas subindo das fogueiras proximas */
    if(frame_cnt % 7) return;
    for(int i = 0; i < FIRE_N; i++){
        float fx = FIRE_TX[i] * TS + 16;
        if(fabsf(P.x - fx) < 420) burst(fx + (float)((int)(rnd() % 9) - 4), 12 * TS - 26, 1, 0xFFFFA040u, 0.6f);
    }
}
static void update_sit(const Pad *pad){
    P.t++; P.vx = 0; if(P.invul > 0) P.invul--;
    { int g; P.vy += 0.5f; move_box(&P.x, &P.y, 18, 40, &P.vx, &P.vy, &g); P.ground = g; }
    if(st_t == 30){
        int f = near_fire(); int had = P.soda;
        P.soda = 3; got_soda = 1;
        if(f >= 0){ int fx = FIRE_TX[f] * TS + 16; if(fx > P.chkx){ P.chkx = (float)fx; P.chky = 12 * TS; } }
        burst(P.x, P.y - 44, 24, 0xFF7CE06Au, 2.6f);
        set_msg(had < 3 ? "REFRIGERANTES RECARREGADOS!" : "REFRIGERANTES CHEIOS", "PONTO DE CONTROLE", 150);
    }
    fire_fx();
    if(st_t > 40 && ((btn_press & (B_A | B_B | B_X)) || pad->lx > 60 || pad->lx < -60)){ state = ST_PLAY; st_t = 0; P.invul = 10; }
}

/* ---------- atualizacao do jogador ---------- */
static void update_player(const Pad *pad){
    int left = pad->lx < -30 || (pad->btn & B_LEFT), right = pad->lx > 30 || (pad->btn & B_RIGHT);
    int run = (pad->btn & B_RB) || pad->lx > 85 || pad->lx < -85;
    int mv = right - left;
    /* folego (barra verde): correr gasta, andar/parar recupera; esgotou = so anda ate recuperar 30% */
    if(hud_stam_lock) run = 0;
    if(run && mv){ hud_stam -= 0.30f; if(hud_stam <= 0){ hud_stam = 0; hud_stam_lock = 1; } }
    else { hud_stam += 0.50f; if(hud_stam > 100.0f) hud_stam = 100.0f; if(hud_stam_lock && hud_stam >= 30.0f) hud_stam_lock = 0; }
    P.t++;
    if(sword_pickup_t > 0){
        P.vx = 0; P.vy = 0; P.atk = 0; P.crouch = 0;
        sword_pickup_t++;
        if(sword_pickup_t >= 112){
            if(sword_pickup_item >= 0 && sword_pickup_item < MAXI) items[sword_pickup_item].kind = 0;
            P.sword = 1; sword_pickup_t = 0; sword_pickup_item = -1;
            burst(P.x, P.y - 35, 24, 0xFFFFD080u, 3.0f);
            set_msg("VOCE RETIROU A ESPADA!", "X: ATACAR - MAIS DANO E ALCANCE", 200);
        }
        return;
    }
    if(P.invul > 0) P.invul--;
    if(P.atkcd > 0) P.atkcd--;
    if(P.dashcd > 0) P.dashcd--;
    if(P.drink > 0) P.drink--;
    if(P.dashrec > 0) P.dashrec--;
    if(P.atk > 0) P.atk--;
    if(P.land > 0) P.land--;
    if(state == ST_PLAY && P.hurt > 0){
        P.hurt--;
        P.vy += 0.5f; P.vx *= 0.94f;
        int g; move_box(&P.x, &P.y, 18, 64, &P.vx, &P.vy, &g); P.ground = g;
        return;
    }
    if(state == ST_DEAD){
        P.vy += 0.5f; P.vx *= 0.9f; int g; move_box(&P.x, &P.y, 18, 20, &P.vx, &P.vy, &g); P.ground = g; return;
    }
    /* Curar com B: consome um DOLY e recupera 2 coracoes. */
    if((btn_press & B_B) && state == ST_PLAY){
        if(P.soda <= 0){ if(got_soda) set_msg("SEM REFRIGERANTES!", "", 70); }
        else if(P.hp >= P.maxhp) set_msg("VIDA CHEIA!", "", 60);
        else {
            P.soda--; P.hp = imin(P.maxhp, P.hp + 2); P.drink = 50;
            burst(P.x, P.y - 40, 26, 0xFF7CE06Au, 3.2f); burst(P.x, P.y - 30, 12, 0xFFFFD060u, 2.4f);
        }
    }
    /* Agachar agora usa apenas o direcional para baixo; B fica reservado para curar. */
    int want_crouch = (pad->btn & B_DOWN) && P.ground;
    if(want_crouch) P.crouch++; else if(P.crouch && !box_hits(P.x, P.y, 18, 64)) P.crouch = 0; else if(P.crouch && !(pad->btn & B_DOWN)) { /* preso embaixo de teto: continua agachado */ }
    int crouching = P.crouch > 0;
    float maxs = crouching ? 0.9f : (run ? 2.9f : 1.5f);
    if(P.atk > 0) maxs *= 0.4f;
    float acc = P.ground ? 0.35f : 0.2f;
    if(mv){ P.vx += mv * acc; if(P.vx > maxs) P.vx = maxs; if(P.vx < -maxs) P.vx = -maxs; if(P.atk == 0) P.dir = mv; }
    else { P.vx *= P.ground ? 0.72f : 0.97f; if(fabsf(P.vx) < 0.05f) P.vx = 0; }
    if(P.vx > maxs) P.vx *= 0.9f; if(P.vx < -maxs) P.vx *= 0.9f;
    /* pular */
    if((btn_press & B_A) && P.ground && !crouching){ P.vy = JUMP_V; P.ground = 0; burst(P.x, P.y, 4, 0xFF6B5A48u, 1.5f); }
    if(!(pad->btn & B_A) && P.vy < -4.0f) P.vy += 0.8f; /* pulo variavel */
    /* sentar na fogueira (X perto dela, no chao) */
    if((btn_press & B_X) && state == ST_PLAY && P.ground && P.atk == 0 && !crouching && P.dashing == 0 && near_fire() >= 0){
        sit_start(near_fire()); return;
    }
    /* ataque */
    if(P.combo_t > 0) P.combo_t--;
    if(P.spincd > 0) P.spincd--;
    if(P.atk == 0) P.atype = 0;
    if((btn_press & B_X) && P.atkcd == 0 && !crouching){
        if(P.stick && !P.sword) stick_attack();
        else if(P.sword){
            /* Combo da espada: quatro cortes encadeados inspirados no video. */
            static const int sword_moves[4] = { 6, 7, 10, 11 };
            P.atype = sword_moves[P.sword_combo & 3];
            P.sword_combo = (P.sword_combo + 1) & 3;
            P.alen = P.atk = (P.atype == 11 ? 19 : 16);
            P.atkcd = 17; P.swing++;
            P.vx += P.dir * (P.atype == 11 ? 1.35f : 0.8f);
            music_sfx_play(P.atype == 11 ? 2 : 1);
        } else {
            P.atk = 12; P.atkcd = 26; P.swing++; P.vx += P.dir * 1.2f;
        }
    }
    /* LT: investida perfurante da espada, com pequeno avanço */
    if((btn_press & B_LT) && P.sword && P.atkcd == 0 && !crouching && P.dashing == 0){
        P.atype = 8; P.alen = P.atk = 20; P.atkcd = 30; P.swing++;
        music_sfx_play(2);
        P.vx += P.dir * 3.0f; burst(P.x + P.dir * 18, P.y - 34, 7, 0xFFD9E6F8u, 2.0f);
    }
    /* Y: especial vermelho, disponivel quando a barra enche */
    if((btn_press & B_Y) && P.sword && hud_sword_charge >= 100.0f && P.atk == 0 && !crouching){
        P.atype = 9; P.alen = P.atk = 28; P.atkcd = 38; P.swing++;
        music_sfx_play(3);
        hud_sword_charge = 0.0f; shake = 8;
        burst(P.x + P.dir * 24, P.y - 34, 28, 0xFFFF3030u, 4.0f);
    }
    if((btn_press & B_Y) && P.stick && !P.sword && P.spincd == 0 && P.atk < 5 && !crouching){
        P.swing++; P.atype = 4; P.alen = P.atk = 16; P.atkcd = 15; P.spincd = SPIN_CD; P.combo_t = 0;
        shake = 3; burst(P.x, P.y - 30, 6, 0xFFB08A4Au, 2.0f);
    }
    /* dash: RB, impulso rapido para frente (no chao ou no ar), recarga curta */
    if((btn_press & B_RB) && P.dash && P.dashcd == 0 && P.dashing == 0 && P.atk == 0 && !crouching){
        P.dashing = 11; P.dashcd = 38; P.vy = 0; burst(P.x - P.dir * 8, P.y - 30, 8, 0xFFE8E0D0u, 2.2f); shake = 2;
    }
    if(P.dashing > 0){ P.dashing--; P.vy = 0; P.vx = P.dir * 6.5f; if(P.dashing == 0) P.dashrec = 5; }
    else { P.vy += (P.vy < 0 ? GRAV_UP : GRAV_DOWN); if(P.vy > 15) P.vy = 15; }
    int was = P.ground, g;
    float h = crouching ? 40.0f : 64.0f;
    move_box(&P.x, &P.y, 18, h, &P.vx, &P.vy, &g);
    P.ground = g;
    if(g && !was && P.vy == 0){ P.land = 5; burst(P.x, P.y, 3, 0xFF6B5A48u, 1.0f); }
    /* posicao segura */
    if(P.ground && !(pad->btn & B_A) && solid_at((int)((P.x - 14) / TS), (int)(P.y / TS)) + solid_at((int)((P.x + 14) / TS), (int)(P.y / TS)) == 2 && (P.t % 10) == 0){ P.safex = P.x; P.safey = P.y; }
    /* queda no espinho */
    if(P.y > MH * TS - 6){
        hurt_player(1, P.x); P.x = P.safex; P.y = P.safey; P.vx = P.vy = 0;
        if(state == ST_PLAY) P.invul = 90;
    }
    /* porta de retorno ao acampamento: fica bloqueada durante a luta do esqueleto */
    if((btn_press & B_X) && fabsf(P.x - CAVE_RETURN_X) < 30.0f){
        if(skel_gate_locked || skel_active){ set_msg("A PASSAGEM ESTA SELADA!", "DERROTE O ESQUELETO PRIMEIRO", 120); }
        else {
            in_camp = 1; spawn_player(DOOR_X - 30, CAMP_FLOOR, 0); P.ground = 1;
            state = ST_CAMP; camx = 0; camy = 0; set_msg("VOCE VOLTOU AO ACAMPAMENTO", "", 150); return;
        }
    }
    /* checkpoints */
    if(P.x > 60 * TS && checkpoint_n < 1){ checkpoint_n = 1; P.chkx = 60 * TS; P.chky = 12 * TS; set_msg("PONTO DE CONTROLE", "", 120); }
    if(P.x > 120 * TS && checkpoint_n < 2){ checkpoint_n = 2; P.chkx = 120 * TS; P.chky = 12 * TS; set_msg("PONTO DE CONTROLE", "", 120); }
    /* arena do chefe */
    /* A luta so comeca quando Arthur alcanca o meio da arena. As duas grades
       descem, a camera enquadra a sala e o Golem entra antes de liberar o controle. */
    if(!boss_started && state == ST_PLAY && P.x > 180 * TS){
        boss_cut_t = 0; boss_gate_progress = 0;
        for(int y = 2; y <= 11; y++){ map[y][170] = 'B'; map[y][189] = 'B'; }
        for(int ei = 0; ei < MAXE; ei++) if(ents[ei].type == E_BOSS){
            ents[ei].x = 187 * TS + 16; ents[ei].y = 12 * TS; ents[ei].vx = ents[ei].vy = 0;
            ents[ei].st = 3; ents[ei].t = 0; ents[ei].dir = -1; ents[ei].active = 0;
        }
        checkpoint_n = 3; P.chkx = 172 * TS; P.chky = 12 * TS;
        P.vx = P.vy = 0; P.atk = 0; P.invul = 999;
        camx = 170 * TS; if(camx < 0) camx = 0; camy = 88;
        state = ST_BOSS_CUT; st_t = 0; set_msg("AS GRADES ESTAO FECHANDO...", "NAO HA COMO ESCAPAR!", 100); shake = 8;
        return;
    }
    /* cutscene: Arthur encontra o esqueleto */
    if(!cut_done && state == ST_PLAY && P.ground && P.x > CUT_TRIGGER_X){
        cut_done = 1; skel_awake = 1; cut_t = 0; att_t = 0;
        skel_gate_locked = 1; for(int gy = 2; gy <= 11; gy++) map[gy][SKEL_GATE_X] = 'D';
        /* Enquadra Arthur e o esqueleto juntos desde o primeiro quadro da cena. */
        for(int ei = 0; ei < MAXE; ei++) if(ents[ei].type == E_SKEL){
            camx = (int)((P.x + ents[ei].x) * 0.5f) - SCR_W / 2;
            camy = (int)P.y - 230;
            break;
        }
        if(camx < 0) camx = 0;
        state = ST_CUT; P.vx = 0; P.vy = 0; P.dir = 1; P.atk = 0; P.crouch = 0; hint_t = 0;
    }
    /* vitoria */
    if(boss_dead && P.x > 202 * TS){ state = ST_WIN; st_t = 0; msg_t = 0; }
}

/* ---------- inimigos ---------- */
static int ent_box(const Ent *e, float *w, float *h){
    switch(e->type){
        case E_BAT: *w = 22; *h = 16; return 1;
        case E_SPIDER: *w = 28; *h = 16; return 1;
        case E_WOLF: *w = 42; *h = 64; return 1;
        case E_BOSS: *w = 72; *h = 92; return 1;
        case E_SKEL: *w = 24; *h = 64; return 1;
    }
    return 0;
}
static int overlap(float ax0, float ay0, float ax1, float ay1, float bx0, float by0, float bx1, float by1){
    return ax0 < bx1 && ax1 > bx0 && ay0 < by1 && ay1 > by0;
}
/* ossos do esqueleto: ao morrer ele desmonta, as pecas caem, quicam e ficam deitadas no chao */
__attribute__((unused)) static void spawn_bones(const Ent *e){
    /* tipo: dx, dy (centro relativo aos pes), w, h */
    static const int pc[MAXB][4] = {
        { 0, -58, 14, 14 },                                  /* cranio */
        { 0, -48, 18, 2 }, { 0, -43, 18, 2 }, { 0, -38, 18, 2 }, { 0, -40, 3, 20 },   /* costelas e coluna */
        { 0, -28, 18, 6 },                                   /* quadril */
        { -13, -36, 3, 24 }, { 11, -42, 3, 16 }, { 11, -30, 3, 3 },                   /* bracos */
        { -5, -13, 5, 26 }, { 5, -13, 5, 26 }, { -6, -2, 8, 3 }, { 6, -2, 8, 3 },     /* pernas e pes */
        { 0, -50, 3, 12 }, { -3, -45, 8, 2 }, { 3, -34, 8, 2 }
    };
    float side = e->x >= P.x ? 1.0f : -1.0f;
    for(int i = 0; i < MAXB; i++){
        Bone *b = &bones[i];
        b->x = e->x + pc[i][0]; b->y = e->y + pc[i][1]; b->w = pc[i][2]; b->h = pc[i][3]; b->skull = i == 0; b->rest = 0;
        b->vx = side * (0.8f + frnd() * 1.6f) + (frnd() - 0.5f) * 2.0f; b->vy = -1.5f - frnd() * 3.0f - (i == 0 ? 1.5f : 0);
    }
}
static void update_bones(void){
    for(int i = 0; i < MAXB; i++){
        Bone *b = &bones[i]; if(b->rest || !b->w) continue;
        b->vy += 0.4f; b->x += b->vx; b->y += b->vy;
        float floor_y = 12 * TS - (b->h > b->w && !b->skull ? b->w : b->h) / 2.0f;
        if(b->y > floor_y){
            b->y = floor_y;
            if(!b->skull && b->h > b->w){ int t = b->w; b->w = b->h; b->h = t; b->y = 12 * TS - b->h / 2.0f; } /* cai deitado */
            b->vy = -b->vy * 0.35f; b->vx *= 0.6f;
            if(fabsf(b->vy) < 1.0f){ b->vy = 0; b->vx = 0; b->rest = 1; b->y = 12 * TS - b->h / 2.0f; }
        }
    }
}
static void draw_bones(void){
    for(int i = 0; i < MAXB; i++){
        const Bone *b = &bones[i]; if(!b->w) continue;
        int sx = (int)b->x - camx, sy = (int)b->y - camy;
        if(sx < -40 || sx > SCR_W + 40) continue;
        if(b->skull){
            disc(sx, sy, 7, 0xFFD8D4C0u); rect(sx - 4, sy - 2, 3, 3, 0xFF1A1A1Au); rect(sx + 1, sy - 2, 3, 3, 0xFF1A1A1Au); rect(sx - 4, sy + 4, 8, 3, 0xFFA8A490u);
        } else rect(sx - b->w / 2, sy - b->h / 2, b->w, b->h, (i & 1) ? 0xFFD8D4C0u : 0xFFB8B4A0u);
    }
}

static void kill_ent(Ent *e){
    int skel = e->type == E_SKEL;
    int bat = e->type == E_BAT;
    int spider = e->type == E_SPIDER;
    if(skel){ corpse.on = 1; corpse.x = e->x; corpse.y = e->y; corpse.dir = e->dir ? e->dir : 1; corpse.t = 0; }
    e->alive = 0;
    if(bat || spider){ e->t = 0; e->vx = 0; e->vy = 0; } else e->type = E_NONE;
    P.kills++;
    burst(e->x, e->y - 20, skel ? 22 : 18, skel ? 0xFFC8C4B0u : 0xFF8A1515u, 3.2f);
}
static void damage_ent(Ent *e, int dmg){
    e->hp -= dmg; e->hurt = 10; shake = 4; e->bar_t = 300;
    burst(e->x, e->y - 20, 8, e->type == E_SKEL ? 0xFFC8C4B0u : 0xFF8A1515u, 2.5f);
    if(e->type != E_BOSS) e->vx = P.dir * 2.5f;
    if(e->hp <= 0){
        if(e->type == E_BOSS){
            boss_dead = 1; burst(e->x, e->y - 40, 80, 0xFF9AA0A8u, 5.0f); shake = 30;
            for(int y = 2; y <= 11; y++){ if(map[y][170] == 'B' || map[y][170] == 'D') map[y][170] = '.'; if(map[y][189] == 'B') map[y][189] = '.'; if(map[y][203] == 'G') map[y][203] = '.'; }
            e->alive = 0; e->type = E_NONE;
            set_msg("A GAIOLA SE ABRIU!", "VA ATE ISABELE!", 240);
        } else {
            float ex = e->x, ey = e->y; int skel = e->type == E_SKEL; kill_ent(e);
            if(skel){
                skel_active = 0; skel_gate_locked = 0;
                for(int gy = 2; gy <= 11; gy++) if(map[gy][SKEL_GATE_X] == 'D') map[gy][SKEL_GATE_X] = '.';
                add_item(3, ex, ey - 24);
            }             /* o esqueleto sempre dropa a chama roxa */
            if(rnd() % 100 < 28) add_item(1, ex + 14, ey - 20);
        }
    }
}

static void update_ents(void){
    for(int i = 0; i < MAXE; i++){
        Ent *e = &ents[i]; if(!e->type) continue;
        if(!e->alive){
            if(e->type == E_BAT){ e->t++; if(e->t >= 30) e->type = E_NONE; }
            else if(e->type == E_SPIDER){ e->t++; if(e->t >= 36) e->type = E_NONE; }
            continue;
        }
        float dx = P.x - e->x, adx = fabsf(dx);
        e->t++; if(e->hurt > 0) e->hurt--;
        if(e->bar_t > 0) e->bar_t--;
        if(e->trail > e->hp){ if(e->hurt == 0) e->trail -= 0.05f; } else e->trail = (float)e->hp;
        if(adx > 520 && e->type != E_BOSS) continue;
        if(e->type == E_BOSS && !boss_started) continue;
        int g;
        float w, h; ent_box(e, &w, &h);
        if(e->type == E_BAT){
            float tx = e->bx + sinf(e->t * 0.03f) * 60, ty = e->by + sinf(e->t * 0.07f) * 18;
            if(adx < 280 && state == ST_PLAY){ tx = P.x; ty = P.y - 40; }
            e->vx += clampf(tx - e->x, -1, 1) * 0.06f; e->vy += clampf(ty - e->y, -1, 1) * 0.06f;
            e->vx = clampf(e->vx * 0.97f, -1.7f, 1.7f); e->vy = clampf(e->vy * 0.97f, -1.3f, 1.3f);
            e->x += e->vx; e->y += e->vy; e->dir = e->vx >= 0 ? 1 : -1;
            if(box_hits(e->x, e->y, w, h)){ e->x -= e->vx * 2; e->y -= e->vy * 2; e->vx = -e->vx; e->vy = -e->vy; }
        } else if(e->type == E_SPIDER){
            float sp = adx < 200 ? 1.15f : 0.75f;
            if(adx < 200 && state == ST_PLAY) e->dir = dx > 0 ? 1 : -1;
            /* sem ancora: anda de ponta a ponta ate bater na parede ou na borda */
            float nx = e->x + e->dir * (w / 2 + 3);
            int ahead_wall = solid_at((int)(nx / TS), (int)((e->y - 8) / TS));
            int ahead_gap = !solid_at((int)(nx / TS), (int)((e->y + 4) / TS));
            if(ahead_wall || ahead_gap){ e->dir = -e->dir; e->bx = e->x; }
            e->vx = e->dir * sp + (e->hurt > 0 ? e->vx * 0.5f : 0); e->vy += 0.5f; if(e->vy > 10) e->vy = 10;
            move_box(&e->x, &e->y, w, h, &e->vx, &e->vy, &g);
        } else if(e->type == E_WOLF){
            if(e->active > 0) e->active--;
            int chase = adx < 260 && fabsf(P.y - e->y) < 76 && state == ST_PLAY;
            if(chase) e->dir = dx > 0 ? 1 : -1;
            if(e->st > 0){
                e->vx = 0; e->st++;
                if(e->st == 9 && state == ST_PLAY && fabsf(P.y - e->y) < 72 &&
                   ((e->dir > 0 && P.x > e->x && P.x - e->x < 72) ||
                    (e->dir < 0 && P.x < e->x && e->x - P.x < 72)))
                    hurt_player(1, e->x);
                if(e->st > 16){ e->st = 0; e->active = 82; }
            } else {
                if(chase && adx < 66 && e->active == 0){ e->st = 1; e->vx = 0; }
                else {
                    float sp = chase ? 1.35f : 0.72f;
                    float nx = e->x + e->dir * (w / 2 + 3);
                    if(solid_at((int)(nx / TS), (int)((e->y - 10) / TS)) || solid_at((int)(nx / TS), (int)((e->y - h + 4) / TS)) || !solid_at((int)(nx / TS), (int)((e->y + 4) / TS))){ e->dir = -e->dir; e->bx = e->x; sp = 0; }
                    e->vx = e->dir * sp;
                }
            }
            e->vy += 0.5f; if(e->vy > 10) e->vy = 10;
            move_box(&e->x, &e->y, w, h, &e->vx, &e->vy, &g);
        } else if(e->type == E_SKEL){
            int chase = skel_active && adx < 320 && fabsf(P.y - e->y) < 70 && state == ST_PLAY;
            if(!skel_active) e->dir = -1;
            else if(chase) e->dir = dx > 0 ? 1 : -1;
            else if(fabsf(e->x - e->bx) > 70) e->dir = e->x > e->bx ? -1 : 1;
            float sp = !skel_active ? 0 : (chase ? 1.25f : 0.5f);
            /* ataque: st = tempo do golpe (1-14 preparo, 15-26 corte, 27-40 estocada); active = recarga */
            if(e->active > 0) e->active--;
            if(e->st > 0){
                e->st++; sp = 0;
                if(e->hurt > 6){ e->st = 0; e->active = 30; }                       /* levar golpe interrompe */
                else if(e->st > 40){ e->st = 0; e->active = 50; }
                else if(state == ST_PLAY && (e->st == 16 || e->st == 30) && fabsf(P.y - e->y) < 60 && dx * e->dir > -10 && adx < (e->st == 16 ? 80 : 96)) hurt_player(1, e->x);
            } else if(skel_active && state == ST_PLAY && e->active == 0 && adx < 66 && fabsf(P.y - e->y) < 60){
                e->st = 1; e->dir = dx > 0 ? 1 : -1; e->vx = 0;
            }
            float nx = e->x + e->dir * (w / 2 + 3);
            if(solid_at((int)(nx / TS), (int)((e->y - 10) / TS)) || !solid_at((int)(nx / TS), (int)((e->y + 4) / TS))){ e->dir = -e->dir; e->bx = e->x; sp = 0; }
            e->vx = e->dir * sp + (e->hurt > 0 ? e->vx * 0.5f : 0); e->vy += 0.5f; if(e->vy > 10) e->vy = 10;
            move_box(&e->x, &e->y, w, h, &e->vx, &e->vy, &g);
        } else if(e->type == E_BOSS){
            /* Golem: salto entre os lados, queda de impacto, soco frontal e pancada na parede. */
            int rage = e->hp < 12;
            if(e->st == 0){
                e->vx = 0;
                e->dir = dx > 0 ? 1 : -1;
                if(e->t > (rage ? 24 : 38)){
                    e->t = 0;
                    if(adx < 138.0f && (rnd() % 100) < (rage ? 72 : 58)){
                        e->st = 5; e->active = 0; /* prepara soco */
                    } else if((rnd() % 100) < (rage ? 42 : 24)){
                        e->st = 8; e->active = 0; /* corre para a lateral e bate na parede */
                        e->bx = e->x < 188.0f * TS ? 176.5f * TS : 199.0f * TS;
                        e->dir = e->bx > e->x ? 1 : -1;
                    } else {
                        e->st = 1; e->active = 0; /* prepara salto */
                        e->bx = e->x < 188.0f * TS ? 198.0f * TS : 177.5f * TS;
                        e->dir = e->bx > e->x ? 1 : -1;
                    }
                    e->vx = 0; e->vy = 0;
                }
            } else if(e->st == 1){ /* agacha antes de saltar */
                e->vx = 0;
                if(e->t >= (rage ? 10 : 16)){
                    e->st = 3; e->t = 0; e->vy = rage ? -13.0f : -11.8f;
                    e->vx = clampf((e->bx - e->x) / 24.0f, -5.0f, 5.0f);
                }
            } else if(e->st == 3){ /* cruza a arena no ar */
                float remain = e->bx - e->x;
                e->vx = clampf(remain * 0.12f, -5.2f, 5.2f);
            } else if(e->st == 4){ /* cai no chao e cria onda de choque */
                e->vx = 0;
                if(e->t == 1){
                    shake = rage ? 20 : 15;
                    burst(e->x, e->y - 4, 34, 0xFFFF9A42u, 4.8f);
                    burst(e->x - 35, e->y - 3, 16, 0xFF8C8178u, 3.2f);
                    burst(e->x + 35, e->y - 3, 16, 0xFF8C8178u, 3.2f);
                    if(!e->active && state == ST_PLAY && P.ground && fabsf(P.x - e->x) < (rage ? 118 : 96) && fabsf(P.y - e->y) < 82){
                        hurt_player(2, e->x); e->active = 1;
                    }
                }
                if(e->t > (rage ? 20 : 27)){ e->st = 2; e->t = 0; }
            } else if(e->st == 2){ /* recupera da queda */
                e->vx = 0;
                if(e->t > (rage ? 18 : 30)){ e->st = 0; e->t = 0; }
            } else if(e->st == 5){ /* prepara o punho */
                e->vx = 0;
                if(e->t >= (rage ? 8 : 13)){ e->st = 6; e->t = 0; e->active = 0; }
            } else if(e->st == 6){ /* soco frontal: avanço curto e janela de dano */
                e->vx = e->dir * (rage ? 3.0f : 2.2f);
                if(e->t == 5 && !e->active){
                    shake = 9; burst(e->x + e->dir * 48, e->y - 22, 18, 0xFFFFA34A, 3.8f);
                    if(state == ST_PLAY && fabsf(P.y - e->y) < 76 && (P.x - e->x) * e->dir > 0 && fabsf(P.x - e->x) < 112)
                        hurt_player(2, e->x);
                    e->active = 1;
                }
                if(e->t > (rage ? 10 : 13)){ e->st = 7; e->t = 0; e->vx = 0; }
            } else if(e->st == 7){ /* recolhe o braço */
                e->vx = 0;
                if(e->t > 20){ e->st = 0; e->t = 0; }
            } else if(e->st == 8){ /* investida para uma das paredes */
                e->vx = clampf((e->bx - e->x) * 0.18f, -5.0f, 5.0f);
                if(fabsf(e->bx - e->x) < 9.0f || e->t > 38){ e->st = 9; e->t = 0; e->vx = 0; }
            } else if(e->st == 9){ /* punho contra a parede: pedras caem */
                e->vx = 0;
                if(e->t == 1){
                    shake = 18; burst(e->x + e->dir * 34, e->y - 35, 30, 0xFFB7A18A, 4.2f);
                    burst(e->x + e->dir * 55, e->y - 5, 20, 0xFFFFA34A, 3.4f);
                    if(state == ST_PLAY && fabsf(P.x - e->x) < 124 && fabsf(P.y - e->y) < 80)
                        hurt_player(1, e->x);
                }
                if(e->t > 18){ e->st = 10; e->t = 0; }
            } else if(e->st == 10){
                e->vx = 0;
                if(e->t > 26){ e->st = 0; e->t = 0; }
            }
            if(e->st == 1 || e->st == 3){
                e->vy += 0.48f; if(e->vy > 12) e->vy = 12;
                move_box(&e->x, &e->y, w, h, &e->vx, &e->vy, &g);
                if(e->st == 3 && g && e->t > 5){ e->st = 4; e->t = 0; e->vx = 0; e->vy = 0; }
            } else {
                e->vy = 0;
                move_box(&e->x, &e->y, w, h, &e->vx, &e->vy, &g);
            }
        }
        /* contato com o jogador */
        if(state == ST_PLAY && e->type){
            float pw = 18, ph = P.crouch ? 40 : 64;
            if(overlap(P.x - pw / 2, P.y - ph, P.x + pw / 2, P.y, e->x - w / 2, e->y - h, e->x + w / 2, e->y)){
                int d = e->type == E_BOSS ? 2 : 1; if(e->type == E_WOLF && 0) d = 2;
                hurt_player(d, e->x);
            }
        }
    }
    /* golpes do graveto */
    if(P.atk > 0 && state == ST_PLAY && P.atype){
        int el = P.alen - P.atk, t = P.atype;
        int lo = t == 3 ? 6 : 2, hi = t == 3 ? 11 : (t == 4 ? 11 : (t == 5 ? 13 : (t == 10 ? 8 : (t == 11 ? 10 : 6))));
        if(t == 3 && el == 7){ burst(P.x + P.dir * 40, P.y - 4, 10, 0xFF6B5A48u, 3.0f); shake = 6; }
        if(el >= lo && el <= hi){
            float x0, x1, y0 = P.y - 64, y1 = P.y - 6; int dmg = 1, fw = P.dir > 0;
            if(t == 1){ x0 = fw ? P.x - 4 : P.x - 42; x1 = fw ? P.x + 42 : P.x + 4; }
            else if(t == 2){ x0 = fw ? P.x - 12 : P.x - 36; x1 = fw ? P.x + 36 : P.x + 12; }
            else if(t == 3){ x0 = fw ? P.x - 4 : P.x - 54; x1 = fw ? P.x + 54 : P.x + 4; y0 = P.y - 76; y1 = P.y; dmg = 2; }
            else if(t == 4){ x0 = P.x - 50; x1 = P.x + 50; y0 = P.y - 70; y1 = P.y; dmg = 2; }
            else if(t == 5){ x0 = fw ? P.x - 12 : P.x - 36; x1 = fw ? P.x + 36 : P.x + 12; y0 = P.y - 22; y1 = P.y + 32; }
            else if(t == 6){ x0 = fw ? P.x - 8 : P.x - 58; x1 = fw ? P.x + 58 : P.x + 8; y0 = P.y - 62; y1 = P.y - 8; dmg = 2; }
            else if(t == 7){ x0 = fw ? P.x - 18 : P.x - 48; x1 = fw ? P.x + 48 : P.x + 18; y0 = P.y - 76; y1 = P.y - 4; dmg = 2; }
            else if(t == 10){ x0 = fw ? P.x - 6 : P.x - 68; x1 = fw ? P.x + 68 : P.x + 6; y0 = P.y - 58; y1 = P.y - 12; dmg = 2; }
            else if(t == 11){ x0 = fw ? P.x - 12 : P.x - 78; x1 = fw ? P.x + 78 : P.x + 12; y0 = P.y - 82; y1 = P.y + 1; dmg = 3; }
            else if(t == 8){ x0 = fw ? P.x - 4 : P.x - 76; x1 = fw ? P.x + 76 : P.x + 4; y0 = P.y - 48; y1 = P.y - 20; dmg = 3; }
            else { x0 = fw ? P.x - 12 : P.x - 72; x1 = fw ? P.x + 72 : P.x + 12; y0 = P.y - 84; y1 = P.y + 2; dmg = 5; }
            for(int i = 0; i < MAXE; i++){
                Ent *e = &ents[i]; if(!e->type || e->hitid == P.swing) continue;
                float w, h; ent_box(e, &w, &h);
                if(overlap(x0, y0, x1, y1, e->x - w / 2, e->y - h, e->x + w / 2, e->y)){
                    e->hitid = P.swing; float side = e->x >= P.x ? 1.0f : -1.0f; int boss = e->type == E_BOSS;
                    damage_ent(e, dmg);
                    if(P.sword && t >= 6){
                        hud_sword_charge += (t == 9 ? 0.0f : 12.5f);
                        if(hud_sword_charge > 100.0f) hud_sword_charge = 100.0f;
                        burst(e->x, e->y - 22, t == 9 ? 18 : 7, t == 9 ? 0xFFFF3030u : 0xFFD9E6F8u, t == 9 ? 4.0f : 2.2f);
                    }
                    if(e->type && !boss) e->vx = side * (t == 3 ? 6.0f : t == 4 ? 4.0f : (t == 8 || t == 9) ? 5.0f : 2.8f);
                    if(t == 3 || t == 8 || t == 9 || t == 11) shake = t == 9 ? 12 : 8;
                    if(t == 5){ P.vy = -8.0f; P.ground = 0; }
                }
            }
        }
    }
    /* ataque do jogador */
    if(P.atk > 0 && state == ST_PLAY && !P.atype){
        float range = P.sword ? 46 : (P.stick ? 34 : 24); int dmg = P.sword ? 2 : 1;
        float x0 = P.dir > 0 ? P.x : P.x - range - 4, x1 = P.dir > 0 ? P.x + range + 4 : P.x;
        if(P.atk > (P.sword ? 11 : 9) - 8 && P.atk < (P.sword ? 12 : 10)) for(int i = 0; i < MAXE; i++){
            Ent *e = &ents[i]; if(!e->type || e->hitid == P.swing) continue;
            float w, h; ent_box(e, &w, &h);
            if(overlap(x0, P.y - 62, x1, P.y - 8, e->x - w / 2, e->y - h, e->x + w / 2, e->y)){ e->hitid = P.swing; damage_ent(e, dmg); }
        }
    }
}

static void update_items(void){
    for(int i = 0; i < MAXI; i++){
        Item *it = &items[i]; if(!it->kind) continue;
        if(!it->on){ it->vy += 0.4f; it->y += it->vy; if(solid_at((int)(it->x / TS), (int)((it->y + 6) / TS))){ it->y = floorf((it->y + 6) / TS) * TS - 6; it->vy = 0; it->on = 1; } }
        if(it->kind == 3 && it->on && state == ST_PLAY && fabsf(P.x - it->x) < 70 && fabsf((P.y - 30) - it->y) < 70){
            /* passou perto: a chama entra no Arthur */
            state = ST_ABS; st_t = 0; abs_i = i; abs_x0 = it->x; abs_y0 = it->y; it->on = 0;
            P.atk = 0; P.dashing = 0; P.dashrec = 0; P.vx = 0; P.crouch = 0; hint_t = 0; set_msg("", "", 0);
            continue;
        }
        if(it->kind != 3 && state == ST_PLAY && fabsf(P.x - it->x) < 22 && P.y - 20 < it->y + 12 && P.y + 6 > it->y){
            if(it->kind == 1 && P.hp < P.maxhp){ P.hp++; it->kind = 0; burst(it->x, it->y, 10, 0xFFE04060u, 2); }
            else if(it->kind == 2 && (btn_press & B_A) && sword_pickup_t == 0){
                sword_pickup_t = 1; sword_pickup_item = i; P.vx = P.vy = 0; P.dir = (it->x >= P.x) ? 1 : -1;
                P.atk = 0; P.dashing = 0; P.crouch = 0; set_msg("", "", 0);
            }
        }
    }
}

static void update_parts(void){
    update_bones();
    if(corpse.on){ corpse.t++; if(corpse.t == 12){ burst(corpse.x, corpse.y - 4, 10, 0xFF6B5A48u, 2.0f); shake = 5; } }
    for(int i = 0; i < MAXP; i++) if(parts[i].life > 0){
        parts[i].vy += 0.18f; parts[i].x += parts[i].vx; parts[i].y += parts[i].vy; parts[i].life--;
    }
}

/* ---------- cutscene do esqueleto ---------- */
static void end_cut(void){
    state = ST_PLAY; st_t = 0; skel_active = 1; att_t = 0;
    P.atk = 0; P.atkcd = 0; P.stick = 1; P.invul = 30; hint_t = 420;
    set_msg("GRAVETO EQUIPADO!", "X: COMBO   Y: GIRO   NO AR: X MERGULHO", 200);
}
/* linha do tempo (60 fps): 1 acha o esqueleto | 40 cai de medo | 150 ve o graveto | 250 pega
 * | 300 levanta | 376 corre ate o esqueleto | ~46 ataca | volta o controle */
static void update_cut(void){
    Ent *s = 0;
    for(int i = 0; i < MAXE; i++) if(ents[i].type == E_SKEL){ s = &ents[i]; break; }
    cut_t++; P.t++;
    if(P.atk > 0) P.atk--;
    update_parts();
    if(!s){ end_cut(); return; }
    s->t++; s->dir = -1; if(s->hurt > 0) s->hurt--;
    if((btn_press & B_START) && cut_t > 30){ end_cut(); return; }  /* pular a cena */
    if(cut_t == 1){ set_msg("UM ESQUELETO...!", "", 70); shake = 10; }
    if(cut_t >= 40 && cut_t < 64) P.x -= 1.1f;                 /* cambaleia para tras */
    if(cut_t == 64) burst(P.x, P.y, 5, 0xFF6B5A48u, 1.2f);      /* joelhos cedem */
    if(cut_t == 80){ shake = 9; burst(P.x, P.y, 14, 0xFF6B5A48u, 2.6f); }  /* impacto no chao */
    if(cut_t == 84) set_msg("NAO... EU TENHO MEDO!", "", 90);
    if(cut_t == 175) set_msg("O QUE E ISSO NO CHAO...?", "", 70);
    if(cut_t == 250){ set_msg("UM GRAVETO!", "", 60); P.stick = 1; burst(P.x + 36, P.y - 6, 16, 0xFFFFE080u, 2.5f); }
    if(cut_t == 376) set_msg("ISABELE PRECISA DE MIM!", "", 80);
    if(cut_t >= 376 && att_t == 0){
        P.x += 2.4f;
        if(s->x - P.x <= 46){ att_t = 1; P.atk = 12; P.swing++; }
    }
    if(att_t > 0){
        att_t++;
        if(att_t == 6) damage_ent(s, 1);
        if(att_t > 30){ end_cut(); return; }
    }
    float tx = (P.x + s->x) / 2 - SCR_W / 2, ty = P.y - 230;
    camx += (int)((tx - camx) * 0.12f); camy += (int)((ty - camy) * 0.12f);
}

/* ---------- acampamento do comeco ---------- */
#define CAMP_MINX 306      /* o cavaleiro fica sentado a esquerda */
#define CAMP_MAXX 596
#define NPC_TALK_X 352     /* ate aqui da para falar com ele */
typedef struct { int who; const char *a, *b; } Line;   /* who: 0 cavaleiro, 1 Arthur, 2 entrega dos refrigerantes */
static const Line TALK[] = {
    { 0, "FINALMENTE ACORDOU! EU TE ACHEI CAIDO", "NO MEIO DE ALGUNS MONSTROS." },
    { 0, "ENTAO TE TROUXE PARA UM LUGAR MELHOR.", "AQUI VOCE PODE RESPIRAR." },
    { 1, "OBRIGADO... MINHA CABECA AINDA GIRA.", "PRECISO ACHAR A ISABELE..." },
    { 0, "PEGUE ISSO. VAI TE AJUDAR A RECUPERAR", "SUAS FORCAS QUANDO PRECISAR." },
    { 2, "VOCE RECEBEU 3 REFRIGERANTES DOLY!", "" },
    { 1, "OBRIGADO. VOU LEVAR COMIGO.", "" },
    { 0, "PODE CONFIAR. BEBA NA HORA CERTA.", "BOA SORTE LA FORA, AMIGO." },
};
#define TALK_N ((int)(sizeof(TALK) / sizeof(TALK[0])))
static int talk_chars(const Line *l){ return (int)strlen(l->a) + (int)strlen(l->b); }

static void update_camp(const Pad *pad){
    int left = pad->lx < -30 || (pad->btn & B_LEFT), right = pad->lx > 30 || (pad->btn & B_RIGHT);
    int run = (pad->btn & B_RB) || pad->lx > 85 || pad->lx < -85;
    int mv = right - left;
    P.t++;
    float maxs = run ? 4.4f : 2.4f;   /* Arthur aparece em 2x no acampamento */
    if(mv){ P.vx += mv * (P.ground ? 0.5f : 0.3f); P.vx = clampf(P.vx, -maxs, maxs); P.dir = mv; }
    else { P.vx *= P.ground ? 0.72f : 0.97f; if(fabsf(P.vx) < 0.05f) P.vx = 0; }
    if((btn_press & B_A) && P.ground){ P.vy = JUMP_V; P.ground = 0; }
    if(!P.ground){ P.vy += (P.vy < 0 ? GRAV_UP : GRAV_DOWN); P.y += P.vy; if(P.y >= CAMP_FLOOR){ P.y = CAMP_FLOOR; P.vy = 0; P.ground = 1; } }
    P.x += P.vx;
    if(P.x < CAMP_MINX){ P.x = CAMP_MINX; P.vx = 0; }
    if(P.x > CAMP_MAXX){ P.x = CAMP_MAXX; P.vx = 0; }
    if(btn_press & B_X){
        if(P.x < NPC_TALK_X){
            if(camp_talked) set_msg("BOA SORTE LA FORA, AMIGO.", "", 150);
            else { state = ST_TALK; talk_i = 0; talk_t = 0; P.vx = 0; P.dir = -1; set_msg("", "", 0); }
        } else if(fabsf(P.x - DOOR_X) < 28){
            if(camp_talked){ state = ST_FADE; st_t = 0; P.vx = 0; }
            else set_msg("FALE COM O CAVALEIRO ANTES", "", 100);
        }
    }
}
static void update_talk(void){
    P.t++; talk_t++;
    const Line *l = &TALK[talk_i];
    if(l->who == 2 && talk_t == 1){ P.soda = 3; got_soda = 1; burst(P.x, P.y - 70, 30, 0xFF7CE06Au, 3.0f); shake = 3; }
    int total = talk_chars(l);
    if(btn_press & (B_A | B_X)){
        if(l->who != 2 && talk_t / 2 < total) talk_t = total * 2;          /* mostra o texto todo */
        else if(talk_t > 12){
            talk_i++; talk_t = 0;
            if(talk_i >= TALK_N){ state = ST_CAMP; camp_talked = 1; talk_i = 0; set_msg("A PORTA LEVA PARA A CAVERNA", "VA ATE ELA E APERTE X", 200); }
        }
    }
}
/* sai do acampamento: Arthur entra na caverna (comeco da fase) */
static void camp_exit(void){
    in_camp = 0; story_shown = 1;
    spawn_player(6 * TS + 16, 12 * TS, 0);
    P.invul = 30; hint_t = 540; fade_in = 40; camx = 0; camy = 88;
    set_msg("ENCONTRE ISABELE!", "MATE TUDO QUE ESTIVER NO CAMINHO", 220);
}

/* ---------- lobby (tela inicial) ---------- */
typedef struct { float x, y, vx, vy, ph, life; int kind; } TPart;   /* kind 0 poeira na luz, 1 fagulha da lanterna */
static TPart tpar[56];
static void tpar_spawn(TPart *q, int first){
    q->kind = (int)(rnd() % 7) == 0 ? 1 : 0;
    if(q->kind == 0){
        q->y = first ? (float)(rnd() % 300) : (float)(rnd() % 40);
        q->x = 100.0f + (float)(rnd() % 160) + q->y * 0.35f * (float)(rnd() % 100) / 100.0f;
        q->vx = 0.0f; q->vy = 0.05f + (float)(rnd() % 12) / 100.0f; q->life = 400.0f + (float)(rnd() % 300);
    } else {
        q->x = 72.0f + (float)((int)(rnd() % 13) - 6); q->y = 150.0f + (float)((int)(rnd() % 12) - 4);
        q->vx = 0.0f; q->vy = -(0.18f + (float)(rnd() % 25) / 100.0f); q->life = 70.0f + (float)(rnd() % 70);
    }
    q->ph = (float)(rnd() % 628) / 100.0f;
}
static void tpar_step(void){
    if(!title_ready){ for(int i = 0; i < 56; i++) tpar_spawn(&tpar[i], 1); title_ready = 1; }
    for(int i = 0; i < 56; i++){
        TPart *q = &tpar[i];
        q->life -= 1.0f; q->ph += 0.03f;
        q->x += q->vx + sinf(q->ph) * (q->kind ? 0.25f : 0.09f); q->y += q->vy;
        if(q->life <= 0 || q->y > 300 || q->y < 0) tpar_spawn(q, 0);
    }
}
static void title_update(void){
    if(title_msg_t > 0) title_msg_t--;
    if(btn_press & B_DOWN) title_sel = (title_sel + 1) % 4;
    if(btn_press & B_UP) title_sel = (title_sel + 3) % 4;
    if(btn_press & (B_START | B_A)){
        if(title_sel == 0){ state = ST_ONLINE; st_t = 0; online_sel = 0; online_msg_t = 0; }   /* JOGAR: tela Criar Jogo / Entrar no Jogo */
        else if(title_sel == 3) quit_flag = 1;
        else title_msg_t = 120;   /* configuracoes / conquistas: ainda nao existem */
    }
    tpar_step();
}
/* tela depois do JOGAR: Criar Jogo / Entrar no Jogo (B volta ao lobby) */
static void online_update(void){
    tpar_step();
    if(online_msg_t > 0) online_msg_t--;
    if(btn_press & (B_DOWN | B_UP)) online_sel ^= 1;
    if(btn_press & B_B){ state = ST_TITLE; st_t = 0; return; }
    if(btn_press & (B_START | B_A)){
        if(online_sel == 0) start_game();     /* Criar Jogo: comeca a aventura */
        else online_msg_t = 120;              /* Entrar no Jogo: ainda nao existe */
    }
}
int game_wants_quit(void){ return quit_flag; }

/* ---------- loop de atualizacao ---------- */
void game_update(const Pad *pad){
    btn_press = pad->btn & ~prev_btn; prev_btn = pad->btn;
    frame_cnt++;
    if(!paused) hud_tick();
    /* pausa: Start abre o menu (so durante o jogo); o mundo fica congelado ate Continuar */
    if(!paused && (btn_press & B_START) && (state == ST_PLAY || state == ST_CAMP || state == ST_SIT)){ paused = 1; pause_sel = 0; pause_msg_t = 0; return; }
    if(paused){
        if(pause_msg_t > 0) pause_msg_t--;
        if(inventory_open){
            int count = (P.soda > 0) + (P.stick != 0) + (P.sword != 0) + (P.dash != 0);
            if(count <= 0) inventory_sel = 0; else if(inventory_sel >= count) inventory_sel = count - 1;
            if(btn_press & (B_B | B_START)){ inventory_open = 0; }
            else if(count > 0 && (btn_press & (B_LEFT | B_UP))) inventory_sel = (inventory_sel + count - 1) % count;
            else if(count > 0 && (btn_press & (B_RIGHT | B_DOWN))) inventory_sel = (inventory_sel + 1) % count;
            else if((btn_press & B_A) && count > 0){
                int idx = 0, kind = 0;
                if(P.soda > 0){ if(idx == inventory_sel) kind = 1; idx++; }
                if(P.stick){ if(idx == inventory_sel) kind = 2; idx++; }
                if(P.sword){ if(idx == inventory_sel) kind = 3; idx++; }
                if(P.dash){ if(idx == inventory_sel) kind = 4; }
                if(kind == 1){
                    if(P.hp < P.maxhp && P.soda > 0){ P.soda--; P.hp = imin(P.maxhp, P.hp + 2); P.drink = 50; burst(P.x, P.y - 40, 18, 0xFF7CE06Au, 2.8f); }
                }
            }
            return;
        }
        if(btn_press & B_DOWN) pause_sel = (pause_sel + 1) % 4;
        if(btn_press & B_UP) pause_sel = (pause_sel + 3) % 4;
        if(btn_press & (B_START | B_B)) paused = 0;
        else if(btn_press & B_A){
            if(pause_sel == 0) paused = 0;
            else if(pause_sel == 1){ inventory_open = 1; inventory_sel = 0; }
            else if(pause_sel == 2) pause_msg_t = 120;
            else { game_init(); }
        }
        return;
    }
    st_t++;
    if(fade_in > 0) fade_in--;
    if(shake > 0) shake--;
    if(msg_t > 0) msg_t--;

    switch(state){
    case ST_TITLE:
        title_update();
        return;
    case ST_ONLINE:
        online_update();
        return;
    case ST_LIE:
        P.t++; if(!in_camp){ P.vy += 0.5f; { int g; move_box(&P.x, &P.y, 18, 20, &P.vx, &P.vy, &g); } }
        if(st_t == 1) set_msg("ONDE ESTOU...?", "MINHA CABECA... TUDO GIRA...", 105);
        if(st_t == 110) set_msg("NAO LEMBRO DO QUE ACONTECEU...", "", 105);
        if(st_t == 220) set_msg("ISABELE! MINHA ESPOSA ESTA EM PERIGO!", "", 140);
        if(btn_press & (B_A | B_X)){
            if(st_t > 60 && st_t < 220) st_t = 219;          /* pula, mas ainda ve a fala da Isabele */
            else if(st_t > 260) st_t = 9999;
        }
        if(st_t > 370){ state = ST_RISE; st_t = 0; }
        update_parts(); return;
    case ST_RISE:
        P.t++; if(in_camp){ if(st_t > N_LEVANTANDO * 18){ state = ST_CAMP; st_t = 0; set_msg("HA ALGUEM AQUI...", "ANDE ATE O CAVALEIRO E APERTE X", 220); } update_parts(); return; }
        if(st_t > N_LEVANTANDO * 18){ state = ST_PLAY; st_t = 0; hint_t = 540; if(!story_shown){ story_shown = 1; set_msg("ENCONTRE ISABELE!", "MATE TUDO QUE ESTIVER NO CAMINHO", 220); } }
        update_parts(); return;
    case ST_CUT:
        update_cut(); return;
    case ST_BOSS_CUT: {
        boss_cut_t++; P.t++; P.vx = P.vy = 0; P.invul = 999;
        if(boss_gate_progress < 320) boss_gate_progress += 14;
        Ent *golem = 0; for(int i = 0; i < MAXE; i++) if(ents[i].type == E_BOSS){ golem = &ents[i]; break; }
        if(boss_cut_t == 22){ shake = 20; burst(170 * TS + 16, 12 * TS - 5, 34, 0xFF9B9290u, 3.8f); burst(189 * TS + 16, 12 * TS - 5, 34, 0xFF9B9290u, 3.8f); set_msg("AS SAIDAS FORAM SELADAS!", "O GOLEM ESTA SE APROXIMANDO...", 100); }
        if(golem){
            golem->t++; golem->dir = -1; golem->st = boss_cut_t < 78 ? 3 : 0;
            if(boss_cut_t < 72){
                float target = 184.0f * TS + 16.0f;
                if(golem->x > target) golem->x -= 2.8f;
                golem->y = 12 * TS - (boss_cut_t > 30 ? sinf((boss_cut_t - 30) * 0.11f) * 48.0f : 0.0f);
            } else { golem->x = 184.0f * TS + 16.0f; golem->y = 12 * TS; golem->st = 0; }
        }
        if(boss_cut_t == 78){ shake = 16; burst(184 * TS + 16, 12 * TS - 4, 48, 0xFFFF9A42u, 4.6f); set_msg("GOLEM DA CAVERNA!", "A LUTA COMECOU!", 150); }
        if(boss_cut_t >= 112){ state = ST_PLAY; st_t = 0; boss_started = 1; P.invul = 60; hint_t = 240; if(golem){ golem->st = 0; golem->t = 0; } }
        update_parts(); return;
    }
    case ST_CAMP: update_camp(pad); update_parts(); return;
    case ST_TALK: update_talk(); update_parts(); return;
    case ST_FADE: P.t++; if(st_t >= 45) camp_exit(); return;
    case ST_SIT: {
        update_sit(pad); update_ents(); update_parts();
        if(hint_t > 0) hint_t--;
        float tx = P.x - SCR_W / 2 + P.dir * 50, ty = P.y - 230;
        camx += (int)((tx - camx) * 0.12f); camy += (int)((ty - camy) * 0.12f);
        return; }
    case ST_ABS: {   /* a chama voa ate o peito do Arthur e some dentro dele */
        Item *it = &items[abs_i]; float k = st_t / 45.0f; if(k > 1) k = 1;
        float ez = k * k * (3 - 2 * k);
        it->x = abs_x0 + (P.x - abs_x0) * ez; it->y = abs_y0 + ((P.y - 34) - abs_y0) * ez;
        P.t++; P.vy += 0.5f; { int g; move_box(&P.x, &P.y, 18, 64, &P.vx, &P.vy, &g); P.ground = g; }
        if(st_t % 3 == 0) burst(it->x, it->y - 16, 2, 0xFFC8B0FFu, 1.2f);
        if(st_t >= 45){
            it->kind = 0; P.dash = 1; burst(P.x, P.y - 34, 44, 0xFFD8C8FFu, 4.8f); shake = 10;
            state = ST_SKILL; st_t = 0;
        }
        update_parts(); return; }
    case ST_SKILL:   /* tela "Habilidade Desbloqueada!": A (ou START) continua */
        P.t++;
        if(st_t > 25 && (btn_press & (B_A | B_START))){ state = ST_PLAY; st_t = 0; P.invul = 30; }
        return;
    case ST_OVER:
        if(btn_press & (B_A | B_START)){
            /* volta ao ultimo ponto de controle (so levanta, sem repetir a abertura) */
            P.hp = P.maxhp; spawn_player(P.chkx, P.chky, 0); state = ST_RISE; st_t = 0;
            for(int i = 0; i < MAXE; i++) if(ents[i].type == E_BOSS){ ents[i].hp = 28; ents[i].st = 0; ents[i].t = 0; ents[i].x = 187 * TS + 16; ents[i].y = 12 * TS; }
            if(boss_started || boss_cut_t){ boss_started = 0; boss_cut_t = 0; boss_gate_progress = 0; for(int y = 2; y <= 11; y++){ if(map[y][170] == 'B' || map[y][170] == 'D') map[y][170] = '.'; if(map[y][189] == 'B') map[y][189] = '.'; } }
            set_msg("", "", 0);
        }
        update_parts(); return;
    case ST_WIN:
        update_parts(); if(st_t > 240 && (btn_press & (B_START | B_A))) game_init();
        return;
    case ST_DEAD:
        update_player(pad); update_parts(); update_ents();
        if(st_t > 120){ state = ST_OVER; st_t = 0; }
        return;
    default: break;
    }
    /* ST_PLAY */
    update_player(pad);
    if(state != ST_PLAY){ update_parts(); return; }
    fire_fx();
    update_ents(); update_items(); update_parts();
    if(hint_t > 0) hint_t--;
    /* camera */
    float tx = P.x - SCR_W / 2 + P.dir * 50, ty = P.y - 230;
    camx += (int)((tx - camx) * 0.12f); camy += (int)((ty - camy) * 0.12f);
}

/* ---------- desenho ---------- */
static const unsigned char HEART[6] = { 0x36, 0x7F, 0x7F, 0x3E, 0x1C, 0x08 };
static void hud_blit(const HudSpr *m, int x, int y, int clipw){
    for(int j = 0; j < m->h; j++) for(int i = 0; i < m->w && i < clipw; i++){
        u32 p = m->px[j * m->w + i]; if(p) put_px(x + i, y + j, p, 256);
    }
}
/* moldura de galhos (arte 122683): retrato do Arthur + barra vermelha (vida) + barra verde (folego) */
static void draw_life_hud(void){
    const int ox = 8, oy = 6;
    hud_blit(&HUD_FRAME, ox, oy, 9999);
    /* vida */
    int rx = ox + HUD_LAY.rx, ry = oy + HUD_LAY.ry, rw = HUD_RED.w, rh = HUD_RED.h, mh = P.maxhp > 0 ? P.maxhp : 1;
    int hp = P.hp < 0 ? 0 : P.hp, fw = rw * hp / mh, tw = (int)(rw * hud_trail / mh + 0.5f);
    if(tw > fw) rect(rx + fw, ry, tw - fw, rh, 0xFFD8B8A0u);                 /* faixa clara do dano recente */
    hud_blit(&HUD_RED, rx, ry, fw);
    if(hp > 0 && hp * 4 <= mh + 1 && (frame_cnt / 10) % 2)                    /* vida baixa: pisca */
        for(int j = 0; j < rh; j++) for(int i = 0; i < fw; i++) put_px(rx + i, ry + j, 0xFFFF5040u, 70);
    for(int k = 1; k < mh; k++) rect(rx + rw * k / mh, ry, 1, rh, 0xFF0A0A10u);   /* uma divisoria por ponto de vida */
    /* folego */
    int gx = ox + HUD_LAY.gx, gy = oy + HUD_LAY.gy, gw = (int)(HUD_GREEN.w * hud_stam / 100.0f);
    hud_blit(&HUD_GREEN, gx, gy, gw);
    if(hud_stam_lock) for(int j = 0; j < HUD_GREEN.h; j++) for(int i = 0; i < gw; i++) put_px(gx + i, gy + j, 0xFF181818u, 140);
    /* barra de energia vermelha da espada, abaixo do HUD principal; sem bolinha */
    if(P.sword){
        int bx = 52, by = 57, bw = 178, bh = 7;
        rect(bx - 2, by - 2, bw + 4, bh + 4, 0xFF171318u);
        rect(bx - 1, by - 1, bw + 2, bh + 2, 0xFF76543Au);
        rect(bx, by, bw, bh, 0xFF24171Au);
        int fill = (int)(bw * hud_sword_charge / 100.0f);
        if(fill > 0) rect(bx, by, fill, bh, hud_sword_charge >= 100.0f ? 0xFFFF5548u : 0xFFB52227u);
        if(hud_sword_charge >= 100.0f && (frame_cnt / 8) % 2) rect(bx, by, fill, bh, 0x80FFB0A0u);
    }
    /* retrato: cabeca do Arthur dentro do circulo */
    int cx = ox + HUD_LAY.cx, cy = oy + HUD_LAY.cy, r = HUD_LAY.cr - 2;
    const unsigned int *sp = SPR_FRAMES[A_IDLE];
    int hurt = P.hurt > 0 && (frame_cnt / 3) % 2;
    for(int sy = 0; sy < 32; sy++) for(int sx = 14; sx < 48; sx++){
        int dx = sx - 31, dy = sy - 17; if(dx * dx + dy * dy > r * r) continue;
        u32 p = sp[sy * SPR_W + sx]; if(!p) continue;
        put_px(cx + dx, cy + dy, p, hp > 0 ? 256 : 110);
        if(hurt) put_px(cx + dx, cy + dy, 0xFFFF3030u, 120);
    }
}
static void draw_heart(int x, int y, int sc, u32 c){
    for(int j = 0; j < 6; j++) for(int i = 0; i < 7; i++) if(HEART[j] & (1 << (6 - i))) rect(x + i * sc, y + j * sc, sc, sc, c);
}

static int lut_p[300], lut_t[200], lut_ok;
static void build_luts(void){
    for(int k = 0; k < 300; k++){ float d = sqrtf((float)(k << 8)); float b = 1.0f - d / 300.0f; b = b < 0 ? 0 : b; lut_p[k] = (int)(256 * (0.34f + 0.66f * sqrtf(b) * b)); }
    for(int k = 0; k < 200; k++){ float d = sqrtf((float)(k << 8)); float b = 1.0f - d / 210.0f; b = b < 0 ? 0 : b; lut_t[k] = (int)(256 * b * 1.0f); }
    lut_ok = 1;
}

static void draw_background(void){
    int arena_view = (state == ST_BOSS_CUT || boss_started || boss_dead);
    for(int x = 0; x < SCR_W; x++){
        float wx = x + camx * 0.35f;
        int ht = (int)(60 + 34 * sinf(wx * 0.011f) + 22 * sinf(wx * 0.037f + 1.3f)) - (int)(camy * 0.2f);
        int hb = (int)(50 + 30 * sinf(wx * 0.013f + 2.0f) + 18 * sinf(wx * 0.041f)) + (int)(camy * 0.2f);
        int ax = camx + x - 170 * TS;
        for(int y = 0; y < SCR_H; y++){
            u32 px = 0xFF000000u | ((10 + y / 40) << 16) | ((12 + y / 34) << 8) | (20 + y / 24);
            if(y < ht) px = 0xFF0E1018u;
            if(y >= SCR_H - hb) px = 0xFF0B0D14u;
            if(arena_view){
                int ay = camy + y - 82;
                if(ax >= 0 && ax < BOSS_ARENA_BG_W && ay >= 0 && ay < BOSS_ARENA_BG_H){
                    unsigned short v = BOSS_ARENA_BG[ay * BOSS_ARENA_BG_W + ax];
                    unsigned rr = (v >> 11) & 31, gg = (v >> 5) & 63, bb = v & 31;
                    px = 0xFF000000u | ((rr * 255 / 31) << 16) | ((gg * 255 / 63) << 8) | (bb * 255 / 31);
                }
            }
            FB[y * SCR_W + x] = px;
        }
    }
}

static void draw_tile(int tx, int ty, int sx, int sy){
    char c = map[ty][tx];
    if(c == '#' || c == 'D'){
        int var = (int)(hash2(tx, ty) % 4) * 3;
        int up = ty > 0 && !solid_at(tx, ty - 1), dn = !solid_at(tx, ty + 1);
        for(int j = 0; j < TS; j++) for(int i = 0; i < TS; i++){
            int px = sx + i, py = sy + j; if(px < 0 || px >= SCR_W || py < 0 || py >= SCR_H) continue;
            /* Textura rochosa da caverna, amostrada em coordenadas do mundo
               para evitar emendas entre os blocos do piso. */
            int ux = (tx * TS + i) & (CAVE_TEX_W - 1);
            int uy = (ty * TS + j) & (CAVE_TEX_H - 1);
            u32 col = CAVE_TEX[uy * CAVE_TEX_W + ux];
            int n = (int)(hash2(tx * TS + i, ty * TS + j) % 7) - 3;
            col = mix(col, n + var - 3, n + var - 3, n + var - 2);
            if(up && j < 4) col = mix(col, -18 + j * 3, -14 + j * 3, -12 + j * 2);
            if(dn && j > TS - 4) col = mix(col, -25, -24, -22);
            if((i == 0 || j == 0) && !up) col = mix(col, -12, -12, -10);
            if(c == 'D') col = mix(col, 5, 1, -4);
            FB[py * SCR_W + px] = col;
        }
    } else if(c == 'B'){
        /* grade de ferro descendo do teto durante a cutscene do chefe */
        int local = boss_gate_progress - (ty - 2) * TS;
        if(local < 0) local = 0;
        if(local > TS) local = TS;
        if(local > 0){
            rect(sx + 1, sy, TS - 2, 3, 0xFF29252Au);
            for(int gx = 5; gx < TS; gx += 9) rect(sx + gx, sy, 3, local, 0xFF777982u);
            if(local > 8) rect(sx + 1, sy + local - 5, TS - 2, 4, 0xFF45434Au);
            if(local > 22) rect(sx + 1, sy + local - 2, TS - 2, 2, 0xFFB07A38u);
        }
    } else if(c == 'R'){
        /* arco de pedra da passagem de retorno */
        rect(sx + 3, sy + 5, 26, 27, 0xFF17131Au);
        rect(sx + 1, sy + 3, 30, 5, 0xFF62594Fu);
        rect(sx + 1, sy + 3, 5, 29, 0xFF4B433Du);
        rect(sx + 26, sy + 3, 5, 29, 0xFF4B433Du);
        rect(sx + 7, sy + 10, 18, 22, 0xFF08090Eu);
        rect(sx + 9, sy + 12, 14, 18, 0xFF28202Au);
    } else if(c == 'G'){
        for(int i = 4; i < TS; i += 10) rect(sx + i, sy, 4, TS, 0xFF8A8A92u);
        rect(sx, sy + 8, TS, 3, 0xFF6A6A72u); rect(sx, sy + 22, TS, 3, 0xFF6A6A72u);
    } else if(c == 'S'){
        for(int k = 0; k < 4; k++){ int bx = sx + k * 8; for(int j = 0; j < 14; j++){ int w = 8 - j * 8 / 14; rect(bx + 4 - w / 2, sy + TS - 2 - j, w, 1, 0xFFA8B0B8u); } }
        rect(sx, sy + TS - 2, TS, 2, 0xFF3A3A44u);
    }
}

static void draw_world(void){
    int tx0 = camx / TS, tx1 = (camx + SCR_W) / TS + 1, ty0 = camy / TS, ty1 = (camy + SCR_H) / TS + 1;
    for(int ty = imax(ty0, 0); ty <= imin(ty1, MH - 1); ty++)
        for(int tx = imax(tx0, 0); tx <= imin(tx1, MW - 1); tx++) draw_tile(tx, ty, tx * TS - camx, ty * TS - camy);
    /* tochas (cabo + chama) */
    for(int i = 0; i < torch_n; i++){
        int row = map[6][torch_tx[i]] == 'T' ? 6 : 5;
        int sx = torch_tx[i] * TS + 16 - camx, sy = row * TS + 8 - camy;
        if(sx < -20 || sx > SCR_W + 20) continue;
        rect(sx - 2, sy + 8, 4, 14, 0xFF5A3A1Eu);
        int fl = (frame_cnt / 4 + i) % 3;
        rect(sx - 4, sy - 2 + fl, 8, 10, 0xFFE8741Cu); rect(sx - 2, sy - 6 + fl, 4, 8, 0xFFFFC040u);
    }
    /* fogueiras */
    for(int i = 0; i < FIRE_N; i++){
        int sx = FIRE_TX[i] * TS + 16 - camx, sy = 12 * TS - camy; if(sx < -60 || sx > SCR_W + 60) continue;
        int fl = (frame_cnt / 4 + i) % 3, fl2 = (frame_cnt / 3 + i * 2) % 4;
        rect(sx - 15, sy - 5, 30, 5, 0xFF4A4650u); rect(sx - 12, sy - 8, 6, 4, 0xFF5E5A66u); rect(sx + 6, sy - 8, 6, 4, 0xFF5E5A66u); rect(sx - 4, sy - 7, 8, 3, 0xFF3A3640u);
        rect(sx - 12, sy - 11, 24, 5, 0xFF5A3A1Eu); rect(sx - 9, sy - 14, 18, 4, 0xFF6E4A28u); rect(sx - 12, sy - 11, 4, 5, 0xFF3A2410u); rect(sx + 8, sy - 11, 4, 5, 0xFF3A2410u);
        rect(sx - 9, sy - 22 - fl, 18, 10 + fl, 0xFFC8441Cu);
        rect(sx - 7, sy - 30 - fl2, 14, 18 + fl2, 0xFFE8741Cu);
        rect(sx - 4, sy - 38 - fl, 8, 24 + fl, 0xFFFFA830u);
        rect(sx - 2, sy - 32 - fl2, 4, 18, 0xFFFFE070u);
        if(state == ST_PLAY && P.ground && fabsf(P.x - (FIRE_TX[i] * TS + 16)) < 48) text_cx("X: SENTAR", sx, sy - 62, 1, 0xFFFFF0B0u);
        if(state == ST_SIT && st_t > 40 && fabsf(P.x - (FIRE_TX[i] * TS + 16)) < 48 && (frame_cnt / 25) % 2) text_cx("A: LEVANTAR", sx, sy - 62, 1, 0xFFFFF0B0u);
    }
    /* bandeiras de ponto de controle */
    int cpx[2] = { 60, 120 };
    for(int i = 0; i < 2; i++){
        int sx = cpx[i] * TS - camx, sy = 12 * TS - camy; if(sx < -40 || sx > SCR_W + 40) continue;
        rect(sx, sy - 56, 3, 56, 0xFF6A5A4Au);
        rect(sx + 3, sy - 56, 20, 12, checkpoint_n > i ? 0xFF2F9E44u : 0xFF7A3030u);
    }
}

static void draw_enemy(const Ent *e0){
    Ent e = *e0; int sx = (int)e.x - camx, sy = (int)e.y - camy, d = e.dir ? e.dir : 1; float adx = fabsf(P.x - e.x);
    if(sx < -100 || sx > SCR_W + 100) return;
    flash_on = (e.hurt > 0) && ((e.hurt >> 1) & 1);
    if(e.type == E_BAT){
        int f;
        if(!e.alive) f = 18 + (e.t / 5 > 5 ? 5 : e.t / 5);
        else if(adx < 280 && state == ST_PLAY) f = 6 + ((e.t / 4) % 6);
        else if((e.t % 120) < 24) f = 12 + ((e.t / 4) % 6);
        else f = (e.t / 4) % 6;
        img_draw_fit_dir(&BAT_IMG[f], sx, sy - 15, 52, 36, d, 256);
    } else if(e.type == E_SPIDER){
        int f;
        if(!e.alive) f = 24 + (e.t / 6 > 5 ? 5 : e.t / 6);
        else if(e.hurt > 0) f = 18 + ((e.t / 2) % 6);
        else if(adx < 200 && state == ST_PLAY) f = 6 + ((e.t / 4) % 6);
        else if(adx < 280 && state == ST_PLAY) f = 12 + ((e.t / 4) % 6);
        else f = (e.t / 6) % 6;
        img_draw_fit_dir(&SPIDER_IMG[f], sx, sy - 20, 48, 36, d, 256);
    } else if(e.type == E_WOLF){
        int f;
        if(e.hurt > 0) f = 0;
        else if(e.st > 0) f = (e.st - 1) < 16 ? (e.st - 1) : 15;
        else f = (e.t / 7) % 16;
        const Img *im = e.st > 0 ? &WOLF_ATTACK_IMG[f] : &WOLF_WALK_IMG[f];
        img_draw_fit_dir(im, sx, sy - 44, 82, 88, d, 256);
    } else if(e.type == E_SKEL){
        int f;
        if(e.hurt > 0) f = SK_HURT;
        else if(e.st > 0) f = e.st <= 14 ? SK_ATK : (e.st <= 26 ? SK_ATK + 1 : SK_ATK + 2);
        else if(skel_active && fabsf(e.vx) > 0.2f) f = SK_WALK + (e.t / 8) % SK_N_WALK;
        else f = SK_IDLE + (e.t / 16) % SK_N_IDLE;
        if(f == SK_HURT) img_draw(&SK_IMG[f], sx, sy, d, 256); else skel_draw(f, sx, sy, d, e.t, e.vx);
    } else if(e.type == E_BOSS){
        const Img *im = &GOLEM_IDLE_IMG[(e.t / 9) % 7];
        if(e.st == 1 || e.st == 5) {
            im = &GOLEM_ATTACK_IMG[(e.t / 5) % 2];
        } else if(e.st == 3 || e.st == 8) {
            im = &GOLEM_JUMP_IMG[(e.t / 4) % 5];
        } else if(e.st == 4 || e.st == 9) {
            im = &GOLEM_ATTACK_IMG[2 + ((e.t / 4) % 4)];
        } else if(e.st == 6) {
            im = &GOLEM_ATTACK_IMG[2 + ((e.t / 3) % 3)];
        } else if(e.st == 7 || e.st == 10) {
            im = &GOLEM_ATTACK_IMG[4 + ((e.t / 6) % 2)];
        } else if(e.st == 2) {
            im = &GOLEM_IDLE_IMG[5 + ((e.t / 9) % 2)];
        }
        img_draw_fit_dir(im, sx, sy - 47, 112, 112, d, 256);
        if((e.st == 1 || e.st == 5 || e.st == 8) && (e.t & 4))
            rect(sx - 42, sy - 102, 84, 3, 0xFFFF9A42u);
    }
    flash_on = 0;
}

static void draw_isabele(void){
    int sx = 206 * TS - camx, sy = 12 * TS - camy;
    if(sx < -60 || sx > SCR_W + 60) return;
    int bob = (frame_cnt / 20) % 2;
    rect(sx - 12, sy - 34, 24, 34, 0xFFC04878u); rect(sx - 8, sy - 34, 16, 10, 0xFFD8688Cu);
    disc(sx, sy - 44 + bob, 9, 0xFFE8B898u);
    rect(sx - 11, sy - 56 + bob, 22, 9, 0xFF4A2A18u); rect(sx - 12, sy - 52 + bob, 5, 26, 0xFF4A2A18u); rect(sx + 7, sy - 52 + bob, 5, 26, 0xFF4A2A18u);
    rect(sx - 4, sy - 45 + bob, 2, 2, 0xFF202020u); rect(sx + 2, sy - 45 + bob, 2, 2, 0xFF202020u);
    rect(sx - 8, sy - 22, 4, 22, 0xFFE8B898u); rect(sx + 4, sy - 22, 4, 22, 0xFFE8B898u); rect(sx - 8, sy, 4, 0, 0);
    if(boss_dead) draw_heart(sx - 10, sy - 80 - bob * 2, 3, 0xFFE03050u);
}

/* barra de vida moderna em cima do inimigo: contorno arredondado, gradiente por faixa de vida,
 * faixa branca que escorre atras do dano e divisorias quando a vida e pequena */
static void bar_pill(int x, int y, int w, int h, u32 c){ rect(x + 1, y, w - 2, h, c); rect(x, y + 1, w, h - 2, c); }
static void draw_enemy_bars(void){
    for(int i = 0; i < MAXE; i++){
        const Ent *e = &ents[i];
        if(!e->type || e->type == E_BOSS || e->mhp <= 0) continue;
        if(!(e->bar_t > 0 || (e->type == E_SKEL && skel_active))) continue;
        int w, top;
        switch(e->type){ case E_BAT: w = 26; top = 32; break; case E_SPIDER: w = 32; top = 26; break; case E_WOLF: w = 44; top = 94; break; case E_SKEL: w = 44; top = 88; break; default: w = 36; top = 78; }
        int sx = (int)e->x - camx, sy = (int)e->y - camy - top;
        if(sx < -60 || sx > SCR_W + 60) continue;
        int x = sx - w / 2, h = 5;
        float r = clampf((float)e->hp / e->mhp, 0, 1), rt = clampf(e->trail / e->mhp, 0, 1);
        int fw = (int)(r * (w - 2) + 0.5f), tw = (int)(rt * (w - 2) + 0.5f);
        u32 col = r > 0.5f ? 0xFF3CD070u : (r > 0.25f ? 0xFFF0B030u : 0xFFE8403Cu);
        bar_pill(x - 1, sy - 1, w + 2, h + 2, 0xFF0A0A10u);
        bar_pill(x, sy, w, h, 0xFF2A2630u);
        if(tw > fw) rect(x + 1 + fw, sy + 1, tw - fw, h - 2, 0xFFF4F0E8u);
        if(fw > 0){ rect(x + 1, sy + 1, fw, h - 2, col); rect(x + 1, sy + 1, fw, 1, mix(col, 60, 60, 60)); }
        if(e->mhp > 1 && e->mhp <= 6) for(int k = 1; k < e->mhp; k++) rect(x + 1 + (w - 2) * k / e->mhp, sy + 1, 1, h - 2, 0xFF0A0A10u);
    }
}

/* quadro do Arthur durante a cutscene do esqueleto */
/* queda de medo: treme, cambaleia para tras, os joelhos cedem, apoia as maos e desaba no chao (t=80) */
static int cut_frame(void){
    if(cut_t < 30) return A_IDLE + (P.t / 14) % N_IDLE;
    if(cut_t < 38) return A_DANO;
    if(cut_t < 46) return A_DANO + 1;
    if(cut_t < 54) return A_DANO + 2;
    if(cut_t < 64) return A_DANO + 3;
    if(cut_t < 72) return A_AGACHAR;
    if(cut_t < 80) return A_LEVANTANDO;
    if(cut_t < 300) return A_DANO + 4;
    if(cut_t < 300 + N_LEVANTANDO * 18) return A_LEVANTANDO + imin((cut_t - 300) / 18, N_LEVANTANDO - 1);
    if(P.atk > 0) return A_CORRER + 2 + ((14 - P.atk) / 5) % 2;
    return A_CORRER + (P.t / 4) % N_CORRER;
}

/* efeito visual dos golpes do graveto: o graveto gira em arco com rastro */
__attribute__((unused)) static void thick_line(int x0, int y0, int x1, int y1, u32 c){ line(x0, y0, x1, y1, c); line(x0, y0 + 1, x1, y1 + 1, c); line(x0 + 1, y0, x1 + 1, y1, c); }
static float atk_angle(int t, int el){
    float p;
    switch(t){
    case 1: p = clampf(el / 7.0f, 0, 1); return (-75 + 120 * p) * 0.017453f;
    case 2: p = clampf(el / 6.0f, 0, 1); return (55 - 125 * p) * 0.017453f;
    case 3: if(el < 6){ p = clampf(el / 5.0f, 0, 1); return (-110 - 45 * p) * 0.017453f; }
            p = clampf((el - 6) / 5.0f, 0, 1); return (-155 + 230 * p) * 0.017453f;
    case 4: return el * (600.0f / P.alen) * 0.017453f;
    default: return 75 * 0.017453f;
    }
}
static void draw_stick_fx(void){
    int cx = (int)P.x - camx, cy = (int)P.y - camy - 36, d = P.dir ? P.dir : 1, el = P.alen - P.atk;
    static const int trail_a[3] = { 190, 90, 40 };
    for(int k = 2; k >= 0; k--){
        int e2 = el - k * 2; if(e2 < 0) continue;
        float a = atk_angle(P.atype, e2), c = cosf(a) * d, s = sinf(a);
        /* meia-lua do corte, atras do graveto */
        float amul = P.atype == 3 ? 1.0f : 0.75f;
        img_rot(&ARC_IMG, cx + (int)(c * 30), cy + (int)(s * 30), c, s, (int)(trail_a[k] * amul));
        if(k == 0){
            /* graveto: cabo perto de Arthur, ponta apontando na direcao do golpe */
            img_rot(&STK_IMG[0], cx + (int)(c * 6), cy + (int)(s * 6), -s, c, 256);
        }
    }
}
/* efeitos próprios da espada: cortes claros, investida e especial vermelho */
static void draw_sword_attack_fx(void){
    int cx = (int)P.x - camx, cy = (int)P.y - camy - 36, d = P.dir ? P.dir : 1;
    int el = P.alen - P.atk, t = P.atype;
    if(t == 8){
        for(int k = 0; k < 5; k++)
            line(cx + d * (8 + k * 4), cy - 5 + k * 2, cx + d * (78 - k * 5), cy - 5 + k * 2, k ? 0xFFB9CDE8u : 0xFFFFFFFFu);
    } else if(t == 9){
        for(int k = 0; k < 6; k++){
            int yy = cy - 48 + k * 8 + (el / 2);
            line(cx - d * (16 + k * 2), yy, cx + d * (78 - k * 3), yy - 34 + k * 3, k < 2 ? 0xFFFFD8B0u : 0xFFFF3038u);
        }
    } else {
        float progress = clampf((float)el / (float)(P.alen ? P.alen : 1), 0.0f, 1.0f);
        float a0, a1;
        if(t == 6){ a0 = -1.25f; a1 = 0.70f; }
        else if(t == 7){ a0 = 0.95f; a1 = -1.15f; }
        else if(t == 10){ a0 = -1.75f; a1 = 0.05f; }
        else { a0 = -2.15f; a1 = 0.85f; }
        float angle = a0 + (a1 - a0) * progress;
        for(int k = 0; k < 3; k++){
            float radius = 38.0f + k * 7.0f;
            int px = cx + d * (int)(cosf(angle) * radius);
            int py = cy + (int)(sinf(angle) * radius);
            int qx = cx + d * (int)(cosf(angle - 0.16f) * radius);
            int qy = cy + (int)(sinf(angle - 0.16f) * radius);
            line(px, py, qx, qy, k == 0 ? 0xFFFFFFFFu : (k == 1 ? 0xFFD9E8FFu : 0xFF8DA8D0u));
        }
        line(cx + d * 8, cy - 5, cx + d * 56, cy + (int)(sinf(angle) * 24), 0xFFEAF3FFu);
    }
}

/* tremor de medo, quique do impacto e respiracao ofegante de Arthur caido */
static void cut_offset(int *dx, int *dy){
    *dx = *dy = 0;
    if(cut_t >= 5 && cut_t < 64) *dx = ((cut_t / 3) % 2) * 2 - 1;
    if(cut_t >= 80 && cut_t < 88) *dy = -(int)(5 * sinf((cut_t - 80) * 0.39f));
    if(cut_t >= 88 && cut_t < 220) *dx = ((cut_t / 3) % 2) * (cut_t < 170 ? 1 : 0);
    if(cut_t >= 88 && cut_t < 296) *dy = ((cut_t / 16) % 2) ? -1 : 0;
}

static void draw_player(void){
    int sx = (int)P.x - camx - SPR_W / 2, sy = (int)P.y - camy - SPR_H;
    int f;
    if(state == ST_TITLE || state == ST_ONLINE) return;
    if(sword_pickup_t > 0){
        f = A_LEVANTANDO + imin((sword_pickup_t / 16), N_LEVANTANDO - 1);
        if(P.invul > 0 && state == ST_PLAY && (P.invul / 4) % 2) return;
        blit_cloth(f, sx, sy, P.dir ? P.dir : 1, 1, 0, 0);
        return;
    }
    if(state == ST_CUT){ int dx, dy; cut_offset(&dx, &dy); sx += dx; sy += dy; }
    if(state == ST_CUT) f = cut_frame();
    else if(state == ST_LIE || state == ST_DEAD || state == ST_OVER) f = A_DANO + 4;
    else if(state == ST_RISE) f = A_LEVANTANDO + imin(st_t / 18, N_LEVANTANDO - 1);
    else if(state == ST_SIT) f = A_AGACHAR + 1;   /* sentado ao lado da fogueira */
    else if(P.hurt > 0) f = A_DANO + imin((28 - P.hurt) / 7, 3);
    else if(P.atk > 0) f = A_CORRER + 2 + ((14 - P.atk) / 5) % 2;
    else if(!P.ground){ f = P.vy < -6 ? A_PULAR + 1 : P.vy < -2 ? A_PULAR + 2 : P.vy < 2 ? A_PULAR + 3 : A_PULAR + 4; }
    else if(P.land > 0) f = A_PULAR;
    else if(P.crouch > 0){ f = P.crouch < 5 ? A_AGACHAR : (fabsf(P.vx) > 0.3f ? A_AGACHAR + 1 + (P.t / 10) % 2 : A_AGACHAR + 1); }
    else if(fabsf(P.vx) > 2.0f) f = A_CORRER + (P.t / 4) % N_CORRER;
    else if(fabsf(P.vx) > 0.2f) f = A_ANDAR + (P.t / 7) % N_ANDAR;
    else f = A_IDLE + (P.t / 14) % N_IDLE;
    if(P.invul > 0 && state == ST_PLAY && (P.invul / 4) % 2) return;
    int dimg = -1;   /* quadro do dash (arte nova); as linhas de velocidade e a poeira ja vem no desenho */
    if(state == ST_PLAY){
        if(P.dashing > 0) dimg = P.dashing >= 9 ? DASH_START : (P.dashing >= 3 ? DASH_RUN : DASH_BRAKE);
        else if(P.dashrec > 0 && P.ground && P.atk == 0) dimg = DASH_PREP;
    }
    if(dimg >= 0) img_draw(&DASH_IMG[dimg], (int)P.x - camx, (int)P.y - camy, P.dir ? P.dir : 1, 256);
    else if(f < A_DANO) blit_cloth(f, sx, sy, P.dir ? P.dir : 1, 1, P.vx, P.vy);
    else blit(f, sx, sy, P.dir ? P.dir : 1, 1);
    if(P.drink > 0 && state == ST_PLAY){   /* garrafa sobe sobre a cabeca, com um coracao */
        int t = 50 - P.drink, bx = (int)P.x - camx + (P.dir ? P.dir : 1) * 4, by = (int)P.y - camy - 54 - t / 2;
        int am = P.drink < 18 ? P.drink * 14 : 256;
        img_draw(&DOLY_SM, bx, by, 1, am);
        if(am > 100) draw_heart(bx + 8, by - 24, 2, 0xFFFF4060u);
    }
    /* arco do golpe */
    if(P.atk > 0 && P.atype && state == ST_PLAY){
        if(P.atype <= 5) draw_stick_fx(); else draw_sword_attack_fx();
    }
    if(P.atk > 0 && !P.atype && (state == ST_PLAY || state == ST_CUT)){
        int len = P.sword ? 46 : 22, ph = 14 - P.atk; if(!P.sword) ph = 12 - P.atk;
        int cx = (int)P.x - camx, cy = (int)P.y - camy - 36, d = P.dir;
        if(P.sword){
            for(int k = 0; k < 4; k++){ int a = ph * 3 + k * 2; rectd(cx, cy - 22 + a * 2 + k, 8 + k * 8, 10, 3, d, k == 3 ? 0xFFFFFFFFu : 0xFFB8C8E0u); }
            rectd(cx, cy - 8 + ph, 12, len - 12, 4, d, 0xFFE0E8F4u); rectd(cx, cy - 10 + ph, 8, 6, 8, d, 0xFF8A6A32u);
        } else if(P.stick){
            rectd(cx, cy - 10 + ph, 10, 30, 4, d, 0xFF8A6A3Au);
            rectd(cx, cy - 10 + ph, 34, 6, 4, d, 0xFFB08A4Au);
            rectd(cx, cy - 15 + ph, 22, 3, 6, d, 0xFF6A4A24u);
        } else {
            rectd(cx, cy - 6, 12, len - 8 + ph, 8, d, 0xFFE8B898u);
        }
    }
}

static void draw_lighting(void){
    if(!lut_ok) build_luts();
    int px = (int)P.x - camx, py = (int)P.y - camy - 40;
    int tl[TORCHES_MAX + 4], tsx[TORCHES_MAX + 4], tsy[TORCHES_MAX + 4], tn = 0;
    for(int i = 0; i < torch_n; i++){
        int sx = torch_tx[i] * TS + 16 - camx; int row = map[6][torch_tx[i]] == 'T' ? 6 : 5;
        if(sx > -200 && sx < SCR_W + 200){ tsx[tn] = sx; tsy[tn] = row * TS + 10 - camy; tl[tn] = 170 + (int)(frnd() * 0) + ((frame_cnt / 5 + i) % 3) * 14; tn++; }
    }
    for(int i = 0; i < FIRE_N; i++){   /* a fogueira ilumina em volta */
        int sx = FIRE_TX[i] * TS + 16 - camx;
        if(sx > -200 && sx < SCR_W + 200){ tsx[tn] = sx; tsy[tn] = 12 * TS - 22 - camy; tl[tn] = 210 + ((frame_cnt / 4 + i) % 3) * 14; tn++; }
    }
    for(int y = 0; y < SCR_H; y++){
        int dyp = (y - py) * (y - py);
        for(int x = 0; x < SCR_W; x++){
            int dxp = x - px, k = (dxp * dxp + dyp) >> 8; int b = lut_p[k < 299 ? k : 299];
            for(int t = 0; t < tn; t++){
                int dx = x - tsx[t], dy = y - tsy[t]; int kk = (dx * dx + dy * dy) >> 8;
                if(kk < 199){ int bt = lut_t[kk] * tl[t] / 184; if(bt > b) b = bt; }
            }
            if(b > 256) b = 256;   /* sem estourar o canal de cor */
            u32 c = FB[y * SCR_W + x];
            u32 r = (((c >> 16) & 255) * b) >> 8, g = (((c >> 8) & 255) * b) >> 8, bl = ((c & 255) * b) >> 8;
            /* luz quente perto de tochas */
            FB[y * SCR_W + x] = 0xFF000000u | (r << 16) | (g << 8) | bl;
        }
    }
}

static void draw_hud(void){
    draw_life_hud();
    text_shadow(P.sword ? "ESPADA" : (P.stick ? "GRAVETO" : "SEM ARMAS"), 12, 58, 1, P.sword ? 0xFFE8E8F0u : (P.stick ? 0xFFC8A870u : 0xFF9A8A7Au));
    if(P.sword){
        text_shadow(hud_sword_charge >= 100.0f ? "Y: ESPECIAL PRONTO" : "X: CORTES   LT: INVESTIDA   B: CURAR", 12, 68, 1,
                    hud_sword_charge >= 100.0f ? 0xFFFF7060u : 0xFFE8D8A0u);
    } else if(P.stick){
        int ready = P.spincd == 0;
        text_shadow("Y: GIRO", 12, 70, 1, ready ? 0xFFE8D8A0u : 0xFF7A7A80u);
        rect(12, 82, 42, 5, 0xFF0A0A10u); rect(13, 83, 40, 3, 0xFF2A2630u);
        rect(13, 83, 40 * (SPIN_CD - P.spincd) / SPIN_CD, 3, ready ? 0xFFF0C040u : 0xFF8A7A50u);
    }
    char buf[32]; int k = P.kills, n = 0; buf[n++] = 'A'; buf[n++] = 'B'; buf[n++] = 'A'; buf[n++] = 'T'; buf[n++] = 'E'; buf[n++] = 'S'; buf[n++] = ':'; buf[n++] = ' ';
    char dg[8]; int m = 0; if(k == 0) dg[m++] = '0'; while(k > 0){ dg[m++] = '0' + k % 10; k /= 10; } while(m > 0) buf[n++] = dg[--m]; buf[n] = 0;
    text_shadow(buf, SCR_W - text_w(buf, 1) - 12, 12, 1, 0xFFC8C8D0u);
    /* barra do chefe */
    if(boss_started && !boss_dead) for(int i = 0; i < MAXE; i++) if(ents[i].type == E_BOSS){
        int w = 280 * ents[i].hp / 28; rect(SCR_W / 2 - 142, 28, 284, 14, 0xFF000000u); rect(SCR_W / 2 - 140, 30, 280, 10, 0xFF3A1A1Au); rect(SCR_W / 2 - 140, 30, w, 10, 0xFFC02828u);
        text_c("GOLEM DA CAVERNA", 46, 1, 0xFFFFB070u);
    }
    if(hint_t > 0 && state == ST_PLAY){
        const char *h = P.sword ? "X: CORTES   LT: INVESTIDA   Y: ESPECIAL   B: CURAR   A: PULAR"
                         : (P.stick ? "X: COMBO X-X-X   Y: GIRO   NO AR + X: MERGULHO   B: CURAR   A: PULAR   RB: CORRER"
                                    : "ANALOGICO: MOVER   A: PULAR   X: ATACAR   B: CURAR   BAIXO: AGACHAR   RB: CORRER");
        rect((SCR_W - text_w(h, 1)) / 2 - 8, SCR_H - 28, text_w(h, 1) + 16, 20, 0xAA000000u); text_c(h, SCR_H - 22, 1, 0xFFE8D8A0u);
    }
    if(msg_t > 0 && msg1 && msg1[0]){
        int w = imax(text_w(msg1, 2), msg2 ? text_w(msg2, 1) * 2 : 0) + 24, h = (msg2 && msg2[0]) ? 58 : 38, x = (SCR_W - w) / 2, y = SCR_H - 100;
        if(state == ST_LIE) y = SCR_H - 110;
        if(in_camp) y = 44;   /* no acampamento a caixa fica no alto, para nao cobrir o Arthur */
        rect(x, y, w, h, 0xFF000000u); rect(x + 2, y + 2, w - 4, h - 4, 0xFF181418u);
        text_c(msg1, y + 12, 2, 0xFFF0E0B0u); if(msg2 && msg2[0]) text_c(msg2, y + 36, 1, 0xFFC0B090u);
    }
}

/* tontura de quando Arthur acorda: a imagem ondula e vai se firmando */
static void dizzy(void){
    static u32 row[SCR_W];
    int amp = state == ST_LIE ? (st_t < 220 ? 7 : 5) : 4 - st_t * 3 / (N_LEVANTANDO * 18);
    if(amp < 1) return;
    for(int y = 0; y < SCR_H; y++){
        int off = (int)(sinf(y * 0.05f + frame_cnt * 0.15f) * amp);
        if(!off) continue;
        u32 *r = FB + y * SCR_W;
        memcpy(row, r, sizeof(row));
        for(int x = 0; x < SCR_W; x++){ int s = x - off; r[x] = row[s < 0 ? 0 : (s >= SCR_W ? SCR_W - 1 : s)]; }
    }
}

static void shade(int a){   /* escurece a tela: a = 0..255 */
    for(int n = 0; n < SCR_W * SCR_H; n++){ u32 c = FB[n]; FB[n] = 0xFF000000u | ((((c >> 16) & 255) * (255 - a) >> 8) << 16) | ((((c >> 8) & 255) * (255 - a) >> 8) << 8) | (((c & 255) * (255 - a)) >> 8); }
}
/* ---------- lobby: arte 122700 com plantas, correntes e lanterna balancando ---------- */
#define S6(v) ((int)((v) * 0.38278f))
typedef struct { int x0, x1, y0, y1, hang; float amp, sp, ph; } TZone;   /* hang: 0 planta (ponta solta em cima), 1 pendurado (preso em cima) */
static const TZone TZ[] = {
    { S6(150),  S6(240),  S6(675), S6(795), 0, 1.7f, 0.050f, 0.0f },   /* samambaias a esquerda */
    { S6(268),  S6(375),  S6(688), S6(795), 0, 1.9f, 0.047f, 1.3f },   /* samambaia ao lado do Arthur */
    { S6(605),  S6(682),  S6(828), S6(890), 0, 1.5f, 0.055f, 2.1f },   /* planta embaixo no centro */
    { S6(1262), S6(1352), S6(880), S6(936), 0, 1.4f, 0.050f, 0.7f },   /* planta embaixo a direita */
    { S6(1415), S6(1615), 0,       S6(450), 1, 2.4f, 0.028f, 0.5f },   /* corrente grande */
    { S6(1335), S6(1390), S6(650), S6(790), 1, 1.3f, 0.035f, 1.9f },   /* corrente do pilar */
    { S6(150),  S6(232),  S6(285), S6(445), 1, 1.5f, 0.040f, 0.2f },   /* lanterna balancando */
};
static void add_px(int x, int y, int r, int g, int b){
    if(x < 0 || x >= SCR_W || y < 0 || y >= SCR_H) return;
    u32 d = FB[y * SCR_W + x];
    int R = imin(255, (int)((d >> 16) & 255) + r), G = imin(255, (int)((d >> 8) & 255) + g), B = imin(255, (int)(d & 255) + b);
    FB[y * SCR_W + x] = 0xFF000000u | (R << 16) | (G << 8) | B;
}
static void add_layer(const TLayer *L, int dx, int dy, int mul){   /* camada aditiva; mul 0..256 */
    for(int j = 0; j < L->h; j++) for(int i = 0; i < L->w; i++){
        u32 p = L->px[j * L->w + i]; if(!p) continue;
        add_px(L->x + i + dx, L->y + j + dy, (int)(((p >> 16) & 255) * mul >> 8), (int)(((p >> 8) & 255) * mul >> 8), (int)((p & 255) * mul >> 8));
    }
}
static void draw_title(void){
    float ft = (float)frame_cnt, gust = 1.0f + 0.45f * sinf(ft * 0.017f) + 0.2f * sinf(ft * 0.041f);
    memcpy(FB, TITLE_BG, sizeof(u32) * SCR_W * SCR_H);
    /* vento: plantas, correntes e lanterna (deslocamento por linha, com pontas livres) */
    for(int z = 0; z < (int)(sizeof(TZ) / sizeof(TZ[0])); z++){
        const TZone *q = &TZ[z]; float hgt = (float)(q->y1 - q->y0);
        for(int y = q->y0; y < q->y1; y++){
            float t = (y - q->y0) / hgt, w, fy;
            if(q->hang){ w = powf(t, 1.3f); fy = cl01((q->y1 - 1 - y) / 4.0f); }
            else { w = powf(1.0f - t, 1.5f); fy = cl01((y - q->y0) / 4.0f); }
            float sw = (sinf(ft * q->sp + q->ph + y * 0.09f) * 0.7f + sinf(ft * q->sp * 2.3f + q->ph * 1.7f + y * 0.05f) * 0.3f) * gust;
            for(int x = q->x0; x < q->x1; x++){
                float fe = cl01((float)imin(x - q->x0, q->x1 - 1 - x) / 6.0f);
                float sx = x - q->amp * w * fy * fe * sw;
                int i0 = (int)floorf(sx); float fr = sx - i0; if(i0 < 0) i0 = 0; if(i0 > SCR_W - 2) i0 = SCR_W - 2;
                u32 a = TITLE_BG[y * SCR_W + i0], b = TITLE_BG[y * SCR_W + i0 + 1];
                int r = (int)(((a >> 16) & 255) * (1 - fr) + ((b >> 16) & 255) * fr), g = (int)(((a >> 8) & 255) * (1 - fr) + ((b >> 8) & 255) * fr), bl = (int)((a & 255) * (1 - fr) + (b & 255) * fr);
                FB[y * SCR_W + x] = 0xFF000000u | (r << 16) | (g << 8) | bl;
            }
        }
    }
    /* luz da lanterna tremulando */
    { float fl = 0.72f + 0.2f * sinf(ft * 0.21f) * sinf(ft * 0.13f) + 0.08f * (float)((frame_cnt / 5) % 3);
      int cx = 72 + (int)(sinf(ft * 0.04f + 0.2f) * 1.2f), cy = 150, R = 48;
      for(int y = cy - R; y < cy + R; y++) for(int x = cx - R; x < cx + R; x++){
          int dx = x - cx, dy = y - cy, d2 = dx * dx + dy * dy; if(d2 >= R * R) continue;
          float k = 1.0f - sqrtf((float)d2) / R; k *= k * fl * 46.0f;
          add_px(x, y, (int)k, (int)(k * 0.58f), (int)(k * 0.2f)); } }
    /* menu: destaque na opcao escolhida (brilho pulsando) + textos */
    { int mul = 215 + (int)(40 * sinf(ft * 0.06f)); int dy = TL_TN1.y - TL_TN0.y;
      add_layer(&TL_HL, 0, dy * title_sel, mul);
      static const TLayer *TNs[4] = { &TL_TN0, &TL_TN1, &TL_TN2, &TL_TN3 }, *TSs[4] = { &TL_TS0, &TL_TS1, &TL_TS2, &TL_TS3 };
      for(int k = 0; k < 4; k++){
          if(k == title_sel) add_layer(TSs[k], 0, 0, 256);
          else add_layer(TNs[k], 0, 0, 256);
      } }
    /* poeira na luz e fagulhas */
    for(int i = 0; i < 56; i++){
        const TPart *q = &tpar[i]; float tw = 0.5f + 0.5f * sinf(q->ph * 2.0f + i);
        if(q->kind == 0){ int a = (int)(30 + 55 * tw); add_px((int)q->x, (int)q->y, a, a - 4, a - 12); if(i % 4 == 0) add_px((int)q->x + 1, (int)q->y, a / 2, a / 2, a / 3); }
        else { int a = (int)(160 * cl01(q->life / 40.0f)); add_px((int)q->x, (int)q->y, a, a * 2 / 3, a / 5); }
    }
    if(title_msg_t > 0) text_cx("EM BREVE", 400, 296, 1, 0xFFC8B088u);
    text_cx("D-PAD: ESCOLHER   A: CONFIRMAR", 400, 342, 1, 0xFF8A8478u);
}
static void draw_online(void){   /* arte 122703: caverna com os botoes Criar Jogo / Entrar no Jogo */
    float ft = (float)frame_cnt;
    memcpy(FB, ONLINE_BG, sizeof(u32) * SCR_W * SCR_H);
    /* botao escolhido: moldura dourada pulsando */
    { const unsigned int *S = online_sel ? ONLINE_S1 : ONLINE_S0; int k = 224 + (int)(40 * sinf(ft * 0.06f));   /* k/256 = forca do brilho */
      for(int j = 0; j < ONLINE_PH; j++) for(int i = 0; i < ONLINE_PW; i++){
          int o = (ONLINE_PY + j) * SCR_W + ONLINE_PX + i; u32 a = FB[o], b = S[j * ONLINE_PW + i];
          int r = (int)((a >> 16) & 255) + ((((int)((b >> 16) & 255) - (int)((a >> 16) & 255)) * k) >> 8);
          int g = (int)((a >> 8) & 255) + ((((int)((b >> 8) & 255) - (int)((a >> 8) & 255)) * k) >> 8);
          int bl = (int)(a & 255) + ((((int)(b & 255) - (int)(a & 255)) * k) >> 8);
          r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; bl = bl < 0 ? 0 : bl > 255 ? 255 : bl;
          FB[o] = 0xFF000000u | (r << 16) | (g << 8) | bl; } }
    /* luz da lanterna tremulando */
    { float fl = 0.72f + 0.2f * sinf(ft * 0.21f) * sinf(ft * 0.13f) + 0.08f * (float)((frame_cnt / 5) % 3);
      int cx = 64, cy = 172, R = 46;
      for(int y = cy - R; y < cy + R; y++) for(int x = cx - R; x < cx + R; x++){
          int dx = x - cx, dy = y - cy, d2 = dx * dx + dy * dy; if(d2 >= R * R) continue;
          float k = 1.0f - sqrtf((float)d2) / R; k *= k * fl * 40.0f;
          add_px(x, y, (int)k, (int)(k * 0.58f), (int)(k * 0.2f)); } }
    /* poeira na luz e fagulhas da lanterna */
    for(int i = 0; i < 56; i++){
        const TPart *q = &tpar[i]; float tw = 0.5f + 0.5f * sinf(q->ph * 2.0f + i);
        if(q->kind == 0){ int a = (int)(26 + 48 * tw); add_px((int)q->x, (int)q->y, a, a - 4, a - 12); if(i % 4 == 0) add_px((int)q->x + 1, (int)q->y, a / 2, a / 2, a / 3); }
        else { int a = (int)(150 * cl01(q->life / 40.0f)); add_px((int)q->x - 8, (int)q->y + 22, a, a * 2 / 3, a / 5); }
    }
    if(online_msg_t > 0) text_cx("EM BREVE", 354, 268, 1, 0xFFC8B088u);
    text_cx("D-PAD: ESCOLHER   A: CONFIRMAR   B: VOLTAR", 320, 342, 1, 0xFF8A8478u);
    if(st_t < 20) shade(255 - st_t * 13);   /* entra saindo do preto */
}
static void draw_camp(void){
    memcpy(FB, CAMP_BG, sizeof(u32) * SCR_W * SCR_H);
    /* luz da lanterna, tremulando */
    { int lx = 329, ly = 172, R = 120, fl = 70 + ((frame_cnt / 6) % 3) * 12;
      for(int y = imax(0, ly - R); y < imin(SCR_H, ly + R); y++) for(int x = imax(0, lx - R); x < imin(SCR_W, lx + R); x++){
          int dx = x - lx, dy = y - ly, d2 = dx * dx + dy * dy; if(d2 >= R * R) continue;
          float k = 1.0f - sqrtf((float)d2) / R; k *= k;
          int a = (int)(fl * k); FB[y * SCR_W + x] = mix(FB[y * SCR_W + x], a, a * 2 / 3, a / 4); } }
    int ocx = camx, ocy = camy; camx = 0; camy = 0;
    int f;
    if(state == ST_LIE) f = A_DANO + 4;
    else if(state == ST_RISE) f = A_LEVANTANDO + imin(st_t / 18, N_LEVANTANDO - 1);
    else if(!P.ground){ f = P.vy < -6 ? A_PULAR + 1 : P.vy < -2 ? A_PULAR + 2 : P.vy < 2 ? A_PULAR + 3 : A_PULAR + 4; }
    else if(fabsf(P.vx) > 2.0f) f = A_CORRER + (P.t / 4) % N_CORRER;
    else if(fabsf(P.vx) > 0.2f) f = A_ANDAR + (P.t / 7) % N_ANDAR;
    else f = A_IDLE + (P.t / 14) % N_IDLE;
    if(f < A_DANO) blit_cloth(f, (int)P.x - SPR_W, (int)P.y - 141, P.dir ? P.dir : 1, 2, P.vx, P.vy);
    else blit(f, (int)P.x - SPR_W, (int)P.y - 141, P.dir ? P.dir : 1, 2);
    for(int i = 0; i < MAXP; i++) if(parts[i].life > 0) rect((int)parts[i].x, (int)parts[i].y, 3, 3, parts[i].col);
    camx = ocx; camy = ocy;
    if(state == ST_CAMP){   /* dicas perto do cavaleiro e da porta */
        if(P.x < NPC_TALK_X){ text_cx("X: FALAR", 245, 150 + (int)(sinf(frame_cnt * 0.1f) * 2), 1, 0xFFFFF0B0u); }
        else if(fabsf(P.x - DOOR_X) < 28) text_cx(camp_talked ? "X: ENTRAR" : "X: ABRIR", DOOR_X, 150, 1, 0xFFFFF0B0u);
    }
    if(state == ST_LIE || state == ST_RISE) dizzy();
    if(state == ST_LIE){ int a = st_t < 60 ? 150 - st_t : 90; shade(a); }
    if(state == ST_TALK){
        const Line *l = &TALK[talk_i];
        if(l->who == 2){   /* os 3 refrigerantes aparecem na tela */
            shade(110);
            for(int i = 0; i < 3; i++){ int bx = SCR_W / 2 + (i - 1) * 56, by = 215 + (int)(sinf(frame_cnt * 0.08f + i * 1.7f) * 3); img_draw(&DOLY_LG, bx, by, 1, 256); }
        }
        int bx = 20, by = 46, bw = SCR_W - 40, bh = 70;
        rect(bx, by, bw, bh, 0xFF000000u); rect(bx + 2, by + 2, bw - 4, bh - 4, 0xFF181418u);
        const char *nm = l->who == 0 ? "CAVALEIRO" : (l->who == 1 ? "ARTHUR" : "ITEM");
        u32 nc = l->who == 0 ? 0xFFE0A860u : (l->who == 1 ? 0xFFA8D0F0u : 0xFF9AE08Au);
        rect(bx + 10, by - 14, text_w(nm, 2) + 16, 24, 0xFF000000u); rect(bx + 12, by - 12, text_w(nm, 2) + 12, 20, 0xFF181418u); text(nm, bx + 18, by - 9, 2, nc);
        char b1[64], b2[64]; int n1 = (int)strlen(l->a), n2 = (int)strlen(l->b);
        int shown = l->who == 2 ? 999 : talk_t / 2, c1 = imin(shown, n1), c2 = imin(imax(shown - n1, 0), n2);
        memcpy(b1, l->a, c1); b1[c1] = 0; memcpy(b2, l->b, c2); b2[c2] = 0;
        text(b1, bx + 16, by + 12, 2, 0xFFF0E0B0u); text(b2, bx + 16, by + 40, 2, 0xFFD8C8A0u);
        if(shown >= n1 + n2 && (frame_cnt / 20) % 2) text("A", bx + bw - 24, by + bh - 20, 2, 0xFFFFFFFFu);
    }
    if(state == ST_FADE) shade(imin(st_t * 6, 255));
    if(state != ST_TALK) draw_hud();
}

static void game_draw_scene(uint32_t *fb){
    FB = fb; flash_on = 0;
    int sh_x = 0, sh_y = 0; if(shake > 0){ sh_x = (int)(rnd() % 5) - 2; sh_y = (int)(rnd() % 5) - 2; }
    if(state == ST_TITLE){ draw_title(); return; }
    if(state == ST_ONLINE){ draw_online(); return; }
    if(in_camp){ draw_camp(); return; }
    int ocx = camx, ocy = camy; camx += sh_x; camy += sh_y;
    if(camx < 0) camx = 0; if(camy < 0) camy = 0;
    draw_background(); draw_world();
    if(state == ST_PLAY && fabsf(P.x - CAVE_RETURN_X) < 44.0f){
        const char *door_hint = skel_gate_locked ? "PASSAGEM SELADA" : "X: VOLTAR AO ACAMPAMENTO";
        text_cx(door_hint, (int)CAVE_RETURN_X - camx, (int)P.y - camy - 96, 1, 0xFFFFD080u);
    }
    for(int i = 0; i < MAXI; i++) if(items[i].kind){
        int sx = (int)items[i].x - camx, sy = (int)items[i].y - camy + (items[i].kind == 2 ? 0 : (int)(sinf(frame_cnt * 0.1f + i) * 3));
        if(items[i].kind == 3) continue;                 /* a chama e desenhada depois da iluminacao */
        if(items[i].kind == 1) draw_heart(sx - 10, sy - 14, 3, 0xFFFF4060u);
        else if(items[i].kind == 2) img_draw(&SWORD_STONE, sx, sy + 6, 1, 256);
        else { rect(sx - 2, sy - 28, 4, 24, 0xFFD0D8E8u); rect(sx - 8, sy - 6, 16, 4, 0xFF9A7A32u); rect(sx - 2, sy - 2, 4, 8, 0xFF6A4A22u); rect(sx - 1, sy - 28, 1, 22, 0xFFFFFFFFu); }
    }
    draw_isabele();
    draw_bones();
    if(corpse.on){
        int f = corpse.t < 12 ? SK_HURT : (corpse.t < 64 ? SK_DEAD : SK_BONES);
        int up = corpse.t < 12 ? (int)(10 * sinf(corpse.t * 0.26f)) : 0;
        img_draw(&SK_IMG[f], (int)corpse.x - camx, (int)corpse.y - camy - up, corpse.dir, 256);
    }
    if(state == ST_CUT && cut_t >= 150 && cut_t < 284){ /* graveto no chao, brilha e sobe ate a mao de Arthur */
        int gx = (int)P.x + 36 - camx, gy = (int)P.y - camy;
        if(cut_t < 250){
            img_draw(&STK_IMG[4], gx, gy - 1, 1, 256);
            if((frame_cnt / 6) % 2){ rect(gx - 2, gy - 20, 2, 6, 0xFFFFE080u); rect(gx - 4, gy - 18, 6, 2, 0xFFFFE080u); }
        } else {
            float k = (cut_t - 250) / 33.0f; int fr = 4 - imin((cut_t - 250) / 6, 4);
            int hx = (int)P.x + 12 - camx, hy = (int)P.y - camy - 30;
            img_draw(&STK_IMG[fr], gx + (int)((hx - gx) * k), gy - 1 + (int)((hy - (gy - 1)) * k), 1, 256);
        }
    }
    for(int i = 0; i < MAXE; i++) if(ents[i].type) draw_enemy(&ents[i]);
    draw_player();
    for(int i = 0; i < MAXP; i++) if(parts[i].life > 0) rect((int)parts[i].x - camx, (int)parts[i].y - camy, 3, 3, parts[i].col);
    draw_lighting();
    for(int i = 0; i < MAXI; i++) if(items[i].kind == 3){    /* chama roxa (depois da luz: ela brilha no escuro): flutua um pouco, com brilho pulsando */
        int sx = (int)items[i].x - camx, sy = (int)items[i].y - camy + 6 - (items[i].on ? 3 + (int)(sinf(frame_cnt * 0.08f + i) * 3) : 0);
        int am = 215 + (int)(sinf(frame_cnt * 0.12f) * 40);
        if(state == ST_ABS){ float k = st_t / 45.0f; am = (int)(am * (1.0f - k * k * 0.85f)); if(am < 0) am = 0; }
        img_draw(&ALMA_IMG, sx, sy, 1, am);
    }
    if(state == ST_PLAY && !P.sword && sword_pickup_t == 0){
        for(int i = 0; i < MAXI; i++) if(items[i].kind == 2 && fabsf(P.x - items[i].x) < 70 && fabsf(P.y - items[i].y) < 76){
            text_c("APERTE A PARA RETIRAR A ESPADA", 170, 1, 0xFFFFD080u);
            break;
        }
    }
    draw_enemy_bars();
    camx = ocx; camy = ocy;
    if(state == ST_LIE || state == ST_RISE) dizzy();
    draw_hud();
    if(state == ST_LIE){ /* escurece o comeco: olhos pesados */
        int a = st_t < 60 ? 150 - st_t : 90;
        for(int y = 0; y < SCR_H; y++) for(int x = 0; x < SCR_W; x++){ u32 c = FB[y * SCR_W + x]; FB[y * SCR_W + x] = 0xFF000000u | ((((c >> 16) & 255) * (255 - a) >> 8) << 16) | ((((c >> 8) & 255) * (255 - a) >> 8) << 8) | (((c & 255) * (255 - a)) >> 8); }
        if(msg_t > 0) draw_hud();
    }
    if(fade_in > 0) shade(fade_in * 6);
    if(state == ST_SKILL){
        int a = imin(st_t * 12, 255);
        for(int n = 0; n < SCR_W * SCR_H; n++){
            u32 p = SKILL_DASH[n], d = FB[n];
            if(a >= 255){ FB[n] = p; continue; }
            int r = (int)((((p >> 16) & 255) * a + ((d >> 16) & 255) * (255 - a)) / 255);
            int g = (int)((((p >> 8) & 255) * a + ((d >> 8) & 255) * (255 - a)) / 255);
            int b = (int)(((p & 255) * a + (d & 255) * (255 - a)) / 255);
            FB[n] = 0xFF000000u | (r << 16) | (g << 8) | b;
        }
    }
    if(state == ST_OVER){
        for(int y = 0; y < SCR_H; y++) for(int x = 0; x < SCR_W; x++){ u32 c = FB[y * SCR_W + x]; FB[y * SCR_W + x] = 0xFF000000u | ((((c >> 16) & 255) * 70 >> 8) << 16) | ((((c >> 8) & 255) * 40 >> 8) << 8) | ((c & 255) * 40 >> 8); }
        text_c("VOCE CAIU...", 120, 4, 0xFFC03030u); text_c("ISABELE AINDA PRECISA DE VOCE", 180, 1, 0xFFD8C8B0u);
        if((frame_cnt / 30) % 2) text_c("APERTE A PARA LEVANTAR", 220, 2, 0xFFFFFFFFu);
    }
    if(state == ST_WIN){
        int a = imin(st_t * 3, 200);
        for(int y = 0; y < SCR_H; y++) for(int x = 0; x < SCR_W; x++){ u32 c = FB[y * SCR_W + x]; int r = ((c >> 16) & 255) * (255 - a) / 255 + 40 * a / 255, g = ((c >> 8) & 255) * (255 - a) / 255 + 20 * a / 255, b = (c & 255) * (255 - a) / 255 + 30 * a / 255; FB[y * SCR_W + x] = 0xFF000000u | (r << 16) | (g << 8) | b; }
        if(st_t > 40){ text_c("ISABELE ESTA SALVA!", 100, 4, 0xFFFFE0A0u); text_c("ARTHUR ATRAVESSOU A CAVERNA E RESGATOU SUA ESPOSA.", 160, 1, 0xFFE8D8C0u); draw_heart(SCR_W / 2 - 24, 200, 7, 0xFFE03050u); }
        if(st_t > 110) text_c("ISABELE: ARTHUR! EU SABIA QUE VOCE VIRIA!", 252, 1, 0xFFF0B8C8u);
        if(st_t > 240 && (frame_cnt / 30) % 2) text_c("APERTE START", 280, 2, 0xFFFFFFFFu);
    }
}

#ifdef TEST
int game_cut_info(int *cut_time){ *cut_time = cut_t; return state == ST_CUT; }
int game_kills(void){ return P.kills; }
void game_god(int on){ test_god = on; }
void game_kill_skel(void){ for(int i = 0; i < MAXE; i++) if(ents[i].type == E_SKEL) damage_ent(&ents[i], 99); }
void game_debug(float x, int sword, int boss_dead_flag){
    P.x = x; P.y = 12 * TS; P.sword = sword;
    if(boss_dead_flag){ for(int i = 0; i < MAXE; i++) if(ents[i].type == E_BOSS) damage_ent(&ents[i], 99); }
    camx = (int)x - 320; camy = 88;
}
#endif

/* ---------- menu de pausa e inventario ---------- */
static void draw_pause(void){
    shade(170);
    int x=166,y=56,w=308,h=248;
    rect(x,y,w,h,0xFF09080Cu); rect(x+3,y+3,w-6,h-6,0xFF29212Au);
    rect(x+8,y+8,w-16,h-16,0xFF100E13u);
    text_c("PAUSA",72,3,0xFFE8D8C0u);
    const char *opts[4]={"CONTINUAR","INVENTARIO","CONFIGURACOES","SAIR PARA O MENU"};
    for(int i=0;i<4;i++){
        int yy=112+i*42;
        rect(x+30,yy-7,w-60,30,i==pause_sel?0xFF49313Au:0xFF1B171Du);
        if(i==pause_sel){ rect(x+30,yy-7,3,30,0xFFE0A050u); rect(x+w-33,yy-7,3,30,0xFFE0A050u); }
        text_c(opts[i],yy,1,i==pause_sel?0xFFFFD080u:0xFFC0B8B0u);
    }
    if(pause_msg_t>0) text_c("CONFIGURACOES EM BREVE",286,1,0xFFE0A060u);
    text_c("D-PAD: ESCOLHER    A: CONFIRMAR    B: VOLTAR",SCR_H-22,1,0xFF8A8478u);
}
static int inventory_items(int *out){
    int n=0; if(P.soda>0) out[n++]=1; if(P.stick) out[n++]=2; if(P.sword) out[n++]=3; if(P.dash) out[n++]=4; return n;
}
static void draw_inventory_icon(int kind,int cx,int cy){
    if(kind==1){ /* garrafa DOLY */
        rect(cx-7,cy-16,14,5,0xFF8A5A36u); rect(cx-5,cy-11,10,5,0xFFB0A0A0u);
        rect(cx-10,cy-6,20,22,0xFFB8C0C8u); rect(cx-8,cy-4,16,17,0xFF9E1824u);
        rect(cx-7,cy+1,14,9,0xFFD52A32u); rect(cx-5,cy-3,3,8,0xFFFFD8D0u);
    }else if(kind==2){ /* graveto */
        line(cx-12,cy+13,cx+10,cy-12,0xFF8A572Eu); line(cx-10,cy+14,cx+12,cy-11,0xFFD0A060u);
        line(cx+5,cy-8,cx+13,cy-15,0xFF9A6838u); line(cx-8,cy+7,cx-14,cy+8,0xFF9A6838u);
    }else if(kind==3){ /* espada */
        line(cx-12,cy+12,cx+10,cy-13,0xFFE0E4E8u); line(cx-8,cy+14,cx-2,cy+8,0xFF9A743Cu);
        line(cx-14,cy+7,cx-4,cy+17,0xFFD0A050u); line(cx+7,cy-15,cx+13,cy-9,0xFFFFFFFFu);
    }else if(kind==4){ /* cristal da habilidade dash */
        line(cx,cy-16,cx+10,cy,0xFFD8C8FFu); line(cx+10,cy,cx,cy+16,0xFF8A62D0u);
        line(cx,cy+16,cx-10,cy,0xFF6B48B0u); line(cx-10,cy,cx,cy-16,0xFFE0D8FFu);
        line(cx,cy-12,cx,cy+12,0xFFE8E0FFu);
    }
}
static void draw_inventory(void){
    int kinds[4],n=inventory_items(kinds);
    for(int y=0;y<SCR_H;y++) for(int x=0;x<SCR_W;x++) FB[y*SCR_W+x]=INV_BG[y*SCR_W+x];
    static const int ix[5]={108,170,232,294,356};
    static const int iy[4]={117,169,222,274};
    if(n>0){
        for(int i=0;i<n;i++){
            int col=i%5,row=i/5;
            if(i==inventory_sel){ rect(ix[col]-27,iy[row]-25,54,50,0xFF8D704Au); rect(ix[col]-25,iy[row]-23,50,46,0xFF211A22u); }
            draw_inventory_icon(kinds[i],ix[col],iy[row]);
            if(kinds[i]==1){ char q[8]; int v=P.soda; q[0]='x'; q[1]=(char)('0'+(v>9?9:v)); q[2]=0; text(q,ix[col]+12,iy[row]+12,1,0xFFFFE8B0u); }
        }
    }
    text_cx("ITENS ENCONTRADOS",420,77,1,0xFFE4CDA8u);
    if(n<=0){ text_cx("INVENTARIO VAZIO",490,166,1,0xFFB0A0A0u); text_cx("ENCONTRE ITENS NA CAVERNA",490,184,1,0xFF8C8288u); return; }
    int kind=kinds[inventory_sel];
    const char *name=kind==1?"DOLY":kind==2?"GRAVETO":kind==3?"ESPADA":"CRISTAL DO DASH";
    text_cx(name,490,102,2,0xFFFFD8A0u);
    draw_inventory_icon(kind,490,166);
    if(kind==1){
        char q[32]; int v=P.soda; const char *desc="RESTAURA 2 CORACOES";
        text_cx(desc,490,222,1,0xFFE0D0C0u); q[0]='Q';q[1]='T';q[2]='D';q[3]=':';q[4]=' ';q[5]=(char)('0'+(v>9?9:v));q[6]=0;
        text_cx(q,490,242,1,0xFFB8A898u);
        text_cx(P.hp>=P.maxhp?"VIDA JA ESTA CHEIA":"A: USAR ITEM",490,266,1,0xFFE8C878u);
    }else if(kind==2){ text_cx("ARMA DE COMBATE",490,230,1,0xFFE0D0C0u); text_cx("EQUIPADA",490,252,1,0xFFB8A898u); }
    else if(kind==3){ text_cx("ARMA DE MAIOR ALCANCE",490,230,1,0xFFE0D0C0u); text_cx("EQUIPADA",490,252,1,0xFFB8A898u); }
    else { text_cx("HABILIDADE DE MOVIMENTO",490,230,1,0xFFE0D0C0u); text_cx("RB: EXECUTAR DASH",490,252,1,0xFFB8A898u); }
}
void game_draw(uint32_t *fb){
    int m = msg_t; if(paused) msg_t = 0;   /* a faixa de aviso do jogo some enquanto pausado */
    game_draw_scene(fb);
    msg_t = m;
    if(paused){ if(inventory_open) draw_inventory(); else draw_pause(); }
}
