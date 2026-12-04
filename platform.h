#ifndef PLATFORM_H
#define PLATFORM_H
#include <stdint.h>
#include "game.h"
/* Unica parte que depende do console. */
int  plat_init(void);                    /* video + controle; 0 = ok */
int  plat_poll(Pad *pad);                /* le o controle 1; retorna 0 para sair */
void plat_present(const uint32_t *fb);   /* mostra o framebuffer 640x360 (ampliado 2x) e espera o vblank */
void plat_shutdown(void);
#endif
