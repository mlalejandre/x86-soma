/* SOMA_1062_OBS_NUCLEO: el nucleo de calculo del Observatorio. Ver obs_nucleo.h.
 *
 * Por cada emisor:
 *   - un filtro de Kalman de una dimension sobre la intensidad: quita el ruido de cada medida sin retrasar un cambio de verdad,
 *     y lleva su propia incertidumbre (crece mientras el emisor calla);
 *   - la distancia con el modelo de propagacion de siempre, d = 1 m x 10^((P0 - P) / (10 n)), y su anillo: la que saldria con la
 *     senal un poco mas fuerte y un poco mas debil (la sombra de los obstaculos mas la incertidumbre del filtro);
 *   - la tendencia (se acerca o se aleja) y avisos con histeresis, para que el ruido no dispare ninguno;
 *   - aparece, desaparece y vuelve.
 * Solo enteros: el nucleo de SOMA no tiene coma flotante. */
#include "obs_nucleo.h"

#define Q8(x) ((int32_t)((x) * 256))

static void pon0(void *p, uint32_t n) { uint8_t *b = (uint8_t *)p; while (n--) *b++ = 0; }
static int  id_igual(const uint8_t a[6], const uint8_t b[6]) { for (int i = 0; i < 6; i++) if (a[i] != b[i]) return 0; return 1; }
static int64_t div_suelo(int64_t a, int64_t b) { int64_t q = a / b; if ((a % b) && ((a < 0) != (b < 0))) q--; return q; }
static int32_t acota(int64_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : (int32_t)v; }
static uint32_t raiz(uint64_t v)
{
    uint64_t r = 0, b = (uint64_t)1 << 62;
    while (b > v) b >>= 2;
    while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; }
    return (uint32_t)r;
}

/* 2^(i/16) y 2^(i/256), en q16 */
static const uint32_t P2_A[16] = { 65536, 68438, 71468, 74632, 77936, 81386, 84990, 88752, 92682, 96785, 101070, 105545, 110218, 115098, 120194, 125515 };
static const uint32_t P2_B[16] = { 65536, 65714, 65892, 66071, 66250, 66429, 66609, 66790, 66971, 67153, 67335, 67517, 67700, 67884, 68068, 68252 };

/* 10^x con x en q16; el resultado, en milesimas, acotado a [OBS_DIST_MIN, OBS_DIST_MAX] */
static uint32_t diez_a_la(int64_t x_q16)
{
    if (x_q16 >  4 * 65536) return OBS_DIST_MAX;
    if (x_q16 < -2 * 65536) return OBS_DIST_MIN;
    int64_t y = div_suelo(x_q16 * 217706, 65536);                       /* por log2(10): ahora es una potencia de 2 */
    int64_t e = div_suelo(y, 65536);
    uint32_t f = (uint32_t)(y - e * 65536);                             /* 0..65535 */
    uint64_t m = P2_A[f >> 12];
    m = m * P2_B[(f >> 8) & 15] >> 16;
    m += m * (((f & 255) * 45426u) >> 16) >> 16;                        /* lo que queda: 1 + ln(2) r */
    m *= 1000;                                                          /* milesimas, q16 */
    if (e >= 0) m <<= e; else m >>= -e;                                 /* e en [-7, 13]: cabe de sobra */
    m = (m + 32768) >> 16;
    return m < OBS_DIST_MIN ? OBS_DIST_MIN : m > OBS_DIST_MAX ? OBS_DIST_MAX : (uint32_t)m;
}

uint32_t obs_distancia_mm(int32_t rssi_q8, int32_t p0_q8, int32_t n_q8)
{
    if (n_q8 < Q8(1)) n_q8 = Q8(1);
    if (n_q8 > Q8(8)) n_q8 = Q8(8);
    return diez_a_la(div_suelo(((int64_t)p0_q8 - rssi_q8) * 65536, (int64_t)10 * n_q8));
}

void obs_conf_defecto(struct obs_conf *c)
{
    c->p0_wifi24_q8 = Q8(-38); c->p0_wifi5_q8 = Q8(-44); c->p0_bt_q8 = Q8(-55); c->p0_le_q8 = Q8(-59);
    c->le_tx_a_p0_q8 = Q8(-59);
    c->n_q8 = Q8(3); c->sombra_q8 = Q8(5);
    c->ruido_medida_q8 = Q8(16); c->ruido_proceso_q8 = Q8(1) / 4;
    c->umbral_mov_q8 = Q8(8);
    c->perdido_wifi_ms = 60000; c->perdido_bt_ms = 60000;
    c->hist_ms = 4000;
    c->confirma = 2;
}

void obs_inicia(struct obs *o, uint64_t ahora_ms)
{
    pon0(o, sizeof *o);
    obs_conf_defecto(&o->conf);
    o->t0_ms = o->ahora_ms = ahora_ms;
    o->n_puntos = 1;                                                    /* el punto 0: donde este el equipo al empezar */
}

int obs_punto_pon(struct obs *o, int32_t x_mm, int32_t y_mm, int32_t z_mm, const char *nombre)
{
    for (uint32_t i = 0; i < o->n_puntos; i++)
        if (o->puntos[i].x_mm == x_mm && o->puntos[i].y_mm == y_mm && o->puntos[i].z_mm == z_mm) { o->punto = (uint8_t)i; return (int)i; }
    if (o->n_puntos >= OBS_MAX_PUNTOS) return -1;
    struct obs_punto *p = &o->puntos[o->n_puntos];
    p->x_mm = x_mm; p->y_mm = y_mm; p->z_mm = z_mm;
    uint32_t k = 0;
    if (nombre) for (; k + 1 < sizeof p->nombre && nombre[k]; k++) p->nombre[k] = nombre[k];
    p->nombre[k] = 0;
    o->punto = o->n_puntos;
    return (int)o->n_puntos++;
}

int obs_dir_bt_le(const uint8_t id[6], int aleatoria)
{
    if (!aleatoria) return OBS_D_PUBLICA;
    return (id[0] & 0xC0) == 0xC0 ? OBS_D_ALEATORIA_FIJA : OBS_D_ROTATORIA;
}
int obs_dir_wifi(const uint8_t id[6]) { return (id[0] & 0x02) ? OBS_D_ROTATORIA : OBS_D_PUBLICA; }

int obs_mismo_aparato(const uint8_t a[6], const uint8_t b[6])
{
    if (id_igual(a, b)) return 0;
    for (int i = 1; i < 5; i++) if (a[i] != b[i]) return 0;
    int d = (int)a[5] - (int)b[5]; if (d < 0) d = -d;
    if (d >= 16) return 0;
    if (a[0] == b[0]) return 1;
    return ((a[0] | b[0]) & 0x02) != 0;                                 /* el primer byte solo cambia en las redes inventadas por el router */
}

uint16_t obs_canal_a_mhz(uint32_t c)
{
    if (c >= 1 && c <= 13) return (uint16_t)(2407 + 5 * c);
    if (c == 14) return 2484;
    if (c >= 36 && c <= 177) return (uint16_t)(5000 + 5 * c);
    return 0;
}

static void evento(struct obs *o, uint64_t t, uint8_t tipo, uint32_t i, int32_t valor)
{
    if (o->ev_pon - o->ev_saca >= OBS_MAX_EVENTOS) { o->ev_saca++; o->ev_perdidos++; }
    struct obs_evento *e = &o->ev[o->ev_pon++ % OBS_MAX_EVENTOS];
    e->t_ms = t; e->tipo = tipo; e->emisor = (uint16_t)i; e->valor_q8 = valor;
}
int obs_evento_saca(struct obs *o, struct obs_evento *ev)
{
    if (o->ev_saca == o->ev_pon) return 0;
    *ev = o->ev[o->ev_saca++ % OBS_MAX_EVENTOS];
    return 1;
}

uint32_t obs_presentes(const struct obs *o)
{
    uint32_t k = 0;
    for (uint32_t i = 0; i < o->n; i++) if (o->e[i].estado == OBS_E_PRESENTE) k++;
    return k;
}

static void agrupa(struct obs *o)
{
    for (uint32_t i = 0; i < o->n; i++) {
        struct obs_emisor *a = &o->e[i];
        a->grupo = (uint16_t)i;
        if (a->estado == OBS_E_LIBRE || a->tipo != OBS_T_WIFI) continue;
        for (uint32_t j = 0; j < i; j++) {
            const struct obs_emisor *b = &o->e[j];
            if (b->estado != OBS_E_LIBRE && b->tipo == OBS_T_WIFI && obs_mismo_aparato(a->id, b->id)) { a->grupo = b->grupo; break; }
        }
    }
}

static int32_t p0_de(const struct obs *o, const struct obs_emisor *e)
{
    const struct obs_conf *c = &o->conf;
    if (e->tipo == OBS_T_WIFI) {                                        /* SOMA_1066_OBS_NOMBRES: si el router dice con que potencia emite (lo normal son 20 dBm), se usa */
        int32_t p = e->mhz >= 4000 ? c->p0_wifi5_q8 : c->p0_wifi24_q8;
        return e->tx != OBS_TX_NO ? p + (acota(e->tx, 0, 30) - 20) * 256 : p;
    }
    if (e->tipo == OBS_T_BT_LE) return e->tx != OBS_TX_NO ? (int32_t)e->tx * 256 + c->le_tx_a_p0_q8 : c->p0_le_q8;
    return c->p0_bt_q8;
}

static void distancias(const struct obs *o, struct obs_emisor *e)
{
    int32_t s = o->conf.sombra_q8 + (int32_t)raiz((uint64_t)(e->var_q8 > 0 ? e->var_q8 : 0) * 256);
    e->dist_mm    = obs_distancia_mm(e->rssi_q8, e->p0_q8, o->conf.n_q8);
    e->dist_lo_mm = obs_distancia_mm(e->rssi_q8 + s, e->p0_q8, o->conf.n_q8);
    e->dist_hi_mm = obs_distancia_mm(e->rssi_q8 - s, e->p0_q8, o->conf.n_q8);
}

int obs_calibra(struct obs *o, uint32_t i, uint32_t dist_mm)
{
    if (i >= o->n || o->e[i].estado == OBS_E_LIBRE || !o->e[i].n_medidas || dist_mm < OBS_DIST_MIN || dist_mm > OBS_DIST_MAX) return -1;
    struct obs_emisor *e = &o->e[i];
    /* P0 = P + 10 n log10(d): se busca por biseccion con la misma funcion que da la distancia, y asi cuadran exactas */
    int32_t lo = e->rssi_q8, hi = e->rssi_q8 + Q8(100);
    while (lo < hi) {
        int32_t m = lo + (hi - lo) / 2;
        if (obs_distancia_mm(e->rssi_q8, m, o->conf.n_q8) < dist_mm) lo = m + 1; else hi = m;
    }
    if (obs_distancia_mm(e->rssi_q8, lo, o->conf.n_q8) < dist_mm && dist_mm > OBS_DIST_MIN) return -1;
    e->p0_q8 = lo; e->calibrado = 1;
    distancias(o, e);
    return 0;
}

static struct obs_emisor *sitio(struct obs *o, uint32_t *idx)
{
    for (uint32_t i = 0; i < o->n; i++) if (o->e[i].estado == OBS_E_LIBRE) { *idx = i; return &o->e[i]; }
    if (o->n < OBS_MAX_EMISORES) { *idx = o->n; return &o->e[o->n++]; }
    /* lleno: el que lleva mas tiempo callado, primero entre los perdidos, luego entre los que no llegaron a confirmarse */
    int mejor = -1, clase = -1;
    for (uint32_t i = 0; i < o->n; i++) {
        int c = o->e[i].estado == OBS_E_PERDIDO ? 2 : o->e[i].estado == OBS_E_CANDIDATO ? 1 : 0;
        if (c > clase || (c == clase && o->e[i].ultima_ms < o->e[mejor].ultima_ms)) { clase = c; mejor = (int)i; }
    }
    o->reciclados++;
    *idx = (uint32_t)mejor;
    return &o->e[mejor];
}

static void copia_nombre(char *d, const char *s)
{
    uint32_t k = 0;
    for (; k + 1 < OBS_NOMBRE && s[k]; k++) { uint8_t c = (uint8_t)s[k]; d[k] = (c < 0x20 || c == 0x7F) ? '?' : (char)c; }
    d[k] = 0;
}

int obs_mide(struct obs *o, const struct obs_medida *m)
{
    int8_t r = m->rssi;
    if (m->rssi2 != OBS_SIN_DATO && m->rssi2 > r) r = m->rssi2;
    static const uint8_t cero[6] = { 0, 0, 0, 0, 0, 0 };
    if (m->tipo < OBS_T_WIFI || m->tipo > OBS_T_BT_LE || m->dir > OBS_D_NOMBRE || r < -120 || r > 20 || id_igual(m->id, cero)) {
        o->descartadas++; return -1;
    }
    o->medidas++;
    if (m->t_ms > o->ahora_ms) o->ahora_ms = m->t_ms;

    uint32_t i = 0; struct obs_emisor *e = 0;
    for (; i < o->n; i++) if (o->e[i].estado != OBS_E_LIBRE && o->e[i].tipo == m->tipo && id_igual(o->e[i].id, m->id)) { e = &o->e[i]; break; }
    int nuevo = !e;
    if (nuevo) {
        e = sitio(o, &i);
        pon0(e, sizeof *e);
        e->estado = OBS_E_CANDIDATO; e->tipo = m->tipo;
        for (int k = 0; k < 6; k++) e->id[k] = m->id[k];
        e->primera_ms = m->t_ms; e->tx = OBS_TX_NO; e->fab = OBS_FAB_NO; e->rumbo = -1;
        e->rssi_min = e->rssi_max = r;
        for (int k = 0; k < OBS_MAX_PUNTOS; k++) { o->rec_suma[i][k] = 0; o->rec_n[i][k] = 0; }
    }
    if (!o->sin_punto && o->rec_n[i][o->punto] < 0xFFFF) { o->rec_suma[i][o->punto] += r; o->rec_n[i][o->punto]++; }   /* SOMA_1066_OBS_RECORRIDO */
    const struct obs_conf *c = &o->conf;
    uint64_t dt = (!nuevo && m->t_ms > e->ultima_ms) ? m->t_ms - e->ultima_ms : 0;
    int med = r;                                                        /* SOMA_1066_OBS_NOMBRES: la mediana de las tres ultimas */
    if (nuevo || e->estado == OBS_E_PERDIDO || dt > 15000) e->u3n = 0;
    if (e->u3n >= 2) { int a = e->u3[0], b = e->u3[1], lo = a < b ? a : b, hi = a < b ? b : a; med = r < lo ? lo : r > hi ? hi : r; }
    e->u3[1] = e->u3[0]; e->u3[0] = r; if (e->u3n < 2) e->u3n++;
    int32_t z = (int32_t)med * 256;
    if (dt > 60000) dt = 60000;

    e->dir = m->dir;
    if (m->mhz) e->mhz = m->mhz;
    if (m->tx != OBS_TX_NO) e->tx = m->tx;
    if (m->extra) e->extra = m->extra;
    if (m->fab != OBS_FAB_NO) e->fab = m->fab;
    if (o->giro.activo) { if (nuevo) for (int k = 0; k < OBS_GIRO_S; k++) { o->giro.suma[i][k] = 0; o->giro.n[i][k] = 0; }
        if (o->giro.n[i][o->giro.sector] < 0xFFFF) { o->giro.suma[i][o->giro.sector] += r; o->giro.n[i][o->giro.sector]++; } }
    if (m->nombre[0]) copia_nombre(e->nombre, m->nombre);
    if (r < e->rssi_min) e->rssi_min = r;
    if (r > e->rssi_max) e->rssi_max = r;
    if (m->rssi2 != OBS_SIN_DATO) {
        int32_t d = ((int32_t)m->rssi - m->rssi2) * 256;
        e->dif_ant_q8 += (d - e->dif_ant_q8) / 8;
    }

    int vuelve = e->estado == OBS_E_PERDIDO;
    if (nuevo || vuelve) {                                              /* sin pasado que valga: se parte de esta medida */
        e->rssi_q8 = z; e->var_q8 = c->ruido_medida_q8; e->tend_q8 = 0; e->agit_q8 = 0; e->ref_q8 = z;
    } else {
        int32_t antes = e->rssi_q8;
        int64_t p = (int64_t)e->var_q8 + (int64_t)c->ruido_proceso_q8 * (int64_t)dt / 1000;
        int64_t k = p * 65536 / (p + c->ruido_medida_q8);              /* cuanto se cree a la medida nueva (q16) */
        int32_t resto = z - antes;
        e->rssi_q8 = antes + (int32_t)div_suelo((int64_t)resto * k + 32768, 65536);
        e->var_q8 = acota(p * (65536 - k) / 65536, 1, Q8(400));
        e->agit_q8 += (acota((int64_t)resto * resto / 256, 0, Q8(900)) - e->agit_q8) / 8;
        if (dt) {
            int32_t inst = acota((int64_t)(e->rssi_q8 - antes) * 60000 / (int64_t)dt, Q8(-120), Q8(120));
            e->tend_q8 += (inst - e->tend_q8) / 4;
        }
    }
    e->ultima_ms = m->t_ms; e->punto_ult = o->punto;
    e->n_medidas++;
    if (!e->calibrado) e->p0_q8 = p0_de(o, e);
    distancias(o, e);

    uint64_t ds64 = (m->t_ms > o->t0_ms ? m->t_ms - o->t0_ms : 0) / 100;
    uint32_t ds = ds64 > 0xFFFFFFFFu ? 0xFFFFFFFFu : (uint32_t)ds64;
    if (!e->h_n || ds - e->h_t_ds >= c->hist_ms / 100) {                /* un punto nuevo en la grafica; si no, se actualiza el ultimo */
        e->h_t_ds = ds;
        e->h_pos = (uint16_t)(e->h_n ? (e->h_pos + 1) % OBS_HIST : 0);
        if (e->h_n < OBS_HIST) e->h_n++;
    }
    struct obs_muestra *h = &e->hist[e->h_pos];                         /* h_pos: el punto mas reciente */
    h->t_ds = ds; h->filt_q8 = (int16_t)acota(e->rssi_q8, -32768, 32767); h->bruto = r; h->punto = o->punto;

    if (vuelve) { e->estado = OBS_E_PRESENTE; evento(o, m->t_ms, OBS_EV_VUELVE, i, e->rssi_q8); }
    else if (e->estado == OBS_E_CANDIDATO && e->n_medidas >= (c->confirma ? c->confirma : 1u)) {
        e->estado = OBS_E_PRESENTE; e->ref_q8 = e->rssi_q8;
        evento(o, m->t_ms, OBS_EV_APARECE, i, e->rssi_q8);
    } else if (e->estado == OBS_E_PRESENTE) {
        int32_t d = e->rssi_q8 - e->ref_q8;
        if (d >= c->umbral_mov_q8) { evento(o, m->t_ms, OBS_EV_SE_ACERCA, i, d); e->ref_q8 = e->rssi_q8; }
        else if (d <= -c->umbral_mov_q8) { evento(o, m->t_ms, OBS_EV_SE_ALEJA, i, d); e->ref_q8 = e->rssi_q8; }
    }
    if (nuevo) agrupa(o);
    return (int)i;
}

void obs_tic(struct obs *o, uint64_t ahora_ms)
{
    if (ahora_ms > o->ahora_ms) o->ahora_ms = ahora_ms;
    for (uint32_t i = 0; i < o->n; i++) {
        struct obs_emisor *e = &o->e[i];
        if (e->estado != OBS_E_PRESENTE && e->estado != OBS_E_CANDIDATO) continue;
        uint32_t limite = e->tipo == OBS_T_WIFI ? o->conf.perdido_wifi_ms : o->conf.perdido_bt_ms;
        if (o->ahora_ms <= e->ultima_ms || o->ahora_ms - e->ultima_ms <= limite) continue;
        if (e->estado == OBS_E_CANDIDATO) { e->estado = OBS_E_LIBRE; continue; }   /* se oyo una vez y nada mas: no era nadie */
        e->estado = OBS_E_PERDIDO;
        evento(o, e->ultima_ms, OBS_EV_DESAPARECE, i, e->rssi_q8);            /* la hora: cuando se le oyo por ultima vez */
    }
}

/* ---------------------------------------------------------------- la grabacion */
static int pon_c(char *o, uint32_t cap, uint32_t *p, char c) { if (*p + 1 >= cap) return 0; o[(*p)++] = c; return 1; }
static int pon_u(char *o, uint32_t cap, uint32_t *p, uint64_t v)
{
    char t[20]; int n = 0;
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (n) if (!pon_c(o, cap, p, t[--n])) return 0;
    return 1;
}
static int pon_i(char *o, uint32_t cap, uint32_t *p, int32_t v)
{
    if (v < 0) { if (!pon_c(o, cap, p, '-')) return 0; return pon_u(o, cap, p, (uint64_t)(-(int64_t)v)); }
    return pon_u(o, cap, p, (uint64_t)v);
}

uint32_t obs_traza_pon(const struct obs_medida *m, char *o, uint32_t cap)
{
    static const char hex[] = "0123456789abcdef";
    uint32_t p = 0; int ok = cap > 0;
    char t = m->tipo == OBS_T_WIFI ? 'W' : m->tipo == OBS_T_BT_CLASICO ? 'C' : m->tipo == OBS_T_BT_LE ? 'L' : 0;
    char d = m->dir == OBS_D_PUBLICA ? 'p' : m->dir == OBS_D_ALEATORIA_FIJA ? 'f' : m->dir == OBS_D_ROTATORIA ? 'r' : m->dir == OBS_D_NOMBRE ? 'n' : 0;
    if (!ok || !t || !d) return 0;
    ok = ok && pon_c(o, cap, &p, 'M') && pon_c(o, cap, &p, ' ') && pon_u(o, cap, &p, m->t_ms) && pon_c(o, cap, &p, ' ') && pon_c(o, cap, &p, t) && pon_c(o, cap, &p, ' ');
    for (int i = 0; ok && i < 6; i++) {
        ok = pon_c(o, cap, &p, hex[m->id[i] >> 4]) && pon_c(o, cap, &p, hex[m->id[i] & 15]);
        if (ok && i < 5) ok = pon_c(o, cap, &p, ':');
    }
    ok = ok && pon_c(o, cap, &p, ' ') && pon_c(o, cap, &p, d)
            && pon_c(o, cap, &p, ' ') && pon_i(o, cap, &p, m->rssi) && pon_c(o, cap, &p, ' ') && pon_i(o, cap, &p, m->rssi2)
            && pon_c(o, cap, &p, ' ') && pon_i(o, cap, &p, m->tx) && pon_c(o, cap, &p, ' ') && pon_u(o, cap, &p, m->mhz)
            && pon_c(o, cap, &p, ' ') && pon_u(o, cap, &p, m->extra) && pon_c(o, cap, &p, ' ') && pon_u(o, cap, &p, m->fab) && pon_c(o, cap, &p, ' ');
    for (uint32_t k = 0; ok && k + 1 < OBS_NOMBRE && m->nombre[k]; k++) {
        uint8_t c = (uint8_t)m->nombre[k];
        ok = pon_c(o, cap, &p, (c < 0x20 || c == 0x7F) ? '?' : (char)c);
    }
    ok = ok && pon_c(o, cap, &p, '\n');
    if (!ok) { o[0] = 0; return 0; }
    o[p] = 0;
    return p;
}

struct lector { const char *s; uint32_t n, p; };
static int lee_c(struct lector *l, char c) { if (l->p < l->n && l->s[l->p] == c) { l->p++; return 1; } return 0; }
static int lee_u(struct lector *l, uint64_t max, uint64_t *v)
{
    uint64_t x = 0; uint32_t d = 0;
    while (l->p < l->n && l->s[l->p] >= '0' && l->s[l->p] <= '9') {
        if (++d > 19) return 0;
        x = x * 10 + (uint64_t)(l->s[l->p++] - '0');
        if (x > max) return 0;
    }
    if (!d) return 0;
    *v = x; return 1;
}
static int lee_i(struct lector *l, int32_t lo, int32_t hi, int32_t *v)
{
    int neg = lee_c(l, '-'); uint64_t u;
    if (!lee_u(l, 100000, &u)) return 0;
    int32_t x = neg ? -(int32_t)u : (int32_t)u;
    if (x < lo || x > hi) return 0;
    *v = x; return 1;
}
static int lee_hex(struct lector *l, uint8_t *b)
{
    uint8_t x = 0;
    for (int k = 0; k < 2; k++) {
        if (l->p >= l->n) return 0;
        char c = l->s[l->p++];
        uint8_t d = (c >= '0' && c <= '9') ? (uint8_t)(c - '0') : (c >= 'a' && c <= 'f') ? (uint8_t)(c - 'a' + 10) : (c >= 'A' && c <= 'F') ? (uint8_t)(c - 'A' + 10) : 255;
        if (d == 255) return 0;
        x = (uint8_t)(x << 4 | d);
    }
    *b = x; return 1;
}

int obs_traza_lee(const char *s, uint32_t n, struct obs_medida *m)
{
    struct lector l = { s, n, 0 };
    uint64_t u; int32_t v;
    pon0(m, sizeof *m);
    if (!lee_c(&l, 'M') || !lee_c(&l, ' ') || !lee_u(&l, (uint64_t)1 << 62, &u) || !lee_c(&l, ' ')) return 0;
    m->t_ms = u;
    if (l.p >= l.n) return 0;
    char t = l.s[l.p++];
    m->tipo = t == 'W' ? OBS_T_WIFI : t == 'C' ? OBS_T_BT_CLASICO : t == 'L' ? OBS_T_BT_LE : 0;
    if (!m->tipo || !lee_c(&l, ' ')) return 0;
    for (int i = 0; i < 6; i++) { if (!lee_hex(&l, &m->id[i])) return 0; if (i < 5 && !lee_c(&l, ':')) return 0; }
    if (!lee_c(&l, ' ') || l.p >= l.n) return 0;
    char d = l.s[l.p++];
    if (d == 'p') m->dir = OBS_D_PUBLICA; else if (d == 'f') m->dir = OBS_D_ALEATORIA_FIJA; else if (d == 'r') m->dir = OBS_D_ROTATORIA; else if (d == 'n') m->dir = OBS_D_NOMBRE; else return 0;
    if (!lee_c(&l, ' ') || !lee_i(&l, -128, 127, &v)) return 0;
    m->rssi = (int8_t)v;
    if (!lee_c(&l, ' ') || !lee_i(&l, -128, 127, &v)) return 0;
    m->rssi2 = (int8_t)v;
    if (!lee_c(&l, ' ') || !lee_i(&l, -128, 127, &v)) return 0;
    m->tx = (int8_t)v;
    if (!lee_c(&l, ' ') || !lee_u(&l, 65535, &u)) return 0;
    m->mhz = (uint16_t)u;
    if (!lee_c(&l, ' ') || !lee_u(&l, 65535, &u)) return 0;
    m->extra = (uint16_t)u;
    if (!lee_c(&l, ' ') || !lee_u(&l, 65535, &u)) return 0;
    m->fab = (uint16_t)u;
    if (l.p < l.n && l.s[l.p] != '\n') {                                /* el nombre: lo que quede de la linea */
        if (!lee_c(&l, ' ')) return 0;
        uint32_t k = 0;
        while (l.p < l.n && l.s[l.p] != '\n') {
            uint8_t c = (uint8_t)l.s[l.p++];
            if (k + 1 >= OBS_NOMBRE) return 0;
            m->nombre[k++] = (c < 0x20 || c == 0x7F) ? '?' : (char)c;
        }
        m->nombre[k] = 0;
    }
    return 1;
}

/* ---------------------------------------------------------------- la agenda y el diario */
static char letra_tipo(uint8_t t) { return t == OBS_T_WIFI ? 'W' : t == OBS_T_BT_CLASICO ? 'C' : t == OBS_T_BT_LE ? 'L' : 0; }
static uint8_t tipo_letra(char c) { return c == 'W' ? OBS_T_WIFI : c == 'C' ? OBS_T_BT_CLASICO : c == 'L' ? OBS_T_BT_LE : 0; }
static int pon_id(char *o, uint32_t cap, uint32_t *p, const uint8_t id[6])
{
    static const char hex[] = "0123456789abcdef";
    for (int i = 0; i < 6; i++) {
        if (!pon_c(o, cap, p, hex[id[i] >> 4]) || !pon_c(o, cap, p, hex[id[i] & 15])) return 0;
        if (i < 5 && !pon_c(o, cap, p, ':')) return 0;
    }
    return 1;
}
static int lee_id(struct lector *l, uint8_t id[6])
{
    for (int i = 0; i < 6; i++) { if (!lee_hex(l, &id[i])) return 0; if (i < 5 && !lee_c(l, ':')) return 0; }
    return 1;
}
static int ag_indice(const struct obs_agenda *a, uint8_t tipo, const uint8_t id[6])
{
    for (uint32_t i = 0; i < a->n && i < OBS_AG_MAX; i++) if (a->c[i].tipo == tipo && id_igual(a->c[i].id, id)) return (int)i;
    return -1;
}
const char *obs_ag_busca(const struct obs_agenda *a, uint8_t tipo, const uint8_t id[6])
{
    int i = ag_indice(a, tipo, id);
    return i < 0 ? 0 : a->c[i].etiqueta;
}
int obs_ag_pon(struct obs_agenda *a, uint8_t tipo, const uint8_t id[6], const char *etiqueta)
{
    static const uint8_t cero[6] = { 0, 0, 0, 0, 0, 0 };
    if (!letra_tipo(tipo) || id_igual(id, cero)) return -1;
    if (a->n > OBS_AG_MAX) a->n = OBS_AG_MAX;
    while (etiqueta && *etiqueta == ' ') etiqueta++;
    int i = ag_indice(a, tipo, id);
    if (!etiqueta || !etiqueta[0]) {                                    /* quitar: el ultimo ocupa su sitio */
        if (i >= 0) a->c[i] = a->c[--a->n];
        return 0;
    }
    if (i < 0) { if (a->n >= OBS_AG_MAX) return -1; i = (int)a->n++; }
    struct obs_conocido *c = &a->c[i];
    c->tipo = tipo; for (int k = 0; k < 6; k++) c->id[k] = id[k];
    uint32_t k = 0;
    for (; k + 1 < OBS_ETIQUETA && etiqueta[k]; k++) { uint8_t ch = (uint8_t)etiqueta[k]; c->etiqueta[k] = (ch < 0x20 || ch == 0x7F) ? ' ' : (char)ch; }
    while (k && (c->etiqueta[k - 1] == ' ' || ((uint8_t)c->etiqueta[k - 1] & 0xC0) == 0x80 || (uint8_t)c->etiqueta[k - 1] >= 0xC0)) {
        if (c->etiqueta[k - 1] == ' ') { k--; continue; }
        /* un caracter UTF-8 cortado por el limite: se quita entero */
        uint32_t ini = k - 1; while (ini && ((uint8_t)c->etiqueta[ini] & 0xC0) == 0x80) ini--;
        uint8_t cab = (uint8_t)c->etiqueta[ini]; uint32_t largo = cab >= 0xF0 ? 4 : cab >= 0xE0 ? 3 : cab >= 0xC0 ? 2 : 1;
        if (ini + largo == k) break;
        k = ini;
    }
    for (uint32_t z = k; z < OBS_ETIQUETA; z++) c->etiqueta[z] = 0;
    if (!k) { a->c[i] = a->c[--a->n]; return -1; }
    return 0;
}
uint32_t obs_ag_guarda(const struct obs_agenda *a, char *o, uint32_t cap)
{
    uint32_t p = 0; int ok = cap > 0;
    for (uint32_t i = 0; ok && i < a->n && i < OBS_AG_MAX; i++) {
        const struct obs_conocido *c = &a->c[i];
        ok = pon_c(o, cap, &p, 'C') && pon_c(o, cap, &p, ' ') && pon_c(o, cap, &p, letra_tipo(c->tipo)) && pon_c(o, cap, &p, ' ') && pon_id(o, cap, &p, c->id) && pon_c(o, cap, &p, ' ');
        for (uint32_t k = 0; ok && k + 1 < OBS_ETIQUETA && c->etiqueta[k]; k++) ok = pon_c(o, cap, &p, c->etiqueta[k]);
        ok = ok && pon_c(o, cap, &p, '\n');
    }
    if (!ok) { if (cap) o[0] = 0; return 0; }
    o[p] = 0;
    return p;
}
uint32_t obs_ag_lee(struct obs_agenda *a, const char *s, uint32_t n)
{
    uint32_t p = 0, hechas = 0;
    while (p < n) {
        uint32_t fin = p; while (fin < n && s[fin] != '\n') fin++;
        struct lector l = { s + p, fin - p, 0 };
        uint8_t id[6]; char et[OBS_ETIQUETA]; uint8_t tipo = 0;
        if (lee_c(&l, 'C') && lee_c(&l, ' ') && l.p < l.n && (tipo = tipo_letra(l.s[l.p++])) && lee_c(&l, ' ') && lee_id(&l, id) && lee_c(&l, ' ') && l.n - l.p < OBS_ETIQUETA) {
            uint32_t k = 0; while (l.p < l.n) et[k++] = l.s[l.p++];
            et[k] = 0;
            if (k && obs_ag_pon(a, tipo, id, et) == 0) hechas++;
        }
        p = fin + 1;
    }
    return hechas;
}

static const char EV_LETRA[] = { 0, 'A', 'D', 'V', '+', '-', 'I', 'P', 'R', 'M' };
static int ev_solo(uint8_t ev) { return ev == OBS_EV_EMPIEZA || ev == OBS_EV_PARA; }   /* sin emisor */
uint32_t obs_diario_pon(const struct obs_apunte *d, char *o, uint32_t cap)
{
    uint32_t p = 0;
    if (!cap || d->ev < OBS_EV_APARECE || d->ev > OBS_EV_MOVIMIENTO || (!ev_solo(d->ev) && !letra_tipo(d->tipo)) || d->utc_seg < 0) return 0;
    int ok = pon_c(o, cap, &p, 'E') && pon_c(o, cap, &p, ' ') && pon_u(o, cap, &p, (uint64_t)d->utc_seg) && pon_c(o, cap, &p, ' ') && pon_c(o, cap, &p, EV_LETRA[d->ev])
          && pon_c(o, cap, &p, ' ') && pon_c(o, cap, &p, ev_solo(d->ev) ? '-' : letra_tipo(d->tipo)) && pon_c(o, cap, &p, ' ') && pon_id(o, cap, &p, d->id) && pon_c(o, cap, &p, ' ')
          && pon_i(o, cap, &p, d->valor_q8) && pon_c(o, cap, &p, '\n');
    if (!ok) { o[0] = 0; return 0; }
    o[p] = 0;
    return p;
}
int obs_diario_lee(const char *s, uint32_t n, struct obs_apunte *d)
{
    struct lector l = { s, n, 0 }; uint64_t u; int32_t v;
    pon0(d, sizeof *d);
    if (!lee_c(&l, 'E') || !lee_c(&l, ' ') || !lee_u(&l, (uint64_t)1 << 40, &u) || !lee_c(&l, ' ') || l.p >= l.n) return 0;
    d->utc_seg = (int64_t)u;
    char c = l.s[l.p++];
    for (uint8_t k = OBS_EV_APARECE; k <= OBS_EV_MOVIMIENTO; k++) if (EV_LETRA[k] == c) d->ev = k;
    if (!d->ev || !lee_c(&l, ' ') || l.p >= l.n) return 0;
    c = l.s[l.p++]; d->tipo = tipo_letra(c);
    if ((ev_solo(d->ev) ? c != '-' : !d->tipo) || !lee_c(&l, ' ') || !lee_id(&l, d->id) || !lee_c(&l, ' ')) return 0;
    if (!lee_i(&l, -100000, 100000, &v)) return 0;
    d->valor_q8 = v;
    return l.p == l.n || l.s[l.p] == '\n';
}
int obs_apunte_de(const struct obs *o, const struct obs_evento *ev, int64_t utc_seg, struct obs_apunte *d)
{
    pon0(d, sizeof *d);
    if (ev->emisor >= o->n || ev->emisor >= OBS_MAX_EMISORES || !letra_tipo(o->e[ev->emisor].tipo) || ev->tipo < OBS_EV_APARECE || ev->tipo > OBS_EV_SE_ALEJA) return 0;
    const struct obs_emisor *e = &o->e[ev->emisor];
    d->utc_seg = utc_seg; d->ev = ev->tipo; d->tipo = e->tipo; d->valor_q8 = acota(ev->valor_q8, -100000, 100000);
    for (int k = 0; k < 6; k++) d->id[k] = e->id[k];
    return 1;
}

/* ---------------------------------------------------------------- el giro guiado */
int obs_seno(int g)
{
    static const int16_t T[91] = { 0,17,35,52,70,87,105,122,139,156,174,191,208,225,242,259,276,292,309,326,342,358,375,391,407,423,438,454,469,485,
        500,515,530,545,559,574,588,602,616,629,643,656,669,682,695,707,719,731,743,755,766,777,788,799,809,819,829,839,848,857,866,875,883,891,899,906,
        914,921,927,934,940,946,951,956,961,966,970,974,978,982,985,988,990,993,995,996,998,999,999,1000,1000 };
    g %= 360; if (g < 0) g += 360;
    return g <= 90 ? T[g] : g <= 180 ? T[180 - g] : g <= 270 ? -T[g - 180] : -T[360 - g];
}
void obs_giro_empieza(struct obs *o) { pon0(&o->giro, sizeof o->giro); o->giro.activo = 1; }
void obs_giro_sector(struct obs *o, uint32_t s) { if (s < OBS_GIRO_S) o->giro.sector = (uint8_t)s; }
void obs_giro_cancela(struct obs *o) { o->giro.activo = 0; }
uint32_t obs_giro_medidas(const struct obs *o, uint32_t s)
{
    uint32_t k = 0;
    if (s < OBS_GIRO_S) for (uint32_t i = 0; i < o->n; i++) if (o->giro.n[i][s]) k++;
    return k;
}
uint32_t obs_giro_fin(struct obs *o)
{
    uint32_t bien = 0;
    if (!o->giro.activo) return 0;
    o->giro.activo = 0;
    for (uint32_t i = 0; i < o->n; i++) {
        struct obs_emisor *e = &o->e[i];
        int32_t m[OBS_GIRO_S]; int hay = 0; int64_t med = 0;
        if (e->estado == OBS_E_LIBRE) continue;
        for (int k = 0; k < OBS_GIRO_S; k++) if (o->giro.n[i][k]) { m[k] = (int32_t)((int64_t)o->giro.suma[i][k] * 256 / o->giro.n[i][k]); med += m[k]; hay++; }
        e->rumbo = -1; e->rumbo_conf = 0;
        if (hay < 6) continue;                                          /* con menos no se distingue una direccion de otra */
        med /= hay;
        /* primer armonico: hacia donde sube la intensidad (en dB q8) */
        int64_t x = 0, y = 0;
        for (int k = 0; k < OBS_GIRO_S; k++) if (o->giro.n[i][k]) { int32_t d = m[k] - (int32_t)med; x += (int64_t)d * obs_seno(45 * k); y += (int64_t)d * obs_seno(45 * k + 90); }
        x = x * 2 / (1000 * hay); y = y * 2 / (1000 * hay);
        int mejor = 0; int64_t top = -((int64_t)1 << 60);
        for (int g = 0; g < 360; g++) { int64_t p = x * obs_seno(g) + y * obs_seno(g + 90); if (p > top) { top = p; mejor = g; } }
        int32_t amp = (int32_t)raiz((uint64_t)(x * x + y * y));
        int64_t tot = 0, res = 0;                                       /* cuanto de lo que varia lo explica esa direccion */
        for (int k = 0; k < OBS_GIRO_S; k++) if (o->giro.n[i][k]) {
            int64_t d = m[k] - med, q = d - (int64_t)amp * obs_seno(45 * k - mejor + 90) / 1000;
            tot += d * d; res += q * q;
        }
        int32_t expl = tot > 0 ? acota((tot - res) * 100 / tot, 0, 100) : 0;
        int32_t fuerza = acota(((int64_t)amp - Q8(1)) * 100 / Q8(3), 0, 100);   /* 1 dB: nada; 4 dB: del todo */
        int32_t conf = fuerza * expl / 100;
        if (conf < 25) continue;
        e->rumbo = (int16_t)mejor; e->rumbo_conf = (uint8_t)conf; e->rumbo_punto = o->punto; bien++;
    }
    return bien;
}

/* ---------------------------------------------------------------- el detector de movimiento */
void obs_mov_inicia(struct obs_mov *m) { pon0(m, sizeof *m); }
int obs_mov_mide(struct obs_mov *m, uint64_t t, int rssi)
{
    int cambio = 0;
    if (m->n && t - m->t_ult > 3000) { m->n = 0; m->suma = m->suma2 = 0; }   /* un hueco: la ventana no vale */
    if (!m->n) m->t_ini = t;
    if (m->n && t - m->t_ini >= 2000) {
        if (m->n >= 6) {
            int32_t v = acota((m->suma2 * m->n - m->suma * m->suma) * 256 / ((int64_t)m->n * m->n), 0, Q8(400));
            m->ult_q8 = v;
            if (m->aprendidas < OBS_MOV_APRENDE) { m->base_q8 += (v - m->base_q8) / (m->aprendidas + 1); m->aprendidas++; }
            else {
                m->nivel = (uint8_t)acota((int64_t)(v - m->base_q8) * 100 / ((int64_t)m->base_q8 * 4 + Q8(4)), 0, 100);
                if (!m->activo && m->nivel >= 50) { m->activo = 1; m->calma = 0; cambio = 1; }
                else if (m->activo) { if (m->nivel < 25) { if (++m->calma >= 2) { m->activo = 0; cambio = -1; } } else m->calma = 0; }
                if (v < m->base_q8) m->base_q8 += (v - m->base_q8) / 8;
                else if (!m->activo) m->base_q8 += (v - m->base_q8) / 64;   /* el ruido del lugar puede cambiar, despacio */
                else m->base_q8 += (v - m->base_q8) / 512;
            }
        }
        m->n = 0; m->suma = m->suma2 = 0; m->t_ini = t;
    }
    m->n++; m->suma += rssi; m->suma2 += (int64_t)rssi * rssi; m->t_ult = t;
    return cambio;
}

/* ---------------------------------------------------------------- las escenas */
static void esc_pon(const struct obs *o, const struct obs_emisor *e, struct obs_esc_e *x)
{
    pon0(x, sizeof *x);
    x->tipo = e->tipo; for (int b = 0; b < 6; b++) x->id[b] = e->id[b];
    x->rssi = (int8_t)acota(div_suelo(e->rssi_q8 + 128, 256), -127, 20); x->dist_mm = e->dist_mm;
    x->med_q4 = (int16_t)acota(e->rssi_q8 / 16, -2032, 320); x->var_q4 = 9 * 16; x->veces = 1;   /* de entrada, 3 dB de vaiven */
    if (e->pos_ok) { x->situado = 1; x->x_mm = e->pos_x - o->puntos[o->punto].x_mm; x->y_mm = e->pos_y - o->puntos[o->punto].y_mm; x->err_mm = e->pos_err_mm; }
    copia_nombre(x->nombre, e->nombre);
}
void obs_escena_toma(const struct obs *o, const char *nombre, int64_t utc, struct obs_escena *s)
{
    pon0(s, sizeof *s);
    s->utc_seg = utc;
    uint32_t k = 0;
    for (; nombre && nombre[k] && k + 1 < OBS_ETIQUETA; k++) { uint8_t c = (uint8_t)nombre[k]; s->nombre[k] = (c < 0x20 || c == 0x7F) ? ' ' : (char)c; }
    while (k && ((uint8_t)s->nombre[k - 1] & 0xC0) == 0x80 && nombre[k]) s->nombre[--k] = 0;   /* cortado a mitad de una letra */
    if (k && (uint8_t)s->nombre[k - 1] >= 0xC0) s->nombre[--k] = 0;
    for (uint32_t i = 0; i < o->n; i++) {
        const struct obs_emisor *e = &o->e[i];
        if (e->estado != OBS_E_PRESENTE) continue;
        if (e->dir == OBS_D_ROTATORIA && e->tipo != OBS_T_WIFI) { s->rotatorios++; continue; }
        if (s->n >= OBS_ESC_MAX) continue;
        struct obs_esc_e *x = &s->e[s->n++];
        esc_pon(o, e, x);
    }
    s->visitas = 1;
}
void obs_escena_aprende(const struct obs *o, struct obs_escena *s)
{
    uint32_t ns = s->n > OBS_ESC_MAX ? OBS_ESC_MAX : s->n;
    if (s->visitas < 60000) s->visitas++;
    for (uint32_t i = 0; i < o->n; i++) {
        const struct obs_emisor *e = &o->e[i]; uint32_t j = 0;
        if (e->estado != OBS_E_PRESENTE || (e->dir == OBS_D_ROTATORIA && e->tipo != OBS_T_WIFI)) continue;
        while (j < ns && !(s->e[j].tipo == e->tipo && id_igual(s->e[j].id, e->id))) j++;
        if (j == ns) { if (s->n < OBS_ESC_MAX) { esc_pon(o, e, &s->e[s->n++]); ns = s->n; } continue; }   /* uno nuevo: de momento, ocasional */
        struct obs_esc_e *x = &s->e[j];
        int32_t d = acota(e->rssi_q8 / 16, -2032, 320) - x->med_q4, k = x->veces < 8 ? x->veces + 1 : 8;   /* al principio aprende deprisa */
        x->med_q4 = (int16_t)(x->med_q4 + d / k);
        x->var_q4 = (uint16_t)acota((int32_t)x->var_q4 + (acota(d * d / 16, 0, 6400) - (int32_t)x->var_q4) / k, 16, 6400);
        if (x->veces < 60000) x->veces++;
        x->rssi = (int8_t)acota(div_suelo(x->med_q4 + 8, 16), -127, 20); x->dist_mm = e->dist_mm;
        if (e->nombre[0]) copia_nombre(x->nombre, e->nombre);
    }
}
uint32_t obs_escena_plano(struct obs *o, const struct obs_escena *s)
{
    uint32_t n = 0, ns = s->n > OBS_ESC_MAX ? OBS_ESC_MAX : s->n;
    for (uint32_t j = 0; j < ns; j++) {
        const struct obs_esc_e *x = &s->e[j]; if (!x->situado) continue;
        for (uint32_t i = 0; i < o->n; i++) {
            struct obs_emisor *e = &o->e[i]; if (e->estado == OBS_E_LIBRE || e->tipo != x->tipo || !id_igual(e->id, x->id)) continue;
            e->pos_x = o->puntos[o->punto].x_mm + x->x_mm; e->pos_y = o->puntos[o->punto].y_mm + x->y_mm; e->pos_err_mm = x->err_mm; e->pos_ok = 1; n++; break;
        }
    }
    return n;
}
uint32_t obs_escena_compara(const struct obs *o, const struct obs_escena *s, struct obs_cambio *c, uint32_t max, int *parecido)
{
    uint32_t n = 0, ns = s->n > OBS_ESC_MAX ? OBS_ESC_MAX : s->n, peso = 0, vale = 0;
    for (int pasada = 0; pasada < 2; pasada++) {                        /* primero lo que falta y lo nuevo; luego lo que se movio */
        for (uint32_t j = 0; j < ns; j++) {
            const struct obs_esc_e *x = &s->e[j]; int i = -1;
            if ((uint32_t)x->veces * 2 < s->visitas) continue;          /* SOMA_1067_OBS_LUGARES: ocasional: ni cuenta ni se echa en falta */
            int32_t um = (int32_t)(3 * raiz((uint64_t)x->var_q4 * 16) / 16); if (um < 6) um = 6;   /* lo que se sale de su vaiven normal: 3 sigmas, y al menos 6 dB */
            for (uint32_t k = 0; k < o->n && i < 0; k++) if (o->e[k].estado == OBS_E_PRESENTE && o->e[k].tipo == x->tipo && id_igual(o->e[k].id, x->id)) i = (int)k;
            int32_t dif = i >= 0 ? (int32_t)div_suelo(o->e[i].rssi_q8 - (int32_t)x->med_q4 * 16 + 128, 256) : 0;
            int debil = x->rssi < -82;                                  /* los muy debiles van y vienen solos: cuentan poco */
            if (!pasada) {
                uint32_t w = debil ? 1 : 4; peso += w * 100;
                if (i >= 0) { int32_t a = dif < 0 ? -dif : dif; a = a * 9 / (um > 9 ? um : 9); vale += w * (uint32_t)(a <= 4 ? 100 : a >= 24 ? 20 : 100 - (a - 4) * 4); }
                else if (n < max) { c[n].clase = OBS_C_FALTA; c[n].emisor = -1; c[n].escena = (int16_t)j; c[n].dif_db = 0; n++; }
            } else if (i >= 0 && (dif >= um || dif <= -um) && n < max) { c[n].clase = dif > 0 ? OBS_C_CERCA : OBS_C_LEJOS; c[n].emisor = (int16_t)i; c[n].escena = (int16_t)j; c[n].dif_db = (int16_t)dif; n++; }
        }
        if (pasada) break;
        for (uint32_t k = 0; k < o->n; k++) {
            const struct obs_emisor *e = &o->e[k]; int hay = 0;
            if (e->estado != OBS_E_PRESENTE || (e->dir == OBS_D_ROTATORIA && e->tipo != OBS_T_WIFI)) continue;
            for (uint32_t j = 0; j < ns && !hay; j++) hay = s->e[j].tipo == e->tipo && id_igual(s->e[j].id, e->id);
            if (hay) continue;
            peso += (e->rssi_q8 < Q8(-82) ? 1 : 4) * 100;
            if (n < max) { c[n].clase = OBS_C_NUEVO; c[n].emisor = (int16_t)k; c[n].escena = -1; c[n].dif_db = 0; n++; }
        }
    }
    if (parecido) *parecido = peso ? (int)((uint64_t)vale * 100 / peso) : 100;
    return n;
}
uint32_t obs_escena_guarda(const struct obs_escena *s, char *o, uint32_t cap)
{
    uint32_t p = 0;
    if (!cap || s->utc_seg < 0) return 0;
    int ok = pon_c(o, cap, &p, 'S') && pon_c(o, cap, &p, ' ') && pon_u(o, cap, &p, (uint64_t)s->utc_seg) && pon_c(o, cap, &p, ' ') && pon_u(o, cap, &p, s->rotatorios) && pon_c(o, cap, &p, ' ');
    for (uint32_t k = 0; ok && k + 1 < OBS_ETIQUETA && s->nombre[k]; k++) ok = pon_c(o, cap, &p, s->nombre[k]);
    ok = ok && pon_c(o, cap, &p, '\n');
    ok = ok && pon_c(o, cap, &p, 'V') && pon_c(o, cap, &p, ' ') && pon_u(o, cap, &p, s->visitas) && pon_c(o, cap, &p, '\n');
    for (uint32_t i = 0; ok && i < s->n && i < OBS_ESC_MAX; i++) {
        const struct obs_esc_e *x = &s->e[i];
        ok = letra_tipo(x->tipo) && pon_c(o, cap, &p, 'X') && pon_c(o, cap, &p, ' ') && pon_c(o, cap, &p, letra_tipo(x->tipo)) && pon_c(o, cap, &p, ' ') && pon_id(o, cap, &p, x->id)
          && pon_c(o, cap, &p, ' ') && pon_i(o, cap, &p, x->rssi) && pon_c(o, cap, &p, ' ') && pon_u(o, cap, &p, x->dist_mm) && pon_c(o, cap, &p, ' ');
        for (uint32_t k = 0; ok && k + 1 < OBS_NOMBRE && x->nombre[k]; k++) ok = pon_c(o, cap, &p, x->nombre[k]);
        ok = ok && pon_c(o, cap, &p, '\n');
        ok = ok && pon_c(o, cap, &p, 'P') && pon_c(o, cap, &p, ' ') && pon_u(o, cap, &p, x->situado != 0) && pon_c(o, cap, &p, ' ') && pon_i(o, cap, &p, x->x_mm) && pon_c(o, cap, &p, ' ') && pon_i(o, cap, &p, x->y_mm)
          && pon_c(o, cap, &p, ' ') && pon_u(o, cap, &p, x->err_mm) && pon_c(o, cap, &p, ' ') && pon_i(o, cap, &p, x->med_q4) && pon_c(o, cap, &p, ' ') && pon_u(o, cap, &p, x->var_q4)
          && pon_c(o, cap, &p, ' ') && pon_u(o, cap, &p, x->veces) && pon_c(o, cap, &p, '\n');
    }
    if (!ok) { o[0] = 0; return 0; }
    o[p] = 0;
    return p;
}
static void resto_linea(struct lector *l, char *d, uint32_t cap)
{
    uint32_t k = 0;
    while (l->p < l->n && k + 1 < cap) { uint8_t c = (uint8_t)l->s[l->p++]; d[k++] = (c < 0x20 || c == 0x7F) ? '?' : (char)c; }
    d[k] = 0;
}
int obs_escena_lee(const char *t, uint32_t n, struct obs_escena *s)
{
    uint32_t p = 0; int cab = 0;
    pon0(s, sizeof *s);
    while (p < n) {
        uint32_t fin = p; while (fin < n && t[fin] != '\n') fin++;
        struct lector l = { t + p, fin - p, 0 }; uint64_t u; int32_t v;
        if (!cab) {
            if (!lee_c(&l, 'S') || !lee_c(&l, ' ') || !lee_u(&l, (uint64_t)1 << 40, &u) || !lee_c(&l, ' ')) return 0;
            s->utc_seg = (int64_t)u;
            if (!lee_u(&l, 100000, &u) || !lee_c(&l, ' ')) return 0;
            s->rotatorios = (uint32_t)u; resto_linea(&l, s->nombre, sizeof s->nombre); cab = 1; s->visitas = 1;
        } else if (l.n && l.s[0] == 'V') { if (lee_c(&l, 'V') && lee_c(&l, ' ') && lee_u(&l, 60000, &u) && u) s->visitas = (uint32_t)u; }
        else if (l.n && l.s[0] == 'P') {                              /* lo normal y el sitio del emisor de la linea anterior */
            struct obs_esc_e y; int32_t a, b, m; uint64_t si, er, va, ve;
            if (s->n && lee_c(&l, 'P') && lee_c(&l, ' ') && lee_u(&l, 1, &si) && lee_c(&l, ' ') && lee_i(&l, -100000, 100000, &a) && lee_c(&l, ' ') && lee_i(&l, -100000, 100000, &b) && lee_c(&l, ' ')
                && lee_u(&l, OBS_DIST_MAX, &er) && lee_c(&l, ' ') && lee_i(&l, -2032, 320, &m) && lee_c(&l, ' ') && lee_u(&l, 6400, &va) && lee_c(&l, ' ') && lee_u(&l, 60000, &ve) && ve) {
                y = s->e[s->n - 1]; y.situado = (uint8_t)si; y.x_mm = a; y.y_mm = b; y.err_mm = (uint32_t)er; y.med_q4 = (int16_t)m; y.var_q4 = (uint16_t)(va < 16 ? 16 : va); y.veces = (uint16_t)ve; s->e[s->n - 1] = y;
            }
        } else if (s->n < OBS_ESC_MAX) {
            struct obs_esc_e *x = &s->e[s->n];
            if (lee_c(&l, 'X') && lee_c(&l, ' ') && l.p < l.n && (x->tipo = tipo_letra(l.s[l.p++])) && lee_c(&l, ' ') && lee_id(&l, x->id) && lee_c(&l, ' ')
                && lee_i(&l, -127, 20, &v) && lee_c(&l, ' ') && lee_u(&l, OBS_DIST_MAX, &u)) {
                x->rssi = (int8_t)v; x->dist_mm = (uint32_t)u; (void)lee_c(&l, ' '); resto_linea(&l, x->nombre, sizeof x->nombre); s->n++;
                x->med_q4 = (int16_t)(v * 16); x->var_q4 = 9 * 16; x->veces = 1;   /* una escena de antes: sin mas datos */
            } else pon0(x, sizeof *x);
        }
        p = fin + 1;
    }
    return cab;
}

/* ---------------------------------------------------------------- SOMA_1066_OBS_NOMBRES: la identidad por el nombre */
void obs_id_de_nombre(const char *n, uint8_t id[6])
{
    uint64_t h = 1469598103934665603ull;
    for (; n && *n; n++) { h ^= (uint8_t)*n; h *= 1099511628211ull; }
    h ^= h >> 29;
    for (int k = 0; k < 6; k++) id[k] = (uint8_t)(h >> (8 * k));
    id[0] |= 0x02;                                                      /* nunca a cero, y con la marca de direccion inventada */
}

/* ---------------------------------------------------------------- SOMA_1066_OBS_RECORRIDO: situar desde varios puntos */
static int32_t lg2_q8(uint32_t v)                                       /* log2 con 8 bits de fraccion (error < 0,01) */
{
    if (!v) v = 1;
    int e = 0; while (v >> (e + 1)) e++;
    uint32_t f = e >= 8 ? v >> (e - 8) : v << (8 - e); int x = (int)(f & 255);
    return e * 256 + x + ((x * (256 - x) * 88) >> 16);
}
int32_t obs_perdida_q8(uint32_t d, int32_t n_q8) { return (int32_t)div_suelo((int64_t)n_q8 * (lg2_q8(d) - lg2_q8(1000)) * 49321, 1 << 22); }   /* 10 n log10(d / 1 m) */
int obs_rumbo(int32_t x, int32_t y)
{
    int64_t ax = x < 0 ? -(int64_t)x : x, ay = y < 0 ? -(int64_t)y : y; if (!ax && !ay) return 0;
    int64_t mn = ax < ay ? ax : ay, mx = ax < ay ? ay : ax, t = (mn << 12) / mx;
    int a = (int)((t * (634 * 4096 - ((125 * t * t) >> 12))) >> 24);      /* 0..512 = 0..45 grados */
    a = a * 45 / 512;
    if (ax > ay) a = 90 - a;
    if (y < 0) a = 180 - a;
    if (x < 0) a = 360 - a;
    return a % 360;
}
void obs_puntos_borra(struct obs *o)
{
    o->n_puntos = 1; o->punto = 0; pon0(&o->puntos[0], sizeof o->puntos[0]);
    pon0(o->rec_suma, sizeof o->rec_suma); pon0(o->rec_n, sizeof o->rec_n);
    for (uint32_t i = 0; i < o->n; i++) { o->e[i].pos_ok = 0; o->e[i].pos_n = 0; }
}
/* lo que se separan del segmento mas largo los puntos marcados en usa (mm): 0 = en linea */
static uint32_t anchura(const struct obs *o, const uint8_t *usa)
{
    int a = -1, b = -1; int64_t top = -1;
    for (int i = 0; i < o->n_puntos; i++) for (int j = i + 1; j < o->n_puntos; j++) {
        if (!usa[i] || !usa[j]) continue;
        int64_t dx = o->puntos[j].x_mm - o->puntos[i].x_mm, dy = o->puntos[j].y_mm - o->puntos[i].y_mm, d = dx * dx + dy * dy;
        if (d > top) { top = d; a = i; b = j; }
    }
    if (a < 0 || top <= 0) return 0;
    int64_t dx = o->puntos[b].x_mm - o->puntos[a].x_mm, dy = o->puntos[b].y_mm - o->puntos[a].y_mm, l = raiz((uint64_t)top), w = 0;
    for (int k = 0; k < o->n_puntos; k++) {
        if (!usa[k]) continue;
        int64_t c = dx * (o->puntos[k].y_mm - o->puntos[a].y_mm) - dy * (o->puntos[k].x_mm - o->puntos[a].x_mm); if (c < 0) c = -c;
        if (c / l > w) w = c / l;
    }
    return (uint32_t)w;
}
void obs_puntos_limpia(struct obs *o)
{
    o->n_puntos = 1; o->punto = 0; pon0(&o->puntos[0], sizeof o->puntos[0]);
    pon0(o->rec_suma, sizeof o->rec_suma); pon0(o->rec_n, sizeof o->rec_n);
    for (uint32_t i = 0; i < o->n; i++) o->e[i].pos_n = 0;
}
int obs_puntos_valen(const struct obs *o)
{
    uint8_t usa[OBS_MAX_PUNTOS]; int n = 0;
    for (int k = 0; k < OBS_MAX_PUNTOS; k++) {
        usa[k] = 0; if (k >= o->n_puntos) continue;
        for (uint32_t i = 0; i < o->n && !usa[k]; i++) if (o->rec_n[i][k] >= 3) usa[k] = 1;
        n += usa[k];
    }
    return n >= 3 && anchura(o, usa) >= 800;
}
struct sit { int32_t px[OBS_MAX_PUNTOS], py[OBS_MAX_PUNTOS], pz[OBS_MAX_PUNTOS], m[OBS_MAX_PUNTOS]; int np; int32_t n_q8, p0; };
/* lo mal que explica ese sitio lo oido (dB al cuadrado, q16). c: la intensidad a 1 m que mejor cuadra alli. La que se suponia
 * cuenta como un cuarto de medida: asi con 3 puntos no se queda sin sujecion, y con muchos casi no pesa */
static int64_t coste(const struct sit *s, int32_t x, int32_t y, int32_t z, int32_t *c_out)
{
    int64_t r[OBS_MAX_PUNTOS], suma = 0, cst = 0;
    for (int k = 0; k < s->np; k++) {
        int64_t dx = x - s->px[k], dy = y - s->py[k], dz = z - s->pz[k]; uint32_t d = raiz((uint64_t)(dx * dx + dy * dy + dz * dz)); if (d < 300) d = 300;
        r[k] = s->m[k] + obs_perdida_q8(d, s->n_q8); suma += r[k];
    }
    int64_t c = div_suelo(4 * suma + s->p0, 4 * s->np + 1);
    for (int k = 0; k < s->np; k++) cst += (r[k] - c) * (r[k] - c);
    cst += (c - s->p0) * (c - s->p0) / 4;
    if (c_out) *c_out = (int32_t)c;
    return cst;
}
/* el mejor sitio a la altura z: de lejos a cerca (cada 2 m en 80 m de lado, cada 50 cm, cada 12 cm). desde = 1: solo afinar alrededor de (*bx, *by) */
static int64_t busca_xy(const struct sit *s, int32_t z, int desde, int32_t *bx, int32_t *by, int32_t *c0)
{
    static const int32_t PASO[3] = { 2000, 500, 125 }, MEDIO[3] = { 40000, 3000, 750 }; int64_t mejor = -1;
    for (int niv = desde; niv < 3; niv++) {
        int32_t ox = *bx, oy = *by;
        for (int32_t y = oy - MEDIO[niv]; y <= oy + MEDIO[niv]; y += PASO[niv]) for (int32_t x = ox - MEDIO[niv]; x <= ox + MEDIO[niv]; x += PASO[niv]) {
            int32_t c; int64_t q = coste(s, x, y, z, &c);
            if (mejor < 0 || q < mejor) { mejor = q; *bx = x; *by = y; *c0 = c; }
        }
    }
    return mejor;
}
/* situa al emisor i. 1 = hecho.
 * SOMA_1070_OBS_ESFERA: tambien su altura. Se prueba a que altura (cada 1,4 m, hasta dos plantas) lo oido se explica mejor. Solo se da por
 * buena si mejora de verdad lo que se consigue suponiendolo a la misma altura: al menos 1,5 dB por punto y, ademas, lo que pide la
 * prueba F al 95 % (un parametro de mas siempre ajusta algo mejor; con menos de 6 puntos no se intenta). Si todas las medidas se tomaron a la misma altura,
 * arriba y abajo se oyen igual: se sabe cuanta, no hacia donde. Para saberlo hace falta haber medido a dos alturas (en el suelo y
 * en alto), y que el sitio de arriba gane al de abajo, o al reves, con el mismo margen. */
static int situa_uno(struct obs *o, uint32_t i)
{
    {
        struct obs_emisor *e = &o->e[i]; struct sit s; uint8_t usa[OBS_MAX_PUNTOS]; int64_t cx = 0, cy = 0; int32_t zlo = 0, zhi = 0;
        e->pos_ok = 0; e->pos_n = 0; e->pos_z = 0; e->pos_z_ok = 0;
        if (e->estado == OBS_E_LIBRE) return 0;
        s.np = 0; s.n_q8 = o->conf.n_q8; s.p0 = e->calibrado == 1 ? e->p0_q8 : p0_de(o, e);
        for (int k = 0; k < OBS_MAX_PUNTOS; k++) {
            usa[k] = k < o->n_puntos && o->rec_n[i][k] >= 3; if (!usa[k]) continue;
            s.px[s.np] = o->puntos[k].x_mm; s.py[s.np] = o->puntos[k].y_mm; s.pz[s.np] = o->puntos[k].z_mm; s.m[s.np] = (int32_t)((int64_t)o->rec_suma[i][k] * 256 / o->rec_n[i][k]);
            if (!s.np || s.pz[s.np] < zlo) zlo = s.pz[s.np];
            if (!s.np || s.pz[s.np] > zhi) zhi = s.pz[s.np];
            cx += s.px[s.np]; cy += s.py[s.np]; s.np++;
        }
        e->pos_n = (uint8_t)s.np;
        if (s.np < 3 || anchura(o, usa) < 800) return 0;
        cx /= s.np; cy /= s.np;
        int vert = zhi - zlo >= 1200;                                   /* se midio a dos alturas: arriba y abajo ya no se oyen igual */
        static const int32_t ZC[9] = { 0, 1400, 2800, 4200, 5600, -1400, -2800, -4200, -5600 };
        int32_t bx = (int32_t)cx, by = (int32_t)cy, bz = 0, c0 = 0, x0, y0, cc0 = 0; int64_t mejor, q0, qpl = -1;
        x0 = bx; y0 = by; q0 = mejor = busca_xy(&s, 0, 0, &x0, &y0, &cc0); bx = x0; by = y0; c0 = cc0;
        if (s.np >= 6) for (int k = 1; k < (vert ? 9 : 5); k++) {
            int32_t x = (int32_t)cx, y = (int32_t)cy, c = 0; int64_t q = busca_xy(&s, ZC[k], 0, &x, &y, &c);
            if ((ZC[k] == 2800 || ZC[k] == -2800) && (qpl < 0 || q < qpl)) qpl = q;   /* lo mejor que se consigue suponiendolo una planta mas alla */
            if (q < mejor) { mejor = q; bx = x; by = y; bz = ZC[k]; c0 = c; }
        }
        if (bz) for (int32_t z = bz - 1050; z <= bz + 1050; z += 350) {  /* la altura, mas fina */
            if (!vert && z <= 0) continue;
            int32_t x = bx, y = by, c = 0; int64_t q = busca_xy(&s, z, 1, &x, &y, &c);
            if (q < mejor) { mejor = q; bx = x; by = y; bz = z; c0 = c; }
        }
        static const uint8_t FC[7] = { 255, 161, 19, 10, 8, 7, 6 };       /* el valor critico de F(1, v) al 95 %, segun los grados de libertad v */
        int gl = s.np - 4 < 1 ? 1 : s.np - 4, fc = FC[gl > 6 ? 6 : gl];
        int64_t poco = (int64_t)s.np * 147456, libre = mejor / gl, hace = poco > fc * libre ? poco : fc * libre; uint8_t zok = 0;
        if (bz && q0 - mejor >= hace) {
            zok = 1;
            if (vert) { int32_t x = bx, y = by, c = 0; int64_t qm = busca_xy(&s, -bz, 1, &x, &y, &c);
            if (qm - mejor >= hace) zok = 2; else if (bz < 0) bz = -bz; }
        } else {                                                         /* a la misma altura; y se sabe que es asi si una planta mas alla lo explicaria claramente peor */
            libre = q0 / gl;
            if (s.np >= 6 && qpl >= 0 && qpl - q0 >= (poco > fc * libre ? poco : fc * libre)) zok = 2;
            mejor = q0; bx = x0; by = y0; bz = 0; c0 = cc0;
        }
        /* el margen: hasta donde hay sitios que lo explican casi igual de bien (2,5 dB de desajuste por punto) */
        int64_t tope = mejor + (int64_t)s.np * 400000; uint32_t err = 0;
        for (int32_t y = (int32_t)cy - 40000; y <= (int32_t)cy + 40000; y += 2000) for (int32_t x = (int32_t)cx - 40000; x <= (int32_t)cx + 40000; x += 2000) {
            if (coste(&s, x, y, bz, 0) > tope) continue;
            int64_t dx = x - bx, dy = y - by; uint32_t d = raiz((uint64_t)(dx * dx + dy * dy)); if (d > err) err = d;
        }
        for (int32_t y = by - 3000; y <= by + 3000; y += 500) for (int32_t x = bx - 3000; x <= bx + 3000; x += 500) {
            if (coste(&s, x, y, bz, 0) > tope) continue;
            int64_t dx = x - bx, dy = y - by; uint32_t d = raiz((uint64_t)(dx * dx + dy * dy)); if (d > err) err = d;
        }
        if (err < 500) err = 500;
        int64_t dx = bx - cx, dy = by - cy; uint32_t lejos = raiz((uint64_t)(dx * dx + dy * dy));
        /* el que esta encima o debajo se oye casi igual desde toda la casa: su sitio en planta se sabe peor, y se admite mas margen */
        e->pos_x = bx; e->pos_y = by; e->pos_err_mm = err; if (lejos > 38000 || err > (lejos > 4000 ? lejos : 4000) + (uint32_t)(bz < 0 ? -bz : bz)) return 0;
        e->pos_x = bx; e->pos_y = by; e->pos_z = bz; e->pos_z_ok = zok; e->pos_err_mm = err; e->pos_ok = 1;
        if (s.np >= 4 && e->calibrado != 1) { e->p0_q8 = c0; e->calibrado = 2; distancias(o, e); }
    }
    return 1;
}
void (*obs_cede)(void);                                              /* SOMA_1075_OBS_HILOS */
uint32_t obs_situa(struct obs *o) { uint32_t bien = 0; for (uint32_t i = 0; i < o->n; i++) { bien += (uint32_t)situa_uno(o, i); if (obs_cede) obs_cede(); } return bien; }
uint32_t obs_situa_resto(struct obs *o)
{
    uint32_t bien = 0;
    for (uint32_t i = 0; i < o->n; i++) {
        struct obs_emisor *e = &o->e[i]; if (e->estado == OBS_E_LIBRE) continue;
        if (e->ancla && e->pos_ok) { bien++; continue; }
        int32_t x = e->pos_x, y = e->pos_y, z = e->pos_z; uint32_t err = e->pos_err_mm; uint8_t ok = e->pos_ok, zok = e->pos_z_ok;
        if (obs_cede) obs_cede();
        if (situa_uno(o, i)) bien++;
        else if (ok) { e->pos_x = x; e->pos_y = y; e->pos_z = z; e->pos_z_ok = zok; e->pos_err_mm = err; e->pos_ok = 1; bien++; }
    }
    return bien;
}
