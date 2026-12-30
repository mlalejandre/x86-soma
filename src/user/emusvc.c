/* SOMA_577_EMULADORES_FUERA: las consolas de ring 3. Un proceso por partida: carga la ROM que le pasa el nucleo, emula los cuadros
 * que le pide y le devuelve la imagen, el sonido, los estados guardados y la memoria del cartucho por la region compartida
 * (src/core/emu_abi.h). Los emuladores (src/apps/md_*.c, sms.c, nes.c, snes*.c...) son los mismos que antes iban en el nucleo.
 * Capacidades: dormir, esperar un aviso del nucleo y lanzar el cuadro en un nucleo secundario (solo registros enteros: el
 * programa se compila con -mgeneral-regs-only). Ni archivos, ni red, ni pantalla, ni sonido: eso lo hace el nucleo con lo que
 * devuelve este proceso, despues de comprobarlo. */
#include "sbxrt.h"
#include "../core/emu_abi.h"
#include "../apps/ng_depura.h"
#include "../apps/emu_sis.h"
#include "../apps/ng.h"   /* SOMA_1401_NEOGEO_INSPECTOR */
#include "../apps/emu_filtro.h"       /* SOMA_695_FILTROS */
#include "../apps/ng_zip.h"           /* SOMA_738_ZIP */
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

_Static_assert(SBX_HEAP_VA + SBX_HEAP_TOPE <= EMU_SH_VA, "el monton pisa la region compartida");   /* SOMA_1403_NEOGEO_MONTON */
static struct emu_ctl *const C = (struct emu_ctl *)(uintptr_t)EMU_SH_VA;
static uint8_t *const SH = (uint8_t *)(uintptr_t)EMU_SH_VA;
static const struct emu_sis *S;
static void *E;
static struct ef_estado *g_ef;             /* SOMA_695_FILTROS: sus tablas (en el monton: el hilo del nucleo secundario no puede pedir paginas) */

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

static inline uint64_t ciclos(void) { uint32_t lo, hi; __asm__ volatile ("rdtsc" : "=a"(lo), "=d"(hi)); return (uint64_t)hi << 32 | lo; }   /* SOMA_759_BANCO_SNES */

/* ---------------------------------------------------------------- SOMA_797_CRT: la mitad de abajo del modo de imagen, en otro nucleo
 * Con un modo que se reparte por filas (Nitida, Suave, Lineas, CRT), se lanza con el cuadro un segundo hilo que espera (con pause)
 * a que el primero haya emulado: entonces el primero hace la mitad de arriba y este la de abajo, a la vez. Si ese cuadro al final
 * no lleva modo de imagen, termina sin hacer nada. Sin un segundo nucleo libre (o si fallo), todo en uno, como antes. */
static uint8_t *g_pila2;
static int g_mitad_ok = 1; static volatile int g_mitad_lanzada;  /* lanzada: la mira el hilo del cuadro desde su nucleo */
static volatile uint32_t g_m_estado, g_m_fin;      /* estado: 0 esperando, 1 hay trabajo, 2 nada; fin: 1 la mitad de abajo esta */
static struct { const uint32_t *p; int w, h, st, modo, ow, oh, y0; } g_mt;
static struct emu_hilo g_h2;
void emu_mitad_cuerpo(struct emu_hilo *h);
void emu_mitad_cuerpo(struct emu_hilo *h)
{
    (void)h;
    uint64_t t0 = ciclos();
    uint32_t e;
    while ((e = __atomic_load_n(&g_m_estado, __ATOMIC_ACQUIRE)) == 0) {
        __asm__ volatile ("pause");
        if (ciclos() - t0 > (1ull << 31)) return;   /* ~1 s: el primero no llego (no deberia: el proceso pone 2) */
    }
    if (e == 1) ef_filas(g_ef, g_mt.modo, g_mt.p, g_mt.w, g_mt.h, g_mt.st, (uint32_t *)(void *)(SH + EMU_FIL_OFF), g_mt.ow, g_mt.oh, g_mt.y0, g_mt.oh, 1);
    __atomic_store_n(&g_m_fin, 1, __ATOMIC_RELEASE);
}
__asm__(".text\n.global emu_mitad_entra, emu_mitad_sale\n"
        "emu_mitad_entra:\n"
        "    call emu_mitad_cuerpo\n"
        "emu_mitad_sale:\n"
        "    ud2\n");
extern char emu_mitad_entra[], emu_mitad_sale[];
/* el modo de imagen de este cuadro: repartido con el segundo hilo si se puede */
static void filtra_cuadro(int modo, const uint32_t *p, int w, int h, int st, int ow, int oh)
{
    uint32_t *dst = (uint32_t *)(void *)(SH + EMU_FIL_OFF);
    int lanzada = __atomic_load_n(&g_mitad_lanzada, __ATOMIC_ACQUIRE);    /* (si aun no esta lanzada, todo aqui: recoge_mitad la para) */
    if (lanzada && ef_prepara(g_ef, modo, w, h, st, ow, oh)) {
        int y0 = oh / 2;
        g_mt.p = p; g_mt.w = w; g_mt.h = h; g_mt.st = st; g_mt.modo = modo; g_mt.ow = ow; g_mt.oh = oh; g_mt.y0 = y0;
        __atomic_store_n(&g_m_estado, 1, __ATOMIC_RELEASE);
        ef_filas(g_ef, modo, p, w, h, st, dst, ow, oh, 0, y0, 0);
        uint64_t t0 = ciclos();
        C->fil_partes = 2;
        while (!__atomic_load_n(&g_m_fin, __ATOMIC_ACQUIRE)) {
            __asm__ volatile ("pause");
            if (ciclos() - t0 > (1ull << 28)) { ef_filas(g_ef, modo, p, w, h, st, dst, ow, oh, y0, oh, 0); C->fil_partes = 1; break; }   /* ~0,1 s: lo hago yo */
        }
        return;
    }
    if (lanzada) __atomic_store_n(&g_m_estado, 2, __ATOMIC_RELEASE);
    ef_aplica(g_ef, modo, p, w, h, st, dst, ow, oh);
    C->fil_partes = 1;
}
/* mandos, el cuadro, la imagen y el sonido; lo ultimo, la respuesta (hecho = seq): con el hilo en un nucleo secundario, el nucleo 0
 * la ve en cuanto acaba, sin esperar a que este proceso se entere */
static void cuadro_entero(uint32_t seq, int nucleo)
{
    volatile int32_t *r = C->r;
    S->mandos(E, C->a[0], C->a[1], (int)C->a[2]);
    if (S->extra) S->extra(E, C->a[5]);                                      /* SOMA_691_ATARI_MANDOS */
    if (S->teclado) { uint8_t k[32]; for (int i = 0; i < 32; i++) k[i] = C->teclas[i]; S->teclado(E, k); }   /* SOMA_705_MSX */
    int dibuja = C->a[3] != 0;
    static int mide;                                                         /* SOMA_1401_NEOGEO_INSPECTOR */
    int quiere = S == &EMU_NG && (C->a[4] & EMU_F_MIDE);
    if (quiere != mide) { mide = quiere; ng_mide((struct ng *)E, mide); }
    uint64_t t0 = ciclos();                                                  /* SOMA_759_BANCO_SNES: lo que tarda cada parte */
    S->cuadro(E, dibuja);
    uint64_t t1 = ciclos();
    if (S == &EMU_NG && ((struct ng *)E)->deco_traza == ngd_traza) C->depura = (uint32_t)((struct ng_dep *)((struct ng *)E)->deco_ctx2)->hay;   /* SOMA_1419 */
    if (mide) memcpy(SH + EMU_MED_OFF, &((struct ng *)E)->med, sizeof(struct ng_medida));
    C->t_emu = t1 - t0 > 0xFFFFFFFFull ? 0xFFFFFFFFu : (uint32_t)(t1 - t0); C->t_fil = 0; C->fil_partes = 0;
    int w = 0, h = 0, st = 0;
    if (dibuja) {
        const uint32_t *p = S->imagen(E, &w, &h, &st);
        if (w > (int)EMU_IMG_W) w = (int)EMU_IMG_W;
        if (h > (int)EMU_IMG_H) h = (int)EMU_IMG_H;
        if (w < 0 || h < 0 || !p) w = h = 0;
        r[2] = S->ancho_tv(E, w);
        uint32_t fl = C->a[4], modo = EMU_F_MODO(fl), ow = EMU_F_ANCHO(fl), oh = EMU_F_ALTO(fl);   /* SOMA_695_FILTROS */
        int filtra = modo && g_ef && ow && oh && ow <= EMU_FIL_W && oh <= EMU_FIL_H && w > 0 && h > 0;
        if (!filtra) {                                                       /* SOMA_796_CAMINO: con modo de imagen, el nucleo solo lee la */
            uint32_t *o = (uint32_t *)(void *)(SH + EMU_IMG_OFF);           /* filtrada: la copia sin filtrar sobraba */
            for (int y = 0; y < h; y++) memcpy(o + (uint32_t)y * (uint32_t)w, p + (uint32_t)y * (uint32_t)st, (uint32_t)w * 4u);
        }
        if (filtra) {
            uint64_t f0 = ciclos();
            filtra_cuadro((int)modo, p, w, h, st, (int)ow, (int)oh);         /* SOMA_797_CRT: en dos nucleos si se puede */
            uint64_t f1 = ciclos();
            C->t_fil = f1 - f0 > 0xFFFFFFFFull ? 0xFFFFFFFFu : (uint32_t)(f1 - f0 ? f1 - f0 : 1);
            C->fil_w = (int32_t)ow; C->fil_h = (int32_t)oh;
        } else C->fil_w = C->fil_h = 0;
    }
    if (__atomic_load_n(&g_mitad_lanzada, __ATOMIC_ACQUIRE) && !__atomic_load_n(&g_m_estado, __ATOMIC_ACQUIRE)) __atomic_store_n(&g_m_estado, 2, __ATOMIC_RELEASE);   /* SOMA_797: no hubo */
    r[0] = w; r[1] = h;
    r[3] = S->saca(E, (int16_t *)(void *)(SH + EMU_AUD_OFF), (int)EMU_AUD_PARES);
    r[4] = S->pal(E);
    r[7] = S->interruptores ? (int32_t)S->interruptores(E) : 0;
    r[5] = nucleo;                                                           /* 1 = en un nucleo secundario (cual: r[6]) */
    __atomic_store_n(&C->hecho, seq, __ATOMIC_RELEASE);
}
/* SOMA_797_CRT: el segundo hilo, si el cuadro se dibuja con un modo que se reparte; -1 si no */
static long lanza_mitad(int sin_hilos)
{
    uint32_t modo = EMU_F_MODO(C->a[4]);
    if (sin_hilos || !g_mitad_ok || !g_pila2 || !g_ef || !C->a[3] || !modo || modo == EF_LCD || modo == EF_PIXEL) return -1;
    uint64_t q[4];
    q[0] = (uint64_t)(uintptr_t)emu_mitad_entra;
    q[1] = ((uint64_t)(uintptr_t)g_pila2 + PILA_HILO) & ~(uint64_t)15;
    q[2] = (uint64_t)(uintptr_t)&g_h2;
    q[3] = (uint64_t)(uintptr_t)emu_mitad_sale;
    BAR();
    long c = sc2(SYS_SOMA_THR, 1, (long)(uintptr_t)q);
    if (c > 0) { __atomic_store_n(&g_mitad_lanzada, 1, __ATOMIC_RELEASE); return c; }
    if (c == -38 || c == -22) g_mitad_ok = 0;
    return -1;
}
static void recoge_mitad(long c2)
{
    if (c2 <= 0) return;
    if (!__atomic_load_n(&g_m_estado, __ATOMIC_ACQUIRE)) __atomic_store_n(&g_m_estado, 2, __ATOMIC_RELEASE);   /* el primero fallo: que acabe */
    long r;
    while ((r = sc2(SYS_SOMA_THR, 3, c2)) == 1) duerme(1);
    if (r != 0) g_mitad_ok = 0;                                              /* fallo en el segundo nucleo: desde ahora, en uno */
    __atomic_store_n(&g_mitad_lanzada, 0, __ATOMIC_RELEASE);
}
static void cuadro_uno(uint32_t seq, int sin_hilos, long *c2);
/* SOMA_797_CRT: primero el hilo del cuadro (que no pierda su nucleo secundario) y despues, si queda otro nucleo, el de la mitad */
static void cuadro(uint32_t seq, int sin_hilos)
{
    long c2 = -1;
    g_m_estado = 0; g_m_fin = 0; __atomic_store_n(&g_mitad_lanzada, 0, __ATOMIC_RELEASE);
    cuadro_uno(seq, sin_hilos, &c2);
    recoge_mitad(c2);
}
static void cuadro_uno(uint32_t seq, int sin_hilos, long *c2)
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
            *c2 = lanza_mitad(sin_hilos);                                    /* SOMA_797_CRT: emulando ya; la mitad, si hay otro nucleo */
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
    *c2 = lanza_mitad(sin_hilos);                                            /* SOMA_797_CRT: el cuadro aqui; la mitad, en un nucleo secundario */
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

/* SOMA_692_NEOGEO: las piezas de la BIOS que llegaron (EMU_C_PIEZA) */
static uint8_t *g_pz[EMU_PIEZAS]; static uint32_t g_ptam[EMU_PIEZAS], g_precibido[EMU_PIEZAS];
static int prepara(const struct emu_req *q, uint32_t n)
{
    uint32_t ns = 0; while (EMU_SISTEMAS[ns]) ns++;
    if (q->sis >= ns) { copia_txt(C->err, sizeof C->err, "entrada mal formada"); return -1; }
    S = EMU_SISTEMAS[q->sis];
    if (n > S->rom_max || S->estado_tam() > EMU_EST_MAX) { copia_txt(C->err, sizeof C->err, "ROM demasiado grande"); return -1; }
    E = kmalloc(S->tam);
    g_pila = (uint8_t *)kmalloc(PILA_HILO);
    g_pila2 = (uint8_t *)kmalloc(PILA_HILO);                                /* SOMA_797_CRT: la del segundo hilo */
    if (g_pila2) memset(g_pila2, 0, PILA_HILO);
    g_ef = (struct ef_estado *)kmalloc(sizeof *g_ef);                       /* SOMA_695_FILTROS */
    if (g_ef) memset(g_ef, 0, sizeof *g_ef);
    if (!E) { copia_txt(C->err, sizeof C->err, "sin memoria"); return -1; }
    memset(E, 0, S->tam);
    if (g_pila) memset(g_pila, 0, PILA_HILO);
    return 0;
}
static int arranca(const struct emu_req *q, uint8_t *rom, uint32_t n, int region)
{
    char ruta[sizeof q->ruta]; copia_txt(ruta, sizeof ruta, q->ruta);
    if (S != &EMU_NG && ngz_es_zip(rom, n)) {                               /* SOMA_738_ZIP: la ROM, dentro de un .zip: aqui se saca */
        uint32_t t = 0; uint8_t *z = emu_zip_saca(rom, n, &t);
        if (!z) { copia_txt(C->err, sizeof C->err, "No se pudo descomprimir la ROM del .zip (o no tiene ninguna, o est\303\241 da\303\261ado)."); return 1; }
        rom = z; n = t;
    }
    int r = S->carga_piezas ? S->carga_piezas(E, rom, n, (const uint8_t *const *)(g_pz + 1), g_ptam + 1, region, ruta)   /* g_pz[0]: la ROM (no se usa) */
                            : S->carga(E, rom, n, S->region ? region : -1, ruta);
    if (r) {
        const char *pq = S->no_juega ? S->no_juega(rom, n) : 0;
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
static int carga(const struct emu_req *q, const uint8_t *rom_in, uint32_t len_in)
{
    if (len_in < sizeof *q || q->n > len_in - (uint32_t)sizeof *q) { copia_txt(C->err, sizeof C->err, "entrada mal formada"); return -1; }
    if (prepara(q, q->n)) return -1;
    uint8_t *rom = (uint8_t *)kmalloc(q->n ? q->n : 1);
    if (!rom) { copia_txt(C->err, sizeof C->err, "sin memoria"); return -1; }
    memcpy(rom, rom_in, q->n);
    return arranca(q, rom, q->n, q->region);
}
/* SOMA_692_NEOGEO: la ROM y las piezas llegan a trozos por la region compartida; con EMU_C_ARRANCA, a cargar */
static int carga_trozos(const struct emu_req *q)
{
    if (prepara(q, q->n)) return -1;
    uint8_t *rom = (uint8_t *)kmalloc(q->n ? q->n : 1);
    if (!rom) { copia_txt(C->err, sizeof C->err, "sin memoria para la ROM"); return -1; }
    uint32_t recibido = 0;
    BAR();
    C->estado = EMU_E_PIDE;
    for (;;) {
        BAR();
        uint32_t seq = C->seq;
        if (seq == C->hecho) { espera(10000); continue; }
        uint32_t cmd = C->cmd, id = C->a[0], off = C->a[1], k = C->a[2], tot = C->a[3];   /* cada valor, una sola vez */
        BAR();
        if (cmd == EMU_C_FIN) { C->hecho = seq; return -2; }
        if (cmd == EMU_C_ARRANCA) {
            for (uint32_t i = 1; i < EMU_PIEZAS; i++) if (g_pz[i] && g_precibido[i] != g_ptam[i]) { g_pz[i] = 0; g_ptam[i] = 0; }   /* a medias: como si no estuviera */
            emu_hora_s = (int64_t)((uint64_t)C->a[5] << 32 | C->a[4]);          /* SOMA_724_BARRAS_NEOGEO: la hora, para el reloj del MVS */
            int e = recibido == q->n ? arranca(q, rom, q->n, (int)id) : -1;
            if (recibido != q->n) copia_txt(C->err, sizeof C->err, "la ROM no ha llegado entera");
            C->hecho = seq;
            return e;
        }
        int32_t r = -1;
        if (cmd == EMU_C_PIEZA && k <= EMU_BUF_MAX && id < EMU_PIEZAS) {
            if (id == 0) {
                if (tot == q->n && off <= q->n && k <= q->n - off) { memcpy(rom + off, SH + EMU_BUF_OFF, k); recibido += k; r = 0; }
            } else if (tot && tot <= EMU_PIEZA_MAX && off <= tot && k <= tot - off) {
                if (!g_pz[id]) { g_pz[id] = (uint8_t *)kmalloc(tot); g_ptam[id] = tot; g_precibido[id] = 0; }
                if (g_pz[id] && g_ptam[id] == tot) { memcpy(g_pz[id] + off, SH + EMU_BUF_OFF, k); g_precibido[id] += k; r = 0; }
            }
        }
        C->r[0] = r;
        BAR();
        C->hecho = seq;
    }
}

/* SOMA_715_NEOGEO_CD: el estado entero, para pasarlo a trozos */
static uint8_t *g_est; static uint32_t g_est_n, g_est_cap;
static int est_buf(uint32_t t)
{
    if (g_est && g_est_cap >= t) return 0;
    if (g_est) kfree(g_est);
    g_est = (uint8_t *)kmalloc(t); g_est_cap = g_est ? t : 0;
    return g_est ? 0 : -1;
}
static void orden(uint32_t cmd)
{
    volatile int32_t *r = C->r;
    switch (cmd) {
    case EMU_C_REINICIA: S->reinicia(E); break;
    case EMU_C_SALIDA: S->salida(E, (int)C->a[0]); break;
    case EMU_C_GUARDA: {                                                     /* SOMA_715_NEOGEO_CD: a trozos si no cabe en BUF */
        uint32_t off = C->a[0];
        r[1] = 0;
        if (!off) {
            uint32_t t = S->estado_tam();
            g_est_n = 0;
            if (t <= EMU_BUF_MAX) { r[0] = r[1] = (int32_t)S->estado_guarda(E, SH + EMU_BUF_OFF, EMU_BUF_MAX); break; }
            if (t > EMU_EST_MAX || est_buf(t)) { r[0] = 0; break; }
            g_est_n = S->estado_guarda(E, g_est, t);
        }
        if (!g_est || off >= g_est_n) { r[0] = (int32_t)g_est_n; break; }
        uint32_t k = g_est_n - off > EMU_BUF_MAX ? EMU_BUF_MAX : g_est_n - off;
        memcpy(SH + EMU_BUF_OFF, g_est + off, k);
        r[0] = (int32_t)g_est_n; r[1] = (int32_t)k;
        break; }
    case EMU_C_CARGA_EST: {
        uint32_t n = C->a[0], off = C->a[1], tot = C->a[2] ? C->a[2] : C->a[0];   /* una sola lectura de cada uno */
        r[1] = 0;
        if (n > EMU_BUF_MAX || tot > EMU_EST_MAX || off > tot || n > tot - off) { r[0] = -1; break; }
        if (!off && n == tot) { r[0] = S->estado_carga(E, SH + EMU_BUF_OFF, n); break; }
        if (!off ? est_buf(tot) : (!g_est || g_est_cap < tot)) { r[0] = -1; break; }
        memcpy(g_est + off, SH + EMU_BUF_OFF, n);
        if (off + n == tot) r[0] = S->estado_carga(E, g_est, tot);
        else { r[0] = 0; r[1] = 1; }                                         /* faltan trozos */
        break; }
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
    case EMU_C_DEPURA: {                                                     /* SOMA_1419_NEOGEO_DEPURADOR */
        static struct ng_dep *dep; uint32_t op = C->a[0], nc = C->a[1], np = C->a[2]; r[0] = r[1] = 0; if (S != &EMU_NG) break;
        struct ng *n = (struct ng *)E; uint32_t *b = (uint32_t *)(void *)(SH + EMU_BUF_OFF); if (!dep) { if (!(dep = (struct ng_dep *)kmalloc(sizeof *dep))) break; memset(dep, 0, sizeof *dep); dep->est0_cap = ng_estado_tam(); dep->est0 = (uint8_t *)kmalloc(dep->est0_cap); }   /* SOMA_1426_NEOGEO_PASOS: est0, para repetir el cuadro */
        if (op == 1) { if (nc > NGD_MAX || np > NGD_PARA) break; ngd_pon(n, dep, b, nc, b + (nc ? nc + 1 : 0), np); C->depura = 0; r[0] = 1; }
        else if (op == 2 && n->deco_traza) { uint32_t k = dep->nc + 2; memcpy(b, dep->cic, k * 4u); memcpy(b + k, dep->vec, k * 4u); r[0] = (int32_t)dep->nc; r[1] = (int32_t)((uint32_t)n->cuadros - dep->cua0); ngd_cero(n, dep); }
        else if (op == 3 && n->deco_traza && dep->hay) { memcpy(b, &dep->f, sizeof dep->f); memcpy((uint8_t *)b + sizeof dep->f, dep->ram, sizeof dep->ram); dep->hay = 0; C->depura = 0; r[0] = 1; }
        else if (op == 4) { r[0] = ngd_repite(n, dep, nc); if (r[0] == 1) { memcpy(b, &dep->f, sizeof dep->f); memcpy((uint8_t *)b + sizeof dep->f, dep->ram, sizeof dep->ram); dep->hay = 0; } C->depura = 0; }   /* SOMA_1426_NEOGEO_PASOS: un paso; nc es el modo */
        else if (op == 5) { ngd_vigila(n, dep, nc, np); r[0] = 1; }
        else if (op == 6) { dep->modo = 0; ngd_engancha(n, dep); r[0] = 1; }
        break; }
    default: break;
    }
}

static void *reserva(uint32_t n) { return kmalloc(n); }               /* SOMA_694_NEOGEO_ZIP: para montar los .zip */
int sbx_main(const struct sbx_in *in, const uint8_t *data, struct sbx_out *out)
{
    (void)out;
    emu_reserva = reserva; emu_libera = kfree;
    C->version = EMU_VERSION; C->magic = EMU_MAGIC;
    const struct emu_req *q = (const struct emu_req *)(const void *)data;
    int e = in->len < sizeof *q ? -1 : (q->res & EMU_R_TROZOS) ? carga_trozos(q) : carga(q, data + sizeof *q, in->len);
    if (e == -2) return 0;                                                   /* el nucleo lo dejo antes de arrancar */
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
