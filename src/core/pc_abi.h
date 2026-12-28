/* SOMA_1203_PC_VENTANA: SOMA PC corre en un proceso de ring 3 (src/user/pcsvc.c), uno por maquina encendida; la ventana
 * (src/apps/pc_app.c) le habla por una region compartida. Un programa de DOS hostil que encuentre un fallo en el emulador solo rompe
 * ese proceso: no ve el nucleo, ni archivos, ni la red. Los sectores de los discos se los pide a la ventana, que solo lee y escribe
 * dentro de la imagen elegida.
 *
 * Entrada del proceso: struct pc_req. Region compartida en PC_SH_VA:
 *   pagina 0      struct pc_ctl (ordenes y resultados)
 *   PC_IMG_OFF    la pantalla, w x h pixeles XRGB seguidos
 *   PC_BUF_OFF    sectores, en los dos sentidos, y el texto de la pantalla
 *   PC_SON_OFF    lo que ha sonado en la ultima orden PC_C_CORRE
 * El nucleo escribe la orden y sus argumentos, sube seq y avisa; el proceso responde con hecho = seq. Todo lo que devuelve se
 * comprueba antes de usarlo. En AArch64 no hay proceso: la ventana llama a pc_motor.c directamente, con la misma estructura. */
#ifndef SOMA_PC_ABI_H
#define SOMA_PC_ABI_H
#include <stdint.h>

#define PC_SH_VA    0x8020000000ULL
#define PC_MAGIC    0x43504F53u            /* "SOPC" */
#define PC_VERSION  7u                     /* SOMA_1219_PC_CD: cd; SOMA_1214_PC_SVGA: la pantalla, de hasta 1280x1024; SOMA_1205_PC_COMPARTIDA: f_pide, f_hecho; SOMA_1206_PC_VGA: el raton; SOMA_1207_PC_SONIDO: son_n */
#define PC_ABI_W    1280u                  /* la pantalla mas grande */
#define PC_ABI_H    1024u
#define PC_IMG_OFF  4096u
#define PC_IMG_MAX  (PC_ABI_W * PC_ABI_H * 4u)
#define PC_BUF_OFF  ((PC_IMG_OFF + PC_IMG_MAX + 4095u) & ~4095u)
#define PC_BUF_MAX  65536u                 /* 128 sectores */
#define PC_SON_OFF  (PC_BUF_OFF + PC_BUF_MAX)   /* SOMA_1207_PC_SONIDO: pares de 16 bits, a PC_SON_HZ por segundo */
#define PC_SON_MAX  6144u
#define PC_SON_HZ   49716u
#define PC_SH_PAGES ((PC_SON_OFF + PC_SON_MAX * 4u) / 4096u)
#define PC_UNID     4u                     /* A:, B: y dos discos duros */
#define PC_U_CD     8u                     /* SOMA_1219_PC_CD: PC_C_DISCO con el lector de CD: a[1], si hay disco */

enum { PC_C_NADA = 0, PC_C_CORRE, PC_C_DISCO, PC_C_REINICIA, PC_C_VELOCIDAD, PC_C_TEXTO, PC_C_FIN };
enum { PC_E_ARRANCANDO = 0, PC_E_LISTO = 1, PC_E_ERROR = -1 };
struct pc_ctl {
    uint32_t magic, version;
    volatile uint32_t cmd, seq, hecho;
    volatile int32_t  estado;
    volatile uint32_t a[4];
    volatile int32_t  r[4];
    volatile uint8_t  teclas[32];          /* las teclas del PC apretadas (256 bits; los codigos de teclado_pulsada) */
    /* lo que pide el proceso cuando PC_C_CORRE devuelve r[0] = 1 */
    volatile uint32_t d_unidad, d_lba, d_n, d_escribe;
    volatile uint32_t d_listo;             /* la ventana: hecho, con el resultado en d_res (0 o -1) */
    volatile int32_t  d_res;
    /* SOMA_1205_PC_COMPARTIDA: la unidad S:. En mitad de una orden, el proceso deja en PC_BUF una peticion (struct pcr_op y, en PCR_DATOS, sus
     * datos), sube f_pide y espera a que la ventana la atienda y ponga f_hecho = f_pide */
    volatile uint32_t f_pide, f_hecho;
    /* SOMA_1206_PC_VGA: donde esta el puntero dentro de la pantalla (0-65535 en cada eje) y los botones (1 izquierdo, 2 derecho); el proceso
     * dice si el programa de dentro usa el raton (entonces el puntero de SOMA se quita de encima) */
    volatile uint32_t raton_x, raton_y, raton_b, raton_usa;
    volatile int32_t  raton_ex, raton_ey;  /* SOMA_1257: lo empujado contra los bordes desde que se encendio, en pantallas de 640 x 400 */
    volatile uint32_t son_n;               /* SOMA_1207_PC_SONIDO: pares en PC_SON_OFF tras cada PC_C_CORRE */
    volatile uint32_t w, h;                /* el tamano de la pantalla */
    volatile uint32_t letras;              /* SOMA_1261_UNIDADES: con que letra ve DOS el CD (los 8 bits bajos) y la carpeta compartida (los siguientes): 1, la A:; 0, no la ve */
    volatile uint32_t trab[2];             /* SOMA_1262_VELOCIDAD: ciclos del procesador que ha costado la ultima orden, sin lo que ha esperado por los archivos (0: no se sabe) */
    volatile uint32_t apaga;               /* SOMA_1270_APAGAR: el sistema de dentro ha pedido apagar el PC */
    volatile uint32_t mips;                /* instrucciones hechas desde el arranque, en miles */
    volatile uint32_t nucleo;              /* SOMA_1279_FRECUENCIA: a que va el nucleo que emula, en milesimas de la frecuencia del contador de ciclos (0: aun no se sabe) */
};
/* PC_C_CORRE      a = {microsegundos}           r = {0 hecho; 1 falta un sector (d_*), y r[1] microsegundos por hacer; r[2] 1 si la
 *                                               pantalla ha cambiado (y esta en PC_IMG_OFF)}
 * PC_C_DISCO      a = {unidad, sectores (0: sacarlo), solo leer}      PC_BUF: su primer sector (para la geometria)
 * PC_C_VELOCIDAD  a = {instrucciones por milisegundo}
 * PC_C_TEXTO      r = {bytes}                   PC_BUF: lo que pone la pantalla, en la pagina 437 */
struct pc_req {
    uint32_t perfil, ipms, arranque, compartida;   /* compartida: 1 si hay carpeta para S: */
    int64_t  hora;                         /* la hora local (segundos desde 1970) */
    struct { uint32_t total, solo; } d[PC_UNID];
    uint32_t cd, suya;                     /* hay un disco en el lector; suya: la velocidad de su procesador con el Turbo puesto (SOMA_1277) */
    uint8_t  mbr[2][512];                  /* el primer sector de cada disco duro */
};
#endif
