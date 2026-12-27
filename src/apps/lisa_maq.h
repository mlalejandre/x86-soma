/* SOMA_1251_LISA: el Apple Lisa 2/5 (1984), dentro de SOMA MAC: un 68000 a 5 MHz con su propia MMU de segmentos, 2 MB, pantalla de 720 x 364, el teclado, el raton y
 * el reloj por su microcontrolador (el COPS), una disquetera de 400 KB que lleva otro procesador (se imita por lo que se le pide, no por dentro), un disco ProFile
 * por el puerto paralelo y el altavoz. Puro: los sectores los pide fuera, como ap_maq.h. La ROM (16 KB) la pone el autor. Escrito con el manual de Apple, el listado
 * de la ROM que Apple publico y las descripciones de la placa. */
#ifndef SOMA_LISA_MAQ_H
#define SOMA_LISA_MAQ_H
#include <stdint.h>
#include "md_m68k.h"
#define LISA_HZ    5093760u
#define LISA_LINEA 224u                           /* ciclos por linea; 379 lineas, 364 a la vista */
#define LISA_LIN   379u
#define LISA_W     720u
#define LISA_H     546u                           /* 364 lineas de puntos altos: tres por cada dos */
#define LISA_MEM   0x200000u
#define LISA_FLO   820u                           /* bloques de la imagen de un disquete, con sus etiquetas */
#define LISA_RAM   (LISA_MEM + LISA_FLO * 512u + 9600u)
struct lisa_via { uint8_t ora, orb, ddra, ddrb, acr, pcr, ifr, ier, sr, t1l[2], t2l, t1_va, t2_va; uint64_t t1, t2; };
struct lisa_scc { uint8_t w[16], ptr, rx, hay; };
struct lisa_seg { uint32_t base; uint32_t desde, hasta; uint8_t modo; };
struct lisa_maq {
    struct m68k c; uint8_t *ram; const uint8_t *rom; uint32_t factor, resto; uint64_t t, d, r, cuadro_t, vt_t; uint32_t dr, sub, cuadros;      /* t: ciclos del procesador; d: los que han pasado para lo que va a su paso (la pantalla, los temporizadores): con el procesador acelerado, menos; r: el tiempo de verdad */
    uint16_t sor[4][128], slr[4][128]; struct lisa_seg seg[4][128]; uint8_t ctx, puesta;      /* puesta: el arranque, con la ROM en la direccion cero */
    uint8_t vt_no, vt_va, par_no, par_mal, par_hay, par_nmi, vt_ya, pag, lat, contraste, pinta, apagado, nmi; uint32_t par_dir;
    struct lisa_via k, p;                                                                      /* la del teclado y la del puerto paralelo */
    struct lisa_scc s[2]; uint8_t sn[2][7];
    uint8_t cq[64], cq_l, cq_e, cdato, clisto, cmudo, kreset, rmodo, rn; uint64_t ct, kreset_t, raton_t, crdy_t, seg_t; uint32_t raton_ms; uint8_t reloj[16]; uint32_t dia, segs, anio;
    int32_t rx, ry, dx, dy; uint8_t boton, bordes;
    uint8_t f[1024], fmask, fist, fdir, fmudo, fp[8]; uint64_t f_t; uint32_t flo_n, flo_l, flo_dat, flo_tag, flo_solo; uint8_t flo_su[LISA_FLO / 8 + 1], flo_suma, saca; uint64_t flo_t;
    uint32_t pf_n, pf_dat, pf_tag, pf_sect, pf_solo; uint8_t pf_mira, pf_fase, pf_resp, pf_op, pf_paso, pf_bsy, pf_cmd[8], pf_ci, pf_b[536], pf_s[1536]; uint32_t pf_i, pf_tot; uint64_t pf_t, pf_lt; uint8_t pf_luego;
    uint64_t son_sig; int32_t son_med; int16_t son[4096]; uint32_t son_n;
    void *x; int (*sectores)(void *x, int u, uint32_t lba, uint32_t n, uint8_t *b, int esc);  /* 0, hecho; 1, hay que esperar; -1, mal */
    void (*cuadro)(void *);      /* SOMA_1255_CUADRO: justo al acabar de pintarse la imagen, para hacerle la foto entera */
};
int  lisa_enciende(struct lisa_maq *m, uint8_t *ram, const uint8_t *rom, uint32_t rom_n, uint32_t hora, const uint8_t *pram);      /* ram: LISA_RAM bytes; hora: segundos desde 1904 */
void lisa_reinicia(struct lisa_maq *m);
int  lisa_corre(struct lisa_maq *m, uint32_t us, uint32_t *faltan);      /* 1: espera un sector */
void lisa_tecla(struct lisa_maq *m, uint32_t mac, int abajo);            /* la tecla, con el numero que tiene en un Mac */
void lisa_raton(struct lisa_maq *m, int32_t x, int32_t y, int boton);    /* donde esta el raton, en puntos de los 720 x 364 */
void lisa_boton(struct lisa_maq *m);                                     /* el de encendido, que avisa al sistema para que recoja */
int  lisa_guarda(struct lisa_maq *m);                            /* lo que quede por escribir en el disquete. 1: atiende el disco y repite */
void lisa_disco(struct lisa_maq *m, int u, uint32_t sect, int solo);     /* u: 0, el disquete; 2, el ProFile. sect: lo que mide el archivo entero, en bloques de 512 */
void lisa_imagen(const struct lisa_maq *m, uint32_t *px);
uint64_t lisa_firma(const struct lisa_maq *m);
uint32_t lisa_informe(const struct lisa_maq *m, char *o, uint32_t cap);
#endif
