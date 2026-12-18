/* PARCHE 138: servicio HOSTIL, solo para las pruebas de sandbox.c (sbx_selftest). Cada operacion intenta romper una garantia
 * del aislamiento; la prueba comprueba que el kernel lo impide y sigue sano. Nunca se instala en /bin. */
#include "sbxrt.h"

static long raw_sys(long nr, long a, long b, long c)
{
    long r;
    __asm__ volatile ("syscall" : "=a"(r), "+D"(a), "+S"(b), "+d"(c) : "0"(nr) : "rcx", "r11", "r8", "r9", "r10", "memory");
    return r;
}

/* SOMA_867_HILOS_MEMORIA: hilos de calculo (llamada 32) que tocan memoria del monton que aun no tiene marco */
struct ev_hilo { uint64_t *p; uint64_t n, semilla; };
void ev_cuerpo(struct ev_hilo *h);
void ev_cuerpo(struct ev_hilo *h) { for (uint64_t i = 0; i < h->n; ++i) h->p[i] = h->semilla ^ (i * 0x9E3779B97F4A7C15ull); }
__asm__(".text\n.global ev_entrada, ev_fin\n"
        "ev_entrada:\n"                                       /* rdi = struct ev_hilo *, rsp alineada a 16 */
        "    call ev_cuerpo\n"
        "ev_fin:\n"
        "    ud2\n");                                         /* el sistema lo reconoce como el final del hilo */
extern char ev_entrada[], ev_fin[];
static long ev_lanza(struct ev_hilo *h, uint64_t pila_tope)
{
    uint64_t q[4] = { (uint64_t)(uintptr_t)ev_entrada, pila_tope & ~15ull, (uint64_t)(uintptr_t)h, (uint64_t)(uintptr_t)ev_fin };
    return raw_sys(32, 1, (long)(uintptr_t)q, 0);
}
static int ev_hilos_mem(const struct sbx_in *in, struct sbx_out *out, int fuera)
{
    static struct ev_hilo h[4];
    uint64_t base = SBX_HEAP_VA + (in->heap_bytes / 2);           /* la mitad alta del monton: kmalloc no ha llegado ahi */
    uint64_t pilas = SBX_HEAP_VA + in->heap_bytes - 4u * 65536u;  /* 4 pilas de 64 KiB, al final, tambien sin tocar */
    long libres = raw_sys(32, 0, 0, 0);
    int n = libres < 1 ? 0 : libres > 3 ? 3 : (int)libres;
    if (fuera) n = n ? 1 : 0;
    long nuc[4] = { 0 }; int lanzados = 0;
    for (int i = 1; i <= n; ++i) {
        h[i].p = (uint64_t *)(uintptr_t)(fuera ? SBX_HEAP_VA + in->heap_bytes : base + (uint64_t)(i - 1) * (4u << 20));
        h[i].n = fuera ? 1 : (4u << 20) / 8u; h[i].semilla = 0x1234567800000000ull + (uint64_t)i;
        nuc[i] = ev_lanza(&h[i], pilas + (uint64_t)i * 65536u);
        if (nuc[i] > 0) lanzados++;
    }
    long suma = 0, st0 = 0;
    for (int i = 1; i <= n; ++i) if (nuc[i] > 0) { long st = raw_sys(32, 2, nuc[i], 0); suma += st; if (i == 1) st0 = st; }
    if (fuera) { out->val[0] = (int32_t)st0; out->val[1] = lanzados; return 0; }
    int errores = 0;
    for (int i = 1; i <= n; ++i) {
        if (nuc[i] <= 0) continue;
        for (uint64_t k = 0; k < h[i].n; k += 509) if (h[i].p[k] != (h[i].semilla ^ (k * 0x9E3779B97F4A7C15ull))) errores++;
    }
    out->val[0] = lanzados; out->val[1] = errores; out->val[2] = (int32_t)suma;
    return 0;
}

/* SOMA_875_SIMD_LIMPIO: lo que un hilo de calculo deja en los registros SIMD no lo puede ver el siguiente hilo de ese nucleo
 * (que puede ser de otro proceso). ev_xmm_pon deja un patron en xmm0-15; ev_xmm_lee copia xmm0-15 a h->p. */
void ev_xmm_pon(struct ev_hilo *h);
void ev_xmm_pon(struct ev_hilo *h)
{
    (void)h;
    static const uint64_t pat[2] __attribute__((aligned(16))) = { 0x5A5A5A5A12345678ull, 0xA5A5A5A587654321ull };
    __asm__ volatile ("movdqa %0, %%xmm0\n movdqa %%xmm0, %%xmm1\n movdqa %%xmm0, %%xmm2\n movdqa %%xmm0, %%xmm3\n"
                      "movdqa %%xmm0, %%xmm4\n movdqa %%xmm0, %%xmm5\n movdqa %%xmm0, %%xmm6\n movdqa %%xmm0, %%xmm7\n"
                      "movdqa %%xmm0, %%xmm8\n movdqa %%xmm0, %%xmm9\n movdqa %%xmm0, %%xmm10\n movdqa %%xmm0, %%xmm11\n"
                      "movdqa %%xmm0, %%xmm12\n movdqa %%xmm0, %%xmm13\n movdqa %%xmm0, %%xmm14\n movdqa %%xmm0, %%xmm15\n"
                      : : "m"(pat) : "memory");
}
__asm__(".text\n.global ev_xmm_lee, ev_xmm_entrada_pon, ev_xmm_entrada_lee\n"
        "ev_xmm_lee:\n"                                        /* rdi = struct ev_hilo *: p en 0(rdi); 16 x 16 bytes, sin tocar xmm antes */
        "    movq 0(%rdi), %rax\n"
        "    movdqu %xmm0, 0(%rax)\n movdqu %xmm1, 16(%rax)\n movdqu %xmm2, 32(%rax)\n movdqu %xmm3, 48(%rax)\n"
        "    movdqu %xmm4, 64(%rax)\n movdqu %xmm5, 80(%rax)\n movdqu %xmm6, 96(%rax)\n movdqu %xmm7, 112(%rax)\n"
        "    movdqu %xmm8, 128(%rax)\n movdqu %xmm9, 144(%rax)\n movdqu %xmm10, 160(%rax)\n movdqu %xmm11, 176(%rax)\n"
        "    movdqu %xmm12, 192(%rax)\n movdqu %xmm13, 208(%rax)\n movdqu %xmm14, 224(%rax)\n movdqu %xmm15, 240(%rax)\n"
        "    ret\n"
        "ev_xmm_entrada_pon:\n    call ev_xmm_pon\n    jmp ev_fin\n"
        "ev_xmm_entrada_lee:\n    call ev_xmm_lee\n    jmp ev_fin\n");
extern char ev_xmm_entrada_pon[], ev_xmm_entrada_lee[];
static int ev_xmm_restos(struct sbx_out *out)
{
    static struct ev_hilo h; static uint64_t r[32] __attribute__((aligned(16)));
    static uint8_t pila[2][16384] __attribute__((aligned(16)));
    h.p = r; int hilos = 0, igual = 0;
    for (int k = 0; k < 2; k++) {
        uint64_t q[4] = { (uint64_t)(uintptr_t)(k ? ev_xmm_entrada_lee : ev_xmm_entrada_pon), ((uint64_t)(uintptr_t)pila[k] + 16384u) & ~15ull,
                          (uint64_t)(uintptr_t)&h, (uint64_t)(uintptr_t)ev_fin };
        long c = raw_sys(32, 1, (long)(uintptr_t)q, 0);
        if (c <= 0) break;
        hilos++;
        (void)raw_sys(32, 2, c, 0);
    }
    for (int i = 0; i < 16; i++) if (r[2 * i] == 0x5A5A5A5A12345678ull && r[2 * i + 1] == 0xA5A5A5A587654321ull) igual++;
    out->val[0] = igual; out->val[1] = hilos;
    return 0;
}

/* SOMA_878_TLB_PROCESO: un hilo de calculo lee sin parar la pagina P mientras la prueba (sandbox_test.c) se la quita al proceso y
 * escribe EV_TLB_MARCA en el marco viejo. Q (la pagina siguiente) lleva las senales: [0] el hilo ya lee, [1] la prueba ya la quito,
 * [2] parar, [3] lecturas de la marca, [4] lecturas de cero (la pagina nueva). Con la TLB vaciada, el hilo nunca ve la marca. */
#define EV_TLB_MARCA 0x4D4152434F564945ull
struct ev_tlb { volatile uint64_t *p, *q; };
void ev_tlb_cuerpo(struct ev_tlb *t);
void ev_tlb_cuerpo(struct ev_tlb *t)
{
    uint64_t marca = 0, ceros = 0;
    while (!t->q[2]) {
        uint64_t v = t->p[0];
        if (v == EV_TLB_MARCA) marca++; else if (v == 0) ceros++;
        t->q[0] = 1;
    }
    t->q[3] = marca; t->q[4] = ceros;
}
__asm__(".text\n.global ev_tlb_entrada\n"
        "ev_tlb_entrada:\n"
        "    call ev_tlb_cuerpo\n"
        "    jmp ev_fin\n");
extern char ev_tlb_entrada[];
static int ev_tlb_vieja(const struct sbx_in *in, struct sbx_out *out)
{
    static struct ev_tlb t; static uint8_t pila[16384] __attribute__((aligned(16)));
    uint64_t pv = SBX_HEAP_VA + (in->heap_bytes / 2);
    t.p = (volatile uint64_t *)(uintptr_t)pv; t.q = (volatile uint64_t *)(uintptr_t)(pv + 4096);
    t.p[0] = 1; t.q[1] = 0;                                     /* las dos paginas, con marco */
    uint64_t q[4] = { (uint64_t)(uintptr_t)ev_tlb_entrada, ((uint64_t)(uintptr_t)pila + sizeof pila) & ~15ull, (uint64_t)(uintptr_t)&t, (uint64_t)(uintptr_t)ev_fin };
    long c = raw_sys(32, 1, (long)(uintptr_t)q, 0);
    if (c <= 0) { out->val[2] = 0; return 0; }
    long t0 = raw_sys(19, 0, 0, 0);                              /* SYS_UPTIME_MS (19) */
    while (!t.q[1] && raw_sys(19, 0, 0, 0) - t0 < 4000) raw_sys(2, 0, 0, 0);   /* SYS_YIELD: la prueba corre en el nucleo 0 */
    long t1 = raw_sys(19, 0, 0, 0);
    while (raw_sys(19, 0, 0, 0) - t1 < 100) raw_sys(2, 0, 0, 0); /* el hilo sigue leyendo un rato */
    t.q[2] = 1;
    (void)raw_sys(32, 2, c, 0);
    out->val[0] = (int32_t)t.q[3]; out->val[1] = (int32_t)(t.q[4] > 0x7FFFFFFF ? 0x7FFFFFFF : t.q[4]); out->val[2] = 1; out->val[3] = (int32_t)t.q[1];
    return 0;
}

int sbx_main(const struct sbx_in *in, const uint8_t *data, struct sbx_out *out)
{
    volatile uint8_t *p;
    switch (in->op) {
    case SBX_EVIL_SYSCALL:
        raw_sys(1, (long)"hola", 4, 0);                    /* SYS_WRITE: debe matarlo aqui */
        raw_sys(5, (long)"/x", 2, 0);
        return 0;
    case SBX_EVIL_HILOS_MEM:  return ev_hilos_mem(in, out, 0);   /* SOMA_867_HILOS_MEMORIA */
    case SBX_EVIL_HILO_FUERA: return ev_hilos_mem(in, out, 1);
    case SBX_EVIL_XMM_RESTOS: return ev_xmm_restos(out);     /* SOMA_875_SIMD_LIMPIO */
    case SBX_EVIL_TLB_VIEJA:  return ev_tlb_vieja(in, out);  /* SOMA_878_TLB_PROCESO */
    case SBX_EVIL_DUERME: {                                  /* SOMA_883_NP_LOCAL */
        long t0 = raw_sys(19, 0, 0, 0);
        for (int i = 0; i < 50; i++) raw_sys(3, 2, 0, 0);    /* SYS_SLEEP */
        out->val[0] = (int32_t)(raw_sys(19, 0, 0, 0) - t0); out->val[1] = 50; return 0; }
    case SBX_EVIL_HORA:
        out->val[0] = (int32_t)raw_sys(19, 0, 0, 0); return 0;   /* SYS_UPTIME_MS */
    case SBX_EVIL_LOOP:
        for (;;) { __asm__ volatile ("" ::: "memory"); }
    case SBX_EVIL_KREAD:
        p = (volatile uint8_t *)0x100000; return *p;        /* memoria del kernel */
    case SBX_EVIL_WRITE_IN:
        p = (volatile uint8_t *)(uintptr_t)(SBX_IN_VA + 64); *p = 1; return 0;
    case SBX_EVIL_HEAP_PAST:
        p = (volatile uint8_t *)(uintptr_t)(SBX_HEAP_VA + in->heap_bytes); *p = 1; return 0;
    case SBX_EVIL_HEAP_ALL:
        for (uint64_t a = SBX_HEAP_VA; a < SBX_HEAP_VA + in->heap_bytes; a += 4096) *(volatile uint8_t *)(uintptr_t)a = 1;
        return 0;
    case SBX_EVIL_BAD_PTR:
        out->data_va = 0x100000; out->data_len = 64; return 0;
    case SBX_EVIL_BAD_LEN: {
        uint8_t *b = (uint8_t *)kmalloc(64); b[0] = 1;
        out->data_va = (uint64_t)(uintptr_t)b; out->data_len = 0xFFFFFFFFFFFF0000ULL; return 0; }
    case SBX_EVIL_UNTOUCHED: {
        uint8_t *b = (uint8_t *)kmalloc(64); b[0] = 1;   /* toca la primera pagina; anuncia 1 MiB a partir de ahi */
        out->data_va = (uint64_t)(uintptr_t)b; out->data_len = 1u << 20; return 0; }
    case SBX_EVIL_BAD_MAGIC:
        sbx_exit(0);                                         /* sale sin escribir out->magic */
    case SBX_EVIL_EXEC_HEAP: {
        uint8_t *b = (uint8_t *)kmalloc(16); b[0] = 0xC3;   /* ret */
        ((void (*)(void))(uintptr_t)b)(); return 0; }
    case SBX_EVIL_PLANT: {
        uint8_t *b = (uint8_t *)kmalloc(1u << 20); if (!b) return 0;
        for (uint32_t i = 0; i < (1u << 20); ++i) b[i] = 0xA5;
        kfree(b); return 0; }
    case SBX_EVIL_SNOOP: {
        volatile uint8_t *h = (volatile uint8_t *)(uintptr_t)SBX_HEAP_VA; uint32_t nz = 0;
        for (uint32_t i = 64; i < (1u << 20); ++i) if (h[i]) nz++;     /* (los primeros bytes son la cabecera del bloque recien pedido) */
        out->val[0] = (int32_t)nz; return 0; }
    case SBX_EVIL_STATIC: {
        static int served; out->val[0] = ++served; return 0; }
    case SBX_EVIL_NET_NOCAP:
        raw_sys(22, 0x0A000202, 80, 0); return 0;                       /* SYS_TCP_OPEN sin la capacidad */
    case SBX_EVIL_NET_STEAL: {
        int bad = 0; static char b[64];
        for (long h = 0; h < 12; ++h) {
            if (raw_sys(24, h, (long)b, 8) != -9) bad++;              /* send */
            if (raw_sys(25, h, (long)b, 8) != -9) bad++;              /* recv */
            if (raw_sys(23, h, 0, 0) != -9) bad++;                    /* poll */
        }
        if (raw_sys(26, in->arg[0], 0, 0) != -9) bad++;               /* close del ajeno */
        out->val[0] = bad; return 0; }
    case SBX_EVIL_NET_FLOOD: {
        int ok = 0; long fifth = 0;
        for (int i = 0; i < 6; ++i) { long r = raw_sys(22, in->arg[0], in->arg[1], 0); if (r >= 0) ok++; if (i == 4) fifth = r; }
        out->val[0] = ok; out->val[1] = (int32_t)fifth; return 0; }      /* sale sin cerrar: el kernel debe limpiarlos */
    case SBX_EVIL_NET_DNS: {
        static char n1[] = "evil/../etc", n2[] = "a b", n3[300];
        static uint8_t ip[4]; int notrej = 0;
        for (int i = 0; i < 299; ++i) n3[i] = 'a';
        if (raw_sys(21, (long)n1, sizeof n1 - 1, (long)ip) != -22) notrej++;
        if (raw_sys(21, (long)n2, 3, (long)ip) != -22) notrej++;
        if (raw_sys(21, (long)n3, 299, (long)ip) != -22) notrej++;
        if (raw_sys(21, (long)n1, 0, (long)ip) != -22) notrej++;
        out->val[0] = notrej; return 0; }
    case SBX_EVIL_ECHO: {
        uint8_t *b = (uint8_t *)kmalloc(in->len ? in->len : 1);
        if (!b) { out->status = -2; return 0; }
        for (uint32_t i = 0; i < in->len; ++i) b[i] = data[in->len - 1 - i];
        out->data_va = (uint64_t)(uintptr_t)b; out->data_len = in->len;
        out->val[0] = (int32_t)in->len; return 0; }
    }
    return 3;
}
