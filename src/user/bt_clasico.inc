/* SOMA_608_BLUETOOTH_AUDIO: Bluetooth clasico (BR/EDR) y audio A2DP en btsvc. Se incluye desde btsvc.c (usa sus anillos,
 * ordenes y esperas). Todo lo que llega por radio se analiza aqui, con todo acotado.
 *
 *   - Conexion ACL (como central, o aceptando la de unos auriculares ya vinculados), emparejamiento seguro simple sin codigo
 *     (Just Works; "0000" para los antiguos que piden PIN), clave de enlace guardada y cifrado.
 *   - L2CAP basico (senalizacion, canales con su configuracion de MTU) y control de flujo del adaptador (creditos ACL).
 *   - AVDTP: como iniciador (DISCOVER, GET_CAPABILITIES, SET_CONFIGURATION, OPEN, START, SUSPEND) y contestando a lo que pidan
 *     los auriculares. Un punto final propio: fuente de audio SBC.
 *   - El sonido llega del nucleo como PCM (anillo BT_AU_OFF), se remuestrea a la frecuencia acordada si hace falta, se codifica en
 *     SBC (src/core/sbc_enc.c) y va en paquetes RTP por el canal de medios. */
#include "../core/sbc_enc.h"

#define CL_PSM_AVDTP 0x0019
#define CL_CANALES 4
struct cl_canal { uint16_t local, remoto, psm; int estado; uint16_t mtu; int conf_mia, conf_suya; };   /* estado: 0 libre, 1 pidiendo, 2 configurando, 3 abierto */
struct cl_con {
    int usado; uint16_t h; uint8_t addr[6]; int vinc; uint64_t t0;
    int auth, cifrado;                                   /* auth: 0 en curso, 1 bien, -1 mal */
    uint8_t clave[16]; int clave_ok; uint32_t clase;
    uint8_t acl[1100]; uint32_t acln;
    struct cl_canal ch[CL_CANALES]; uint8_t sig_id; uint16_t sig_local_sig;
    int ch_sig, ch_med;                                  /* indices en ch: senalizacion y medios de AVDTP (-1 = no) */
    /* respuesta de senalizacion L2CAP que se espera */
    uint8_t l2_esp_id; int l2_esp_hecho; uint8_t l2_esp[64]; uint32_t l2_esp_n;
    /* AVDTP */
    uint8_t tl; int av_esp; uint8_t av_esp_tl, av_esp_sig; uint8_t av_rsp[128]; uint32_t av_rsp_n; uint8_t av_rsp_tipo;
    int seid_r;                                          /* el punto final de los auriculares */
    int conf_hecha, abierto, sonando, inicio_ellos;      /* inicio_ellos: los auriculares configuraron ellos (somos aceptor) */
    uint8_t cfg[4];                                      /* SBC: frecuencia|modo, bloques|subbandas|reparto, bitpool min, max */
    uint16_t seq; uint32_t ts;
    uint64_t sin_sonido_t;
    int intentado;                                       /* ya se intento montar A2DP en esta conexion */
};
static struct cl_con g_cl;
static uint16_t g_acl_mtu = 1021; static int g_acl_n = 8, g_cred = 8;
static int g_cl_prof;                                    /* profundidad de atiende() anidado (al esperar creditos) */
static int g_cl_hecha; static uint8_t g_cl_st;           /* el ultimo Connection Complete clasico */
static int g_cl_auto;                                    /* ya se intento conectar a los auriculares al arrancar */
static struct sbc_enc g_sbc;
static uint8_t g_au_pcm[4096 * 4]; static uint32_t g_au_n;   /* PCM ya remuestreado, aun sin codificar (frames de 4 bytes) */
static uint64_t g_rs_fase; static int16_t g_rs_ant[2];        /* remuestreo lineal: fase en Q32 y la ultima muestra de entrada */
static int16_t g_rs_b[2]; static int g_rs_hay_b;

static void cl_reinicia(void)
{
    if (g_cl.usado && g_cl.vinc >= 0 && g_cl.vinc < BT_MAX_VINC) C->conectado[g_cl.vinc] = 0;
    memset(&g_cl, 0, sizeof g_cl); g_cl.vinc = -1; g_cl.ch_sig = g_cl.ch_med = -1;
    g_cred = g_acl_n;
    C->a2dp = BT_A_NADA; C->a2dp_vinc = -1;
}
static int cl_vinc(const uint8_t a[6])
{
    int v = vinc_de(a);
    return v >= 0 && C->vinc[v].tipo_dir == BT_DIR_CLASICO ? v : -1;
}

/* ---------------------------------------------------------------- envio ACL con creditos */
/* un PDU L2CAP (cabecera de 4 bytes + datos), troceado al tamano del adaptador y con creditos. Mientras espera creditos atiende lo
 * que llega, y eso puede mandar otro PDU: por eso nada de bufers estaticos aqui (cada uno compone su trozo en la pila). */
static int cl_l2(uint16_t cid, const uint8_t *p, uint32_t n)
{
    if (!g_cl.usado || n > 2000) return -1;
    uint8_t cab[4] = { (uint8_t)n, (uint8_t)(n >> 8), (uint8_t)cid, (uint8_t)(cid >> 8) };
    uint32_t tot = n + 4;
    for (uint32_t o = 0; o < tot;) {
        uint64_t t0 = ahora();
        while (g_cred <= 0 && g_cl.usado && ahora() - t0 < 1000 && g_cl_prof < 2) { g_cl_prof++; atiende(5); g_cl_prof--; }
        if (!g_cl.usado) return -1;
        uint32_t k = tot - o > g_acl_mtu ? g_acl_mtu : tot - o;
        if (k > BT_PKT_MAX - 4) k = BT_PKT_MAX - 4;
        uint8_t b[BT_PKT_MAX];
        b[0] = (uint8_t)g_cl.h; b[1] = (uint8_t)((g_cl.h >> 8 & 0x0F) | (o ? 0x10 : 0x20));   /* PB 10: primero (purgable); 01: sigue */
        b[2] = (uint8_t)k; b[3] = (uint8_t)(k >> 8);
        for (uint32_t x = 0; x < k; x++) { uint32_t y = o + x; b[4 + x] = y < 4 ? cab[y] : p[y - 4]; }
        if (manda(BT_T_ACL, b, k + 4)) return -1;
        g_cred--; o += k;
    }
    return 0;
}
static int cl_sig(uint8_t code, uint8_t id, const uint8_t *d, uint32_t n)   /* senalizacion L2CAP (CID 1) */
{
    uint8_t b[72];
    if (n + 4 > sizeof b) return -1;
    b[0] = code; b[1] = id; b[2] = (uint8_t)n; b[3] = (uint8_t)(n >> 8);
    if (n) memcpy(b + 4, d, n);
    return cl_l2(1, b, n + 4);
}
static int cl_canal_de_local(uint16_t cid) { for (int i = 0; i < CL_CANALES; i++) if (g_cl.ch[i].estado && g_cl.ch[i].local == cid) return i; return -1; }
static int cl_canal_libre(void)
{
    for (int i = 0; i < CL_CANALES; i++) if (!g_cl.ch[i].estado) {
        memset(&g_cl.ch[i], 0, sizeof g_cl.ch[i]); g_cl.ch[i].local = (uint16_t)(0x0040 + i); g_cl.ch[i].mtu = 672; return i;
    }
    return -1;
}
static void cl_pide_conf(int i)                                      /* nuestra configuracion: MTU de 672 (lo que recibimos) */
{
    uint8_t d[8] = { (uint8_t)g_cl.ch[i].remoto, (uint8_t)(g_cl.ch[i].remoto >> 8), 0, 0, 0x01, 2, 0xA0, 0x02 };
    cl_sig(0x04, ++g_cl.sig_id ? g_cl.sig_id : ++g_cl.sig_id, d, 8);
}
static void cl_canal_listo(int i)
{
    struct cl_canal *c = &g_cl.ch[i];
    if (c->estado != 2 || !c->conf_mia || !c->conf_suya) return;
    c->estado = 3;
    if (c->psm == CL_PSM_AVDTP) {
        if (g_cl.ch_sig < 0) g_cl.ch_sig = i;
        else if (g_cl.ch_med < 0 && i != g_cl.ch_sig) g_cl.ch_med = i;
    }
}

/* ---------------------------------------------------------------- AVDTP: nuestro punto final (fuente SBC) */
static const uint8_t AV_CAPS[] = { 0x01, 0x00, 0x07, 0x06, 0x00, 0x00, 0x3F, 0xF7, 2, 53 };   /* transporte; SBC 44,1/48 kHz, todos los
                                                                                          * modos, 4-16 bloques, 8 subbandas, los dos repartos */
static void av_manda(uint8_t tl, uint8_t tipo, uint8_t sig, const uint8_t *d, uint32_t n)
{
    if (g_cl.ch_sig < 0) return;
    uint8_t b[96];
    if (n + 2 > sizeof b) return;
    b[0] = (uint8_t)(tl << 4 | tipo); b[1] = sig;
    if (n) memcpy(b + 2, d, n);
    cl_l2(g_cl.ch[g_cl.ch_sig].remoto, b, n + 2);
}
/* lo que piden los auriculares (somos el aceptor de nuestro punto final, SEID 1) */
static void av_peticion(uint8_t tl, uint8_t sig, const uint8_t *d, uint32_t n)
{
    uint8_t r[16];
    switch (sig) {
    case 0x01: r[0] = 1 << 2; r[1] = 0x00 << 4 | 0 << 3; av_manda(tl, 2, sig, r, 2); return;            /* DISCOVER: audio, fuente */
    case 0x02: case 0x0C: av_manda(tl, 2, sig, AV_CAPS, sizeof AV_CAPS); return;                       /* GET_(ALL_)CAPABILITIES */
    case 0x03:                                                                                           /* SET_CONFIGURATION */
        if (n >= 2) {
            for (uint32_t o = 2; o + 2 <= n;) {
                uint8_t cat = d[o], l = d[o + 1];
                if (o + 2 + l > n) break;
                if (cat == 0x07 && l >= 6 && d[o + 3] == 0x00) { memcpy(g_cl.cfg, d + o + 4, 4); g_cl.conf_hecha = 1; g_cl.seid_r = d[1] >> 2; g_cl.inicio_ellos = 1; }
                o += 2u + l;
            }
        }
        if (g_cl.conf_hecha) av_manda(tl, 2, sig, 0, 0); else { r[0] = 0x07; r[1] = 0x29; av_manda(tl, 3, sig, r, 2); }   /* categoria: mal codec */
        return;
    case 0x04: r[0] = 0x07; r[1] = 6; r[2] = 0; r[3] = 0; memcpy(r + 4, g_cl.cfg, 4); av_manda(tl, 2, sig, r, 8); return;
    case 0x06: g_cl.abierto = 1; av_manda(tl, 2, sig, 0, 0); return;                                    /* OPEN: ellos abren el canal de medios */
    case 0x07: g_cl.sonando = 1; av_manda(tl, 2, sig, 0, 0); return;                                    /* START */
    case 0x09: g_cl.sonando = 0; av_manda(tl, 2, sig, 0, 0); return;                                    /* SUSPEND */
    case 0x08: g_cl.sonando = 0; g_cl.abierto = 0; g_cl.conf_hecha = 0; av_manda(tl, 2, sig, 0, 0); return;   /* CLOSE */
    case 0x0A: g_cl.sonando = 0; g_cl.abierto = 0; g_cl.conf_hecha = 0; av_manda(tl, 2, sig, 0, 0); return;   /* ABORT */
    case 0x0D: av_manda(tl, 2, sig, 0, 0); return;                                                      /* DELAY_REPORT */
    default: av_manda(tl, 1, sig, 0, 0); return;                                                        /* general reject */
    }
}
static void av_rx(const uint8_t *p, uint32_t n)
{
    if (n < 2) return;
    uint8_t tl = p[0] >> 4, tipo = p[0] & 3, pt = (p[0] >> 2) & 3, sig = p[1] & 0x3F;
    if (pt != 0) return;                                                 /* solo mensajes sin trocear */
    if (tipo == 0) { av_peticion(tl, sig, p + 2, n - 2); return; }
    if (g_cl.av_esp && tl == g_cl.av_esp_tl && sig == g_cl.av_esp_sig) {
        uint32_t k = n - 2 > sizeof g_cl.av_rsp ? sizeof g_cl.av_rsp : n - 2;
        memcpy(g_cl.av_rsp, p + 2, k); g_cl.av_rsp_n = k; g_cl.av_rsp_tipo = tipo; g_cl.av_esp = 0;
    }
}
/* una orden AVDTP y su respuesta: 0 aceptada, -1 no */
static int av_orden(uint8_t sig, const uint8_t *d, uint32_t n, uint32_t ms)
{
    if (g_cl.ch_sig < 0) return -1;
    g_cl.tl = (uint8_t)((g_cl.tl + 1) & 15);
    g_cl.av_esp = 1; g_cl.av_esp_tl = g_cl.tl; g_cl.av_esp_sig = sig; g_cl.av_rsp_n = 0;
    av_manda(g_cl.tl, 0, sig, d, n);
    uint64_t t0 = ahora();
    while (g_cl.usado && g_cl.av_esp && ahora() - t0 < ms) atiende(20);
    if (g_cl.av_esp || !g_cl.usado) { g_cl.av_esp = 0; return -1; }
    return g_cl.av_rsp_tipo == 2 ? 0 : -1;
}

/* ---------------------------------------------------------------- lo que llega por ACL */
static void cl_sig_rx(const uint8_t *p, uint32_t n)
{
    while (n >= 4) {
        uint8_t code = p[0], id = p[1]; uint32_t l = (uint32_t)(p[2] | p[3] << 8);
        if (l + 4 > n) return;
        const uint8_t *d = p + 4;
        if (code == 0x02 && l >= 4) {                                    /* Connection Request: psm, cid suyo */
            uint16_t psm = (uint16_t)(d[0] | d[1] << 8), scid = (uint16_t)(d[2] | d[3] << 8);
            int i = psm == CL_PSM_AVDTP ? cl_canal_libre() : -1;
            uint8_t r[8] = { 0, 0, (uint8_t)scid, (uint8_t)(scid >> 8), 0, 0, 0, 0 };
            if (i < 0) { r[4] = psm == CL_PSM_AVDTP ? 0x04 : 0x02; cl_sig(0x03, id, r, 8); }   /* sin recursos / PSM no admitido */
            else {
                g_cl.ch[i].psm = psm; g_cl.ch[i].remoto = scid; g_cl.ch[i].estado = 2;
                r[0] = (uint8_t)g_cl.ch[i].local; r[1] = (uint8_t)(g_cl.ch[i].local >> 8);
                cl_sig(0x03, id, r, 8);
                cl_pide_conf(i);
            }
        } else if (code == 0x03 && l >= 8) {                             /* Connection Response */
            uint16_t dcid = (uint16_t)(d[0] | d[1] << 8), scid = (uint16_t)(d[2] | d[3] << 8), res = (uint16_t)(d[4] | d[5] << 8);
            int i = cl_canal_de_local(scid);
            if (i >= 0 && g_cl.ch[i].estado == 1) {
                if (res == 0) { g_cl.ch[i].remoto = dcid; g_cl.ch[i].estado = 2; cl_pide_conf(i); }
                else if (res != 1) g_cl.ch[i].estado = 0;               /* 1 = pendiente: se sigue esperando */
            }
        } else if (code == 0x04 && l >= 4) {                             /* Configuration Request: la suya */
            uint16_t dcid = (uint16_t)(d[0] | d[1] << 8);
            int i = cl_canal_de_local(dcid);
            uint8_t r[6] = { 0, 0, 0, 0, 0, 0 };
            if (i < 0) { uint8_t rj[6] = { 0x02, 0, (uint8_t)dcid, (uint8_t)(dcid >> 8), 0, 0 }; cl_sig(0x01, id, rj, 6); }   /* CID no valido */
            else {
                for (uint32_t o = 4; o + 2 <= l;) {
                    uint8_t t = d[o] & 0x7F, ol = d[o + 1];
                    if (o + 2 + ol > l) break;
                    if (t == 0x01 && ol == 2) { uint16_t m = (uint16_t)(d[o + 2] | d[o + 3] << 8); g_cl.ch[i].mtu = m < 48 ? 48 : m; }
                    o += 2u + ol;
                }
                r[0] = (uint8_t)g_cl.ch[i].remoto; r[1] = (uint8_t)(g_cl.ch[i].remoto >> 8);
                cl_sig(0x05, id, r, 6);
                g_cl.ch[i].conf_suya = 1; cl_canal_listo(i);
            }
        } else if (code == 0x05 && l >= 6) {                             /* Configuration Response: a la nuestra */
            uint16_t scid = (uint16_t)(d[0] | d[1] << 8), res = (uint16_t)(d[4] | d[5] << 8);
            int i = cl_canal_de_local(scid);
            if (i >= 0) { if (res == 0) { g_cl.ch[i].conf_mia = 1; cl_canal_listo(i); } else g_cl.ch[i].estado = 0; }
        } else if (code == 0x06 && l >= 4) {                             /* Disconnection Request */
            uint16_t dcid = (uint16_t)(d[0] | d[1] << 8), scid = (uint16_t)(d[2] | d[3] << 8);
            int i = cl_canal_de_local(dcid);
            cl_sig(0x07, id, d, 4);
            (void)scid;
            if (i >= 0) {
                g_cl.ch[i].estado = 0;
                if (i == g_cl.ch_med) { g_cl.ch_med = -1; g_cl.sonando = 0; g_cl.abierto = 0; }
                if (i == g_cl.ch_sig) { g_cl.ch_sig = -1; g_cl.conf_hecha = g_cl.abierto = g_cl.sonando = 0; }
            }
        } else if (code == 0x07 && l >= 4) {                             /* Disconnection Response */
            int i = cl_canal_de_local((uint16_t)(d[2] | d[3] << 8)); if (i >= 0) g_cl.ch[i].estado = 0;
        } else if (code == 0x08) {                                       /* Echo */
            cl_sig(0x09, id, d, l > 44 ? 44 : l);
        } else if (code == 0x0A && l >= 2) {                             /* Information Request: no admitido */
            uint8_t r[4] = { d[0], d[1], 1, 0 }; cl_sig(0x0B, id, r, 4);
        } else if (!(code & 1) && code != 0x0A) {                        /* peticion desconocida: Command Reject */
            uint8_t r[2] = { 0, 0 }; cl_sig(0x01, id, r, 2);
        }
        p += 4 + l; n -= 4 + l;
    }
}
static void cl_acl_rx(const uint8_t *b, uint32_t n)
{
    uint16_t h = (uint16_t)(b[0] | b[1] << 8) & 0x0FFF; uint8_t pb = (b[1] >> 4) & 3;
    uint32_t l = (uint32_t)(b[2] | b[3] << 8);
    if (!g_cl.usado || h != g_cl.h || l + 4 != n) return;
    if (pb != 1) g_cl.acln = 0;
    if (g_cl.acln + l > sizeof g_cl.acl) { g_cl.acln = 0; return; }
    memcpy(g_cl.acl + g_cl.acln, b + 4, l); g_cl.acln += l;
    if (g_cl.acln < 4) return;
    uint32_t pl = (uint32_t)(g_cl.acl[0] | g_cl.acl[1] << 8); uint16_t cid = (uint16_t)(g_cl.acl[2] | g_cl.acl[3] << 8);
    if (g_cl.acln < pl + 4) return;
    g_cl.acln = 0;
    if (cid == 1) { cl_sig_rx(g_cl.acl + 4, pl); return; }
    int i = cl_canal_de_local(cid);
    if (i >= 0 && i == g_cl.ch_sig) av_rx(g_cl.acl + 4, pl);           /* lo que llegue por el canal de medios se ignora */
}

/* ---------------------------------------------------------------- eventos HCI de clasico */
static void cl_evento(uint8_t code, const uint8_t *p, uint32_t pl)
{
    uint8_t b[32];
    switch (code) {
    case 0x03:                                                          /* Connection Complete: estado, handle, addr, tipo, cifrado */
        if (pl >= 11 && p[9] == 0x01) {
            g_cl_hecha = 1; g_cl_st = p[0];
            if (p[0] == 0 && !g_cl.usado) {
                cl_reinicia(); g_cl.usado = 1; g_cl.h = (uint16_t)(p[1] | p[2] << 8) & 0x0FFF; memcpy(g_cl.addr, p + 3, 6);
                g_cl.vinc = cl_vinc(g_cl.addr); g_cl.t0 = ahora();
                if (g_cl.vinc >= 0) C->conectado[g_cl.vinc] = 1;
            } else if (p[0] == 0) {                                     /* ya hay unos: este sobra */
                uint16_t h = (uint16_t)(p[1] | p[2] << 8) & 0x0FFF; uint8_t d[6] = { 0x06, 0x04, 3, (uint8_t)h, (uint8_t)(h >> 8), 0x13 }; manda(BT_T_CMD, d, 6);
            }
        }
        break;
    case 0x04:                                                          /* Connection Request: solo de auriculares vinculados */
        if (pl >= 10) {
            int ok = p[9] == 0x01 && !g_cl.usado && cl_vinc(p) >= 0;
            b[0] = (uint8_t)(ok ? 0x09 : 0x0A); b[1] = 0x04; b[2] = 7; memcpy(b + 3, p, 6); b[9] = ok ? 0x01 : 0x0F;   /* aceptar (sigue de esclavo) o rechazar */
            manda(BT_T_CMD, b, 10);
        }
        break;
    case 0x05:                                                          /* Disconnection Complete */
        if (pl >= 4 && g_cl.usado && ((uint16_t)(p[1] | p[2] << 8) & 0x0FFF) == g_cl.h) cl_reinicia();
        break;
    case 0x06:                                                          /* Authentication Complete */
        if (pl >= 3 && g_cl.usado && ((uint16_t)(p[1] | p[2] << 8) & 0x0FFF) == g_cl.h) g_cl.auth = p[0] == 0 ? 1 : -1;
        break;
    case 0x08:                                                          /* Encryption Change */
        if (pl >= 4 && g_cl.usado && ((uint16_t)(p[1] | p[2] << 8) & 0x0FFF) == g_cl.h) g_cl.cifrado = p[0] == 0 && p[3] ? 1 : -1;
        break;
    case 0x13:                                                          /* Number Of Completed Packets */
        if (pl >= 1 && pl >= 1u + 4u * p[0]) for (uint32_t i = 0; i < p[0]; i++) {
            uint16_t h = (uint16_t)(p[1 + 4 * i] | p[2 + 4 * i] << 8) & 0x0FFF, k = (uint16_t)(p[3 + 4 * i] | p[4 + 4 * i] << 8);
            if (g_cl.usado && h == g_cl.h) { g_cred += k; if (g_cred > g_acl_n) g_cred = g_acl_n; }
        }
        break;
    case 0x16:                                                          /* PIN Code Request (auriculares antiguos): "0000" */
        if (pl >= 6) { b[0] = 0x0D; b[1] = 0x04; b[2] = 23; memcpy(b + 3, p, 6); b[9] = 4; memset(b + 10, 0, 16); memcpy(b + 10, "0000", 4); manda(BT_T_CMD, b, 26); }
        break;
    case 0x17:                                                          /* Link Key Request: la clave si estan vinculados */
        if (pl >= 6) {
            int v = cl_vinc(p);
            if (v >= 0) { b[0] = 0x0B; b[1] = 0x04; b[2] = 22; memcpy(b + 3, p, 6); memcpy(b + 9, C->vinc[v].ltk, 16); manda(BT_T_CMD, b, 25); memset(b, 0, sizeof b); }
            else { b[0] = 0x0C; b[1] = 0x04; b[2] = 6; memcpy(b + 3, p, 6); manda(BT_T_CMD, b, 9); }
        }
        break;
    case 0x18:                                                          /* Link Key Notification: addr, clave, tipo */
        if (pl >= 23 && g_cl.usado && !memcmp(p, g_cl.addr, 6)) { memcpy(g_cl.clave, p + 6, 16); g_cl.clave_ok = 1; }
        break;
    case 0x31:                                                          /* IO Capability Request: sin entrada ni salida -> sin codigo */
        if (pl >= 6) { b[0] = 0x2B; b[1] = 0x04; b[2] = 9; memcpy(b + 3, p, 6); b[9] = 0x03; b[10] = 0x00; b[11] = 0x04; manda(BT_T_CMD, b, 12); }
        break;
    case 0x33:                                                          /* User Confirmation Request: Just Works, se acepta */
        if (pl >= 6) { b[0] = 0x2C; b[1] = 0x04; b[2] = 6; memcpy(b + 3, p, 6); manda(BT_T_CMD, b, 9); }
        break;
    case 0x34:                                                          /* User Passkey Request: no tenemos teclado que darle */
        if (pl >= 6) { b[0] = 0x2F; b[1] = 0x04; b[2] = 6; memcpy(b + 3, p, 6); manda(BT_T_CMD, b, 9); }
        break;
    default: break;
    }
}

/* ---------------------------------------------------------------- conectar, autenticar, cifrar */
static int cl_espera(int *v, uint32_t ms) { uint64_t t0 = ahora(); while (g_cl.usado && !*v && ahora() - t0 < ms) atiende(20); return *v; }
static void cl_corta(void)
{
    if (!g_cl.usado) return;
    uint8_t d[6] = { 0x06, 0x04, 3, (uint8_t)g_cl.h, (uint8_t)(g_cl.h >> 8), 0x13 }; manda(BT_T_CMD, d, 6);
    uint64_t t0 = ahora(); while (g_cl.usado && ahora() - t0 < 2000) atiende(20);
    if (g_cl.usado) cl_reinicia();
}
static int cl_conecta(const uint8_t addr[6])
{
    if (g_cl.usado) return memcmp(g_cl.addr, addr, 6) ? -1 : 0;
    uint8_t b[13]; memcpy(b, addr, 6); b[6] = 0x18; b[7] = 0xCC; b[8] = 0x01; b[9] = 0; b[10] = 0; b[11] = 0; b[12] = 0x01;
    g_cl_hecha = 0;
    if (orden(0x0405, b, 13, 0, 0) != 0) return -1;
    uint64_t t0 = ahora();
    while (!g_cl_hecha && ahora() - t0 < 12000) atiende(50);
    return g_cl_hecha && g_cl_st == 0 && g_cl.usado ? 0 : -1;
}
static int cl_asegura(void)                                          /* autenticar (empareja si hace falta) y cifrar */
{
    if (g_cl.cifrado == 1) return 0;
    uint8_t h[2] = { (uint8_t)g_cl.h, (uint8_t)(g_cl.h >> 8) };
    if (g_cl.auth != 1) {
        g_cl.auth = 0;
        if (orden(0x0411, h, 2, 0, 0) != 0) return -1;
        cl_espera(&g_cl.auth, 30000);
        if (g_cl.auth != 1) return -1;
    }
    uint8_t e[3] = { h[0], h[1], 1 };
    g_cl.cifrado = 0;
    if (orden(0x0413, e, 3, 0, 0) != 0) return -1;
    cl_espera(&g_cl.cifrado, 8000);
    return g_cl.cifrado == 1 ? 0 : -1;
}
static int cl_abre_canal(uint16_t psm)                               /* un canal L2CAP abierto por nosotros: su indice */
{
    int i = cl_canal_libre();
    if (i < 0) return -1;
    g_cl.ch[i].psm = psm; g_cl.ch[i].estado = 1;
    uint8_t d[4] = { (uint8_t)psm, (uint8_t)(psm >> 8), (uint8_t)g_cl.ch[i].local, (uint8_t)(g_cl.ch[i].local >> 8) };
    cl_sig(0x02, ++g_cl.sig_id ? g_cl.sig_id : ++g_cl.sig_id, d, 4);
    uint64_t t0 = ahora();
    while (g_cl.usado && g_cl.ch[i].estado && g_cl.ch[i].estado != 3 && ahora() - t0 < 10000) atiende(20);
    return g_cl.usado && g_cl.ch[i].estado == 3 ? i : -1;
}

/* ---------------------------------------------------------------- A2DP como iniciador */
static void a2dp_elige(const uint8_t *cap)                           /* cap: los 4 bytes SBC de los auriculares -> g_cl.cfg */
{
    uint8_t f = cap[0] & 0x20 ? 0x20 : cap[0] & 0x10 ? 0x10 : 0;           /* 44,1 kHz; si no, 48 */
    uint8_t m = cap[0] & 0x01 ? 0x01 : cap[0] & 0x02 ? 0x02 : cap[0] & 0x04 ? 0x04 : 0x08;   /* conjunto, estereo, dual, mono */
    uint8_t bl = cap[1] & 0x10 ? 0x10 : cap[1] & 0x20 ? 0x20 : cap[1] & 0x40 ? 0x40 : 0x80;   /* 16, 12, 8, 4 bloques */
    uint8_t al = cap[1] & 0x01 ? 0x01 : 0x02;                               /* sonoridad; si no, SNR */
    uint8_t mx = cap[3], mn = cap[2] < 2 ? 2 : cap[2];
    uint8_t bp = m == 0x01 || m == 0x02 ? 53 : 31;                          /* alta calidad de A2DP */
    if (bp > mx) bp = mx;
    if (bp < mn) bp = mn;
    g_cl.cfg[0] = (uint8_t)(f | m); g_cl.cfg[1] = (uint8_t)(bl | 0x04 | al); g_cl.cfg[2] = mn; g_cl.cfg[3] = bp;
}
static int a2dp_monta(void)
{
    g_cl.intentado = 1;
    C->a2dp = BT_A_CONECTANDO;
    if (g_cl.ch_sig < 0 && cl_abre_canal(CL_PSM_AVDTP) < 0) { paso("A2DP: los auriculares no abren AVDTP"); return -1; }
    if (!g_cl.conf_hecha) {
        if (av_orden(0x01, 0, 0, 4000)) { paso("A2DP: DISCOVER rechazado"); return -1; }
        int seid = -1;
        for (uint32_t o = 0; o + 2 <= g_cl.av_rsp_n; o += 2) {
            uint8_t a = g_cl.av_rsp[o], t = g_cl.av_rsp[o + 1];
            if (!(a & 0x02) && (t >> 4) == 0x00 && (t & 0x08)) { seid = a >> 2; break; }   /* libre, audio, sumidero */
        }
        if (seid < 1) { paso("A2DP: no tienen un sumidero de audio libre"); return -1; }
        uint8_t s1 = (uint8_t)(seid << 2);
        if (av_orden(0x02, &s1, 1, 4000)) { paso("A2DP: GET_CAPABILITIES rechazado"); return -1; }
        int sbc = 0;
        for (uint32_t o = 0; o + 2 <= g_cl.av_rsp_n;) {
            uint8_t cat = g_cl.av_rsp[o], l = g_cl.av_rsp[o + 1];
            if (o + 2u + l > g_cl.av_rsp_n) break;
            if (cat == 0x07 && l >= 6 && g_cl.av_rsp[o + 3] == 0x00 && (g_cl.av_rsp[o + 5] & 0x04)) { a2dp_elige(g_cl.av_rsp + o + 4); sbc = 1; }
            o += 2u + l;
        }
        if (!sbc) { paso("A2DP: no admiten SBC con 8 subbandas"); return -1; }
        uint8_t sc[12] = { s1, 1 << 2, 0x01, 0x00, 0x07, 0x06, 0x00, 0x00, g_cl.cfg[0], g_cl.cfg[1], g_cl.cfg[2], g_cl.cfg[3] };
        if (av_orden(0x03, sc, 12, 4000)) { paso("A2DP: no aceptaron la configuracion"); return -1; }
        g_cl.seid_r = seid; g_cl.conf_hecha = 1;
    }
    if (!g_cl.abierto) {
        uint8_t s1 = (uint8_t)(g_cl.seid_r << 2);
        if (av_orden(0x06, &s1, 1, 4000)) { paso("A2DP: OPEN rechazado"); return -1; }
        g_cl.abierto = 1; g_cl.inicio_ellos = 0;                         /* el OPEN es nuestro: el canal de medios tambien */
    }
    if (g_cl.ch_med < 0 && g_cl.inicio_ellos) {                         /* el OPEN fue suyo: el canal de medios lo abren ellos */
        uint64_t t0 = ahora(); while (g_cl.usado && g_cl.ch_med < 0 && ahora() - t0 < 3000) atiende(20);
    }
    if (g_cl.ch_med < 0 && cl_abre_canal(CL_PSM_AVDTP) < 0) { paso("A2DP: no se abrio el canal de medios"); return -1; }
    return 0;
}
/* frecuencia, bloques, modo... del codificador segun g_cl.cfg */
static int a2dp_codificador(void)
{
    static const uint8_t FR[4] = { 0x80, 0x40, 0x20, 0x10 };
    int f = -1; for (int i = 0; i < 4; i++) if (g_cl.cfg[0] & FR[i]) f = i;
    int m = g_cl.cfg[0] & 0x01 ? SBC_CONJUNTO : g_cl.cfg[0] & 0x02 ? SBC_ESTEREO : g_cl.cfg[0] & 0x04 ? SBC_DUAL : SBC_MONO;
    int b = g_cl.cfg[1] & 0x10 ? 16 : g_cl.cfg[1] & 0x20 ? 12 : g_cl.cfg[1] & 0x40 ? 8 : 4;
    int a = g_cl.cfg[1] & 0x01 ? SBC_SONORIDAD : SBC_SNR;
    if (f < 0 || !(g_cl.cfg[1] & 0x04)) return -1;
    if (sbc_enc_inicia(&g_sbc, f, b, m, a, g_cl.cfg[3])) return -1;
    static const uint32_t HZ[4] = { 16000, 32000, 44100, 48000 };
    C->a2dp_frec = HZ[f]; C->a2dp_bitpool = g_cl.cfg[3];
    C->a2dp_mtu = g_cl.ch_med >= 0 ? g_cl.ch[g_cl.ch_med].mtu : 0;
    g_au_n = 0; g_rs_fase = 0; g_rs_ant[0] = g_rs_ant[1] = 0; g_rs_hay_b = 0;
    return 0;
}

/* ---------------------------------------------------------------- el sonido: del anillo, remuestreado, a SBC y por RTP */
static uint8_t au_byte(uint32_t i) { return ((const uint8_t *)(uintptr_t)(BT_SH_VA + BT_AU_OFF))[i % BT_AU_RING]; }
static void au_descarta(void) { BAR(); C->au_cola = C->au_cab; }
/* lleva del anillo a g_au_pcm hasta tener `quiero` frames remuestreados (o hasta que no haya mas). Remuestreo lineal: A es la muestra
 * de entrada anterior, B la siguiente y g_rs_fase (Q32) lo que va de A a B. */
static void au_llena(uint32_t quiero)
{
    uint32_t fin = C->a2dp_frec, ini = C->au_frec;
    if (ini < 8000 || ini > 96000) ini = fin;
    const uint64_t UNO = (uint64_t)1 << 32, paso_q = ((uint64_t)ini << 32) / fin;
    if (quiero > sizeof g_au_pcm / 4) quiero = sizeof g_au_pcm / 4;
    BAR();
    uint32_t h = C->au_cab, q = C->au_cola;
    if (h - q > BT_AU_RING) q = h;
    while (g_au_n < quiero) {
        while (g_rs_fase >= UNO) {                                          /* la salida ya paso de B: B pasa a ser A */
            if (!g_rs_hay_b) {
                if (h - q < 4) goto fin;
                for (int c = 0; c < 2; c++) g_rs_b[c] = (int16_t)(au_byte(q + 2 * c) | au_byte(q + 2 * c + 1) << 8);
                q += 4;
            }
            g_rs_ant[0] = g_rs_b[0]; g_rs_ant[1] = g_rs_b[1]; g_rs_hay_b = 0; g_rs_fase -= UNO;
        }
        if (!g_rs_hay_b) {
            if (h - q < 4) break;
            for (int c = 0; c < 2; c++) g_rs_b[c] = (int16_t)(au_byte(q + 2 * c) | au_byte(q + 2 * c + 1) << 8);
            q += 4; g_rs_hay_b = 1;
        }
        int32_t fr = (int32_t)(g_rs_fase >> 16);                            /* 0..65535 */
        int16_t *o = (int16_t *)(void *)(g_au_pcm + g_au_n * 4);
        for (int c = 0; c < 2; c++) o[c] = (int16_t)(g_rs_ant[c] + (int32_t)(((int64_t)(g_rs_b[c] - g_rs_ant[c]) * fr) >> 16));
        g_au_n++;
        g_rs_fase += paso_q;
    }
fin:
    BAR(); C->au_cola = q;
}
static void a2dp_bombea(void)
{
    if (!g_cl.sonando || g_cl.ch_med < 0) return;
    uint32_t tam = sbc_enc_tam(&g_sbc), mues = sbc_enc_muestras(&g_sbc);
    uint32_t mtu = g_cl.ch[g_cl.ch_med].mtu, lim = (uint32_t)g_acl_mtu - 4;
    if (mtu > lim) mtu = lim;
    if (mtu > 1000) mtu = 1000;
    uint32_t nfr = mtu > 13 ? (mtu - 13) / tam : 0;
    if (nfr > 15) nfr = 15;
    if (!nfr) return;
    int nch = g_sbc.modo == SBC_MONO ? 1 : 2;
    for (int vuelta = 0; vuelta < 8 && g_cred >= 2; vuelta++) {
        au_llena(nfr * mues);
        if (g_au_n < nfr * mues) return;
        static uint8_t pk[1024];
        pk[0] = 0x80; pk[1] = 0x60;
        pk[2] = (uint8_t)(g_cl.seq >> 8); pk[3] = (uint8_t)g_cl.seq;
        pk[4] = (uint8_t)(g_cl.ts >> 24); pk[5] = (uint8_t)(g_cl.ts >> 16); pk[6] = (uint8_t)(g_cl.ts >> 8); pk[7] = (uint8_t)g_cl.ts;
        pk[8] = 0; pk[9] = 0; pk[10] = 0; pk[11] = 1;
        pk[12] = (uint8_t)nfr;
        uint32_t n = 13;
        static int16_t mono[128];
        for (uint32_t f = 0; f < nfr; f++) {
            const int16_t *src = (const int16_t *)(const void *)(g_au_pcm + f * mues * 4);
            if (nch == 1) { for (uint32_t i = 0; i < mues; i++) mono[i] = (int16_t)(((int32_t)src[2 * i] + src[2 * i + 1]) / 2); src = mono; }
            int k = sbc_enc_trama(&g_sbc, src, pk + n, sizeof pk - n);
            if (k < 0) return;
            n += (uint32_t)k;
        }
        uint32_t usados = nfr * mues;
        memmove(g_au_pcm, g_au_pcm + usados * 4, (g_au_n - usados) * 4); g_au_n -= usados;
        if (cl_l2(g_cl.ch[g_cl.ch_med].remoto, pk, n) != 0) return;
        g_cl.seq++; g_cl.ts += usados;
        C->a2dp_paquetes++; C->a2dp_tramas += nfr;
    }
}
/* en el bucle principal: empezar y pausar segun suene algo, montar A2DP si hace falta */
static void cl_mantiene(void)
{
    if (!g_cl.usado) {
        C->a2dp = BT_A_NADA;
        if (!g_cl_auto && C->estado == BT_E_LISTO && ahora() > 4000) {     /* al arrancar: los auriculares vinculados, una vez */
            g_cl_auto = 1;
            for (uint32_t i = 0; i < C->nvinc; i++) if (C->vinc[i].tipo_dir == BT_DIR_CLASICO) {
                if (cl_conecta(C->vinc[i].addr) == 0 && cl_asegura() == 0) { if (a2dp_monta() == 0) a2dp_codificador(); else cl_corta(); }
                else cl_corta();
                break;
            }
        }
        if (C->au_on) au_descarta();
        return;
    }
    if (g_cl.vinc < 0) {                                                /* conectados pero aun sin vincular: se esta emparejando */
        if (ahora() - g_cl.t0 > 60000) cl_corta();
        return;
    }
    if (g_cl.cifrado != 1) {
        if (ahora() - g_cl.t0 > 3000 && !g_cl.intentado) { g_cl.intentado = 1; if (cl_asegura()) cl_corta(); }
        return;
    }
    if (!g_cl.abierto || g_cl.ch_med < 0) {
        if (C->au_on) au_descarta();
        /* si los auriculares montan ellos el AVDTP (al reconectar suelen hacerlo), se les deja; si no, se monta desde aqui */
        uint64_t plazo = g_cl.ch_sig >= 0 || g_cl.inicio_ellos ? 4000 : 1500;
        if (!g_cl.intentado && ahora() - g_cl.t0 > plazo) {
            if (a2dp_monta()) { C->a2dp = BT_A_NADA; paso("A2DP: no se pudo montar"); }
        }
        if (!g_cl.abierto || g_cl.ch_med < 0) return;
    }
    if (C->a2dp < BT_A_LISTO) { if (a2dp_codificador() == 0) C->a2dp = BT_A_LISTO; else return; }
    C->a2dp_vinc = g_cl.vinc; C->conectado[g_cl.vinc] = 2;
    uint8_t s1 = (uint8_t)(g_cl.seid_r << 2);
    if (C->au_on && !g_cl.sonando) {
        if (g_cl.inicio_ellos && !g_cl.seid_r) return;
        if (av_orden(0x07, &s1, 1, 3000) == 0) { g_cl.sonando = 1; a2dp_codificador(); }
        else { au_descarta(); return; }
    }
    if (g_cl.sonando) {
        C->a2dp = BT_A_SONANDO;
        if (C->au_on) g_cl.sin_sonido_t = ahora();
        a2dp_bombea();
        if (!C->au_on && ahora() - g_cl.sin_sonido_t > 3000) {         /* 3 s sin sonido: pausa (ahorra bateria a los auriculares) */
            if (av_orden(0x09, &s1, 1, 3000) == 0) g_cl.sonando = 0;
            au_descarta();
        }
    } else C->a2dp = BT_A_LISTO;
}

/* ---------------------------------------------------------------- emparejar y conectar desde el nucleo */
static void a2dp_falla(const char *que)                              /* el error con el paso en que se quedo (A2DP: ...) */
{
    char t[128]; uint32_t i = 0;
    for (; que[i] && i + 1 < sizeof t; i++) t[i] = que[i];
    const char *pp = C->paso;
    if (pp[0] == 'A' && i + 3 < sizeof t) { t[i++] = ' '; t[i++] = '('; for (uint32_t k = 0; pp[k] && i + 2 < sizeof t; k++) t[i++] = pp[k]; t[i++] = ')'; }
    t[i] = 0; falla(t);
}
static void cl_empareja(struct bt_disp *d)
{
    uint32_t mayor = (d->clase >> 8) & 0x1F;
    if (mayor != 4) { falla("de los clasicos, por ahora solo auriculares y altavoces"); C->estado = BT_E_LISTO; return; }
    paso("conectando (clasico)");
    if (cl_conecta(d->addr)) { falla("el dispositivo no contesto (esta encendido y en modo emparejar?)"); C->estado = BT_E_LISTO; return; }
    g_cl.clase = d->clase;
    paso("emparejando");
    if (cl_asegura() || !g_cl.clave_ok) { cl_corta(); falla("no se pudo emparejar"); C->estado = BT_E_LISTO; return; }
    struct bt_vinc *v = &C->vinc[C->nvinc];
    memset(v, 0, sizeof *v);
    memcpy(v->addr, g_cl.addr, 6); v->tipo_dir = BT_DIR_CLASICO; v->hid = BT_HID_AUDIO;
    memcpy(v->ltk, g_cl.clave, 16); v->tam_clave = 16;
    memcpy(v->nombre, d->nombre, sizeof v->nombre); v->nombre[sizeof v->nombre - 1] = 0;
    g_cl.vinc = (int)C->nvinc; C->conectado[g_cl.vinc] = 1; C->informes[g_cl.vinc] = 0;
    BAR(); C->nvinc = C->nvinc + 1; C->vinc_seq = C->vinc_seq + 1;
    memset(g_cl.clave, 0, 16);
    paso("A2DP");
    if (a2dp_monta() || a2dp_codificador()) { a2dp_falla("emparejado, pero el audio no se pudo poner en marcha"); C->estado = BT_E_LISTO; return; }
    C->a2dp = BT_A_LISTO; C->a2dp_vinc = g_cl.vinc; C->conectado[g_cl.vinc] = 2;
    C->resultado = 0; paso("listo"); C->estado = BT_E_LISTO;
}
static void cl_conecta_vinc(uint32_t idx)
{
    C->resultado = -1; C->err[0] = 0;
    if (idx >= C->nvinc || C->vinc[idx].tipo_dir != BT_DIR_CLASICO) { falla("no son unos auriculares vinculados"); C->estado = BT_E_LISTO; return; }
    if (g_cl.usado && memcmp(g_cl.addr, C->vinc[idx].addr, 6)) cl_corta();
    paso("conectando (clasico)");
    if (cl_conecta(C->vinc[idx].addr) || cl_asegura()) { cl_corta(); falla("no contestan (estan encendidos?)"); C->estado = BT_E_LISTO; return; }
    if (a2dp_monta() || a2dp_codificador()) { cl_corta(); a2dp_falla("el audio no se pudo poner en marcha"); C->estado = BT_E_LISTO; return; }
    C->a2dp = BT_A_LISTO; C->a2dp_vinc = g_cl.vinc; C->conectado[g_cl.vinc] = 2;
    C->resultado = 0; paso("listo"); C->estado = BT_E_LISTO;
}
