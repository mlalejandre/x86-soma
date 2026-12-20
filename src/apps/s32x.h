/* SOMA_711_32X: el 32X de Sega, enchufado a la Mega Drive (md_core.c, enganchada con struct md_ext). Dos SH-2 (sh2.c) a 23 MHz
 * con su SDRAM de 256 KB, el VDP del 32X (dos bancos de 128 KB: lineas de bytes con paleta de 256 colores, de color directo de 15
 * bits o por tramos; el relleno automatico; la escritura que no pisa los ceros; el cambio de banco en el retrazado) que se mezcla
 * con la imagen de la Mega Drive por el bit de prioridad de cada punto, el sonido PWM (dos canales con sus colas, la interrupcion y
 * la peticion de DMA) sumado al de la Mega Drive, los registros de comunicacion, las interrupciones de los SH-2 (V, H, CMD, PWM), la
 * cola DREQ de la 68000 a la DMA de los SH-2 y los bancos del cartucho para la 68000.
 * Sin BIOS de Sega: la de la 68000 y las de los SH-2 son propias (tests/asm/s32x_bios68_711.s y s32x_bios_711.s) y lo demas que
 * hacen las de verdad (copiar el programa de los SH-2 a la SDRAM) se hace aqui.
 * Puro: sin memoria dinamica ni sistema; se prueba en el anfitrion (tests/test_32x_711.c). */
#ifndef SOMA_S32X_H
#define SOMA_S32X_H
#include <stdint.h>
#include "md_core.h"
#include "sh2.h"

#define S32X_ROM_MAX (4u << 20)
struct s32x {
    struct md md;                  /* tiene que ir la primera (md_ext recibe la struct md) */
    struct sh2 sh[2];
    uint8_t sdram[0x40000];
    uint8_t fb[2][0x20000];
    uint16_t cram[256];
    uint8_t bios68[256], bios_m[0x800], bios_s[0x400];
    /* registros del sistema */
    uint16_t adaptador;            /* bit 15 FM (el VDP es de los SH-2), bit 1 nRES, bit 0 ADEN */
    uint16_t intctl;               /* bit 0 CMD al maestro, bit 1 al esclavo */
    uint16_t banco;                /* el MB del cartucho que se ve en 0x900000 */
    uint16_t dreq;                 /* bit 0 RV, bit 1 DMA, bit 2 68S */
    uint32_t dreq_ori, dreq_dst; uint16_t dreq_lon;
    uint16_t fifo[8]; int fifo_n, fifo_i;
    uint16_t comm[8];
    uint16_t mascara[2];           /* de cada SH-2: bit 3 V, 2 H, 1 CMD, 0 PWM */
    int hen; uint8_t hcuenta; int hcont;
    uint8_t pend[2];               /* las interrupciones V, H y PWM que esperan (los mismos bits) */
    /* VDP */
    uint16_t vmodo, vdesp, vlleno_lon, vlleno_ini, vlleno_dato;
    int fs_ve, fs_pide;            /* el banco que se ve y el que se pidio */
    int vblank;
    int64_t linea_mclk;
    /* PWM */
    uint16_t pwm_ctl, pwm_ciclo, pwm_l[3], pwm_r[3]; int pwm_nl, pwm_nr, pwm_tm;
    int64_t pwm_sig;               /* el siguiente pulso (en ciclos de SH-2) */
    int32_t pwm_sal_l, pwm_sal_r;
    uint64_t pwm_frac;
    int corren;                    /* los SH-2 estan sueltos */
    int actual;                    /* el SH-2 que esta en el bus (0, 1; -1 la 68000) */
    uint8_t hay_rom;
    /* lo que no va en las partidas */
    int16_t pwm_buf[8192]; int pwm_n;
    uint16_t pwm_ult;              /* SOMA_920_32X_DATOS: la ultima muestra escrita (para contar las que cambian) */
    /* SOMA_906_32X_JUEGOS: el condensador de la salida del PWM (quita la continua) y lo que se ve de cada juego (el Deconstructor lo
     * escribe en emulacion.txt): accesos a direcciones que no se emulan, instrucciones ilegales, el PWM y las interrupciones */
    int32_t pwm_dc_x[2], pwm_dc_y[2];
    struct s32x_salud {
        uint32_t raros_n; uint32_t raro[16]; char raro_k[16];       /* 'l'/'e' de un SH-2, 'L'/'E' de la 68000 */
        uint32_t pwm_pulsos, pwm_vacios, pwm_llenos, pwm_dma, pwm_sin_dma;
        uint32_t irq[4];                                            /* PWM, CMD, H, V lanzadas */
        uint32_t cuadros;
        /* SOMA_920_32X_DATOS: lo que escribe el juego en el PWM y lo que sale; como se mezcla la imagen del 32X con la de la Mega Drive */
        uint16_t pwm_min, pwm_max; uint32_t pwm_escritas, pwm_cambios;   /* muestras escritas (12 bits), las que cambian */
        uint64_t pwm_sal_suma, md_sal_suma; uint32_t sal_n;            /* |muestra| de salida: del PWM y de la Mega Drive */
        uint32_t modos[4];                                          /* lineas en cada modo del 32X (0 apagado, 1 paleta, 2 directo, 3 RLE) */
        uint64_t px_fondo, px_pri, px_md;                           /* puntos: 32X sobre el fondo de la MD, 32X delante por prioridad, MD */
        uint64_t px_cero; uint16_t c_cero; uint8_t pri_vista;       /* puntos del 32X con el color 0 de su paleta (modo 1 y 3) y ese color */
    } salud;
};
int  s32x_carga(struct s32x *s, uint8_t *rom, uint32_t tam, int region);
void s32x_reinicia(struct s32x *s);
void s32x_cuadro(struct s32x *s);
int  s32x_saca(struct s32x *s, int16_t *o, int max);
void s32x_pon_salida(struct s32x *s, int frec);
uint32_t s32x_estado_tam(void);
uint32_t s32x_estado_guarda(const struct s32x *s, uint8_t *b, uint32_t cap);
int  s32x_estado_carga(struct s32x *s, const uint8_t *b, uint32_t n);
int  s32x_es_rom(const uint8_t *cab, uint32_t n);          /* "SEGA 32X" en la cabecera, o el arranque en 0x3F0 (SOMA_906) */
uint32_t s32x_salud_txt(const struct s32x *s, char *o, uint32_t cap);   /* SOMA_906_32X_JUEGOS: lo que se vio al emular, en texto */
/* el bus de la 68000 y el de los SH-2 (pruebas) */
uint8_t  s32x_lee8(struct md *m, uint32_t a);
uint16_t s32x_lee16(struct md *m, uint32_t a);
void s32x_esc8(struct md *m, uint32_t a, uint8_t v);
void s32x_esc16(struct md *m, uint32_t a, uint16_t v);
#endif
