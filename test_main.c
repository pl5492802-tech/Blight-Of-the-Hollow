#include <stdio.h>
#include <stdlib.h>
#include "source/game.h"
static uint32_t fb[SCR_W*SCR_H];
static void dump(const char*n){FILE*f=fopen(n,"wb");fprintf(f,"P6\n%d %d\n255\n",SCR_W,SCR_H);for(int i=0;i<SCR_W*SCR_H;i++){fputc(fb[i]>>16,f);fputc(fb[i]>>8,f);fputc(fb[i],f);}fclose(f);}
int main(void){
  game_init(); Pad p={0,0};
  int shots[]={30,100,200,420,700,900}; int si=0; int frame=0;
  for(;frame<1500;frame++){
    p.btn=0;p.lx=0;
    if(frame==5 || frame==15) p.btn=B_START;   /* JOGAR, depois Criar Jogo */
    if(frame>300){ p.lx=100; p.btn|=B_RB; if(frame%50==0) p.btn|=B_A; if(frame%37==0) p.btn|=B_X; }
    if(frame==500){game_debug(34*32,0,0);} 
    if(frame==560){game_debug(176*32,1,0);}
    if(frame==600){game_debug(176*32,1,0);}
    game_update(&p);
    if(si<6 && frame==shots[si]){game_draw(fb);char n[64];sprintf(n,"shot%d.ppm",si);dump(n);si++;}
  }
  game_debug(176*32,1,1); p.btn=0;p.lx=0; for(int i=0;i<5;i++) game_update(&p);
  game_draw(fb); dump("shot6.ppm");
  /* tempo de frame */
  return 0;}
