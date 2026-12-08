/* SOMA_604_PERMISOS: ver permisos.h */
#include "permisos.h"
#include "thread.h"
#include "fs.h"
#include "mem.h"
#include "console.h"
#include "soma_str.h"
#include "camera.h"
#include "micrec.h"
#include "scrcap.h"
extern uint64_t timer_get_uptime_ms(void);
#define CONF "/etc/permisos.conf"
static const char *const RN[PR_N] = { "camara", "microfono", "pantalla", "usuario", "usb" };
static const char *const RT[PR_N] = { "C\xC3\xA1mara", "Micr\xC3\xB3" "fono", "Capturas y grabaci\xC3\xB3n de la pantalla", "Mi unidad (/usuario)", "Memorias USB" };
static const char *const QN[PQ_N] = { "apps", "agente", "programas" };
static const char *const QT[PQ_N] = { "Aplicaciones de SOMA", "Agente de IA", "Tus programas (Python, C, JavaScript)" };
static uint8_t g_no[PR_N][PQ_N];          /* 1 = denegado (por defecto todo permitido, como antes) */
static int g_listo; static uint32_t g_ver = 1;
static uint64_t g_neg_t; static int g_neg_r, g_neg_q;
const char *perm_recurso_nombre(int r) { return r >= 0 && r < PR_N ? RT[r] : ""; }
const char *perm_quien_nombre(int q) { return q >= 0 && q < PQ_N ? QT[q] : ""; }
uint32_t perm_version(void) { return g_ver; }
static uint32_t soma_str_len(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }
static int empieza(const char *a, const char *b) { while (*b) if (*a++ != *b++) return 0; return 1; }
static void carga(void)
{
    g_listo = 1;
    uint32_t n = 0; char *b = vfs_read_alloc(CONF, &n);
    if (!b) return;
    for (char *l = b; *l; ) {
        char *e = l; while (*e && *e != '\n') e++;
        for (int r = 0; r < PR_N; r++) for (int q = 0; q < PQ_N; q++) {
            char k[40]; uint32_t p = 0; soma_str_put(k, sizeof k, &p, RN[r]); soma_str_put(k, sizeof k, &p, "."); soma_str_put(k, sizeof k, &p, QN[q]); soma_str_put(k, sizeof k, &p, "=");
            if (empieza(l, k)) g_no[r][q] = l[p] == '0' ? 1 : 0;
        }
        l = *e ? e + 1 : e;
    }
    kfree(b);
}
static void guarda(void)
{
    char b[512]; uint32_t p = 0;
    for (int r = 0; r < PR_N; r++) for (int q = 0; q < PQ_N; q++) {
        soma_str_put(b, sizeof b, &p, RN[r]); soma_str_put(b, sizeof b, &p, "."); soma_str_put(b, sizeof b, &p, QN[q]);
        soma_str_put(b, sizeof b, &p, g_no[r][q] ? "=0\n" : "=1\n");
    }
    (void)vfs_write(CONF, b, p);
}
int perm_de(int r, int q) { if (!g_listo) carga(); return r >= 0 && r < PR_N && q >= 0 && q < PQ_N ? !g_no[r][q] : 0; }
void perm_pon(int r, int q, int si) { if (!g_listo) carga(); if (r < 0 || r >= PR_N || q < 0 || q >= PQ_N) return; g_no[r][q] = si ? 0 : 1; g_ver++; guarda(); }
int perm_quien(void)
{
    struct tcb *t = thread_current();
    if (t && t->uproc) return PQ_PROGRAMAS;                          /* el hilo de un programa (en una llamada al sistema) */
    if (t && t->agent_mode) return PQ_AGENTE;
    return PQ_APPS;
}
int perm_ok_de(int r, int q)
{
    if (perm_de(r, q)) return 1;
    g_neg_t = timer_get_uptime_ms(); g_neg_r = r; g_neg_q = q; g_ver++;
    kprint("[permisos] denegado: "); kprint(RT[r]); kprint(" para "); kprint(QT[q]); kprint(" (Ajustes > Privacidad)\n");
    return 0;
}
int perm_ok(int r) { return perm_ok_de(r, perm_quien()); }
uint64_t perm_ultima_negativa(int *r, int *q) { if (r) *r = g_neg_r; if (q) *q = g_neg_q; return g_neg_t; }
uint32_t perm_en_uso(void)
{
    uint32_t m = 0;
    struct camera_info ci; camera_info(&ci); if (ci.running) m |= 1u << PR_CAMARA;
    if (micrec_busy()) m |= 1u << PR_MICRO;
    struct scrcap_info si; scrcap_info_get(&si); if (si.state == SC_REC || si.state == SC_WAIT) m |= 1u << PR_PANTALLA;
    return m;
}
static int pal(const char *a, const char *w) { while (*w && *a == *w) { a++; w++; } return !*w && (*a == 0 || *a == ' '); }
int perm_cmd(const char *a, char *out, uint32_t max)
{
    uint32_t p = 0; if (max) out[0] = 0;
    while (a && *a == ' ') a++;
    if (a && *a && !pal(a, "estado")) {                              /* permisos <recurso> <quien> si|no */
        int r = -1, q = -1;
        for (int i = 0; i < PR_N; i++) if (pal(a, RN[i])) { r = i; a += soma_str_len(RN[i]); }
        while (a && *a == ' ') a++;
        for (int i = 0; i < PQ_N; i++) if (r >= 0 && pal(a, QN[i])) { q = i; a += soma_str_len(QN[i]); }
        while (a && *a == ' ') a++;
        if (r < 0 || q < 0 || !(pal(a, "si") || pal(a, "no"))) {
            soma_str_put(out, max, &p, "Uso: permisos [estado] | permisos <camara|microfono|pantalla|usuario|usb> <apps|agente|programas> si|no");
            return 1;
        }
        perm_pon(r, q, pal(a, "si"));
    }
    soma_str_put(out, max, &p, "Permisos (Ajustes > Privacidad):\n");
    for (int r = 0; r < PR_N; r++) {
        soma_str_put(out, max, &p, "  "); soma_str_put(out, max, &p, RN[r]); soma_str_put(out, max, &p, ":");
        for (int q = 0; q < PQ_N; q++) {
            if (r <= PR_PANTALLA && q == PQ_PROGRAMAS) continue;          /* los programas no llegan a la camara, el micro ni la pantalla */
            soma_str_put(out, max, &p, " "); soma_str_put(out, max, &p, QN[q]); soma_str_put(out, max, &p, perm_de(r, q) ? "=si" : "=NO");
        }
        soma_str_put(out, max, &p, "\n");
    }
    uint32_t u = perm_en_uso();
    soma_str_put(out, max, &p, "  en uso ahora: ");
    if (!u) soma_str_put(out, max, &p, "nada");
    for (int r = 0; r <= PR_PANTALLA; r++) if (u & (1u << r)) { soma_str_put(out, max, &p, RN[r]); soma_str_put(out, max, &p, " "); }
    soma_str_put(out, max, &p, "\n");
    return 1;
}
