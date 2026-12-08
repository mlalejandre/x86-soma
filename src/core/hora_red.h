#ifndef SOMA_HORA_RED_H
#define SOMA_HORA_RED_H
/* SOMA_587_HORA_RED: la hora por la red. El nucleo no habla con Internet: la hora se toma de la cabecera Date de varias
 * respuestas HTTPS pedidas con el cliente aislado (netsvc, anillo 3). El certificado se comprueba entero salvo las fechas
 * (con el reloj mal no se podrian comprobar: es lo que se quiere arreglar) y hacen falta al menos dos servidores distintos que
 * coincidan en 5 segundos. Se sincroniza al poco de arrancar y cada 12 horas; "hora red no" lo apaga (se guarda en
 * /etc/hora.conf). En cuanto la hora es fiable, el nucleo empieza a comprobar tambien la caducidad de los certificados. */
#include <stdint.h>

#define HORA_RED_MIN_SEG   1767225600LL     /* 2026-01-01: una hora anterior es imposible (el sistema es de despues) */
#define HORA_RED_ACUERDO   5000             /* ms: dos fuentes coinciden si difieren en menos */
#define HORA_RED_FUENTES   3

/* elige la hora entre n estimaciones (milisegundos que hay que sumar al reloj del sistema para tener la hora UTC en ms;
 * 0 = esa fuente fallo). Devuelve cuantas fuentes coinciden (0 si menos de 2) y deja en *res la mediana del grupo. */
static inline int hora_red_decide(const int64_t *d, int n, int64_t *res)
{
    int mejor = -1, mc = 0;
    for (int i = 0; i < n; i++) {
        if (d[i] == 0) continue;
        int c = 0;
        for (int j = 0; j < n; j++) {
            if (d[j] == 0) continue;
            int64_t x = d[i] - d[j]; if (x < 0) x = -x;
            if (x < HORA_RED_ACUERDO) c++;
        }
        if (c > mc) { mc = c; mejor = i; }
    }
    if (mc < 2) return 0;
    int64_t g[HORA_RED_FUENTES * 2]; int k = 0;                       /* el grupo, ordenado: su mediana */
    for (int j = 0; j < n && k < (int)(sizeof g / sizeof g[0]); j++) {
        if (d[j] == 0) continue;
        int64_t x = d[mejor] - d[j]; if (x < 0) x = -x;
        if (x < HORA_RED_ACUERDO) { int p = k++; while (p > 0 && g[p - 1] > d[j]) { g[p] = g[p - 1]; p--; } g[p] = d[j]; }
    }
    *res = g[k / 2];
    return mc;
}

void hora_red_inicia(void);                                      /* el hilo que sincroniza (lo arranca el nucleo) */
int  hora_red_sincroniza(char *msg, uint32_t cap);               /* ahora mismo; 0 = bien (msg: lo que paso) */
int  hora_red_cmd(const char *a, char *o, uint32_t cap);         /* orden "hora red [si|no]" */
int  hora_red_fiable(void);                                      /* 1 si la hora ya se comprobo por la red */

#endif
