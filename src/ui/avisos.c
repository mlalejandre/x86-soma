/* SOMA_609_AVISOS: centro de avisos (ver avisos.h) */
#include "avisos.h"
#include "fs.h"
#include "hora.h"
#include "idt.h"
#include "rtc.h"

static struct aviso g_av[AVISOS_MAX];
static uint32_t g_ini, g_n, g_sin_leer, g_firma;
static int g_nm = -1;
void gui_despierta(void);                                     /* la barra cambia: que el escritorio no siga dormido */                                         /* no molestar: -1 = aun no se ha leido del disco */

static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static int igual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static void put(char *o, uint32_t cap, uint32_t *p, const char *s) { if (!cap) return; uint32_t q = *p; if (q >= cap) { o[cap - 1] = 0; return; } while (s && *s && q + 1 < cap) o[q++] = *s++; o[q] = 0; *p = q; }   /* SOMA_642_GCC15 */
static void put2(char *o, uint32_t cap, uint32_t *p, uint32_t v) { char t[3] = { (char)('0' + v / 10 % 10), (char)('0' + v % 10), 0 }; put(o, cap, p, t); }
static void putn(char *o, uint32_t cap, uint32_t *p, uint32_t v) { char t[12]; int i = 11; t[i] = 0; if (!v) t[--i] = '0'; while (v) { t[--i] = (char)('0' + v % 10); v /= 10; } put(o, cap, p, t + i); }

int avisos_no_molestar(void)
{
    if (g_nm < 0) {
        char b[32]; int n = vfs_read("/etc/avisos.conf", b, sizeof b - 1);
        g_nm = 0;
        if (n > 0) { b[n] = 0; for (int i = 0; i + 13 <= n; i++) { const char *k = "nomolestar=si"; int ok = 1; for (int j = 0; j < 13; j++) if (b[i + j] != k[j]) ok = 0; if (ok) g_nm = 1; } }
    }
    return g_nm;
}
void avisos_pon_no_molestar(int si)
{
    g_nm = si ? 1 : 0; g_firma++; gui_despierta();
    (void)vfs_write("/etc/avisos.conf", si ? "nomolestar=si\n" : "nomolestar=no\n", 14);
}

int avisos_registra(const char *txt, int urgente)
{
    if (!txt || !txt[0]) return 1;
    struct rtc_time t; hora_local(&t);
    if (g_n) {                                                /* el mismo que el ultimo, seguido: se cuenta, no se repite */
        struct aviso *u = &g_av[(g_ini + g_n - 1) % AVISOS_MAX];
        if (igual(u->txt, txt) && timer_get_uptime_ms() - u->ms < 60000) {
            u->veces++; u->ms = timer_get_uptime_ms(); u->hora = t.hour; u->min = t.min; g_sin_leer++; g_firma++; gui_despierta();
            return urgente || !avisos_no_molestar();
        }
    }
    if (g_n == AVISOS_MAX) { g_ini = (g_ini + 1) % AVISOS_MAX; g_n--; }
    struct aviso *a = &g_av[(g_ini + g_n) % AVISOS_MAX];
    uint32_t k = 0; while (txt[k] && k + 1 < AVISO_TXT) { a->txt[k] = txt[k]; k++; }
    a->txt[k] = 0;
    for (uint32_t i = 0; a->txt[i]; i++) if ((uint8_t)a->txt[i] < 32) a->txt[i] = ' ';
    a->hora = t.hour; a->min = t.min; a->urgente = (uint8_t)(urgente ? 1 : 0); a->veces = 1; a->ms = timer_get_uptime_ms();
    g_n++; g_sin_leer++; g_firma++; gui_despierta();
    return urgente || !avisos_no_molestar();
}
uint32_t avisos_n(void) { return g_n; }
const struct aviso *avisos_i(uint32_t i) { return i < g_n ? &g_av[(g_ini + g_n - 1 - i) % AVISOS_MAX] : 0; }
uint32_t avisos_sin_leer(void) { return g_sin_leer > g_n * 99 ? g_n : g_sin_leer; }
void avisos_leidos(void) { if (g_sin_leer) { g_sin_leer = 0; g_firma++; } }
void avisos_borra(void) { g_n = 0; g_ini = 0; g_sin_leer = 0; g_firma++; gui_despierta(); }
uint32_t avisos_firma(void) { return g_firma * 3u + (uint32_t)avisos_no_molestar(); }

int avisos_cmd(const char *a, char *o, uint32_t cap)
{
    uint32_t p = 0; if (cap) o[0] = 0;
    while (a && *a == ' ') a++;
    if (!a) a = "";
    if (a[0] == 'n' && a[1] == 'u') {                         /* nuevo <texto>: un aviso (programas, scripts y el agente) */
        a += 5; while (*a == ' ') a++;
        if (!*a) { put(o, cap, &p, "uso: avisos nuevo <texto>\n"); return 1; }
        void clip_toast_ms(const char *msg, uint32_t ms);
        clip_toast_ms(a, 5000);
        put(o, cap, &p, "avisos: aviso puesto\n"); return 1;
    }
    if (a[0] == 'b') { avisos_borra(); put(o, cap, &p, "avisos: historial vacio\n"); return 1; }
    if (a[0] == 'n') {                                        /* nomolestar si|no */
        const char *v = a; while (*v && *v != ' ') v++;
        while (*v == ' ') v++;
        if (*v == 's' || *v == 'n') avisos_pon_no_molestar(*v == 's');
        put(o, cap, &p, avisos_no_molestar() ? "no molestar: activado (los avisos se guardan sin ensenarse)\n" : "no molestar: desactivado\n");
        return 1;
    }
    if (*a && a[0] != 'l') { put(o, cap, &p, "uso: avisos [lista] | nuevo <texto> | borra | nomolestar si|no\n"); return 1; }
    put(o, cap, &p, "avisos: "); putn(o, cap, &p, g_n); put(o, cap, &p, ", sin leer "); putn(o, cap, &p, avisos_sin_leer());
    put(o, cap, &p, avisos_no_molestar() ? ", no molestar activado\n" : "\n");
    for (uint32_t i = 0; i < g_n; i++) {
        const struct aviso *v = avisos_i(i);
        put(o, cap, &p, "  "); put2(o, cap, &p, v->hora); put(o, cap, &p, ":"); put2(o, cap, &p, v->min); put(o, cap, &p, "  ");
        put(o, cap, &p, v->txt);
        if (v->veces > 1) { put(o, cap, &p, "  (x"); putn(o, cap, &p, v->veces); put(o, cap, &p, ")"); }
        put(o, cap, &p, v->urgente ? "  [urgente]\n" : "\n");
    }
    (void)sl;
    return 1;
}
