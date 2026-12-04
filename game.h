#ifndef GAME_H
#define GAME_H
#include <stdint.h>
#define SCR_W 640
#define SCR_H 360
enum { B_A=1, B_B=2, B_X=4, B_Y=8, B_START=16, B_RB=32,
       B_LEFT=64, B_RIGHT=128, B_UP=256, B_DOWN=512, B_LT=1024 };
typedef struct { int lx; unsigned btn; } Pad;   /* lx: analogico esquerdo -100..100 */
void game_init(void);
void game_update(const Pad *pad);               /* chamar a 60 Hz */
int  game_wants_quit(void);                     /* 1 quando o jogador escolheu SAIR no lobby */
void game_draw(uint32_t *fb);                   /* fb = SCR_W*SCR_H pixels 0xAARRGGBB */
#ifdef TEST
void game_debug(float x, int sword, int boss_dead);
int game_kills(void);
void game_kill_skel(void);                      /* so teste */
void game_god(int on);                          /* so teste: jogador nao leva dano */
int game_cut_info(int *cut_time);               /* 1 se a cutscene do esqueleto esta rodando */
#endif
#endif
