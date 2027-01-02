/* SOMA_1647_DICTADO_ADELANTADO: lo que comparten el nucleo (src/arch/x86_64/voz_sys.c) y el programa de voz (src/user/voz/voz.cpp) mientras se
 * dicta. El programa se lanza al empezar a hablar: carga el modelo y se calienta; el nucleo le va dejando aqui lo que graba el microfono y, al
 * soltar Alt, se lo dice. Una region de paginas normales en VOZ_BUZON_VA: la pagina 0 es struct voz_buzon; detras, el audio (16 bits, mono, 16 kHz).
 *
 * Quien escribe que: el nucleo, monton, args, muestras y orden; el programa, todo lo demas. El nucleo copia primero el audio y despues sube
 * "muestras"; pone "orden" cuando ya no va a subir mas. El programa lee "orden" ANTES que "muestras": si ve el final, tiene todo el audio. */
#ifndef SOMA_VOZ_ABI_H
#define SOMA_VOZ_ABI_H
#include <stdint.h>

#define VOZ_BUZON_VA       0x8030000000ULL
#define VOZ_BUZON_MAGIA    0x5A4F5644u                       /* "DVOZ" */
#define VOZ_BUZON_TASA     16000u
#define VOZ_BUZON_MUESTRAS (125u * VOZ_BUZON_TASA)           /* el dictado dura 2 minutos como mucho, y un margen */
#define VOZ_BUZON_AUDIO    4096u
#define VOZ_BUZON_PAGINAS  (1u + (VOZ_BUZON_MUESTRAS * 2u + 4095u) / 4096u)
#define VOZ_BUZON_PARCIAL  3000u

enum { VOZ_O_GRABANDO = 0, VOZ_O_FIN = 1, VOZ_O_CANCELA = 2 };                       /* orden */
enum { VOZ_E_CARGANDO = 0, VOZ_E_LISTO = 1, VOZ_E_RECONOCIENDO = 2, VOZ_E_HECHO = 3 };  /* estado */

struct voz_buzon {
    uint32_t magia, monton_mib;
    char     args[240];                                     /* las opciones, como en la linea de ordenes */
    volatile uint32_t muestras;                             /* cuantas hay ya */
    volatile uint32_t orden;
    volatile uint32_t estado;
    volatile uint32_t ms_carga, ms_caliente;                /* lo que tardo en cargar el modelo y en calentarse */
    volatile uint32_t parcial_ver, parcial_n;               /* texto reconocido hasta ahora: parcial_ver impar = se esta escribiendo */
    volatile uint32_t parcial_desde;                        /* SOMA_1651_ESCRIBE_ANTES: por que octeto del texto completo empieza parcial */
    volatile uint32_t seguro;                               /* octetos del texto completo que ya no van a cambiar (trozos cerrados) */
    char     parcial[VOZ_BUZON_PARCIAL];
};
#endif
