/* SOMA_1224_MAC_VENTANA: SOMA MAC corre en un proceso de ring 3 (src/user/macsvc.c), como SOMA PC (pc_abi.h): la ventana (src/apps/mac_app.c) le habla por una
 * region compartida. Entrada del proceso: struct mac_req y, detras, la ROM. El nucleo escribe la orden, sube seq y avisa; el proceso responde con hecho = seq.
 * Lo que devuelve se comprueba antes de usarlo. En AArch64 no hay proceso: la ventana llama a mac_motor.c directamente. */
#ifndef SOMA_MAC_ABI_H
#define SOMA_MAC_ABI_H
#include <stdint.h>
#define MAQ_SH_VA    0x8020000000ULL
#define MAQ_MAGIC    0x43414D53u           /* "SMAC" */
#define MAQ_VERSION  3u
#define MAQ_ABI_W    1152u                 /* la pantalla mas grande que cabra */
#define MAQ_ABI_H    870u
#define MAQ_IMG_OFF  4096u
#define MAQ_IMG_MAX  (MAQ_ABI_W * MAQ_ABI_H * 4u)
#define MAQ_BUF_OFF  ((MAQ_IMG_OFF + MAQ_IMG_MAX + 4095u) & ~4095u)
#define MAQ_BUF_MAX  32768u                /* 64 sectores, o el informe */
#define MAQ_SON_OFF  (MAQ_BUF_OFF + MAQ_BUF_MAX)
#define MAQ_SON_MAX  4096u                 /* muestras de 16 bits, un canal */
#define MAQ_SH_PAGES ((MAQ_SON_OFF + MAQ_SON_MAX * 2u) / 4096u)
#define MAQ_UNID     6u
#define MAQ_ROM_MAX  (4u << 20)
enum { MAQ_C_NADA = 0, MAQ_C_CORRE, MAQ_C_DISCO, MAQ_C_REINICIA, MAQ_C_VELOCIDAD, MAQ_C_INFORME, MAQ_C_FIN, MAQ_C_GUARDA };      /* SOMA_1253_DISQUETES: GUARDA, lo que quede por escribir en los disquetes; r[0] a 1 si hay que atender el disco y repetir */
enum { MAQ_E_ARRANCANDO = 0, MAQ_E_LISTO = 1, MAQ_E_ERROR = -1 };
struct maq_ctl {
    uint32_t magic, version;
    volatile uint32_t cmd, seq, hecho;
    volatile int32_t  estado;
    volatile uint32_t a[4];
    volatile int32_t  r[4];
    volatile uint8_t  teclas[16];          /* las teclas del Mac apretadas (128 codigos de ADB) */
    volatile uint32_t d_unidad, d_lba, d_n, d_escribe, d_listo; volatile int32_t d_res;      /* el sector que falta, como en pc_abi.h */
    volatile uint32_t raton_x, raton_y, raton_b;       /* 0 a 65535 en cada eje */
    volatile uint32_t son_n, son_hz, w, h, raton_usa, fuera;      /* raton_usa: el sistema del Mac ya mueve su puntero; fuera: las unidades que el Mac ha expulsado desde la ultima vez (un bit por unidad) */
    volatile uint8_t  pram[256];           /* la memoria del reloj, para guardarla */
    volatile uint8_t  tec[64]; volatile uint32_t tec_e, tec_l;      /* SOMA_1243_APPLE_1_Y_II: a los Apple de antes del Mac, letras: la ventana escribe en tec[tec_e % 64] y el proceso las recoge */
};
/* CORRE      a = {microsegundos}     r = {0 hecho; 1 falta un sector, y r[1] los microsegundos por hacer; r[2] 1 si la pantalla ha cambiado; r[3] 1 si el Mac se ha apagado solo}
 * DISCO      a = {unidad, sectores (0: fuera), 1: solo leer; 2: en orden de ProDOS (el Apple II)}
 * VELOCIDAD  a = {veces}             INFORME: r = {bytes, en MAQ_BUF} */
struct mac_req { uint32_t modelo, factor, hora, rom_n, ram_kb, pant; struct { uint32_t sect, solo; } d[MAQ_UNID]; uint8_t pram[256]; };      /* hora: segundos desde 1904, la local; pant: el monitor de los Mac II */
#endif
