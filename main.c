#include "platform.h"
#include "game.h"
static uint32_t fb[SCR_W * SCR_H];
int main(void){
    if(plat_init() != 0) return 1;
    game_init();
    Pad pad = {0, 0};
    while(plat_poll(&pad) && !game_wants_quit()){
        game_update(&pad);   /* 60 Hz: plat_present deve esperar o vsync */
        game_draw(fb);
        plat_present(fb);
    }
    plat_shutdown();
    return 0;
}
