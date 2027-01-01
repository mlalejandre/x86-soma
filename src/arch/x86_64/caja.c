/* SOMA_1632_CAJA_NEGRA: ver caja.h. Lo unico que se hace con interrupciones o desde el panico es escribir en la cabecera: sin cerrojos,
 * sin memoria dinamica. La zona la aparta pmm.c (nadie la recibe) y esta proyectada por identidad desde boot.s. */
#include <stdint.h>
#include "caja.h"
#include "caja_core.h"
#include "bootfb.h"
#include "pmm.h"
#include "console.h"
#include "io.h"

#define RANURA (CAJA_TAM / 2)
#define CAP    ((uint32_t)(RANURA - CAJA_CAB))
static struct caja_cab *g_c;                               /* la de este arranque (0: no hay caja) */
static const struct caja_cab *g_ant; static struct caja_cab g_ant_cab;

static struct caja_cab *ranura(int i) { return (struct caja_cab *)(uintptr_t)(CAJA_DIR + (uint64_t)i * RANURA); }
static inline char *texto(const struct caja_cab *c) { return (char *)(uintptr_t)c + CAJA_CAB; }
static void a_la_ram(const void *p, uint32_t n)
{
    uintptr_t a = (uintptr_t)p & ~63ull, b = (uintptr_t)p + n;
    for (; a < b; a += 64) __asm__ volatile ("clflush (%0)" : : "r"(a) : "memory");
    __asm__ volatile ("mfence" : : : "memory");
}
static void sella(void) { g_c->suma = caja_suma(g_c); a_la_ram(g_c, CAJA_CAB); }

void caja_inicia(void)
{
    if (bootinfo_has_option("soma.caja=off") || !pmm_caja_ram()) return;   /* tambien a prueba de fallos: es cuando hace falta. No es RAM o GRUB ha puesto ahi un modulo */
    int ant = caja_anterior(ranura(0), ranura(1), CAP);
    uint32_t n = 1;
    if (ant >= 0) { g_ant = ranura(ant); g_ant_cab = *g_ant; n = g_ant_cab.arranque + 1; }
    struct caja_cab *c = ranura(ant == 0 ? 1 : 0);
    caja_empieza(c, CAP, n, 0);
    klog_muda(texto(c), CAP);                              /* lo ya escrito pasa a la caja y se sigue en ella */
    g_c = c; klog_linea = caja_escrito; g_c->total = klog_written(); a_la_ram(texto(c), (uint32_t)(g_c->total < CAP ? g_c->total : CAP)); sella();
    if (caja_hay_anterior()) { kprint("CAJA NEGRA: el arranque anterior "); kprint(caja_anterior_como()); kprint("; su registro: dmesg anterior\n"); }
}
void caja_escrito(uint64_t total, const char *fin, uint32_t n)
{
    if (!g_c) return;
    const char *t = texto(g_c);
    if (n > CAP) n = CAP;
    uint32_t pos = (uint32_t)(fin - t);                    /* octeto siguiente al ultimo escrito */
    if (n <= pos) a_la_ram(t + pos - n, n);
    else { a_la_ram(t, pos); a_la_ram(t + CAP - (n - pos), n - pos); }
    g_c->total = total; sella();
}
void caja_etapa(uint32_t e) { if (g_c) { g_c->etapa = e; sella(); } }
void caja_estado(uint32_t e) { if (g_c) { g_c->estado = e; sella(); } }
int caja_hay_anterior(void) { return g_ant && g_ant_cab.estado != CAJA_APAGADO; }
uint32_t caja_anterior_lee(char *out, uint32_t max) { return g_ant ? caja_lee(&g_ant_cab, texto(g_ant), out, max) : 0; }
const char *caja_anterior_como(void)
{
    static char b[64]; uint32_t k = 0;
    const char *s = !g_ant ? "no dejo registro" : g_ant_cab.estado == CAJA_ARRANCANDO ? "se quedo arrancando, en la etapa " :
                    g_ant_cab.estado == CAJA_PANICO ? "acabo en panico, tras la etapa " : g_ant_cab.estado == CAJA_EN_MARCHA ? "llego al escritorio y se reinicio sin apagarse" : "se apago bien";
    while (*s && k < 56) b[k++] = *s++;
    if (g_ant && (g_ant_cab.estado == CAJA_ARRANCANDO || g_ant_cab.estado == CAJA_PANICO)) {
        uint32_t v = g_ant_cab.etapa % 100; if (v >= 10) b[k++] = (char)('0' + v / 10); b[k++] = (char)('0' + v % 10);
    }
    b[k] = 0; return b;
}

/* El final de un panico. Apagar con el boton borraria la caja: se ofrece reiniciar en caliente con una tecla del teclado del portatil
 * (se pregunta al 8042 a mano: aqui no hay interrupciones). Sin 8042 se queda parado, como siempre. */
void caja_reinicia(void)
{
    __asm__ volatile ("cli; wbinvd");                      /* lo que quede en la cache, a la RAM */
    outb(0xCF9, 0x02); for (int i = 0; i < 1000; i++) io_wait();
    outb(0xCF9, 0x06); for (int i = 0; i < 100000; i++) io_wait();   /* reinicio sin cortar la corriente */
    for (int i = 0; i < 10000; i++) if (!(inb(0x64) & 2)) break;
    outb(0x64, 0xFE); for (int i = 0; i < 100000; i++) io_wait();
    struct { uint16_t lim; uint64_t base; } __attribute__((packed)) nula = { 0, 0 };
    __asm__ volatile ("lidt %0; int3" : : "m"(nula));
    for (;;) __asm__ volatile ("cli; hlt");
}
void caja_fin_panico(void)
{
    caja_estado(CAJA_PANICO);
    if (inb(0x64) == 0xFF) { kprint("Apaga y enciende el equipo.\n"); caja_estado(CAJA_PANICO); return; }
    kprint("Pulsa una tecla para reiniciar: el proximo arranque guardara este registro en INFORME.TXT del pendrive.\n");
    caja_estado(CAJA_PANICO);
    for (int i = 0; i < 64 && (inb(0x64) & 1); i++) (void)inb(0x60);
    for (;;) {
        uint8_t st = inb(0x64);
        if (st & 1) { uint8_t c = inb(0x60); if (!(st & 0x20) && c < 0x80 && c) { kprint("Tecla 0x"); kprint_hex32(c); kprint(": se reinicia.\n"); caja_reinicia(); } }      /* solo pulsaciones del teclado (no el raton) */
        __asm__ volatile ("pause");
    }
}
