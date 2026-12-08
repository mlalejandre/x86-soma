/* SOMA_437_RED: explorador de la red local (ver red.h). Solo se mira la red local de este equipo: la /24 de su IP (o menos).
 * Lo que contestan los otros equipos se lee con red_proto.c (probado con datos hostiles). No se guarda nada de la red salvo los
 * nombres que pone el usuario. */
#include <stdint.h>
#include <stddef.h>
#include "red.h"
#include "mem.h"
#include "mutex.h"
#include "thread.h"
#include "idt.h"
#include "fs.h"
#include "net.h"
#include "netif.h"
#include "tcp.h"
#include "udp.h"
#include "ip.h"
#include "rng.h"

static struct red_disp g_d[RED_MAX];
static struct red_vista g_v;
static struct kmutex g_lk; static int g_lk_ok;
static volatile int g_hilo, g_cancel, g_uno = -1;

static void lk(void) { if (!g_lk_ok) { kmutex_init(&g_lk, "red"); g_lk_ok = 1; } kmutex_lock(&g_lk); }
static void ulk(void) { kmutex_unlock(&g_lk); }
static void scpy(char *d, const char *s, uint32_t cap) { uint32_t i = 0; if (!cap) return; while (s && s[i] && i + 1 < cap) { d[i] = s[i]; i++; } d[i] = 0; }
static void put(char *o, uint32_t cap, uint32_t *p, const char *s) { if (!cap) return; uint32_t q = *p; if (q >= cap) { o[cap - 1] = 0; return; } while (s && *s && q + 1 < cap) o[q++] = *s++; o[q] = 0; *p = q; }   /* SOMA_642_GCC15 */
static void putd(char *o, uint32_t cap, uint32_t *p, int64_t v) { char b[24]; int k = 0; if (v < 0) { put(o, cap, p, "-"); v = -v; } do { b[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 23); while (k) { char c[2] = { b[--k], 0 }; put(o, cap, p, c); } }
static int igual(const uint8_t *a, const uint8_t *b, int n) { for (int i = 0; i < n; i++) if (a[i] != b[i]) return 0; return 1; }

void red_ip_txt(const uint8_t ip[4], char *o, uint32_t cap) { uint32_t p = 0; if (cap) o[0] = 0; for (int i = 0; i < 4; i++) { if (i) put(o, cap, &p, "."); putd(o, cap, &p, ip[i]); } }
void red_mac_txt(const uint8_t m[6], char *o, uint32_t cap)
{
    static const char H[] = "0123456789ABCDEF"; uint32_t p = 0; if (cap) o[0] = 0;
    for (int i = 0; i < 6; i++) { char b[4] = { H[m[i] >> 4], H[m[i] & 15], (char)(i < 5 ? ':' : 0), 0 }; put(o, cap, &p, b); }
}
const char *red_titulo(const struct red_disp *d)
{
    static char b[4][80]; static int k; char *o = b[k++ & 3];
    if (d->alias[0]) return d->alias;
    if (d->nombre[0]) return d->nombre;
    uint32_t p = 0; o[0] = 0;                                            /* sin nombre: lo que es (la IP va aparte) */
    if (d->clase == RC_DESCONOCIDO && d->fab) { put(o, 80, &p, "Equipo "); put(o, 80, &p, d->fab); }
    else put(o, 80, &p, red_clase_nombre(d->clase));
    return o;
}
void red_vista(struct red_vista *v) { lk(); *v = g_v; ulk(); }
int red_disp_lee(int i, struct red_disp *o) { lk(); int ok = i >= 0 && i < g_v.n; if (ok) *o = g_d[i]; ulk(); return ok; }
static void mensaje(const char *a) { lk(); scpy(g_v.msg, a, sizeof g_v.msg); g_v.ver++; ulk(); }
static void progreso(int fase, int pr) { lk(); g_v.fase = fase; g_v.progreso = pr; g_v.ver++; ulk(); }

/* ---------------------------------------------------------------- nombres del usuario (/etc/red_equipos.conf: MAC TAB nombre) */
#define CONF "/etc/red_equipos.conf"
static void alias_carga(const uint8_t m[6], char *alias, uint32_t cap)
{
    static char b[6000]; int n = vfs_read(CONF, b, sizeof b - 1);
    alias[0] = 0;
    if (n <= 0) return;
    b[n] = 0;
    char mac[20]; red_mac_txt(m, mac, sizeof mac);
    for (char *l = b; *l; ) {
        char *e = l; while (*e && *e != '\n') e++;
        if (e - l > 18 && l[17] == '\t') {
            int ok = 1; for (int i = 0; i < 17 && ok; i++) if (l[i] != mac[i]) ok = 0;
            if (ok) { uint32_t k = 0; for (char *c = l + 18; c < e && k + 1 < cap; c++) alias[k++] = *c; alias[k] = 0; return; }
        }
        l = *e ? e + 1 : e;
    }
}
int red_renombra(int i, const char *alias)
{
    struct red_disp d; if (!red_disp_lee(i, &d)) return -1;
    static char b[6000], o[6400];
    int n = vfs_read(CONF, b, sizeof b - 1); if (n < 0) n = 0;
    b[n] = 0;
    char mac[20]; red_mac_txt(d.mac, mac, sizeof mac);
    uint32_t p = 0; o[0] = 0;
    for (char *l = b; *l; ) {                                          /* todas las lineas menos la de esta MAC */
        char *e = l; while (*e && *e != '\n') e++;
        int esta = e - l > 17; for (int k = 0; k < 17 && esta; k++) if (l[k] != mac[k]) esta = 0;
        if (!esta && e > l) { for (char *c = l; c < e && p + 2 < sizeof o; c++) o[p++] = *c; o[p++] = '\n'; o[p] = 0; }
        l = *e ? e + 1 : e;
    }
    char lim[48]; uint32_t k = 0;
    for (const char *s = alias; s && *s && k + 1 < sizeof lim; s++) if ((unsigned char)*s >= 0x20 && *s != '\t') lim[k++] = *s;   /* UTF-8 se queda */
    lim[k] = 0;
    if (lim[0]) { put(o, sizeof o, &p, mac); put(o, sizeof o, &p, "\t"); put(o, sizeof o, &p, lim); put(o, sizeof o, &p, "\n"); }
    if (vfs_write(CONF, o, p) != (int)p) return -1;
    lk(); if (i < g_v.n && igual(g_d[i].mac, d.mac, 6)) { scpy(g_d[i].alias, lim, sizeof g_d[i].alias); g_v.ver++; } ulk();
    return 0;
}

/* ---------------------------------------------------------------- nombres de la red */
/* SOMA_450_RED_SIN_FRENAR: el cerrojo de los clientes de red solo para abrir el puerto, enviar y cerrarlo; la respuesta se espera
 * sin el (antes se tenia toda la espera: hasta 400 ms por pregunta, y la mayoria de los equipos no contestan a todas). */
static int udp_pregunta(const uint8_t ip[4], uint16_t puerto, const uint8_t *q, int qn, uint8_t *r, int cap, uint32_t ms)
{
    if (qn <= 0) return 0;
    uint16_t lp = (uint16_t)(30000u + rng_u32() % 30000u);
    net_client_lock();
    if (udp_bind(lp) != 0) { net_client_unlock(); return 0; }
    int n = 0, env = udp_sendto(ip, puerto, lp, q, (uint16_t)qn) == 0;
    net_client_unlock();
    if (env) {
        uint64_t fin = timer_get_uptime_ms() + ms;
        while (timer_get_uptime_ms() < fin) {
            uint8_t de[4]; uint16_t dp;
            int k = udp_recvfrom(lp, r, (uint16_t)cap, de, &dp, (uint32_t)(fin - timer_get_uptime_ms()) + 1);
            if (k <= 0) break;
            if (igual(de, ip, 4) && dp == puerto) { n = k; break; }       /* solo lo que contesta ese equipo, desde ese puerto */
        }
    }
    net_client_lock(); udp_unbind(lp); net_client_unlock();
    return n;
}
static int en_mi_red(const uint8_t ip[4])
{
    for (int i = 0; i < 4; i++) if ((ip[i] & g_v.mascara[i]) != (g_v.mi_ip[i] & g_v.mascara[i])) return 0;
    return 1;
}
static void busca_nombre(int i)
{
    struct red_disp d; if (!red_disp_lee(i, &d) || d.yo) return;
    uint8_t q[128], r[1024]; char nm[48]; nm[0] = 0; const char *via = "";
    uint16_t id = (uint16_t)rng_u32();
    /* 1. el DNS de la red (los routers suelen saber los nombres que dieron por DHCP). Solo si el DNS es de esta red: preguntar a un
     *    DNS de internet por las IP de casa no sirve y las ensena fuera. */
    if (en_mi_red(g_v.dns)) {
        int qn = red_ptr_consulta(id, d.ip, q, sizeof q);
        int n = udp_pregunta(g_v.dns, 53, q, qn, r, sizeof r, 400);
        if (n > 0 && red_ptr_respuesta(r, n, id, nm, sizeof nm)) via = "DNS";
    }
    /* 2. mDNS directo al equipo (Apple, Android, Linux con Avahi, impresoras) */
    if (!nm[0]) {
        id++; int qn = red_ptr_consulta(id, d.ip, q, sizeof q);
        if (qn > 0) { q[2] = 0; q[3] = 0; }                               /* mDNS: sin recursion */
        int n = udp_pregunta(d.ip, 5353, q, qn, r, sizeof r, 300);
        if (n > 0 && red_ptr_respuesta(r, n, id, nm, sizeof nm)) via = "mDNS";
    }
    /* 3. NetBIOS (Windows, Samba, muchos NAS) */
    if (!nm[0]) {
        id++; int qn = red_nbstat_consulta(id, q, sizeof q);
        int n = udp_pregunta(d.ip, 137, q, qn, r, sizeof r, 300);
        if (n > 0 && red_nbstat_respuesta(r, n, id, nm, sizeof nm)) via = "NetBIOS";
    }
    lk();
    if (i < g_v.n && igual(g_d[i].mac, d.mac, 6)) {
        if (nm[0]) { scpy(g_d[i].nombre, nm, sizeof g_d[i].nombre); scpy(g_d[i].via, via, sizeof g_d[i].via); }
        if (g_d[i].listo < 1) g_d[i].listo = 1;
        g_v.ver++;
    }
    ulk();
}

/* ---------------------------------------------------------------- puertos y ping */
static uint32_t prueba_puertos(const uint8_t ip[4])
{
    uint32_t m = 0;
    for (int a = 0; a < RED_NPUERTOS && !g_cancel; a += 6) {
        int h[6], z = a + 6 > RED_NPUERTOS ? RED_NPUERTOS - a : 6;
        net_client_lock();                                              /* SOMA_450: solo para abrir (como sys_tcp_open); */
        for (int k = 0; k < z; k++) h[k] = tcp_connect_start(ip, RED_PUERTOS[a + k]);
        net_client_unlock();                                            /* la espera de hasta 900 ms, sin el */
        uint64_t fin = timer_get_uptime_ms() + 900;
        for (;;) {
            int pend = 0;
            for (int k = 0; k < z; k++) {
                if (h[k] < 0) continue;
                int r = tcp_connect_poll(h[k]);
                if (r == 1) { m |= 1u << (a + k); tcp_abort(h[k]); h[k] = -1; }   /* abierto: se cierra en el acto */
                else if (r < 0) h[k] = -1;                                         /* cerrado (ya liberado) */
                else pend++;
            }
            if (!pend || timer_get_uptime_ms() >= fin || g_cancel) break;
            thread_sleep(5);
        }
        for (int k = 0; k < z; k++) if (h[k] >= 0) tcp_abort(h[k]);              /* sin respuesta: filtrado */
    }
    return m;
}
static int mide_ping(const uint8_t ip[4])
{
    static uint16_t seq = 3670;
    uint64_t t0 = timer_get_uptime_ms();
    int r = icmp_ping_ex(ip, seq++, 600, 1);                             /* SOMA_450: sin "Reply from" en la consola */
    return r == 1 ? (int)(timer_get_uptime_ms() - t0) : -1;
}
static void clasifica(int i)
{
    lk();
    struct red_disp *d = &g_d[i];
    struct red_info in; for (int k = 0; k < 6; k++) in.mac[k] = d->mac[k];
    in.puertos = d->puertos; in.router = d->router; in.yo = d->yo; in.nombre = d->nombre[0] ? d->nombre : 0;
    d->clase = red_clasifica(&in);
    g_v.ver++;
    ulk();
}
static void repasa(int i)
{
    struct red_disp d; if (!red_disp_lee(i, &d) || d.yo) return;
    uint32_t m = prueba_puertos(d.ip);
    int pm = mide_ping(d.ip);
    lk(); if (i < g_v.n && igual(g_d[i].mac, d.mac, 6)) { g_d[i].puertos = m; g_d[i].ping_ms = pm; g_d[i].listo = 3; g_v.ver++; } ulk();
    clasifica(i);
}

/* ---------------------------------------------------------------- el barrido */
static int anade(const uint8_t ip[4], const uint8_t mac[6], int router, int yo)
{
    lk();
    int i = g_v.n;
    if (i >= RED_MAX) { ulk(); return -1; }
    struct red_disp *d = &g_d[i];
    for (uint32_t k = 0; k < sizeof *d; k++) ((uint8_t *)d)[k] = 0;
    for (int k = 0; k < 4; k++) d->ip[k] = ip[k];
    for (int k = 0; k < 6; k++) d->mac[k] = mac[k];
    d->router = router; d->yo = yo; d->ping_ms = -1; d->privada = red_mac_privada(mac);
    int pista; d->fab = red_fabricante(mac, &pista);
    d->t_visto = timer_get_uptime_ms();
    if (yo) { scpy(d->nombre, "SOMA", sizeof d->nombre); d->listo = 3; }
    g_v.n++; g_v.ver++;
    ulk();
    char al[48]; alias_carga(mac, al, sizeof al);
    if (al[0]) { lk(); scpy(g_d[i].alias, al, sizeof g_d[i].alias); g_v.ver++; ulk(); }
    clasifica(i);
    return i;
}
static void hilo(void *arg)
{
    (void)arg;
    uint8_t red24[3] = { g_v.mi_ip[0], g_v.mi_ip[1], g_v.mi_ip[2] };
    /* 0. este equipo */
    anade(g_v.mi_ip, net_mac, 0, 1);
    /* 1. barrido ARP: dos pasadas, en rafagas cortas (no se inunda la red) */
    mensaje("Buscando equipos en la red (ARP)\342\200\246");
    arp_barrido_empieza(red24);
    int tot = g_v.ultimo - g_v.primero + 1; if (tot < 1) tot = 1;
    for (int pasada = 0; pasada < 2 && !g_cancel; pasada++) {
        int k = 0;
        for (int u = g_v.primero; u <= g_v.ultimo && !g_cancel; u++, k++) {
            if (u == g_v.mi_ip[3]) continue;
            uint8_t mac[6];
            if (pasada && arp_barrido_visto((uint8_t)u, mac)) continue;
            arp_barrido_pide((uint8_t)u);
            if ((k & 7) == 7) { for (int w = 0; w < 4; w++) net_wait_step(); thread_sleep(15); }
            if ((k & 31) == 31) {
                progreso(RF_BARRIDO, (pasada * tot + k) * 300 / (2 * tot));
                for (int v = g_v.primero; v <= g_v.ultimo; v++) {             /* lo que ya ha contestado aparece en el mapa enseguida */
                    if (!arp_barrido_visto((uint8_t)v, mac)) continue;
                    uint8_t ip[4] = { red24[0], red24[1], red24[2], (uint8_t)v }; int ya = 0;
                    lk(); for (int j = 0; j < g_v.n && !ya; j++) if (igual(g_d[j].ip, ip, 4)) ya = 1; ulk();
                    if (!ya) anade(ip, mac, igual(ip, g_v.gw, 4), 0);
                }
            }
        }
        uint64_t fin = timer_get_uptime_ms() + 1200;                          /* las ultimas respuestas */
        while (timer_get_uptime_ms() < fin && !g_cancel) { net_wait_step(); thread_sleep(2); }
    }
    for (int v = g_v.primero; v <= g_v.ultimo; v++) {
        uint8_t mac[6]; if (!arp_barrido_visto((uint8_t)v, mac)) continue;
        uint8_t ip[4] = { red24[0], red24[1], red24[2], (uint8_t)v }; int ya = 0;
        lk(); for (int j = 0; j < g_v.n && !ya; j++) if (igual(g_d[j].ip, ip, 4)) ya = 1; ulk();
        if (!ya) anade(ip, mac, igual(ip, g_v.gw, 4), 0);
    }
    arp_barrido_acaba();
    progreso(RF_BARRIDO, 300);
    /* 2. nombres */
    lk(); int n = g_v.n; ulk();
    { char m[96]; uint32_t p = 0; m[0] = 0; putd(m, sizeof m, &p, n - 1); put(m, sizeof m, &p, n - 1 == 1 ? " equipo encontrado. Pregunto su nombre\342\200\246" : " equipos encontrados. Pregunto sus nombres\342\200\246"); mensaje(m); }
    for (int i = 0; i < n && !g_cancel; i++) { busca_nombre(i); clasifica(i); progreso(RF_NOMBRES, 300 + (i + 1) * 200 / n); }
    /* 3. puertos y ping (primero el router) */
    mensaje("Pruebo los servicios de cada equipo (web, impresora, carpetas compartidas\342\200\246)");
    int orden[RED_MAX], no = 0;
    lk(); for (int i = 0; i < n; i++) if (g_d[i].router) orden[no++] = i; for (int i = 0; i < n; i++) if (!g_d[i].router && !g_d[i].yo) orden[no++] = i; ulk();
    for (int k = 0; k < no && !g_cancel; k++) {
        int i = orden[k];
        lk(); g_d[i].listo = 2; g_v.ver++; ulk();
        repasa(i);
        progreso(RF_PUERTOS, 500 + (k + 1) * 500 / (no ? no : 1));
    }
    lk();
    g_v.activo = 0; g_v.hecho = 1; g_v.fase = RF_LISTO; g_v.progreso = 1000; g_v.t_fin = timer_get_uptime_ms();
    uint32_t p = 0; g_v.msg[0] = 0;
    if (g_cancel) put(g_v.msg, sizeof g_v.msg, &p, "Barrido cancelado.");
    else { putd(g_v.msg, sizeof g_v.msg, &p, g_v.n); put(g_v.msg, sizeof g_v.msg, &p, g_v.n == 1 ? " equipo en la red." : " equipos en la red (contando este)."); }
    g_v.ver++;
    ulk();
    g_hilo = 0;
}
int red_escanea(void)
{
    if (__atomic_exchange_n(&g_hilo, 1, __ATOMIC_ACQ_REL)) return -2;
    static const uint8_t cero[4] = { 0, 0, 0, 0 };
    if (!netif_count() || igual(net_ip, cero, 4)) {
        lk(); scpy(g_v.err, "No hay red: conecta el cable o la wifi (Ajustes, Red) y vuelve a probar.", sizeof g_v.err); g_v.hecho = 1; g_v.activo = 0; g_v.ver++; ulk();
        g_hilo = 0; return -1;
    }
    lk();
    g_v.n = 0; g_v.activo = 1; g_v.hecho = 0; g_v.fase = RF_BARRIDO; g_v.progreso = 0; g_v.err[0] = 0; g_v.msg[0] = 0;
    for (int i = 0; i < 4; i++) { g_v.mi_ip[i] = net_ip[i]; g_v.gw[i] = net_gateway[i]; g_v.mascara[i] = net_netmask[i]; g_v.dns[i] = net_dns[i]; }
    red_rango(g_v.mi_ip, g_v.mascara, &g_v.primero, &g_v.ultimo);
    g_v.ver++;
    ulk();
    g_cancel = 0;
    if (!thread_create("red", hilo, 0)) { lk(); g_v.activo = 0; g_v.hecho = 1; scpy(g_v.err, "No se pudo crear el hilo.", sizeof g_v.err); ulk(); g_hilo = 0; return -3; }
    return 0;
}
void red_cancela(void) { g_cancel = 1; }
static void hilo_uno(void *arg) { (void)arg; int i = g_uno; if (i >= 0) repasa(i); g_uno = -1; }
int red_repasa(int i)
{
    if (g_hilo || g_uno >= 0) return -2;
    g_uno = i;
    if (!thread_create("red-uno", hilo_uno, 0)) { g_uno = -1; return -3; }
    return 0;
}
int red_espera(uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t += 200) { struct red_vista v; red_vista(&v); if (!v.activo) return 1; thread_sleep(200); }
    return 0;
}

/* ---------------------------------------------------------------- resumen y orden "red" */
uint32_t red_resumen(char *o, uint32_t cap)
{
    uint32_t p = 0; if (cap) o[0] = 0;
    struct red_vista v; red_vista(&v);
    if (v.err[0]) { put(o, cap, &p, v.err); return p; }
    char ip[20]; red_ip_txt(v.mi_ip, ip, sizeof ip);
    put(o, cap, &p, "### Tu red ("); put(o, cap, &p, ip); put(o, cap, &p, ")\n");
    if (!v.n) { put(o, cap, &p, "A\303\272n no hay ning\303\272n barrido: `red escanea`.\n"); return p; }
    put(o, cap, &p, "| Equipo | Tipo | IP | Fabricante | Servicios |\n|---|---|---|---|---|\n");
    for (int i = 0; i < v.n; i++) {
        struct red_disp d; if (!red_disp_lee(i, &d)) break;
        put(o, cap, &p, "| "); put(o, cap, &p, d.alias[0] ? d.alias : d.nombre[0] ? d.nombre : "(sin nombre)"); put(o, cap, &p, " | "); put(o, cap, &p, red_clase_nombre(d.clase));
        red_ip_txt(d.ip, ip, sizeof ip); put(o, cap, &p, " | "); put(o, cap, &p, ip);
        put(o, cap, &p, " | "); put(o, cap, &p, d.fab ? d.fab : (d.privada ? "(MAC privada)" : "\342\200\224")); put(o, cap, &p, " | ");
        int c = 0;
        for (int k = 0; k < RED_NPUERTOS; k++) if (d.puertos & (1u << k)) { if (c++) put(o, cap, &p, ", "); put(o, cap, &p, red_puerto_nombre(RED_PUERTOS[k])); }
        if (!c) put(o, cap, &p, d.yo ? "este equipo" : "\342\200\224");
        put(o, cap, &p, " |\n");
    }
    put(o, cap, &p, "\n"); put(o, cap, &p, v.msg); put(o, cap, &p, "\n");
    return p;
}
void gui_open_red(void);
int gui_is_running(void);
int red_cmd(const char *a, char *o, uint32_t cap)
{
    uint32_t p = 0; if (cap) o[0] = 0;
    while (a && *a == ' ') a++;
    if (!a || !*a) {
        if (gui_is_running()) { gui_open_red(); put(o, cap, &p, "Red abierta.\n"); }
        else put(o, cap, &p, "uso: red escanea | red lista | red nombre <n> <nombre>\n");
        return 1;
    }
    if (a[0] == 'e' && a[1] == 's') {                                     /* escanea */
        int r = red_escanea();
        if (r == -2) put(o, cap, &p, "Ya hay un barrido en marcha.\n");
        if (r == -1) { struct red_vista v; red_vista(&v); put(o, cap, &p, v.err); put(o, cap, &p, "\n"); return 1; }
        if (gui_is_running()) gui_open_red();
        red_espera(300000);
        red_resumen(o + p, cap - p);
        return 1;
    }
    if (a[0] == 'l') { red_resumen(o, cap); return 1; }
    if (a[0] == 'n' && a[1] == 'o') {                                     /* nombre <n> <alias> */
        while (*a && *a != ' ') a++;
        while (*a == ' ') a++;
        int n = 0; while (*a >= '0' && *a <= '9') n = n * 10 + (*a++ - '0');
        while (*a == ' ') a++;
        if (red_renombra(n - 1, a) == 0) put(o, cap, &p, "Nombre guardado.\n"); else put(o, cap, &p, "No hay ese equipo (mira red lista).\n");
        return 1;
    }
    put(o, cap, &p, "uso: red escanea | red lista | red nombre <n> <nombre>\n");
    return 1;
}
