#ifndef PAUSE_BG_H
#define PAUSE_BG_H
#define PAUSE_W 413
#define PAUSE_H 324
extern const unsigned int PAUSE_U[PAUSE_W * PAUSE_H];   /* painel 0xAARRGGBB com os 3 botoes normais */
extern const unsigned int PAUSE_S0[PAUSE_W * 54];       /* faixa do botao 0 (Continuar) selecionado */
extern const unsigned int PAUSE_S1[PAUSE_W * 54];       /* Configuracoes selecionado */
extern const unsigned int PAUSE_S2[PAUSE_W * 54];       /* Sair para o Menu selecionado */
static const int PAUSE_R0[3] = { 135, 185, 235 }, PAUSE_R1[3] = { 189, 239, 289 };   /* linhas (no painel) de cada faixa */
#endif
