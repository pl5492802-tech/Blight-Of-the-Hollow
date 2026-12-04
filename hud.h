#ifndef HUD_H
#define HUD_H
typedef struct { short w, h; const unsigned int *px; } HudSpr;   /* px: ARGB */
/* posicoes dentro da moldura: barra vermelha (vida), barra verde (folego), centro/raio do retrato */
typedef struct { short rx, ry, gx, gy, cx, cy, cr, r0, r1, r2, r3; } HudLayout;
extern const HudSpr HUD_FRAME, HUD_RED, HUD_GREEN;
extern const HudLayout HUD_LAY;
#endif
