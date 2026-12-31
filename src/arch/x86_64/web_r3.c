/* SOMA_202: lado del NUCLEO del navegador aislado (ver src/core/web_r3_abi.h y src/user/websvc.c).
 *
 * Lanza el proceso del motor, le presta cuatro regiones de memoria, le pasa ordenes por una cola y recoge de vuelta el estado de
 * la pagina y los fotogramas ya pintados. Todo lo que viene del proceso se lee por los marcos fisicos de las regiones (nunca por
 * punteros suyos), con tamanos acotados y cadenas terminadas a la fuerza. Si el proceso muere, se nota y se vuelve a lanzar. */
#include <stdint.h>
#include <stddef.h>
#include "web_anillo.h"
#include "web_r3.h"
#include "usermode.h"
#include "sandbox.h"
#include "vmm.h"
#include "smp.h"
#include "pmm.h"
#include "mem.h"
#include "thread.h"
#include "acct.h"
#include "fs.h"
#include "fb.h"
#include "console.h"
#include "rng.h"
#include "net.h"
#include "tls13.h"
#include "tls_trust.h"
#include "hora.h"
#include "zona.h"

uint64_t timer_get_uptime_ms(void);
#include "progz.h"
#include "../../user/vplay/vp_abi.h"   /* SOMA_1032_VIDEO: struct vps_source */
PROGZ_DECL(websvc);                                         /* SOMA_314_PROGZ: websvc.elf va comprimido en la imagen */

#define Q_N 64
struct qcmd { uint32_t seq, op, len; int32_t a[8]; char *data; uint64_t t; };
static struct qcmd q[Q_N]; static volatile uint32_t q_h, q_t;
static uint32_t g_seq;
static struct uregion r_in, r_out, r_heap, r_surf;
static uint32_t g_heap_bytes;                       /* SOMA_341_NAVEGADOR_MEMORIA: monton concedido al proceso en este arranque */
static uint64_t pmm_libre_bytes(void) { size_t fr = 0, us = 0, tot = 0; pmm_get_stats(&fr, &us, &tot); return (uint64_t)fr * 4096u; }
static int g_idx = -1; static volatile int g_up;
static volatile int g_stop_req;
static struct w3_state *g_st;                       /* copia validada del estado (sin la zona de respuestas) */
static uint8_t *g_reply; static uint32_t g_reply_len; static int g_reply_status; static uint32_t g_reply_seq;
/* SOMA_1033_COMPOSITOR: lo pintado, en un anillo de filas (web_anillo.h). Hay dos: una tira nueva va al que se esta viendo, a filas que no se ven; si todo es nuevo
 * va al otro y se cambia de golpe. Antes se escribia encima del que la ventana estaba dibujando: medio fotograma de cada, y con el desplazamiento del otro */
struct lienzo { volatile uint32_t ver; uint32_t *px; uint32_t cap_px; int w, n, sx, lo, base, cap; uint32_t fl; int ovh, nfix; uint32_t alfa; int32_t fix[W3_NFIX][4]; int igual, f0, f1, fij; int pin; /* SOMA_1334_PINZA: la ampliacion con la que se pinto */ uint32_t anc; int ancx, ancy; /* SOMA_1337_ANCLA */ };
/* igual, f0, f1: SOMA_1113_TROZOS: del que no se ve: 1 = es como el que se ve salvo las filas [f0, f1) del documento, que cambiaron despues; 0 = no se sabe. fij: SOMA_1305: le falta ademas la capa de los fijos */
static struct lienzo g_L[2]; static volatile int g_act, g_lee = -1; static volatile uint32_t g_fseq;
/* lo que hay, en una copia que no cambia mientras se dibuja (ver: impar mientras se escribe la cabecera) */
static const struct lienzo *lienzo_lee(void)
{
    static struct lienzo c; int a; uint32_t v;
    do { do { a = g_act; g_lee = a; __sync_synchronize(); } while (a != g_act); v = g_L[a].ver; __sync_synchronize(); memcpy(&c, &g_L[a], sizeof c); __sync_synchronize(); } while ((v & 1) || g_L[a].ver != v);
    return c.px && c.w && c.n ? &c : 0;
}
static void lienzo_deja(void) { __sync_synchronize(); g_lee = -1; }
static void lienzos_fuera(void) { for (int i = 0; i < 2; i++) { if (g_L[i].px) kfree(g_L[i].px); memset(&g_L[i], 0, sizeof g_L[i]); } }
/* SOMA_525_CAPAS: la capa de los fijos (ovh filas, detras del anillo) y sus rectangulos; alfa: los que se mezclan (SOMA_1305) */
static int espera_que(uint32_t *ms); static uint32_t g_echados;
static uint32_t g_starts, g_deaths; static int64_t g_last_exit;
static void (*g_log_cb)(int level, const char *msg);
static volatile uint64_t g_last_sys; static volatile int g_in_wait;   /* perro guardian: el proceso sano llama al nucleo varias veces por segundo */
#define W3_HANG_MS 20000
/* SOMA_203 */
static uint32_t g_paint_ms, g_paint_sum, g_paint_n;
static int32_t g_acc_seen, g_scroll_pend;           /* desplazamientos pedidos por el motor: suma vista y parte aun sin recoger */
static uint8_t *g_save; static uint32_t g_save_len, g_save_cap, g_saves; static uint64_t g_save_ms;   /* cookies + almacenamiento del ultimo proceso */
static uint32_t g_blob_seq; static uint8_t *g_blob; static uint32_t g_blob_len;                        /* pixeles pedidos con W3C_GET_IMG */
static int g_vw_ok[2], g_vh_ok[2];                  /* tamanos de vista pedidos por el nucleo (el actual y el anterior): un fotograma no puede ser mayor */
static char g_elegidas[16][256]; static int g_nelegidas;       /* SOMA_823_SUBIR: ver web_r3_permite */
static volatile int g_local_ok;                     /* la pagina pedida por el USUARIO es local: solo entonces el proceso puede pedir archivos */
static int url_is_local(const char *u) { return u && ((u[0] == 'f' && u[1] == 'i' && u[2] == 'l' && u[3] == 'e' && u[4] == ':') || (u[0] == 'a' && u[1] == 'b' && u[2] == 'o' && u[3] == 'u' && u[4] == 't' && u[5] == ':') || u[0] == '/'); }
#define ST_HDR ((uint32_t)offsetof(struct w3_state, reply))

/* ---------------------------------------------------------------- regiones (los marcos estan mapeados 1:1 en el nucleo) */
static void reg_free(struct uregion *r)
{
    if (r->frames) { for (uint32_t k = 0; k < r->npages; ++k) if (r->frames[k]) pmm_free_frame((uintptr_t)r->frames[k]); kfree(r->frames); }
    r->frames = 0; r->npages = 0; r->used = 0;
}
/* SOMA_851_MEMORIA_GRANDE: demand 2 = el monton del navegador con marcos de la reserva alta (antes salian de los 512 MiB bajos, que
 * comparte todo el nucleo: con 16 GiB el navegador moria con -7000 sin haber llegado a su tope) */
static int reg_init(struct uregion *r, uint64_t va, uint32_t npages, uint64_t flags, int demand)
{
    r->va = va; r->npages = npages; r->used = 0; r->flags = flags; r->demand = demand;
    r->frames = (uint64_t *)kmalloc((size_t)npages * sizeof(uint64_t));
    if (!r->frames) { r->npages = 0; return -1; }
    memset(r->frames, 0, (size_t)npages * sizeof(uint64_t));
    if (demand) return 0;
    for (uint32_t k = 0; k < npages; ++k) { uintptr_t f = pmm_alloc_frame(); if (!f) return -1; memset((void *)f, 0, 4096); r->frames[k] = f; r->used++; }
    return 0;
}
/* lee de una region; las paginas que el proceso nunca toco valen cero */
static void reg_read(const struct uregion *r, uint64_t off, void *dst, uint64_t n)
{
    uint8_t *d = (uint8_t *)dst;
    while (n) {
        uint64_t k = off >> 12, o = off & 0xFFF, c = 4096 - o; if (c > n) c = n;
        if (k < r->npages && r->frames[k]) {
            if (r->demand == 2 && r->frames[k] + 4096u > (512ULL << 20)) { if (usermode_lee_proc(g_idx, r->va + k * 4096u + o, d, (uint32_t)c) != 0) memset(d, 0, c); }   /* SOMA_851: reserva alta */
            else memcpy(d, (const uint8_t *)(uintptr_t)r->frames[k] + o, c);
        } else memset(d, 0, c);
        d += c; off += c; n -= c;
    }
}
/* escribe en la region de entrada reservando y mapeando (solo lectura para el proceso) las paginas que falten */
static int in_write(uint64_t off, const void *src, uint64_t n)
{
    uint64_t as = usermode_proc_as(g_idx);
    if (!as || off + n > (uint64_t)r_in.npages * 4096u) return -1;
    const uint8_t *s = (const uint8_t *)src;
    while (n) {
        uint64_t k = off >> 12, o = off & 0xFFF, c = 4096 - o; if (c > n) c = n;
        if (!r_in.frames[k]) {
            uintptr_t f = pmm_alloc_frame(); if (!f) return -1;
            memset((void *)f, 0, 4096);
            if (vmm_as_map(as, r_in.va + k * 4096, f, r_in.flags) != 0) { pmm_free_frame(f); return -1; }
            r_in.frames[k] = f; r_in.used++;
        }
        memcpy((uint8_t *)(uintptr_t)r_in.frames[k] + o, s, c);
        s += c; off += c; n -= c;
    }
    return 0;
}

/* ---------------------------------------------------------------- vida del proceso */
/* SOMA_1333_DESGASTE: recoger al proceso muerto, pararlo y lanzar otro lo hacen varios hilos (el que lleva las pestanas, el que dibuja la ventana, la consola). Sin turno, dos
 * lo recogian a la vez: uno se lo llevaba y el otro se quedaba esperando para siempre a un proceso que ya no estaba. Si ese era el hilo de las pestanas, el navegador no
 * volvia a contestar, se cerrase o se abriese la ventana las veces que fuera. Ahora, de uno en uno (el mismo hilo puede volver a entrar). */
static volatile int g_turno; static struct tcb *volatile g_turno_de; static int g_turno_n;
static int turno(int espera)
{
    struct tcb *yo = thread_current(); if (yo && g_turno_de == yo) { g_turno_n++; return 1; }
    while (__sync_lock_test_and_set(&g_turno, 1)) { if (!espera) return 0; thread_sleep(1); }
    g_turno_de = yo; g_turno_n = 1; return 1;
}
static void turno_fuera(void) { if (--g_turno_n > 0) return; g_turno_de = 0; __sync_lock_release(&g_turno); }
static void q_clear(void) { while (q_h != q_t) { struct qcmd *c = &q[q_h % Q_N]; if (c->data) kfree(c->data); c->data = 0; q_h++; } }
static void teardown(void)
{
    reg_free(&r_in); reg_free(&r_out); reg_free(&r_heap); reg_free(&r_surf);
    g_idx = -1; g_up = 0; q_clear();
}
int web_r3_alive(void)
{
    if (!g_up) return 0;
    if (usermode_proc_alive(g_idx) && !g_in_wait && g_last_sys && timer_get_uptime_ms() - g_last_sys > W3_HANG_MS) {
        kprint("[WEB-R3] el proceso del navegador no responde (bucle sin fin?): se termina\n");
        uint32_t tid = usermode_proc_tid(g_idx); if (tid) thread_kill(tid);
    }
    /* SOMA_1327_ATASCOS: la persona se ha ido y el motor, avisado, sigue sin soltar lo que hace (no es un script: colocar, un dibujo, la red): otro proceso. Las demas pestanas se cargan otra vez al verlas */
    { uint32_t m = 0; int k = usermode_proc_alive(g_idx) && !g_in_wait ? espera_que(&m) : 0; if ((k == 3 && m > 4000) || (k == 4 && m > 7000)) {
        kprint("[WEB-R3] la pagina no suelta el navegador: se termina su proceso y se sigue con otro\n"); uint32_t tid = usermode_proc_tid(g_idx); if (tid) thread_kill(tid); g_echados++; } }
    if (usermode_proc_alive(g_idx)) return 1;
    if (!turno(0)) return 0;                        /* SOMA_1333: otro hilo lo esta recogiendo, parando o lanzando */
    if (g_up && !usermode_proc_alive(g_idx)) {
        g_last_exit = usermode_wait(g_idx);         /* murio: fallo, memoria agotada o llamada no permitida */
        g_deaths++;
        kprint("[WEB-R3] el proceso del navegador ha terminado (codigo "); if (g_last_exit < 0) { kprint("-"); kprint_dec((uint32_t)(-g_last_exit)); } else kprint_dec((uint32_t)g_last_exit); kprint(")\n");
        teardown();
    }
    const int r = g_up && usermode_proc_alive(g_idx);
    turno_fuera(); return r;
}
void web_r3_stop(void)
{
    if (!g_up) return;
    (void)turno(1);
    if (g_up) {
        if (usermode_proc_alive(g_idx)) { uint32_t tid = usermode_proc_tid(g_idx); if (tid) thread_kill(tid); }
        g_last_exit = usermode_wait(g_idx);
        teardown();
    }
    turno_fuera();
}
/* SOMA_527_MEMORIA: cerrar la ventana del navegador paraba solo la pagina: el proceso del motor (su monton y su superficie, decenas
 * de MiB) y la copia del fotograma en el nucleo se quedaban hasta apagar. Ahora se sueltan; al volver a abrirlo se lanza otro. */
void web_r3_liberar(void)
{
    web_r3_stop();
    lienzos_fuera(); g_fseq++;
    web_r3_image_free();
    if (g_st) memset(g_st, 0, ST_HDR);              /* sin magic: el navegador no lo toma por una caida y no relanza el proceso */
}
static int r3_start(int vw, int vh)
{
    if (web_r3_alive()) return 0;
    const uint64_t NXR = VMM_FLAG_PRESENT | VMM_FLAG_USER | VMM_FLAG_NX, NXW = NXR | VMM_FLAG_WRITABLE;
    if (!g_st) g_st = (struct w3_state *)kmalloc(ST_HDR);
    if (!g_reply) g_reply = (uint8_t *)kmalloc(W3_REPLY_MAX + 1);
    if (!g_st || !g_reply) return -1;
    memset(g_st, 0, ST_HDR); g_reply_len = 0; g_fseq = 0; g_L[0].n = g_L[1].n = 0; g_L[0].ver = g_L[1].ver = 0; g_stop_req = 0; g_acc_seen = 0; g_scroll_pend = 0; g_blob_seq = 0;
    if (reg_init(&r_in, W3_IN_VA, W3_IN_MAX / 4096u, NXR, 1) || reg_init(&r_out, W3_OUT_VA, W3_OUT_PAGES, NXW, 0) ||
        reg_init(&r_heap, W3_HEAP_VA, (g_heap_bytes = w3_heap_bytes(pmm_libre_bytes())) / 4096u, NXW, 2) || reg_init(&r_surf, W3_SURF_VA, (uint32_t)(W3_SURF_MAX / 4096u), NXW, 1)) { teardown(); return -1; }
    r_in.demand = 0;                                /* la entrada solo crece cuando el NUCLEO escribe en ella */
    { uintptr_t f = pmm_alloc_frame(); if (!f) { teardown(); return -1; } memset((void *)f, 0, 4096); r_in.frames[0] = f; r_in.used = 1; }
    struct uexec_spec sp; memset(&sp, 0, sizeof sp);
    sp.sysmask = (1u << SYS_EXIT) | (1u << SYS_YIELD) | (1u << SYS_SLEEP) | (1u << SYS_UPTIME_MS) | USER_SYS_NET_MASK | USER_SYS_WEB_MASK;
    sp.regions[0] = &r_in; sp.regions[1] = &r_out; sp.regions[2] = &r_heap; sp.regions[3] = &r_surf; sp.nregions = 4;
    sp.reserve_frames = SBX_RESERVE_FRAMES;
    sp.max_sockets = USER_MAX_SOCKETS_WEB;          /* SOMA_1101: 32 */ /* SOMA_345_NAVEGADOR_REAL: con 4, en las webs que sirven desde varios servidores las imagenes fallaban con "no se pudo conectar" */
    sp.may_thr = 2;                                 /* SOMA_1031_NUCLEOS: y ayudantes en otros nucleos (fotos, recogida de memoria): web_hilos.h */
    sp.nucleo_propio = 1;                           /* SOMA_871_NUCLEO_PROPIO: el motor web en su propio nucleo, si hay de sobra */
    int idx = -2, err = 0;
    struct progz pz;                                         /* SOMA_314_PROGZ: se descomprime, se lanza y se libera */
    if (progz_abre(PROGZ(websvc), "navegador", &pz) != 0) idx = -1;
    else {
        for (int tries = 0; tries < 200 && idx == -2; ++tries) { idx = usermode_exec_ex("navegador", pz.elf, pz.len, 0x7FFFFF00u, &sp, &err); if (idx == -2) thread_sleep(5); }
        progz_cierra(&pz);
    }
    if (idx < 0) { kprint("[WEB-R3] no se pudo lanzar el proceso del navegador (error "); kprint_dec((uint32_t)(-err)); kprint(")\n"); teardown(); return -1; }
    g_idx = idx; g_up = 1; g_starts++; g_last_sys = timer_get_uptime_ms(); g_in_wait = 0;
    int32_t a[7] = { vw, vh, tls13_verify, (int32_t)(((uint32_t)net_ip[0] << 24) | ((uint32_t)net_ip[1] << 16) | ((uint32_t)net_ip[2] << 8) | net_ip[3]),
                     (int32_t)(g_heap_bytes >> 20), hora_zona() + 10, hora_manual() };   /* SOMA_961: la zona horaria, para Date */
    tls_trust_setup();
    uint32_t s = web_r3_send(W3C_INIT, a, 7, 0, 0);
    if (!s || web_r3_wait(s, 5000) != 1) { kprint("[WEB-R3] el proceso del navegador no arranca\n"); web_r3_stop(); return -1; }
    return 0;
}
int web_r3_start(int vw, int vh) { (void)turno(1); const int r = r3_start(vw, vh); turno_fuera(); return r; }      /* SOMA_1333 */
/* SOMA_1333: autoprueba ('navegador turnos', con el navegador cerrado): lanzar y parar el proceso doce veces mientras otro hilo pregunta sin descanso si sigue vivo, que es lo que
 * hace la ventana al dibujarse. Sin el turno, a la primera o a la segunda el que paraba se quedaba esperando para siempre. Devuelve las veces que ha ido bien (12) o un numero negativo */
static volatile int pt_va;
static void pt_hilo(void *a) { (void)a; while (pt_va == 1) { (void)web_r3_alive(); thread_yield(); } pt_va = 2; }
int web_r3_prueba_turnos(void)
{
    if (g_up) return -1;
    int bien = 0; pt_va = 1; if (!thread_create("r3-turnos", pt_hilo, 0)) { pt_va = 0; return -2; }
    for (int i = 0; i < 12; i++) { if (web_r3_start(800, 600) != 0) break; thread_sleep(2u + (uint32_t)(i % 3) * 7u); web_r3_stop(); bien++; }
    pt_va = 0; for (int i = 0; i < 2000 && pt_va != 2; i++) thread_sleep(1);
    web_r3_liberar(); return bien;
}

/* ---------------------------------------------------------------- ordenes */
uint32_t web_r3_send(int op, const int32_t *a, int na, const void *data, uint32_t len)
{
    if (!g_up || len > W3_CMD_DATA_MAX) return 0;
    if ((op == W3C_INIT || op == W3C_VIEWPORT) && na >= 2) { g_vw_ok[1] = g_vw_ok[0]; g_vh_ok[1] = g_vh_ok[0]; g_vw_ok[0] = a[0]; g_vh_ok[0] = a[1]; }
    if (op == W3C_NAVIGATE) g_nelegidas = 0;                                /* SOMA_823_SUBIR: otra pagina, otros permisos */
    if (op == W3C_NAVIGATE) { char u[8]; uint32_t i = 0; for (; i < 7 && i < len; i++) u[i] = ((const char *)data)[i]; u[i] = 0; g_local_ok = url_is_local(u); }
    if (op == W3C_HISTORY) g_local_ok = (na >= 2 && a[1] == 1);          /* a[1] = 1: la interfaz sabe que esa entrada del historial es local */
    struct qcmd *c;
    /* SOMA_1304_RUEDA: la rueda viene repartida en cuadros: lo que aun no ha recogido el motor se suma (menos si un script la escucha: cada muesca es un aviso) */
    if (op == W3C_INNER_SCROLL && na >= 5 && q_h != q_t && !(g_st && (g_st->inner_scroll & 2))) {
        c = &q[(q_t - 1) % Q_N]; if (c->op == W3C_INNER_SCROLL && c->a[0] == a[0] && c->a[1] == a[1] && c->a[4] == a[4]) { int64_t y = (int64_t)c->a[2] + a[2], x = (int64_t)c->a[3] + a[3]; c->a[2] = (int32_t)(y > 100000 ? 100000 : y < -100000 ? -100000 : y); c->a[3] = (int32_t)(x > 100000 ? 100000 : x < -100000 ? -100000 : x); return c->seq; }
    }
    if (q_h != q_t && (op == W3C_MOVE || op == W3C_SCROLL || op == W3C_VIEWPORT || (op == W3C_ZOOM && na >= 5 && ((a[4] == 1 && q[(q_t - 1) % Q_N].a[4] == 1) || (a[4] == 4 && na >= 6 && q[(q_t - 1) % Q_N].a[4] == 4 && q[(q_t - 1) % Q_N].a[5] == a[5])))) && q[(q_t - 1) % Q_N].op == (uint32_t)op) c = &q[(q_t - 1) % Q_N];   /* solo cuenta la ultima (SOMA_1334: tambien de la pinza, que dice a donde va) */
    else {
        if (q_t - q_h >= Q_N) return 0;
        c = &q[q_t % Q_N]; c->data = 0; c->len = 0; c->t = timer_get_uptime_ms(); c->seq = ++g_seq; if (!c->seq) c->seq = ++g_seq;
        c->op = (uint32_t)op;
        if (len) { c->data = (char *)kmalloc(len); if (!c->data) return 0; memcpy(c->data, data, len); c->len = len; }
        memset(c->a, 0, sizeof c->a);
        for (int i = 0; i < na && i < 8; i++) c->a[i] = a[i];
        if (op == W3C_NAVIGATE || op == W3C_HISTORY) {   /* SOMA_849_RED_ACTUAL: la direccion de red de ahora (W3_NET_MARCA en a[7]) */
            c->a[6] = (int32_t)(((uint32_t)net_ip[0] << 24) | ((uint32_t)net_ip[1] << 16) | ((uint32_t)net_ip[2] << 8) | net_ip[3]); c->a[7] = W3_NET_MARCA; c->a[4] = hora_zona() + 10; c->a[5] = hora_manual();   /* SOMA_961 */
        }
        q_t++;
        uint32_t tid = usermode_proc_tid(g_idx); if (tid) thread_wake(tid);
        return c->seq;
    }
    for (int i = 0; i < na && i < 8; i++) c->a[i] = a[i];
    return c->seq;
}
int web_r3_wait(uint32_t seq, uint32_t timeout_ms)
{
    uint64_t t0 = timer_get_uptime_ms();
    for (;;) {
        if (g_st && (int32_t)(g_st->seq_done - seq) >= 0) return 1;
        if (!web_r3_alive()) return -1;
        if (timer_get_uptime_ms() - t0 >= timeout_ms) return 0;
        thread_sleep(2);
    }
}
/* SOMA_1327: lo que ha contestado a la orden s (ya terminada); -1 = nada */
int web_r3_respuesta(uint32_t s, void *out, uint32_t max)
{
    if (!s || g_reply_seq != s) return -1;
    uint32_t n = g_reply_len < max ? g_reply_len : max;
    if (out && n) memcpy(out, g_reply, n);
    return g_reply_status ? (int)n : -1;
}
int web_r3_call(int op, const int32_t *a, int na, const void *data, uint32_t len, void *out, uint32_t max, uint32_t timeout_ms)
{
    uint32_t s = web_r3_send(op, a, na, data, len);
    if (!s || web_r3_wait(s, timeout_ms) != 1 || g_reply_seq != s) return -1;
    uint32_t n = g_reply_len < max ? g_reply_len : max;
    if (out && n) memcpy(out, g_reply, n);
    return g_reply_status ? (int)n : -1;
}
void web_r3_request_stop(void) { g_stop_req = 1; uint32_t tid = g_up ? usermode_proc_tid(g_idx) : 0; if (tid) thread_wake(tid); }
int  web_r3_pending(void) { return q_h != q_t; }
const struct w3_state *web_r3_state(void) { return g_st; }
void web_r3_set_log(void (*cb)(int, const char *)) { g_log_cb = cb; }
void web_r3_stats(uint32_t *starts, uint32_t *deaths, int64_t *last_exit, uint32_t *heap_pages, uint32_t *surf_pages)
{
    if (starts) *starts = g_starts;
    if (deaths) *deaths = g_deaths;
    if (last_exit) *last_exit = g_last_exit;
    if (heap_pages) *heap_pages = r_heap.used;
    if (surf_pages) *surf_pages = r_surf.used;
}

/* SOMA_203: pixeles de una imagen de la pagina (Guardar imagen / Copiar imagen). want_px = 0: solo comprobar que esta y su
 * direccion completa. Los pixeles quedan en un buffer del nucleo hasta la siguiente orden con respuesta o web_r3_image_free(). */
void web_r3_image_free(void) { if (g_blob) { kfree(g_blob); g_blob = 0; g_blob_len = 0; } }
int web_r3_get_image(const char *src, int want_px, const uint32_t **px, int *w, int *h, char *abs, uint32_t absmax)
{
    static struct w3_img_reply ir; int32_t a[1] = { want_px ? 1 : 0 };
    uint32_t n = 0; while (src && src[n]) n++;
    if (!n || n >= 2048 || !web_r3_alive()) return 0;
    uint32_t s = web_r3_send(W3C_GET_IMG, a, 1, src, n);
    if (!s) return 0;
    if (want_px) { web_r3_image_free(); g_blob_seq = s; }
    if (web_r3_wait(s, 2500) != 1 || g_reply_seq != s || g_reply_len != sizeof ir) { if (g_blob_seq == s) g_blob_seq = 0; return 0; }
    memcpy(&ir, g_reply, sizeof ir); ir.abs[sizeof ir.abs - 1] = 0;
    if (abs && absmax) { uint32_t i = 0; for (; ir.abs[i] && i + 1 < absmax; i++) abs[i] = ir.abs[i]; abs[i] = 0; }
    if (!ir.ok || ir.w <= 0 || ir.h <= 0 || (uint64_t)ir.w * (uint64_t)ir.h * 4u > W3_BLOB_MAX) return 0;
    if (want_px && (!g_blob || g_blob_len != (uint32_t)ir.w * (uint32_t)ir.h * 4u)) return 0;      /* las medidas tienen que cuadrar con lo copiado */
    if (px) *px = (const uint32_t *)(const void *)g_blob;
    if (w) *w = ir.w;
    if (h) *h = ir.h;
    return 1;
}
/* SOMA_1012: lo que la pagina quiere guardar. *d queda en el buffer del nucleo (web_r3_image_free) */
uint32_t web_r3_baja(const uint8_t **d)
{
    uint32_t n = 0, s = web_r3_alive() ? web_r3_send(W3C_BAJA, 0, 0, 0, 0) : 0; if (!s) return 0;
    web_r3_image_free(); g_blob_seq = s;
    if (web_r3_wait(s, 8000) != 1 || g_reply_seq != s || g_reply_len != sizeof n) { if (g_blob_seq == s) g_blob_seq = 0; return 0; }
    memcpy(&n, g_reply, sizeof n); if (!n || !g_blob || g_blob_len != n) return 0;
    *d = g_blob; return n;
}
/* SOMA_826_PDF: el trozo i de la pagina al ancho del papel. *px queda en el buffer de imagen del nucleo (web_r3_image_free) */
int web_r3_imprime(int ancho, int alto, int i, const uint32_t **px)
{
    int32_t a[3] = { ancho, alto, i }, r[3];
    if (!web_r3_alive()) return -1;
    uint32_t s = web_r3_send(W3C_IMPRIME, a, 3, 0, 0);
    if (!s) return -1;
    if (i >= 0) { web_r3_image_free(); g_blob_seq = s; }
    if (web_r3_wait(s, 8000) != 1 || g_reply_seq != s || g_reply_len != sizeof r) { if (g_blob_seq == s) g_blob_seq = 0; return -1; }
    memcpy(r, g_reply, sizeof r);
    if (i < 0) return 0;
    if (r[0] < 0 || r[1] != ancho || r[2] != alto || !g_blob || g_blob_len != (uint32_t)ancho * (uint32_t)alto * 4u) return -1;
    if (px) *px = (const uint32_t *)(const void *)g_blob;
    return r[0];
}
void web_r3_stats2(uint32_t *frames, uint32_t *paint_last, uint32_t *paint_avg, uint32_t *frame_h, uint32_t *saves, uint32_t *save_len)
{
    if (frames) *frames = g_paint_n;
    if (paint_last) *paint_last = g_paint_ms;
    if (paint_avg) *paint_avg = g_paint_n ? g_paint_sum / g_paint_n : 0;
    if (frame_h) *frame_h = (uint32_t)g_L[g_act].n;
    if (saves) *saves = g_saves;
    if (save_len) *save_len = g_save_len;
}

/* ---------------------------------------------------------------- fotogramas */
uint32_t web_r3_frame_seq(void) { return g_fseq; }
/* Dibuja el ultimo fotograma en (x, y), recortado a w x h. Si la pagina se ha desplazado desde que se pinto, se dibuja corrido
 * (lo que falta se ve en blanco hasta que llega el siguiente). */
/* SOMA_523_NAVEGADOR: cuanto tiempo se ve la pagina sin pintar (blanco o fotograma viejo) despues de desplazarla: desde el primer
 * dibujo en que la vista pedida no esta en el fotograma hasta el primero en que si. 'navegador medidas' lo ensena. */
static uint64_t g_esp_desde; static uint32_t g_esp_max, g_esp_n, g_esp_lentas; static uint64_t g_esp_total;
/* SOMA_1297_RITMO: 'navegador fluidez': cuanto tarda el motor en quedarse libre tras cada movimiento, clic o tecla (lo hace todo y lo pinta antes de volver a esperar), y
 * cuantos fotogramas ha dado. Se cuenta aqui, con lo que ya pasa por el nucleo: el motor no sabe que se le mide */
static struct w3_fluidez g_flu; static uint64_t g_flu_orden; static uint32_t g_flu_op;
void web_r3_fluidez(struct w3_fluidez *o, int reset)
{
    uint64_t now = timer_get_uptime_ms(); if (o) { *o = g_flu; o->ms = g_flu.t0 ? (uint32_t)(now - g_flu.t0) : 0; }
    if (reset) { memset(&g_flu, 0, sizeof g_flu); g_flu.t0 = now ? now : 1; }
}
static void flu_entrega(uint32_t op) { g_flu_op = op; g_flu_orden = g_flu.t0 && (op == W3C_MOVE || op == W3C_CLICK || op == W3C_KEY) ? timer_get_uptime_ms() : 0; }
static void flu_libre(void)
{
    if (!g_flu_orden) return;
    uint32_t d = (uint32_t)(timer_get_uptime_ms() - g_flu_orden), k = g_flu_op == W3C_MOVE ? 0 : 1; g_flu_orden = 0;
    g_flu.n[k]++; g_flu.suma[k] += d; if (d > g_flu.peor[k]) g_flu.peor[k] = d; if (d > 16) g_flu.mas16[k]++; if (d > 50) g_flu.mas50[k]++;
}
void web_r3_rueda_stats(uint32_t *max, uint32_t *n, uint32_t *lentas, uint32_t *media, int reset)
{
    if (max) *max = g_esp_max;
    if (n) *n = g_esp_n;
    if (lentas) *lentas = g_esp_lentas;
    if (media) *media = g_esp_n ? (uint32_t)(g_esp_total / g_esp_n) : 0;
    if (reset) { g_esp_max = g_esp_n = g_esp_lentas = 0; g_esp_total = 0; }
}
/* que se ve: 0 lo pintado, corrido hasta donde va la pagina; 1 la vista exacta, sin correr (SOMA_203: hay fijos y no van en capas). SOMA_1305_SCROLL: donde las capas dejan de
 * valer (un pegajoso que se pega o se suelta) la pagina sigue corriendo y el pegajoso llega un cuadro despues; antes se quedaba quieta la pagina entera */
static int modo_de(const struct lienzo *L) { return !(L->fl & W3F_FIXED) || (L->fl & W3F_CAPAS) ? 0 : 1; }
/* la fila r de la vista (0 = no esta pintada) y cuantas seguidas hay desde ella */
static const uint32_t *fila_de(const struct lienzo *L, int modo, int sy, int r, int *seguidas)
{
    int y = (modo == 1 ? L->lo : sy) + r; if (y < L->lo || y >= L->lo + L->n) return 0;
    *seguidas = an_tramo(L->base, L->cap, y, L->lo + L->n); return L->px + (size_t)an_fila(L->base, L->cap, y) * (size_t)L->w;
}
static void rueda_mide(const struct lienzo *L, int sx, int sy, int h)
{
    int cubre = L && sx == L->sx && (modo_de(L) == 1 ? sy == L->lo : sy >= L->lo && sy + h <= L->lo + L->n);
    uint64_t now = timer_get_uptime_ms();
    if (!cubre) { if (!g_esp_desde) g_esp_desde = now ? now : 1; return; }
    if (g_esp_desde) {
        uint32_t d = (uint32_t)(now - g_esp_desde); g_esp_desde = 0;
        g_esp_n++; g_esp_total += d; if (d > g_esp_max) g_esp_max = d; if (d >= 250) g_esp_lentas++;
    }
}
/* SOMA_525_CAPAS: los fijos, en su sitio de la vista (que empieza en x, y), sin correr; solo lo que cae en [x0, x1) x [y0, y1). SOMA_1305_SCROLL: los que no tapan del todo, mezclados */
static void pinta_fijos(const struct lienzo *L, int x, int y, int x0, int y0, int x1, int y1)
{
    if (!(L->fl & W3F_CAPAS) || L->ovh <= 0) return;
    const uint32_t *ov = L->px + (size_t)L->w * (size_t)L->cap;
    for (int i = 0; i < L->nfix; i++) {
        int rx = L->fix[i][0], ry = L->fix[i][1], rw = L->fix[i][2], rh = L->fix[i][3];
        if (rx < 0) { rw += rx; rx = 0; }
        if (ry < 0) { rh += ry; ry = 0; }
        if (rx + rw > L->w) rw = L->w - rx;
        if (ry + rh > L->ovh) rh = L->ovh - ry;
        if (rw <= 0 || rh <= 0) continue;
        const int k0 = x + rx > x0 ? x + rx : x0, k1 = y + ry > y0 ? y + ry : y0, k2 = x + rx + rw < x1 ? x + rx + rw : x1, k3 = y + ry + rh < y1 ? y + ry + rh : y1;
        if (k2 <= k0 || k3 <= k1) continue;
        fb_set_clip(k0, k1, k2 - k0, k3 - k1);
        if (!(L->alfa >> i & 1)) { fb_blit(x, y, ov, L->w, L->ovh, L->w); continue; }
        for (int f = k1; f < k3; f++) fb_mezcla_pre(k0, f, ov + (size_t)(f - y) * (size_t)L->w + (k0 - x), k2 - k0, 255);
    }
}
static void blit_de(const struct lienzo *L, int x, int y, int w, int h, int sx, int sy)
{
    rueda_mide(L, sx, sy, h);
    if (!L) { fb_fill_rect((uint32_t)x, (uint32_t)y, (uint32_t)w, (uint32_t)h, 0x00FFFFFF); return; }
    int32_t c0, c1, c2, c3; fb_get_clip(&c0, &c1, &c2, &c3);
    int nx0 = x > c0 ? x : c0, ny0 = y > c1 ? y : c1, nx1 = x + w < c2 ? x + w : c2, ny1 = y + h < c3 ? y + h : c3;
    if (nx1 <= nx0 || ny1 <= ny0) return;
    int modo = modo_de(L), dx = modo ? 0 : L->sx - sx;
    fb_set_clip(nx0, ny0, nx1 - nx0, ny1 - ny0);
    if (dx > 0) fb_fill_rect((uint32_t)x, (uint32_t)y, (uint32_t)(dx < w ? dx : w), (uint32_t)h, 0x00FFFFFF);      /* solo se borra lo que no va a taparse: menos trabajo y ni un parpadeo */
    if (dx + L->w < w) { int a = dx + L->w > 0 ? dx + L->w : 0; fb_fill_rect((uint32_t)(x + a), (uint32_t)y, (uint32_t)(w - a), (uint32_t)h, 0x00FFFFFF); }
    for (int r = 0; r < h;) {
        int n = 0; const uint32_t *f = fila_de(L, modo, sy, r, &n);
        if (!f) { n = 1; if (modo == 0 && sy + r < L->lo) n = L->lo - sy - r; else n = h - r; if (n > h - r) n = h - r; fb_fill_rect((uint32_t)x, (uint32_t)(y + r), (uint32_t)w, (uint32_t)n, 0x00FFFFFF); r += n; continue; }
        if (n > h - r) n = h - r;
        fb_blit(x + dx, y + r, f, L->w, n, L->w); r += n;
    }
    if (modo == 0) pinta_fijos(L, x, y, nx0, ny0, nx1, ny1);
    fb_set_clip(c0, c1, c2 - c0, c3 - c1);
}
void web_r3_blit(int x, int y, int w, int h, int sx, int sy) { const struct lienzo *L = lienzo_lee(); blit_de(L, x, y, w, h, sx, sy); lienzo_deja(); }

/* SOMA_1334_PINZA: lo mismo, con la pagina ampliada a t16 (65536 = 100 %; sx, sy: el desplazamiento a esa escala). Mientras el motor
 * no entrega el fotograma a esa ampliacion, se estira el que hay: los dedos mandan en cada cuadro y la pagina nitida llega cuando
 * llega. Lo que el fotograma no tiene se ve en blanco hasta entonces */
int web_r3_frame_pinza(void) { const struct lienzo *L = lienzo_lee(); int p = L && L->pin ? L->pin : 100; lienzo_deja(); return p; }
static void blit_pinza_de(const struct lienzo *L, int x, int y, int w, int h, int sx, int sy, uint32_t t16)
{
    const uint32_t p16 = L ? (uint32_t)(L->pin ? L->pin : 100) * 65536u / 100u : 0;
    if (!L || t16 < 65536u / 8 || p16 == t16) { blit_de(L, x, y, w, h, sx, sy); return; }
    static uint32_t fila[W3_MAX_W];
    int32_t c0, c1, c2, c3; fb_get_clip(&c0, &c1, &c2, &c3);
    if (w > W3_MAX_W) w = W3_MAX_W;
    const int ny0 = y > c1 ? y : c1, ny1 = y + h < c3 ? y + h : c3, capas = modo_de(L) == 0 && (L->fl & W3F_CAPAS) && L->ovh > 0;
    const int64_t q = (int64_t)(((uint64_t)p16 << 16) / t16);            /* puntos del fotograma por punto de pantalla, en 1/65536 */
    const uint32_t *ov = L->px + (size_t)L->w * (size_t)L->cap;
    for (int j = ny0 - y; j < ny1 - y; j++) {
        const int64_t ys = ((int64_t)(sy + j) * q) >> 16, vy = ((int64_t)j * q) >> 16;
        const uint32_t *f = ys >= L->lo && ys < (int64_t)L->lo + L->n ? L->px + (size_t)an_fila(L->base, L->cap, (int)ys) * (size_t)L->w : 0;
        int64_t xf = (int64_t)sx * q - ((int64_t)L->sx << 16);
        if (!f) for (int i = 0; i < w; i++) fila[i] = 0x00FFFFFF;
        else for (int i = 0; i < w; i++, xf += q) { const int64_t c = xf >> 16; fila[i] = c >= 0 && c < L->w ? f[c] : 0x00FFFFFF; }
        if (capas && vy < L->ovh) for (int k = 0; k < L->nfix; k++) {     /* lo fijo, estirado desde la esquina de la ventana, que es donde lo deja el motor */
            const int rx = L->fix[k][0] < 0 ? 0 : L->fix[k][0], ry = L->fix[k][1], rx1 = L->fix[k][0] + L->fix[k][2] > L->w ? L->w : L->fix[k][0] + L->fix[k][2];
            if (vy < ry || vy >= ry + L->fix[k][3] || rx1 <= rx) continue;
            const uint32_t *o = ov + (size_t)vy * (size_t)L->w; const int mezcla = L->alfa >> k & 1;
            int i = (int)((((int64_t)rx << 16) + q - 1) / q); int64_t vf = (int64_t)i * q;
            for (; i < w; i++, vf += q) {
                const int64_t c = vf >> 16; if (c >= rx1) break;
                if (c < rx) continue;
                const uint32_t s = o[c];
                if (!mezcla) { fila[i] = s; continue; }
                const uint32_t na = 255 - (s >> 24), d = fila[i];        /* ARGB ya multiplicado, como fb_mezcla_pre */
                fila[i] = ((s & 0xFF00FF) + ((((d & 0xFF00FF) * na + 0x800080) >> 8) & 0xFF00FF)) | ((s & 0x00FF00) + ((((d & 0x00FF00) * na + 0x8000) >> 8) & 0x00FF00));
            }
        }
        fb_blit(x, y + j, fila, w, 1, w);
    }
}
void web_r3_blit_pinza(int x, int y, int w, int h, int sx, int sy, uint32_t t16) { const struct lienzo *L = lienzo_lee(); blit_pinza_de(L, x, y, w, h, sx, sy, t16); lienzo_deja(); }
/* SOMA_1337_ANCLA: a media pinza, la pagina se pone por lo que se cogio con los dedos y no por una cuenta: en el fotograma que hay, eso esta en (ancx, ancy), y tiene
 * que verse en (q->cx, q->cy) de la ventana. Si el fotograma es de antes de la pinza (otra serie), vale donde estaba al cogerlo (d0x, d0y, a la ampliacion t0).
 * Se hace aqui, con el fotograma que se va a pintar y no con otro: asi no hay un cuadro descolocado cada vez que llega uno nuevo. Deja en *sx, *sy el desplazamiento que sale */
void web_r3_blit_ancla(int x, int y, int w, int h, const struct w3_ancla *q, int *sx, int *sy)
{
    const struct lienzo *L = lienzo_lee(); int64_t ax = q->d0x, ay = q->d0y; uint32_t ap = q->t0;
    if (L && q->serie && L->anc == q->serie) { ax = L->ancx; ay = L->ancy; ap = (uint32_t)(L->pin ? L->pin : 100) * 65536u / 100u; }
    if (ap < 65536u / 8) ap = 65536;
    int64_t a = ax * q->t16 / ap - q->cx, b = ay * q->t16 / ap - q->cy;
    if (a > q->mx) a = q->mx;
    if (a < 0) a = 0;
    if (b > q->my) b = q->my;
    if (b < 0) b = 0;
    *sx = (int)a; *sy = (int)b; blit_pinza_de(L, x, y, w, h, (int)a, (int)b, q->t16); lienzo_deja();
}

/* ---------------------------------------------------------------- llamadas al sistema del proceso */
static int mine(int proc_idx)
{
    if (!g_up || proc_idx != g_idx) return 0;
    struct tcb *t = thread_current(); if (t) t->owner = ACCT_WEB;      /* para el sistema de archivos este hilo ES el navegador (parche 198) */
    g_last_sys = timer_get_uptime_ms();
    return 1;
}
int web_r3_rapido = 1;                                                /* SOMA_523_NAVEGADOR */
/* entrega al proceso la orden de la cabeza de la cola */
/* SOMA_1327_ATASCOS: cuanto lleva esperando la persona a que el motor le haga caso, y a que: 3 se va a otra pagina, 4 cambia de pestana o la cierra, 5 lo demas; 0 nada */
static int espera_que(uint32_t *ms)
{
    int que = 0; uint64_t t = timer_get_uptime_ms(), m = 0;
    for (uint32_t i = q_h; i != q_t; i++) {
        const struct qcmd *c = &q[i % Q_N]; const uint64_t e = t > c->t ? t - c->t : 0; int k = c->op == W3C_NAVIGATE || c->op == W3C_HISTORY ? 3 : (c->op == W3C_PESTANA && c->a[0] == 1) || c->op == W3C_PRIVADO ? 4 : 5;
        if (!que || k < que) { que = k; m = e; } else if (k == que && e > m) m = e;
    }
    if (ms) *ms = (uint32_t)(m > 0xFFFFFFu ? 0xFFFFFFu : m);
    return que;
}
uint32_t web_r3_espera(void) { uint32_t m = 0; return g_up && !g_in_wait && espera_que(&m) ? m : 0; }
static uint32_t g_entregada;                        /* la ultima orden que ha recogido el proceso */
int web_r3_recogida(uint32_t seq) { return (int32_t)(g_entregada - seq) >= 0; }
static int64_t entrega_orden(void)
{
    struct qcmd *c = &q[q_h % Q_N];
    static struct w3_cmd hd; static const char zero = 0;
    memset(&hd, 0, sizeof hd);
    hd.magic = W3_MAGIC; hd.seq = c->seq; hd.op = c->op; hd.len = c->len; memcpy(hd.a, c->a, sizeof hd.a);
    flu_entrega(c->op);
    if (c->op == W3C_INIT) { struct tls_trust_info ti; tls_trust_get_info(&ti); hd.u64 = ti.now; }
    if (c->op == W3C_NAVIGATE || c->op == W3C_HISTORY) { int64_t s = hora_utc_seg(); if (s > 1735689600) hd.u64 = (uint64_t)s; }   /* SOMA_961: la hora de ahora (si el reloj esta puesto) */
    rng_bytes(hd.seed, sizeof hd.seed);
    int bad = in_write(0, &hd, sizeof hd) || (c->len && in_write(sizeof hd, c->data, c->len)) || in_write(sizeof hd + c->len, &zero, 1);
    if (c->data) kfree(c->data);
    c->data = 0; g_entregada = c->seq; q_h++;
    if (bad) return -1;                    /* sin memoria para la orden: el proceso la vera como "sin orden" y seguira */
    return 1;
}
int64_t web_r3_sys_wait(int proc_idx, int64_t ms)
{
    if (!mine(proc_idx)) return -1;
    if (ms == -2 && !web_r3_rapido) ms = -1;                         /* SOMA_523: 'navegador rapido off' (para comparar) */
    if (ms == -2) {
        /* SOMA_523_NAVEGADOR: el motor pregunta en mitad de un trabajo largo (un script, una hoja de estilo enorme, una imagen) si el
         * usuario ha desplazado la pagina. Solo se le entrega un W3C_SCROLL que este en la cabeza de la cola (varios seguidos: solo
         * el ultimo, que es la posicion buena); cualquier otra orden espera a que el motor acabe, como siempre. */
        if (g_stop_req) { g_stop_req = 0; return 2; }
        { uint32_t m = 0; int k = espera_que(&m); if ((k == 3 && m > 250) || (k == 4 && m > 1200) || (k == 5 && m > 700)) { if (k != 5) return k; if (q[q_h % Q_N].op != W3C_SCROLL) return 5; } }      /* SOMA_1327 */
        /* delante del desplazamiento suele haber movimientos del raton (W3C_MOVE: el puntero paso por la pagina camino de la rueda).
         * Esos se quedan en la cola, en su orden; los W3C_SCROLL de ese tramo se quitan y se entrega el ultimo. */
        uint32_t fin = q_h, ult = q_t;
        while (fin != q_t && (q[fin % Q_N].op == W3C_SCROLL || q[fin % Q_N].op == W3C_MOVE)) { if (q[fin % Q_N].op == W3C_SCROLL) ult = fin; fin++; }
        if (ult == q_t) return 0;
        struct qcmd elegido = q[ult % Q_N];
        uint32_t w = q_h;
        for (uint32_t r = q_h; r != fin; r++) {
            struct qcmd *c = &q[r % Q_N];
            if (c->op == W3C_SCROLL) { if (r != ult && c->data) kfree(c->data); c->data = 0; continue; }
            if (w != r) q[w % Q_N] = *c;
            w++;
        }
        /* lo que habia detras del tramo, pegado a lo que queda */
        for (uint32_t r = fin; r != q_t; r++, w++) if (w != r) q[w % Q_N] = q[r % Q_N];
        q_t = w;
        /* el elegido va a la cabeza: se entrega ya */
        q_h--; q[q_h % Q_N] = elegido;
        return entrega_orden();
    }
    if (ms < 0) { if (g_stop_req) { g_stop_req = 0; return 2; } return 0; }
    if (ms > 1000) ms = 1000;
    flu_libre();                                                     /* SOMA_1297 */
    uint64_t t0 = timer_get_uptime_ms();
    for (;;) {
        if (g_stop_req) { g_stop_req = 0; return 2; }
        if (q_h != q_t) return entrega_orden();
        uint64_t el = timer_get_uptime_ms() - t0;
        if (el >= (uint64_t)ms) { g_last_sys = timer_get_uptime_ms(); return 0; }
        g_in_wait = 1;
        thread_sleep((uint64_t)ms - el < 20 ? (uint32_t)((uint64_t)ms - el) : 20);
        g_in_wait = 0; g_last_sys = timer_get_uptime_ms();
    }
}
static void clampi(int32_t *v, int lo, int hi) { if (*v < lo) *v = lo; if (*v > hi) *v = hi; }
/* SOMA_1032_VIDEO: el tubo por el que pasa el video de una pagina hasta el reproductor (vplay). Lo llena el proceso del navegador (W3P_MEDIO) y lo vacia el hilo
 * del reproductor (tubo_lee, una struct vps_source). El nucleo no mira lo que lleva: lo desmonta vplay, que tambien esta aislado */
#define TUBO_CAP (4u << 20)
static uint8_t *t_buf; static volatile uint64_t t_w, t_r; static volatile uint32_t t_gen; static volatile int t_fin;
static int64_t tubo_mete(uint32_t gen, uint64_t a, uint64_t n)
{
    if (!t_buf || !gen || gen != t_gen) return 0;
    if (!n) { t_fin = 1; return 0; }
    if (a < W3_HEAP_VA || n > (uint64_t)r_heap.npages * 4096u || a - W3_HEAP_VA > (uint64_t)r_heap.npages * 4096u - n) return -1;
    uint64_t c = TUBO_CAP - (t_w - t_r); if (n > c) n = c;
    if (n > (512u << 10)) n = 512u << 10;
    for (uint64_t k = 0; k < n;) { uint64_t p = (t_w + k) % TUBO_CAP, z = TUBO_CAP - p; if (z > n - k) z = n - k; reg_read(&r_heap, a - W3_HEAP_VA + k, t_buf + p, z); k += z; }
    t_w += n; return (int64_t)n;
}
static int64_t tubo_lee(void *ctx, uint64_t off, uint8_t *buf, uint32_t max, uint64_t *total, char *err, uint32_t emax)
{
    uint32_t mi = (uint32_t)(uintptr_t)ctx; (void)err; (void)emax; *total = 1ull << 40;
    for (;;) {
        if (t_gen != mi || off < t_r) return -1;
        t_r = off < t_w ? off : t_w;                                      /* lo de antes ya lo tiene el reproductor */
        if (off < t_w) { uint64_t n = t_w - off; if (n > max) n = max; for (uint64_t k = 0; k < n;) { uint64_t p = (off + k) % TUBO_CAP, z = TUBO_CAP - p; if (z > n - k) z = n - k; memcpy(buf + k, t_buf + p, z); k += z; } return (int64_t)n; }
        if (t_fin) return -2;
        thread_sleep(5);
    }
}
int web_r3_tubo(uint32_t gen, struct vps_source *s)                       /* empieza un flujo; gen = 0: se acaba el que hubiera */
{
    t_gen = 0; if (!gen) return 0;
    /* SOMA_1118_SALTOS: quien lea el de antes ve otro numero y se va sin tocar nada (tubo_lee no cede entre mirarlo y leer): no hay que esperarle */
    if (!t_buf && !(t_buf = (uint8_t *)kmalloc(TUBO_CAP))) return -1;
    t_w = t_r = 0; t_fin = 0; __asm__ volatile ("" ::: "memory"); t_gen = gen; s->fetch = tubo_lee; s->close = 0; s->ctx = (void *)(uintptr_t)gen; return 0;
}
/* La imagen de un video en su hueco: (x, y, w, h) la vista en la pantalla; sx, sy, por donde va; (vx, vy, vw, vh) el sitio del <video> en el documento; ajuste:
 * como object-fit (0 llenar, 1 entera, 2 cubrir). Se pinta donde el fotograma de la pagina tiene W3_HUECO, y en ningun otro sitio */
void web_r3_video(int x, int y, int w, int h, int sx, int sy, int vx, int vy, int vw, int vh, int ajuste, const uint32_t *px, int fw, int fh)
{
    if (vw < 2 || vh < 2) return;
    const struct lienzo *L = lienzo_lee(); if (!L) { lienzo_deja(); return; }
    int modo = modo_de(L), dx = modo ? 0 : L->sx - sx; if (modo == 1) { sx = L->sx; sy = L->lo; }
    int vX = x + vx - sx, vY = y + vy - sy, dw = vw, dh = vh;
    if (px && ajuste != 0 && fw > 0 && fh > 0) { int a = (int)((int64_t)vw * fh / fw), por_ancho = ajuste == 2 ? a >= vh : a <= vh; if (por_ancho) dh = a; else dw = (int)((int64_t)vh * fw / fh); }
    int ox = vX + (vw - dw) / 2, oy = vY + (vh - dh) / 2;                  /* donde cae la imagen */
    int32_t c0, c1, c2, c3; fb_get_clip(&c0, &c1, &c2, &c3);
    int x0 = vX > x ? vX : x, y0 = vY > y ? vY : y, x1 = vX + vw < x + w ? vX + vw : x + w, y1 = vY + vh < y + h ? vY + vh : y + h;
    if (x0 < c0) x0 = c0;
    if (y0 < c1) y0 = c1;
    if (x1 > c2) x1 = c2;
    if (y1 > c3) y1 = c3;
    if (x1 <= x0 || y1 <= y0) { lienzo_deja(); return; }
    /* por tramos seguidos de hueco en cada fila, y filas iguales juntas: casi siempre es un solo rectangulo */
    for (int r = y0; r < y1;) {
        int hay = 0; const uint32_t *f = fila_de(L, modo, sy, r - y, &hay); int a = x0;
        if (!f) { r++; continue; }
        int alto = 1;                                                     /* cuantas filas tienen los mismos tramos que esta (se compara el hueco) */
        while (r + alto < y1 && alto < hay) { const uint32_t *q = f + (size_t)alto * (size_t)L->w; int i = x0 - x - dx, e = x1 - x - dx, ig = 1; if (i < 0) i = 0; if (e > L->w) e = L->w; for (; i < e && ig; i++) if ((q[i] == W3_HUECO) != (f[i] == W3_HUECO)) ig = 0; if (!ig) break; alto++; }
        while (a < x1) {
            while (a < x1 && !(a - x - dx >= 0 && a - x - dx < L->w && f[a - x - dx] == W3_HUECO)) a++;
            int b = a; while (b < x1 && b - x - dx < L->w && f[b - x - dx] == W3_HUECO) b++;
            if (b > a) { fb_set_clip(a, r, b - a, alto); fb_fill_rect((uint32_t)a, (uint32_t)r, (uint32_t)(b - a), (uint32_t)alto, 0); if (px) fb_blit_scale_suave(ox, oy, dw, dh, px, fw, fh, fw); }
            a = b;
        }
        r += alto;
    }
    if (modo == 0) pinta_fijos(L, x, y, x0, y0, x1, y1);               /* SOMA_1305: la cabecera, por encima del video */
    fb_set_clip(c0, c1, c2 - c0, c3 - c1); lienzo_deja();
}
/* SOMA_1343_A_LA_VEZ: que paginas de su monton ha escrito el navegador desde la ultima vez que lo pregunto. Solo las suyas, y solo eso: con ello recoge la memoria de JavaScript con la
 * pagina en marcha, y al final repasa unicamente lo que ha cambiado (web_js_gc.c) */
static int64_t paginas_escritas(int solo_borrar, uint64_t a, uint64_t n)
{
    if ((a & 4095) || a < W3_HEAP_VA || !n || n > r_heap.npages || (a - W3_HEAP_VA) / 4096u > r_heap.npages - n) return -1;
    static uint8_t *b; static uint32_t cap; const uint32_t oct = ((uint32_t)n + 7) / 8;
    uint64_t as = usermode_proc_as(g_idx); if (!as) return -1;
    if (solo_borrar) return vmm_as_sucias(as, a, (uint32_t)n, 0);
    if (cap < oct) { if (b) kfree(b); cap = (oct + 4095) & ~4095u; b = (uint8_t *)kmalloc(cap); if (!b) { cap = 0; return -1; } }
    memset(b, 0, oct); int r = vmm_as_sucias(as, a, (uint32_t)n, b);
    return r >= 0 && in_write(W3_FILE_OFF, b, oct) == 0 ? r : -1;
}
/* SOMA_1345_DEVUELVE: paginas del monton que el navegador ya no usa, de vuelta al sistema. Un proceso solo puede devolver las suyas y, si miente, el que pierde es el: la pagina siguiente
 * vendra a cero. De 256 en 256: se quitan de sus tablas, se vacia la TLB de los nucleos que lo ejecutan y solo entonces se sueltan los marcos */
static int64_t devuelve(uint64_t a, uint64_t n)
{
    if ((a & 7) || a < W3_HEAP_VA || !n || n > W3_DEVUELVE_N || a - W3_HEAP_VA > (uint64_t)r_heap.npages * 4096u - n * 8u) return -1;
    uint64_t as = usermode_proc_as(g_idx); if (!as) return -1;
    static uint32_t L[W3_DEVUELVE_N][2]; reg_read(&r_heap, a - W3_HEAP_VA, L, n * 8u);
    static uintptr_t fr[256]; int nf = 0; int64_t r = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (L[i][0] >= r_heap.npages || L[i][1] > r_heap.npages - L[i][0]) return -1;
        for (uint32_t k = L[i][0], e = k + L[i][1]; k < e; k++) {
            if (!r_heap.frames[k]) continue;
            (void)vmm_as_unmap_nucleo(as, W3_HEAP_VA + (uint64_t)k * 4096u);
            fr[nf++] = (uintptr_t)r_heap.frames[k]; r_heap.frames[k] = 0; r_heap.used--; r++;
            if (nf == 256) { smp_tlb_proceso(as); while (nf) pmm_free_frame(fr[--nf]); }
        }
    }
    if (nf) { smp_tlb_proceso(as); while (nf) pmm_free_frame(fr[--nf]); }
    return r;
}
int64_t web_r3_sys_post(int proc_idx, uint64_t what, uint64_t a, uint64_t b)
{
    if (!mine(proc_idx)) return -1;
    static struct w3_state tmp_guard;               /* solo por su tamano de cabecera: se lee a una copia y se valida antes de publicarla */
    (void)tmp_guard;
    if (what == W3P_FRAME) {
        int vw_ok = g_vw_ok[0] > g_vw_ok[1] ? g_vw_ok[0] : g_vw_ok[1], vh_ok = g_vh_ok[0] > g_vh_ok[1] ? g_vh_ok[0] : g_vh_ok[1];
        if (a == 0 || b == 0 || a > W3_MAX_W || b > W3_FRAME_MAX_H || (int)a > vw_ok) return -1;      /* mas ancho que la vista que pidio el nucleo */
        int32_t meta[6], an[5], capas[2]; reg_read(&r_out, offsetof(struct w3_state, frame_w), meta, sizeof meta); reg_read(&r_out, offsetof(struct w3_state, frame_base), an, sizeof an);
        reg_read(&r_out, offsetof(struct w3_state, frame_ovh), capas, sizeof capas);   /* SOMA_525_CAPAS: ovh, nfix */
        int32_t pin = 100; reg_read(&r_out, offsetof(struct w3_state, frame_pinza), &pin, sizeof pin); clampi(&pin, 100, 500);      /* SOMA_1334_PINZA */
        int32_t anc[3] = { 0, 0, 0 }; reg_read(&r_out, offsetof(struct w3_state, frame_anc), anc, sizeof anc); clampi(&anc[1], 0, 0x3FFFFFFF); clampi(&anc[2], 0, 0x3FFFFFFF);      /* SOMA_1337_ANCLA */
        clampi(&meta[2], 0, 0x3FFFFFFF); clampi(&meta[3], 0, 0x3FFFFFFF); clampi(&an[0], 0, 0x3FFFFFFF);
        int fw = (int)a, n = (int)b, lo = meta[3], base = an[0], cap = an[1], y0 = an[2], y1 = an[3], fij = an[4] == 2, nuevo = an[4] != 0 && !fij, ovh = 0;
        if (cap < n || cap > W3_FRAME_MAX_H || cap > 3 * vh_ok || (uint64_t)fw * (uint64_t)cap * 4u > W3_SURF_MAX) return -1;      /* SOMA_1033: el anillo, hasta tres vistas */
        if (((uint32_t)meta[4] & W3F_CAPAS) && capas[0] > 0 && capas[0] <= vh_ok && capas[1] >= 0 && capas[1] <= W3_NFIX && (uint64_t)fw * ((uint64_t)cap + (uint64_t)capas[0]) * 4u <= W3_SURF_MAX) ovh = capas[0];
        struct lienzo *L = &g_L[g_act]; uint32_t need = (uint32_t)fw * ((uint32_t)cap + (uint32_t)ovh);
        if (!L->px || !L->n || L->w != fw || L->cap != cap || L->base != base || L->sx != meta[2] || L->ovh != ovh || L->pin != pin || L->cap_px < need) nuevo = 1;
        /* SOMA_1113_TROZOS: un trozo de lo que ya se ve (un GIF): va al otro lienzo, con las filas en que ese se quedo atras (o entero, si no se sabe), y se cambia de golpe.
         * Escribirlo en su sitio dejaba la ventana sin esas filas mientras tanto */
        int dentro = !nuevo && y0 < y1 && lo == L->lo && n == L->n && y0 >= lo && y1 <= lo + n, otra = 1 - g_act;
        if (!dentro && y0 < L->lo + L->n && y1 > L->lo) nuevo = 1;      /* SOMA_1305: pisa filas que se estan viendo y no se sabe donde cae: entero */
        if (dentro) {
            struct lienzo *O = &g_L[otra]; int a0 = y0, a1 = y1;
            if (!O->igual || O->cap_px < need) nuevo = 1;
            else {
                uint64_t t0 = timer_get_uptime_ms(); while (g_lee == otra && timer_get_uptime_ms() - t0 < 100) __asm__ volatile ("pause");
                if (O->f0 < y0) y0 = O->f0;
                if (O->f1 > y1) y1 = O->f1;
            }
            if (!nuevo && O->fij) { L->fij = fij; fij = 1; } else L->fij = fij;
            L->igual = 1; L->f0 = a0; L->f1 = a1; L = O;
        } else if (nuevo) L->igual = 0;
        if (nuevo) {
            int k = otra; L = &g_L[k]; uint64_t t0 = timer_get_uptime_ms(); while (g_lee == k && timer_get_uptime_ms() - t0 < 100) __asm__ volatile ("pause");      /* la ventana aun dibuja con el */
            if (need > L->cap_px) { uint32_t *nb = (uint32_t *)kmalloc((size_t)need * 4u); if (!nb) return -1; if (L->px) kfree(L->px); L->px = nb; L->cap_px = need; }
            y0 = lo; y1 = lo + n;
        } else if (!dentro) {
            g_L[otra].igual = 0;                                               /* una tira mas: el otro ya no tiene las mismas filas */
            if (y0 < lo) y0 = lo;
            if (y1 > lo + n) y1 = lo + n;
            int l = L->lo > lo ? L->lo : lo, h = L->lo + L->n < lo + n ? L->lo + L->n : lo + n;      /* antes de escribir: lo que se va a pisar deja de contar */
            if (y0 < h && y1 > l) { if (y1 >= h) h = y0; else l = y1; }
            if (h < l) h = l;
            if (l < L->lo) l = L->lo;
            L->ver++; __sync_synchronize(); L->lo = l; L->n = h - l; __sync_synchronize(); L->ver++; __sync_synchronize();
        }
        for (int y = y0; y < y1;) { int m = an_tramo(base, cap, y, y1); size_t f = (size_t)an_fila(base, cap, y) * (size_t)fw; reg_read(&r_surf, f * 4u, L->px + f, (uint64_t)m * (uint64_t)fw * 4u); y += m; }
        L->ver++; __sync_synchronize();
        if (ovh) { reg_read(&r_out, offsetof(struct w3_state, fix), L->fix, sizeof L->fix); reg_read(&r_out, offsetof(struct w3_state, fix_alfa), &L->alfa, sizeof L->alfa);
                   for (int i = 0; i < capas[1]; i++) { clampi(&L->fix[i][0], -0x4000, 0x4000); clampi(&L->fix[i][1], -0x4000, 0x4000); clampi(&L->fix[i][2], 0, 0x4000); clampi(&L->fix[i][3], 0, 0x4000); }
                   if (nuevo || fij) for (int i = 0; i < capas[1]; i++) {         /* SOMA_1305: de la capa de los fijos, solo sus filas. Con una tira van en su sitio (dentro == 0): es lo de debajo de una cabecera desenfocada */
                       const int f0 = L->fix[i][1] < 0 ? 0 : L->fix[i][1], f1 = L->fix[i][1] + L->fix[i][3] > ovh ? ovh : L->fix[i][1] + L->fix[i][3];
                       if (f0 < f1) reg_read(&r_surf, ((uint64_t)cap + (uint64_t)f0) * (uint64_t)fw * 4u, L->px + ((size_t)cap + (size_t)f0) * (size_t)fw, (uint64_t)(f1 - f0) * (uint64_t)fw * 4u); } }
        L->w = fw; L->sx = meta[2]; L->pin = pin; L->anc = (uint32_t)anc[0]; L->ancx = anc[1]; L->ancy = anc[2]; L->base = base; L->cap = cap; L->fl = (uint32_t)meta[4] & (W3F_FIXED | (ovh ? W3F_CAPAS : 0)); L->ovh = ovh; L->nfix = ovh ? capas[1] : 0; L->lo = lo; L->n = n;
        __sync_synchronize(); L->ver++; __sync_synchronize();
        if (nuevo || dentro) g_act = otra;
        g_fseq++;
        g_paint_ms = (uint32_t)meta[5] > 60000u ? 60000u : (uint32_t)meta[5]; g_paint_sum += g_paint_ms; g_paint_n++;
        g_flu.cuadros++; g_flu.pinta += g_paint_ms; if (g_paint_ms > g_flu.pinta_peor) g_flu.pinta_peor = g_paint_ms;      /* SOMA_1297 */
        return 0;
    }
    if ((what & 255) == W3P_PAGINAS) return paginas_escritas(what >> 8 != 0, a, b);      /* SOMA_1343 */
    if (what == W3P_DEVUELVE) return devuelve(a, b);      /* SOMA_1345 */
    if ((what & 255) == W3P_MEDIO) return tubo_mete((uint32_t)(what >> 8), a, b);      /* SOMA_1032_VIDEO */
    if (what == W3P_SAVE) {                         /* SOMA_203: copia de cookies y almacenamiento; el nucleo la guarda sin mirarla */
        uint64_t now = timer_get_uptime_ms();
        if (b < 8 || b > W3_SAVE_MAX || a < W3_HEAP_VA || a - W3_HEAP_VA > (uint64_t)r_heap.npages * 4096u - b) return -1;
        if (g_save_ms && now - g_save_ms < 250) return -1;
        if (b > g_save_cap) {
            uint32_t cap = ((uint32_t)b + 0xFFFFu) & ~0xFFFFu; uint8_t *nb = (uint8_t *)kmalloc(cap);
            if (!nb) return -1;
            if (g_save) kfree(g_save);
            g_save = nb; g_save_cap = cap;
        }
        reg_read(&r_heap, a - W3_HEAP_VA, g_save, b);
        g_save_len = (uint32_t)b; g_save_ms = now ? now : 1; g_saves++;
        return 0;
    }
    if (what != W3P_STATE || !g_st) return -1;
    static struct w3_state *in;                     /* copia de trabajo (solo la cabecera) */
    if (!in) in = (struct w3_state *)kmalloc(ST_HDR);
    if (!in) return -1;
    reg_read(&r_out, 0, in, ST_HDR);
    if (in->magic != W3_MAGIC) return -1;
    in->medio_url[sizeof in->medio_url - 1] = 0; clampi(&in->medio.tipo, 0, 2); clampi(&in->medio.vol, 0, 100); clampi(&in->medio.ajuste, 0, 4); clampi(&in->medio.salto_ms, 0, 0x7FFFFFFF); clampi(&in->medio.dur_ms, 0, 0x7FFFFFFF); clampi(&in->medio.w, 0, 0x4000); clampi(&in->medio.h, 0, 0x4000); clampi(&in->medio.x, -(1 << 24), 1 << 24); clampi(&in->medio.y, -(1 << 28), 1 << 28);   /* SOMA_1032 */
    in->url[sizeof in->url - 1] = 0; in->title[sizeof in->title - 1] = 0; in->status[sizeof in->status - 1] = 0; in->hover_href[sizeof in->hover_href - 1] = 0;
    in->alert_msg[sizeof in->alert_msg - 1] = 0; in->log_msg[sizeof in->log_msg - 1] = 0; in->fs_path[sizeof in->fs_path - 1] = 0;
    clampi(&in->dd_count, 0, W3_DD_MAX); clampi(&in->vw, 0, W3_MAX_W); clampi(&in->vh, 0, W3_MAX_H); clampi(&in->hn, 0, 64); clampi(&in->hpos, -1, 63);
    clampi(&in->pinza, 100, 500); clampi(&in->doc_w, 0, 0x3FFFFFFF);      /* SOMA_1334_PINZA */
    clampi(&in->doc_h, 0, 0x3FFFFFFF); clampi(&in->sx, 0, 0x3FFFFFFF); clampi(&in->sy, 0, 0x3FFFFFFF); clampi(&in->phase, 0, 16); clampi(&in->progress, 0, 100);
    for (int i = 0; i < W3_DD_MAX; i++) in->dd_opt[i][sizeof in->dd_opt[i] - 1] = 0;
    if (in->reply_len > W3_REPLY_MAX) in->reply_len = W3_REPLY_MAX;
    if (in->seq_done != g_st->seq_done) {           /* termino una orden: su respuesta (si la hay) va con ella */
        g_reply_len = in->reply_len; g_reply_status = in->reply_status; g_reply_seq = in->seq_done;
        if (g_reply_len) reg_read(&r_out, ST_HDR, g_reply, g_reply_len);
        g_reply[g_reply_len] = 0;
        if (g_blob_seq && g_blob_seq == in->seq_done) {                 /* SOMA_203: pixeles, solo si el nucleo los pidio con esta orden */
            if (g_blob) { kfree(g_blob); g_blob = 0; g_blob_len = 0; }
            if (in->blob_len && in->blob_len <= W3_BLOB_MAX && in->blob_va >= W3_HEAP_VA && in->blob_va - W3_HEAP_VA <= (uint64_t)r_heap.npages * 4096u - in->blob_len) {
                g_blob = (uint8_t *)kmalloc(in->blob_len);
                if (g_blob) { reg_read(&r_heap, in->blob_va - W3_HEAP_VA, g_blob, in->blob_len); g_blob_len = in->blob_len; }
            }
            g_blob_seq = 0;
        }
    }
    { int32_t d = (int32_t)((uint32_t)in->scroll_req - (uint32_t)g_acc_seen); g_acc_seen = in->scroll_req;      /* SOMA_203 */
      clampi(&d, -(1 << 20), 1 << 20); g_scroll_pend += d; clampi(&g_scroll_pend, -(1 << 22), 1 << 22); }
    memcpy(g_st, in, ST_HDR);
    g_st->scroll_req = g_scroll_pend;               /* se conserva hasta que la interfaz lo recoge */
    g_st->inner_scroll &= 3;                        /* SOMA_1304_RUEDA: 1 = cajas con desplazamiento propio; 2 = la pagina escucha la rueda */
    if (g_st->url[0] && !url_is_local(g_st->url)) g_local_ok = 0;      /* la pagina ya es de la red: se acabaron los archivos locales */
    if (in->log_level && g_log_cb) g_log_cb((int)in->log_level, in->log_msg);
    return 0;
}
void web_r3_scroll_req_done(void) { g_scroll_pend = 0; if (g_st) g_st->scroll_req = 0; }
int64_t web_r3_sys_fs(int proc_idx, uint64_t what)
{
    if (!mine(proc_idx)) return -1;
    if (what == 1) return (g_save && g_save_len && in_write(W3_FILE_OFF, g_save, g_save_len) == 0) ? (int64_t)g_save_len : -1;   /* SOMA_203 */
    if (what != 0) return -1;
    char path[512]; reg_read(&r_out, offsetof(struct w3_state, fs_path), path, sizeof path); path[sizeof path - 1] = 0;
    if (path[0] != '/') return -1;
    /* Archivos locales solo mientras la pagina que pidio el USUARIO es local (file:, about:). Un proceso comprometido por una pagina
     * de la red no puede leer el disco. La unica excepcion son las autoridades de certificacion anadidas por el usuario (publicas). */
    static const char pem[] = "/etc/tls_confianza.pem"; int is_pem = 1;
    for (uint32_t i = 0; i < sizeof pem; i++) if (path[i] != pem[i]) { is_pem = 0; break; }
    int elegida = 0;                                                   /* SOMA_823_SUBIR: un archivo que la persona eligio para subirlo */
    for (int k = 0; k < g_nelegidas && !elegida; k++) { int i = 0; while (path[i] && path[i] == g_elegidas[k][i]) i++; elegida = !path[i] && !g_elegidas[k][i]; }
    if (!is_pem && !g_local_ok && !elegida) return -1;
    uint32_t len = 0; char *d = vfs_read_alloc(path, &len);          /* y aun asi con la politica del hilo del navegador: sin secretos */
    if (!d) return -1;
    int64_t r = -1;
    if (len && len <= W3_FILE_MAX && in_write(W3_FILE_OFF, d, len) == 0) r = (int64_t)len;
    kfree(d);
    return r;
}

/* SOMA_823_SUBIR: las rutas que la persona elige en el selector de archivos (para un <input type=file>). Solo esas puede leer el
 * proceso aunque la pagina sea de la red. Se olvidan al cambiar de pagina (cuando la interfaz pide otra navegacion) */
void web_r3_permite(const char *ruta)
{
    if (!ruta || ruta[0] != '/') return;
    uint32_t l = 0; while (ruta[l]) l++;
    if (l >= sizeof g_elegidas[0]) return;
    if (g_nelegidas == 16) { for (int k = 1; k < 16; k++) memcpy(g_elegidas[k - 1], g_elegidas[k], sizeof g_elegidas[0]); g_nelegidas--; }
    memcpy(g_elegidas[g_nelegidas++], ruta, l + 1);
}

/* ---------------------------------------------------------------- prueba sin interfaz: `webr3 <url>` */
int web_r3_selftest(const char *url)
{
    kprint("WEBR3: motor del navegador en ring 3 -> "); kprint(url); kprint("\n");
    uint64_t t0 = timer_get_uptime_ms();
    if (web_r3_start(1024, 700) != 0) { kprint("WEBR3: FALLO (no arranca)\n"); return 1; }
    kprint("  proceso en marcha en "); kprint_dec((uint32_t)(timer_get_uptime_ms() - t0)); kprint(" ms\n");
    int32_t a[1] = { 0 }; uint32_t n = 0; while (url[n]) n++;
    uint32_t s = web_r3_send(W3C_NAVIGATE, a, 1, url, n);
    int r = s ? web_r3_wait(s, 45000) : -1;
    if (r != 1) { kprint(r < 0 ? "WEBR3: FALLO (el proceso murio durante la carga)\n" : "WEBR3: FALLO (la carga no termino en 45 s)\n"); return 1; }
    uint64_t t1 = timer_get_uptime_ms(); uint32_t fs = 0;
    while (timer_get_uptime_ms() - t1 < 90000) {                      /* espera a que se asiente (imagenes, scripts en turnos); SOMA_341: hasta 90 s, sale en cuanto queda quieta */
        if (!web_r3_alive()) { kprint("WEBR3: FALLO (el proceso murio)\n"); return 1; }
        if (g_st->phase == 0 && g_fseq == fs && timer_get_uptime_ms() - t1 > 1200) break;
        fs = g_fseq; thread_sleep(300);
    }
    uint32_t h = 2166136261u, nz = 0;
    int fw = 0, fh = 0; { const struct lienzo *L = lienzo_lee(); if (L) { fw = L->w; fh = L->n; } for (int y = 0; L && y < fh; y++) { const uint32_t *f = L->px + (size_t)an_fila(L->base, L->cap, L->lo + y) * (size_t)fw; for (int i = 0; i < fw; i++) { h ^= f[i]; h *= 16777619u; if ((f[i] & 0xFFFFFF) != 0xFFFFFF) nz++; } } lienzo_deja(); }
    kprint("  titulo: "); kprint(g_st->title); kprint("\n  url:    "); kprint(g_st->url); kprint("\n  estado: "); kprint(g_st->status);
    kprint("\n  fase "); kprint_dec((uint32_t)g_st->phase); kprint(", alto del documento "); kprint_dec((uint32_t)g_st->doc_h); kprint(" px, imagenes "); kprint_dec((uint32_t)g_st->img_ok); kprint("/"); kprint_dec((uint32_t)g_st->nimg);
    kprint("\n  fotogramas "); kprint_dec(g_fseq); kprint(" ("); kprint_dec((uint32_t)fw); kprint("x"); kprint_dec((uint32_t)fh); kprint("), pixeles no blancos "); kprint_dec(nz); kprint(", huella 0x"); kprint_hex32(h);
    kprint("\n  memoria del proceso: monton "); kprint_dec(r_heap.used * 4u); kprint(" KiB de "); kprint_dec(g_heap_bytes >> 20); kprint(" MiB, superficie "); kprint_dec(r_surf.used * 4u); kprint(" KiB; en "); kprint_dec((uint32_t)(timer_get_uptime_ms() - t0)); kprint(" ms\n");
    kprint(g_fseq && g_st->url[0] ? "WEBR3: OK\n" : "WEBR3: FALLO (sin fotograma o sin pagina)\n");
    return !(g_fseq && g_st->url[0]);
}
