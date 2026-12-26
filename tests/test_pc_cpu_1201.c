/* SOMA_1201_PC_CPU: el procesador de SOMA PC. 1) la muestra de lo que hizo un 386 de verdad (tests/pc_cpu_386_1201.dat: al menos un
 * caso de cada instruccion y tamano; el resto, con tools/pc_prueba_cpu.py); 2) lo que distingue al 8086 del 386; 3) interrupciones,
 * HLT y REP a trozos; 4) la falta triple; 5) codigo al azar en todos los niveles: con ASan y UBSan, no se sale de su memoria. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/apps/pc_cpu.h"
#define TOP (16u << 20)
static uint8_t *ram; static struct pcc C; static uint32_t g_top = TOP; static int g_vec = -1, g_io;
static uint8_t *pag(void *x, uint32_t f, int e) { (void)x; (void)e; return f < g_top ? ram + f : 0; }
static uint8_t le(void *x, uint32_t f) { (void)x; (void)f; return 0xFF; }
static void es(void *x, uint32_t f, uint8_t v) { (void)x; (void)f; (void)v; }
static uint32_t en(void *x, uint16_t p, int n) { (void)x; (void)p; g_io++; return n == 1 ? 0xFF : n == 2 ? 0xFFFF : 0xFFFFFFFFu; }
static void sa(void *x, uint16_t p, uint32_t v, int n) { (void)x; (void)p; (void)v; (void)n; g_io++; }
static int ac(void *x) { (void)x; int v = g_vec; g_vec = -1; C.intr = 0; return v; }
static uint32_t u32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static int fallos;
#define OK(x) do { if (!(x)) { printf("test_pc_cpu_1201: FALLO linea %d: %s\n", __LINE__, #x); fallos++; } } while (0)
static const int RM[8] = { PC_AX, PC_BX, PC_CX, PC_DX, PC_SI, PC_DI, PC_BP, PC_SP }, SM[6] = { PC_CS, PC_DS, PC_ES, PC_FS, PC_GS, PC_SS };

static int muestra(const char *ruta)
{
    FILE *f = fopen(ruta, "rb"); if (!f) { printf("test_pc_cpu_1201: falta %s\n", ruta); fallos++; return 0; }
    fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f);
    uint8_t *b = (uint8_t *)malloc((size_t)n); if (!b || fread(b, 1, (size_t)n, f) != (size_t)n) { fclose(f); free(b); fallos++; return 0; }
    fclose(f);
    int casos = 0;
    for (const uint8_t *p = b, *fin = b + n; p < fin; casos++) {
        uint32_t ni = p[0], nf = p[1], mask = u32(p + 2), exa = u32(p + 6), ri[16], rf[16]; p += 10;
        memcpy(ri, p, 64); memcpy(rf, p, 64); p += 64;
        uint32_t bm = u32(p); p += 4;
        for (int i = 0; i < 16; i++) if (bm >> i & 1) { rf[i] = u32(p); p += 4; }
        const uint8_t *mi = p, *mf = p + 4 * ni; p = mf + 4 * nf;
        pcc_reinicia(&C, PCN_386);
        for (uint32_t i = 0; i < ni; i++) ram[u32(mi + 4 * i) & 0xFFFFFF] = mi[4 * i + 3];
        for (int i = 0; i < 8; i++) C.r[RM[i]].d = ri[i];
        for (int i = 0; i < 6; i++) { C.s[SM[i]].sel = (uint16_t)ri[8 + i]; C.s[SM[i]].base = (ri[8 + i] & 0xFFFF) << 4; }
        C.a20 = 0xFFFFFF; pcc_salta_a(&C, (uint16_t)ri[8], ri[14]); pcc_flags_pon(&C, ri[15]); pcc_tlb_vacia(&C);
        int v = 0, mal = 0;
        do pcc_corre(&C, 1); while (!C.parado && !C.muerto && !C.excep && pcc_eip(&C) == ri[14] && C.s[PC_CS].sel == (uint16_t)ri[8] && ++v < 70000);
        if (C.excep) pcc_corre(&C, 0);
        for (int i = 0; i < 8; i++) mal |= C.r[RM[i]].d != rf[i];
        for (int i = 0; i < 6; i++) mal |= C.s[SM[i]].sel != (uint16_t)rf[8 + i];
        mal |= pcc_eip(&C) + (C.parado ? 0 : 1) != rf[14] || ((pcc_flags(&C) ^ rf[15]) & mask);
        for (uint32_t i = 0; i < nf; i++) {
            uint32_t d = u32(mf + 4 * i) & 0xFFFFFF; uint8_t mk = d == exa ? (uint8_t)mask : d == exa + 1 ? (uint8_t)(mask >> 8) : 0xFF;
            mal |= (mf[4 * i + 3] ^ ram[d]) & mk;
        }
        if (mal) { printf("test_pc_cpu_1201: caso %d distinto del 386\n", casos); fallos++; }
        for (uint32_t i = 0; i < ni; i++) ram[u32(mi + 4 * i) & 0xFFFFFF] = 0;
        for (uint32_t i = 0; i < nf; i++) ram[u32(mf + 4 * i) & 0xFFFFFF] = 0;
    }
    free(b);
    return casos;
}
static void pon(int nivel, const uint8_t *s, uint32_t n)
{
    memset(ram, 0, 0x20000);
    pcc_reinicia(&C, nivel);
    memcpy(ram + 0x1000, s, n); C.r[PC_SP].d = 0x800; pcc_salta_a(&C, 0, 0x1000);
    for (uint32_t i = 0; i < 256; i++) { ram[i * 4] = 0; ram[i * 4 + 1] = 0x20; }     /* todos los vectores a 0000:2000: HLT */
    ram[0x2000] = 0xF4;
}
#define PON(niv, ...) do { static const uint8_t s_[] = { __VA_ARGS__ }; pon(niv, s_, sizeof s_); } while (0)
static uint32_t rnd(void) { static uint32_t x = 12345; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x; }

int main(int argc, char **av)
{
    ram = (uint8_t *)calloc(1, TOP); if (!ram) return 2;
    C.pagina = pag; C.lee = le; C.esc = es; C.ent = en; C.sal = sa; C.acepta = ac;
    int casos = muestra(argc > 1 ? av[1] : "tests/pc_cpu_386_1201.dat");
    OK(casos > 1500);
    /* PUSH SP: el 8086 guarda el SP ya bajado */
    PON(PCN_86, 0x54, 0x58, 0xF4); pcc_corre(&C, 10); OK(C.r[PC_AX].w == 0x7FE);
    PON(PCN_386, 0x54, 0x58, 0xF4); pcc_corre(&C, 10); OK(C.r[PC_AX].w == 0x800);
    /* las banderas 12-15: asi distinguen los programas un 8086 de un 286 y de un 386 */
    PON(PCN_86, 0x31, 0xC0, 0x50, 0x9D, 0x9C, 0x58, 0xF4); pcc_corre(&C, 10); OK((C.r[PC_AX].w & 0xF000) == 0xF000);
    PON(PCN_286, 0xB8, 0x00, 0x70, 0x50, 0x9D, 0x9C, 0x58, 0xF4); pcc_corre(&C, 10); OK((C.r[PC_AX].w & 0xF000) == 0);
    PON(PCN_386, 0xB8, 0x00, 0x70, 0x50, 0x9D, 0x9C, 0x58, 0xF4); pcc_corre(&C, 10); OK((C.r[PC_AX].w & 0xF000) == 0x7000);
    /* desplazar 33: el 8086 no recorta la cuenta; desde el 186, 33 es 1 */
    PON(PCN_86, 0xB8, 0x01, 0x00, 0xB1, 33, 0xD3, 0xE0, 0xF4); pcc_corre(&C, 10); OK(C.r[PC_AX].w == 0);
    PON(PCN_186, 0xB8, 0x01, 0x00, 0xB1, 33, 0xD3, 0xE0, 0xF4); pcc_corre(&C, 10); OK(C.r[PC_AX].w == 2);
    /* una palabra en FFFF: el 8086 da la vuelta; el 386, falta 13 */
    PON(PCN_86, 0xA1, 0xFF, 0xFF, 0xF4); ram[0xFFFF] = 0x34; ram[0] = 0x12; pcc_corre(&C, 1); OK(C.r[PC_AX].w == 0x1234);
    PON(PCN_386, 0xA1, 0xFF, 0xFF, 0x90); pcc_corre(&C, 10); OK(pcc_eip(&C) == 0x2001 && C.parado && ram[0x7FA] == 0x00 && ram[0x7FB] == 0x10);
    /* la division por cero vuelve a la siguiente en el 186 y a la misma en el 386 */
    PON(PCN_186, 0xF6, 0xF3, 0x90); pcc_corre(&C, 10); OK(ram[0x7FA] == 0x02);
    PON(PCN_386, 0xF6, 0xF3, 0x90); pcc_corre(&C, 10); OK(ram[0x7FA] == 0x00);
    /* sin 1 MB: FFFF:0010 es 0 en el 8086 */
    PON(PCN_86, 0xB8, 0xFF, 0xFF, 0x8E, 0xD8, 0xA0, 0x10, 0x05, 0xF4); ram[0x500] = 0x5A; pcc_corre(&C, 10); OK(C.r[PC_AX].b[0] == 0x5A);
    /* registros de 32 bits en modo real */
    PON(PCN_386, 0x66, 0xB8, 0x78, 0x56, 0x34, 0x12, 0x66, 0xC1, 0xC0, 0x10, 0xF4); pcc_corre(&C, 10); OK(C.r[PC_AX].d == 0x56781234);
    /* HLT hasta la interrupcion; STI deja pasar una instruccion */
    PON(PCN_186, 0xFB, 0xF4, 0x40, 0xF4); pcc_corre(&C, 10); OK(C.parado && C.r[PC_AX].w == 0);
    g_vec = 8; C.intr = 1; ram[0x2000] = 0xCF; pcc_corre(&C, 10); OK(C.parado && C.r[PC_AX].w == 1);
    /* un REP largo se hace a trozos y admite interrupciones en medio */
    PON(PCN_186, 0xFB, 0xB9, 0x00, 0x40, 0xBF, 0x00, 0x80, 0xB0, 0x77, 0xFC, 0xF3, 0xAA, 0xF4);
    ram[0x2000] = 0x46; ram[0x2001] = 0xCF;           /* INC SI; IRET */
    pcc_corre(&C, 100); OK(C.r[PC_CX].w > 0 && C.r[PC_CX].w < 0x4000);
    g_vec = 8; C.intr = 1; for (int i = 0; i < 1000 && !C.parado; i++) pcc_corre(&C, 100);
    OK(C.r[PC_CX].w == 0 && C.r[PC_SI].w == 1 && ram[0x8000] == 0x77 && ram[0xBFFF] == 0x77 && ram[0xC000] == 0);
    /* la traza: una INT 1 por instruccion */
    PON(PCN_186, 0xB8, 0x02, 0x01, 0x50, 0x9D, 0x90, 0x90, 0xF4); ram[0x2000] = 0x43; ram[0x2001] = 0xCF; pcc_corre(&C, 40); OK(C.r[PC_BX].w >= 2);
    /* falta sobre falta sobre falta: la CPU se apaga y no se cuelga */
    PON(PCN_386, 0x0F, 0xFF); C.r[PC_SP].d = 1; pcc_corre(&C, 100); OK(C.muerto);
    /* al azar */
    g_top = 0x110000; long hechas = 0;
    for (int t = 0; t < 900; t++) {
        pcc_reinicia(&C, t % 6);
        for (uint32_t i = 0; i < 0x400; i++) ram[i] = (uint8_t)rnd();
        uint32_t b = rnd() % 0xF0000;
        for (uint32_t i = 0; i < 256; i++) ram[b + i] = (uint8_t)rnd();
        for (int i = 0; i < 8; i++) C.r[i].d = rnd() & (rnd() & 1 ? 0xFFFF : 0xFFFFFFFFu);
        for (int i = 0; i < 6; i++) if (i != PC_CS) { C.s[i].sel = (uint16_t)rnd(); C.s[i].base = (uint32_t)C.s[i].sel << 4; }
        pcc_salta_a(&C, (uint16_t)(b >> 4), b & 15);
        for (int k = 0; k < 40 && !C.muerto; k++) { C.parado = 0; if (rnd() % 7 == 0) { g_vec = (int)(rnd() & 255); C.intr = 1; } hechas += pcc_corre(&C, 50); }
    }
    OK(hechas > 50000);
    free(ram);
    if (fallos) return 1;
    printf("test_pc_cpu_1201: OK (%d casos iguales que en un 386, %ld instrucciones al azar)\n", casos, hechas);
    return 0;
}
