/* SOMA_447_WIFI_HT: 802.11n/ac sin hardware (ver wifi_ht.h). Las referencias son IEEE 802.11-2020 y lo que hacen mac80211 e
 * iwlmvm en Linux (ieee80211_sta_manage_reorder_buf, iwl_mvm_phy_ctxt_cmd, iwl_mvm_sta_send_to_fw, iwl_mvm_mac_ctxt_set_ht_flags). */
#include "wifi_ht.h"
#include "mem.h"

static uint16_t g16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t g32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void p16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void p32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

/* ------------------------------------------------------------------------------------------------ lo que anuncia el AP */
static uint8_t vht_ss(uint16_t map)
{
    uint8_t n = 0;
    for (int i = 0; i < 8 && ((map >> (2 * i)) & 3u) != 3u; i++) n++;
    return n;
}
void wifi_ht_parse(const uint8_t *ies, uint32_t len, struct wifi_ap_ht *o)
{
    memset(o, 0, sizeof *o);
    for (uint32_t i = 0; i + 2 <= len && i + 2u + ies[i + 1] <= len; i += 2u + ies[i + 1]) {
        uint8_t id = ies[i], l = ies[i + 1]; const uint8_t *d = ies + i + 2;
        if (id == 45 && l >= 26) {                                       /* HT Capabilities */
            o->ht = 1; o->ht_cap = g16(d); o->ht_ampdu = d[2];
            uint8_t ss = 0; for (int k = 0; k < 4; k++) if (d[3 + k]) ss = (uint8_t)(k + 1);
            o->ht_ss = ss ? ss : 1;
        } else if (id == 61 && l >= 22) {                                /* HT Operation */
            o->ht_primary = d[0]; o->ht_sec = d[1] & 3u; o->ht_width_any = (d[1] >> 2) & 1u; o->ht_prot = g16(d + 2) & 3u;
        } else if (id == 191 && l >= 12) {                               /* VHT Capabilities */
            o->vht = 1; o->vht_cap = g32(d); o->vht_ss = vht_ss(g16(d + 4));
            if (!o->vht_ss) o->vht_ss = 1;
        } else if (id == 192 && l >= 5) {                                /* VHT Operation */
            o->vht_width = d[0]; o->vht_seg0 = d[1]; o->vht_seg1 = d[2];
        } else if (id == 221 && l >= 7 && d[0] == 0x00 && d[1] == 0x50 && d[2] == 0xF2 && d[3] == 2 && d[5] == 1) {   /* WMM */
            if (d[4] == 0 || d[4] == 1) o->wmm = 1;
            if (d[4] == 1 && l >= 24) {
                o->wmm_param = 1;
                for (int k = 0; k < 4; k++) {
                    const uint8_t *a = d + 8 + 4 * k; uint8_t aci = (a[0] >> 5) & 3u;
                    o->ac_aifsn[aci] = a[0] & 15u; o->ac_ecw[aci] = a[1]; o->ac_txop[aci] = g16(a + 2);
                }
            }
        }
    }
    if (o->vht && !o->ht) o->vht = 0;                                    /* VHT sin HT no existe */
}

/* ------------------------------------------------------------------------------------------------ con que se asocia SOMA */
static int ctrl_pos(int primary, int center)
{
    switch ((primary - center) * 5) {
    case -70: return 3; case -50: return 2; case -30: return 1; case -10: return 0;
    case 10: return 4; case 30: return 5; case 50: return 6; case 70: return 7;
    default: return 0;
    }
}
int wifi_ht_negotiate(const struct wifi_ap_ht *ap, uint8_t chan, int band5, int rx_chains, int allow, struct wifi_ht_link *l)
{
    memset(l, 0, sizeof *l);
    l->primary = chan; l->center = chan; l->nss = 1;
    /* EDCA por defecto de WMM, en el orden del firmware (BK, BE, VI, VO) */
    static const uint16_t cmin[4] = { 15, 15, 7, 3 }, cmax[4] = { 1023, 1023, 15, 7 }, txop[4] = { 0, 0, 3008, 1504 };
    static const uint8_t aifs[4] = { 7, 3, 2, 2 };
    for (int i = 0; i < 4; i++) { l->ac_cwmin[i] = cmin[i]; l->ac_cwmax[i] = cmax[i]; l->ac_txop_us[i] = txop[i]; l->ac_aifsn[i] = aifs[i]; }
    if (!allow || !ap->ht || !ap->wmm) return 0;                         /* HT exige QoS (WMM) */
    l->ht = 1; l->wmm = 1;
    l->vht = (uint8_t)(band5 && ap->vht);
    if (ap->wmm_param) {
        static const uint8_t ucode[4] = { 1, 0, 2, 3 };                  /* ACI del AP (BE, BK, VI, VO) -> AC del firmware */
        for (int a = 0; a < 4; a++) {
            int u = ucode[a]; uint8_t e = ap->ac_ecw[a];
            l->ac_aifsn[u] = ap->ac_aifsn[a] ? ap->ac_aifsn[a] : 2;
            l->ac_cwmin[u] = (uint16_t)((1u << (e & 15u)) - 1u); l->ac_cwmax[u] = (uint16_t)((1u << (e >> 4)) - 1u);
            if (l->ac_cwmax[u] < l->ac_cwmin[u]) l->ac_cwmax[u] = l->ac_cwmin[u];
            l->ac_txop_us[u] = (uint16_t)(ap->ac_txop[a] * 32u);
        }
    }
    int ss = l->vht ? ap->vht_ss : ap->ht_ss;
    l->nss = (uint8_t)(rx_chains >= 2 && ss >= 2 ? 2 : 1);
    if (band5) {                                                         /* en 2,4 GHz siempre 20 MHz (como anuncia SOMA) */
        if (l->vht && ap->vht_width >= 1 && ap->vht_seg0) {
            int c = ap->vht_seg0;
            if (ap->vht_width == 2) c = chan < c ? c - 8 : c + 8;       /* 160 al estilo antiguo: el centro es el del de 160 */
            int d = (int)chan - c;
            if (d == -6 || d == -2 || d == 2 || d == 6) { l->width = WHT_W80; l->center = (uint8_t)c; }
        }
        if (l->width == WHT_W20 && ap->ht_width_any && (ap->ht_sec == 1 || ap->ht_sec == 3)) {
            l->width = WHT_W40; l->center = (uint8_t)(ap->ht_sec == 1 ? chan + 2 : chan - 2);
        }
    }
    l->ctrl_pos = (uint8_t)ctrl_pos(chan, l->center);
    uint32_t agg = l->vht ? (ap->vht_cap >> 23) & 7u : ap->ht_ampdu & 3u, dens = (ap->ht_ampdu >> 2) & 7u;
    l->sta_flags = ((uint32_t)l->width << 26) | (l->nss >= 2 ? 1u << 28 : 0) | (agg << 19) | (dens << 23);
    l->sta_flags_msk = (3u << 26) | (3u << 28) | (7u << 19) | (7u << 23);
    if (ap->ht_prot == 1 || ap->ht_prot == 3 || (ap->ht_prot == 2 && l->width > WHT_W20)) l->prot_flags = (1u << 23) | (1u << 24);
    l->qos_flags = 1u | 2u;                                              /* UPDATE_EDCA y TGN */
    return 1;
}
uint32_t wifi_ap_mbps(const struct wifi_ap_ht *ap, uint8_t chan, int rssi, int rx_chains, int allow)      /* SOMA_1115_BANDA */
{
    static const int8_t sens[10] = { -82, -79, -77, -74, -70, -66, -65, -64, -59, -57 };      /* a 20 MHz y un flujo; el doble de ancho, o dos flujos, piden 3 dB mas */
    static const uint16_t r[3][10] = { { 65, 130, 195, 260, 390, 520, 585, 650, 780, 780 }, { 135, 270, 405, 540, 810, 1080, 1215, 1350, 1620, 1800 }, { 293, 585, 878, 1170, 1755, 2340, 2633, 2925, 3510, 3900 } };
    static const int8_t sg[8] = { -82, -81, -79, -77, -74, -70, -66, -65 }; static const uint16_t rg[8] = { 60, 90, 120, 180, 240, 360, 480, 540 };      /* 11a/g */
    struct wifi_ht_link l; int band5 = chan > 14; uint32_t mejor = 0;
    if (wifi_ht_negotiate(ap, chan, band5, rx_chains, allow, &l)) {
        for (int w = 0; w <= l.width && w < 3; w++) for (int n = 1; n <= l.nss; n++) for (int m = 0; m < (l.vht ? 10 : 8); m++)
            if (rssi >= sens[m] + 3 * w + 3 * (n - 1) && (uint32_t)r[w][m] * (uint32_t)n > mejor) mejor = (uint32_t)r[w][m] * (uint32_t)n;
    } else for (int m = 0; m < 8; m++) if (rssi >= sg[m]) mejor = rg[m] / 2u;                 /* sin juntar tramas, la mitad se va en esperas */
    return (band5 ? mejor : mejor / 2u) / 10u;
}
uint32_t wifi_ht_assoc_ies(const struct wifi_ht_link *l, int band5, int rx_chains, uint8_t *o)
{
    uint32_t n = 0;
    if (!l->ht) return 0;
    uint16_t cap = 0x0001 | 0x000C | 0x0020 | 0x0100;                    /* LDPC, sin ahorro SM, SGI 20, recibe STBC de 1 flujo */
    if (band5) cap |= 0x0002 | 0x0040;                                   /* 20/40 MHz y SGI 40 (solo en 5 GHz) */
    o[n++] = 45; o[n++] = 26; p16(o + n, cap); n += 2;
    o[n++] = 0x03 | (6u << 2);                                           /* A-MPDU de hasta 64 KiB, separacion 8 us (como iwlwifi) */
    memset(o + n, 0, 16); o[n] = 0xFF; if (rx_chains >= 2) o[n + 1] = 0xFF; o[n + 12] = 0x01; n += 16;   /* MCS 0-7 (0-15), TX definido */
    memset(o + n, 0, 7); n += 7;                                         /* extendidas, TxBF, ASEL */
    if (l->vht && band5) {
        uint32_t vc = (1u << 4) | (1u << 5) | (1u << 8) | (3u << 23);   /* LDPC, SGI 80, recibe STBC 1, A-MPDU de 64 KiB */
        uint16_t map = rx_chains >= 2 ? 0xFFFA : 0xFFFE;                 /* MCS 0-9 en 1 o 2 flujos */
        o[n++] = 191; o[n++] = 12; p32(o + n, vc); n += 4;
        p16(o + n, map); p16(o + n + 2, 0); p16(o + n + 4, map); p16(o + n + 6, 0); n += 8;
    }
    if (l->wmm) { static const uint8_t w[9] = { 221, 7, 0x00, 0x50, 0xF2, 2, 0, 1, 0 }; memcpy(o + n, w, 9); n += 9; }
    return n;
}

/* ------------------------------------------------------------------------------------------------ Block Ack */
int wifi_addba_req_parse(const uint8_t *b, uint32_t n, struct wifi_addba *o)
{
    if (n < 9 || b[0] != 3 || b[1] != 0) return -1;
    uint16_t pa = g16(b + 3);
    o->token = b[2]; o->amsdu = pa & 1u; o->policy = (pa >> 1) & 1u; o->tid = (pa >> 2) & 15u; o->bufsz = pa >> 6;
    o->timeout = g16(b + 5); o->ssn = g16(b + 7) >> 4;
    return o->tid < 8 ? 0 : -1;
}
int wifi_delba_parse(const uint8_t *b, uint32_t n, uint8_t *tid, int *initiator)
{
    if (n < 6 || b[0] != 3 || b[1] != 2) return -1;
    uint16_t pa = g16(b + 2);
    *tid = (uint8_t)(pa >> 12); *initiator = (pa >> 11) & 1;
    return 0;
}
static uint32_t act_hdr(uint8_t *f, const uint8_t *ap, const uint8_t *me)
{
    memset(f, 0, 24); f[0] = 0xD0;
    memcpy(f + 4, ap, 6); memcpy(f + 10, me, 6); memcpy(f + 16, ap, 6);
    return 24;
}
uint32_t wifi_addba_resp(uint8_t *f, const uint8_t *ap, const uint8_t *me, const struct wifi_addba *r, uint16_t status, uint16_t bufsz)
{
    uint32_t n = act_hdr(f, ap, me);
    f[n++] = 3; f[n++] = 1; f[n++] = r->token;
    p16(f + n, status); n += 2;
    p16(f + n, (uint16_t)((1u << 1) | ((uint32_t)r->tid << 2) | ((uint32_t)bufsz << 6))); n += 2;   /* inmediato, sin A-MSDU dentro */
    p16(f + n, r->timeout); n += 2;
    return n;
}
uint32_t wifi_delba(uint8_t *f, const uint8_t *ap, const uint8_t *me, uint8_t tid, uint16_t reason)
{
    uint32_t n = act_hdr(f, ap, me);
    f[n++] = 3; f[n++] = 2;
    p16(f + n, (uint16_t)((uint32_t)tid << 12)); n += 2;                 /* nosotros somos el receptor (no el iniciador) */
    p16(f + n, reason); n += 2;
    return n;
}

/* ------------------------------------------------------------------------------------------------ reordenacion */
static int sn_less(uint16_t a, uint16_t b) { return ((a - b) & 0x800u) != 0; }
static uint16_t sn_add(uint16_t a, uint16_t d) { return (uint16_t)((a + d) & 0xFFFu); }
void wifi_rob_start(struct wifi_rob *r, uint8_t *mem, uint16_t ssn, uint16_t size)
{
    uint32_t in = r->in, out = r->out, old = r->old, dup = r->dup, to = r->timeouts, big = r->big;
    memset(r, 0, sizeof *r);
    r->in = in; r->out = out; r->old = old; r->dup = dup; r->timeouts = to; r->big = big;   /* los contadores siguen */
    r->mem = mem; r->head = ssn & 0xFFFu; r->size = size && size <= WIFI_ROB_MAX ? size : WIFI_ROB_MAX; r->on = mem != 0;
}
static void rel_one(struct wifi_rob *r, wifi_rob_out out)            /* el hueco de head: si tiene trama, sale; head avanza */
{
    uint16_t i = r->head % r->size;
    if (r->have[i]) { r->have[i] = 0; r->stored--; r->out++; out(r->mem + (uint32_t)i * WIFI_ROB_SLOT, r->len[i], r->stat[i]); }
    r->head = sn_add(r->head, 1);
}
static void rel_upto(struct wifi_rob *r, uint16_t sn, wifi_rob_out out)
{
    while (sn_less(r->head, sn)) { if (!r->stored) { r->head = sn; break; } rel_one(r, out); }
}
static void rel_ready(struct wifi_rob *r, wifi_rob_out out)
{
    while (r->stored && r->have[r->head % r->size]) rel_one(r, out);
}
void wifi_rob_stop(struct wifi_rob *r, wifi_rob_out out)
{
    if (r->on) rel_upto(r, sn_add(r->head, r->size), out);
    r->on = 0; r->stored = 0;
    memset(r->have, 0, sizeof r->have);
}
void wifi_rob_rx(struct wifi_rob *r, uint16_t sn, const uint8_t *f, uint32_t n, uint32_t stat, uint64_t now_ms, wifi_rob_out out)
{
    sn &= 0xFFFu; r->in++;
    if (!r->on) { out(f, n, stat); return; }
    if (sn_less(sn, r->head)) { r->old++; return; }                     /* repetida o ya pasada */
    if (!sn_less(sn, sn_add(r->head, r->size))) rel_upto(r, sn_add(sn, (uint16_t)(0x1000u - r->size + 1u)), out);   /* se sale de la ventana: la ventana avanza */
    uint16_t i = sn % r->size;
    if (r->have[i]) { r->dup++; return; }
    if (sn == r->head && !r->stored) { r->head = sn_add(r->head, 1); r->out++; out(f, n, stat); return; }
    if (n > WIFI_ROB_SLOT) { r->big++; return; }
    memcpy(r->mem + (uint32_t)i * WIFI_ROB_SLOT, f, n);
    r->len[i] = (uint16_t)n; r->stat[i] = stat; r->t[i] = now_ms; r->have[i] = 1; r->stored++;
    rel_ready(r, out);
}
void wifi_rob_bar(struct wifi_rob *r, uint16_t ssn, wifi_rob_out out)
{
    if (!r->on) return;
    ssn &= 0xFFFu;
    if (sn_less(r->head, ssn)) rel_upto(r, ssn, out);
    rel_ready(r, out);
}
void wifi_rob_tick(struct wifi_rob *r, uint64_t now_ms, wifi_rob_out out)
{
    if (!r->on) return;
    for (int guard = 0; r->stored && guard < WIFI_ROB_MAX; guard++) {
        rel_ready(r, out);
        if (!r->stored) break;
        uint16_t sn = r->head; int k = 0;                                /* la primera guardada detras del hueco */
        while (k < r->size && !r->have[sn % r->size]) { sn = sn_add(sn, 1); k++; }
        if (k >= r->size) { r->stored = 0; break; }
        if (now_ms - r->t[sn % r->size] < WIFI_ROB_TIMEOUT_MS) break;
        r->timeouts++;
        rel_upto(r, sn, out);                                            /* se da por perdido lo que falta delante */
    }
}

/* ------------------------------------------------------------------------------------------------ A-MSDU */
int wifi_amsdu_split(const uint8_t *b, uint32_t n, wifi_msdu_fn fn, void *ctx)
{
    static const uint8_t snap[6] = { 0xAA, 0xAA, 0x03, 0x00, 0x00, 0x00 };
    for (int pass = 0; pass < 2; pass++) {                               /* primero se comprueba entero; luego se entrega */
        uint32_t off = 0; int k = 0;
        while (off < n) {
            if (n - off < 14) return -1;
            uint32_t l = (uint32_t)(b[off + 12] << 8 | b[off + 13]);
            if (l > n - off - 14) return -1;
            if (k == 0 && !memcmp(b, snap, 6)) return -1;                /* el ataque de A-MSDU inyectado (FragAttacks, CVE-2020-24588) */
            if (pass) fn(ctx, b + off, b + off + 6, b + off + 14, l);
            off += 14 + l; k++;
            if (off < n) { off = (off + 3u) & ~3u; if (off > n) return -1; }
        }
        if (!k) return -1;
        if (pass) return k;
    }
    return -1;
}

/* ------------------------------------------------------------------------------------------------ velocidades */
static const uint32_t r20[10] = { 6500, 13000, 19500, 26000, 39000, 52000, 58500, 65000, 78000, 86700 };
static const uint32_t r40[10] = { 13500, 27000, 40500, 54000, 81000, 108000, 121500, 135000, 162000, 180000 };
static const uint32_t r80[10] = { 29300, 58500, 87800, 117000, 175500, 234000, 263300, 292500, 351000, 390000 };
uint32_t wifi_rate_kbps(uint32_t rnf)
{
    uint32_t w = (rnf >> 11) & 3u, m, ss, k;
    if (rnf & WIFI_RATE_VHT) { m = rnf & 15u; ss = ((rnf >> 4) & 3u) + 1u; if (m > 9) return 0; }
    else if (rnf & WIFI_RATE_HT) { m = rnf & 0x7Fu; if (m > 31) return 0; ss = m / 8u + 1u; m %= 8u; }
    else if (rnf & WIFI_RATE_CCK) {
        switch (rnf & 0xFFu) { case 10: return 1000; case 20: return 2000; case 55: return 5500; case 110: return 11000; default: return 0; }
    } else {
        switch (rnf & 0xFFu) { case 13: return 6000; case 15: return 9000; case 5: return 12000; case 7: return 18000;
                               case 9: return 24000; case 11: return 36000; case 1: return 48000; case 3: return 54000; default: return 0; }
    }
    k = w == 0 ? r20[m] : w == 1 ? r40[m] : r80[m] * (w == 3 ? 2u : 1u);
    k *= ss;
    if (rnf & WIFI_RATE_SGI) k = k / 9u * 10u;
    return k;
}
static uint32_t put(char *o, uint32_t at, uint32_t cap, const char *s) { while (*s && at + 1 < cap) o[at++] = *s++; o[at < cap ? at : cap - 1] = 0; return at; }
static uint32_t putn(char *o, uint32_t at, uint32_t cap, uint32_t v)
{
    char t[12]; int i = 0; do { t[i++] = (char)('0' + v % 10u); v /= 10u; } while (v && i < 11);
    while (i && at + 1 < cap) o[at++] = t[--i];
    o[at < cap ? at : cap - 1] = 0; return at;
}
uint32_t wifi_rate_name(uint32_t rnf, char *o, uint32_t cap)
{
    uint32_t n = 0, w = (rnf >> 11) & 3u;
    if (!cap) return 0;
    o[0] = 0;
    if (rnf & (WIFI_RATE_VHT | WIFI_RATE_HT)) {
        int vht = (rnf & WIFI_RATE_VHT) != 0;
        uint32_t m = vht ? rnf & 15u : rnf & 0x7Fu, ss = vht ? ((rnf >> 4) & 3u) + 1u : (rnf & 0x7Fu) / 8u + 1u;
        n = put(o, n, cap, vht ? "VHT MCS " : "HT MCS "); n = putn(o, n, cap, vht ? m : m % 8u);
        if (ss > 1) { n = put(o, n, cap, " x"); n = putn(o, n, cap, ss); }
        n = put(o, n, cap, " "); n = putn(o, n, cap, 20u << w); n = put(o, n, cap, " MHz");
        if (rnf & WIFI_RATE_SGI) n = put(o, n, cap, " SGI");
    } else n = put(o, n, cap, (rnf & WIFI_RATE_CCK) ? "CCK" : "OFDM");
    return n;
}
uint32_t wifi_ht_tx_rate(int mcs) { return (uint32_t)(mcs & 7) | WIFI_RATE_HT | WIFI_RATE_ANT_A; }
