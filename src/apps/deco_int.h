/* SOMA_731_DECONSTRUCTOR: lo que comparten deco.c y el codigo de cada consola (deco_gb.c). No es para fuera. */
#ifndef SOMA_DECO_INT_H
#define SOMA_DECO_INT_H
#include <stdint.h>
#include "deco.h"

/* texto que crece */
struct tx { char *d; uint32_t n, cap; int err; };
void tx_pon(struct tx *t, const char *s);
void tx_c(struct tx *t, char c);
void tx_num(struct tx *t, int64_t v);
void tx_hex(struct tx *t, uint32_t v, int dig);
void tx_sha(struct tx *t, const uint8_t *d, uint32_t n);
void tx_libera(struct tx *t);
uint32_t dl(const char *s);
void dcp(char *d, const char *s, uint32_t cap);
int  dig(const char *a, const char *b);
void dzero(void *p, uint32_t n);
void dmov(void *d, const void *s, uint32_t n);
void derr(char *err, uint32_t cap, const char *a, const char *b, const char *c);

/* los archivos de la carpeta, en memoria mientras se hace */
#define MFS_MAX 4096
struct mfs_a { char ruta[96]; uint8_t *d; uint32_t n; };
struct mfs { struct mfs_a a[MFS_MAX]; uint32_t n; };
int  mfs_pon(struct mfs *m, const char *ruta, uint8_t *d, uint32_t n);          /* d pasa a ser de m */
int  mfs_texto(struct mfs *m, const char *ruta, struct tx *t);                  /* el texto pasa a ser de m */
int  mfs_png(struct mfs *m, const char *ruta, const uint32_t *px, uint32_t w, uint32_t h);
void mfs_libera(struct mfs *m);

/* tiles */
enum { TEJA_2BPP = 0, TEJA_4BPP = 1, TEJA_NES = 2, TEJA_SMS = 3, TEJA_SNES = 4, TEJA_PCESPR = 5, TEJA_GBA = 6, TEJA_1BPP = 7, TEJA_A78 = 8, TEJA_A78H = 9, TEJA_NEOFIX = 10, TEJA_NEOSPR = 11, TEJA_NGP = 12 };   /* SOMA_777: la NES: 2 bits en dos planos de 8 bytes; SOMA_778: 4 planos por fila;
                                                                                       SOMA_779: la SNES: los planos 0 y 1 por filas (16 bytes) y luego el 2 y el 3;
                                                                                       SOMA_780: los sprites de la PC Engine, de 16x16 (4 planos de 16 palabras);
                                                                                       SOMA_781: la GBA: 4 bits por pixel, el de la izquierda en los 4 bajos;
                                                                                       SOMA_782: 1 bit, un byte por fila (los jugadores de la Atari 2600) */
/* SOMA_787_DECO_NG: la Neo Geo: TEJA_NEOFIX, la capa fija (8x8, 4 bits, 32 bytes en columnas de dos pixeles) y TEJA_NEOSPR, los
 * sprites (16x16, 4 bits, 128 bytes: la ROM C con C1 y C2 entrelazadas; la mitad derecha primero) */
/* SOMA_786_DECO_A78: TEJA_A78 y TEJA_A78H son las paginas de MARIA (no son tiles: ver incpng en deco.c). Una fila de una hoja de
 * graficos del 7800 -> pixeles y al reves: 2 bits por pixel (a78, 4 por byte) o 1 (a78h, 8) */
void a78_fila_px(int fmt, const uint8_t *b, uint32_t n, uint32_t *px);
int  a78_fila_bytes(int fmt, const uint32_t *px, uint32_t n, uint8_t *b);
void teja_lee(int fmt, const uint8_t *b, uint8_t *idx);                          /* bytes -> 64 indices (256 si el lado es 16) */
int  teja_lado(int fmt);                                                         /* SOMA_780: 8, o 16 (TEJA_PCESPR) */
void teja_pon(int fmt, const uint8_t *idx, uint8_t *b);
uint32_t teja_bytes(int fmt);
int  teja_colores(int fmt);
int  color_cerca(uint32_t c, const uint32_t *col, int n);
uint32_t fnv(const uint8_t *p, uint32_t n);
uint32_t *hoja_hace(int fmt, const uint8_t *d, uint32_t ntejas, const uint32_t *col, uint32_t *w, uint32_t *h);

/* el ensamblador */
enum { ENS_LR = 1, ENS_68K = 2, ENS_6502 = 3, ENS_Z80 = 4, ENS_65816 = 5, ENS_HUC = 6, ENS_ARM = 7, ENS_V30 = 8, ENS_C02 = 9, ENS_SH2 = 10, ENS_T900 = 11 };   /* SOMA_788: el V30MZ de la WonderSwan */   /* SOMA_779: el 65C816; SOMA_780: el HuC6280; SOMA_781: el ARM7TDMI (modo: arm/thumb) */
struct simbolo { char nombre[40]; int32_t v; };
struct ens {
    const struct deco_es *es;
    int cpu, big, pasada, modo;                                          /* SOMA_781: modo, 0 ARM y 1 Thumb (las directivas arm y thumb) */
    uint8_t *rom, *escrito; uint32_t rom_tam;
    uint32_t rpos, pc;
    struct simbolo *sim; uint32_t sim_cap, sim_n;
    const char *archivo; uint32_t linea;
    int err_ya, falta; char falta_n[40];
    char err[200];
};
/* SOMA_1434_NEOGEO_DESMONTADO: quien quiera enterarse de lo que se va montando (0: nadie). instr: cada instruccion del 68000, en la ultima pasada; nombre:
 * cada etiqueta del 68000 y cada "nombre equ valor"; ya: los bytes de un archivo de dibujos o de datos, si ya los sabe (1 y en o; 0, se leen) */
struct deco_mira {
    void *ctx;
    void (*instr)(void *ctx, const char *archivo, uint32_t linea, uint32_t pc, const char *txt, const uint8_t *o, int n);
    void (*nombre)(void *ctx, const char *n, uint32_t v);
    int  (*ya)(void *ctx, const char *ruta, uint32_t off, uint8_t *o, uint32_t n);
};
extern const struct deco_mira *deco_mira;
int  ens_monta(struct ens *e, const char *const *archivos, uint32_t narch);
void ens_libera(struct ens *e);
int  vistas_aplica(const struct deco_es *es, uint8_t *rom, uint32_t rom_tam, uint32_t *cambios, char *err, uint32_t cap);
int  texto_valor(const uint8_t *t, uint32_t n, const char *clave, char *o, uint32_t cap);

/* la Game Boy (deco_gb.c). intento: 0 con etiquetas, 1 sin etiquetas, 2 todo como datos (si la vuelta no sale) */
int  deco_gb_deshace(int sis, const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                     struct mfs *m, struct deco_res *r, char *err, uint32_t cap, int intento, void **captura);
void deco_gb_suelta(void *captura);                                              /* la partida jugada, al acabar todos los intentos */
void deco_gb_sumas(uint8_t *rom, uint32_t n);                                    /* las sumas de la cabecera */
/* SOMA_734_DECONSTRUCTOR_MD: la Mega Drive (deco_md.c) y el 68000 (deco_68k.c) */
int  deco_md_deshace(const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                     struct mfs *m, struct deco_res *r, char *err, uint32_t cap, int intento, void **captura);
void deco_md_suelta(void *captura);
void deco_md_sumas(uint8_t *rom, uint32_t n);                                    /* la suma de la cabecera de Sega ($18E) */
int  m68_dis(const uint8_t *b, uint32_t n, uint32_t pc, char *o, uint32_t cap, const char *(*etiqueta)(void *, uint32_t), void *ctx, uint32_t *destino);
int  m68_ensambla(const char *lin, uint32_t pc, int (*sim)(void *, const char *, int32_t *), void *ctx, uint8_t *out, const char **err);
/* SOMA_777_DECO_NES: la NES (deco_nes.c) y el 6502 (deco_6502.c). flujo: 0 sigue, 1 salta y sigue, 2 no sigue */
int  deco_nes_deshace(const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                      struct mfs *m, struct deco_res *r, char *err, uint32_t cap, int intento, void **captura);
void deco_nes_suelta(void *captura);
int  m65_largo(const uint8_t *b, uint32_t n);
int  m65_dis(const uint8_t *b, uint32_t n, uint16_t pc, char *o, uint32_t cap, const char *(*etiqueta)(void *, uint16_t), void *ctx, uint16_t *destino, int *flujo);
int  m65_ensambla(const char *lin, uint16_t pc, int (*sim)(void *, const char *, int32_t *), void *ctx, uint8_t *out, const char **err);
/* SOMA_778_DECO_SMS: la Master System y la Game Gear (deco_sms.c) y el Z80 (deco_z80.c). z80_flujo: DECO_FL_* */
int  deco_sms_deshace(int sis, const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                      struct mfs *m, struct deco_res *r, char *err, uint32_t cap, int intento, void **captura);
void deco_sms_suelta(void *captura);
void deco_sms_sumas(uint8_t *rom, uint32_t n);                                   /* la suma de la cabecera TMR SEGA */
int  z80_largo(const uint8_t *p, uint32_t n);
int  z80_dis(const uint8_t *p, uint32_t n, uint16_t pc, char *o, uint32_t cap, const char *(*etiqueta)(void *, uint16_t), void *ctx);
int  z80_flujo(const uint8_t *p, uint32_t n, uint16_t pc, uint16_t *destino);
int  z80_ensambla(const char *lin, uint16_t pc, int (*sim)(void *, const char *, int32_t *), void *ctx, uint8_t *out, const char **err);
/* SOMA_779_DECO_SNES: la Super Nintendo (deco_snes.c) y el 65C816 (deco_65816.c). m8/x8: los inmediatos de A y de X/Y son de 8
 * bits (las banderas M y X); destino: el del salto (24 bits) o 0xFFFFFFFF; flujo: DECO_FL_* */
int  deco_snes_deshace(const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                       struct mfs *m, struct deco_res *r, char *err, uint32_t cap, int intento, void **captura);
void deco_snes_suelta(void *captura);
void deco_snes_sumas(uint8_t *rom, uint32_t n);                                  /* la suma de la cabecera y su complemento */
int  m816_largo(const uint8_t *b, uint32_t n, int m8, int x8);
int  m816_dis(const uint8_t *b, uint32_t n, uint32_t pc, int m8, int x8, char *o, uint32_t cap, const char *(*etiqueta)(void *, uint32_t), void *ctx, uint32_t *destino, int *flujo);
int  m816_ensambla(const char *lin, uint32_t pc, int (*sim)(void *, const char *, int32_t *), void *ctx, uint8_t *out, const char **err);
/* SOMA_780_DECO_PCE: la PC Engine (deco_pce.c) y el HuC6280 (deco_huc.c) */
int  deco_pce_deshace(const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                      struct mfs *m, struct deco_res *r, char *err, uint32_t cap, int intento, void **captura);
void deco_pce_suelta(void *captura);
void deco_ng_al_reves(uint8_t *rom, uint32_t n);                                 /* SOMA_1421: los bytes de cada palabra de la ROM P de un .neo */
void deco_pce_al_reves(uint8_t *rom, uint32_t n);                                /* los bits de cada byte, al reves (sin la cabecera de copiadora) */
int  huc_largo(const uint8_t *b, uint32_t n);
int  huc_dis(const uint8_t *b, uint32_t n, uint16_t pc, char *o, uint32_t cap, const char *(*etiqueta)(void *, uint16_t), void *ctx, uint16_t *destino, int *flujo);
int  huc_ensambla(const char *lin, uint16_t pc, int (*sim)(void *, const char *, int32_t *), void *ctx, uint8_t *out, const char **err);
/* SOMA_781_DECO_GBA: la Game Boy Advance (deco_gba.c) y el ARM7TDMI (deco_arm.c). modo: 0 ARM, 1 Thumb */
int  deco_gba_deshace(const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                      struct mfs *m, struct deco_res *r, char *err, uint32_t cap, int intento, void **captura);
void deco_gba_suelta(void *captura);
void deco_gba_sumas(uint8_t *rom, uint32_t n);                                   /* el byte de comprobacion de la cabecera ($BD) */
int  arm_dis(const uint8_t *b, uint32_t n, uint32_t pc, int modo, char *o, uint32_t cap, const char *(*etiqueta)(void *, uint32_t), void *ctx, uint32_t *destino, int *flujo);
int  arm_ensambla(const char *lin, uint32_t pc, int modo, int (*sim)(void *, const char *, int32_t *), void *ctx, uint8_t *out, const char **err);
/* SOMA_782_DECO_A26: la Atari 2600 (deco_a26.c; el 6507 es el 6502 de deco_6502.c) */
int  deco_a26_deshace(const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                      struct mfs *m, struct deco_res *r, char *err, uint32_t cap, int intento, void **captura);
void deco_a26_suelta(void *captura);
/* SOMA_783_DECO_SG: la SG-1000 (deco_sg.c; el Z80 de deco_z80.c y los patrones de un bit del TMS9918, TEJA_1BPP) */
int  deco_sg_deshace(const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                     struct mfs *m, struct deco_res *r, char *err, uint32_t cap_err, int intento, void **captura);
void deco_sg_suelta(void *captura);
/* SOMA_784_DECO_MSX: los cartuchos del MSX (deco_msx.c; el TMS9918 como en la SG-1000) */
int  deco_msx_deshace(const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                      struct mfs *m, struct deco_res *r, char *err, uint32_t cap_err, int intento, void **captura);
void deco_msx_suelta(void *captura);
/* SOMA_785_DECO_CV: la ColecoVision (deco_cv.c; como la SG-1000, con la BIOS del jugador por deco_pide_bios) */
int  deco_cv_deshace(const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                     struct mfs *m, struct deco_res *r, char *err, uint32_t cap_err, int intento, void **captura);
void deco_cv_suelta(void *captura);
/* SOMA_786_DECO_A78: el Atari 7800 (deco_a78.c; el 6502 de deco_6502.c y las hojas de paginas de MARIA, incpng a78) */
int  deco_a78_deshace(const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                      struct mfs *m, struct deco_res *r, char *err, uint32_t cap_err, int intento, void **captura);
void deco_a78_suelta(void *captura);
/* SOMA_787_DECO_NG: la Neo Geo (deco_ng.c; el 68000 de deco_68k.c, el Z80 de deco_z80.c, TEJA_NEOFIX y TEJA_NEOSPR) */
int  deco_ng_deshace(const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                     struct mfs *m, struct deco_res *r, char *err, uint32_t cap_err, int intento, void **captura);
void deco_ng_suelta(void *captura);
/* SOMA_788_DECO_WS: el NEC V30MZ (deco_v30.c). destino: el del salto cercano (16 bits) o 0x10000000 | la direccion lineal de uno
 * lejano, o 0xFFFFFFFF; flujo: DECO_FL_* */
int  v30_dis(const uint8_t *b, uint32_t n, uint16_t ip, char *o, uint32_t cap, const char *(*etiqueta)(void *, uint32_t), void *ctx, uint32_t *destino, int *flujo);
int  v30_largo(const uint8_t *b, uint32_t n);
int  v30_ensambla(const char *lin, uint16_t ip, int (*sim)(void *, const char *, int32_t *), void *ctx, uint8_t *out, const char **err);
int  deco_ws_deshace(const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                     struct mfs *m, struct deco_res *r, char *err, uint32_t cap_err, int intento, void **captura);
void deco_ws_suelta(void *captura);
void deco_ws_sumas(uint8_t *rom, uint32_t n);                                    /* la suma de los ultimos 2 bytes */
/* SOMA_789_DECO_LYNX: el Atari Lynx (deco_lynx.c; el 65SC02: el HuC6280 de deco_huc.c sin lo de Hudson ni Rockwell) */
int  c02_dis(const uint8_t *b, uint32_t n, uint16_t pc, char *o, uint32_t cap, const char *(*etiqueta)(void *, uint16_t), void *ctx, uint16_t *destino, int *flujo);
int  c02_ensambla(const char *lin, uint16_t pc, int (*sim)(void *, const char *, int32_t *), void *ctx, uint8_t *out, const char **err);
int  deco_lynx_deshace(const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                       struct mfs *m, struct deco_res *r, char *err, uint32_t cap_err, int intento, void **captura);
void deco_lynx_suelta(void *captura);
/* los datos de un sprite: px de ancho_max por fila (0xFF fuera de la linea); lq, las lineas de cada cuadrante; bytes, lo que ocupa */
int  lnx_spr_lee(const uint8_t *d, uint32_t n, int bpp, int lit, uint8_t *px, uint32_t ancho_max, uint32_t lineas_max, uint32_t *w, uint32_t *h, int *nq, uint32_t *lq, uint32_t *bytes);
int  lnx_spr_hace(const uint8_t *px, uint32_t w, uint32_t h, int bpp, int lit, int nq, const uint32_t *lq, uint8_t *o, uint32_t cap);
/* SOMA_889_DECO_MD_COMPRIMIDOS: Nemesis y Kosinski (deco_md.c): leen (bytes de salida, o -1 si no es eso) y hacen (bytes, o -1) */
int  md_nem_lee(const uint8_t *d, uint32_t n, uint8_t *o, uint32_t cap, uint32_t *usados, int estricto);
int  md_nem_hace(const uint8_t *tejas_4bpp, uint32_t tejas, uint8_t *o, uint32_t cap);
int  md_kos_lee(const uint8_t *d, uint32_t n, uint8_t *o, uint32_t cap, uint32_t *usados);
int  md_kos_hace(const uint8_t *in, uint32_t n, uint8_t *o, uint32_t cap);
int  md_slz_lee(const uint8_t *d, uint32_t n, uint8_t *o, uint32_t cap, uint32_t *usados);   /* SOMA_899_DECO_SLZ */
int  md_slz_hace(const uint8_t *in, uint32_t n, uint8_t *o, uint32_t cap);
uint32_t lnx_gris(int bpp, int v);                                               /* el gris de un color (0xFF: fuera de la linea) */
/* SOMA_790_DECO_32X: el 32X (deco_32x.c; la 68000 de deco_68k.c y el SH-2 de deco_sh2.c). El SH-2: 2 bytes (big endian) o 0;
 * destino: el del salto o la llamada (0xFFFFFFFF si no se sabe); flujo: DECO_FL_*; sh2_retardo: 1 si lleva ranura de retardo */
int  sh2_dis(const uint8_t *b, uint32_t n, uint32_t pc, char *o, uint32_t cap, const char *(*etiqueta)(void *, uint32_t), void *ctx, uint32_t *destino, int *flujo);
int  sh2_retardo(const uint8_t *b);
int  sh2_ensambla(const char *lin, uint32_t pc, int (*sim)(void *, const char *, int32_t *), void *ctx, uint8_t *out, const char **err);
int  deco_32x_deshace(const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                      struct mfs *m, struct deco_res *r, char *err, uint32_t cap_err, int intento, void **captura);
void deco_32x_suelta(void *captura);
/* SOMA_791_DECO_C64: el Commodore 64 (deco_c64.c; el 6510 es el 6502 de deco_6502.c). Los sprites: c64_spr_png/c64_spr_bytes */
int  deco_c64_deshace(const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                      struct mfs *m, struct deco_res *r, char *err, uint32_t cap_err, int intento, void **captura);
void deco_c64_suelta(void *captura);
const char *deco_c64_ext(const uint8_t *d, uint32_t n);                          /* "crt", "t64", "d64" o "prg" */
uint32_t c64_spr_gris(int mc, int v);
void c64_spr_png(const uint8_t *d, int mc, uint32_t *px, uint32_t w, uint32_t x0);
void c64_spr_bytes(const uint32_t *px, uint32_t w, uint32_t x0, int mc, uint8_t *d);
/* SOMA_792_DECO_CPC: el Amstrad CPC (deco_cpc.c; el Z80 de deco_z80.c) */
int  deco_cpc_deshace(const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                      struct mfs *m, struct deco_res *r, char *err, uint32_t cap_err, int intento, void **captura);
void deco_cpc_suelta(void *captura);
const char *deco_cpc_ext(const uint8_t *d, uint32_t n);                          /* "sna" o "dsk" */
/* SOMA_793_DECO_NGP: la Neo Geo Pocket (deco_ngp.c; el TLCS-900/H de deco_t900.c): de bytes a texto (0 si no es una instruccion
 * que se pueda escribir; destino: el del salto o 0xFFFFFFFF; flujo: DECO_FL_*) y de texto a bytes */
int  t900_dis(const uint8_t *b, uint32_t n, uint32_t pc, char *o, uint32_t cap, const char *(*etiqueta)(void *, uint32_t), void *ctx, uint32_t *destino, int *flujo);
int  t900_largo(const uint8_t *b, uint32_t n);
int  t900_ensambla(const char *lin, uint32_t pc, int (*sim)(void *, const char *, int32_t *), void *ctx, uint8_t *out, const char **err);
int  deco_ngp_deshace(const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                      struct mfs *m, struct deco_res *r, char *err, uint32_t cap_err, int intento, void **captura);
void deco_ngp_suelta(void *captura);
const char *deco_ngp_ext(const uint8_t *d, uint32_t n);                          /* "ngp" o "ngc" (la de color) */
#endif
