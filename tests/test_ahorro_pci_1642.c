/* SOMA_1642_AHORRO_A_PRUEBA: el pci.c de verdad contra aparatos simulados (QEMU no anuncia L1): los enlaces solo se duermen si los dos extremos pueden, primero arriba y luego abajo, y
 * vuelven a como estaban; un aparato dormido que olvida su configuracion la recupera; y a nadie mas se le escribe nada. */
#include <stdio.h>
#include <string.h>
#include "pci.h"
#include "apic.h"
static int n, mal;
#define CK(c, q) do { n++; if (!(c)) { mal++; printf("FALLO: %s\n", q); } } while (0)
struct ap { uint8_t b, s, f; uint32_t c[64]; int esc; };
static struct ap A[16]; static int na; static uint32_t dir; static char orden[256]; static int no;
static struct ap *busca(void) { for (int i = 0; i < na; i++) if (((dir >> 16) & 255) == A[i].b && ((dir >> 11) & 31) == A[i].s && ((dir >> 8) & 7) == A[i].f) return &A[i]; return 0; }
void outl(uint16_t p, uint32_t v)
{
    if (p == 0xCF8) { dir = v; return; }
    struct ap *a = busca(); if (!a) { CK(0, "escribe a un aparato que no existe"); return; }
    uint32_t r = (dir & 0xFC) / 4; a->esc++;
    if (r == 0x50 / 4) orden[no++ % 250] = (char)('a' + (a - A));
    if (r == 1) { a->c[1] = (a->c[1] & 0xFFFF0000u & ~(v & 0xF9000000u)) | (v & 0xFFFF); return; }                        /* el estado se borra con unos */
    if (r == 0x44 / 4) { int de = a->c[r] & 3, hasta = v & 3; a->c[r] = v & ~0x8000u; if (de == 3 && !hasta) { a->c[1] &= 0xFFFF0000u; for (int i = 4; i < 10; i++) a->c[i] = 0; a->c[15] &= ~255u; a->c[0x80 / 4] &= 0xFFFF0000u; } return; }
    if (r == 0x50 / 4 || (r == 0x80 / 4 && a->c[r])) { a->c[r] = (a->c[r] & 0xFFFF0000u) | (v & 0xFFFF); CK(!(v >> 16), "no toca el estado del enlace"); return; }
    a->c[r] = v;
}
uint32_t inl(uint16_t p) { (void)p; struct ap *a = busca(); return a ? a->c[(dir & 0xFC) / 4] : 0xFFFFFFFFu; }
const struct apic_sys_info *apic_system_info(void) { return 0; }
int vmm_map_page(uint64_t a, uint64_t b, uint64_t c) { (void)a; (void)b; (void)c; return 0; }
void thread_sleep(uint32_t ms) { CK(ms >= 10, "espera lo que pide la norma"); }
/* la capacidad PCIe, en 0x40: LNKCAP en 0x4C y LNKCTL en 0x50 */
static struct ap *pon(int b, int s, int f, uint32_t clase, int cab, int sec, int l1, uint16_t ctl)
{
    struct ap *a = &A[na++]; memset(a, 0, sizeof *a); a->b = (uint8_t)b; a->s = (uint8_t)s; a->f = (uint8_t)f;
    a->c[0] = 0x24FD8086u; a->c[1] = 0x00100406u; a->c[2] = clase << 8; a->c[3] = (uint32_t)cab << 16 | 0x10; a->c[13] = 0x40;
    if ((cab & 0x7F) == 1) a->c[6] = (uint32_t)sec << 8; else { a->c[4] = 0xFE800004u; a->c[5] = 1; a->c[15] = 0x10B; }
    a->c[16] = 0x00020010u; a->c[19] = l1 ? 3u << 10 : 1u << 10; a->c[20] = 0x10110000u | ctl;
    return a;
}
int main(void)
{
    pon(0, 0, 0, 0x060000, 0, 0, 0, 0); A[0].c[1] = 6;                                    /* a: el puente del procesador, sin capacidades */
    pon(0, 0x1C, 0, 0x060400, 0x81, 2, 1, 0x40); pon(0, 0x1C, 4, 0x060400, 1, 3, 1, 0x42);   /* b, c: puertos; el segundo ya traia L1 */
    pon(0, 0x1C, 6, 0x060400, 1, 4, 1, 0); pon(0, 0x1D, 0, 0x060400, 1, 5, 0, 0);          /* d, e: uno con un aparato que no sabe; otro que no sabe el */
    pon(2, 0, 0, 0x028000, 0, 0, 1, 0x140); pon(3, 0, 0, 0x010802, 0, 0, 1, 0x140);        /* f: WiFi; g: NVMe */
    pon(4, 0, 0, 0x020000, 0, 0, 0, 0x40); pon(5, 0, 0, 0x020000, 0, 0, 1, 0x40);          /* h, i */
    pon(0, 0x1F, 0, 0x060100, 0x80, 0, 1, 0);                                              /* j: no es un puerto */
    struct ap antes[16]; memcpy(antes, A, sizeof A);
    CK(pci_aspm(1) == 2, "dos enlaces"); CK(pci_aspm(1) == 2, "pedirlo otra vez no cambia nada");
    CK(!strcmp(orden, "bfcg"), "primero el puerto y luego el aparato");
    CK((A[1].c[20] & 0xFFFF) == 0x42 && (A[5].c[20] & 0xFFFF) == 0x142 && (A[2].c[20] & 0xFFFF) == 0x42 && (A[6].c[20] & 0xFFFF) == 0x142, "L1, y lo demas como estaba");
    CK(!A[0].esc && !A[3].esc && !A[4].esc && !A[7].esc && !A[8].esc && !A[9].esc, "a los demas no se les escribe");
    memset(orden, 0, sizeof orden); no = 0; CK(pci_aspm(0) == 0, "quitado"); CK(!strcmp(orden, "gcfb"), "al quitarlo, al reves");
    for (int i = 0; i < na; i++) CK(!memcmp(A[i].c, antes[i].c, sizeof A[i].c), "todo como lo dejo el firmware");
    /* dormir el NVMe */
    struct ap *v = &A[6]; CK(pci_duerme(3, 0, 0, 1) == -1 && pci_duerme_bdf() == -1, "sin gestion de energia, no");
    CK(!memcmp(v->c, antes[6].c, sizeof v->c), "y queda igual");
    v->c[16] = 0x00037001u; v->c[17] = 0x8008u; v->c[0x70 / 4] = 0x00020010u; v->c[0x80 / 4] = 0x10110142u;     /* gestion de energia en 0x40 y PCIe en 0x70 */
    memcpy(antes, A, sizeof A);
    CK(pci_duerme(3, 0, 0, 1) == 1 && (v->c[17] & 3) == 3 && !(v->c[1] & 4) && pci_duerme_bdf() == 3 << 8, "dormido, y sin acceso a memoria");
    CK(pci_duerme(3, 0, 0, 1) == 1 && pci_duerme(2, 0, 0, 1) == -1, "uno solo");
    CK(pci_duerme(2, 0, 0, 0) == 0 && pci_duerme_bdf() >= 0, "despertar a otro no hace nada");
    CK(pci_duerme(3, 0, 0, 0) == 0 && !(v->c[17] & 3) && pci_duerme_bdf() == -1, "despierto");
    antes[6].c[17] &= ~0x8000u; CK(!memcmp(v->c, antes[6].c, sizeof v->c), "con sus direcciones, su permiso de memoria, su linea y su enlace");
    printf("%s test_ahorro_pci_1642: %d comprobaciones, %d fallos\n", mal ? "FALLO" : "ok ", n, mal); return mal != 0;
}
