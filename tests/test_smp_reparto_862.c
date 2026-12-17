/* SOMA_862_NUCLEOS: que nucleos reciben los trozos de smp_parallel (src/core/smp_reparto.h).
 * Casos: el T480s (4 nucleos, 8 hilos) con las dos numeraciones de la MADT que se ven en la practica, sin hyperthreading, la IA
 * en marcha, la consola reservada, un nucleo que no arranco y el limite de 16. */
#include <stdio.h>
#include <string.h>
#include "smp_reparto.h"

static int fallos, n;
static void ck(int c, const char *d) { n++; if (!c) { fallos++; printf("  FALLO %s\n", d); } }
static int igual(const int *a, const int *b, int k) { for (int i = 0; i < k; i++) if (a[i] != b[i]) return 0; return 1; }
static void muestra(const char *t, const int *v, int k) { printf("  %s:", t); for (int i = 0; i < k; i++) printf(" %d", v[i]); printf("\n"); }

int main(void)
{
    int orden[SMPR_MAX], sal[SMPR_MAX], k;
    uint8_t est[SMPR_MAX];

    /* 1. T480s con la MADT por hilos seguidos (QEMU -smp 8,threads=2; algunos firmwares): fisico = APIC >> 1 = 0 0 1 1 2 2 3 3 */
    uint32_t seguidos[8] = { 0, 0, 1, 1, 2, 2, 3, 3 };
    k = smpr_orden(seguidos, 8, orden);
    { int esp[7] = { 2, 4, 6, 1, 3, 5, 7 }; ck(k == 7 && igual(orden, esp, 7), "hilos seguidos: primero los fisicos 1, 2 y 3"); muestra("orden (seguidos)", orden, k); }
    memset(est, SMPR_LIBRE, sizeof est);
    k = smpr_elige(orden, 7, seguidos, est, 8, 3, sal);
    { int esp[3] = { 2, 4, 6 }; ck(k == 3 && igual(sal, esp, 3), "4 trozos: los 4 nucleos fisicos (el 0 y tres secundarios en fisicos distintos)"); }
    k = smpr_elige(orden, 7, seguidos, est, 8, 15, sal);
    ck(k == 7, "todo libre: los 7 secundarios");

    /* 2. T480s con la MADT por nucleos primero (lo habitual en portatiles Intel): APIC 0 2 4 6 1 3 5 7 */
    uint32_t primero[8] = { 0, 1, 2, 3, 0, 1, 2, 3 };
    k = smpr_orden(primero, 8, orden);
    { int esp[7] = { 1, 2, 3, 4, 5, 6, 7 }; ck(k == 7 && igual(orden, esp, 7), "nucleos primero: el orden de la tabla ya es bueno"); }

    /* 3. La IA con sus 3 hilos en los fisicos 1, 2 y 3 (smp_user_free_fisicos): solo queda el hermano del 0 */
    k = smpr_orden(seguidos, 8, orden);
    memset(est, SMPR_LIBRE, sizeof est); est[2] = est[4] = est[6] = SMPR_OCUPADO;
    k = smpr_elige(orden, 7, seguidos, est, 8, 15, sal);
    ck(k == 1 && sal[0] == 1, "IA en marcha: el reparto usa el hermano del 0 (antes: todo en el 0), nunca el de un hilo de la IA");

    /* 4. Consola reservada en el fisico 3 (smp_kjob_reserve: el 7) y nada mas: fuera el 7 y su hermano 6 */
    memset(est, SMPR_LIBRE, sizeof est); est[7] = SMPR_OCUPADO;
    k = smpr_elige(orden, 7, seguidos, est, 8, 15, sal);
    { int esp[5] = { 2, 4, 1, 3, 5 }; ck(k == 5 && igual(sal, esp, 5), "consola: 5 secundarios, sin el reservado ni su hermano"); muestra("con la consola", sal, k); }

    /* 5. Un secundario que no arranco no se usa ni bloquea a su hermano */
    memset(est, SMPR_LIBRE, sizeof est); est[3] = SMPR_FUERA;
    k = smpr_elige(orden, 7, seguidos, est, 8, 15, sal);
    ck(k == 6, "uno fuera: los otros 6");
    for (int i = 0; i < k; i++) ck(sal[i] != 3, "el que no arranco no recibe trabajo");

    /* 6. Sin hyperthreading (fisico = APIC): el orden de siempre y nada se excluye por hermanos */
    uint32_t sin_ht[4] = { 0, 1, 2, 3 };
    k = smpr_orden(sin_ht, 4, orden);
    { int esp[3] = { 1, 2, 3 }; ck(k == 3 && igual(orden, esp, 3), "sin HT: 1 2 3"); }
    memset(est, SMPR_LIBRE, sizeof est); est[2] = SMPR_OCUPADO;
    k = smpr_elige(orden, 3, sin_ht, est, 4, 15, sal);
    ck(k == 2 && sal[0] == 1 && sal[1] == 3, "sin HT: un ocupado no quita a nadie mas");

    /* 7. Un nucleo: nada que repartir */
    k = smpr_orden(sin_ht, 1, orden);
    ck(k == 0, "un nucleo: orden vacio");
    ck(smpr_elige(orden, 0, sin_ht, est, 1, 15, sal) == 0, "un nucleo: nadie");

    /* 8. Mas de 16 procesadores: se recorta a SMPR_MAX, sin salirse de las tablas */
    uint32_t muchos[24]; for (int i = 0; i < 24; i++) muchos[i] = (uint32_t)(i >> 1);
    k = smpr_orden(muchos, 24, orden);
    ck(k == 15, "24 hilos: solo 15 secundarios (limite de 16)");
    int vistos[SMPR_MAX] = { 0 }, rep = 0;
    for (int i = 0; i < k; i++) { if (orden[i] < 1 || orden[i] >= SMPR_MAX || vistos[orden[i]]++) rep = 1; }
    ck(!rep, "24 hilos: cada secundario una vez y dentro del limite");

    /* 9. El maximo pedido se respeta */
    k = smpr_orden(seguidos, 8, orden);
    memset(est, SMPR_LIBRE, sizeof est);
    ck(smpr_elige(orden, 7, seguidos, est, 8, 0, sal) == 0, "max 0: nadie");
    ck(smpr_elige(orden, 7, seguidos, est, 8, 1, sal) == 1 && sal[0] == 2, "max 1: el primero del orden");

    printf("test_smp_reparto_862: %d comprobaciones, %d fallos\n", n, fallos);
    return fallos ? 1 : 0;
}
