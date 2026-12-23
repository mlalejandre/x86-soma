/* SOMA_252_VIDEO_NATIVO: la biblioteca de C minima que necesitan libavc, libxaac y el reproductor en ring 3.
 * Memoria: un monton con lista de libres sobre la region VP_HEAP_VA (el nucleo la da pagina a pagina, bajo demanda).
 * Sin E/S: el proceso solo puede dormir, mirar la hora y escribir audio (la entrada del proceso esta al final). */
#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#include "vp_abi.h"
#include "../ulib.h"

void *memcpy(void *d, const void *s, size_t n) { void *r = d; __asm__ volatile ("rep movsb" : "+D"(d), "+S"(s), "+c"(n) : : "memory"); return r; }
void *memset(void *d, int c, size_t n) { void *r = d; __asm__ volatile ("rep stosb" : "+D"(d), "+c"(n) : "a"(c) : "memory"); return r; }
void *memmove(void *d, const void *s, size_t n)
{
    uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s;
    if (a == b || !n) return d;
    if (a < b || a >= b + n) return memcpy(d, s, n);
    while (n--) a[n] = b[n];
    return d;
}
int memcmp(const void *x, const void *y, size_t n)
{
    const uint8_t *a = (const uint8_t *)x, *b = (const uint8_t *)y;
    for (size_t i = 0; i < n; ++i) if (a[i] != b[i]) return (int)a[i] - (int)b[i];
    return 0;
}
size_t strlen(const char *s) { size_t n = 0; while (s[n]) n++; return n; }
size_t strnlen(const char *s, size_t m) { size_t n = 0; while (n < m && s[n]) n++; return n; }
int strcmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (unsigned char)*a - (unsigned char)*b; }   /* SOMA_583 */
/* SOMA_866_VP9_SIMD: libvpx lee VPX_SIMD_CAPS(_MASK) al elegir sus rutinas (vpx_ports/x86.h); aqui solo existe la cota de vp_vp9.c */
const char *vp_vpx_mascara(void);
char *getenv(const char *n)
{
    return (n && !strcmp(n, "VPX_SIMD_CAPS_MASK")) ? (char *)vp_vpx_mascara() : 0;
}
unsigned long strtoul(const char *s, char **fin, int base)
{
    unsigned long v = 0;
    while (*s == ' ' || *s == '\t') s++;
    if ((base == 0 || base == 16) && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) { s += 2; base = 16; }
    else if (base == 0) base = (s[0] == '0') ? 8 : 10;
    for (;; s++) {
        int d = (*s >= '0' && *s <= '9') ? *s - '0' : (*s >= 'a' && *s <= 'z') ? *s - 'a' + 10 : (*s >= 'A' && *s <= 'Z') ? *s - 'A' + 10 : 99;
        if (d >= base) break;
        v = v * (unsigned long)base + (unsigned long)d;
    }
    if (fin) *fin = (char *)s;
    return v;
}
long strtol(const char *s, char **fin, int base)
{
    while (*s == ' ' || *s == '\t') s++;
    if (*s == '-') return -(long)strtoul(s + 1, fin, base);
    return (long)strtoul(*s == '+' ? s + 1 : s, fin, base);
}
/* gcc 15 compila en C23 y, con las cabeceras de glibc 2.38 o posterior, strtoul y strtol se llaman asi (como en voz_libc.c) */
unsigned long __isoc23_strtoul(const char *s, char **fin, int base);
long __isoc23_strtol(const char *s, char **fin, int base);
unsigned long __isoc23_strtoul(const char *s, char **fin, int base) { return strtoul(s, fin, base); }
long __isoc23_strtol(const char *s, char **fin, int base) { return strtol(s, fin, base); }
int strncmp(const char *a, const char *b, size_t n) { for (; n; n--, a++, b++) { if (*a != *b || !*a) return (unsigned char)*a - (unsigned char)*b; } return 0; }

/* ---- monton: bloques con cabecera de 16 bytes; lista de libres ordenada por direccion, primer ajuste, fusion al liberar */
struct blk { uint64_t size; struct blk *next; };
#define USED ((struct blk *)0x5553454455534544ULL)
static struct blk *free_list;
static uint64_t brk_ = VP_HEAP_VA;
/* SOMA_865_VP9_HILOS: con hilos de calculo (VP9), cada bloque se toca al darlo: los hilos no pueden provocar fallos de pagina.
 * Lo enciende v9_open antes de crear el decodificador (libvpx reserva con vpx_malloc, que acaba aqui). */
int vp_tocar_monton;
void vp_toca(void *p, size_t n);

static volatile int m_lock;                                   /* SOMA_865: el monton, con cerrojo de espera activa */
static void ml(void) { while (__atomic_exchange_n(&m_lock, 1, __ATOMIC_ACQUIRE)) __asm__ volatile ("pause"); }
static void mu(void) { __atomic_store_n(&m_lock, 0, __ATOMIC_RELEASE); }
static void *malloc_sin(size_t n);
static void free_sin(void *p);
void *malloc(size_t n) { ml(); void *p = malloc_sin(n); mu(); return p; }
void free(void *p) { if (!p) return; ml(); free_sin(p); mu(); }
static void *malloc_sin(size_t n)
{
    if (n == 0) n = 1;
    if (n > VP_HEAP_MAX) return 0;
    uint64_t need = ((uint64_t)n + 16u + 15u) & ~15ULL;
    struct blk **pp = &free_list;
    for (struct blk *b = free_list; b; pp = &b->next, b = b->next) {
        if (b->size < need) continue;
        if (b->size - need >= 64) { struct blk *r = (struct blk *)((uint8_t *)b + need); r->size = b->size - need; r->next = b->next; *pp = r; b->size = need; }
        else *pp = b->next;
        b->next = USED;
        if (vp_tocar_monton) vp_toca(b, (size_t)b->size);     /* SOMA_865 */
        return (uint8_t *)b + 16;
    }
    if (VP_HEAP_VA + VP_HEAP_MAX - brk_ < need) return 0;
    struct blk *b = (struct blk *)brk_; brk_ += need;
    b->size = need; b->next = USED;
    if (vp_tocar_monton) vp_toca(b, (size_t)need);           /* SOMA_865 */
    return (uint8_t *)b + 16;
}
static void free_sin(void *p)
{
    if (!p) return;
    struct blk *b = (struct blk *)((uint8_t *)p - 16);
    if (b->next != USED) return;                              /* doble liberacion o puntero ajeno: se ignora */
    struct blk *prev = 0, *cur = free_list;
    while (cur && cur < b) { prev = cur; cur = cur->next; }
    b->next = cur;
    if (prev) prev->next = b; else free_list = b;
    if (cur && (uint8_t *)b + b->size == (uint8_t *)cur) { b->size += cur->size; b->next = cur->next; }
    if (prev && (uint8_t *)prev + prev->size == (uint8_t *)b) { prev->size += b->size; prev->next = b->next; }
}
void *realloc(void *p, size_t n)                              /* SOMA_581_MEDIA_AUDIO: minimp3 y stb_vorbis la piden */
{
    if (!p) return malloc(n);
    if (!n) { free(p); return 0; }
    struct blk *b = (struct blk *)((uint8_t *)p - 16);
    if (b->next != USED) return 0;
    uint64_t have = b->size - 16u;
    if (have >= n) return p;
    void *q = malloc(n);
    if (!q) return 0;
    memcpy(q, p, (size_t)have); free(p);
    return q;
}
void *calloc(size_t a, size_t b) { if (b && a > (size_t)VP_HEAP_MAX / b) return 0; void *p = malloc(a * b); if (p) memset(p, 0, a * b); return p; }

/* ---- qsort: ordenacion por insercion con saltos (Shell); libavc solo ordena listas de unas decenas de elementos */
void qsort(void *base, size_t n, size_t sz, int (*cmp)(const void *, const void *))
{
    uint8_t *b = (uint8_t *)base; uint8_t tmp[256];
    if (sz == 0 || sz > sizeof tmp) return;
    for (size_t gap = n / 2; gap > 0; gap /= 2)
        for (size_t i = gap; i < n; ++i) {
            memcpy(tmp, b + i * sz, sz);
            size_t j = i;
            for (; j >= gap && cmp(b + (j - gap) * sz, tmp) > 0; j -= gap) memcpy(b + j * sz, b + (j - gap) * sz, sz);
            memcpy(b + j * sz, tmp, sz);
        }
}

/* ---- snprintf: %s %d %u %x %c %% (libavc solo lo usa para su cadena de version) */
int vsnprintf(char *o, size_t max, const char *f, va_list ap)
{
    size_t p = 0;
#define PUT(c) do { if (p + 1 < max) o[p] = (char)(c); p++; } while (0)
    for (; *f; ++f) {
        if (*f != '%') { PUT(*f); continue; }
        ++f;
        while (*f == '-' || *f == '0' || (*f >= '1' && *f <= '9') || *f == '.' || *f == 'l' || *f == 'z') ++f;
        if (*f == 's') { const char *s = va_arg(ap, const char *); if (!s) s = "(null)"; while (*s) PUT(*s++); }
        else if (*f == 'c') PUT(va_arg(ap, int));
        else if (*f == 'd' || *f == 'i' || *f == 'u' || *f == 'x' || *f == 'X') {
            char t[24]; int k = 0; unsigned long v; int neg = 0;
            if (*f == 'd' || *f == 'i') { int x = va_arg(ap, int); neg = x < 0; v = neg ? (unsigned long)(-(long)x) : (unsigned long)x; } else v = va_arg(ap, unsigned int);
            unsigned base = (*f == 'x' || *f == 'X') ? 16u : 10u;
            do { t[k++] = "0123456789abcdef"[v % base]; v /= base; } while (v);
            if (neg) PUT('-');
            while (k) PUT(t[--k]);
        } else if (*f == '%') PUT('%');
        else if (!*f) break;
    }
#undef PUT
    if (max) o[p < max ? p : max - 1] = 0;
    return (int)p;
}
int snprintf(char *o, size_t max, const char *f, ...) { va_list ap; va_start(ap, f); int r = vsnprintf(o, max, f, ap); va_end(ap); return r; }
int sprintf(char *o, const char *f, ...) { va_list ap; va_start(ap, f); int r = vsnprintf(o, 512, f, ap); va_end(ap); return r; }
int printf(const char *f, ...) { (void)f; return 0; }

void abort(void) { for (;;) __asm__ volatile ("xor %%edi, %%edi; dec %%rdi; xor %%eax, %%eax; syscall" ::: "rax", "rdi", "rcx", "r11", "memory"); }
void __assert_fail(const char *a, const char *b, unsigned c, const char *d) { (void)a; (void)b; (void)c; (void)d; abort(); }

/* ---- matematicas que no trae libm_dbl */
double pow(double, double);
double fabs(double x) { return __builtin_fabs(x); }
double cbrt(double x) { if (x == 0) return x; double r = pow(x < 0 ? -x : x, 1.0 / 3.0); return x < 0 ? -r : r; }
float fabsf(float x) { return __builtin_fabsf(x); }
int abs(int x) { return x < 0 ? -x : x; }                     /* SOMA_581: stb_vorbis */

/* ---- setjmp / longjmp (libxaac sale asi de un cuadro corrupto): rbx, rbp, r12-r15, rsp y la direccion de retorno */
__asm__(
    ".text\n.globl _setjmp\n.globl setjmp\n.type _setjmp,@function\n_setjmp:\nsetjmp:\n"
    "  mov %rbx, 0(%rdi)\n  mov %rbp, 8(%rdi)\n  mov %r12, 16(%rdi)\n  mov %r13, 24(%rdi)\n  mov %r14, 32(%rdi)\n  mov %r15, 40(%rdi)\n"
    "  lea 8(%rsp), %rdx\n  mov %rdx, 48(%rdi)\n  mov (%rsp), %rdx\n  mov %rdx, 56(%rdi)\n  xor %eax, %eax\n  ret\n"
    ".globl longjmp\n.type longjmp,@function\nlongjmp:\n"
    "  mov %esi, %eax\n  test %eax, %eax\n  jnz 1f\n  inc %eax\n1:\n"
    "  mov 0(%rdi), %rbx\n  mov 8(%rdi), %rbp\n  mov 16(%rdi), %r12\n  mov 24(%rdi), %r13\n  mov 32(%rdi), %r14\n  mov 40(%rdi), %r15\n"
    "  mov 48(%rdi), %rsp\n  jmp *56(%rdi)\n");

/* ---- SOMA_864_VIDEO_HILOS: hilos de libhevc en los nucleos secundarios (antes: ninguno, un solo nucleo de decodificacion).
 * Cada hilo es un hilo de calculo del sistema (llamada 32, SYS_SOMA_THR, como la voz y los emuladores): corre en ring 3 en otro
 * nucleo y NO puede hacer llamadas al sistema ni provocar fallos de pagina. Por eso:
 *  - las pilas salen de un bloque fijo tocado de antemano (vh_pilas) y la memoria del decodificador se toca al reservarla
 *    (vp_hdec.c, vp_toca);
 *  - los cerrojos son de espera activa y ceder es "pause" en un secundario; en el hilo principal (nucleo 0) es ceder al sistema;
 *  - libhevc se usa con u4_keep_threads_active = 0: los hilos se crean al empezar cada fotograma y se recogen al acabarlo (cada
 *    uno es un trabajo finito); si no hay nucleo libre, ithread_create falla y el hilo principal hace ese trabajo (libhevc lo
 *    admite: tambien saca trabajos de la cola al acabar de leer el fotograma);
 *  - si un hilo cae (excepcion de la CPU), el reproductor no se queda esperando a los demas: lo dice y termina (el sistema para
 *    sus hilos al acabar el proceso).
 * libavc (H.264) sigue con un solo hilo: sus hilos no aceleraban (docs/PARCHE_864_VIDEO_HILOS.md). */
#define SYS_SOMA_THR 32
#define VH_MAX  3u                                            /* hilos a la vez (el principal aparte) */
#define VH_PILA (256u * 1024u)
struct vh { void (*fn)(void *); void *arg; long core; volatile int libre, hecho; };   /* hecho: ya termino (el sistema libero su nucleo) */
static struct vh vh_t[VH_MAX];
static uint8_t *vh_pilas;
static volatile int vh_fallo;
void vh_cuerpo(struct vh *t);
void vh_cuerpo(struct vh *t) { t->fn(t->arg); }
__asm__(".text\n.global vh_entrada, vh_fin\n"
        "vh_entrada:\n"                                       /* rdi = struct vh *, rsp alineada a 16 */
        "    call vh_cuerpo\n"
        "vh_fin:\n"
        "    ud2\n");                                         /* el sistema lo reconoce como el final del hilo */
extern char vh_entrada[], vh_fin[];
void vp_toca(void *p, size_t n)                               /* una escritura por pagina: que el sistema la ponga ya */
{
    for (uintptr_t a = (uintptr_t)p & ~(uintptr_t)4095, e = (uintptr_t)p + n; a < e; a += 4096) { volatile uint8_t *q = (volatile uint8_t *)a; *q = *q; }
}
int vp_nucleos_libres(void)
{
    if (!vh_pilas) {
        vh_pilas = (uint8_t *)malloc((size_t)VH_MAX * VH_PILA + 64);
        if (!vh_pilas) return 0;
        vp_toca(vh_pilas, (size_t)VH_MAX * VH_PILA + 64);
        for (uint32_t i = 0; i < VH_MAX; ++i) vh_t[i].libre = 1;
    }
    i64 n = u_sys3(SYS_SOMA_THR, 0, 0, 0);
    return n > 0 ? (int)n : 0;
}
static int en_secundario(void)
{
    uintptr_t sp; __asm__ volatile ("mov %%rsp, %0" : "=r"(sp));
    return vh_pilas && sp >= (uintptr_t)vh_pilas && sp < (uintptr_t)vh_pilas + (size_t)VH_MAX * VH_PILA + 64;
}
static void vh_termina(const char *m)                         /* SOMA_865: decirlo y terminar (el sistema para los hilos al acabar) */
{
    struct vp_ctrl *c = (struct vp_ctrl *)VP_SH_VA;
    size_t k = 0;
    for (; m[k] && k + 1 < sizeof c->err; ++k) c->err[k] = m[k];
    c->err[k] = 0;
    c->state = VP_ST_ERROR;
    u_exit(7);
}
static void vh_cae(long st)                                   /* un hilo cayo: decirlo y terminar (no hay forma de recuperar el fotograma) */
{
    struct vp_ctrl *c = (struct vp_ctrl *)VP_SH_VA;
    static const char m[] = "Fallo al decodificar con varios nucleos (excepcion ";
    size_t k = 0;
    for (; m[k]; ++k) c->err[k] = m[k];
    long v = st <= -1000 && st > -1100 ? -1000 - st : st == -4000 ? 999 : 0;   /* el estado es -1000 - vector de la excepcion */
    if (v >= 100) c->err[k++] = (char)('0' + v / 100 % 10);
    if (v >= 10) c->err[k++] = (char)('0' + v / 10 % 10);
    c->err[k++] = (char)('0' + v % 10); c->err[k++] = ')'; c->err[k] = 0;
    c->state = VP_ST_ERROR;
    u_exit(7);
}
static void vh_mira(void)                                     /* desde el hilo principal: ha caido alguno de los que estan en marcha? */
{
    for (uint32_t i = 0; i < VH_MAX; ++i) {
        if (vh_t[i].libre || vh_t[i].hecho) continue;
        i64 r = u_sys3(SYS_SOMA_THR, 3, vh_t[i].core, 0);    /* 0 = termino bien: el sistema ya ha soltado el nucleo; no se pregunta mas */
        if (r == 0) vh_t[i].hecho = 1;
        else if (r < 0) { vh_fallo = 1; vh_cae((long)r); }
    }
}
int ithread_get_handle_size(void) { return 8; }
int ithread_get_mutex_lock_size(void) { return 8; }
int ithread_get_cond_struct_size(void) { return 8; }
int ithread_create(void *h, void *attr, void *fn, void *arg)
{
    (void)attr;
    *(long *)h = 0;
    if (!vh_pilas || en_secundario()) return -1;
    uint32_t i = 0; while (i < VH_MAX && !vh_t[i].libre) i++;
    if (i == VH_MAX) return -1;
    struct vh *t = &vh_t[i];
    t->fn = (void (*)(void *))fn; t->arg = arg;
    uint64_t req[4];
    req[0] = (uint64_t)(uintptr_t)vh_entrada;
    req[1] = ((uint64_t)(uintptr_t)vh_pilas + (uint64_t)(i + 1) * VH_PILA) & ~(uint64_t)15;
    req[2] = (uint64_t)(uintptr_t)t;
    req[3] = (uint64_t)(uintptr_t)vh_fin;
    i64 c = u_sys3(SYS_SOMA_THR, 1, (i64)(uintptr_t)req, 0);
    if (c <= 0) return -1;                                    /* sin nucleo libre: el principal hara ese trabajo */
    t->core = (long)c; t->hecho = 0; t->libre = 0;
    *(long *)h = (long)i + 1;
    return 0;
}
int ithread_join(void *h, void **v)
{
    if (v) *v = 0;
    long k = *(long *)h;
    if (k < 1 || k > (long)VH_MAX) return 0;                  /* no llego a arrancar */
    struct vh *t = &vh_t[k - 1];
    while (!t->hecho) {
        i64 r = u_sys3(SYS_SOMA_THR, 3, t->core, 0);          /* 1 = sigue, 0 = bien, <0 = cayo */
        if (r == 0) break;
        if (r < 0) { vh_fallo = 1; vh_cae((long)r); }
        vh_mira();
        u_yield();
    }
    t->libre = 1; *(long *)h = 0;
    return 0;
}
struct vh_mtx { volatile int l; };
int ithread_mutex_init(void *m) { ((struct vh_mtx *)m)->l = 0; return 0; }
int ithread_mutex_destroy(void *m) { (void)m; return 0; }
int ithread_mutex_lock(void *m)
{
    struct vh_mtx *x = (struct vh_mtx *)m;
    while (__atomic_exchange_n(&x->l, 1, __ATOMIC_ACQUIRE)) __asm__ volatile ("pause");
    return 0;
}
int ithread_mutex_unlock(void *m) { __atomic_store_n(&((struct vh_mtx *)m)->l, 0, __ATOMIC_RELEASE); return 0; }
int ithread_cond_init(void *a) { (void)a; return 0; }        /* con keep_threads_active = 0 no se esperan condiciones */
int ithread_cond_destroy(void *a) { (void)a; return 0; }
int ithread_cond_wait(void *a, void *b) { (void)a; ithread_mutex_unlock(b); ithread_mutex_lock(b); return 0; }
int ithread_cond_signal(void *a) { (void)a; return 0; }
void ithread_yield(void)
{
    if (en_secundario()) { for (int i = 0; i < 16; ++i) __asm__ volatile ("pause"); return; }
    static uint32_t n;
    if (vh_pilas && (++n & 255) == 0) vh_mira();              /* el principal espera a un hilo: que no sea a uno caido */
    u_yield();
}
void ithread_usleep(unsigned u) { (void)u; ithread_yield(); }
/* SOMA_865_VP9_HILOS: los trabajadores de VP9 se esperan entre si (el filtro por filas): un encargo no se puede hacer en el hilo
 * principal en su lugar, tiene que correr a la vez que los demas. vp_vp9.c solo usa hilos en un fotograma si el sistema dice que hay
 * nucleos para todos; si aun asi otro proceso se lleva uno en ese instante, se insiste 2 s y, si no, el reproductor lo dice y termina
 * (antes que quedarse colgado). */
int vp_hilo_crea(void *h, void *fn, void *arg)
{
    uint64_t t0 = u_uptime_ms();
    for (;;) {
        if (ithread_create(h, 0, fn, arg) == 0) return 0;
        if (u_uptime_ms() - t0 > 2000) break;
        u_yield();
    }
    vh_termina("No quedan nucleos libres para decodificar el video");
    return -1;
}
void ithread_set_name(char *n) { (void)n; }
int ithread_set_affinity(int c) { (void)c; return 0; }      /* SOMA_582: libhevc */

/* ================================================================== vplay.elf: la entrada del proceso
 * No abre archivos ni red: el MP4 le llega por la memoria que comparte con el nucleo (vp_abi.h) y por ahi devuelve los
 * fotogramas. Sus unicas llamadas al sistema son salir, dormir, la hora y el audio (el nucleo se lo limita con un filtro).
 * Un video corrupto o malicioso solo puede romper este proceso. La logica esta en vp_core.c. */

static uint64_t e_now(void) { return (uint64_t)u_uptime_ms(); }
static void e_sleep(uint32_t ms) { u_sleep(ms ? ms : 1); }
static int e_aopen(uint32_t rate) { return (int)u_audio_open(rate); }
static int64_t e_awrite(const void *p, uint32_t n)
{
    uint32_t v = ((struct vp_ctrl *)VP_SH_VA)->vol; if (v >= 100) return (int64_t)u_audio_write(p, n);      /* SOMA_1032_VIDEO: volumen */
    static int16_t t[2048]; if (n > sizeof t) n = sizeof t; const int16_t *s = (const int16_t *)p; for (uint32_t i = 0; i < n / 2; i++) t[i] = (int16_t)((int32_t)s[i] * (int32_t)v / 100);
    return (int64_t)u_audio_write(t, n);
}
static int e_astatus(uint64_t *fr, uint64_t *us) { u64 st[3]; i64 r = u_audio_status(st); if (r) return (int)r; *fr = st[0]; *us = st[1]; return 0; }
static void e_aclose(void) { (void)u_audio_close(0); }

/* La pila llega alineada a 16 SIN direccion de retorno: se alinea como espera el codigo SSE (movdqa sobre la pila) y se llama. */
long vp_main(void);
__asm__(".section .text._start,\"ax\"\n.global _start\n_start:\n  andq $-16, %rsp\n  call vp_main\n  movq %rax, %rdi\n  xorq %rax, %rax\n  syscall\n  jmp .\n.text\n");

long vp_main(void)
{
    static struct vp_env env = { e_now, e_sleep, e_aopen, e_awrite, e_astatus, e_aclose };
    return vp_run(&env, (void *)VP_SH_VA);
}
