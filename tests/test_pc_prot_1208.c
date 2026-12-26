/* SOMA_1208_PC_PROTEGIDO: el modo protegido del 386 de SOMA PC, con tests/asm/pc_prot_1208.asm: cada paso deja su letra y cada falta, su vector, su codigo
 * y CR2. Y programas de basura en modo protegido, con descriptores y tablas de paginas al azar: nada se sale (ASan). La prueba grande, test386, se
 * pasa aparte (docs/PARCHE_1208_PC_PROTEGIDO.md). */
#include <stdio.h>
#include <string.h>
#include "../src/apps/pc_cpu.h"
static uint8_t R[1u << 20], K[8192], S[4096]; static uint32_t n; static struct pcc C;
static uint8_t *pagina(void *x, uint32_t f, int e) { (void)x; (void)e; return f < sizeof R ? R + f : 0; }
static uint8_t lee(void *x, uint32_t f) { (void)x; (void)f; return 0xFF; }
static void esc(void *x, uint32_t f, uint8_t v) { (void)x; (void)f; (void)v; }
static uint32_t ent(void *x, uint16_t p, int b) { (void)x; (void)p; (void)b; return 0; }
static void sal(void *x, uint16_t p, uint32_t v, int b) { (void)x; (void)b; if (p == 0xE9 && n < sizeof S) S[n++] = (uint8_t)v; }
static int acepta(void *x) { (void)x; return 0x30; }
static void prepara(int nivel, size_t t)
{
    memset(R, 0, sizeof R); memset(&C, 0, sizeof C); memcpy(R + 0x10000, K, t); n = 0;
    C.pagina = pagina; C.lee = lee; C.esc = esc; C.ent = ent; C.sal = sal; C.acepta = acepta; pcc_reinicia(&C, nivel); pcc_salta_a(&C, 0x1000, 0);
}
int main(int argc, char **av)
{
    static const uint8_t E[] = { 'A', 'F', 13, 0, 0, 'F', 13, 0, 0, 'F', 11, 0x28, 0, 'F', 13, 0, 0x10, 'B', 'F', 13, 0, 0, 'C', 'F', 14, 2, 0, 0x23, 0x01, 0x05, 0, 'D', 'S', '3', 'P', '0', 'F', 14, 5, 0, 0, 0x20, 0x05, 0,
        'F', 13, 0, 0, 'F', 14, 7, 0, 0, 0x10, 0x05, 0, 'F', 13, 0, 0, 'V', 'M', 'F', 13, 0, 0, 'T', 'U', 'R' };
    FILE *f = fopen("tests/pc_prot_1208.dat", "rb"); size_t t = f ? fread(K, 1, sizeof K, f) : 0; if (f) fclose(f);
    if (t < 1000) { puts("test_pc_prot_1208: falta tests/pc_prot_1208.dat"); return 1; }
    for (int nivel = PCN_386; nivel <= PCN_586; nivel++) {
        prepara(nivel, t); for (int i = 0; i < 100 && !C.parado && !C.muerto; i++) (void)pcc_corre(&C, 1000);
        if (n != sizeof E || memcmp(S, E, n) || C.muerto) {
            printf("test_pc_prot_1208: MAL (nivel %d, %u de %zu, eip %X, vec %u err %X)\n  ", nivel, n, sizeof E, pcc_eip(&C), C.ex_vec, C.ex_err);
            for (uint32_t i = 0; i < n; i++) printf(i < sizeof E && S[i] == E[i] ? "%02X " : "[%02X] ", S[i]);
            puts(""); return 1;
        }
    }
    /* basura: el mismo programa con bytes cambiados al azar (codigo, tablas, TSS), y las interrupciones llegando cuando quieren */
    uint32_t r = 12345; uint64_t hechas = 0; int vueltas = argc > 1 && av[1][0] == 'l' ? 200000 : 1000;
    for (int v = 0; v < vueltas; v++) {
        prepara(PCN_386 + v % 3, t);
        for (uint32_t k = 0; k < 1u + (uint32_t)v % 12; k++) { r ^= r << 13; r ^= r >> 17; r ^= r << 5; R[0x10000 + r % (uint32_t)t] = (uint8_t)(r >> 24); }
        for (int i = 0; i < 6 && !C.muerto; i++) { (void)pcc_corre(&C, 700); C.intr = (uint8_t)(r >> i & 1); r = r * 1103515245u + 12345u; if ((r >> 16 & 7) == 0) R[0x20000 + (r >> 8 & 0x1FFF)] = (uint8_t)r; }
        hechas += C.hechas;
    }
    printf("test_pc_prot_1208: OK (segmentos, paginas, anillo 3, puertas, V86 y tareas; %llu instrucciones de basura)\n", (unsigned long long)hechas);
    return 0;
}
