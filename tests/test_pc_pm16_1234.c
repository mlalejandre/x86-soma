/* SOMA_1234_PC_WINDOWS: el modo protegido de 16 bits (el de Windows 3.x y los programas del 286), contra otro emulador. tests/asm/pc_pm16_1234.asm hace al azar miles de situaciones
 * (descriptores, anillos 1 a 3, puertas del 286 y del 386, faltas, vueltas) y ejecuta en cada una una instruccion: 4.000 de sistema y 4.000 de las que tocan memoria. Lo que queda (vector,
 * codigo de error, pila, registros, segmentos, memoria y tablas) se compara con lo que da Bochs 2.7 con el mismo programa, guardado en tests/pc_pm16_1234.dat (un resumen de cada caso; 0, los
 * 97 que difieren en banderas que Intel deja sin definir (siete son DIV, SOMA_1287_BANDERAS: Bochs no las toca y un 386 si), en el orden de dos faltas o en ARPL sobre algo de solo lectura, donde el 386 de verdad es el de test386).    test_pc_pm16_1234 [nivel] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/apps/pc_cpu.h"
static uint8_t *R, K[65536]; static struct pcc C; static uint32_t h, caso, mal, n_ref; static uint16_t ref[8192]; static char lin[256]; static int nl;
static uint8_t *pagina(void *x, uint32_t f, int e) { (void)x; if (f >= 0xF0000 && f < 0x100000) return e ? 0 : K + (f & 0xFFFF); return f < 0xF0000 ? R + f : 0; }
static uint8_t lee(void *x, uint32_t f) { (void)x; return f >= 0xFFFF0000u ? K[f & 0xFFFF] : 0xFF; }
static void esc(void *x, uint32_t f, uint8_t v) { (void)x; (void)f; (void)v; }
static uint32_t ent(void *x, uint16_t p, int b) { (void)x; (void)p; (void)b; return 0xFFFFFFFFu; }
static void sal(void *x, uint16_t p, uint32_t v, int b)
{
    (void)x; (void)b; if (p != 0xE9) return;
    if ((uint8_t)v != 10) { h = (h ^ (uint8_t)v) * 16777619u; if (nl < 255) lin[nl++] = (char)v; return; }
    uint16_t q = (uint16_t)(h ^ h >> 16); if (!q) q = 1;
    if (caso < n_ref && ref[caso] && ref[caso] != q && ++mal < 6) { lin[nl] = 0; printf("  caso %u: %s\n", caso + 1, lin); }
    caso++; h = 2166136261u; nl = 0;
}
static int acepta(void *x) { (void)x; return -1; }
int main(int n, char **v)
{
    FILE *f = fopen("tests/pc_pm16_1234.dat", "rb"); if (!f) return 2;
    R = calloc(1, 1 << 20); int fallos = 0;
    for (int g = 0; g < 2; g++) {
        uint32_t c[2]; memset(K, 0xFF, sizeof K); memset(R, 0, 1 << 20); if (fread(c, 4, 2, f) != 2 || c[0] > 0xFFF0 || c[1] > 8192 || fread(K, 1, c[0], f) != c[0] || fread(ref, 2, c[1], f) != c[1]) return 2;
        static const uint8_t S[5] = { 0xEA, 0, 0, 0, 0xF0 }; memcpy(K + 0xFFF0, S, 5); n_ref = c[1]; caso = mal = 0; h = 2166136261u; nl = 0; memset(&C, 0, sizeof C);
        C.pagina = pagina; C.lee = lee; C.esc = esc; C.ent = ent; C.sal = sal; C.acepta = acepta; pcc_reinicia(&C, n > 1 ? atoi(v[1]) : PCN_486); C.a20 = 0xFFFFFFFFu;
        for (int i = 0; i < 20000 && mal < 50 && !C.parado && !C.muerto; i++) (void)pcc_corre(&C, 100000);
        if (mal || caso < n_ref || C.muerto) { printf("test_pc_pm16_1234: FALLO: %u de %u distintos (grupo %d%s)\n", mal, caso, g, C.muerto ? ", la CPU se apaga" : ""); fallos = 1; }
    }
    free(R); fclose(f); if (fallos) return 1;
    puts("test_pc_pm16_1234: OK (8.000 situaciones del modo protegido de 16 bits, igual que en Bochs)"); return 0;
}
