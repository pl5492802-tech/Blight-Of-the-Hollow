#ifndef MUSIC_H
#define MUSIC_H
/* Musica de fundo (beneath_the_fallen_throne.mp3): IMA ADPCM estereo a 32 kHz embutido no .xex, tocada em laco
 * e entregue ao audio do console em quadros de 256 amostras x 6 canais a 48 kHz (formato do xsdk_audio). */
#define MUSIC_FRAME_SAMPLES 256
#define MUSIC_CHANNELS 6
extern const unsigned int MUSIC_BLOCKS;
extern const char MUSIC_DATA[];
void music_init(void);
void music_fill(float *frame);            /* preenche um quadro: canal apos canal (frente esq., frente dir., silencio nos outros) */
void music_set_volume(float v);
void music_sfx_play(int kind);           /* 1 corte, 2 impacto, 3 especial */           /* 0..1 (padrao 0.7) */
#endif
