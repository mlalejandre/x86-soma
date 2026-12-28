/* SOMA_1222_MAC: los primeros Macintosh: Plus (1986), SE (1987) y Classic (1990). Un 68000 a 7,83 MHz (md_m68k.c, el de la Mega Drive), pantalla de 512 x 342 en
 * blanco y negro, VIA 6522, SCC, reloj con su memoria, teclado y raton (los del Plus o por ADB), sonido de 22 kHz y discos por un controlador propio (mac_disco.c).
 * La ROM la pone quien lo usa: aqui no hay ni un byte de Apple. Puro: no sabe de archivos ni de ventanas. */
#ifndef SOMA_MAC_MAQ_H
#define SOMA_MAC_MAQ_H
#include <stdint.h>
#include "md_m68k.h"
#include "mac_cpu.h"

#define MAC_HZ      7833600u              /* el reloj del procesador */
#define MAC_LINEA   352u                  /* ciclos por linea */
#define MAC_LINEAS  370u
#define MAC_W       512u
#define MAC_H       342u
#define MAC_SON_HZ  22255u                /* una muestra por linea */
#define MAC_UNID    6                     /* 1 y 2, disquetes; 3 a 5, discos duros; 6, la carpeta compartida */
enum { MACP_PLUS = 0, MACP_SE, MACP_CLASSIC, MACP_IICX, MACP_128, MACP_512, MACP_II, MACP_IIX, MACP_SE30, MACP_IICI, MACP_AP1, MACP_AP2, MACP_LC, MACP_LC2, MACP_CLASSIC2, MACP_COLOR, MACP_LC3, MACP_IIVX, MACP_LC475, MACP_C650, MACP_Q650, MACP_P580, MACP_P630, MACP_LISA, MACP_N };      /* el numero se guarda en la configuracion: los nuevos, al final */
/* SOMA_1241_MAC_MAS: cpu: 0, 20, 30 o 40. id: el bit 0 es PA6 del primer VIA y el 1, PB3 del segundo: juntos dicen a la ROM que modelo es. ranura: donde esta la pantalla.
 * rbv: SOMA_1242_MAC_IICI: el segundo VIA es otro chip, y la memoria va en dos bancos. mhz: para la ventana; la maquina anda a tantas veces 7,83 como quepan.
 * ap: SOMA_1243_APPLE_1_Y_II: no es un Mac: 1, el Apple 1; 2, el Apple II (ap_maq.h).
 * lc: SOMA_1244_MAC_LC: de la familia LC (mac_lc.c), y cual de sus cinco chips lleva; SOMA_1249_MAC_QUADRA: o, desde LC_JR, los del 68040 (mac_040.c); en esos, id es 4 si le falta
 * la coma flotante (68LC040).
 * mono: la pantalla de dentro del SE/30, de 512 x 342 en blanco y negro. viejo: ROM de 64 KB, sin HFS ni discos duros */
struct mac_perfil { const char *corto, *largo; uint32_t rom_n, ram_kb; uint8_t adb, desde_a0, ii, cpu, id, ranura, mono, viejo, rbv, mhz, ap, lc; };      /* desde_a0: el ROM se quita del cero con la primera lectura de su sitio, no por el VIA; ii: de la familia del Macintosh II (mac_ii.c) */
enum { LC_NO = 0, LC_V8, LC_EAGLE, LC_SPICE, LC_VASP, LC_SONORA, LC_JR, LC_DJ, LC_F108 };
#define MAC_MCU(p) ((p)->lc && (p)->lc != LC_DJ)                  /* el teclado y el reloj, por Egret o Cuda */
#define MAC_CUDA(p) ((p)->lc == LC_SPICE || (p)->lc == LC_JR || (p)->lc == LC_F108)
extern const struct mac_perfil MAC_PERFILES[MACP_N];

struct mac_via { uint8_t ora, orb, ddra, ddrb, acr, pcr, ifr, ier, sr; uint16_t t1l, t2l; uint64_t t1, t2; uint8_t t1_va, t2_va, pb7; };      /* t1, t2: cuando llegan a cero */
struct mac_rtc { uint8_t pram[256], cmd, sub, dato, n, fase, sal, prot, clk; };                       /* el reloj: por tres hilos */
struct mac_adb {
    uint8_t est, cmd, buf[10], n, i, irq, oye, on; uint64_t t;           /* est: ST1:ST0; irq: el hilo esta bajo; oye: el Mac esta mandando datos */
    uint8_t dir[2], man[2], leds, ult;                                   /* 0, el teclado; 1, el raton: su direccion y su numero de manejador; ult: a quien se pregunta solo */
    uint8_t boton, boton_d; int8_t dx, dy; uint8_t hacia;                /* SOMA_1271: ya ha esperado una vez a que el registro diera la vuelta */
};
struct mac_scsi { uint8_t odr, icr, mr, tcr, ser; };
struct mac_unidad { uint32_t sect, base; uint8_t hay, solo, fijo, nuevo, saca, avisado; uint64_t cuando; };       /* base: donde empieza el volumen dentro de la imagen, en sectores; saca: el Mac lo ha expulsado */
/* SOMA_1226_MAC_IICX: lo que tienen de mas los Mac II (mac_ii.c): otro VIA, el chip de sonido y una tarjeta de video propia en la ranura 9 */
#define MAI_VRAM  0xE0000u                                       /* 896 KB */
#define MAI_DECL  12288u                                         /* la ROM de la tarjeta */
#define MLC_VRAM  0x100000u                                      /* la de la familia LC, un megabyte: ahi no hay tarjeta */
#define MAI_MAS   (MLC_VRAM + MAI_DECL + 1048576u)                /* lo que piden detras de la RAM: video, ROM de la tarjeta y la copia de la ROM que se ejecuta */
struct mac_asc { uint8_t f[2048], r[0x60]; uint16_t n[2], lee[2]; uint32_t fase[4]; uint8_t pide, no[2]; };      /* f: las dos colas de 1 KB (o cuatro ondas de 512) */
struct mac_ii { struct mac_via v2; struct mac_asc a; uint8_t *vram, *decl, *rom_e; uint32_t pal[256], pant; uint8_t modo, irq, irq_on, apagado, b24; uint8_t rbv[32]; uint32_t fila, sony_b; uint8_t negro, rom_v, d_dir, d_i, d_modo, swim[8]; };      /* modo: 0 a 3, de 1 a 8 bits por punto; pant: que monitor; b24: en el Macintosh II, direcciones de 24 bits */
/* SOMA_1249_MAC_QUADRA: lo de las placas del 68040 (mac_040.c). antes: que pedia el segundo VIA; vbl: la pantalla ha acabado un cuadro; da y sw: los registros de DAFB; reg: los de
 * Valkyrie; pb, pb1: los del chip de la paleta; ini: donde empieza la imagen; eth, iosb, mem: registros que solo se guardan; s: el SCSI */
struct mac_96 { uint8_t r[16], fifo[16], n, motivo, paso; uint64_t t; };
struct mac_q4 { uint8_t antes, vbl, scsi_int, tira, pb, pb1, reg[8]; uint16_t da[12], sw[26], eth[64], iosb[32]; uint32_t mem[32], ini, guarda; struct mac_96 s; };
/* SOMA_1244_MAC_LC: Egret o Cuda (mac_egret.c). est: en que parte de la conversacion esta; pide: PB3; ses y llena: PB5 y PB4, ya con su sentido; ent: lo que ha dicho el Mac; sal, lo
 * que le contesta, y otro, lo que tenia por decir cuando el Mac se ha adelantado; sigue: y despues, su memoria hasta que corte; segundo: como avisa de cada uno; dice: los ultimos mensajes, para el informe */
struct mac_mcu_dice { uint8_t va, sale, n, b[8]; };
struct mac_mcu {
    uint8_t est, pide, ses, llena, obra, suena, falta, sigue, mira, segundo, toca_seg, reinicia, volumen, ent[280], sal[24], otro[24]; uint32_t n_otro, n_ent, n_sal, i_sal, dir; uint64_t t, t_mira;
    struct mac_mcu_dice dice[16]; uint8_t i_dice;
};
struct mac_rastro { uint32_t pc[48]; struct { uint32_t pc, dir, val, n; uint8_t esc; } io[48]; uint16_t trap[48]; uint8_t i_pc, i_io, i_tr; };      /* lo ultimo que ha hecho, para el informe: por donde iba en cada linea, los aparatos que ha tocado y las llamadas al sistema */
struct mac_maq {
    struct mac_rastro ras; struct m68k c; struct mcpu c30; struct mac_ii ii; uint32_t *rd, *ra, w, h; const struct mac_perfil *p; int modelo;
    uint8_t *ram; const uint8_t *rom; uint32_t ram_n, rom_n; uint8_t cubre;             /* cubre: la ROM esta en el cero */
    uint64_t t, linea_t; uint32_t linea, cuadros, factor, resto, seg_t; int32_t queda;                /* t: ciclos del reloj; factor: cuantas veces mas rapido va el procesador */
    struct mac_via v; struct mac_rtc rtc; uint32_t segundos;
    uint8_t scc_r[2][16], scc_p, iwm_l, iwm_modo; struct mac_scsi scsi;
    uint8_t kb_cola[32], kb_i, kb_n, kb_cmd, kb_fase; uint64_t kb_t, kb_lim;     /* teclas que esperan, y la conversacion del teclado del Plus */
    struct mac_adb adb; struct mac_mcu mcu; struct mac_q4 q4; uint8_t boton;
    int mx, my, m_hay, m_muda;                                           /* donde esta el puntero de SOMA, en puntos */
    /* los discos */
    struct mac_unidad u[MAC_UNID]; uint64_t calla; uint32_t sony, sony_e[5], vars; uint8_t espera; uint32_t e_op, e_n, e_lba, e_dir; uint8_t *sec;      /* sec: 64 sectores, los pone quien la enciende; sony: el controlador en la ROM; espera: falta un sector de fuera */
    int (*sectores)(void *ctx, int u, uint32_t lba, uint32_t n, uint8_t *b, int esc); void *ctx;      /* 0 bien, 1 esperar, -1 error */
    void (*cuadro)(void *);      /* SOMA_1255_CUADRO: justo al acabar de pintarse la imagen, para hacerle la foto entera */
    int16_t son[4096]; uint32_t son_n; uint8_t pinta, cambia; uint32_t paso;
    uint32_t lineas_a, a_ult;                          /* para el informe */
};
/* rom: tal cual esta en el chip. 0 bien; -1, no es de ese modelo */
int  mac_vive(struct mac_maq *m);                             /* SOMA_1235: el sistema del Mac ya manda en su memoria baja */
int  mac_enciende(struct mac_maq *m, int modelo, uint8_t *ram, uint32_t ram_n, const uint8_t *rom, uint32_t rom_n, uint32_t segundos);
void mac_reinicia(struct mac_maq *m);
int  mac_corre(struct mac_maq *m, uint32_t us, uint32_t *faltan);        /* 1: espera un sector de fuera, y faltan esos microsegundos */
void mac_tecla(struct mac_maq *m, uint8_t cod, int suelta);              /* cod: el del teclado ADB (0-7Fh) */
void mac_raton(struct mac_maq *m, int x, int y, int boton);              /* en puntos de la pantalla; x < 0: solo el boton */
void mac_disco(struct mac_maq *m, int u, uint32_t base, uint32_t sect, int solo);      /* sect 0: fuera */
void mac_imagen(const struct mac_maq *m, uint32_t *px);
uint32_t mac_informe(const struct mac_maq *m, char *o, uint32_t cap);
/* que ROM es: devuelve para que modelos sirve (un bit por cada uno; 0, para ninguno de los que hay); *nombre dice cual es, aunque no valga; *bien: 1 si su suma coincide */
#define MACR_LISA_A (1u << 28)      /* SOMA_1251_LISA: media ROM del Lisa: la de los bytes pares y la de los impares */
#define MACR_LISA_B (1u << 29)
#define MACR_BASIC (1u << 30)      /* no es de un ordenador: el BASIC del Apple 1 */
#define MACR_DISCO (1u << 31)      /* y la de la disquetera del Apple II */
extern const uint8_t AP1_MONITOR[256];      /* SOMA_1250_AP1_MONITOR: el monitor propio del Apple 1, para cuando no hay ROM */
uint32_t mac_rom_que(const uint8_t *rom, uint32_t n, const char **nombre, int *bien);
extern const uint16_t MAI_PANT[3][2];                                    /* los monitores de los Mac II */
void mac_monitor(struct mac_maq *m, uint32_t cual);                      /* antes de encender */
/* entre los archivos de la maquina */
void mac_aparatos(struct mac_maq *m);
uint32_t mac_via_l(struct mac_maq *m, struct mac_via *v, uint32_t r); void mac_via_e(struct mac_maq *m, struct mac_via *v, uint32_t r, uint8_t d);
void mac_anota(struct mac_maq *m, uint32_t pc, uint32_t dir, uint32_t val, int esc); uint32_t mac_rastro_di(const struct mac_maq *m, char *o, uint32_t cap, uint32_t n);
void mac_via2_pide(struct mac_maq *m, uint32_t bits);
uint32_t mac_scc_l(struct mac_maq *m, uint32_t a); void mac_scc_e(struct mac_maq *m, uint32_t a, uint8_t d);
uint32_t mac_iwm(struct mac_maq *m, uint32_t a, int esc, uint8_t d);
uint32_t mac_scsi_l(struct mac_maq *m, uint32_t a); void mac_scsi_e(struct mac_maq *m, uint32_t a, uint8_t d);
void mai_enciende(struct mac_maq *m); void mai_reinicia(struct mac_maq *m); void mai_aparatos(struct mac_maq *m); void mai_via2(struct mac_maq *m);      /* mac_ii.c */
uint8_t mai_pa(struct mac_maq *m); uint8_t mai_pb(struct mac_maq *m); int mai_linea(struct mac_maq *m);
void mai_imagen(const struct mac_maq *m, uint32_t *px); uint32_t mai_informe(const struct mac_maq *m, char *o, uint32_t cap);
uint64_t mac_us(uint32_t us);
uint32_t mac_l8(struct mac_maq *m, uint32_t a);  void mac_e8(struct mac_maq *m, uint32_t a, uint32_t v);      /* la memoria, como la ve el procesador */
uint32_t mac_l16(struct mac_maq *m, uint32_t a); void mac_e16(struct mac_maq *m, uint32_t a, uint32_t v);
uint32_t mac_l32(struct mac_maq *m, uint32_t a); void mac_e32(struct mac_maq *m, uint32_t a, uint32_t v);
void mac_via_pide(struct mac_maq *m, uint32_t bits);
void mad_busca(struct mac_maq *m);                                       /* mac_disco.c: donde esta el controlador en la ROM */
void mad_hook(struct mac_maq *m, uint32_t op);
int  mad_sigue(struct mac_maq *m);                                       /* 1: sigue esperando */
void mae_via(struct mac_maq *m);                                         /* mac_entrada.c: han cambiado los hilos del ADB o del reloj */
void mae_sr(struct mac_maq *m);                                          /* han escrito en el registro de desplazamiento */
void mae_acr(struct mac_maq *m);
void mae_pasa(struct mac_maq *m);
uint64_t mae_proximo(const struct mac_maq *m);
void mae_reinicia(struct mac_maq *m);
void mae_rtc(struct mac_maq *m);
void mae_orden(struct mac_maq *m, uint8_t c); void mae_oido(struct mac_maq *m); int mae_tiene(const struct mac_maq *m, int d); void mae_lee(struct mac_maq *m, int d);      /* el ADB, para quien haga de intermediario */
/* mac_egret.c */
void mcu_via(struct mac_maq *m); void mcu_pasa(struct mac_maq *m); uint64_t mcu_proximo(const struct mac_maq *m); void mcu_segundo(struct mac_maq *m); void mcu_enciende(struct mac_maq *m);
/* mac_lc.c */
uint32_t mlc_asc_l(struct mac_maq *m, uint32_t o); void mlc_asc_e(struct mac_maq *m, uint32_t o, uint8_t d); int mlc_muestra(struct mac_maq *m); uint32_t mlc_swim2(struct mac_maq *m, uint32_t r, int esc, uint8_t d);
/* mac_040.c */
uint8_t *m40_pagina(void *x, uint32_t f, int que); int m40_lee(void *x, uint32_t f, int n, uint32_t *v); int m40_escribe(void *x, uint32_t f, int n, uint32_t v); void m40_mira(struct mac_maq *m); uint32_t m40_pa(const struct mac_maq *m);
void m40_reinicia(struct mac_maq *m); int m40_linea(struct mac_maq *m); const uint8_t *m40_video(const struct mac_maq *m, uint32_t *n); void m40_imagen(const struct mac_maq *m, uint32_t *px);
uint8_t *mlc_pagina(void *x, uint32_t f, int que); int mlc_lee(void *x, uint32_t f, int n, uint32_t *v); int mlc_escribe(void *x, uint32_t f, int n, uint32_t v);
void mlc_discos(struct mac_maq *m, const uint8_t *b, uint32_t n); int mlc_salta(struct mac_maq *m, uint32_t entrada); uint32_t mlc_pa(const struct mac_maq *m); void mlc_reinicia(struct mac_maq *m);
int mlc_linea(struct mac_maq *m); const uint8_t *mlc_video(const struct mac_maq *m, uint32_t *n); void mlc_imagen(const struct mac_maq *m, uint32_t *px);
#endif
