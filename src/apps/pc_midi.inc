/* SOMA_1268_MIDI: ver pc_midi.h. Parte de pc_son.c */
#include "pc_midi_tab.h"
/* los tiempos, en ms: lo que tarda en subir, o en bajar a un tercio */
static const uint16_t GM_MS[16] = { 1, 4, 10, 20, 40, 70, 110, 180, 300, 480, 750, 1200, 2000, 3400, 6000, 12000 };
struct gm_par { uint8_t rc, rm, idx, ids, md, fb, niv, at, dc, su, rl; };      /* rc, rm: a cuantas veces la nota van (por dos); idx: cuanto cambia el timbre, ids: con que se queda y md: en cuanto tiempo */
struct gm_ins { struct gm_par p[2]; uint8_t det, vib, ruido, lp, cuerda; };     /* det: centesimas entre las dos; lp: filtro (255, nada); cuerda: las graves duran mas */
#define SOS 235
static const struct gm_ins GM_B[] = {
    /* 0 piano */            { { { 2, 2, 74, 14, 10, 0, 200, 0, 12, 0, 5 }, { 2, 6, 46, 6, 7, 0, 120, 0, 11, 0, 5 } }, 3, 0, 0, 190, 1 },
    /* 1 piano brillante */  { { { 2, 2, 105, 22, 11, 1, 190, 0, 12, 0, 5 }, { 2, 8, 60, 8, 8, 0, 120, 0, 11, 0, 5 } }, 4, 0, 0, 255, 1 },
    /* 2 honky-tonk */       { { { 2, 2, 90, 16, 10, 0, 170, 0, 12, 0, 5 }, { 2, 2, 80, 12, 10, 0, 170, 0, 12, 0, 5 } }, 22, 0, 0, 220, 1 },
    /* 3 piano electrico */  { { { 2, 2, 42, 18, 11, 0, 210, 0, 12, 0, 6 }, { 2, 28, 34, 0, 5, 0, 90, 0, 9, 0, 6 } }, 2, 0, 0, 200, 1 },
    /* 4 piano electrico FM*/{ { { 2, 2, 30, 14, 12, 0, 190, 0, 12, 0, 6 }, { 2, 28, 74, 4, 8, 0, 120, 0, 11, 0, 6 } }, 5, 0, 0, 255, 1 },
    /* 5 clavecin */         { { { 2, 6, 120, 70, 10, 2, 150, 0, 11, 0, 3 }, { 4, 10, 100, 60, 10, 0, 110, 0, 10, 0, 3 } }, 3, 0, 0, 255, 1 },
    /* 6 clavinete */        { { { 2, 4, 150, 60, 8, 3, 170, 0, 10, 0, 2 }, { 2, 6, 90, 20, 6, 0, 120, 0, 9, 0, 2 } }, 2, 0, 0, 230, 1 },
    /* 7 celesta */          { { { 4, 14, 50, 4, 6, 0, 190, 0, 11, 0, 9 }, { 2, 2, 8, 8, 6, 0, 90, 0, 10, 0, 9 } }, 0, 0, 0, 255, 1 },
    /* 8 vibrafono */        { { { 2, 8, 40, 0, 6, 0, 210, 0, 12, 0, 8 }, { 2, 2, 6, 6, 6, 0, 90, 0, 12, 0, 8 } }, 2, 14, 0, 255, 1 },
    /* 9 marimba */          { { { 2, 8, 66, 0, 3, 0, 220, 0, 8, 0, 7 }, { 2, 20, 40, 0, 2, 0, 80, 0, 6, 0, 6 } }, 0, 0, 0, 230, 1 },
    /* 10 xilofono */        { { { 2, 6, 80, 0, 3, 0, 200, 0, 7, 0, 6 }, { 6, 14, 40, 0, 2, 0, 90, 0, 6, 0, 6 } }, 0, 0, 0, 255, 1 },
    /* 11 campanas */        { { { 2, 7, 95, 45, 12, 0, 190, 0, 13, 0, 11 }, { 4, 11, 70, 30, 12, 0, 120, 0, 13, 0, 11 } }, 5, 0, 0, 255, 1 },
    /* 12 salterio */        { { { 2, 6, 90, 20, 9, 0, 170, 0, 11, 0, 7 }, { 2, 8, 70, 15, 8, 0, 130, 0, 11, 0, 7 } }, 9, 0, 0, 255, 1 },
    /* 13 organo */          { { { 2, 2, 30, 30, 0, 0, 170, 1, 0, 255, 2 }, { 4, 12, 22, 22, 0, 0, 120, 1, 0, 255, 2 } }, 0, 6, 0, 220, 0 },
    /* 14 organo rock */     { { { 1, 6, 90, 90, 0, 1, 170, 1, 0, 255, 2 }, { 4, 8, 60, 60, 0, 0, 120, 1, 0, 255, 2 } }, 3, 18, 0, 230, 0 },
    /* 15 organo de tubos */ { { { 2, 4, 60, 60, 0, 1, 170, 4, 0, 255, 8 }, { 4, 8, 60, 60, 0, 0, 150, 4, 0, 255, 8 } }, 4, 0, 4, 230, 0 },
    /* 16 acordeon */        { { { 2, 2, 120, 120, 0, 3, 150, 4, 0, 255, 3 }, { 2, 4, 100, 100, 0, 1, 150, 4, 0, 255, 3 } }, 14, 6, 0, 200, 0 },
    /* 17 armonica */        { { { 2, 4, 110, 100, 9, 2, 180, 4, 0, 255, 4 }, { 2, 2, 60, 60, 0, 0, 90, 5, 0, 255, 4 } }, 4, 16, 10, 190, 0 },
    /* 18 guitarra nailon */ { { { 2, 2, 66, 10, 7, 1, 200, 0, 11, 0, 5 }, { 2, 6, 44, 4, 5, 0, 100, 0, 9, 0, 5 } }, 2, 0, 0, 170, 1 },
    /* 19 guitarra acero */  { { { 2, 2, 92, 20, 9, 2, 180, 0, 12, 0, 5 }, { 2, 8, 66, 10, 8, 0, 110, 0, 11, 0, 5 } }, 5, 0, 0, 240, 1 },
    /* 20 guitarra jazz */   { { { 2, 2, 46, 14, 9, 0, 220, 0, 12, 0, 5 }, { 2, 4, 20, 4, 6, 0, 80, 0, 10, 0, 5 } }, 2, 0, 0, 130, 1 },
    /* 21 guitarra limpia */ { { { 2, 4, 60, 18, 9, 1, 190, 0, 12, 0, 5 }, { 2, 6, 50, 14, 9, 0, 110, 0, 12, 0, 5 } }, 7, 0, 0, 230, 1 },
    /* 22 guitarra apagada */{ { { 2, 2, 80, 6, 4, 2, 210, 0, 6, 0, 3 }, { 2, 6, 40, 0, 3, 0, 100, 0, 5, 0, 3 } }, 2, 0, 0, 150, 1 },
    /* 23 guitarra saturada*/{ { { 2, 2, 150, 130, 12, 5, 150, 0, 13, 150, 4 }, { 2, 4, 130, 120, 12, 3, 130, 0, 13, 150, 4 } }, 9, 8, 0, 170, 0 },
    /* 24 distorsion */      { { { 2, 2, 190, 180, 13, 6, 150, 0, 14, 190, 4 }, { 1, 4, 170, 160, 13, 4, 120, 0, 14, 190, 4 } }, 12, 8, 0, 190, 0 },
    /* 25 armonicos */       { { { 4, 4, 30, 4, 8, 0, 200, 0, 12, 0, 6 }, { 6, 6, 20, 2, 7, 0, 90, 0, 11, 0, 6 } }, 2, 0, 0, 230, 1 },
    /* 26 contrabajo */      { { { 2, 2, 60, 12, 7, 0, 235, 0, 11, 0, 4 }, { 2, 4, 40, 4, 5, 0, 110, 0, 9, 0, 4 } }, 0, 0, 0, 110, 1 },
    /* 27 bajo electrico */  { { { 2, 2, 72, 24, 9, 1, 230, 0, 12, 0, 4 }, { 2, 4, 50, 10, 7, 0, 120, 0, 11, 0, 4 } }, 0, 0, 0, 130, 1 },
    /* 28 bajo de pua */     { { { 2, 2, 100, 30, 8, 2, 220, 0, 12, 0, 4 }, { 2, 6, 60, 10, 6, 0, 120, 0, 10, 0, 4 } }, 0, 0, 0, 180, 1 },
    /* 29 bajo golpeado */   { { { 2, 2, 150, 26, 6, 2, 220, 0, 11, 0, 4 }, { 2, 8, 90, 10, 5, 0, 130, 0, 9, 0, 4 } }, 0, 0, 0, 220, 1 },
    /* 30 bajo sintetico */  { { { 2, 2, 160, 40, 8, 5, 210, 0, 11, 60, 3 }, { 1, 2, 90, 30, 8, 2, 160, 0, 11, 60, 3 } }, 6, 0, 0, 170, 0 },
    /* 31 violin */          { { { 2, 2, 120, 110, 9, 3, 180, 5, 0, 255, 5 }, { 2, 4, 70, 60, 9, 0, 110, 5, 0, 255, 5 } }, 4, 16, 3, 170, 0 },
    /* 32 violonchelo */     { { { 2, 2, 120, 110, 9, 3, 190, 5, 0, 255, 5 }, { 2, 4, 60, 50, 9, 0, 110, 5, 0, 255, 5 } }, 4, 14, 3, 120, 0 },
    /* 33 cuerdas */         { { { 2, 2, 125, 120, 9, 4, 160, 7, 0, 255, 8 }, { 2, 2, 110, 105, 9, 3, 160, 7, 0, 255, 8 } }, 13, 7, 2, 120, 0 },
    /* 34 cuerdas lentas */  { { { 2, 2, 110, 110, 9, 4, 160, 9, 0, 255, 9 }, { 2, 2, 100, 100, 9, 3, 160, 9, 0, 255, 9 } }, 15, 7, 2, 90, 0 },
    /* 35 pizzicato */       { { { 2, 2, 70, 4, 4, 1, 220, 0, 7, 0, 6 }, { 2, 4, 40, 0, 3, 0, 110, 0, 6, 0, 6 } }, 5, 0, 0, 140, 1 },
    /* 36 arpa */            { { { 2, 2, 46, 6, 7, 0, 210, 0, 11, 0, 9 }, { 2, 6, 24, 0, 5, 0, 80, 0, 10, 0, 9 } }, 2, 0, 0, 200, 1 },
    /* 37 timbales */        { { { 2, 3, 70, 10, 6, 0, 250, 0, 10, 0, 9 }, { 3, 5, 40, 0, 5, 0, 120, 0, 9, 0, 8 } }, 0, 0, 30, 90, 1 },
    /* 38 coro */            { { { 2, 2, 50, 50, 0, 1, 190, 7, 0, 255, 8 }, { 2, 6, 30, 30, 0, 0, 120, 7, 0, 255, 8 } }, 11, 14, 14, 110, 0 },
    /* 39 golpe de orquesta*/{ { { 2, 2, 160, 60, 7, 4, 200, 0, 9, 0, 7 }, { 1, 4, 120, 40, 7, 2, 180, 0, 9, 0, 7 } }, 14, 0, 30, 200, 0 },
    /* 40 trompeta */        { { { 2, 2, 150, 125, 8, 2, 200, 3, 0, 255, 3 }, { 2, 2, 90, 80, 8, 0, 90, 4, 0, 255, 3 } }, 3, 8, 0, 210, 0 },
    /* 41 trombon */         { { { 2, 2, 135, 105, 8, 2, 210, 4, 0, 255, 4 }, { 2, 2, 70, 60, 8, 0, 90, 4, 0, 255, 4 } }, 3, 6, 0, 140, 0 },
    /* 42 tuba */            { { { 2, 2, 90, 66, 8, 1, 235, 4, 0, 255, 4 }, { 2, 2, 40, 40, 8, 0, 90, 4, 0, 255, 4 } }, 2, 4, 0, 90, 0 },
    /* 43 trompeta sordina */{ { { 2, 6, 130, 110, 8, 1, 160, 3, 0, 255, 3 }, { 2, 2, 90, 80, 8, 2, 120, 3, 0, 255, 3 } }, 3, 8, 0, 230, 0 },
    /* 44 trompa */          { { { 2, 2, 84, 60, 8, 1, 220, 5, 0, 255, 5 }, { 2, 2, 60, 50, 8, 0, 110, 5, 0, 255, 5 } }, 6, 5, 0, 90, 0 },
    /* 45 metales */         { { { 2, 2, 150, 115, 9, 3, 170, 4, 0, 255, 4 }, { 2, 2, 130, 100, 9, 2, 170, 4, 0, 255, 4 } }, 11, 5, 0, 190, 0 },
    /* 46 metales sint. */   { { { 2, 2, 170, 100, 9, 5, 160, 3, 0, 230, 6 }, { 2, 2, 150, 90, 9, 4, 160, 3, 0, 230, 6 } }, 14, 0, 0, 180, 0 },
    /* 47 saxo */            { { { 2, 2, 130, 115, 8, 3, 190, 4, 0, 255, 4 }, { 2, 4, 90, 80, 8, 1, 110, 4, 0, 255, 4 } }, 3, 12, 6, 170, 0 },
    /* 48 oboe */            { { { 2, 6, 100, 92, 8, 1, 180, 4, 0, 255, 3 }, { 4, 2, 60, 60, 8, 0, 90, 4, 0, 255, 3 } }, 2, 11, 3, 200, 0 },
    /* 49 fagot */           { { { 2, 4, 110, 96, 8, 2, 200, 4, 0, 255, 3 }, { 2, 6, 70, 60, 8, 0, 90, 4, 0, 255, 3 } }, 2, 7, 3, 120, 0 },
    /* 50 clarinete */       { { { 2, 4, 90, 82, 8, 0, 220, 4, 0, 255, 3 }, { 2, 8, 20, 20, 8, 0, 60, 4, 0, 255, 3 } }, 1, 7, 3, 150, 0 },
    /* 51 flauta */          { { { 2, 2, 26, 22, 7, 0, 230, 4, 0, 255, 4 }, { 4, 4, 10, 10, 7, 0, 60, 4, 0, 255, 4 } }, 2, 9, 14, 150, 0 },
    /* 52 flauta soplada */  { { { 2, 2, 18, 14, 7, 0, 220, 4, 0, 255, 5 }, { 2, 4, 14, 10, 7, 0, 80, 5, 0, 255, 5 } }, 3, 12, 46, 130, 0 },
    /* 53 silbido */         { { { 2, 2, 5, 5, 7, 0, 230, 4, 0, 255, 4 }, { 2, 2, 5, 5, 7, 0, 40, 4, 0, 255, 4 } }, 0, 18, 8, 200, 0 },
    /* 54 onda cuadrada */   { { { 2, 4, 130, 130, 0, 2, 160, 1, 0, 255, 3 }, { 2, 4, 120, 120, 0, 2, 140, 1, 0, 255, 3 } }, 8, 6, 0, 230, 0 },
    /* 55 diente de sierra */{ { { 2, 2, 170, 170, 0, 5, 160, 1, 0, 255, 3 }, { 2, 2, 160, 160, 0, 5, 150, 1, 0, 255, 3 } }, 10, 6, 0, 230, 0 },
    /* 56 quintas */         { { { 2, 2, 160, 150, 0, 5, 160, 1, 0, 255, 4 }, { 3, 3, 150, 140, 0, 4, 130, 1, 0, 255, 4 } }, 6, 4, 0, 200, 0 },
    /* 57 colchon calido */  { { { 2, 2, 70, 64, 0, 2, 180, 8, 0, 255, 9 }, { 2, 2, 60, 56, 0, 2, 180, 8, 0, 255, 9 } }, 14, 4, 0, 90, 0 },
    /* 58 colchon brillante*/{ { { 2, 4, 110, 60, 12, 2, 160, 3, 14, 170, 10 }, { 2, 7, 80, 30, 12, 0, 120, 0, 14, 90, 10 } }, 12, 4, 0, 230, 0 },
    /* 59 colchon que se mueve*/{ { { 2, 3, 100, 130, 13, 2, 160, 8, 0, 255, 10 }, { 2, 2, 60, 120, 13, 1, 150, 9, 0, 255, 10 } }, 16, 5, 6, 170, 0 },
    /* 60 efecto cristal */  { { { 2, 7, 80, 20, 11, 0, 170, 0, 13, 60, 10 }, { 6, 10, 60, 10, 10, 0, 100, 0, 12, 30, 10 } }, 10, 6, 0, 255, 0 },
    /* 61 sitar */           { { { 2, 2, 150, 80, 10, 5, 170, 0, 12, 0, 6 }, { 2, 6, 110, 60, 10, 2, 110, 0, 12, 0, 6 } }, 7, 0, 0, 240, 1 },
    /* 62 banjo */           { { { 2, 6, 110, 20, 6, 1, 190, 0, 9, 0, 4 }, { 2, 10, 70, 10, 5, 0, 110, 0, 8, 0, 4 } }, 4, 0, 0, 255, 1 },
    /* 63 gaita */           { { { 2, 4, 130, 130, 0, 3, 170, 3, 0, 255, 3 }, { 2, 6, 120, 120, 0, 2, 130, 3, 0, 255, 3 } }, 6, 5, 0, 230, 0 },
    /* 64 kalimba */         { { { 2, 11, 60, 0, 4, 0, 210, 0, 9, 0, 6 }, { 4, 8, 20, 0, 3, 0, 70, 0, 7, 0, 6 } }, 0, 0, 0, 230, 1 },
    /* 65 tambor melodico */ { { { 2, 3, 80, 0, 4, 0, 230, 0, 8, 0, 7 }, { 2, 5, 60, 0, 3, 0, 110, 0, 7, 0, 6 } }, 0, 0, 20, 170, 1 },
    /* 66 tambores metal */  { { { 2, 8, 70, 30, 8, 0, 200, 0, 10, 0, 8 }, { 4, 9, 60, 20, 8, 0, 120, 0, 10, 0, 8 } }, 8, 8, 0, 255, 1 },
    /* 67 plato al reves */  { { { 5, 13, 220, 220, 0, 3, 60, 11, 0, 255, 3 }, { 7, 17, 220, 220, 0, 3, 60, 11, 0, 255, 3 } }, 20, 0, 130, 255, 0 },
    /* 68 ruido de soplo */  { { { 2, 2, 5, 5, 0, 0, 14, 2, 6, 0, 4 }, { 2, 2, 5, 5, 0, 0, 10, 2, 6, 0, 4 } }, 0, 0, 160, 150, 0 },
    /* 69 mar, helicoptero */{ { { 1, 1, 5, 5, 0, 0, 8, 10, 0, 255, 11 }, { 1, 1, 5, 5, 0, 0, 8, 10, 0, 255, 11 } }, 0, 60, 200, 60, 0 },
    /* 70 pajaro, telefono */{ { { 8, 8, 40, 40, 0, 0, 160, 1, 9, 120, 5 }, { 9, 9, 40, 40, 0, 0, 120, 1, 9, 120, 5 } }, 30, 90, 0, 255, 0 },
    /* 71 disparo */         { { { 1, 3, 200, 0, 5, 5, 60, 0, 7, 0, 8 }, { 1, 5, 200, 0, 5, 5, 60, 0, 7, 0, 8 } }, 0, 0, 220, 170, 0 },
};
static const uint8_t GM_P[128] = { 0, 1, 1, 2, 3, 4, 5, 6,  7, 7, 7, 8, 9, 10, 11, 12,  13, 13, 14, 15, 16, 16, 17, 16,  18, 19, 20, 21, 22, 23, 24, 25,  26, 27, 28, 27, 29, 29, 30, 30,
    31, 31, 32, 32, 33, 35, 36, 37,  33, 34, 33, 34, 38, 38, 38, 39,  40, 41, 42, 43, 44, 45, 46, 46,  47, 47, 47, 47, 48, 48, 49, 50,  51, 51, 51, 51, 52, 52, 53, 53,
    54, 55, 53, 55, 24, 38, 56, 30,  58, 57, 55, 38, 57, 58, 57, 59,  60, 59, 60, 58, 60, 59, 60, 58,  61, 62, 62, 62, 64, 63, 31, 48,  66, 10, 66, 9, 65, 65, 65, 67,  68, 68, 69, 70, 70, 69, 69, 71 };
/* el MT-32 de Roland, anterior a la norma, tenia los sonidos en otro orden: a cual se parece mas cada uno */
static const uint8_t GM_MT32[128] = { 0, 1, 0, 4, 4, 5, 3, 7,  16, 17, 18, 16, 19, 19, 19, 21,  6, 6, 6, 7, 7, 7, 8, 112,  62, 62, 63, 63, 38, 39, 38, 39,  88, 90, 52, 92, 97, 99, 14, 54,
    102, 96, 53, 102, 81, 100, 14, 80,  48, 48, 49, 45, 41, 40, 42, 42,  43, 46, 45, 24, 25, 28, 27, 104,  32, 32, 34, 33, 36, 37, 35, 35,  79, 73, 72, 72, 74, 75, 64, 65,
    66, 67, 71, 71, 68, 69, 70, 22,  56, 59, 57, 57, 60, 60, 58, 61,  61, 11, 11, 98, 14, 9, 14, 13,  12, 107, 111, 77, 78, 78, 76, 76,  47, 117, 127, 118, 118, 116, 115, 119,  115, 112, 55, 124, 123, 0, 14, 117 };
struct gm_tam { uint16_t f0, f1; uint8_t pt, ton, td, rui, rd, lp, metal, pan; };      /* de f0 a f1 Hz en pt; ton y ruido, con lo que duran; lp: hasta donde llega el ruido (mas de 200: solo lo agudo) */
static const struct gm_tam GM_T[47] = {      /* de la nota 35 a la 81 */
    { 140, 46, 3, 255, 7, 40, 1, 60, 0, 64 }, { 170, 52, 3, 255, 6, 70, 1, 90, 0, 64 }, { 900, 800, 1, 255, 3, 120, 2, 180, 0, 64 }, { 240, 180, 2, 150, 5, 200, 6, 170, 0, 64 }, { 1000, 900, 1, 40, 1, 230, 6, 160, 0, 60 },
    { 300, 220, 2, 130, 4, 220, 5, 200, 0, 64 }, { 130, 80, 5, 235, 7, 40, 2, 70, 0, 30 }, { 430, 430, 0, 90, 3, 240, 3, 230, 1, 74 }, { 150, 95, 5, 235, 7, 40, 2, 70, 0, 42 }, { 430, 430, 0, 90, 3, 220, 4, 230, 1, 74 },
    { 175, 110, 5, 235, 7, 40, 2, 80, 0, 54 }, { 430, 430, 0, 90, 8, 220, 8, 230, 1, 74 }, { 205, 135, 5, 235, 7, 40, 2, 80, 0, 74 }, { 240, 160, 5, 235, 7, 40, 2, 90, 0, 86 }, { 380, 380, 0, 90, 11, 170, 11, 220, 1, 50 },
    { 285, 190, 5, 230, 7, 40, 2, 90, 0, 98 }, { 520, 520, 0, 90, 11, 60, 9, 240, 1, 84 }, { 330, 330, 0, 110, 10, 180, 10, 200, 1, 60 }, { 640, 640, 0, 130, 10, 40, 6, 240, 1, 84 }, { 1500, 1500, 0, 40, 6, 170, 6, 235, 1, 64 },
    { 470, 470, 0, 90, 10, 180, 10, 225, 1, 54 }, { 562, 540, 2, 230, 6, 0, 1, 200, 1, 64 }, { 410, 410, 0, 90, 11, 170, 11, 220, 1, 80 }, { 2400, 2400, 0, 70, 8, 150, 8, 230, 1, 64 }, { 560, 560, 0, 90, 11, 60, 9, 240, 1, 40 },
    { 420, 400, 2, 230, 5, 30, 1, 150, 0, 80 }, { 300, 285, 2, 230, 5, 30, 1, 150, 0, 80 }, { 340, 330, 1, 210, 3, 60, 1, 170, 0, 50 }, { 330, 320, 2, 230, 6, 30, 1, 150, 0, 46 }, { 210, 200, 2, 235, 6, 30, 1, 130, 0, 40 },
    { 520, 470, 3, 230, 7, 40, 2, 190, 0, 84 }, { 360, 320, 3, 230, 7, 40, 2, 190, 0, 84 }, { 900, 890, 0, 210, 6, 0, 1, 200, 1, 40 }, { 660, 650, 0, 210, 6, 0, 1, 200, 1, 40 }, { 3000, 3000, 0, 10, 2, 255, 4, 235, 0, 34 },
    { 3000, 3000, 0, 10, 2, 255, 4, 240, 0, 34 }, { 2300, 2350, 3, 200, 5, 20, 2, 220, 0, 100 }, { 2300, 2250, 5, 200, 8, 20, 4, 220, 0, 100 }, { 1600, 1600, 0, 20, 4, 170, 4, 210, 0, 100 }, { 1500, 1500, 0, 20, 7, 180, 7, 210, 0, 100 },
    { 2500, 2450, 0, 230, 3, 20, 1, 220, 0, 84 }, { 1250, 1200, 0, 235, 3, 20, 1, 200, 0, 96 }, { 900, 870, 0, 235, 4, 20, 1, 200, 0, 96 }, { 600, 900, 4, 200, 5, 20, 2, 170, 0, 44 }, { 700, 420, 6, 200, 7, 20, 2, 170, 0, 44 },
    { 5200, 5200, 0, 120, 4, 10, 2, 240, 1, 28 }, { 5200, 5200, 0, 120, 10, 10, 4, 240, 1, 28 } };

static int32_t gm_seno(uint32_t f) { uint32_t i = f >> 22, r = f >> 12 & 1023; int32_t a = GM_SEN[i], b = GM_SEN[(i + 1) & 1023]; return a + ((b - a) * (int32_t)r >> 10); }
/* el paso de un oscilador para una nota, en 1024 partes de semitono */
static uint32_t gm_paso(int32_t n)
{
    n = n < 0 ? 0 : n > 135 * 1024 ? 135 * 1024 : n; uint32_t o = (uint32_t)n / 12288, r = (uint32_t)n % 12288, i = r >> 6, a = GM_POT[i], b = GM_POT[i + 1];
    return (uint32_t)(((uint64_t)GM_NOTA0 * (a + ((b - a) * (r & 63) >> 6)) >> 16 << o) >> 8);     /* GM_NOTA0: la nota 0 (8,1758 Hz), con ocho bits de mas */
}
static uint32_t gm_k(uint32_t t, uint32_t largo) { uint32_t ms = GM_MS[t & 15] * largo >> 8, k = 42180u / (ms ? ms : 1); return k > 42000 ? 42000 : k ? k : 1; }      /* cuanto baja en un trozo, sobre 65536 */
static void gm_canal(struct gm_can *c) { uint8_t p = c->prog, b = c->bank; __builtin_memset(c, 0, sizeof *c); c->prog = p; c->bank = b; c->vol = 100; c->expr = 127; c->pan = 64; c->sala = 40; c->margen = 2 * 64; c->rpn = c->rpl = 127; }
void gm_reinicia(struct pc_midi *g) { __builtin_memset(g, 0, sizeof *g); g->azar = 0x1234567; for (int i = 0; i < 16; i++) gm_canal(&g->c[i]); }
static void gm_calla(struct pc_midi *g, int c, int ya) { for (int i = 0; i < GM_VOCES; i++) { struct gm_voz *v = &g->v[i]; if (v->viva && (c < 0 || v->can == c)) { if (ya) v->viva = 0; else { v->suelta = 1; v->sost = 0; } } } }
static struct gm_voz *gm_hueco(struct pc_midi *g)
{
    struct gm_voz *m = 0; uint32_t peor = 0;
    for (int i = 0; i < GM_VOCES; i++) {
        struct gm_voz *v = &g->v[i]; if (!v->viva) return v;
        uint32_t n = (g->edad - v->edad) + (v->suelta ? 100000u : 0) + (uint32_t)(65536 - (v->env[0] >> 8 > 65536 ? 65536 : v->env[0] >> 8)) / 4; if (!m || n > peor) { m = v; peor = n; }
    }
    return m;
}
static void gm_toca(struct pc_midi *g, uint32_t c, uint32_t n, uint32_t vel)
{
    struct gm_can *k = &g->c[c]; int perc = c == 9; if (perc && (n < 35 || n > 81)) return;
    if (perc && (n == 42 || n == 44 || n == 46)) for (int i = 0; i < GM_VOCES; i++) if (g->v[i].viva && g->v[i].perc && g->v[i].tecla == 46) g->v[i].suelta = 1;      /* los charles se callan entre ellos */
    for (int i = 0; i < GM_VOCES; i++) if (g->v[i].viva && !perc && g->v[i].can == c && g->v[i].tecla == n) { g->v[i].suelta = 1; g->v[i].sost = 0; }
    struct gm_voz *v = gm_hueco(g); __builtin_memset(v, 0, sizeof *v); v->viva = 1; v->can = (uint8_t)c; v->tecla = (uint8_t)n; v->vel = (uint8_t)vel; v->perc = (uint8_t)perc; v->edad = ++g->edad;
    v->ins = perc ? (uint8_t)(n - 35) : GM_P[(g->mt32 ? GM_MT32[k->prog & 127] : k->prog) & 127]; v->f[2] = v->f[3] = perc ? 0 : 0x15000000u; v->nenv = 1 << 24;
    if (perc) { v->env[0] = 1 << 24; v->x[0] = (uint32_t)GM_T[v->ins].f0 << 8; } else v->menv[0] = v->menv[1] = 1 << 24;
    g->callado = 0;
}
static void gm_mando(struct pc_midi *g, uint32_t c, uint32_t n, uint32_t d)
{
    struct gm_can *k = &g->c[c];
    switch (n) {
    case 0: k->bank = (uint8_t)d; break;
    case 1: k->mod = (uint8_t)d; break;
    case 6: if (!k->rpn && !k->rpl) k->margen = (uint16_t)((d > 24 ? 24 : d) * 64); break;
    case 7: k->vol = (uint8_t)d; break;
    case 10: k->pan = (uint8_t)d; break;
    case 11: k->expr = (uint8_t)d; break;
    case 64: k->pedal = d >= 64; if (!k->pedal) for (int i = 0; i < GM_VOCES; i++) if (g->v[i].viva && g->v[i].can == c && g->v[i].sost) { g->v[i].sost = 0; g->v[i].suelta = 1; } break;
    case 91: k->sala = (uint8_t)d; break;
    case 98: case 99: k->rpn = k->rpl = 127; break;
    case 100: k->rpl = (uint8_t)d; break;
    case 101: k->rpn = (uint8_t)d; break;
    case 120: gm_calla(g, (int)c, 1); break;
    case 121: { uint8_t v = k->vol, p = k->pan; gm_canal(k); k->vol = v; k->pan = p; break; }
    case 123: case 124: case 125: case 126: case 127: gm_calla(g, (int)c, 0); break;
    default: break;
    }
}
static void gm_orden(struct pc_midi *g)
{
    uint32_t c = g->est & 15, a = g->dato[0], b = g->dato[1];
    switch (g->est >> 4) {
    case 9: if (b) { gm_toca(g, c, a, b); break; }
    /* fallthrough */
    case 8: for (int i = 0; i < GM_VOCES; i++) { struct gm_voz *v = &g->v[i]; if (v->viva && v->can == c && v->tecla == a && !v->suelta && !v->perc) { if (g->c[c].pedal) v->sost = 1; else v->suelta = 1; } } break;
    case 11: gm_mando(g, c, a, b); break;
    case 12: g->c[c].prog = (uint8_t)a; break;
    case 14: g->c[c].rueda = (int16_t)((int)(a | b << 7) - 8192); break;
    default: break;
    }
}
void gm_byte(struct pc_midi *g, uint8_t b)
{
    if (b >= 0xF8) { if (b == 0xFF) gm_calla(g, -1, 1); return; }                /* reloj y demas: no cuentan */
    if (b == 0xF0) { g->sysex = 1; g->sxn = 0; g->est = 0; return; }
    if (g->sysex) {
        if (b < 0x80) { if (g->sxn < sizeof g->sx) g->sx[g->sxn++] = b; return; }
        const uint8_t *s = g->sx; g->sysex = 0;
        if (g->sxn >= 4 && s[0] == 0x7E && s[2] == 9 && s[3] == 1) gm_reinicia(g);                                    /* General MIDI */
        else if (g->sxn >= 7 && s[0] == 0x41 && s[2] == 0x42 && s[3] == 0x12 && s[4] == 0x40 && !s[5] && s[6] == 0x7F) gm_reinicia(g);      /* el de Roland GS */
        else if (g->sxn >= 4 && s[0] == 0x41 && s[2] == 0x16 && s[3] == 0x12 && !g->mt32) { gm_reinicia(g); g->mt32 = 1; for (int i = 0; i < 16; i++) g->c[i].margen = 12 * 64; }   /* el programa cree que hay un MT-32 */
        if (b == 0xF7) return;
    }
    if (b & 0x80) { g->est = b < 0xF0 ? b : 0; g->nd = 0; return; }
    if (!g->est) return;
    g->dato[g->nd++] = b; if (g->nd < ((g->est >> 5) == 6 ? 1 : 2)) return;      /* Cx y Dx: un dato */
    g->nd = 0; gm_orden(g);
}
static uint32_t gm_azar(struct pc_midi *g) { g->azar ^= g->azar << 13; g->azar ^= g->azar >> 17; g->azar ^= g->azar << 5; return g->azar; }
/* las cuentas de una voz para el trozo que viene. 0: se ha acabado */
static int gm_cuentas(struct pc_midi *g, struct gm_voz *v)
{
    const struct gm_can *k = &g->c[v->can]; uint32_t vol = (uint32_t)k->vol * k->expr / 127, vv = v->vel; vol = vol * vol / 127; vv = (vv * vv / 127 + vv) / 2; vol = vol * vv;      /* hasta 16129 */
    uint32_t pan = v->perc ? GM_T[v->ins].pan : k->pan; v->g[0] = (int32_t)(vol * GM_RAIZ[127 - pan] >> 14); v->g[1] = (int32_t)(vol * GM_RAIZ[pan] >> 14);
    v->amp[0] = v->amp2[0]; v->amp[1] = v->amp2[1];
    if (v->perc) {
        const struct gm_tam *t = &GM_T[v->ins]; uint32_t f1 = (uint32_t)t->f1 << 8; if (t->pt) v->x[0] = v->x[0] + (uint32_t)((int32_t)(((int64_t)f1 - v->x[0]) * (int32_t)gm_k(t->pt, 100) >> 16)); else v->x[0] = f1;
        uint32_t s = v->suelta && v->tecla == 46 ? 40 : 256; v->env[0] -= (int32_t)((uint64_t)(uint32_t)v->env[0] * gm_k(t->td, s) >> 16); v->nenv -= (int32_t)((uint64_t)(uint32_t)v->nenv * gm_k(t->rd, s) >> 16);
        v->inc[0] = (uint32_t)(((uint64_t)v->x[0] << 24) / PCS_HZ); v->inc[1] = (uint32_t)((uint64_t)v->inc[0] * 362 >> 8); v->inc[2] = (uint32_t)((uint64_t)v->inc[0] * 707 >> 8);
        v->amp2[0] = (v->env[0] >> 12) * t->ton >> 4; v->amp2[1] = (v->nenv >> 12) * t->rui >> 4; return v->env[0] > 1 << 13 || v->nenv > 1 << 13;
    }
    const struct gm_ins *I = &GM_B[v->ins]; int32_t n = v->tecla * 64 + (int32_t)k->rueda * k->margen / 8192, vib = I->vib + k->mod / 5, viva = 0;
    int32_t l = gm_seno(g->lfo + v->can * 0x10000000u);
    if (v->x[1] < 400) v->x[1]++;                                               /* el vibrato entra poco a poco */
    n = n * 16 + (l * vib >> 11) * (int32_t)v->x[1] / 400;                      /* en milesimas y pico de semitono: 1024 */
    uint32_t largo = I->cuerda ? GM_LARGO[v->tecla] : 256;
    for (int p = 0; p < 2; p++) {
        const struct gm_par *q = &I->p[p]; int32_t m = n + (p ? I->det : -(int32_t)I->det) * 5; uint32_t base = gm_paso(m);
        v->inc[p * 2] = (uint32_t)((uint64_t)base * q->rc >> 1); v->inc[p * 2 + 1] = (uint32_t)((uint64_t)base * q->rm >> 1);
        if (v->suelta) v->env[p] -= (int32_t)((uint64_t)(uint32_t)v->env[p] * gm_k(q->rl, I->cuerda ? 160 : 100) >> 16) + 16;
        else if (!(v->fb[p] & 1)) {            /* sube (el bit 0 de fb dice que ya ha llegado) */
            v->env[p] += (int32_t)((1u << 24) * 644ull / 1000u / GM_MS[q->at]); if (v->env[p] >= 1 << 24) { v->env[p] = 1 << 24; v->fb[p] |= 1; }
        } else { int32_t d = (int32_t)((uint32_t)q->su << 16); if (v->env[p] > d) v->env[p] -= (int32_t)((uint64_t)(uint32_t)(v->env[p] - d) * gm_k(q->dc, largo) >> 16) + 1; }
        if (v->env[p] < 0) v->env[p] = 0;
        { int32_t d = (int32_t)(((uint32_t)q->ids << 16) / (q->idx ? q->idx : 1)) << 8; v->menv[p] += (int32_t)((int64_t)(d - v->menv[p]) * (int32_t)gm_k(q->md, largo) >> 16); }
        v->amp2[p] = (v->env[p] >> 12) * q->niv >> 4; if (v->env[p] > 1 << 13) viva = 1;
    }
    return viva || !(v->fb[0] & 1);
}
static void gm_voz(struct pc_midi *g, struct gm_voz *v, int32_t (*o)[2])
{
    int viva = gm_cuentas(g, v); int32_t a0 = v->amp[0] << 8, a1 = v->amp[1] << 8, d0 = ((v->amp2[0] << 8) - a0) / (int32_t)GM_TROZO, d1 = ((v->amp2[1] << 8) - a1) / (int32_t)GM_TROZO; const int32_t gi = v->g[0], gd = v->g[1];
    if (v->perc) {
        const struct gm_tam *t = &GM_T[v->ins]; int32_t kl = t->lp > 200 ? 90 : t->lp;
        for (uint32_t i = 0; i < GM_TROZO; i++) {
            a0 += d0; a1 += d1; v->f[0] += v->inc[0]; int32_t s;
            if (t->metal) { v->f[1] += v->inc[1]; v->f[2] += v->inc[2]; int32_t m = gm_seno(v->f[1] + (uint32_t)gm_seno(v->f[2]) * 60000u); s = gm_seno(v->f[0] + (uint32_t)m * 70000u); } else s = gm_seno(v->f[0]);
            int32_t r = (int32_t)(gm_azar(g) >> 16) - 32768; v->lp += (r - v->lp) * kl >> 8; r = t->lp > 200 ? r - v->lp : v->lp + (v->lp >> 1);
            s = (s * (a0 >> 8) >> 16) + (r * (a1 >> 8) >> 16); o[i][0] += s * gi >> 11; o[i][1] += s * gd >> 11;
        }
    } else {
        const struct gm_ins *I = &GM_B[v->ins]; uint32_t br = 90 + v->vel * 13u / 10u, alto = GM_AGUDO[v->tecla];      /* mas fuerte, mas brillante; y las agudas, menos, que no se salgan */
        uint32_t x0 = (uint32_t)((uint64_t)((uint32_t)v->menv[0] >> 8) * I->p[0].idx * br * alto >> 23), x1 = (uint32_t)((uint64_t)((uint32_t)v->menv[1] >> 8) * I->p[1].idx * br * alto >> 23);
        int32_t f0 = I->p[0].fb, f1 = I->p[1].fb, kl = I->lp + (v->vel >> 2), rn = I->ruido, en = v->env[0] >> 8; if (kl > 255) kl = 256;
        if (v->inc[1] > 0x66000000u) x0 = 0;
        if (v->inc[3] > 0x66000000u) x1 = 0;
        int32_t gan = GM_GAN[v->ins], u0 = v->fb[0] >> 1, u1 = v->fb[1] >> 1;
        for (uint32_t i = 0; i < GM_TROZO; i++) {
            a0 += d0; a1 += d1; v->f[0] += v->inc[0]; v->f[1] += v->inc[1]; v->f[2] += v->inc[2]; v->f[3] += v->inc[3];
            u0 = gm_seno(v->f[1] + (uint32_t)(u0 * f0) * 4000u); u1 = gm_seno(v->f[3] + (uint32_t)(u1 * f1) * 4000u);
            int32_t s = (gm_seno(v->f[0] + (uint32_t)u0 * x0) * (a0 >> 8) >> 16) + (gm_seno(v->f[2] + (uint32_t)u1 * x1) * (a1 >> 8) >> 16);
            if (rn) s += (((int32_t)(gm_azar(g) >> 18) - 8192) * en >> 16) * rn >> 6;
            v->lp += (s - v->lp) * kl >> 8; s = v->lp * gan >> 6; o[i][0] += s * gi >> 12; o[i][1] += s * gd >> 12;
        }
        v->fb[0] = (v->fb[0] & 1) | u0 * 2; v->fb[1] = (v->fb[1] & 1) | u1 * 2;
    }
    if (!viva) v->viva = 0;
}
/* la sala: cuatro ecos con sus vueltas y dos que los emborronan */
static void gm_sala(struct pc_midi *g, int32_t e, int32_t *o)
{
    static const uint16_t L[4] = { 1693, 1877, 2053, 2309 }, T[2] = { 347, 113 }; int32_t s = 0, d = 0; uint32_t n = g->sp++;
    for (int i = 0; i < 4; i++) { int16_t *q = &g->pe[i][n % L[i]]; int32_t y = *q; g->pd[i] += (y - g->pd[i]) * 150 >> 8; int32_t w = e + (g->pd[i] * 203 >> 8); *q = (int16_t)(w > 32767 ? 32767 : w < -32768 ? -32768 : w); s += y; d += i & 1 ? -y : y; }
    for (int i = 0; i < 2; i++) { int16_t *q = &g->pt[i][n % T[i]]; int32_t y = *q, w = s / 2 + (y >> 1); *q = (int16_t)(w > 32767 ? 32767 : w < -32768 ? -32768 : w); s = y * 2 - w; }
    o[0] += (s + d / 2) >> 2; o[1] += (s - d / 2) >> 2;
}
void gm_par(struct pc_midi *g, int32_t *o)
{
    uint32_t i = g->i++ % GM_TROZO;
    if (!i) {
        int32_t b[GM_TROZO][2], se[GM_TROZO][2]; int hay = 0; __builtin_memset(b, 0, sizeof b); __builtin_memset(se, 0, sizeof se); g->lfo += GM_VIB * GM_TROZO;
        for (int k = 0; k < GM_VOCES; k++) if (g->v[k].viva) {
            int32_t t[GM_TROZO][2]; __builtin_memset(t, 0, sizeof t); int32_t s = g->c[g->v[k].can].sala; hay = 1; gm_voz(g, &g->v[k], t);
            for (uint32_t j = 0; j < GM_TROZO; j++) { b[j][0] += t[j][0]; b[j][1] += t[j][1]; se[j][0] += (t[j][0] + t[j][1]) * s >> 9; }
        }
        g->callado = hay ? 0 : g->callado + 1;                                  /* tres segundos sin nada: ya no hace falta ni la sala */
        for (uint32_t j = 0; j < GM_TROZO; j++) {
            if (g->callado < 4600) gm_sala(g, se[j][0], b[j]);
            for (int k = 0; k < 2; k++) { int32_t x = b[j][k]; g->dc[k] += (x * 256 - g->dc[k]) >> 9; x -= g->dc[k] >> 8; if (x > 20000) x = 20000 + (x - 20000) / 4; else if (x < -20000) x = -20000 + (x + 20000) / 4; g->bloque[j][k] = (int16_t)(x > 32767 ? 32767 : x < -32768 ? -32768 : x); }
        }
    }
    o[0] = g->bloque[i][0]; o[1] = g->bloque[i][1];
}
