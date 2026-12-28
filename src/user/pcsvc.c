/* SOMA_1203_PC_VENTANA: SOMA PC en ring 3: un proceso por maquina encendida (src/core/pc_abi.h). Capacidades: dormir y esperar un
 * aviso del nucleo. Ni archivos, ni red, ni pantalla, ni sonido. */
#include "sbxrt.h"
#include "../core/pc_abi.h"
#include "../apps/pc_motor.h"
#include "../arch/x86_64/usermode.h"

#define BAR() __asm__ volatile ("" ::: "memory")
static struct pc_ctl *const C = (struct pc_ctl *)(uintptr_t)PC_SH_VA;
static uint8_t *const SH = (uint8_t *)(uintptr_t)PC_SH_VA;

/* SOMA_1262_VELOCIDAD: cuanto trabaja de verdad, para el freno de la ventana. Lo que pasa esperando a que la ventana lea del pendrive no cuenta */
static inline uint64_t ciclos(void) { uint32_t a, d; __asm__ volatile ("rdtsc" : "=a"(a), "=d"(d)); return (uint64_t)d << 32 | a; }
static uint64_t g_esperado;
/* SOMA_1279_FRECUENCIA: a cuanto va este nucleo ahora: multiplicaciones que esperan cada una a la anterior (3 ciclos en todos los x86-64 de los ultimos quince anos), medidas con el
 * contador, que va siempre igual. La mejor de tres, por si una interrupcion cae en medio. Unos 10 us, una vez cada 64 ordenes */
static uint32_t pulso(void)
{
    uint64_t mejor = ~0ull, x = 3;
    for (int k = 0; k < 3; k++) {
        uint64_t t = ciclos(); for (int i = 0; i < 256; i++) __asm__ volatile ("imul %0, %0\n imul %0, %0\n imul %0, %0\n imul %0, %0\n imul %0, %0\n imul %0, %0\n imul %0, %0\n imul %0, %0" : "+r"(x) : : "cc");
        t = ciclos() - t; if (t < mejor) mejor = t;
    }
    return mejor ? (uint32_t)(256u * 8u * 3u * 1000ull / mejor) : 0;
}
static void espera(long ms)
{
    long r; register long rsi __asm__("rsi") = 0; long a = ms;
    __asm__ volatile ("syscall" : "=a"(r), "+D"(a), "+r"(rsi) : "0"((long)SYS_SOMA_ESPERA) : "rcx", "r11", "rdx", "r8", "r9", "r10", "memory");
    (void)r;
}
/* SOMA_1205_PC_COMPARTIDA: una peticion de la unidad S:; la ventana la atiende mientras espera a que acabe la orden */
static int archivo(void *x, struct pcr_op *o, uint8_t *d)
{
    (void)x;
    uint8_t *b = SH + PC_BUF_OFF;
    memcpy(b, o, sizeof *o);
    if (o->op == PCR_ESCRIBE && o->n <= PCR_MAX) memcpy(b + PCR_DATOS, d, o->n);
    BAR();
    uint32_t s = C->f_pide + 1; C->f_pide = s; uint64_t t0 = ciclos();
    while (C->f_hecho != s) { espera(5); BAR(); }
    g_esperado += ciclos() - t0;
    BAR();
    memcpy(o, b, sizeof *o);
    uint32_t n = o->res <= 0 ? 0 : o->op == PCR_LEE || o->op >= PCR_CD_TOC ? (uint32_t)o->res : o->op == PCR_LISTA ? (uint32_t)o->res * (uint32_t)sizeof(struct pcr_ent) : 0;
    if (n > PCR_MAX) return -1;
    memcpy(d, b + PCR_DATOS, n);
    return 0;
}
int sbx_main(const struct sbx_in *in, const uint8_t *data, struct sbx_out *out)
{
    (void)out;
    C->version = PC_VERSION; C->magic = PC_MAGIC;
    const struct pc_req *q = (const struct pc_req *)(const void *)data;
    uint32_t rn = in->len >= sizeof *q ? pcmo_ram(q->perfil) : 0;
    struct pc_motor *o = (struct pc_motor *)kmalloc(sizeof *o);
    uint8_t *ram = rn ? (uint8_t *)kmalloc(rn + 4096u) : 0;
    if (ram) ram = (uint8_t *)(((uintptr_t)ram + 4095u) & ~(uintptr_t)4095);
    int e = o && ram ? pcmo_enciende(o, C, SH + PC_IMG_OFF, SH + PC_BUF_OFF, SH + PC_SON_OFF, ram, rn, q, archivo) : -1;
    BAR();
    C->estado = e ? PC_E_ERROR : PC_E_LISTO;
    if (e) return 0;
    for (uint32_t vez = 0;;) {
        BAR();
        uint32_t seq = C->seq;
        if (seq == C->hecho) { espera(10000); continue; }
        uint32_t cmd = C->cmd;
        BAR();
        uint64_t t0 = ciclos(); g_esperado = 0; if (cmd != PC_C_FIN) pcmo_orden(o, cmd);
        if (cmd == PC_C_CORRE && !(vez++ & 63)) C->nucleo = pulso();
        t0 = ciclos() - t0 - g_esperado; C->trab[0] = (uint32_t)t0; C->trab[1] = (uint32_t)(t0 >> 32);
        BAR();
        C->hecho = seq;
        if (cmd == PC_C_FIN) return 0;
    }
}
