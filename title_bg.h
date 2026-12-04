#ifndef TITLE_BG_H
#define TITLE_BG_H
extern const unsigned int TITLE_BG[640 * 360];
typedef struct { short x, y, w, h; const unsigned int *px; } TLayer;   /* camada aditiva 0x00RRGGBB */
extern const TLayer TL_HL;
extern const TLayer TL_TN0;
extern const TLayer TL_TN1;
extern const TLayer TL_TN2;
extern const TLayer TL_TN3;
extern const TLayer TL_TS0;
extern const TLayer TL_TS1;
extern const TLayer TL_TS2;
extern const TLayer TL_TS3;
#endif
