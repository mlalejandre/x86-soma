/* SOMA_372_MEGADRIVE: el sonido: el YM2612 (6 canales FM de 4 operadores, 8 algoritmos, realimentacion, envolventes con sus
 * velocidades y escala de teclado, desafinado, LFO de amplitud y vibrato, canal 3 especial, DAC del canal 6 y los temporizadores
 * A y B que miran los programas de sonido) y el SN76489 (3 tonos y ruido). Se calcula a la frecuencia del chip (53 267 Hz) y se
 * convierte a la de salida. Solo enteros (el nucleo no usa coma flotante). */
#ifndef SOMA_MD_SON_H
#define SOMA_MD_SON_H
#include <stdint.h>

struct ym_op {
    uint32_t fase, inc;
    int dt, mul, tl, ks, ar, d1r, d2r, sl, rr, am, ssg;
    int estado, vol, tecla;
    int ksr;
};
struct ym_canal {
    struct ym_op op[4];               /* en el orden de los registros: M1, M2, C1, C2 */
    int fnum, bloque, kc;
    int alg, fb, izq, dcha, ams, fms;
    int o1[2];                        /* las dos salidas anteriores de M1 (realimentacion) */
    int mem;
    int sal;
};
struct md_son {
    struct ym_canal ch[6];
    uint8_t dir[2];                   /* la direccion elegida en cada mitad */
    int c3modo, c3fnum[3], c3bloque[3], c3kc[3], fnum_alto, c3alto;
    int dac_on, dac;
    int lfo_on, lfo_frec, lfo_cnt, lfo_tim, lfo_am, lfo_pm;
    int ta, tb, tctrl, ta_cnt, tb_cnt, estado;
    uint32_t eg_cnt; int eg_tim;
    /* SN76489 */
    int psg_per[4], psg_vol[4], psg_cnt[4], psg_sal[4], psg_ult; uint16_t psg_lfsr; int psg_ruido;
    int64_t psg_resto;
    /* tiempo y salida */
    int64_t mclk;                     /* reloj maestro ya calculado */
    int64_t ym_resto;
    int frec_salida;                  /* 0 = sin salida (solo los temporizadores) */
    uint32_t paso_rs, pos_rs;         /* remuestreo: 16.16 */
    int16_t prev_l, prev_r, cur_l, cur_r;
    int16_t buf[8192];                /* estereo intercalado */
    int n;
    int volumen;                      /* 0..256 */
};
void son_reinicia(struct md_son *s, int frec_salida);
void son_ym_esc(struct md_son *s, int64_t mclk, int puerto, uint8_t v);
uint8_t son_ym_estado(struct md_son *s, int64_t mclk);
void son_psg_esc(struct md_son *s, int64_t mclk, uint8_t v);
void son_avanza(struct md_son *s, int64_t mclk);
int  son_saca(struct md_son *s, int16_t *out, int max_marcos);   /* marcos estereo a frec_salida */
void son_sanea(struct md_son *s);
void son_ym_reinicia(struct md_son *s, int64_t mclk);
void son_ym_muestra(struct md_son *s, int *l, int *r);      /* SOMA_693_NEOGEO_SONIDO: una muestra del FM (sin remuestrear) */
void son_ym_reg(struct md_son *s, int parte, int r, uint8_t v);
void son_pon_salida(struct md_son *s, int frec);            /* 0 = sin salida (solo temporizadores) */   /* la linea de reset del Z80 tambien reinicia el YM2612 */          /* tras cargar un estado de un archivo: todo indice dentro de sus tablas */
#endif
