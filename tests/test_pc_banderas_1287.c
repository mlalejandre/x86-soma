/* SOMA_1287_BANDERAS: las banderas que deja DIV en un 386 de verdad (capturas de SingleStepTests/80386, de Daniel Balsom, licencia MIT: una de cada combinacion), y las dos preguntas
 * con las que los programas distinguian un Intel de un Cyrix (5 entre 2) y de un NexGen (5555h entre 2) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc_cpu.h"
static uint8_t ram[0x110000]; static struct pcc C;
static uint8_t *pag(void *x, uint32_t f, int e) { (void)x; (void)e; return f < sizeof ram ? ram + f : 0; }
static uint8_t lee(void *x, uint32_t f) { (void)x; (void)f; return 0xFF; }
static void esc(void *x, uint32_t f, uint8_t v) { (void)x; (void)f; (void)v; }
static int fallos;
#define OK(x) do { if (!(x)) { printf("test_pc_banderas_1287: FALLO linea %d: %s (nivel %d, fl %03X)\n", __LINE__, #x, n, pcc_flags(&C) & 0x8D5); fallos++; } } while (0)
static void corre(int n, const uint8_t *p, uint32_t l, uint64_t a, uint32_t b, int t)
{
    memset(&C, 0, sizeof C); C.pagina = pag; C.lee = lee; C.esc = esc; pcc_reinicia(&C, n); memcpy(ram + 0x600, p, l); pcc_salta_a(&C, 0, 0x600);
    C.r[PC_AX].d = t == 4 ? (uint32_t)a : t == 2 ? (uint32_t)a & 0xFFFF : (uint32_t)a; C.r[PC_DX].d = t == 4 ? (uint32_t)(a >> 32) : t == 2 ? (uint32_t)a >> 16 : 0; C.r[PC_BX].d = b; pcc_flags_pon(&C, 0x46);
}
int main(void)
{
    static const struct { int t; uint64_t a; uint32_t b, f; } T[] = {
        { 1, 0x341Dull, 0x92, 0x000 }, { 1, 0x8445ull, 0xF0, 0x001 }, { 1, 0x393Full, 0x91, 0x004 }, { 1, 0xC8F7ull, 0xF7, 0x005 },
        { 1, 0x87F1ull, 0xAD, 0x010 }, { 1, 0x0ull, 0xFF, 0x011 }, { 1, 0x396ull, 0xB, 0x014 }, { 1, 0x76EFull, 0xFF, 0x015 },
        { 1, 0x41ull, 0x41, 0x044 }, { 1, 0xABDBull, 0xC2, 0x081 }, { 1, 0x316Eull, 0x64, 0x085 }, { 1, 0x16ull, 0x1B, 0x091 },
        { 1, 0xE6DFull, 0xFF, 0x095 }, { 1, 0x5152ull, 0x70, 0x800 }, { 1, 0xD8ull, 0x75, 0x804 }, { 1, 0x3594ull, 0x62, 0x810 },
        { 1, 0x3263ull, 0x6E, 0x814 }, { 1, 0x3CE2ull, 0x86, 0x881 }, { 1, 0x9EE7ull, 0xC3, 0x885 }, { 1, 0x7236ull, 0x98, 0x891 },
        { 1, 0x41ull, 0xA8, 0x895 }, { 2, 0x226E41B1ull, 0x41B1, 0x000 }, { 2, 0x8BA66033ull, 0xA691, 0x001 }, { 2, 0xF81Bull, 0x8, 0x004 },
        { 2, 0x178A736Aull, 0x9A5E, 0x005 }, { 2, 0x96F874E6ull, 0x9E48, 0x010 }, { 2, 0x91E118DBull, 0xE69A, 0x011 }, { 2, 0xEA05ull, 0x86CF, 0x014 },
        { 2, 0xA7BEA462ull, 0xFFFF, 0x015 }, { 2, 0x6DED8000ull, 0x8000, 0x044 }, { 2, 0x5BF2C8F7ull, 0xC8F7, 0x081 }, { 2, 0xB93B511Eull, 0xE510, 0x085 },
        { 2, 0x80646D20ull, 0xC8BD, 0x091 }, { 2, 0x176Aull, 0x6AAF, 0x095 }, { 2, 0x5CFA4D27ull, 0x7162, 0x800 }, { 2, 0x3CCD0FEBull, 0x703A, 0x804 },
        { 2, 0x29168081ull, 0x7FFF, 0x810 }, { 2, 0x2DEC1706ull, 0x5236, 0x814 }, { 2, 0x14AEull, 0x8000, 0x881 }, { 2, 0x6BB17FFFull, 0xD9F0, 0x885 },
        { 2, 0xDA9FEF7Dull, 0xDCF9, 0x891 }, { 2, 0x592855FDull, 0x94ED, 0x895 }, { 4, 0x1DF264FA8DDE316Eull, 0xB6FE4E5B, 0x000 }, { 4, 0xEFC9F39500000009ull, 0xFF8DBD80, 0x001 },
        { 4, 0x4B43F81Bull, 0x8, 0x004 }, { 4, 0x7D118BA600066033ull, 0xFC8DA691, 0x005 }, { 4, 0x1E7FD505BFB775FAull, 0x96F25D6A, 0x010 }, { 4, 0x63B4EEAA3991E42Cull, 0xFB24C15B, 0x011 },
        { 4, 0x5094176Aull, 0x28796AAF, 0x014 }, { 4, 0x93FECD47E96EEE14ull, 0xDFE139D7, 0x015 }, { 4, 0x3A619D9Cull, 0x3A619D9C, 0x044 }, { 4, 0x33F86BB100007FFFull, 0x3589D9F0, 0x081 },
        { 4, 0x173BE3FE4E1419C1ull, 0xE7C877C1, 0x085 }, { 4, 0x48C9D278DE255FE5ull, 0xD6202C0F, 0x091 }, { 4, 0x34B5AF9DFFFFFFFFull, 0xC612E499, 0x095 }, { 4, 0x3FFFFFFF1F8FDD6Aull, 0x7AD51714, 0x800 },
        { 4, 0xD5C592DE29C0AAFull, 0x7875EB58, 0x804 }, { 4, 0x124F9BF91054E930ull, 0x7B234D6C, 0x810 }, { 4, 0x404231F31EBE847Eull, 0x7FFFFFFF, 0x814 }, { 4, 0x7254D9C500000016ull, 0x92BB061B, 0x881 },
        { 4, 0xAF2BD18CC97E6EA9ull, 0xC97E6EA9, 0x885 }, { 4, 0x6F5BE89337100501ull, 0x9D1B6864, 0x891 }, { 4, 0x1D4C3E1771ull, 0xEDBF61FE, 0x895 }
    };
    static const uint8_t D8[] = { 0xF6, 0xF3 }, D16[] = { 0xF7, 0xF3 }, D32[] = { 0x66, 0xF7, 0xF3 }; static const int N[4] = { PCN_386, PCN_486, PCN_586, PCN_586M };
    for (int k = 0; k < 4; k++) { int n = N[k];
        for (uint32_t i = 0; i < sizeof T / sizeof *T; i++) { corre(n, T[i].t == 1 ? D8 : T[i].t == 2 ? D16 : D32, T[i].t == 4 ? 3 : 2, T[i].a, T[i].b, T[i].t); (void)pcc_corre(&C, 1); OK((pcc_flags(&C) & 0x8D5) == T[i].f); }
        corre(n, D8, 2, 5, 2, 1); pcc_flags_pon(&C, 2); (void)pcc_corre(&C, 1); OK((pcc_flags(&C) & 0xD5) != 0);          /* un Cyrix las dejaria a cero */
        corre(n, D16, 2, 0x5555, 2, 2); (void)pcc_corre(&C, 1); OK(!(pcc_flags(&C) & 0x40)); }                            /* un NexGen dejaria la Z puesta */
    if (fallos) return 1;
    printf("test_pc_banderas_1287: OK (%d divisiones de un 386, en cuatro procesadores)\n", (int)(sizeof T / sizeof *T)); return 0;
}
