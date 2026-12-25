/* SOMA_447_WIFI_HT: lo de 802.11n/ac que no depende de la tarjeta (src/drivers/wifi_ht.c):
 *   - lo que anuncia el AP y con que se asocia SOMA (ancho, canal primario, flujos, banderas del firmware, EDCA)
 *   - los elementos de la peticion de asociacion (y que se leen igual que los de un AP)
 *   - ADDBA / DELBA
 *   - el bufer de reordenacion: miles de tramas desordenadas, repetidas, perdidas y con el numero de secuencia dando la vuelta
 *   - A-MSDU (y el ataque de A-MSDU inyectado)
 *   - las velocidades de rate_n_flags
 *     cc ... tests/test_wifi_ht_447.c src/drivers/wifi_ht.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "wifi_ht.h"

static int fails, checks;
#define CK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLO: " __VA_ARGS__); printf("\n"); } } while (0)
static uint64_t S = 0x9E3779B97F4A7C15ull;
static uint32_t rnd(void) { S ^= S << 13; S ^= S >> 7; S ^= S << 17; return (uint32_t)(S >> 11); }

/* una baliza de un AP 802.11ac de 2 flujos en el canal 36 (80 MHz, centro 42), WPA2 y WMM */
static uint32_t baliza(uint8_t *b, uint8_t prim, uint8_t sec, uint8_t wany, uint8_t vw, uint8_t seg0, int wmm, int vht, uint8_t prot)
{
    uint32_t n = 0;
    const uint8_t ssid[] = { 0, 4, 'c', 'a', 's', 'a' }; memcpy(b + n, ssid, sizeof ssid); n += sizeof ssid;
    const uint8_t rates[] = { 1, 8, 0x8C, 0x12, 0x98, 0x24, 0xB0, 0x48, 0x60, 0x6C }; memcpy(b + n, rates, sizeof rates); n += sizeof rates;
    b[n++] = 45; b[n++] = 26; b[n++] = 0xEF; b[n++] = 0x09; b[n++] = 0x17; memset(b + n, 0, 16); b[n] = 0xFF; b[n + 1] = 0xFF; n += 16; memset(b + n, 0, 7); n += 7;
    b[n++] = 61; b[n++] = 22; b[n++] = prim; b[n++] = (uint8_t)(sec | (wany << 2)); b[n++] = prot; b[n++] = 0; memset(b + n, 0, 18); n += 18;
    if (vht) {
        b[n++] = 191; b[n++] = 12; b[n++] = 0xB2; b[n++] = 0x01; b[n++] = 0x80; b[n++] = 0x33; b[n++] = 0xFA; b[n++] = 0xFF; b[n++] = 0; b[n++] = 0; b[n++] = 0xFA; b[n++] = 0xFF; b[n++] = 0; b[n++] = 0;
        b[n++] = 192; b[n++] = 5; b[n++] = vw; b[n++] = seg0; b[n++] = 0; b[n++] = 0; b[n++] = 0;
    }
    if (wmm) {
        const uint8_t w[] = { 221, 24, 0x00, 0x50, 0xF2, 2, 1, 1, 0x80, 0,
                              0x03, 0xA4, 0, 0,          /* BE: AIFSN 3, CW 15-1023 */
                              0x27, 0xA4, 0, 0,          /* BK: AIFSN 7 */
                              0x42, 0x43, 0x5E, 0,       /* VI: AIFSN 2, CW 7-15, TXOP 94 (3008 us) */
                              0x62, 0x32, 0x2F, 0 };     /* VO: AIFSN 2, CW 3-7, TXOP 47 (1504 us) */
        memcpy(b + n, w, sizeof w); n += sizeof w;
    }
    const uint8_t rsn[] = { 48, 20, 1, 0, 0x00, 0x0F, 0xAC, 4, 1, 0, 0x00, 0x0F, 0xAC, 4, 1, 0, 0x00, 0x0F, 0xAC, 2, 0x0C, 0 };
    memcpy(b + n, rsn, sizeof rsn); n += sizeof rsn;
    return n;
}

static void t_negocia(void)
{
    uint8_t b[512]; struct wifi_ap_ht ap; struct wifi_ht_link l;
    uint32_t n = baliza(b, 36, 1, 1, 1, 42, 1, 1, 0);
    wifi_ht_parse(b, n, &ap);
    CK(ap.ht && ap.vht && ap.wmm && ap.wmm_param, "el AP tiene HT, VHT y WMM (%d %d %d)", ap.ht, ap.vht, ap.wmm);
    CK(ap.ht_ss == 2 && ap.vht_ss == 2, "2 flujos (%u %u)", ap.ht_ss, ap.vht_ss);
    CK(ap.ht_primary == 36 && ap.ht_sec == 1 && ap.ht_width_any && ap.vht_width == 1 && ap.vht_seg0 == 42, "operacion HT/VHT leida");
    CK(ap.ht_ampdu == 0x17 && ((ap.vht_cap >> 23) & 7) == 7, "parametros A-MPDU (%02X, %u)", ap.ht_ampdu, (ap.vht_cap >> 23) & 7);

    CK(wifi_ht_negotiate(&ap, 36, 1, 2, 1, &l) == 1, "se asocia con HT");
    CK(l.vht && l.width == WHT_W80 && l.center == 42 && l.ctrl_pos == 1, "canal 36 en 80 MHz con centro 42: primario 2 por debajo (%u %u %u)", l.width, l.center, l.ctrl_pos);
    CK(l.nss == 2 && (l.sta_flags & (3u << 28)) == (1u << 28), "MIMO de 2 flujos");
    {   /* SOMA_1115_BANDA: lo esperable crece con la senal, y nunca pasa de lo que se negocia */
        uint32_t v = 0; int crece = 1; for (int s = -100; s <= -20; s++) { uint32_t q = wifi_ap_mbps(&ap, 36, s, 2, 1); if (q < v) crece = 0; v = q; }
        CK(crece && v == 780 && !wifi_ap_mbps(&ap, 36, -95, 2, 1), "80 MHz y 2 flujos: hasta 780 Mbit/s (%u)", v);
        CK(wifi_ap_mbps(&ap, 36, -40, 1, 1) == 390 && wifi_ap_mbps(&ap, 36, -40, 2, 0) == 27 && wifi_ap_mbps(&ap, 6, -40, 2, 1) == 65, "un flujo %u, sin HT %u, en 2,4 GHz %u", wifi_ap_mbps(&ap, 36, -40, 1, 1), wifi_ap_mbps(&ap, 36, -40, 2, 0), wifi_ap_mbps(&ap, 6, -40, 2, 1));
        CK(wifi_ap_mbps(&ap, 36, -70, 2, 1) > wifi_ap_mbps(&ap, 6, -50, 2, 1) && wifi_ap_mbps(&ap, 36, -76, 2, 1) < wifi_ap_mbps(&ap, 6, -60, 2, 1), "a -70 gana 5 GHz; a -76, 2,4");
    }
    CK(((l.sta_flags >> 26) & 3) == 2 && ((l.sta_flags >> 19) & 7) == 7 && ((l.sta_flags >> 23) & 7) == 5, "ADD_STA: 80 MHz, A-MPDU 2^(13+7), densidad 5 (%08X)", l.sta_flags);
    CK(l.qos_flags == 3 && l.prot_flags == 0, "MAC: EDCA y TGN, sin proteccion");
    CK(l.ac_aifsn[0] == 7 && l.ac_aifsn[1] == 3 && l.ac_cwmin[1] == 15 && l.ac_cwmax[1] == 1023, "EDCA: BK y BE del AP en su sitio");
    CK(l.ac_cwmin[2] == 7 && l.ac_cwmax[2] == 15 && l.ac_txop_us[2] == 3008 && l.ac_cwmin[3] == 3 && l.ac_cwmax[3] == 7 && l.ac_txop_us[3] == 1504, "EDCA: VI y VO (txop en us)");
    wifi_ht_negotiate(&ap, 48, 1, 2, 1, &l);
    CK(l.width == WHT_W80 && l.ctrl_pos == 5, "canal 48 en el 80 de centro 42: 2 por encima (%u)", l.ctrl_pos);
    wifi_ht_negotiate(&ap, 44, 1, 2, 1, &l);
    CK(l.ctrl_pos == 4, "canal 44: 1 por encima (%u)", l.ctrl_pos);
    wifi_ht_negotiate(&ap, 36, 1, 1, 1, &l);
    CK(l.nss == 1 && !(l.sta_flags & (3u << 28)), "con una antena: un flujo");
    n = baliza(b, 36, 1, 1, 2, 50, 1, 1, 0); wifi_ht_parse(b, n, &ap); wifi_ht_negotiate(&ap, 36, 1, 2, 1, &l);
    CK(l.width == WHT_W80 && l.center == 42 && l.ctrl_pos == 1, "160 MHz (al estilo antiguo, centro 50): SOMA usa el 80 primario (%u %u)", l.width, l.center);
    n = baliza(b, 40, 3, 1, 0, 0, 1, 0, 0); wifi_ht_parse(b, n, &ap); wifi_ht_negotiate(&ap, 40, 1, 2, 1, &l);
    CK(l.ht && !l.vht && l.width == WHT_W40 && l.center == 38 && l.ctrl_pos == 4, "HT 40 con el secundario debajo: primario 1 por encima (%u %u %u)", l.width, l.center, l.ctrl_pos);
    CK(((l.sta_flags >> 26) & 3) == 1 && ((l.sta_flags >> 19) & 7) == 3, "ADD_STA: 40 MHz, A-MPDU del factor HT");
    n = baliza(b, 40, 3, 0, 0, 0, 1, 0, 2); wifi_ht_parse(b, n, &ap); wifi_ht_negotiate(&ap, 40, 1, 2, 1, &l);
    CK(l.width == WHT_W20 && l.prot_flags == 0, "el AP no deja usar 40 MHz: 20 (y la proteccion de 20 MHz no hace falta)");
    n = baliza(b, 40, 3, 1, 0, 0, 1, 0, 2); wifi_ht_parse(b, n, &ap); wifi_ht_negotiate(&ap, 40, 1, 2, 1, &l);
    CK(l.prot_flags == ((1u << 23) | (1u << 24)), "proteccion 20 MHz con 40: HT y FAT");
    n = baliza(b, 6, 1, 1, 0, 0, 1, 0, 3); wifi_ht_parse(b, n, &ap); wifi_ht_negotiate(&ap, 6, 0, 2, 1, &l);
    CK(l.ht && !l.vht && l.width == WHT_W20 && l.ctrl_pos == 0 && l.prot_flags, "2,4 GHz: HT a 20 MHz siempre, con proteccion mixta");
    n = baliza(b, 36, 1, 1, 1, 42, 0, 1, 0); wifi_ht_parse(b, n, &ap);
    CK(wifi_ht_negotiate(&ap, 36, 1, 2, 1, &l) == 0 && !l.ht && l.width == 0 && l.primary == 36, "AP con HT pero sin WMM: 11a/g");
    n = baliza(b, 36, 1, 1, 1, 42, 1, 1, 0); wifi_ht_parse(b, n, &ap);
    CK(wifi_ht_negotiate(&ap, 36, 1, 2, 0, &l) == 0 && !l.ht && !l.wmm, "wifi ht off: 11a/g como siempre");
    CK(l.ac_aifsn[1] == 3 && l.ac_cwmin[3] == 3, "EDCA por defecto aunque no haya HT");
    wifi_ht_parse((const uint8_t *)"\x2D\x30", 2, &ap);
    CK(!ap.ht, "un elemento cortado no se lee");
    { uint8_t z[3] = { 191, 12, 0 }; wifi_ht_parse(z, 3, &ap); CK(!ap.vht, "VHT sin espacio no se lee"); }
}

static void t_ies(void)
{
    uint8_t b[512], o[WIFI_HT_IES_MAX + 8]; struct wifi_ap_ht ap, me; struct wifi_ht_link l;
    uint32_t n = baliza(b, 36, 1, 1, 1, 42, 1, 1, 0); wifi_ht_parse(b, n, &ap); wifi_ht_negotiate(&ap, 36, 1, 2, 1, &l);
    uint32_t k = wifi_ht_assoc_ies(&l, 1, 2, o);
    CK(k == 28 + 14 + 9 && k <= WIFI_HT_IES_MAX, "HT + VHT + WMM: %u bytes", k);
    CK(o[0] == 45 && o[1] == 26 && o[28] == 191 && o[29] == 12 && o[42] == 221 && o[43] == 7, "elementos en orden: HT, VHT, WMM");
    CK((o[2] | o[3] << 8) == 0x016F && o[4] == 0x1B && o[5] == 0xFF && o[6] == 0xFF && o[17] == 1, "HT: LDPC, 20/40, SM sin ahorro, SGI, STBC, MCS 0-15 (%04X)", o[2] | o[3] << 8);
    CK(o[34] == 0xFA && o[35] == 0xFF && o[38] == 0xFA, "VHT: MCS 0-9 en 2 flujos");
    wifi_ht_parse(o, k, &me);
    CK(me.ht && me.vht && me.wmm && me.ht_ss == 2 && me.vht_ss == 2 && !me.wmm_param, "lo que manda SOMA se lee como capacidades de verdad");
    wifi_ht_negotiate(&ap, 36, 1, 1, 1, &l); k = wifi_ht_assoc_ies(&l, 1, 1, o);
    CK(o[6] == 0 && o[34] == 0xFE, "con una antena: un flujo en HT y VHT");
    n = baliza(b, 6, 0, 0, 0, 0, 1, 0, 0); wifi_ht_parse(b, n, &ap); wifi_ht_negotiate(&ap, 6, 0, 2, 1, &l); k = wifi_ht_assoc_ies(&l, 0, 2, o);
    CK(k == 28 + 9 && !((o[2] | o[3] << 8) & 0x0042), "2,4 GHz: sin VHT y sin 40 MHz (%u bytes)", k);
    wifi_ht_negotiate(&ap, 6, 0, 2, 0, &l);
    CK(wifi_ht_assoc_ies(&l, 0, 2, o) == 0, "sin HT no se anade nada");
}

static void t_addba(void)
{
    const uint8_t req[] = { 3, 0, 0x5A, 0x03 | (0 << 2), 0x10, 0x00, 0x00, 0x50, 0x01 };   /* TID 0, inmediato, A-MSDU, 64, SSN 21 */
    uint8_t q[9]; memcpy(q, req, 9); uint16_t pa = (uint16_t)(1u | (1u << 1) | (5u << 2) | (64u << 6)); q[3] = (uint8_t)pa; q[4] = (uint8_t)(pa >> 8);
    struct wifi_addba a;
    CK(wifi_addba_req_parse(q, 9, &a) == 0 && a.token == 0x5A && a.tid == 5 && a.bufsz == 64 && a.policy == 1 && a.amsdu == 1 && a.ssn == 21 && a.timeout == 0, "ADDBA Request leida (tid %u, %u, ssn %u)", a.tid, a.bufsz, a.ssn);
    CK(wifi_addba_req_parse(q, 8, &a) != 0, "corta: no");
    q[1] = 1; CK(wifi_addba_req_parse(q, 9, &a) != 0, "una respuesta no es una peticion"); q[1] = 0;
    uint8_t f[64]; const uint8_t ap[6] = { 1, 2, 3, 4, 5, 6 }, me[6] = { 0xA, 0xB, 0xC, 0xD, 0xE, 0xF };
    wifi_addba_req_parse(q, 9, &a);
    uint32_t n = wifi_addba_resp(f, ap, me, &a, 0, 64);
    CK(n == 33 && f[0] == 0xD0 && !memcmp(f + 4, ap, 6) && !memcmp(f + 10, me, 6) && !memcmp(f + 16, ap, 6), "ADDBA Response: accion de nosotros al AP");
    uint16_t rp = (uint16_t)(f[29] | f[30] << 8);
    CK(f[24] == 3 && f[25] == 1 && f[26] == 0x5A && f[27] == 0 && f[28] == 0 && rp == (uint16_t)((1u << 1) | (5u << 2) | (64u << 6)), "aceptada: tid 5, 64, inmediata, sin A-MSDU dentro (%04X)", rp);
    n = wifi_delba(f, ap, me, 5, 37);
    uint8_t tid; int ini;
    CK(n == 30 && wifi_delba_parse(f + 24, n - 24, &tid, &ini) == 0 && tid == 5 && ini == 0 && f[28] == 37, "DELBA de ida y vuelta");
    uint8_t d[6] = { 3, 2, 0x00, (uint8_t)((3u << 4) | 0x08), 39, 0 };
    CK(wifi_delba_parse(d, 6, &tid, &ini) == 0 && tid == 3 && ini == 1, "DELBA del AP (iniciador, tid 3)");
}

/* ---- reordenacion ---- */
static uint16_t outs[20000]; static int nout; static int bad_payload;
static void out(const uint8_t *f, uint32_t n, uint32_t stat)
{
    uint16_t sn = (uint16_t)(f[0] | f[1] << 8);
    if (n != 100u + sn % 50u || stat != (uint32_t)sn * 3u || f[n - 1] != (uint8_t)sn) bad_payload++;
    if (nout < 20000) outs[nout++] = sn;
}
static void mk(uint8_t *f, uint16_t sn, uint32_t *n) { *n = 100u + sn % 50u; memset(f, 0, *n); f[0] = (uint8_t)sn; f[1] = (uint8_t)(sn >> 8); f[*n - 1] = (uint8_t)sn; }
static void rob_send(struct wifi_rob *r, uint16_t sn, uint64_t t) { uint8_t f[200]; uint32_t n; mk(f, sn, &n); wifi_rob_rx(r, sn, f, n, (uint32_t)sn * 3u, t, out); }
static int en_orden(int desde)
{
    for (int i = desde + 1; i < nout; i++) if (((outs[i] - outs[i - 1]) & 0xFFFu) == 0 || ((outs[i] - outs[i - 1]) & 0xFFFu) >= 2048) return 0;
    return 1;
}
static void t_rob(void)
{
    static uint8_t mem[WIFI_ROB_MAX * WIFI_ROB_SLOT];
    struct wifi_rob r; memset(&r, 0, sizeof r);
    /* lo basico */
    wifi_rob_start(&r, mem, 100, 64);
    nout = 0; rob_send(&r, 100, 0); rob_send(&r, 101, 0);
    CK(nout == 2 && r.stored == 0, "en orden: salen al momento");
    rob_send(&r, 103, 0); rob_send(&r, 104, 0);
    CK(nout == 2 && r.stored == 2, "con un hueco se guardan");
    rob_send(&r, 104, 0); CK(r.dup == 1, "repetida guardada: fuera");
    rob_send(&r, 102, 0);
    CK(nout == 5 && outs[2] == 102 && outs[3] == 103 && outs[4] == 104 && r.stored == 0, "llega la que faltaba: salen las tres en orden");
    rob_send(&r, 50, 0); CK(nout == 5 && r.old == 1, "una vieja: fuera");
    rob_send(&r, 107, 10); rob_send(&r, 108, 20);
    wifi_rob_tick(&r, 100, out); CK(nout == 5, "a los 90 ms aun se espera");
    wifi_rob_tick(&r, 111, out); CK(nout == 7 && outs[5] == 107 && outs[6] == 108 && r.head == 109 && r.timeouts == 1, "a los 100 ms se dan por perdidas la 105 y la 106");
    rob_send(&r, 106, 120); CK(nout == 7, "la 106 llega tarde: fuera");
    rob_send(&r, 300, 130);
    CK(r.head == 300 - 64 + 1 && r.stored == 1 && nout == 7, "una muy adelantada mueve la ventana hasta ella y espera a las de delante (head %u)", r.head);
    wifi_rob_tick(&r, 231, out);
    CK(outs[nout - 1] == 300 && r.stored == 0 && r.head == 301, "y sale cuando se agota la espera");
    rob_send(&r, 302, 140); rob_send(&r, 303, 140);
    wifi_rob_bar(&r, 302, out);
    CK(outs[nout - 1] == 303 && r.head == 304, "Block Ack Request: la ventana salta a la 302 y salen la 302 y la 303");
    rob_send(&r, 306, 150); rob_send(&r, 307, 150);
    { int a = nout; wifi_rob_stop(&r, out); CK(nout == a + 2 && !r.on, "al cerrar la sesion sale lo guardado"); }
    rob_send(&r, 5, 160); CK(outs[nout - 1] == 5, "sin sesion pasa todo tal cual");

    /* A-MPDU de verdad: rafagas de 32, desordenadas, con perdidas que se reenvian en la rafaga siguiente, otras que no vuelven
     * nunca (salen por tiempo), repetidas, y el numero de secuencia dando la vuelta (4096) */
    wifi_rob_start(&r, mem, 4000, 64); nout = 0; bad_payload = 0;
    uint16_t next = 4000; uint64_t t = 1000; int perdidas = 0, enviadas = 0;
    static uint16_t pend[4096]; int npend = 0;
    for (int burst = 0; burst < 300; burst++) {
        uint16_t b[64]; int nb = 0;
        for (int i = 0; i < npend && nb < 64; i++) b[nb++] = pend[i];
        npend = 0;
        uint32_t lejos = 0;                                              /* el AP no pasa de 64 desde la mas antigua sin confirmar */
        for (int i = 0; i < nb; i++) { uint32_t d = (uint32_t)((next - b[i]) & 0xFFF); if (d > lejos) lejos = d; }
        while (nb < 32 && lejos < 63) { b[nb++] = next; next = (uint16_t)((next + 1) & 0xFFF); enviadas++; lejos++; }
        for (int i = nb - 1; i > 0; i--) { int j = (int)(rnd() % (uint32_t)(i + 1)); uint16_t x = b[i]; b[i] = b[j]; b[j] = x; }
        for (int i = 0; i < nb; i++) {
            uint32_t x = rnd() % 1000u;
            if (x < 30) { pend[npend++] = b[i]; continue; }              /* se pierde: se reenvia en la siguiente */
            if (x < 34) { perdidas++; continue; }                        /* se pierde del todo */
            rob_send(&r, b[i], t);
            if (x > 990) rob_send(&r, b[i], t);                          /* repetida */
        }
        t += 2; wifi_rob_tick(&r, t, out);
    }
    for (int i = 0; i < npend; i++) rob_send(&r, pend[i], t);
    t += 200; wifi_rob_tick(&r, t, out);
    CK(en_orden(0), "las %d tramas salen en orden estricto, sin repetidas", nout);
    CK(!bad_payload, "cada trama sale con sus bytes y su estado (%d mal)", bad_payload);
    CK(nout == enviadas - perdidas, "salen todas menos las perdidas del todo (%d de %d, %d perdidas)", nout, enviadas, perdidas);
    CK(r.stored == 0 && r.timeouts > 0, "no queda nada guardado (%u por tiempo)", r.timeouts);
    printf("  reordenacion: %d tramas, %u viejas, %u repetidas, %u esperas agotadas\n", nout, r.old, r.dup, r.timeouts);
    { uint8_t big[5000]; memset(big, 0, sizeof big); uint32_t b0 = r.big; uint16_t s = (uint16_t)((r.head + 2) & 0xFFF);
      wifi_rob_rx(&r, s, big, sizeof big, 0, t, out); CK(r.big == b0 + 1, "una trama mayor que el hueco no se guarda"); }
    wifi_rob_start(&r, mem, 10, 0); CK(r.size == 64, "ventana 0 = 64");
    wifi_rob_start(&r, mem, 10, 16); rob_send(&r, 40, t); CK(r.head == 40 - 16 + 1 || r.head == 41, "ventana de 16: se respeta (head %u)", r.head);
    wifi_rob_start(&r, 0, 10, 16); CK(!r.on, "sin memoria no hay sesion");
}

/* ---- A-MSDU ---- */
static int nsub; static uint8_t subda[8][6]; static uint32_t sublen[8]; static uint8_t sub0[8];
static void msdu(void *ctx, const uint8_t *da, const uint8_t *sa, const uint8_t *llc, uint32_t n)
{
    (void)ctx; (void)sa;
    if (nsub < 8) { memcpy(subda[nsub], da, 6); sublen[nsub] = n; sub0[nsub] = n ? llc[n - 1] : 0; }
    nsub++;
}
static uint32_t sub(uint8_t *b, uint32_t at, uint8_t id, uint32_t len, int last)
{
    memset(b + at, id, 6); memset(b + at + 6, 0xEE, 6); b[at + 12] = (uint8_t)(len >> 8); b[at + 13] = (uint8_t)len;
    for (uint32_t i = 0; i < len; i++) b[at + 14 + i] = (uint8_t)(id + i);
    at += 14 + len;
    if (!last) while (at & 3) b[at++] = 0;
    return at;
}
static void t_amsdu(void)
{
    uint8_t b[4096]; uint32_t n = 0;
    n = sub(b, n, 1, 61, 0); n = sub(b, n, 2, 1500, 0); n = sub(b, n, 3, 7, 1);
    nsub = 0;
    CK(wifi_amsdu_split(b, n, msdu, 0) == 3 && nsub == 3, "tres tramas (%d)", nsub);
    CK(subda[0][0] == 1 && subda[1][0] == 2 && subda[2][0] == 3 && sublen[0] == 61 && sublen[1] == 1500 && sublen[2] == 7, "con su direccion y su largo");
    CK(sub0[0] == (uint8_t)(1 + 60) && sub0[1] == (uint8_t)(2 + 1499) && sub0[2] == (uint8_t)(3 + 6), "y sus bytes (el relleno a 4 se salta)");
    nsub = 0; CK(wifi_amsdu_split(b, n - 1, msdu, 0) == -1 && nsub == 0, "la ultima cortada: se tira entero, sin entregar ninguna");
    b[12] = 0x40; nsub = 0; CK(wifi_amsdu_split(b, n, msdu, 0) == -1 && nsub == 0, "un largo que se sale: se tira"); b[12] = 0;
    uint8_t c[64]; const uint8_t snap[6] = { 0xAA, 0xAA, 0x03, 0, 0, 0 }; memcpy(c, snap, 6); memset(c + 6, 0, 6); c[12] = 0; c[13] = 20; memset(c + 14, 0, 20);
    nsub = 0; CK(wifi_amsdu_split(c, 34, msdu, 0) == -1 && nsub == 0, "la primera con DA = AA:AA:03:00:00:00 (A-MSDU inyectado): se tira");
    CK(wifi_amsdu_split(b, 0, msdu, 0) == -1 && wifi_amsdu_split(b, 13, msdu, 0) == -1, "vacio o menos de una cabecera: no");
    for (int it = 0; it < 20000; it++) {                                 /* basura: nunca se sale */
        uint32_t m = rnd() % 300u; for (uint32_t i = 0; i < m; i++) b[i] = (uint8_t)rnd();
        if (rnd() & 1) { b[12] = 0; b[13] = (uint8_t)(rnd() % 40u); }
        nsub = 0; wifi_amsdu_split(b, m, msdu, 0);
    }
}

static void t_tasas(void)
{
    char s[40];
    CK(wifi_rate_kbps(13) == 6000 && wifi_rate_kbps(3) == 54000 && wifi_rate_kbps(110 | WIFI_RATE_CCK) == 11000, "11a/g y 11b");
    CK(wifi_rate_kbps(7 | WIFI_RATE_HT) == 65000 && wifi_rate_kbps(15 | WIFI_RATE_HT | (1u << 11) | WIFI_RATE_SGI) == 300000, "HT: MCS 7 = 65, MCS 15 40 MHz SGI = 300");
    CK(wifi_rate_kbps(9 | (1u << 4) | WIFI_RATE_VHT | (2u << 11) | WIFI_RATE_SGI) == 866660, "VHT: MCS 9 x2 80 MHz SGI = 866,7 (%u)", wifi_rate_kbps(9 | (1u << 4) | WIFI_RATE_VHT | (2u << 11) | WIFI_RATE_SGI));
    CK(wifi_rate_kbps(12 | WIFI_RATE_VHT) == 0 && wifi_rate_kbps(40 | WIFI_RATE_HT) == 0 && wifi_rate_kbps(99) == 0, "lo que no existe: 0");
    wifi_rate_name(9 | (1u << 4) | WIFI_RATE_VHT | (2u << 11), s, sizeof s); CK(!strcmp(s, "VHT MCS 9 x2 80 MHz"), "nombre: %s", s);
    wifi_rate_name(15 | WIFI_RATE_HT | (1u << 11) | WIFI_RATE_SGI, s, sizeof s); CK(!strcmp(s, "HT MCS 7 x2 40 MHz SGI"), "nombre: %s", s);
    wifi_rate_name(3, s, sizeof s); CK(!strcmp(s, "OFDM"), "nombre: %s", s);
    wifi_rate_name(9 | (1u << 4) | WIFI_RATE_VHT | (2u << 11), s, 8); CK(strlen(s) == 7, "nombre recortado al sitio");
    CK(wifi_ht_tx_rate(7) == (7u | WIFI_RATE_HT | WIFI_RATE_ANT_A) && wifi_rate_kbps(wifi_ht_tx_rate(4)) == 39000, "envio HT: MCS en la antena A");
}

int main(void)
{
    t_negocia(); t_ies(); t_addba(); t_rob(); t_amsdu(); t_tasas();
    printf("%s: %d comprobaciones, %d fallos\n", fails ? "FALLO" : "OK", checks, fails);
    return fails != 0;
}
