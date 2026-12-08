/* SOMA_611_CORTAFUEGOS: ver cortafuegos.h */
#include "cortafuegos.h"
#include "net.h"
#include "fs.h"
#include "tcp.h"

static int g_ini, g_regla[CF_NSERV] = { CF_LOCAL, CF_LOCAL }, g_cerrado, g_sigilo = 1;
static volatile uint32_t g_bloq[CF_NSERV + 1], g_firma;
static const char *const NOMBRE[CF_NSERV] = { "web", "ping" };

static void carga(void)
{
    if (g_ini) return;
    g_ini = 1;
    char b[160]; int n = vfs_read("/etc/cortafuegos.conf", b, sizeof b - 1);
    if (n <= 0) return;
    b[n] = 0;
    for (char *l = b; *l;) {                                  /* clave=valor por linea */
        char *e = l; while (*e && *e != '\n') e++;
        char *ig = l; while (ig < e && *ig != '=') ig++;
        if (ig < e) {
            int k = (int)(ig - l); char v = ig[1];
            int val = v == 't' ? CF_TODOS : v == 'l' ? CF_LOCAL : v == 'n' ? CF_NADIE : v == 's' ? 1 : 0;
            for (int s = 0; s < CF_NSERV; s++) { int i = 0; while (i < k && NOMBRE[s][i] == l[i]) i++; if (i == k && !NOMBRE[s][i] && (v == 't' || v == 'l' || v == 'n')) g_regla[s] = val; }
            if (k == 7 && l[0] == 'c' && l[1] == 'e') g_cerrado = v == 's';      /* cerrado=si|no */
            if (k == 6 && l[0] == 's' && l[1] == 'i') g_sigilo = v == 's';       /* sigilo=si|no */
        }
        l = *e ? e + 1 : e;
    }
}
static void guarda(void)
{
    char b[160]; uint32_t p = 0;
    for (int s = 0; s < CF_NSERV; s++) {
        for (const char *q = NOMBRE[s]; *q; q++) b[p++] = *q;
        const char *v = g_regla[s] == CF_TODOS ? "=todos\n" : g_regla[s] == CF_LOCAL ? "=local\n" : "=nadie\n";
        while (*v) b[p++] = *v++;
    }
    const char *c = g_cerrado ? "cerrado=si\n" : "cerrado=no\n"; while (*c) b[p++] = *c++;
    const char *g = g_sigilo ? "sigilo=si\n" : "sigilo=no\n"; while (*g) b[p++] = *g++;
    (void)vfs_write("/etc/cortafuegos.conf", b, p);
    g_firma++;
}
int cf_permite(int s, const uint8_t ip[4])
{
    carga();
    if (s < 0 || s >= CF_NSERV) return 0;
    int ok = cf_decide(g_regla[s], g_cerrado, ip, net_ip, net_netmask);
    if (!ok) { g_bloq[s]++; g_firma++; }
    return ok;
}
int  cf_sigilo(void) { carga(); return g_sigilo; }
void cf_bloqueado_cerrado(void) { g_bloq[CF_NSERV]++; }
int  cf_regla(int s) { carga(); return s >= 0 && s < CF_NSERV ? g_regla[s] : CF_NADIE; }
void cf_pon_regla(int s, int r) { carga(); if (s >= 0 && s < CF_NSERV && r >= CF_NADIE && r <= CF_TODOS) { g_regla[s] = r; guarda(); } }
int  cf_cerrado(void) { carga(); return g_cerrado; }
void cf_pon_cerrado(int si) { carga(); g_cerrado = si ? 1 : 0; guarda(); }
void cf_pon_sigilo(int si) { carga(); g_sigilo = si ? 1 : 0; guarda(); }
uint32_t cf_bloqueados(int s) { return s >= 0 && s <= CF_NSERV ? g_bloq[s] : 0; }
const char *cf_nombre(int s) { return s >= 0 && s < CF_NSERV ? NOMBRE[s] : "?"; }
uint32_t cf_firma(void) { return g_firma; }

/* ---------------------------------------------------------------- orden */
static void put(char *o, uint32_t cap, uint32_t *p, const char *s) { if (!cap) return; uint32_t q = *p; if (q >= cap) { o[cap - 1] = 0; return; } while (s && *s && q + 1 < cap) o[q++] = *s++; o[q] = 0; *p = q; }   /* SOMA_642_GCC15 */
static void putn(char *o, uint32_t cap, uint32_t *p, uint32_t v) { char t[12]; int i = 11; t[i] = 0; if (!v) t[--i] = '0'; while (v) { t[--i] = (char)('0' + v % 10); v /= 10; } put(o, cap, p, t + i); }
static int pal(const char **a, const char *w)
{
    const char *s = *a; while (*s == ' ') s++;
    int i = 0; while (w[i] && s[i] == w[i]) i++;
    if (w[i] || (s[i] && s[i] != ' ')) return 0;
    *a = s + i; return 1;
}
static const char *estado_txt(uint8_t e)
{
    static const char *const T[] = { "cerrada", "escuchando", "conectando", "abriendo", "abierta", "cerrando", "cerrando", "cerrando (el otro cerro)", "cerrando", "cerrando" };
    return e < 10 ? T[e] : "?";
}
static void ip_txt(char *o, uint32_t cap, uint32_t *p, const uint8_t ip[4]) { for (int i = 0; i < 4; i++) { putn(o, cap, p, ip[i]); if (i < 3) put(o, cap, p, "."); } }
int cf_cmd(const char *a, char *o, uint32_t cap)
{
    uint32_t p = 0; if (cap) o[0] = 0;
    carga();
    if (!a) a = "";
    for (int s = 0; s < CF_NSERV; s++) {
        const char *q = a;
        if (pal(&q, NOMBRE[s])) {
            if (pal(&q, "todos")) cf_pon_regla(s, CF_TODOS);
            else if (pal(&q, "local")) cf_pon_regla(s, CF_LOCAL);
            else if (pal(&q, "nadie")) cf_pon_regla(s, CF_NADIE);
            else { put(o, cap, &p, "uso: cortafuegos <web|ping> todos|local|nadie\n"); return 1; }
            a = "";
        }
    }
    { const char *q = a;
      if (pal(&q, "cierra")) { cf_pon_cerrado(1); a = ""; }
      else if (pal(&q, "abre")) { cf_pon_cerrado(0); a = ""; }
      else if (pal(&q, "sigilo")) { if (pal(&q, "si")) cf_pon_sigilo(1); else if (pal(&q, "no")) cf_pon_sigilo(0); a = ""; } }
    { const char *q = a;
      if (*a && !pal(&q, "estado") && !pal(&q, "conexiones")) {
          put(o, cap, &p, "uso: cortafuegos [estado] | <web|ping> todos|local|nadie | cierra | abre | sigilo si|no\n"); return 1; } }
    put(o, cap, &p, g_cerrado ? "cortafuegos: TODO LO QUE ENTRA, CORTADO (cortafuegos abre)\n" : "cortafuegos: activo\n");
    for (int s = 0; s < CF_NSERV; s++) {
        put(o, cap, &p, "  "); put(o, cap, &p, s == CF_WEB ? "web (puerto 80): " : "ping: ");
        put(o, cap, &p, g_regla[s] == CF_TODOS ? "todos" : g_regla[s] == CF_LOCAL ? "solo la red local" : "nadie");
        put(o, cap, &p, "  (bloqueados "); putn(o, cap, &p, g_bloq[s]); put(o, cap, &p, ")\n");
    }
    put(o, cap, &p, "  sigilo: "); put(o, cap, &p, g_sigilo ? "si (a los puertos cerrados no se contesta)" : "no");
    put(o, cap, &p, "  (intentos a puertos cerrados "); putn(o, cap, &p, g_bloq[CF_NSERV]); put(o, cap, &p, ")\n");
    struct tcp_info_c l[32]; int n = tcp_lista(l, 32);
    put(o, cap, &p, "conexiones: "); putn(o, cap, &p, (uint32_t)n); put(o, cap, &p, "\n");
    for (int i = 0; i < n; i++) {
        put(o, cap, &p, "  "); put(o, cap, &p, estado_txt(l[i].estado)); put(o, cap, &p, "  local "); putn(o, cap, &p, l[i].puerto_local);
        if (l[i].estado != 1) { put(o, cap, &p, "  <->  "); ip_txt(o, cap, &p, l[i].ip); put(o, cap, &p, ":"); putn(o, cap, &p, l[i].puerto_remoto); }
        put(o, cap, &p, l[i].entrante ? "  (entrante)\n" : "\n");
    }
    return 1;
}
