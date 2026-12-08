/* SOMA_577_EMULADORES_FUERA: las consolas de ring 3. Un proceso por partida: carga la ROM que le pasa el nucleo, emula los cuadros
 * que le pide y le devuelve la imagen, el sonido, los estados guardados y la memoria del cartucho por la region compartida
 * (src/core/emu_abi.h). Los emuladores (src/apps/md_*.c, sms.c, nes.c, snes*.c...) son los mismos que antes iban en el nucleo.
 * Capacidades: dormir, esperar un aviso del nucleo y lanzar el cuadro en un nucleo secundario (solo registros enteros: el
 * programa se compila con -mgeneral-regs-only). Ni archivos, ni red, ni pantalla, ni sonido: eso lo hace el nucleo con lo que
 * devuelve este proceso, despues de comprobarlo. */
#include "sbxrt.h"
#include "../core/emu_abi.h"
#include "../apps/emu_sis.h"
#include "../arch/x86_64/usermode.h"

#define BAR() __asm__ volatile ("" ::: "memory")

/* emu_sis.c lo usa para reconocer las ROM de Mega Drive; aqui no se reconoce nada (la consola la elige el nucleo) */
int md_cabecera_ok(const uint8_t *cab, uint32_t n, uint32_t tam);
int md_cabecera_ok(const uint8_t *cab, uint32_t n, uint32_t tam) { (void)cab; (void)n; (void)tam; return 0; }

static inline long sc2(long nr, long a, long b)
{
    long r; register long rsi __asm__("rsi") = b;
    __asm__ volatile ("syscall" : "=a"(r), "+D"(a), "+r"(rsi) : "0"(nr) : "rcx", "r11", "rdx", "r8", "r9", "r10", "memory");
    return r;
}
static void duerme(long ms) { (void)sc2(SYS_SLEEP, ms, 0); }
static void espera(long ms) { (void)sc2(SYS_SOMA_ESPERA, ms, 0); }

static struct emu_ctl *const C = (struct emu_ctl *)(uintptr_t)EMU_SH_VA;
static uint8_t *const SH = (uint8_t *)(uintptr_t)EMU_SH_VA;
static const struct emu_sis *S;
static void *E;

/* ---------------------------------------------------------------- el cuadro en un nucleo secundario (como SOMA_449, ahora en ring 3) */
struct emu_hilo { uint32_t seq; int nucleo; };
static void cuadro_entero(uint32_t seq, int nucleo);
void emu_hilo_cuerpo(struct emu_hilo *h);
void emu_hilo_cuerpo(struct emu_hilo *h) { cuadro_entero(h->seq, h->nucleo); }
__asm__(".text\n.global emu_hilo_entra, emu_hilo_sale\n"
        "emu_hilo_entra:\n"                      /* rdi = struct emu_hilo *, rsp alineada a 16 */
        "    call emu_hilo_cuerpo\n"
        "emu_hilo_sale:\n"
        "    ud2\n");                            /* el nucleo lo reconoce como fin del hilo */
extern char emu_hilo_entra[], emu_hilo_sale[];
#define PILA_HILO (256u * 1024u)
static uint8_t *g_pila;
static int g_hilos = 1;                          /* 0: el nucleo no los da (sin nucleos secundarios) o uno fallo */
static struct emu_hilo g_h;

/* mandos, el cuadro, la imagen y el sonido; lo ultimo, la respuesta (hecho = seq): con el hilo en un nucleo secundario, el nucleo 0
 * la ve en cuanto acaba, sin esperar a que este proceso se entere */
static void cuadro_entero(uint32_t seq, int nucleo)
{
    volatile int32_t *r = C->r;
    S->mandos(E, C->a[0], C->a[1], (int)C->a[2]);
    int dibuja = C->a[3] != 0;
    S->cuadro(E, dibuja);
    int w = 0, h = 0, st = 0;
    if (dibuja) {
        const uint32_t *p = S->imagen(E, &w, &h, &st);
        if (w > (int)EMU_IMG_W) w = (int)EMU_IMG_W;
        if (h > (int)EMU_IMG_H) h = (int)EMU_IMG_H;
        if (w < 0 || h < 0 || !p) w = h = 0;
        uint32_t *o = (uint32_t *)(void *)(SH + EMU_IMG_OFF);
        for (int y = 0; y < h; y++) memcpy(o + (uint32_t)y * (uint32_t)w, p + (uint32_t)y * (uint32_t)st, (uint32_t)w * 4u);
        r[2] = S->ancho_tv(E, w);
    }
    r[0] = w; r[1] = h;
    r[3] = S->saca(E, (int16_t *)(void *)(SH + EMU_AUD_OFF), (int)EMU_AUD_PARES);
    r[4] = S->pal(E);
    r[5] = nucleo;                                                           /* 1 = en un nucleo secundario (cual: r[6]) */
    __atomic_store_n(&C->hecho, seq, __ATOMIC_RELEASE);
}
static void cuadro(uint32_t seq, int sin_hilos)
{
    if (!sin_hilos && g_hilos && g_pila) {
        g_h.seq = seq; g_h.nucleo = 0;
        uint64_t q[4];
        q[0] = (uint64_t)(uintptr_t)emu_hilo_entra;
        q[1] = ((uint64_t)(uintptr_t)g_pila + PILA_HILO) & ~(uint64_t)15;
        q[2] = (uint64_t)(uintptr_t)&g_h;
        q[3] = (uint64_t)(uintptr_t)emu_hilo_sale;
        BAR();
        g_h.nucleo = 1;
        long c = sc2(SYS_SOMA_THR, 1, (long)(uintptr_t)q);
        if (c > 0) {
            C->r[6] = (int32_t)c;                                            /* en cual (para el informe de la orden megadrive) */
            long r;
            while ((r = sc2(SYS_SOMA_THR, 3, c)) == 1) duerme(1);           /* mientras, el nucleo 0 hace lo demas */
            BAR();
            if (r == 0) return;
            g_hilos = 0;                                                     /* fallo en el nucleo secundario: desde ahora, en el 0 */
            if (C->hecho != seq) { C->r[0] = C->r[1] = C->r[3] = 0; __atomic_store_n(&C->hecho, seq, __ATOMIC_RELEASE); }
            return;
        }
        if (c == -38 || c == -22) g_hilos = 0;                               /* no hay hilos para este proceso */
    }
    cuadro_entero(seq, 0);
}

static void copia_txt(char *d, uint32_t cap, const char *s)
{
    uint32_t k = 0;
    for (; s && s[k] && k + 1 < cap; k++) d[k] = s[k];
    d[k] = 0;
}

/* toca todo el monton usado: el hilo de calculo no puede pedir paginas bajo demanda en un nucleo secundario */
static void toca_monton(void)
{
    for (uint64_t p = SBX_HEAP_VA; p < sbx_brk; p += 4096) { volatile uint8_t *b = (volatile uint8_t *)(uintptr_t)p; *b = *b; }
}

static int carga(const struct emu_req *q, const uint8_t *rom_in, uint32_t len_in)
{
    uint32_t ns = 0; while (EMU_SISTEMAS[ns]) ns++;
    if (q->sis >= ns || len_in < sizeof *q || q->n > len_in - (uint32_t)sizeof *q) { copia_txt(C->err, sizeof C->err, "entrada mal formada"); return -1; }
    S = EMU_SISTEMAS[q->sis];
    if (q->n > S->rom_max || S->estado_tam() > EMU_BUF_MAX) { copia_txt(C->err, sizeof C->err, "ROM demasiado grande"); return -1; }
    E = kmalloc(S->tam);
    uint8_t *rom = (uint8_t *)kmalloc(q->n ? q->n : 1);
    g_pila = (uint8_t *)kmalloc(PILA_HILO);
    if (!E || !rom) { copia_txt(C->err, sizeof C->err, "sin memoria"); return -1; }
    memset(E, 0, S->tam);
    memcpy(rom, rom_in, q->n);
    if (g_pila) memset(g_pila, 0, PILA_HILO);
    char ruta[sizeof q->ruta]; copia_txt(ruta, sizeof ruta, q->ruta);
    if (S->carga(E, rom, q->n, S->region ? q->region : -1, ruta)) {
        const char *pq = S->no_juega ? S->no_juega(rom, q->n) : 0;
        copia_txt(C->err, sizeof C->err, pq ? pq : "");
        return 1;
    }
    copia_txt(C->titulo, sizeof C->titulo, S->titulo(E));
    copia_txt(C->region, sizeof C->region, S->region_txt(E));
    C->estado_tam = S->estado_tam();
    S->salida(E, 0);
    C->r[4] = S->pal(E);
    toca_monton();
    return 0;
}

static void orden(uint32_t cmd)
{
    volatile int32_t *r = C->r;
    switch (cmd) {
    case EMU_C_REINICIA: S->reinicia(E); break;
    case EMU_C_SALIDA: S->salida(E, (int)C->a[0]); break;
    case EMU_C_GUARDA: r[0] = (int32_t)S->estado_guarda(E, SH + EMU_BUF_OFF, EMU_BUF_MAX); break;
    case EMU_C_CARGA_EST: { uint32_t n = C->a[0]; r[0] = n > EMU_BUF_MAX ? -1 : S->estado_carga(E, SH + EMU_BUF_OFF, n); break; }
    case EMU_C_SRAM_LEE: {
        uint32_t tam = 0; int sucia = 0; uint8_t *m = S->sram(E, &tam, &sucia);
        if (!m || tam > EMU_BUF_MAX) tam = 0;
        if (tam) memcpy(SH + EMU_BUF_OFF, m, tam);
        r[0] = (int32_t)tam; r[1] = sucia; break; }
    case EMU_C_SRAM_PON: {
        uint32_t tam = 0; int sucia = 0; uint8_t *m = S->sram(E, &tam, &sucia);
        if (m && tam) {
            uint32_t n = C->a[0] < tam ? C->a[0] : tam;
            if (n > EMU_BUF_MAX) n = EMU_BUF_MAX;
            if (C->a[1]) memset(m, 0xFF, tam);
            memcpy(m, SH + EMU_BUF_OFF, n);
        }
        S->sram_limpia(E); break; }
    case EMU_C_SRAM_LIMPIA: S->sram_limpia(E); break;
    default: break;
    }
}

int sbx_main(const struct sbx_in *in, const uint8_t *data, struct sbx_out *out)
{
    (void)out;
    C->version = EMU_VERSION; C->magic = EMU_MAGIC;
    const struct emu_req *q = (const struct emu_req *)(const void *)data;
    int e = in->len >= sizeof *q ? carga(q, data + sizeof *q, in->len) : -1;
    C->r[7] = e;                                                             /* -1 no se pudo preparar; 1 la consola no la acepta */
    BAR();
    C->estado = e == 0 ? EMU_E_LISTO : EMU_E_ERROR;
    if (e) return 0;
    for (;;) {
        BAR();
        uint32_t seq = C->seq;
        if (seq == C->hecho) { espera(10000); continue; }
        uint32_t cmd = C->cmd;
        BAR();
        if (cmd == EMU_C_FIN) { C->hecho = seq; return 0; }
        if (cmd == EMU_C_CUADRO) { cuadro(seq, (C->a[4] & EMU_F_SIN_HILOS) != 0); continue; }   /* responde el mismo */
        orden(cmd);
        BAR();
        C->hecho = seq;
    }
}
