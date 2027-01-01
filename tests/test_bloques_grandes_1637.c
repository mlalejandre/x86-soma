/* SOMA_1637_BLOQUES_GRANDES: el asignador de bloques grandes de verdad (mem_grande.c) con el de marcos de verdad (pmm_core.h), sobre una "memoria fisica" que es un
 * archivo sin nombre: proyectar una pagina es un mmap de ese trozo en su direccion. Asi, si dos bloques compartieran un marco, uno pisaria al otro, y leer
 * el hueco de detras es un fallo de verdad. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include <signal.h>
#include <unistd.h>
#include <sys/mman.h>
#include "soma_test.h"
#include "../src/arch/x86_64/pmm_core.h"
#include "../src/arch/x86_64/vmm.h"
#include "../src/arch/x86_64/mem_grande.h"

#define VENTANA 0x300000000000ULL
#define RAM (900ULL << 20)
static int fd; static struct pmmc P; static uint64_t estatico[131072 / 64]; static void *el_mapa; static long falla = -1;
static uint64_t pde[GR_RANURAS], pte[GR_RANURAS][512]; static int tablas;       /* las tablas de paginas de la ventana */
static void *mapa_de(uint64_t f) { (void)f; return el_mapa; }
static int fallo(void) { if (falla < 0) return 0; if (!falla) return 1; falla--; return 0; }
uintptr_t pmm_alloc_2m(void) { return fallo() ? 0 : (uintptr_t)pmmc_alloc_2m(&P); }
void pmm_free_2m(uintptr_t f) { for (int i = 0; i < 512; i++) pmmc_free(&P, f + (uint64_t)i * 4096u); }
uintptr_t pmm_alloc_frame_high(void) { return fallo() ? 0 : (uintptr_t)pmmc_alloc_high(&P); }
void pmm_free_frame(uintptr_t f) { pmmc_free(&P, f); }
static void proyecta(uint64_t va, uint64_t f, size_t n) { void *r = mmap((void *)(uintptr_t)va, n, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, fd, (off_t)f); if (r == MAP_FAILED) { perror("mmap"); exit(2); } }
static void quita_va(uint64_t va, size_t n) { void *r = mmap((void *)(uintptr_t)va, n, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED | MAP_NORESERVE, -1, 0); if (r == MAP_FAILED) { perror("munmap"); exit(2); } }
static uint32_t ran(uint64_t va) { return (uint32_t)((va - VENTANA) >> 21); }
uint64_t *vmm_entrada_2m(uint64_t va) { return &pde[ran(va)]; }
void vmm_pon_2m(uint64_t va, uint64_t e)
{
    uint32_t r = ran(va); if (pde[r] & VMM_FLAG_2M && !(e & VMM_FLAG_2M)) quita_va(VENTANA + ((uint64_t)r << 21), 2u << 20);
    if (e & VMM_FLAG_2M) { for (int i = 0; i < 512; i++) if (pte[r][i]) { printf("tabla con paginas al poner una de 2 MiB\n"); exit(2); } if (e & 0x1FF000) exit(3); proyecta(VENTANA + ((uint64_t)r << 21), e & 0x000FFFFFFFE00000ULL, 2u << 20); }
    pde[r] = e;
}
int vmm_map_page(uint64_t va, uint64_t f, uint64_t fl) { uint32_t r = ran(va); (void)fl; if (!(pde[r] & 1)) { pde[r] = 0x7000000000ULL | (uint64_t)r << 12 | 3; tablas++; } if (pde[r] & VMM_FLAG_2M) exit(4); pte[r][va >> 12 & 511] = f | 1; proyecta(va, f, 4096); return 0; }
int vmm_unmap_page(uint64_t va) { pte[ran(va)][va >> 12 & 511] = 0; quita_va(va, 4096); return 0; }
uint64_t vmm_virt_to_phys(uint64_t va) { uint32_t r = ran(va); if (pde[r] & VMM_FLAG_2M) return (pde[r] & 0x000FFFFFFFE00000ULL) + (va & 0x1FFFFF); return pte[r][va >> 12 & 511] & ~4095ULL; }

static uint64_t sem = 88172645463325252ull;
static uint32_t az(void) { sem ^= sem << 13; sem ^= sem >> 7; sem ^= sem << 17; return (uint32_t)(sem >> 16); }
static sigjmp_buf salto; static void segv(int s) { (void)s; siglongjmp(salto, 1); }
static int revienta(volatile uint8_t *p) { if (sigsetjmp(salto, 1)) return 1; *p = 1; return 0; }
struct b { uint8_t *p; size_t n; uint32_t sello; };
static void marca(struct b *b) { for (size_t i = 0; i + 4 <= b->n; i += 4093) { uint32_t v = b->sello ^ (uint32_t)i; memcpy(b->p + i, &v, 4); } uint32_t v = ~b->sello; memcpy(b->p + b->n - 4, &v, 4); }
static int intacto(const struct b *b) { uint32_t v; memcpy(&v, b->p + b->n - 4, 4); if (v != ~b->sello) return 0; for (size_t i = 0; i + 4 <= b->n - 4; i += 4093) { memcpy(&v, b->p + i, 4); if (v != (b->sello ^ (uint32_t)i)) return 0; } return 1; }
int main(void)
{
    fd = memfd_create("ram", 0); if (fd < 0 || ftruncate(fd, (off_t)RAM) != 0) { printf("bloques_grandes_1637: SE OMITE (sin memfd)\n"); return 0; }
    if (mmap((void *)(uintptr_t)VENTANA, (size_t)GR_RANURAS << 21, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED | MAP_NORESERVE, -1, 0) == MAP_FAILED) { printf("bloques_grandes_1637: SE OMITE (sin direcciones)\n"); return 0; }
    el_mapa = calloc(1, 65536); struct pmmc_region R[1] = { { 0, RAM } }; pmmc_build(&P, R, 1, estatico, 131072, mapa_de); signal(SIGSEGV, segv); signal(SIGBUS, segv);
    size_t usado0 = P.used; struct gr_cuenta c; uint64_t ms = 1000; const size_t MAR = (size_t)1 << 40, TOPE = 48u << 20;
    CHECK(gr_pide(4u << 20, 0, MAR, ms) == 0);                            /* sin iniciar: nada */
    gr_inicia(VENTANA);
    CHECK(gr_pide(GR_MINIMO - 1, 0, MAR, ms) == 0);
    /* una pantalla: 1920 x 1080 x 4. Paginas de 2 MiB y el resto sueltas, alineada, y detras no hay nada */
    size_t pant = 1920u * 1080u * 4u; uint8_t *a = gr_pide(pant, 2, MAR, ms); size_t sal = (uintptr_t)a & 0x1FFFFF; CHECK(a && sal >= 4096 && sal <= 7 * 4096 && sal % 4096 == 0); gr_cuentas(&c);
    CHECK_EQ_INT((int)c.grandes, 4); CHECK(c.proyectado - pant < 600u << 10); CHECK(revienta(a - sal + c.proyectado)); memset(a, 7, pant); CHECK_EQ_INT(gr_comprueba(), 0);
    CHECK_EQ_INT(gr_suelta(a + 4096, TOPE, ms), 0); CHECK_EQ_INT(gr_suelta(a + (2u << 20), TOPE, ms), 0);   /* punteros de dentro */
    CHECK_EQ_INT(gr_suelta(a, TOPE, ms), 1); CHECK_EQ_INT(gr_suelta(a, TOPE, ms), 0);                         /* y otra vez: no */
    size_t conella = P.used; uint8_t *a2 = gr_pide(pant, 2, MAR, ms + 5); CHECK(a2 == a && P.used == conella);  /* la misma, sin pedir un marco */
    a2[pant] = 1; CHECK_EQ_INT(gr_suelta(a2, TOPE, ms + 10), -1); a2 = gr_pide(pant, 2, MAR, ms + 10); a2[-1] = 0; CHECK_EQ_INT(gr_suelta(a2, TOPE, ms + 10), -1);   /* por delante, igual */
                                             /* se salio: se dice */
    gr_caduca(ms + 10 + GR_GUARDA_MS - 1); CHECK(P.used > usado0); gr_caduca(ms + 10 + GR_GUARDA_MS); CHECK_EQ_INT((int)(P.used - usado0), 0);   /* a los 10 s, todo devuelto */
    { uint8_t *w[8]; int iguales = 0; for (int i = 0; i < 8; i++) w[i] = gr_pide(pant, 2, MAR, ms + 10); for (int i = 1; i < 8; i++) iguales += !(((uintptr_t)w[i] ^ (uintptr_t)w[i - 1]) & 0x1FFFFF); CHECK_EQ_INT(iguales, 0); for (int i = 0; i < 8; i++) gr_suelta(w[i], 0, ms + 10); }   /* dos seguidos, nunca con la misma alineacion */
    /* sin memoria a mitad, en cada paso: nada perdido */
    int neg = 0; for (long n = 0; n < 700; n++) { falla = n; uint8_t *q = gr_pide((5u << 20) + 300000u, 1, MAR, ms); falla = -1; if (q) { gr_suelta(q, 0, ms); } else neg++; if (P.used != usado0) { CHECK_EQ_INT((int)n, -1); break; } }
    CHECK(neg > 200); CHECK_EQ_INT(gr_comprueba(), 0);
    /* el limite: lo guardado cede antes de decir que no */
    a = gr_pide(20u << 20, 0, MAR, ms); gr_suelta(a, TOPE, ms); CHECK(gr_pide(30u << 20, 0, 9u << 20, ms) == 0); a = gr_pide(20u << 20, 0, MAR, ms); gr_suelta(a, TOPE, ms); a = gr_pide(28u << 20, 0, 9u << 20, ms); CHECK(a != 0); gr_suelta(a, 0, ms);
    CHECK_EQ_INT((int)(P.used - usado0), 0);
    /* al azar: pedir, soltar, con falta de memoria de vez en cuando y el tiempo corriendo */
    static struct b v[90]; int mal = 0, dados = 0, no = 0;
    for (int k = 0; k < 9000; k++) {
        int i = (int)(az() % 90); ms += az() % 400;
        if (v[i].p) { if (!intacto(&v[i])) mal++; if (gr_suelta(v[i].p, az() % 3 ? TOPE : 8u << 20, ms) != 1) mal++; v[i].p = 0; }
        else {
            size_t n = GR_MINIMO + az() % (az() % 6 ? 6u << 20 : 40u << 20); if (az() % 9 == 0) n &= ~(size_t)0x1FFFFF; if (n < GR_MINIMO) n = GR_MINIMO;
            falla = az() % 25 == 0 ? (long)(az() % 900) : -1; v[i].p = gr_pide(n, (uint8_t)(i & 15), MAR, ms); falla = -1; v[i].n = n; v[i].sello = az();
            if (v[i].p) { dados++; if (((uintptr_t)v[i].p & 15) || !gr_es(v[i].p)) mal++; marca(&v[i]); } else no++;
        }
        if (k % 150 == 0) mal += gr_comprueba();
    }
    CHECK_EQ_INT(mal, 0); CHECK(dados > 2000); CHECK(no > 20); CHECK(tablas < 900);
    uint64_t du[256] = { 0 }; uint32_t bl[256] = { 0 }; gr_duenos(du, bl); gr_cuentas(&c); uint64_t s = 0, nb = 0; for (int i = 0; i < 256; i++) { s += du[i]; nb += bl[i]; } CHECK(s == c.usado && nb == c.vivos);
    for (int i = 0; i < 90; i++) if (v[i].p) { if (!intacto(&v[i])) mal++; gr_suelta(v[i].p, TOPE, ms); }
    gr_vacia(); gr_cuentas(&c);
    CHECK_EQ_INT(mal, 0); CHECK_EQ_INT((int)(P.used - usado0), 0); CHECK(c.proyectado == 0 && c.usado == 0 && c.guardado == 0 && c.grandes == 0 && c.vivos == 0); CHECK_EQ_INT(gr_comprueba(), 0);
    printf("  %d bloques dados, %d negados por falta de memoria, %d tablas de paginas\n", dados, no, tablas);
    TEST_MAIN_END("bloques_grandes_1637");
}
