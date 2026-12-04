#ifndef SPRITES2_H
#define SPRITES2_H
typedef struct { short w, h, ax, ay; const unsigned int *px; } Img;  /* px: ARGB; ax,ay = ponto de apoio (pes / cabo) */
/* esqueleto mini boss */
#define SK_IDLE 0
#define SK_N_IDLE 4
#define SK_WALK 4
#define SK_N_WALK 4
#define SK_ATK 8     /* 8 preparo, 9 corte, 10 estocada */
#define SK_JUMP 11
#define SK_LAND 12
#define SK_HURT 13
#define SK_DEAD 14
#define SK_BONES 15
extern const Img SK_IMG[16];
/* graveto: 0 de pe, 1-3 inclinando, 4 deitado no chao */
extern const Img STK_IMG[5];
extern const Img ARC_IMG;   /* arco do golpe (meia-lua), parte grossa aponta para a direita; apoio na parte grossa */
extern const Img ALMA_IMG;  /* chama roxa dropada pelo esqueleto; apoio embaixo, no centro */
extern const unsigned int SKILL_DASH[640 * 360];  /* tela cheia 640x360 ARGB: habilidade Dash desbloqueada */
#endif
