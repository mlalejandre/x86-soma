/* SOMA_609_AVISOS: centro de avisos. Los avisos que informan de algo (los que duran 3 s o mas: Bluetooth, copias, impresion...)
 * quedan en un historial con su hora; la campana de la barra dice cuantos hay sin leer y abre la lista. «No molestar» los guarda
 * sin ensenarlos (salvo los urgentes, como la bateria casi agotada). Los avisos breves de lo que uno acaba de hacer («Copiado»)
 * se siguen viendo y no se guardan. */
#ifndef SOMA_AVISOS_H
#define SOMA_AVISOS_H
#include <stdint.h>

#define AVISOS_MAX 64
#define AVISO_TXT  120
struct aviso { char txt[AVISO_TXT]; uint8_t hora, min, urgente, pad; uint32_t veces; uint64_t ms; };

/* lo llama el aviso en pantalla: 1 = que se ensene, 0 = no (no molestar) */
int      avisos_registra(const char *txt, int urgente);
uint32_t avisos_n(void);
const struct aviso *avisos_i(uint32_t i);      /* 0 = el mas reciente */
uint32_t avisos_sin_leer(void);
void     avisos_leidos(void);
void     avisos_borra(void);
int      avisos_no_molestar(void);
void     avisos_pon_no_molestar(int si);       /* se recuerda en /etc/avisos.conf */
uint32_t avisos_firma(void);                   /* cambia cuando cambia algo que se ve en la barra */
int      avisos_cmd(const char *args, char *out, uint32_t cap);   /* orden "avisos" */
#endif
