/* SOMA_1433_DECO_CORTOS: las direcciones cortas del 68000 -(xxx).w- que caen en la ROM: el desensamblador del Deconstructor las sigue y les pone su etiqueta,
 * y el ensamblador las vuelve a dejar igual. Antes, "jsr ($0400).w" era un numero suelto: lo que habia alli, si no se habia ejecutado, salia como datos */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "deco.h"
#include "deco_int.h"
void *deco_alloc(uint32_t n) { return malloc(n ? n : 1); }
void deco_free(void *p) { free(p); }
static int n, f;
#define CK(c, ...) do { n++; if (!(c)) { f++; printf("FALLO %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static const char *et(void *c, uint32_t d) { (void)c; static char b[16]; if (d != 0x400 && d != 0x7FFE) return 0; snprintf(b, sizeof b, "L_%06X", (unsigned)d); return b; }
static int32_t g_v = 0x400;
static int sim(void *c, const char *s, int32_t *v) { (void)c; if (!strcmp(s, "L_000400")) { *v = g_v; return 0; } if (!strcmp(s, "L_007FFE")) { *v = 0x7FFE; return 0; } return -1; }
static void va(const uint8_t *b, int l, const char *q, uint32_t de)
{
    char t[160]; uint32_t d = 0; int k = m68_dis(b, (uint32_t)l, 0x200, t, sizeof t, et, 0, &d); CK(k == l && !strcmp(t, q), "%d, %s y no %s", k, t, q); CK(d == de, "%s va a %X y no a %X", q, d, de);
    uint8_t o[24]; const char *e = 0; int j = m68_ensambla(t, 0x200, sim, 0, o, &e); CK(j == l && !e && !memcmp(o, b, (size_t)l), "%s: no vuelve a salir igual (%s)", t, e ? e : "");
}
int main(void)
{
    va((const uint8_t[]){ 0x4E, 0xB8, 4, 0 }, 4, "jsr (L_000400).w", 0x400); va((const uint8_t[]){ 0x4E, 0xF8, 0x7F, 0xFE }, 4, "jmp (L_007FFE).w", 0x7FFE); va((const uint8_t[]){ 0x41, 0xF8, 4, 0 }, 4, "lea (L_000400).w,a0", 0x400);
    va((const uint8_t[]){ 0x4E, 0xB8, 5, 0 }, 4, "jsr ($0500).w", 0x500);                       /* sin etiqueta, el numero */
    va((const uint8_t[]){ 0x4A, 0x38, 0x80, 0 }, 4, "tst.b ($8000).w", 0xFFFFFFFFu);             /* de $8000 para arriba es el final de la memoria, no la ROM */
    va((const uint8_t[]){ 0x4E, 0xB9, 0, 0, 4, 0 }, 6, "jsr (L_000400).l", 0x400);
    /* si al cambiar el programa la etiqueta se va lejos, se dice: antes se quedaba con los 16 bits de abajo */
    uint8_t o[24]; const char *e = 0; g_v = 0x7FFE; CK(m68_ensambla("jsr (L_000400).w", 0x200, sim, 0, o, &e) == 4 && !e, "hasta $7FFE cabe"); g_v = 0x8000; (void)m68_ensambla("jsr (L_000400).w", 0x200, sim, 0, o, &e); CK(e && strstr(e, "pon .l"), "en $8000 ya no: %s", e ? e : "-"); e = 0; (void)m68_ensambla("tst.b ($8000).w", 0x200, sim, 0, o, &e); CK(!e, "un numero, el que se ponga");
    printf("%s Deconstructor, direcciones cortas del 68000 (1433): %d comprobaciones, %d fallos\n", f ? "MAL" : "ok ", n, f); return f != 0;
}
