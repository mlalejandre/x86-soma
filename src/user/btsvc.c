/* SOMA_589_BLUETOOTH: la pila Bluetooth de ring 3 (ver src/core/bt_abi.h). Un proceso mientras el Bluetooth esta encendido:
 *   - comprueba que el Intel 8265 tiene su firmware en marcha (lo carga el nucleo, src/core/bt.c: es hablar con el adaptador);
 *   - pone en marcha el adaptador (HCI) y busca dispositivos: clasicos (Inquiry con resultados extendidos y, si no traen nombre,
 *     Remote Name Request) y de bajo consumo (exploracion LE activa: anuncios y respuestas);
 *   - deja la lista en la region compartida. Todo lo que llega por radio se analiza aqui, con todo acotado.
 *   - SOMA_590_BLUETOOTH_LE: se conecta a ratones y teclados de bajo consumo, los empareja (SMP "legacy", sin codigo: Just Works),
 *     cifra el enlace, encuentra su servicio HID por GATT, lee su Report Map y activa sus informes; cada informe se convierte en
 *     una pulsacion o un movimiento (struct bt_in_ev) que el nucleo comprueba y mete en el sistema. Los vinculados se reconectan
 *     solos (lista blanca del adaptador) y vuelven a cifrar con su clave.
 * Capacidades: dormir y esperar un aviso del nucleo. Ni archivos, ni red, ni pantalla. */
#include "sbxrt.h"
#include "../core/bt_abi.h"
#include "../core/obs_meta.h"                                       /* SOMA_1068_OBS_METADATOS */
#include "../arch/x86_64/usermode.h"
#include "../core/bt_le.h"
#include "../core/hid_proto.h"
#include "../core/x509.h"

#define BAR() __asm__ volatile ("" ::: "memory")
static inline long sc2(long nr, long a, long b)
{
    long r; register long rsi __asm__("rsi") = b;
    __asm__ volatile ("syscall" : "=a"(r), "+D"(a), "+r"(rsi) : "0"(nr) : "rcx", "r11", "rdx", "r8", "r9", "r10", "memory");
    return r;
}
static void espera(long ms) { (void)sc2(SYS_SOMA_ESPERA, ms, 0); }
static uint64_t ahora(void) { return (uint64_t)sc2(SYS_UPTIME_MS, 0, 0); }

static struct bt_ctl *const C = (struct bt_ctl *)(uintptr_t)BT_SH_VA;
static uint8_t *const RX = (uint8_t *)(uintptr_t)(BT_SH_VA + BT_RX_OFF);
static uint8_t *const TX = (uint8_t *)(uintptr_t)(BT_SH_VA + BT_TX_OFF);

static void paso(const char *s) { uint32_t i = 0; for (; s[i] && i + 1 < sizeof C->paso; i++) C->paso[i] = s[i]; C->paso[i] = 0; }
static void falla(const char *s) { uint32_t i = 0; for (; s[i] && i + 1 < sizeof C->err; i++) C->err[i] = s[i]; C->err[i] = 0; BAR(); C->estado = BT_E_ERROR; }

/* ---------------------------------------------------------------- anillos */
static int manda(uint8_t tipo, const uint8_t *p, uint32_t n)
{
    if (n > BT_PKT_MAX) return -1;
    for (int t = 0; t < 2000; t++) {
        BAR();
        uint32_t h = C->tx_head, q = C->tx_tail;
        if (BT_RING - (h - q) >= n + 3) {
            uint8_t cab[3] = { tipo, (uint8_t)n, (uint8_t)(n >> 8) };
            for (uint32_t i = 0; i < 3; i++) TX[(h + i) % BT_RING] = cab[i];
            for (uint32_t i = 0; i < n; i++) TX[(h + 3 + i) % BT_RING] = p[i];
            BAR(); C->tx_head = h + 3 + n;
            return 0;
        }
        espera(2);
    }
    return -1;
}
/* el siguiente paquete del adaptador (bytes; 0 si no hay en ms milisegundos) */
static uint8_t g_pk[BT_PKT_MAX + 4]; static uint8_t g_pt;
static int recibe(uint32_t ms)
{
    uint64_t t0 = ahora();
    for (;;) {
        BAR();
        uint32_t h = C->rx_head, q = C->rx_tail;
        if (h - q >= 3) {
            uint8_t t = RX[q % BT_RING]; uint32_t n = (uint32_t)RX[(q + 1) % BT_RING] | (uint32_t)RX[(q + 2) % BT_RING] << 8;
            if (n > BT_PKT_MAX || h - q < 3 + n) { C->rx_tail = h; continue; }      /* no deberia pasar: se tira lo que haya */
            for (uint32_t i = 0; i < n; i++) g_pk[i] = RX[(q + 3 + i) % BT_RING];
            BAR(); C->rx_tail = q + 3 + n; g_pt = t;
            return (int)n;
        }
        if (C->cmd == BT_C_FIN && C->seq != C->hecho) return 0;
        uint64_t e = ahora() - t0;
        if (e >= ms) return 0;
        espera((long)(ms - e > 50 ? 50 : ms - e));
    }
}

/* ---------------------------------------------------------------- dispositivos encontrados */
static struct bt_disp *disp_de(const uint8_t a[6], uint8_t le)
{
    for (uint32_t i = 0; i < C->ndisp; i++) {
        struct bt_disp *d = &C->disp[i]; int igual = 1;
        for (int k = 0; k < 6; k++) if (d->addr[k] != a[k]) igual = 0;
        if (igual && (d->le != 0) == (le != 0)) return d;
    }
    if (C->ndisp >= BT_MAX_DISP) return 0;
    struct bt_disp *d = &C->disp[C->ndisp];
    memset(d, 0, sizeof *d);
    for (int k = 0; k < 6; k++) d->addr[k] = a[k];
    d->le = le; d->rssi = 127;
    BAR(); C->ndisp = C->ndisp + 1;
    return d;
}
static void pon_nombre(struct bt_disp *d, const uint8_t *s, uint32_t n, int completo)
{
    if (!d || !n || (d->nombre[0] && !completo)) return;
    uint32_t k = 0;
    for (; k < n && k + 1 < sizeof d->nombre && s[k]; k++) d->nombre[k] = (char)s[k];
    d->nombre[k] = 0;
}
/* datos de anuncio o EIR: [longitud][tipo][datos]... */
static void lee_ad(struct bt_disp *d, const uint8_t *p, uint32_t n)
{
    uint32_t i = 0;
    while (i < n) {
        uint32_t l = p[i];
        if (!l || i + 1 + l > n) break;
        uint8_t t = p[i + 1]; const uint8_t *v = p + i + 2; uint32_t vl = l - 1;
        if (t == 0x09) pon_nombre(d, v, vl, 1);
        else if (t == 0x08) pon_nombre(d, v, vl, 0);
        else if (t == 0x19 && vl >= 2 && d->le) d->clase = (uint32_t)v[0] | (uint32_t)v[1] << 8;   /* apariencia */
        i += 1 + l;
    }
}

/* ---------------------------------------------------------------- SOMA_1064_OBS_BLUETOOTH: escuchar para el Observatorio
 * Exploracion LE pasiva y sin fin: el adaptador solo recibe, no pide las respuestas de sondeo. Un aparato puede anunciarse 50 veces
 * por segundo: se juntan sus anuncios y se manda la media cada medio segundo. Los clasicos no salen: para verlos habria que
 * preguntar (Inquiry), y aqui no se pregunta nada. */
#define OB_TAB 256
static struct ob_ent { uint8_t usado; struct bt_obs_ev e; int32_t suma; uint64_t t;
    struct obs_bmeta m; uint32_t m_dicho; uint64_t m_t, t_ant, hueco_t; uint32_t hueco; } g_ob[OB_TAB];   /* SOMA_1068_OBS_METADATOS: lo que dice de si mismo, lo ya mandado, y el hueco mas corto entre dos anuncios */
static int g_ob_quiere, g_ob_on; static uint64_t g_ob_t;      /* g_ob_quiere: 0 no, 1 solo escuchar, 2 preguntando ademas el nombre (SOMA_1066_OBS_NOMBRES) */
static void ob_manda(struct ob_ent *o)
{
    uint32_t h = C->ob_cab, q = C->ob_cola;
    if (h - q >= BT_OB_N) { C->ob_perdidas = C->ob_perdidas + 1; return; }
    o->e.rssi = (int8_t)(o->suma / o->e.n);
    memcpy((uint8_t *)(uintptr_t)(BT_SH_VA + BT_OB_OFF) + (h % BT_OB_N) * 64u, &o->e, 64);
    BAR(); C->ob_cab = h + 1;
}
/* SOMA_1068_OBS_METADATOS: manda lo que el aparato dice de si mismo, si ha cambiado (como mucho cada 2 s) */
static void ob_meta(struct ob_ent *o, uint64_t t)
{
    const struct obs_bmeta *m = &o->m;
    if (m->banderas == 0xFF && !m->cat && !m->s_hay && !m->n_serv && !m->fastpair && !m->baliza && !m->ritmo_ms) return;
    uint32_t h = 2166136261u; for (uint32_t k = 0; k < sizeof *m; k++) h = (h ^ ((const uint8_t *)m)[k]) * 16777619u;
    if (!h) h = 1;
    if (h == o->m_dicho || (o->m_dicho && t - o->m_t < 2000)) return;
    uint32_t c = C->ob_cab, q = C->ob_cola;
    if (c - q >= BT_OB_N) return;                                  /* lleno: se manda a la proxima */
    struct bt_obs_meta r; memset(&r, 0, sizeof r);
    memcpy(r.addr, o->e.addr, 6); r.aleatoria = o->e.aleatoria; r.banderas = m->banderas; r.cat = m->cat; r.marcas = BT_OB_META;
    r.s_hay = m->s_hay; r.s_de = m->s_de; r.temp_c = m->temp_c; r.hum_c = m->hum_c; r.pres_dpa = m->pres_dpa; r.mv = m->mv; r.luz = m->luz;
    r.bat = m->bat; r.estados = m->estados; r.n_serv = m->n_serv; r.baliza = m->baliza; r.ritmo_ms = m->ritmo_ms; r.fastpair = m->fastpair;
    for (int k = 0; k < 4; k++) r.serv[k] = m->serv[k];
    if (m->baliza == OBS_B_IBEACON) { memcpy(r.u.ib.uuid, m->ib_uuid, 16); r.u.ib.mayor = m->ib_mayor; r.u.ib.menor = m->ib_menor; }
    else if (m->baliza == OBS_B_URL) { for (uint32_t k = 0; k < sizeof r.u.url && m->url[k]; k++) r.u.url[k] = m->url[k]; }
    memcpy((uint8_t *)(uintptr_t)(BT_SH_VA + BT_OB_OFF) + (c % BT_OB_N) * 64u, &r, 64);
    BAR(); C->ob_cab = c + 1;
    o->m_dicho = h; o->m_t = t;
}
static void ob_anuncio(const uint8_t *addr, int aleatoria, int tipo, const uint8_t *d, uint32_t n, int8_t rssi)
{
    if (!g_ob_quiere || rssi == 127 || rssi > 20) return;
    C->ob_anuncios = C->ob_anuncios + 1;
    uint32_t h = 2166136261u; for (int i = 0; i < 6; i++) h = (h ^ addr[i]) * 16777619u;
    h = (h ^ (uint32_t)aleatoria) * 16777619u; h ^= h >> 16;
    struct ob_ent *o = 0, *viejo = 0; uint64_t t = ahora();
    for (uint32_t k = 0; k < 8; k++) {
        struct ob_ent *x = &g_ob[(h + k) % OB_TAB];
        if (x->usado && !memcmp(x->e.addr, addr, 6) && x->e.aleatoria == aleatoria) { o = x; break; }
        if (!viejo || (!x->usado && viejo->usado) || (x->usado && viejo->usado && x->t < viejo->t)) viejo = x;
    }
    if (!o) {
        o = viejo; memset(o, 0, sizeof *o); o->usado = 1; memcpy(o->e.addr, addr, 6);
        o->e.aleatoria = (uint8_t)aleatoria; o->e.tx = 127; o->e.fab = 0xFFFF;
    }
    else if (tipo != 4 && o->t_ant && t - o->t_ant >= 18) { uint32_t g = (uint32_t)(t - o->t_ant); if (!o->hueco || g < o->hueco) o->hueco = g; }   /* 4 = respuesta de sondeo: llega pegada al anuncio */
    if (!o->hueco_t) { obs_bmeta_inicia(&o->m); o->hueco_t = t ? t : 1; }
    if (tipo != 4) o->t_ant = t ? t : 1;
    if (t - o->hueco_t >= 20000) { if (o->hueco && o->hueco < 20000) o->m.ritmo_ms = (uint16_t)o->hueco; o->hueco = 0; o->hueco_t = t; }   /* el hueco mas corto de 20 s: cada cuanto se anuncia */
    { int tx0 = 127; obs_bmeta_lee(d, n, &o->m, &tx0); if (tx0 != 127 && tx0 + 18 >= -40 && tx0 + 18 <= 20) o->e.tx = (int8_t)(tx0 + 18); }   /* Eddystone dice su intensidad a 0 m: a 1 m son 41 dB menos */
    if (tipo == 0) o->e.marcas |= BT_OB_CONECTABLE;                /* ADV_IND */
    for (uint32_t i = 0; i < n; ) {                                 /* [longitud][tipo][datos]... */
        uint32_t l = d[i]; if (!l || i + 1 + l > n) break;
        uint8_t q = d[i + 1]; const uint8_t *v = d + i + 2; uint32_t vl = l - 1;
        if ((q == 0x09 || (q == 0x08 && !o->e.nombre[0])) && vl) { uint32_t k = 0; for (; k < vl && k + 1 < sizeof o->e.nombre && v[k]; k++) o->e.nombre[k] = (char)v[k]; o->e.nombre[k] = 0; }
        else if (q == 0x0A && vl >= 1) { if ((int8_t)v[0] >= -40 && (int8_t)v[0] <= 20) o->e.tx = (int8_t)v[0]; }
        else if (q == 0x19 && vl >= 2) o->e.apar = (uint16_t)(v[0] | v[1] << 8);
        else if (q == 0x16 && vl >= 2 && v[0] == 0xAA && v[1] == 0xFE) o->e.marcas |= BT_OB_BALIZA;    /* Eddystone */
        else if (q == 0xFF && vl >= 2) {
            o->e.fab = (uint16_t)(v[0] | v[1] << 8);
            if (o->e.fab == 0x004C && vl >= 25 && v[2] == 0x02 && v[3] == 0x15) {   /* iBeacon: el ultimo byte es su intensidad a 1 m */
                o->e.marcas |= BT_OB_BALIZA; int m = (int8_t)v[24] + 59; if (m >= -40 && m <= 20) o->e.tx = (int8_t)m;
            } else if (o->e.fab == 0x004C && vl >= 3 && v[2] == 0x12) o->e.marcas |= BT_OB_LOCALIZA;
        }
        i += 1 + l;
    }
    o->suma += rssi; o->e.n++;
    if (t - o->t >= 500 || o->e.n == 0xFFFF) { ob_manda(o); o->t = t; o->suma = 0; o->e.n = 0; ob_meta(o, t); }
}

/* ---------------------------------------------------------------- eventos */
static uint16_t g_esp_op; static int g_esp_hecho; static uint8_t g_esp[260]; static uint32_t g_esp_n;   /* la orden que se espera */
static int g_inq_fin;
static uint8_t g_nombre_addr[6]; static int g_nombre_hecho;
static void le_evento(uint8_t code, const uint8_t *p, uint32_t pl);   /* SOMA_590 */
static void cl_evento(uint8_t code, const uint8_t *p, uint32_t pl);   /* SOMA_608_BLUETOOTH_AUDIO */
static void cl_acl_rx(const uint8_t *b, uint32_t n);
static void le_acl(const uint8_t *b, uint32_t n);
static void evento(const uint8_t *e, uint32_t n)
{
    if (n < 2 || n != 2u + e[1]) return;
    uint8_t code = e[0]; const uint8_t *p = e + 2; uint32_t pl = e[1];
    switch (code) {
    case 0x0E:                                                    /* Command Complete: ncmd, opcode, parametros */
        if (pl >= 3 && g_esp_op && (uint16_t)(p[1] | p[2] << 8) == g_esp_op) { g_esp_n = pl - 3; memcpy(g_esp, p + 3, g_esp_n); g_esp_hecho = 1; }
        break;
    case 0x0F:                                                    /* Command Status: estado, ncmd, opcode */
        if (pl >= 4 && g_esp_op && (uint16_t)(p[2] | p[3] << 8) == g_esp_op) { g_esp[0] = p[0]; g_esp_n = 1; g_esp_hecho = 2; }
        break;
    case 0x01: g_inq_fin = 1; break;                              /* Inquiry Complete */
    case 0x02: case 0x22: {                                       /* Inquiry Result (con o sin RSSI): campos agrupados */
        if (pl < 1) break;
        uint32_t num = p[0], res = code == 0x02 ? 2u : 1u, tam = 6u + 1u + res + 3u + 2u + (code == 0x22 ? 1u : 0u);
        if (!num || 1 + num * tam > pl) break;
        const uint8_t *dirs = p + 1, *cods = dirs + num * (7u + res), *rssis = cods + num * 5u;
        for (uint32_t i = 0; i < num; i++) {
            struct bt_disp *d = disp_de(dirs + 6 * i, 0);
            if (!d) continue;
            const uint8_t *c = cods + 3 * i;
            d->clase = (uint32_t)c[0] | (uint32_t)c[1] << 8 | (uint32_t)c[2] << 16;
            if (code == 0x22) d->rssi = (int8_t)rssis[i];
        }
        break; }
    case 0x2F:                                                    /* Extended Inquiry Result: 1, addr, psrm, res, clase, reloj, rssi, eir[240] */
        if (pl >= 15 && p[0] == 1) {
            const uint8_t *r = p + 1;
            struct bt_disp *d = disp_de(r, 0);
            if (!d) break;
            d->clase = (uint32_t)r[8] | (uint32_t)r[9] << 8 | (uint32_t)r[10] << 16; d->rssi = (int8_t)r[13];
            lee_ad(d, r + 14, pl - 15);
        }
        break;
    case 0x07:                                                    /* Remote Name Request Complete: estado, addr, nombre[248] */
        if (pl >= 7) {
            if (p[0] == 0) { struct bt_disp *d = disp_de(p + 1, 0); if (d) pon_nombre(d, p + 7, pl - 7, 1); }
            memcpy(g_nombre_addr, p + 1, 6); g_nombre_hecho = 1;
        }
        break;
    case 0x3E:                                                    /* LE Meta */
        if (pl >= 2 && p[0] == 0x02) {                            /* Advertising Report: los campos van agrupados por campo */
            uint32_t num = p[1];
            if (!num || num > 25) break;
            const uint8_t *q = p + 2; uint32_t rest = pl - 2;
            if (rest < num * 10) break;
            const uint8_t *tipo_dir = q + num, *dirs = q + 2 * num, *lens = q + 8 * num, *datos = q + 9 * num;
            uint32_t tot = 0; for (uint32_t i = 0; i < num; i++) tot += lens[i];
            if (9 * num + tot + num > rest) break;
            const uint8_t *rssis = datos + tot; uint32_t off = 0;
            for (uint32_t i = 0; i < num; i++) {
                ob_anuncio(dirs + 6 * i, tipo_dir[i] & 1, q[i], datos + off, lens[i], (int8_t)rssis[i]);   /* SOMA_1064_OBS_BLUETOOTH */
                struct bt_disp *d = C->estado == BT_E_BUSCANDO ? disp_de(dirs + 6 * i, (uint8_t)(tipo_dir[i] & 1 ? 2 : 1)) : 0;   /* fuera de una busqueda, la lista no cambia: su indice es el que se empareja */
                if (d) { d->rssi = (int8_t)rssis[i]; lee_ad(d, datos + off, lens[i]); }
                off += lens[i];
            }
        }
        break;
    default: break;
    }
    le_evento(code, p, pl);
    cl_evento(code, p, pl);                                       /* SOMA_608_BLUETOOTH_AUDIO */
}
static void atiende(uint32_t ms)
{
    int n = recibe(ms);
    if (n > 0 && g_pt == BT_T_EVT) evento(g_pk, (uint32_t)n);
    else if (n > 0 && g_pt == BT_T_ACL) le_acl(g_pk, (uint32_t)n);
}
/* una orden HCI y su respuesta. Devuelve el estado (primer byte de la respuesta), o -1 si no llega. rsp: el resto de parametros */
static int orden_ex(uint8_t tipo, uint16_t op, const uint8_t *par, uint32_t pl, uint8_t *rsp, uint32_t cap, uint32_t ms)
{
    uint8_t b[260];
    if (pl > 255) return -1;
    b[0] = (uint8_t)op; b[1] = (uint8_t)(op >> 8); b[2] = (uint8_t)pl;
    if (pl) memcpy(b + 3, par, pl);
    g_esp_op = op; g_esp_hecho = 0;
    if (manda(tipo, b, 3 + pl)) { g_esp_op = 0; return -1; }
    uint64_t t0 = ahora();
    while (!g_esp_hecho && ahora() - t0 < ms) { atiende(50); if (C->cmd == BT_C_FIN && C->seq != C->hecho) break; }
    g_esp_op = 0;
    if (!g_esp_hecho) return -1;
    if (rsp && cap) { uint32_t k = g_esp_n > cap ? cap : g_esp_n; memcpy(rsp, g_esp, k); }
    return g_esp_n ? g_esp[0] : 0;
}
static int orden(uint16_t op, const uint8_t *par, uint32_t pl, uint8_t *rsp, uint32_t cap) { return orden_ex(BT_T_CMD, op, par, pl, rsp, cap, 3000); }

/* ---------------------------------------------------------------- Intel 8265: firmware */
struct intel_ver { uint8_t status, hw_platform, hw_variant, hw_revision, fw_variant, fw_revision, fw_build_num, fw_build_ww, fw_build_yy, fw_patch_num; };
static int lee_version(struct intel_ver *v) { uint8_t r[16]; memset(r, 0, sizeof r); int s = orden(0xFC05, 0, 0, r, sizeof r); memcpy(v, r, sizeof *v); return s; }
/* ================================================================ SOMA_590_BLUETOOTH_LE: conexiones de bajo consumo
 * Como central: crear la conexion, emparejar (SMP legacy Just Works, el dispositivo reparte su clave), cifrar y montar el HID por
 * GATT (ATT_MTU 23: cada PDU cabe en un paquete ACL LE de 27 bytes, sin trocear). */
#define LE_MAX 4
#define LE_REP 8
struct le_rep { uint16_t h; uint8_t id, tipo; };                /* tipo 1 teclado, 2 raton */
struct le_con {
    int usado; uint16_t handle; uint8_t addr[6], tipo_dir; int vinc;   /* vinc: indice en C->vinc (-1 = aun no) */
    int cifrado, listo;
    uint8_t acl[600]; uint32_t acln, aclt;                          /* L2CAP a medio recomponer */
    uint8_t att[64]; int attn; uint8_t att_esp;                     /* respuesta ATT que se espera (opcode) */
    uint8_t smp[72]; int smpn;                                       /* el PDU SMP que se acaba de sacar de la cola (la clave publica: 65) */
    uint8_t smpq[4][72]; uint8_t smpl[4]; int smpqn;                /* SOMA_591: los que han llegado y aun no se han mirado */
    uint8_t ltk[16], rnd[8]; uint16_t ediv; int llave;              /* lo que reparte al emparejar */
    struct le_rep rep[LE_REP]; int nrep;
    struct bt_kbd_map km; struct hid_mouse_map mm;
    uint8_t prev_kb[8];
};
static struct le_con g_le[LE_MAX];
static int g_creando;                                               /* hay un LE Create Connection en marcha */
static int g_conn_hecha; static uint8_t g_conn_st; static uint8_t g_conn_addr[6];   /* el ultimo Connection Complete */
static int g_enc_hecho; static uint16_t g_enc_h; static uint8_t g_enc_st;
static uint8_t g_rng_k[16], g_rng_c[16];
void rng_bytes(void *o, size_t n);
static void azar(uint8_t *o, uint32_t n);
void rng_bytes(void *o, size_t n) { azar((uint8_t *)o, (uint32_t)n); }   /* tlscrypto.c lo enlaza */
static void azar(uint8_t *o, uint32_t n)
{
    while (n) {
        for (int i = 0; i < 16; i++) if (++g_rng_c[i]) break;
        uint8_t b[16]; bt_e(g_rng_k, g_rng_c, b);
        uint32_t k = n > 16 ? 16 : n; memcpy(o, b, k); o += k; n -= k;
    }
}
static struct le_con *con_h(uint16_t h) { for (int i = 0; i < LE_MAX; i++) if (g_le[i].usado && g_le[i].handle == h) return &g_le[i]; return 0; }
static int vinc_de(const uint8_t a[6]) { for (uint32_t i = 0; i < C->nvinc && i < BT_MAX_VINC; i++) if (!memcmp(C->vinc[i].addr, a, 6)) return (int)i; return -1; }
static void mete_ev(const struct bt_in_ev *e)
{
    BAR();
    uint32_t h = C->in_head, t = C->in_tail;
    if (h - t >= BT_IN_N) return;                                   /* el nucleo no da abasto: se pierde */
    memcpy((uint8_t *)(uintptr_t)(BT_SH_VA + BT_IN_OFF) + (h % BT_IN_N) * 16u, e, 16);
    BAR(); C->in_head = h + 1;
}

/* ---- enviar por L2CAP: en trozos de 27 bytes (el minimo de LE; SOMA_591: la clave publica no cabe en uno) */
static int l2cap(struct le_con *c, uint16_t cid, const uint8_t *p, uint32_t n)
{
    uint8_t pdu[96], b[36];
    if (n + 4 > sizeof pdu) return -1;
    pdu[0] = (uint8_t)n; pdu[1] = (uint8_t)(n >> 8); pdu[2] = (uint8_t)cid; pdu[3] = (uint8_t)(cid >> 8);
    memcpy(pdu + 4, p, n);
    for (uint32_t o = 0; o < n + 4; o += 27) {
        uint32_t k = n + 4 - o > 27 ? 27 : n + 4 - o;
        b[0] = (uint8_t)c->handle; b[1] = (uint8_t)((c->handle >> 8 & 0x0F) | (o ? 0x10 : 0x00));   /* PB 00 primero, 01 sigue */
        b[2] = (uint8_t)k; b[3] = 0;
        memcpy(b + 4, pdu + o, k);
        if (manda(BT_T_ACL, b, k + 4)) return -1;
    }
    return 0;
}
/* ---- lo que llega */
static void hid_informe(struct le_con *c, uint16_t h, const uint8_t *v, uint32_t n)
{
    for (int i = 0; i < c->nrep; i++) {
        if (c->rep[i].h != h) continue;
        int vi = c->vinc;
        if (vi >= 0 && vi < BT_MAX_VINC) C->informes[vi]++;
        struct bt_in_ev e; memset(&e, 0, sizeof e); e.disp = (uint8_t)(vi < 0 ? 0 : vi);
        if (c->rep[i].tipo == 1) {
            if (!bt_kbd_boot(&c->km, v, n, e.kb)) return;
            e.tipo = 1; mete_ev(&e);
        } else if (c->rep[i].tipo == 2) {
            uint8_t b[72]; uint32_t k = 0;
            if (c->mm.has_id) b[k++] = c->rep[i].id;
            if (n > sizeof b - k) n = sizeof b - k;
            memcpy(b + k, v, n);
            struct hid_mouse m;
            if (!hid_mouse_parse_map(&c->mm, b, k + n, &m)) return;
            e.tipo = 2; e.dx = m.dx; e.dy = m.dy; e.rueda = m.wheel; e.botones = m.buttons;
            mete_ev(&e);
        }
        return;
    }
}
static void att_rx(struct le_con *c, const uint8_t *p, uint32_t n)
{
    if (!n) return;
    uint8_t op = p[0];
    if (op == 0x1B || op == 0x1D) {                                 /* notificacion o indicacion */
        if (n >= 3) hid_informe(c, (uint16_t)(p[1] | p[2] << 8), p + 3, n - 3);
        if (op == 0x1D) { uint8_t cf = 0x1E; l2cap(c, 4, &cf, 1); }
        return;
    }
    if (op == 0x02) { uint8_t r[3] = { 0x03, 23, 0 }; l2cap(c, 4, r, 3); return; }   /* MTU: nos quedamos en 23 */
    if (c->att_esp && (op == c->att_esp || op == 0x01)) {
        uint32_t k = n > sizeof c->att ? sizeof c->att : n;
        memcpy(c->att, p, k); c->attn = (int)k; c->att_esp = 0;
        return;
    }
    if (!(op & 1) && op != 0x52 && op != 0xD2 && n >= 1) {          /* una peticion para nuestro servidor GATT: no tenemos nada */
        uint16_t h = n >= 3 ? (uint16_t)(p[1] | p[2] << 8) : 0;
        uint8_t err = (op == 0x04 || op == 0x06 || op == 0x08 || op == 0x10) ? 0x0A : 0x06;
        uint8_t r[5] = { 0x01, op, (uint8_t)h, (uint8_t)(h >> 8), err };
        l2cap(c, 4, r, 5);
    }
}
static void smp_rx(struct le_con *c, const uint8_t *p, uint32_t n)
{
    if (!n) return;
    if (p[0] == 0x06 && n >= 17) { memcpy(c->ltk, p + 1, 16); c->llave |= 1; return; }        /* Encryption Information */
    if (p[0] == 0x07 && n >= 11) { c->ediv = (uint16_t)(p[1] | p[2] << 8); memcpy(c->rnd, p + 3, 8); c->llave |= 2; return; }   /* Master Identification */
    if (p[0] == 0x08 || p[0] == 0x09) return;                       /* IRK y direccion de identidad: no se usan aun */
    uint32_t k = n > sizeof c->smp ? sizeof c->smp : n;
    if (c->smpqn == 4) return;
    memcpy(c->smpq[c->smpqn], p, k); c->smpl[c->smpqn] = (uint8_t)k; c->smpqn++;
}
static void sig_rx(struct le_con *c, const uint8_t *p, uint32_t n)
{
    if (n < 4) return;
    uint8_t code = p[0], id = p[1];
    if (code == 0x12 && n >= 12) {                                  /* Connection Parameter Update Request: se acepta */
        uint8_t r[6] = { 0x13, id, 2, 0, 0, 0 }; l2cap(c, 5, r, 6);
        uint8_t u[14]; u[0] = (uint8_t)c->handle; u[1] = (uint8_t)(c->handle >> 8); memcpy(u + 2, p + 4, 8); memset(u + 10, 0, 4);
        uint8_t b[17] = { 0x13, 0x20, 14 }; memcpy(b + 3, u, 14); manda(BT_T_CMD, b, 17);   /* LE Connection Update (sin esperar) */
    } else if (!(code & 1) || code == 0x01) {
        if (code != 0x01) { uint8_t r[6] = { 0x01, id, 2, 0, 0, 0 }; l2cap(c, 5, r, 6); }   /* Command Reject: no entendida */
    }
}
static void le_acl(const uint8_t *b, uint32_t n)
{
    if (n < 4) return;
    uint16_t h = (uint16_t)(b[0] | b[1] << 8) & 0x0FFF; uint8_t pb = (b[1] >> 4) & 3;
    uint32_t l = (uint32_t)(b[2] | b[3] << 8);
    if (l + 4 != n) return;
    struct le_con *c = con_h(h);
    if (!c) { cl_acl_rx(b, n); return; }                            /* SOMA_608: del clasico */
    if (pb != 1) { c->acln = 0; c->aclt = 0; }
    if (c->acln + l > sizeof c->acl) { c->acln = 0; return; }
    memcpy(c->acl + c->acln, b + 4, l); c->acln += l;
    if (c->acln < 4) return;
    uint32_t pl = (uint32_t)(c->acl[0] | c->acl[1] << 8); uint16_t cid = (uint16_t)(c->acl[2] | c->acl[3] << 8);
    if (c->acln < pl + 4) return;
    if (c->acln == pl + 4) {
        if (cid == 4) att_rx(c, c->acl + 4, pl);
        else if (cid == 6) smp_rx(c, c->acl + 4, pl);
        else if (cid == 5) sig_rx(c, c->acl + 4, pl);
    }
    c->acln = 0;
}
static void le_evento(uint8_t code, const uint8_t *p, uint32_t pl)
{
    if (code == 0x3E && pl >= 19 && p[0] == 0x01) {                 /* LE Connection Complete */
        g_conn_hecha = 1; g_conn_st = p[1]; memcpy(g_conn_addr, p + 6, 6); g_creando = 0;
        if (p[1] == 0) {
            struct le_con *c = 0; for (int i = 0; i < LE_MAX; i++) if (!g_le[i].usado) { c = &g_le[i]; break; }
            uint16_t h = (uint16_t)(p[2] | p[3] << 8) & 0x0FFF;
            if (!c) { uint8_t d[3] = { (uint8_t)h, (uint8_t)(h >> 8), 0x13 }; uint8_t b[6] = { 0x06, 0x04, 3 }; memcpy(b + 3, d, 3); manda(BT_T_CMD, b, 6); return; }
            memset(c, 0, sizeof *c); c->usado = 1; c->handle = h; c->tipo_dir = p[5] & 1; memcpy(c->addr, p + 6, 6); c->vinc = vinc_de(c->addr);
            if (c->vinc >= 0) C->conectado[c->vinc] = 1;
        }
    } else if (code == 0x3E && pl >= 11 && p[0] == 0x06) {          /* LE Remote Connection Parameter Request: se acepta */
        uint8_t b[17] = { 0x20, 0x20, 14 }; memcpy(b + 3, p + 1, 10); memset(b + 13, 0, 4); manda(BT_T_CMD, b, 17);
    } else if (code == 0x05 && pl >= 4) {                           /* Disconnection Complete */
        struct le_con *c = con_h((uint16_t)(p[1] | p[2] << 8) & 0x0FFF);
        if (c) { if (c->vinc >= 0) C->conectado[c->vinc] = 0; c->usado = 0; }
    } else if (code == 0x08 && pl >= 4) {                           /* Encryption Change */
        g_enc_hecho = 1; g_enc_st = p[0]; g_enc_h = (uint16_t)(p[1] | p[2] << 8) & 0x0FFF;
        struct le_con *c = con_h(g_enc_h); if (c && p[0] == 0 && p[3]) c->cifrado = 1;
    }
}

/* ---- esperas */
static int espera_att(struct le_con *c, uint8_t esp, uint32_t ms)
{
    uint64_t t0 = ahora();
    while (c->usado && c->att_esp && ahora() - t0 < ms) atiende(50);
    if (c->att_esp || !c->usado) { c->att_esp = 0; return -1; }
    if (c->att[0] == 0x01) return c->attn >= 5 ? -(int)c->att[4] : -255;   /* Error Response: -codigo */
    return c->att[0] == esp ? c->attn : -255;
}
static int att_pide(struct le_con *c, const uint8_t *q, uint32_t n, uint8_t esp)
{
    c->att_esp = esp; c->attn = 0;
    if (l2cap(c, 4, q, n)) { c->att_esp = 0; return -1; }
    return espera_att(c, esp, 5000);
}
static int espera_smp(struct le_con *c, uint8_t code, uint32_t ms)
{
    uint64_t t0 = ahora();
    c->smpn = 0;
    while (c->usado && ahora() - t0 < ms) {
        if (c->smpqn) {                                             /* el siguiente, en orden de llegada */
            memcpy(c->smp, c->smpq[0], c->smpl[0]); c->smpn = c->smpl[0];
            for (int i = 1; i < c->smpqn; i++) { memcpy(c->smpq[i - 1], c->smpq[i], c->smpl[i]); c->smpl[i - 1] = c->smpl[i]; }
            c->smpqn--;
            return c->smp[0] == code ? 0 : c->smp[0] == 0x05 ? -(c->smpn > 1 ? c->smp[1] : 1) - 100 : -1;
        }
        atiende(50);
    }
    return -1;
}
static int cifra(struct le_con *c, const uint8_t ltk[16], const uint8_t rnd[8], uint16_t ediv)
{
    uint8_t b[31] = { 0x19, 0x20, 28 };
    b[3] = (uint8_t)c->handle; b[4] = (uint8_t)(c->handle >> 8); memcpy(b + 5, rnd, 8); b[13] = (uint8_t)ediv; b[14] = (uint8_t)(ediv >> 8); memcpy(b + 15, ltk, 16);
    g_enc_hecho = 0;
    g_esp_op = 0x2019; g_esp_hecho = 0;
    if (manda(BT_T_CMD, b, sizeof b)) return -1;
    uint64_t t0 = ahora();
    while (c->usado && ahora() - t0 < 8000 && !(g_enc_hecho && g_enc_h == c->handle)) { atiende(50); if (g_esp_hecho == 2 && g_esp[0]) break; }
    g_esp_op = 0;
    memset(b, 0, sizeof b);
    return c->cifrado ? 0 : -1;
}

/* ---- emparejar (SMP). Pedimos LE Secure Connections (ECDH P-256) y, si el dispositivo no lo sabe, "legacy". Nuestra E/S: solo
 * pantalla: con un teclado se elige el codigo de 6 cifras (lo mostramos y se teclea en el), con lo demas Just Works. */
static void da_vuelta(uint8_t *d, const uint8_t *s, int n) { for (int i = 0; i < n; i++) d[i] = s[n - 1 - i]; }
static int smp_pdu(struct le_con *c, const uint8_t *p, uint32_t n, uint8_t esp, uint32_t esp_n, uint32_t ms)
{
    if (p && l2cap(c, 6, p, n)) return -1;
    if (espera_smp(c, esp, ms) || (uint32_t)c->smpn < esp_n) return -1;
    return 0;
}
static uint32_t g_clave;
static void muestra_clave(uint32_t k) { g_clave = k; C->clave = k; BAR(); C->clave_seq = C->clave_seq + 1; }
static int empareja_sc(struct le_con *c, const uint8_t preq[7], const uint8_t pres[7], int con_clave, uint8_t ltk[16])
{
    uint8_t priv[32], pka[64], pkb[64], dh[64], b[65];
    do { azar(priv, 32); priv[0] &= 0x7F; } while (!x509_p256_mul(priv, 0, pka));      /* menor que n: el bit alto fuera basta */
    paso("emparejando (Secure Connections)");
    b[0] = 0x0C; da_vuelta(b + 1, pka, 32); da_vuelta(b + 33, pka + 32, 32);
    if (smp_pdu(c, b, 65, 0x0C, 65, 15000)) { falla("el dispositivo no mando su clave publica"); return -1; }
    da_vuelta(pkb, c->smp + 1, 32); da_vuelta(pkb + 32, c->smp + 33, 32);
    if (!memcmp(pka, pkb, 64)) { falla("el dispositivo devolvio nuestra propia clave"); return -1; }
    if (!x509_p256_mul(priv, pkb, dh)) { uint8_t f[2] = { 0x05, 0x0B }; l2cap(c, 6, f, 2); falla("la clave publica del dispositivo no es valida"); return -1; }
    memset(priv, 0, 32);
    uint8_t na[16], nb[16], ra[16], rb[16], cb[16], chk[16];
    memset(ra, 0, 16); memset(rb, 0, 16);
    if (!con_clave) {                                               /* Just Works: el dispositivo se compromete primero */
        if (espera_smp(c, 0x03, 15000) || c->smpn < 17) { falla("el dispositivo no mando su confirmacion"); return -1; }
        da_vuelta(cb, c->smp + 1, 16);
        azar(na, 16); b[0] = 0x04; da_vuelta(b + 1, na, 16);
        if (smp_pdu(c, b, 17, 0x04, 17, 15000)) { falla("el dispositivo no mando su numero aleatorio"); return -1; }
        da_vuelta(nb, c->smp + 1, 16);
        bt_f4(pkb, pka, nb, 0, chk);
        if (memcmp(chk, cb, 16)) { uint8_t f[2] = { 0x05, 0x04 }; l2cap(c, 6, f, 2); falla("la confirmacion del dispositivo no cuadra"); return -1; }
    } else {                                                        /* codigo: 20 vueltas, un bit cada una */
        uint32_t k; azar((uint8_t *)&k, 4); k %= 1000000u;
        muestra_clave(k);
        paso("esperando a que se teclee el codigo");
        for (int i = 0; i < 20; i++) {
            uint8_t r = (uint8_t)(0x80 | ((k >> i) & 1)), ca[16];
            azar(na, 16); bt_f4(pka, pkb, na, r, ca);
            b[0] = 0x03; da_vuelta(b + 1, ca, 16);
            if (smp_pdu(c, b, 17, 0x03, 17, i ? 15000 : 60000)) { falla(i ? "el dispositivo dejo de contestar" : "no se tecleo el codigo a tiempo"); return -1; }
            da_vuelta(cb, c->smp + 1, 16);
            b[0] = 0x04; da_vuelta(b + 1, na, 16);
            if (smp_pdu(c, b, 17, 0x04, 17, 15000)) { falla("el dispositivo dejo de contestar"); return -1; }
            da_vuelta(nb, c->smp + 1, 16);
            bt_f4(pkb, pka, nb, r, chk);
            if (memcmp(chk, cb, 16)) { uint8_t f[2] = { 0x05, 0x04 }; l2cap(c, 6, f, 2); falla("el codigo tecleado no es el bueno"); return -1; }
        }
        ra[12] = (uint8_t)(k >> 24); ra[13] = (uint8_t)(k >> 16); ra[14] = (uint8_t)(k >> 8); ra[15] = (uint8_t)k;
        memcpy(rb, ra, 16);
        muestra_clave(0);
    }
    uint8_t A[7], B[7], mk[16], ea[16], ioa[3] = { preq[3], preq[2], preq[1] }, iob[3] = { pres[3], pres[2], pres[1] };
    A[0] = 0; da_vuelta(A + 1, C->bdaddr, 6); B[0] = c->tipo_dir; da_vuelta(B + 1, c->addr, 6);
    bt_f5(dh, na, nb, A, B, mk, ltk);
    memset(dh, 0, 64);
    bt_f6(mk, na, nb, rb, ioa, A, B, ea);
    b[0] = 0x0D; da_vuelta(b + 1, ea, 16);
    if (smp_pdu(c, b, 17, 0x0D, 17, 15000)) { falla("el dispositivo no mando su comprobacion"); return -1; }
    bt_f6(mk, nb, na, ra, iob, B, A, chk);
    uint8_t eb[16]; da_vuelta(eb, c->smp + 1, 16);
    memset(mk, 0, 16);
    if (memcmp(chk, eb, 16)) { uint8_t f[2] = { 0x05, 0x0B }; l2cap(c, 6, f, 2); falla("la comprobacion del dispositivo no cuadra"); return -1; }
    uint8_t aire[16]; da_vuelta(aire, ltk, 16); memcpy(ltk, aire, 16);    /* para el controlador, en el orden del aire */
    return 0;
}
static int empareja_smp(struct le_con *c)
{
    uint8_t preq[7] = { 0x01, 0x00, 0x00, 0x0D, 16, 0x00, 0x01 };   /* solo pantalla, sin OOB, vincular + MITM + SC, 16 bytes, no damos llaves */
    uint8_t pres[7], k[16], stk[16];
    memset(k, 0, 16);
    c->smpn = 0; c->smpqn = 0;
    paso("emparejando (SMP)");
    if (smp_pdu(c, preq, 7, 0x02, 7, 8000)) { falla("el dispositivo no acepto el emparejamiento"); return -1; }
    memcpy(pres, c->smp, 7);
    if (pres[1] > 4 || pres[4] < 7 || pres[4] > 16) { falla("respuesta de emparejamiento no valida"); return -1; }
    int con_clave = (pres[1] == 2 || pres[1] == 4) && ((preq[3] | pres[3]) & 0x04);   /* el dispositivo teclea y alguien pide MITM */
    uint8_t cero[8]; memset(cero, 0, 8);
    c->llave = 0;
    if (pres[3] & 0x08) {                                           /* los dos saben Secure Connections */
        if (empareja_sc(c, preq, pres, con_clave, stk)) return -1;
        for (int i = pres[4]; i < 16; i++) stk[i] = 0;
        if (cifra(c, stk, cero, 0)) { falla("no se pudo cifrar el enlace"); return -1; }
        memcpy(c->ltk, stk, 16); memset(c->rnd, 0, 8); c->ediv = 0; c->llave = 3;   /* la LTK es la de f5 */
        memset(stk, 0, 16);
        return 0;
    }
    uint8_t mr[16], mc[16], sc[16], sr[16];
    if (con_clave) {                                                /* legacy con codigo: TK = el codigo */
        uint32_t kk; azar((uint8_t *)&kk, 4); kk %= 1000000u;
        k[0] = (uint8_t)kk; k[1] = (uint8_t)(kk >> 8); k[2] = (uint8_t)(kk >> 16); k[3] = (uint8_t)(kk >> 24);
        muestra_clave(kk);
    }
    azar(mr, 16);
    bt_c1(k, mr, preq, pres, 0, C->bdaddr, c->tipo_dir, c->addr, mc);
    uint8_t b[17]; b[0] = 0x03; memcpy(b + 1, mc, 16);
    if (smp_pdu(c, b, 17, 0x03, 17, con_clave ? 60000 : 8000)) { falla(con_clave ? "no se tecleo el codigo a tiempo" : "el dispositivo no mando su confirmacion"); return -1; }
    memcpy(sc, c->smp + 1, 16);
    b[0] = 0x04; memcpy(b + 1, mr, 16);
    if (smp_pdu(c, b, 17, 0x04, 17, 8000)) { falla("el dispositivo no mando su numero aleatorio"); return -1; }
    memcpy(sr, c->smp + 1, 16);
    uint8_t chk[16]; bt_c1(k, sr, preq, pres, 0, C->bdaddr, c->tipo_dir, c->addr, chk);
    if (con_clave) muestra_clave(0);
    if (memcmp(chk, sc, 16)) { uint8_t f[2] = { 0x05, 0x04 }; l2cap(c, 6, f, 2); falla(con_clave ? "el codigo tecleado no es el bueno" : "la confirmacion del dispositivo no cuadra"); return -1; }
    bt_s1(k, sr, mr, stk);
    memset(k, 0, 16);
    for (int i = pres[4]; i < 16; i++) stk[i] = 0;                  /* clave de menos de 16 bytes */
    if (cifra(c, stk, cero, 0)) { falla("no se pudo cifrar el enlace"); return -1; }
    memset(stk, 0, 16);
    if (pres[6] & 1) { uint64_t t0 = ahora(); while (c->usado && (c->llave & 3) != 3 && ahora() - t0 < 5000) atiende(50); }
    return 0;
}

/* ---- GATT: el servicio HID */
static int lee_largo(struct le_con *c, uint16_t h, uint8_t *o, uint32_t cap)
{
    uint8_t q[5] = { 0x0A, (uint8_t)h, (uint8_t)(h >> 8) };
    int r = att_pide(c, q, 3, 0x0B);
    if (r < 1) return r < 0 ? r : -1;
    uint32_t n = (uint32_t)r - 1; if (n > cap) n = cap;
    memcpy(o, c->att + 1, n);
    while (r == 23 && n < cap) {                                    /* llena: puede haber mas */
        q[0] = 0x0C; q[3] = (uint8_t)n; q[4] = (uint8_t)(n >> 8);
        r = att_pide(c, q, 5, 0x0D);
        if (r < 1) break;
        uint32_t k = (uint32_t)r - 1; if (n + k > cap) k = cap - n;
        memcpy(o + n, c->att + 1, k); n += k;
    }
    return (int)n;
}
static int monta_hid(struct le_con *c)
{
    paso("buscando el servicio HID (GATT)");
    uint16_t hs = 0, he = 0, start = 1;
    while (start && !hs) {                                         /* servicios primarios */
        uint8_t q[7] = { 0x10, (uint8_t)start, (uint8_t)(start >> 8), 0xFF, 0xFF, 0x00, 0x28 };
        int r = att_pide(c, q, 7, 0x11);
        if (r < 2) break;
        uint32_t l = c->att[1]; if (l != 6) break;
        uint16_t last = 0;
        for (uint32_t o = 2; o + 6 <= (uint32_t)r; o += 6) {
            uint16_t a = (uint16_t)(c->att[o] | c->att[o + 1] << 8), e = (uint16_t)(c->att[o + 2] | c->att[o + 3] << 8), u = (uint16_t)(c->att[o + 4] | c->att[o + 5] << 8);
            if (u == 0x1812 && !hs) { hs = a; he = e; }
            last = e;
        }
        start = last == 0xFFFF || last < start ? 0 : (uint16_t)(last + 1);
    }
    if (!hs) { falla("no es un teclado ni un raton (sin servicio HID)"); return -1; }
    struct { uint16_t decl, val, uuid; uint8_t prop; } ch[24]; int nch = 0;
    start = hs;
    while (start && start <= he && nch < 24) {                     /* caracteristicas */
        uint8_t q[7] = { 0x08, (uint8_t)start, (uint8_t)(start >> 8), (uint8_t)he, (uint8_t)(he >> 8), 0x03, 0x28 };
        int r = att_pide(c, q, 7, 0x09);
        if (r < 2 || c->att[1] != 7) break;
        uint16_t last = 0;
        for (uint32_t o = 2; o + 7 <= (uint32_t)r && nch < 24; o += 7) {
            ch[nch].decl = (uint16_t)(c->att[o] | c->att[o + 1] << 8); ch[nch].prop = c->att[o + 2];
            ch[nch].val = (uint16_t)(c->att[o + 3] | c->att[o + 4] << 8); ch[nch].uuid = (uint16_t)(c->att[o + 5] | c->att[o + 6] << 8);
            last = ch[nch].decl; nch++;
        }
        start = last < start ? 0 : (uint16_t)(last + 1);
    }
    static uint8_t mapa[512]; int nm = -1;
    for (int i = 0; i < nch; i++) if (ch[i].uuid == 0x2A4B) { nm = lee_largo(c, ch[i].val, mapa, sizeof mapa); break; }
    if (nm <= 0) { falla("no se pudo leer el Report Map"); return -1; }
    int hay_k = bt_kbd_map_parse(mapa, (uint32_t)nm, &c->km), hay_m = hid_mouse_map_parse(mapa, (uint32_t)nm, &c->mm);
    if (!hay_k && !hay_m) { falla("Report Map sin teclado ni raton"); return -1; }
    c->nrep = 0;
    for (int i = 0; i < nch && c->nrep < LE_REP; i++) {
        if (ch[i].uuid != 0x2A4D || !(ch[i].prop & 0x10)) continue;  /* informes con notificacion */
        uint16_t fin = (uint16_t)(i + 1 < nch ? ch[i + 1].decl - 1 : he), cccd = 0, rref = 0;
        uint16_t a = (uint16_t)(ch[i].val + 1);
        while (a && a <= fin) {                                     /* sus descriptores */
            uint8_t q[5] = { 0x04, (uint8_t)a, (uint8_t)(a >> 8), (uint8_t)fin, (uint8_t)(fin >> 8) };
            int r = att_pide(c, q, 5, 0x05);
            if (r < 2 || c->att[1] != 1) break;
            uint16_t last = 0;
            for (uint32_t o = 2; o + 4 <= (uint32_t)r; o += 4) {
                uint16_t h = (uint16_t)(c->att[o] | c->att[o + 1] << 8), u = (uint16_t)(c->att[o + 2] | c->att[o + 3] << 8);
                if (u == 0x2902) cccd = h; else if (u == 0x2908) rref = h;
                last = h;
            }
            a = last < a ? 0 : (uint16_t)(last + 1);
        }
        uint8_t ref[2] = { 0, 1 };
        if (rref) { uint8_t t[8]; if (lee_largo(c, rref, t, sizeof t) >= 2) { ref[0] = t[0]; ref[1] = t[1]; } }
        if (ref[1] != 1 || !cccd) continue;                         /* solo los de entrada */
        uint8_t tipo = (hay_k && (!c->km.has_id || c->km.id == ref[0])) ? 1 : (hay_m && (!c->mm.has_id || c->mm.id == ref[0])) ? 2 : 0;
        if (!tipo) continue;
        uint8_t w[5] = { 0x12, (uint8_t)cccd, (uint8_t)(cccd >> 8), 0x01, 0x00 };
        if (att_pide(c, w, 5, 0x13) < 0) continue;
        c->rep[c->nrep].h = ch[i].val; c->rep[c->nrep].id = ref[0]; c->rep[c->nrep].tipo = tipo; c->nrep++;
    }
    if (!c->nrep) { falla("el dispositivo no dejo activar sus informes"); return -1; }
    for (int i = 0; i < nch; i++) if (ch[i].uuid == 0x2A4E) { uint8_t w[4] = { 0x52, (uint8_t)ch[i].val, (uint8_t)(ch[i].val >> 8), 0x01 }; l2cap(c, 4, w, 4); }   /* modo report */
    c->listo = 1;
    return (hay_k ? 1 : 0) | (hay_m ? 2 : 0);
}

#include "bt_clasico.inc"                                          /* SOMA_608_BLUETOOTH_AUDIO */

/* ---- crear conexiones */
/* SOMA_1064_OBS_BLUETOOTH: parar y volver a poner la exploracion pasiva (con otra exploracion o una conexion a medias no se puede) */
static void ob_para(void)
{
    if (!g_ob_on) return;
    static const uint8_t off[2] = { 0, 0 }; (void)orden(0x200C, off, 2, 0, 0);
    g_ob_on = 0; C->ob_on = 0;
}
static void ob_mantiene(void)
{
    if (!g_ob_quiere) { ob_para(); return; }
    if (g_ob_on || C->estado != BT_E_LISTO || ahora() - g_ob_t < 2000) return;
    g_ob_t = ahora();
    /* pasiva; 60 ms de cada 100, y el resto para el Wi-Fi y el sonido. SOMA_1066_OBS_NOMBRES: solo si la persona lo pide, activa: a cada
     * aparato que se anuncia se le pide su respuesta de sondeo, donde suele ir el nombre. Eso si emite */
    uint8_t par[7] = { (uint8_t)(g_ob_quiere == 2 ? 0x01 : 0x00), 0xA0, 0x00, 0x60, 0x00, 0x00, 0x00 };
    static const uint8_t on[2] = { 0x01, 0x00 };                    /* con repetidos: cada anuncio es una medida */
    if (orden(0x200B, par, 7, 0, 0) == 0 && orden(0x200C, on, 2, 0, 0) == 0) { g_ob_on = 1; C->ob_on = (uint32_t)g_ob_quiere; }
}
static void cancela_creacion(void)
{
    if (!g_creando) return;
    g_conn_hecha = 0;
    (void)orden(0x200E, 0, 0, 0, 0);
    uint64_t t0 = ahora();
    while (g_creando && !g_conn_hecha && ahora() - t0 < 2000) atiende(50);
    g_creando = 0;
}
static int crea(const uint8_t addr[6], uint8_t tipo, int lista_blanca)
{
    uint8_t b[25] = { 0x60, 0x00, 0x30, 0x00, (uint8_t)(lista_blanca ? 1 : 0), tipo, 0, 0, 0, 0, 0, 0, 0x00,
                      0x06, 0x00, 0x0C, 0x00, 0x00, 0x00, 0xF4, 0x01, 0x00, 0x00, 0x00, 0x00 };   /* 7,5-15 ms, latencia 0, 5 s */
    if (!lista_blanca) memcpy(b + 6, addr, 6);
    g_conn_hecha = 0;
    if (orden(0x200D, b, 25, 0, 0) != 0) return -1;
    g_creando = 1;
    return 0;
}
static int conectados(void) { int n = 0; for (int i = 0; i < LE_MAX; i++) if (g_le[i].usado) n++; return n; }
static uint64_t g_rearma_t;
static void rearma(void)                                            /* los vinculados que no estan: que se conecten solos */
{
    if (g_creando || C->estado != BT_E_LISTO || !C->nvinc || conectados() >= LE_MAX) return;
    int falta = 0;
    for (uint32_t i = 0; i < C->nvinc; i++) if (!C->conectado[i] && C->vinc[i].tipo_dir != BT_DIR_CLASICO) falta = 1;   /* SOMA_608: solo LE */
    if (!falta || ahora() - g_rearma_t < 2000) return;
    g_rearma_t = ahora();
    (void)orden(0x2010, 0, 0, 0, 0);                                /* LE Clear White List */
    for (uint32_t i = 0; i < C->nvinc; i++) {
        if (C->conectado[i] || C->vinc[i].tipo_dir == BT_DIR_CLASICO) continue;
        uint8_t w[7]; w[0] = C->vinc[i].tipo_dir; memcpy(w + 1, C->vinc[i].addr, 6);
        (void)orden(0x2011, w, 7, 0, 0);
    }
    (void)crea(0, 0, 1);
}
/* un vinculado acaba de conectarse: cifrar con su clave y montar el HID */
static void prepara_vinculado(struct le_con *c)
{
    struct bt_vinc *v = &C->vinc[c->vinc];
    C->conectado[c->vinc] = 1;
    if (cifra(c, v->ltk, v->rand, v->ediv) || monta_hid(c) < 0) {
        uint8_t b[6] = { 0x06, 0x04, 3, (uint8_t)c->handle, (uint8_t)(c->handle >> 8), 0x13 }; manda(BT_T_CMD, b, 6);   /* Disconnect */
        return;
    }
    C->conectado[c->vinc] = 2;
    paso("listo");
}
static void le_mantiene(void)
{
    for (int i = 0; i < LE_MAX; i++) {
        struct le_con *c = &g_le[i];
        if (c->usado && !c->listo && c->vinc >= 0 && !c->cifrado) prepara_vinculado(c);
        else if (c->usado && !c->listo && c->vinc < 0 && ahora() - g_rearma_t > 15000) {   /* alguien que no esperabamos */
            uint8_t b[6] = { 0x06, 0x04, 3, (uint8_t)c->handle, (uint8_t)(c->handle >> 8), 0x13 }; manda(BT_T_CMD, b, 6); c->listo = 1;
        }
    }
    rearma();
}
/* SOMA_1067_OBS_PREGUNTA: conectar un momento con un aparato y leer lo que dice de si mismo a cualquiera: su nombre (0x2A00), su
 * fabricante (0x2A29) y su modelo (0x2A24). Sin emparejar, sin escribir nada y sin tocar lo que pida cifrado. */
static void lee_uuid(struct le_con *c, uint16_t uuid, char *o, uint32_t cap)
{
    uint8_t q[7] = { 0x08, 0x01, 0x00, 0xFF, 0xFF, (uint8_t)uuid, (uint8_t)(uuid >> 8) };
    o[0] = 0;
    int r = att_pide(c, q, 7, 0x09);
    if (r < 4) return;
    uint32_t l = c->att[1]; if (l < 3 || 2 + l > (uint32_t)r) return;
    uint16_t h = (uint16_t)(c->att[2] | c->att[3] << 8); uint32_t n = l - 2; if (n > cap - 1) n = cap - 1;
    memcpy(o, c->att + 4, n); o[n] = 0;
    if (r >= 23) { uint8_t t[64]; int k = lee_largo(c, h, t, cap - 1 < sizeof t ? cap - 1 : sizeof t); if (k > 0) { memcpy(o, t, (uint32_t)k); o[k] = 0; } }   /* no cabia en una respuesta */
}
static void pregunta(void)
{
    C->ob_q_nombre[0] = C->ob_q_fab[0] = C->ob_q_modelo[0] = 0;
    uint8_t addr[6]; memcpy(addr, C->ob_q_addr, 6); uint8_t tipo = C->ob_q_tipo & 1;
    if (vinc_de(addr) >= 0) { C->ob_q_res = -4; return; }
    if (conectados() >= LE_MAX) { C->ob_q_res = -2; return; }
    ob_para(); cancela_creacion();
    if (crea(addr, tipo, 0)) { C->ob_q_res = -2; return; }
    uint64_t t0 = ahora();
    while (!g_conn_hecha && ahora() - t0 < 6000) atiende(50);
    if (!g_conn_hecha) { cancela_creacion(); C->ob_q_res = -3; return; }
    struct le_con *c = 0; for (int i = 0; i < LE_MAX; i++) if (g_le[i].usado && !memcmp(g_le[i].addr, addr, 6)) c = &g_le[i];
    if (g_conn_st || !c) { C->ob_q_res = -2; return; }
    c->listo = 1;                                                   /* no es un vinculado a medias: le_mantiene no lo toca */
    lee_uuid(c, 0x2A00, C->ob_q_nombre, sizeof C->ob_q_nombre);
    if (c->usado) lee_uuid(c, 0x2A29, C->ob_q_fab, sizeof C->ob_q_fab);
    if (c->usado) lee_uuid(c, 0x2A24, C->ob_q_modelo, sizeof C->ob_q_modelo);
    if (c->usado) { uint8_t b[6] = { 0x06, 0x04, 3, (uint8_t)c->handle, (uint8_t)(c->handle >> 8), 0x13 }; manda(BT_T_CMD, b, 6); t0 = ahora(); while (c->usado && ahora() - t0 < 2000) atiende(50); }
    C->ob_q_res = C->ob_q_nombre[0] || C->ob_q_fab[0] || C->ob_q_modelo[0] ? 0 : -5;
}
static void cl_empareja(struct bt_disp *d);                         /* SOMA_608 */
static void empareja(uint32_t idx)
{
    C->resultado = -1; C->err[0] = 0;
    ob_para();                                                    /* SOMA_1064_OBS_BLUETOOTH */
    if (idx >= C->ndisp) { falla("no esta en la ultima busqueda"); C->estado = BT_E_LISTO; return; }
    struct bt_disp *d = &C->disp[idx];
    if (vinc_de(d->addr) >= 0) { C->resultado = 0; return; }
    if (C->nvinc >= BT_MAX_VINC) { falla("ya hay demasiados vinculados (olvida alguno)"); C->estado = BT_E_LISTO; return; }
    if (!d->le) { cancela_creacion(); cl_empareja(d); return; }      /* SOMA_608_BLUETOOTH_AUDIO: auriculares clasicos */
    cancela_creacion();
    paso("conectando");
    if (crea(d->addr, (uint8_t)(d->le == 2 ? 1 : 0), 0)) { falla("el adaptador no quiso conectar"); C->estado = BT_E_LISTO; return; }
    uint64_t t0 = ahora();
    while (!g_conn_hecha && ahora() - t0 < 10000) atiende(50);
    if (!g_conn_hecha) { cancela_creacion(); falla("el dispositivo no contesto (esta encendido y en modo emparejar?)"); C->estado = BT_E_LISTO; return; }
    struct le_con *c = 0; for (int i = 0; i < LE_MAX; i++) if (g_le[i].usado && !memcmp(g_le[i].addr, d->addr, 6)) c = &g_le[i];
    if (g_conn_st || !c) { falla("no se pudo conectar"); C->estado = BT_E_LISTO; return; }
    int hid = -1;
    if (empareja_smp(c) == 0) hid = monta_hid(c);
    if (hid <= 0 || (c->llave & 3) != 3) {
        if (hid > 0) falla("el dispositivo no dio su clave (no se podra reconectar)");
        uint8_t b[6] = { 0x06, 0x04, 3, (uint8_t)c->handle, (uint8_t)(c->handle >> 8), 0x13 }; manda(BT_T_CMD, b, 6);
        C->estado = BT_E_LISTO; return;
    }
    struct bt_vinc *v = &C->vinc[C->nvinc];
    memset(v, 0, sizeof *v);
    memcpy(v->addr, c->addr, 6); v->tipo_dir = c->tipo_dir; v->hid = (uint8_t)hid;
    memcpy(v->ltk, c->ltk, 16); memcpy(v->rand, c->rnd, 8); v->ediv = c->ediv; v->tam_clave = 16;
    memcpy(v->nombre, d->nombre, sizeof v->nombre); v->nombre[sizeof v->nombre - 1] = 0;
    c->vinc = (int)C->nvinc; C->conectado[c->vinc] = 2; C->informes[c->vinc] = 0;
    BAR(); C->nvinc = C->nvinc + 1; C->vinc_seq = C->vinc_seq + 1;
    memset(c->ltk, 0, 16);
    C->resultado = 0; paso("listo"); C->estado = BT_E_LISTO;
}
static void olvida(uint32_t idx)
{
    C->resultado = -1;
    if (idx >= C->nvinc) { falla("no esta vinculado"); C->estado = BT_E_LISTO; return; }
    cancela_creacion();
    if (g_cl.usado && !memcmp(g_cl.addr, C->vinc[idx].addr, 6)) cl_corta();   /* SOMA_608 */
    for (int i = 0; i < LE_MAX; i++) if (g_le[i].usado && !memcmp(g_le[i].addr, C->vinc[idx].addr, 6)) {
        uint8_t b[6] = { 0x06, 0x04, 3, (uint8_t)g_le[i].handle, (uint8_t)(g_le[i].handle >> 8), 0x13 }; manda(BT_T_CMD, b, 6);
        g_le[i].vinc = -1; g_le[i].listo = 1;
    }
    for (int i = 0; i < LE_MAX; i++) if (g_le[i].vinc > (int)idx) g_le[i].vinc--;
    if (g_cl.vinc > (int)idx) g_cl.vinc--;                          /* SOMA_608 */
    if (C->a2dp_vinc > (int32_t)idx) C->a2dp_vinc = C->a2dp_vinc - 1;
    for (uint32_t i = idx; i + 1 < C->nvinc; i++) { C->vinc[i] = C->vinc[i + 1]; C->conectado[i] = C->conectado[i + 1]; C->informes[i] = C->informes[i + 1]; }
    memset(&C->vinc[C->nvinc - 1], 0, sizeof C->vinc[0]); C->conectado[C->nvinc - 1] = 0;
    BAR(); C->nvinc = C->nvinc - 1; C->vinc_seq = C->vinc_seq + 1;
    C->resultado = 0;
}

/* ---------------------------------------------------------------- puesta en marcha y busqueda */
static int pon_en_marcha(const struct bt_req *q)
{
    if (q->vid == 0x8087) {                                       /* el firmware lo cargo el nucleo: aqui solo se comprueba */
        struct intel_ver v;
        if (lee_version(&v) != 0 || v.fw_variant != 0x23) { falla("el adaptador Intel no tiene el firmware en marcha"); return -1; }
        else { C->fw_variant = v.fw_variant; C->hw_variant = v.hw_variant; C->fw_build = (uint16_t)(v.fw_build_ww | v.fw_build_yy << 8); }
    }
    C->estado = BT_E_INICIANDO;
    paso("reiniciando el adaptador");
    if (orden_ex(BT_T_CMD, 0x0C03, 0, 0, 0, 0, 5000) != 0) { falla("HCI Reset fallo"); return -1; }
    uint8_t r[16];
    memset(r, 0, sizeof r);
    if (orden(0x1001, 0, 0, r, sizeof r) == 0) { C->hci_ver = r[1]; C->hci_rev = (uint16_t)(r[2] | r[3] << 8); C->lmp_ver = r[4]; C->fabricante = (uint16_t)(r[5] | r[6] << 8); }
    if (orden(0x1009, 0, 0, r, sizeof r) == 0) memcpy(C->bdaddr, r + 1, 6);
    else { falla("no se pudo leer la direccion del adaptador"); return -1; }
    static const uint8_t mask[8] = { 0xFF, 0xFF, 0xFB, 0xFF, 0x07, 0xF8, 0xBF, 0x3D };
    (void)orden(0x0C01, mask, 8, 0, 0);                           /* Set Event Mask */
    static const uint8_t inqm = 0x02; (void)orden(0x0C45, &inqm, 1, 0, 0);   /* Inquiry Mode: con resultados extendidos */
    static const uint8_t leh[2] = { 0x01, 0x00 }; (void)orden(0x0C6D, leh, 2, 0, 0);   /* LE Host Supported */
    static const uint8_t lem[8] = { 0x3F, 0, 0, 0, 0, 0, 0, 0 };   /* SOMA_590: + peticion de parametros */ (void)orden(0x2001, lem, 8, 0, 0);
    static const uint8_t cod[3] = { 0x0C, 0x01, 0x00 }; (void)orden(0x0C24, cod, 3, 0, 0);   /* clase: ordenador portatil */
    /* SOMA_608_BLUETOOTH_AUDIO: emparejamiento seguro simple, cuanto cabe en el adaptador (para los creditos) y se deja que los
     * auriculares vinculados se conecten solos (escucha de llamadas; no se le ve en las busquedas: sin inquiry scan) */
    static const uint8_t ssp = 1; (void)orden(0x0C56, &ssp, 1, 0, 0);
    memset(r, 0, sizeof r);
    if (orden(0x1005, 0, 0, r, sizeof r) == 0) {
        uint16_t m = (uint16_t)(r[1] | r[2] << 8), k = (uint16_t)(r[4] | r[5] << 8);
        if (m >= 64) g_acl_mtu = m > 1021 ? 1021 : m;
        if (k >= 1) g_acl_n = k > 64 ? 64 : k;
    }
    g_cred = g_acl_n;
    static const uint8_t pscan = 0x02; (void)orden(0x0C1A, &pscan, 1, 0, 0);
    uint8_t nm[248]; memset(nm, 0, sizeof nm); memcpy(nm, "SOMA", 4); (void)orden(0x0C13, nm, sizeof nm, 0, 0);
    paso("listo");
    return 0;
}
static void busca(uint32_t seg)
{
    if (seg < 2) seg = 2;
    if (seg > 30) seg = 30;
    ob_para();                                                    /* SOMA_1064_OBS_BLUETOOTH: luego sigue sola */
    cancela_creacion();                                           /* SOMA_590: la conexion automatica espera */
    C->ndisp = 0; memset(C->disp, 0, sizeof C->disp);
    C->estado = BT_E_BUSCANDO; paso("buscando");
    uint8_t inq[5] = { 0x33, 0x8B, 0x9E, (uint8_t)((seg * 100 + 127) / 128), 0x00 };
    if (inq[3] > 0x30) inq[3] = 0x30;
    g_inq_fin = 0;
    int inq_ok = orden(0x0401, inq, 5, 0, 0) == 0;
    static const uint8_t sp[7] = { 0x01, 0x60, 0x00, 0x30, 0x00, 0x00, 0x00 };
    (void)orden(0x200B, sp, 7, 0, 0);
    static const uint8_t on[2] = { 0x01, 0x01 }, off[2] = { 0x00, 0x00 };
    int le_ok = orden(0x200C, on, 2, 0, 0) == 0;
    uint64_t t0 = ahora();
    while (ahora() - t0 < (uint64_t)seg * 1000u) { atiende(100); if (C->cmd == BT_C_FIN && C->seq != C->hecho) break; }
    if (le_ok) (void)orden(0x200C, off, 2, 0, 0);
    if (inq_ok && !g_inq_fin) (void)orden(0x0402, 0, 0, 0, 0);   /* Inquiry Cancel */
    /* los clasicos sin nombre: se les pregunta (uno a uno, como mucho 5 s cada uno) */
    for (uint32_t i = 0; i < C->ndisp; i++) {
        struct bt_disp *d = &C->disp[i];
        if (d->le || d->nombre[0]) continue;
        uint8_t rq[10]; memcpy(rq, d->addr, 6); rq[6] = 0x01; rq[7] = 0; rq[8] = 0; rq[9] = 0;
        g_nombre_hecho = 0;
        if (orden(0x0419, rq, 10, 0, 0) != 0) continue;
        uint64_t t1 = ahora();
        while (ahora() - t1 < 5000) { atiende(100); if (g_nombre_hecho && !memcmp(g_nombre_addr, d->addr, 6)) break; }
    }
    paso("listo");
    C->estado = BT_E_LISTO;
}

int sbx_main(const struct sbx_in *in, const uint8_t *data, struct sbx_out *out)
{
    (void)out;
    C->version = BT_VERSION; C->magic = BT_MAGIC;
    const struct bt_req *q = (const struct bt_req *)(const void *)data;
    if (in->len < sizeof *q || (uint64_t)sizeof *q + q->fw_len + q->ddc_len != in->len || q->fw_len > BT_FW_MAX) { falla("peticion no valida"); return 0; }
    BAR();
    memcpy(g_rng_k, q->semilla, 16); memcpy(g_rng_c, q->semilla + 16, 16);   /* SOMA_590 */
    C->nvinc = q->nvinc > BT_MAX_VINC ? BT_MAX_VINC : q->nvinc;
    memcpy(C->vinc, q->vinc, sizeof C->vinc);
    cl_reinicia();                                                /* SOMA_608 */
    if (pon_en_marcha(q) == 0) C->estado = BT_E_LISTO;
    for (;;) {
        BAR();
        uint32_t s = C->seq;
        if (s == C->hecho) { if (C->estado != BT_E_ERROR) { atiende(C->au_on || g_cl.sonando ? 3 : 200); le_mantiene(); cl_mantiene(); ob_mantiene(); } else espera(1000); continue; }
        uint32_t cmd = C->cmd, arg = C->arg;
        BAR();
        if (cmd == BT_C_FIN) {
            if (C->estado != BT_E_ERROR) (void)orden_ex(BT_T_CMD, 0x0C03, 0, 0, 0, 0, 1000);   /* se deja el adaptador callado */
            C->estado = BT_E_FIN; BAR(); C->hecho = s; return 0;
        }
        if (cmd == BT_C_BUSCA && C->estado == BT_E_LISTO) busca(arg);
        else if (cmd == BT_C_EMPAREJA && C->estado == BT_E_LISTO) empareja(arg);
        else if (cmd == BT_C_OLVIDA && C->estado == BT_E_LISTO) olvida(arg);
        else if (cmd == BT_C_CONECTA && C->estado == BT_E_LISTO) cl_conecta_vinc(arg);   /* SOMA_608 */
        else if (cmd == BT_C_PREGUNTA && C->estado == BT_E_LISTO) pregunta();   /* SOMA_1067_OBS_PREGUNTA */
        else if (cmd == BT_C_OBSERVA) { int q = arg > 2 ? 1 : (int)arg; if (q != g_ob_quiere) { ob_para(); if (q && !g_ob_quiere) memset(g_ob, 0, sizeof g_ob); } g_ob_quiere = q; g_ob_t = 0; ob_mantiene(); }   /* SOMA_1064_OBS_BLUETOOTH */
        BAR(); C->hecho = s;
    }
}
