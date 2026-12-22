/* SOMA_961_GALLETAS: la zona horaria para el JavaScript de las paginas. Date y Intl daban siempre la hora UTC. Las reglas son las de
 * src/core/zona.c (codigo puro), incluidas aqui con otro nombre para que valgan en el nucleo, en el proceso del navegador y en las pruebas. */
#define zona_n wjz_n
#define zona_i wjz_i
#define zona_busca wjz_busca
#define zona_desfase wjz_desfase
#define zona_verano wjz_verano
#define zona_dias wjz_dias
#define zona_civil wjz_civil
#define zona_dia_semana wjz_dia_semana
#define zona_texto_desfase wjz_texto_desfase
#include "../core/zona.c"
#include "web_js_i.h"

static int s_zona; static int16_t s_manual;                           /* indice en ZONAS (0 = UTC) o ZONA_MANUAL */
void wjs_zona_pon(int i, int manual) { if (i == ZONA_MANUAL || wjz_i(i)) { s_zona = i; s_manual = (int16_t)manual; } }
static int64_t minutos(int64_t ms) { return ms >= 0 ? ms / 60000 : -((-ms + 59999) / 60000); }
/* ms que hay que sumar a UTC en ese instante. id = "Europe/Madrid" u otra (0 = la de SOMA); *bien = 0 si no se conoce */
int64_t js_zona_ms(int64_t utc, const char *id, int *bien)
{
    int z = s_zona; int16_t m = s_manual;
    if (bien) *bien = 1;
    if (id && *id) {
        z = -1; for (int i = 0; i < wjz_n(); i++) if (wu_strieq(wjz_i(i)->id, id)) z = i;
        if (z < 0) {
            static const struct { const char *a, *b; } OTRAS[] = { { "Etc/UTC", "UTC" }, { "GMT", "UTC" }, { "Etc/GMT", "UTC" }, { "Asia/Calcutta", "Asia/Kolkata" }, { "Europe/Amsterdam", "Europe/Berlin" }, { "Europe/Brussels", "Europe/Paris" }, { "Europe/Vienna", "Europe/Berlin" },
                { "Europe/Zurich", "Europe/Berlin" }, { "Europe/Stockholm", "Europe/Berlin" }, { "Europe/Warsaw", "Europe/Berlin" }, { "Europe/Prague", "Europe/Berlin" }, { "Europe/Copenhagen", "Europe/Berlin" }, { "Europe/Oslo", "Europe/Berlin" }, { "Europe/Budapest", "Europe/Berlin" }, { "Europe/Kiev", "Europe/Helsinki" }, { "Europe/Kyiv", "Europe/Helsinki" },
                { "Asia/Hong_Kong", "Asia/Shanghai" }, { "Asia/Taipei", "Asia/Shanghai" }, { "America/Toronto", "America/New_York" }, { "America/Vancouver", "America/Los_Angeles" }, { "US/Pacific", "America/Los_Angeles" }, { "US/Eastern", "America/New_York" }, { "Australia/Melbourne", "Australia/Sydney" }, { "America/Buenos_Aires", "America/Argentina/Buenos_Aires" }, { 0, 0 } };
            for (int k = 0; OTRAS[k].a && z < 0; k++) if (wu_strieq(OTRAS[k].a, id)) for (int i = 0; i < wjz_n(); i++) if (wu_streq(wjz_i(i)->id, OTRAS[k].b)) z = i;
        }
        if (z < 0 && (id[0] == '+' || id[0] == '-') && wu_isdigit(id[1])) { int h = wu_atoi(id + 1), mi = id[2] && id[3] == ':' ? wu_atoi(id + 4) : 0; z = ZONA_MANUAL; m = (int16_t)((h * 60 + mi) * (id[0] == '-' ? -1 : 1)); }
        if (z == -1) { if (bien) *bien = 0; return 0; }
    }
    return (int64_t)wjz_desfase(z, m, minutos(utc)) * 60000;
}
/* de una hora local a UTC: en la hora que se repite al acabar el verano, la primera; en la que no existe, la de despues (como la norma) */
int64_t js_zona_a_utc(int64_t local)
{
    int64_t a = js_zona_ms(local - 86400000, 0, 0), b = js_zona_ms(local + 86400000, 0, 0);
    if (a == b) return local - a;
    if (js_zona_ms(local - a, 0, 0) == a) return local - a;
    if (js_zona_ms(local - b, 0, 0) == b) return local - b;
    return local - a;
}
const char *js_zona_id(void)
{
    static char t[24]; if (s_zona != ZONA_MANUAL) return wjz_i(s_zona)->id;
    int m = s_manual, k = 0, a = m < 0 ? -m : m; t[k++] = m < 0 ? '-' : '+'; t[k++] = (char)('0' + a / 600); t[k++] = (char)('0' + a / 60 % 10); t[k++] = ':'; t[k++] = (char)('0' + a % 60 / 10); t[k++] = (char)('0' + a % 10); t[k] = 0; return t;
}
