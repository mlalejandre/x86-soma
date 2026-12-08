/* SOMA_587_HORA_RED: la hora por la red. Ver hora_red.h. */
#include <stdint.h>
#include "hora_red.h"
#include "hora.h"
#include "thread.h"
#include "idt.h"
#include "console.h"
#include "fs.h"
#include "../apps/web_net.h"

extern uint64_t (*tls13_unix_time)(void);

/* servidores grandes con respuestas minimas; ninguno recibe nada del equipo salvo la peticion (sin cookies ni cabeceras propias) */
static const char *const g_fuentes[HORA_RED_FUENTES] = {
    "https://www.google.com/generate_204",
    "https://www.cloudflare.com/cdn-cgi/trace",
    "https://www.apple.com/library/test/success.html",
};

static int strncmp_(const char *a, const char *b, uint32_t n) { for (uint32_t i = 0; i < n; i++) { if (a[i] != b[i]) return 1; if (!a[i]) return 0; } return 0; }

/* los servidores se pueden cambiar en /etc/hora.conf: "fuentes=https://a/ https://b/" (solo https; hasta tres; p. ej. los de una
 * empresa). Se lee en cada sincronizacion. */
static int fuentes(char *buf, uint32_t cap, const char **u)
{
    int n = 0; buf[0] = 0;
    int l = vfs_read("/etc/hora.conf", buf, cap - 1);
    if (l > 0) {
        buf[l] = 0;
        for (char *q = buf; *q; ) {
            char *e = q; while (*e && *e != '\n') e++;
            char c = *e; *e = 0;
            if (q[0] == 'f' && !strncmp_(q, "fuentes=", 8)) {
                char *x = q + 8;
                while (*x && n < HORA_RED_FUENTES) {
                    while (*x == ' ' || *x == '\r' || *x == '\t') x++;
                    if (!*x) break;
                    char *y = x; while (*y && *y != ' ' && *y != '\r' && *y != '\t') y++;
                    char t = *y; *y = 0;
                    if (!strncmp_(x, "https://", 8) && y - x > 8) u[n++] = x;          /* sin TLS no hay hora fiable */
                    if (!t) break;
                    x = y + 1;
                }
                if (n) return n;
            }
            if (!c) break;
            q = e + 1;
        }
    }
    for (n = 0; n < HORA_RED_FUENTES; n++) u[n] = g_fuentes[n];
    return n;
}

static volatile int g_ocupado, g_fiable, g_ahora;
static int64_t      g_ultima;               /* hora UTC de la ultima sincronizacion buena (0 = ninguna) */
static int32_t      g_corr;                 /* segundos que se corrigieron entonces */

static void put(char *o, uint32_t cap, uint32_t *p, const char *s) { while (*s && *p + 1 < cap) o[(*p)++] = *s++; if (cap) o[*p < cap ? *p : cap - 1] = 0; }
static void putn(char *o, uint32_t cap, uint32_t *p, int64_t v)
{
    char b[24]; int n = 0; if (v < 0) { put(o, cap, p, "-"); v = -v; }
    do { b[n++] = (char)('0' + v % 10); v /= 10; } while (v && n < 23);
    while (n) { char c[2] = { b[--n], 0 }; put(o, cap, p, c); }
}

static uint64_t unix_fiable(void) { return (uint64_t)hora_utc_seg(); }

/* una fuente: ms que hay que sumar al reloj del sistema (uptime) para tener UTC en ms; 0 si falla */
static int64_t pide(const char *url)
{
    struct wn_req rq; struct wn_resp rs;
    uint8_t *z = (uint8_t *)&rq; for (uint32_t i = 0; i < sizeof rq; i++) z[i] = 0;
    rq.url = url; rq.timeout_ms = 8000; rq.max_body = 64u << 10; rq.no_redirect = 1; rq.no_cookies = 1;
    rq.direct = 1;                          /* TLS propio y certificado verificado, tambien en QEMU (nunca la pasarela del anfitrion) */
    rq.sin_fechas = 1;                      /* la cadena se comprueba entera salvo la caducidad */
    uint64_t t0 = timer_get_uptime_ms();
    int r = wn_fetch_isolated(&rq, &rs);
    uint64_t t1 = timer_get_uptime_ms();
    int64_t f = r == 0 ? rs.fecha : 0;
    wn_free_isolated(&rs);
    if (f < HORA_RED_MIN_SEG || t1 - t0 > 20000u) return 0;
    /* Date se escribe hacia la mitad del viaje y va truncada al segundo: +500 ms de media */
    return f * 1000 + (int64_t)((t1 - t0) / 2u) + 500 - (int64_t)t1;
}

int hora_red_sincroniza(char *msg, uint32_t cap)
{
    uint32_t p = 0; if (cap) msg[0] = 0;
    if (__atomic_exchange_n(&g_ocupado, 1, __ATOMIC_ACQUIRE)) { put(msg, cap, &p, "ya se esta sincronizando"); return -2; }
    static char cbuf[448]; const char *u[HORA_RED_FUENTES];              /* g_ocupado protege cbuf */
    int nf = fuentes(cbuf, sizeof cbuf, u);
    int64_t d[HORA_RED_FUENTES]; int ok = 0;
    for (int i = 0; i < nf; i++) { d[i] = pide(u[i]); if (d[i]) ok++; }
    int64_t r = 0; int n = hora_red_decide(d, nf, &r);
    int ret = -1;
    if (!n) {
        if (!ok) put(msg, cap, &p, "sin respuesta de los servidores de hora (sin red?)");
        else if (ok == 1) put(msg, cap, &p, "solo respondio un servidor (hacen falta dos que coincidan): no se toca el reloj");
        else { put(msg, cap, &p, "los servidores no coinciden ("); putn(msg, cap, &p, ok); put(msg, cap, &p, " respondieron): no se toca el reloj"); }
    } else {
        int64_t nueva = (r + (int64_t)timer_get_uptime_ms() + 500) / 1000, vieja = hora_utc_seg(), dif = nueva - vieja;
        if (dif > 1 || dif < -1) hora_pon_utc(nueva);
        g_ultima = nueva; g_corr = (int32_t)(dif > 2000000000 ? 2000000000 : dif < -2000000000 ? -2000000000 : dif);
        if (!g_fiable) { g_fiable = 1; tls13_unix_time = unix_fiable; }   /* desde ahora tambien se comprueba la caducidad */
        put(msg, cap, &p, "hora comprobada con "); putn(msg, cap, &p, n); put(msg, cap, &p, " servidores; ");
        if (dif > 1 || dif < -1) { put(msg, cap, &p, "el reloj se corrigio "); putn(msg, cap, &p, dif); put(msg, cap, &p, " s"); }
        else put(msg, cap, &p, "el reloj ya estaba en hora");
        ret = 0;
    }
    __atomic_store_n(&g_ocupado, 0, __ATOMIC_RELEASE);
    return ret;
}

int hora_red_fiable(void) { return g_fiable; }

/* espera ms en trozos de un minuto: "hora red si" o "hora red" despiertan antes */
static void espera(uint64_t ms)
{
    while (ms && !g_ahora) { uint32_t t = ms > 60000u ? 60000u : (uint32_t)ms; thread_sleep_aviso(t, &g_ahora); ms -= t; }
}
static void hilo(void *arg)
{
    (void)arg;
    static const uint32_t reintento_min[] = { 2, 5, 15, 30, 60 };
    uint32_t fallos = 0;
    espera(20000);                          /* que la red tenga tiempo de pedir direccion */
    for (;;) {
        g_ahora = 0;
        if (!hora_red_activa()) { espera(12ull * 3600 * 1000); continue; }
        char m[128];
        if (hora_red_sincroniza(m, sizeof m) == 0) {
            fallos = 0; kprint("HORA: "); kprint(m); kprint("\n");
            espera(12ull * 3600 * 1000);
        } else {
            uint32_t k = fallos < 4 ? fallos : 4; fallos++;
            espera((uint64_t)reintento_min[k] * 60000u);
        }
    }
}
void hora_red_inicia(void) { thread_create("horared", hilo, 0); }

int hora_red_cmd(const char *a, char *o, uint32_t cap)
{
    uint32_t p = 0; if (cap) o[0] = 0;
    while (*a == ' ') a++;
    if (a[0] == 's' && a[1] == 'i' && (a[2] == 0 || a[2] == ' ')) {
        hora_pon_red(1); g_ahora = 1;
        put(o, cap, &p, "hora por la red: activada (se sincroniza ahora y cada 12 horas)\n"); return 1;
    }
    if (a[0] == 'n' && a[1] == 'o' && (a[2] == 0 || a[2] == ' ')) {
        hora_pon_red(0);
        put(o, cap, &p, "hora por la red: desactivada (el reloj solo cambia a mano o con el del equipo)\n"); return 1;
    }
    if (*a) { put(o, cap, &p, "uso: hora red        sincroniza ahora y dice como fue\n     hora red si|no   activa o apaga la sincronizacion automatica\n"); return 1; }
    char m[128]; int r = hora_red_sincroniza(m, sizeof m);
    put(o, cap, &p, r == 0 ? "hora red: " : "hora red: fallo: "); put(o, cap, &p, m); put(o, cap, &p, "\n");
    put(o, cap, &p, hora_red_activa() ? "sincronizacion automatica: activada" : "sincronizacion automatica: desactivada (hora red si)");
    put(o, cap, &p, g_fiable ? "; caducidad de certificados: se comprueba\n" : "; caducidad de certificados: aun sin comprobar (hora no confirmada)\n");
    return 1;
}
