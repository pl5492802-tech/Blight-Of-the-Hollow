/* Decodifica a musica de fundo (IMA ADPCM) e converte 32 kHz -> 48 kHz com interpolacao linear (razao 2/3 exata). */
#include "music.h"
#include <math.h>

#define BLK 2048                       /* amostras por bloco e por canal */
#define BSZ (2 * (4 + BLK / 2))        /* bytes por bloco: 2 cabecalhos de 4 bytes + 2 x 1024 de nibbles */

static const short STEP[89] = {7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767};
static const signed char IDX[8] = {-1,-1,-1,-1,2,4,6,8};

static short cur[2][BLK + 1];          /* bloco atual decodificado; a ultima posicao e a 1a amostra do proximo bloco */
static unsigned blk;                   /* bloco atual */
static unsigned pos;                   /* posicao dentro do bloco, em terços de amostra (0 .. BLK*3-1) */
static float gain = 0.7f / 32768.0f;
static volatile int pending_sfx;
static int sfx_kind, sfx_left, sfx_total;
static unsigned sfx_noise = 0x13579BDFu;
void music_sfx_play(int kind){
    if(kind < 1) kind = 1;
    if(kind > 3) kind = 3;
    pending_sfx = kind;
}

static int rd_pred(unsigned b, int ch){
    const unsigned char *h = (const unsigned char *)MUSIC_DATA + (unsigned long)b * BSZ + ch * 4;
    return (short)(h[0] | (h[1] << 8));
}

static void decode_block(unsigned b){
    const unsigned char *base = (const unsigned char *)MUSIC_DATA + (unsigned long)b * BSZ;
    for(int ch = 0; ch < 2; ch++){
        int pred = rd_pred(b, ch), ix = base[ch * 4 + 2];
        const unsigned char *d = base + 8 + ch * (BLK / 2);
        if(ix > 88) ix = 88;
        cur[ch][0] = (short)pred;
        for(int i = 1; i < BLK; i++){
            int k = i - 1, nib = (k & 1) ? (d[k >> 1] >> 4) : (d[k >> 1] & 15);
            int step = STEP[ix], df = step >> 3;
            if(nib & 1) df += step >> 2;
            if(nib & 2) df += step >> 1;
            if(nib & 4) df += step;
            if(nib & 8) df = -df;
            pred += df; if(pred > 32767) pred = 32767; if(pred < -32768) pred = -32768;
            ix += IDX[nib & 7]; if(ix < 0) ix = 0; if(ix > 88) ix = 88;
            cur[ch][i] = (short)pred;
        }
        cur[ch][BLK] = (short)rd_pred(b + 1 < MUSIC_BLOCKS ? b + 1 : 0, ch);   /* o laco volta ao 1o bloco */
    }
}

void music_init(void){ blk = 0; pos = 0; decode_block(0); }
void music_set_volume(float v){ if(v < 0) v = 0; if(v > 1) v = 1; gain = v / 32768.0f; }

void music_fill(float *frame){
    volatile float *out = frame;
    if(pending_sfx){
        sfx_kind = pending_sfx; pending_sfx = 0;
        sfx_total = sfx_left = sfx_kind == 3 ? 10560 : (sfx_kind == 2 ? 7200 : 6000);
    }
    for(int i = 0; i < MUSIC_FRAME_SAMPLES; i++){
        unsigned idx = pos / 3, fr = pos % 3;
        for(int ch = 0; ch < 2; ch++){
            int a = cur[ch][idx], b = cur[ch][idx + 1];
            float s = (float)(a * (3 - (int)fr) + b * (int)fr) * (1.0f / 3.0f) * gain;
            out[ch * MUSIC_FRAME_SAMPLES + i] = s;                 /* frente esquerda = 0, frente direita = 1 */
        }
        float fx = 0.0f;
        if(sfx_left > 0){
            float t = 1.0f - (float)sfx_left / (float)sfx_total;
            float env = (float)sfx_left / (float)sfx_total;
            float freq = sfx_kind == 3 ? 145.0f + 900.0f * (1.0f - t) : (sfx_kind == 2 ? 230.0f + 500.0f * (1.0f - t) : 620.0f - 360.0f * t);
            sfx_noise = sfx_noise * 1664525u + 1013904223u;
            float noise = ((int)(sfx_noise >> 16) - 32768) / 32768.0f;
            float tone = sinf((float)(sfx_total - sfx_left) * 6.2831853f * freq / 48000.0f);
            fx = (tone * 0.10f + noise * (sfx_kind == 3 ? 0.10f : 0.055f)) * env;
            sfx_left--;
        }
        out[i] += fx;
        out[MUSIC_FRAME_SAMPLES + i] += fx * 0.92f;
        for(int ch = 2; ch < MUSIC_CHANNELS; ch++) out[ch * MUSIC_FRAME_SAMPLES + i] = 0.0f;
        pos += 2;                                                   /* 32000 / 48000 = 2/3 de amostra por saida */
        if(pos >= BLK * 3){ pos -= BLK * 3; blk = blk + 1 < MUSIC_BLOCKS ? blk + 1 : 0; decode_block(blk); }
    }
}
