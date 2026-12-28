/* SOMA_1202_PC_MAQUINA: el ordenador de SOMA PC (docs/SOMA_PC.md): memoria, controladores de interrupciones (8259), temporizador
 * (8253), teclado (8042), reloj (CMOS), pantalla de texto, discos y una BIOS propia (pc_bios.c). Puro: la memoria la pone quien lo
 * usa, los sectores se piden fuera (sectores) y el tiempo es el de la maquina, contado en instrucciones: a la misma entrada,
 * siempre lo mismo. En x86_64 corre en un proceso de ring 3 (src/user/pcsvc.c); se prueba en tests/test_pc_maq_1202.c. */
#ifndef SOMA_PC_MAQ_H
#define SOMA_PC_MAQ_H
#include <stdint.h>
#include "pc_cpu.h"
#include "pc_son.h"
#include "pc_ide.h"
#include "pc_vudu.h"

#define PC_HZ 1193182u                        /* el reloj del 8253: el tiempo de la maquina va en estos tics */
#define PC_IMG_W 1280                         /* la imagen mas grande: SOMA_1214_PC_SVGA */
#define PC_IMG_H 1024
#define PC_UNIDADES 4                         /* A:, B: (disquetes) y dos discos duros (80h, 81h) */
#define PC_SEC_MAX 128u                       /* sectores de una vez */

/* SOMA PC es una sola maquina con cuatro perfiles */
enum { PCP_CLASSIC = 0, PCP_VGA, PCP_GOLD, PCP_TURBO, PCP_286, PCP_MMX, PCP_N };     /* los dos ultimos, al final: los numeros se guardan en la configuracion */
struct pc_perfil {
    const char *clave, *nombre, *cpu;
    int nivel;                                /* PCN_* */
    uint32_t khz;                             /* los del reloj de su procesador (y del contador del Pentium) */
    uint32_t ram_kb, video_kb, vudu_kb, ipms;           /* memoria (vudu: la de la Voodoo, SOMA_1221_PC_VOODOO); instrucciones por milisegundo */
    int listo;                                /* 0: aun no esta (que fase lo trae, en docs/SOMA_PC.md) */
};
extern const struct pc_perfil PC_PERFILES[PCP_N];
const struct pc_perfil *pcm_perfil(uint32_t cual, uint32_t ipms);      /* SOMA_1277_VELOCIDAD_DE_VERDAD: el mismo ordenador con el procesador de esa velocidad (si se vendio asi) */

struct pc_disco {
    uint32_t total;                           /* sectores de 512; 0 = no hay disco */
    uint16_t cil, cab, sec;
    uint8_t solo_lee, cambiado;               /* cambiado: el disquete es otro desde la ultima lectura */
};
struct pc_pic { uint8_t irr, imr, isr, base, icw, init, lee_isr, icw4, linea; };
struct pc_pit { uint32_t carga; uint16_t pestillo; uint8_t modo, acceso, fase_l, fase_e, hay_p, bajo, puerta, en_marcha, estado, hay_e; uint64_t t0; };
#define PC_KBQ 64u

/* SOMA_1206_PC_VGA: el raton, con su controlador (INT 33h) dentro de la BIOS (pc_raton.c). x va de 0 a 639 en casi todos los modos; y, hasta alto */
struct pc_raton {
    int x, y, x0, x1, y0, y1, alto, bot, ver; int mx, my;                  /* mx, my: lo que se ha movido, en pasos, sin leer */
    int px, py; uint16_t mas[32];
    int rx, ry, dx, dy;                                                   /* pasos por 8 puntos, y lo que sobra */
    uint16_t pul[3][3], sol[3][3];                                        /* por boton: cuantas veces, y donde la ultima */
    uint32_t man; uint16_t man_m, man_ev; int puesto;                     /* la rutina del programa (seg:desp), que sucesos quiere y cuales han pasado */
    uint64_t uso;                                                         /* cuando lo ha mirado por ultima vez */
    int ax, ay, hay; uint8_t movido, vez; uint64_t vez_t, libre_t;        /* SOMA_1257_RATON_JUEGOS: donde estaba el puntero de SOMA (0 a 65535); y hasta cuando manda lo que se mueve y no donde esta */
};
/* SOMA_1220_PC_IDE: el raton PS/2, por el 8042 (ordenes A7h a A9h, D3h y D4h, IRQ 12) y por la INT 15h, AH = C2h. Manda lo que falta para que el puntero
 * del programa este donde esta el de SOMA, a pasos cortos: asi no lo acelera */
struct pc_ps2 {
    uint8_t on, remoto, eco, res, rate, escala, param, q[8], qi, qn;       /* eco: devuelve lo que le mandan; param: espera el dato de esa orden */
    int tx, ty, sx, sy, bot, sal;                                         /* donde deberia estar, por donde va, y los botones ya dichos */
    int fx, fy; uint8_t quieto; uint16_t w, h, casa;                                      /* SOMA_1267_PUNTERO: el puntero de SOMA, la pantalla y si hay que ir a la esquina: FFFFh, en cuanto se mueva; otro, los pasos que faltan */
    uint32_t man; uint8_t tam, c2, pk[8], pn;                             /* la BIOS: la rutina del programa, bytes por paquete, abierto, y el que esta llegando */
};
struct pc_maq {
    struct pcc c;
    const struct pc_perfil *perfil;
    uint8_t *ram; uint32_t ram_n;
    uint8_t rom[65536];                       /* F0000-FFFFF */
    uint8_t vram[32768];                      /* B8000-BFFFF: texto y CGA */
    uint8_t *vga; uint32_t vga_n; uint8_t vga0[262144], pestillo[4];         /* SOMA_1206_PC_VGA: los cuatro planos, entrelazados (pc_vga.c); con SVGA, detras de la RAM */
    struct pc_svga { uint32_t w, h, bpp, paso, ini, banco; uint16_t r[5], i, modo; uint8_t on, dac8, espera, cir; } sv;   /* SOMA_1214_PC_SVGA: pc_svga.c */
    /* SOMA_1245_PC_CIRRUS: pc_cirrus.c. sr, gr y cr: los registros propios (cr, desde el 18h); dac, el escondido; pal, los colores del puntero, en cx y cy. Lo demas, del motor de copias: lo que esta haciendo
     * y los bytes que manda el procesador (n de los ps de cada linea; quedan, lineas); sobra y ult: tras el ultimo */
    struct pc_cirrus { uint8_t sr[32], gr[64], cr[16], dac, dac_n, pal[48], md, mx, op, sobra, buf[8192]; uint16_t cx, cy; uint32_t orden, bar, bar1, w, h, d, pd, src, ps, y, n, quedan, ult; } cir;
    /* el tiempo */
    uint64_t t;                               /* tics de PC_HZ desde el arranque, al empezar el tramo */
    uint64_t t_resto;                         /* fraccion, en instrucciones * PC_HZ */
    int32_t tramo;                            /* instrucciones del tramo en curso (0: ninguno) */
    uint32_t ipms;
    struct { uint32_t ip; uint16_t cs; uint8_t v86, hlt; } sit[16]; uint32_t sit_n; uint64_t sit_t; uint32_t apm_u[8], apm_n;      /* SOMA_1282_WINDOWS_APM: por donde ha pasado en el ultimo segundo y las ultimas ordenes de energia (orden << 16 | respuesta) */
    struct pc_caja { uint32_t v, ms; uint16_t p, n; uint8_t que; } caja[10][24]; uint32_t caja_n[10];      /* la caja negra: lo ultimo que ha hablado con cada aparato (que: 0 lee, 1 escribe, 2 aviso) */
    uint64_t alarma;                          /* despierta a la CPU de un HLT de la BIOS (0: no) */
    int64_t hora0;                            /* la hora local al encender (segundos desde 1970) */
    struct pc_pic pic[2];
    struct pc_pit pit[3]; uint64_t irq0_t;    /* cuando toca la proxima IRQ 0 */
    uint8_t p61, p92, cmos_i, cmos[128];
    uint64_t rtc_n, rtc_s, rtc_t;             /* SOMA_1213_PC_PENTIUM: el reloj CMOS: golpes y segundos ya contados en el registro C, y cuando toca mirar (0: nada) */
    /* 8042 y teclado */
    uint8_t kq[PC_KBQ]; uint32_t kq_i, kq_n;  /* lo que manda el teclado y aun no se ha leido */
    uint8_t k_dato, k_lleno, k_orden, k_cfg, k_espera, k_param; uint64_t k_t; uint64_t k_p;     /* SOMA_1246_PC_TECLADO: desde cuando espera ese dato a que lo lean */ uint32_t k_irq;      /* k_orden: lo ultimo fue una orden al 64h; k_irq: IRQ 1 atendidas (para el informe) */
    uint8_t puls[16];                         /* que teclas hay apretadas (por codigo, juego 1), para soltarlas de golpe */
    /* pantalla */
    uint8_t crtc_i, crtc[32], attr_i, attr_ff, attr[32], seq_i, seq[8], gc_i, gc[16], misc, dac_i, dac_l, dac_c, dac_m, dac_lee, dac[768], modo;
    uint8_t col, alto, cga_modo, cga_color;   /* columnas y alto de la letra del modo */
    /* SOMA_1290_VENTANA_DOS: pc_ventana.inc. Las listas de lo que hay que mandar a la grafica (de quien esta en una ventana de Windows), y lo guardado mientras se calculan */
    struct pc_vig { uint32_t n, i, o[1400]; } vig[4]; uint8_t vig_k, vig_on, vig_r[1000]; struct pc_svga vig_sv; struct pc_cirrus vig_cir;
#define VIG_REGS(m) ((uint32_t)(&(m)->cga_color + 1 - &(m)->crtc_i))      /* de crtc_i a cga_color, seguidos */
    struct pc_raton raton; struct pc_ps2 ps2; uint8_t k_aux;             /* k_aux: el dato del 8042 es del raton */
    struct pc_son son; uint64_t pitido_t;     /* SOMA_1207_PC_SONIDO; pitido_t: cuando calla el pitido de la BIOS (0: no hay) */
    /* discos */
    struct pc_disco d[PC_UNIDADES]; uint8_t d_err;   /* AH de la ultima operacion */
    uint8_t sec_buf[PC_SEC_MAX * 512u];
    /* SOMA_1266_ARRANQUE_CD: el CD de arranque (pc_torito.inc). tipo: 0, no se ha arrancado de el; 1, unidad E0h; 2, disquete en el sitio de A: */
    struct { uint8_t tipo, medio, paso, en; uint16_t seg, n; uint32_t lba, part; uint64_t hasta; struct pc_disco d; } tor;
    uint8_t apm, apagar;                      /* SOMA_1270_APAGAR: como se han presentado al APM (0: nadie) y si han pedido apagar */
    uint8_t arranque;                         /* 0: disquete y despues disco duro; 1: al reves */
    uint8_t esperando;                        /* hay un sector pedido fuera */
    uint8_t hecho;                            /* SOMA_1275_OTRO_ARRANQUE: ya ha arrancado un sistema */
    uint8_t post;                             /* por donde va el arranque de la BIOS */
    uint32_t vacias, vacia_u, vacia_h, siestas; uint64_t vacia_t, siesta_t;        /* INT 16h preguntando en balde: la maquina no hace nada */
    uint32_t puerto_raro;                     /* el ultimo puerto que nadie atiende (para el informe) */
    /* lo de fuera */
    struct pc_vudu vudu; uint8_t *z_mem;                     /* SOMA_1221_PC_VOODOO */
    struct pc_ide ide; uint32_t ide_dato;     /* SOMA_1220_PC_IDE: los puertos de los discos (pc_ide.c); ide_dato: lo leido del 1F0h */
    void *ctx; struct pc_cd *cd;                             /* SOMA_1219_PC_CD: el lector, si lo hay: su musica se mezcla (pc_son.c) */
    int (*red)(void *ctx, struct pc_maq *m, uint8_t n);      /* SOMA_1205_PC_COMPARTIDA: los servicios 80h a 82h (pc_red.c); 0: no hay */
    /* n sectores desde lba: 0 hecho; 1 aun no (se repetira la misma pregunta); -1 error */
    int (*sectores)(void *ctx, int unidad, uint32_t lba, uint32_t n, uint8_t *buf, int escribe);
};

/* enciende: ram con al menos ram_kb del perfil. Pone a 0 todo menos los discos, ctx, sectores, arranque y hora0 */
void pcm_enciende(struct pc_maq *m, const struct pc_perfil *p, uint8_t *ram, uint32_t ram_n);
void pcm_reinicia(struct pc_maq *m);          /* el boton Reset */
/* us microsegundos de la maquina. 0 bien; 1 espera un sector (llamar otra vez cuando este) */
int  pcm_corre(struct pc_maq *m, uint32_t us);
void pcm_tecla(struct pc_maq *m, uint8_t cod, int ext, int abajo);     /* codigo del juego 1; ext: lleva E0 delante */
void pcm_suelta_todo(struct pc_maq *m);
void pcm_disco(struct pc_maq *m, int unidad, uint32_t total, int solo_lee);   /* 0 sectores: lo saca */
/* la geometria segun la tabla de particiones (sector 0 del disco duro), si dice otra */
void pcm_geometria(struct pc_disco *d, const uint8_t *mbr);
/* la pantalla en XRGB; el tamano en w y h. fase: 0-31, para el parpadeo */
void pcm_imagen(struct pc_maq *m, uint32_t *px, int *w, int *h, uint32_t fase);
void pcm_caja_bios(struct pc_maq *m, int red);                         /* SOMA_1284_VUELTA: la BIOS apunta en ella los discos y las unidades D: y S: */
int  pcm_caja(struct pc_maq *m, char *o, int cap);                     /* SOMA_1282_WINDOWS_APM: la caja negra, en texto */
int  pcm_hilos(struct pc_maq *m, char *o, int cap);                    /* en que se quedo cada hilo */
int  pcm_vuelta(struct pc_maq *m, char *o, int cap);                   /* SOMA_1284_VUELTA: la vuelta que esta dando el programa, instruccion a instruccion */
int  pcm_informe(struct pc_maq *m, char *o, int cap);                  /* SOMA_1216_PC_TECLADO: por donde va la maquina, para buscar fallos */
int  pcm_texto(struct pc_maq *m, char *o, int cap);                    /* lo que pone, en CP437, 25 lineas (pruebas, copiar) */
uint64_t pcm_ahora(const struct pc_maq *m);
void pcm_pitido(struct pc_maq *m, uint32_t ms);  /* SOMA_1207_PC_SONIDO: el de la BIOS */
void pcm_irq(struct pc_maq *m, int n);
int pcs_dma(struct pc_maq *m, int k, int graba, uint32_t v);      /* SOMA_1220_PC_IDE: un dato del canal k de la DMA; -1, tapado */
int pcs_dma_fin(struct pc_maq *m, int k);                       /* ha llegado a su cuenta desde la ultima vez que se pregunto */
void pcm_irq_baja(struct pc_maq *m, int n);      /* SOMA_1220_PC_IDE: el aparato ya no la pide */
/* pc_vga.c */
uint8_t *pcv_pagina(struct pc_maq *m, uint32_t f);
uint8_t pcv_lee(struct pc_maq *m, uint32_t f);
void pcv_esc(struct pc_maq *m, uint32_t f, uint8_t v);
uint8_t pcv_in(struct pc_maq *m, uint32_t p);
void pcv_out(struct pc_maq *m, uint32_t p, uint8_t v);
void pcv_cga(struct pc_maq *m);
int pcv_talla(const struct pc_maq *m, int *w, int *h);     /* SOMA_1291_COLORES_WINDOWS: 1 si lo que se ve son graficos, y cuanto mide */
void pcv_800(struct pc_maq *m);                            /* 800 x 600 y 16 colores: 6Ah y 58h */
uint32_t pcv_retrazo(const struct pc_maq *m, uint32_t us);
int  pcv_modo(struct pc_maq *m, int modo, int limpia);
const uint8_t *pcv_letra(int alto, uint8_t ch);
void pcv_carga(struct pc_maq *m, int alto, uint32_t juego);
void pcv_carga_una(struct pc_maq *m, uint32_t juego, uint32_t ch, uint32_t y, uint8_t v);
void pcv_imagen(struct pc_maq *m, uint32_t *px, int *w, int *h, uint32_t fase);
/* pc_svga.c */
#define PC_LFB 0xE0000000u                    /* la memoria de video entera */
int  pcg_hay(const struct pc_maq *m);
uint32_t pcg_in(struct pc_maq *m, uint32_t p);
void pcg_out(struct pc_maq *m, uint32_t p, uint32_t v);
void pcg_imagen(struct pc_maq *m, uint32_t *px, const uint32_t *pal, const uint32_t *pal16);
uint32_t pcg_tinta(const struct pc_maq *m, uint32_t i);
void pcg_rom(struct pc_maq *m);
int  pcg_vbe(struct pc_maq *m);
void pcg_ventana(struct pc_maq *m);
/* pc_cirrus.c */
int pcir_hay(const struct pc_maq *m); void pcir_enciende(struct pc_maq *m); void pcir_normal(struct pc_maq *m); void pcir_mira(struct pc_maq *m); uint32_t pcir_lfb(const struct pc_maq *m);
uint8_t *pcir_pagina(struct pc_maq *m, uint32_t f); uint8_t *pcir_lineal(struct pc_maq *m, uint32_t f); uint8_t pcir_lee(struct pc_maq *m, uint32_t f); void pcir_esc(struct pc_maq *m, uint32_t f, uint8_t v);
int pcir_bus_l(struct pc_maq *m, uint32_t f, uint8_t *v); int pcir_bus_e(struct pc_maq *m, uint32_t f, uint8_t v); int pcir_in(struct pc_maq *m, uint32_t p, uint8_t *v); int pcir_out(struct pc_maq *m, uint32_t p, uint8_t v);
uint32_t pcir_conf(const struct pc_maq *m, uint32_t r); void pcir_conf_e(struct pc_maq *m, uint32_t r, uint32_t d); void pcir_puntero(struct pc_maq *m, uint32_t *px, int W, int H); uint64_t pcir_firma(const struct pc_maq *m);
int pcir_cabe(const struct pc_maq *m, uint32_t modo); int pcir_modo(struct pc_maq *m, uint32_t modo); int pcir_pregunta(struct pc_maq *m);
/* pc_raton.c */
void pcr_reinicia(struct pc_maq *m);
void pcr_int33(struct pc_maq *m);
int  pcr_usa(const struct pc_maq *m);          /* el programa de dentro usa el raton */
int  pcr_irq(struct pc_maq *m);                 /* 1: hay que llamar a la rutina del programa, con los registros ya puestos */
void pcr_vigila(struct pc_maq *m);              /* pone INT 33h si DOS la ha dejado vacia */
void pcp_reinicia(struct pc_maq *m); void pcp_orden(struct pc_maq *m, uint8_t v); int pcp_saca(struct pc_maq *m); int pcp_tiene(const struct pc_maq *m); int pcp_c2(struct pc_maq *m); int pcp_irq(struct pc_maq *m, uint8_t v);   /* SOMA_1220_PC_IDE: el raton PS/2 */
void pcm_raton_empuja(struct pc_maq *m, int dx, int dy);        /* lo que se mueve contra el borde de la pantalla, en pantallas de 640 x 400 */
void pcm_raton(struct pc_maq *m, int fx, int fy, int botones);   /* donde esta en la pantalla, de 0 a 65535 */
/* pc_bios.c */
void pcb_rom(struct pc_maq *m);               /* escribe la ROM */
void pcb_modo(struct pc_maq *m, uint32_t modo);   /* INT 10h, AH = 0 */
void pcb_letra(struct pc_maq *m, uint32_t alto);
int  pcb_servicio(void *m, uint8_t n);
uint8_t pcm_bcd(int v);
void pcm_fecha(const struct pc_maq *m, int *y, int *mo, int *d, int *h, int *mi, int *s, int *ds);
#endif
