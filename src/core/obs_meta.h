#ifndef SOMA_OBS_META_H
#define SOMA_OBS_META_H
/* SOMA_1068_OBS_METADATOS: lo que un emisor dice de si mismo en abierto, ademas de su nombre. Solo se lee lo que cualquiera que este cerca
 * recibe sin pedirlo: la baliza de un router y el anuncio de un Bluetooth. Nada de esto pregunta ni se conecta.
 *
 *   Wi-Fi: cuantos clientes tiene y lo ocupado que ve su canal (BSS Load), que generacion de Wi-Fi es, con que anchura y cuantos
 *   flujos, el pais que declara, su modelo y fabricante si los anuncia (WPS y elementos de fabricante), y su reloj: cuanto lleva
 *   encendido, si se ha reiniciado y como de deprisa corre (cada reloj corre a su ritmo: sirve de huella).
 *   Bluetooth: que servicios anuncia (dicen que es: pulsometro, teclado, termometro), si es solo LE, los sensores que publican su
 *   medida en abierto (BTHome, Ruuvi, Eddystone), el modelo que anuncian unos auriculares al emparejar (Fast Pair), que clase de
 *   aparato es segun su fabricante, y la identidad de una baliza (iBeacon, Eddystone).
 *
 * Lo que NO se lee, aunque llegue: el estado de uso que emiten los moviles (bloqueado, en uso, conduciendo), que es vigilar a
 * personas, y el identificador permanente de WPS, que rompe el anonimato de las direcciones aleatorias.
 *
 * Logica pura, solo enteros y todo "static inline": lo incluyen el controlador Wi-Fi, el proceso del Bluetooth y las pruebas del
 * anfitrion (tests/test_obs_meta.c). Ninguna funcion lee fuera de [d, d+n). */
#include <stdint.h>

#define OBS_META_TXT 24

/* ------------------------------------------------------------------ Wi-Fi */
struct obs_wmeta {
    uint16_t clientes;                         /* estaciones conectadas (0xFFFF = no lo dice) */
    uint8_t  hay_carga, ocup;                  /* ocup: 0..255 = fraccion del tiempo que ve el canal ocupado */
    uint8_t  gen, flujos;                      /* 4, 5, 6 o 7 (0 = anterior a Wi-Fi 4); flujos espaciales (0 = no se sabe) */
    uint16_t ancho;                            /* MHz: 20, 40, 80, 160 */
    uint16_t intervalo;                        /* entre balizas, en unidades de 1,024 ms */
    char     pais[3];                          /* "ES" ("" = no lo dice) */
    uint8_t  hay_chip, chip[3];                /* fabricante del circuito de radio (su OUI) */
    uint64_t tsf;                              /* microsegundos del reloj del router al emitir la baliza */
    uint32_t gp2;                              /* microsegundos del reloj de nuestra tarjeta al recibirla */
    char     fab[OBS_META_TXT], modelo[OBS_META_TXT], aparato[OBS_META_TXT];
};

static inline void obs_meta_txt(char *o, uint32_t cap, const uint8_t *s, uint32_t n)   /* solo ASCII imprimible, sin espacios a los lados */
{
    uint32_t k = 0;
    while (n && (*s == ' ' || *s == 0)) { s++; n--; }
    for (uint32_t i = 0; i < n && k + 1 < cap && s[i]; i++) o[k++] = s[i] >= 0x20 && s[i] < 0x7F ? (char)s[i] : '?';
    while (k && o[k - 1] == ' ') k--;
    if (cap) o[k] = 0;
}
static inline const char *obs_chip_nombre(const uint8_t o[3])
{
    static const struct { uint8_t o[3]; const char *n; } T[] = {
        { { 0x00, 0x10, 0x18 }, "Broadcom" }, { { 0x00, 0x90, 0x4C }, "Broadcom" }, { { 0x00, 0x03, 0x7F }, "Qualcomm Atheros" }, { { 0x00, 0x13, 0x74 }, "Qualcomm Atheros" },
        { { 0x8C, 0xFD, 0xF0 }, "Qualcomm" }, { { 0x00, 0x0C, 0x43 }, "MediaTek (Ralink)" }, { { 0x00, 0x0C, 0xE7 }, "MediaTek" }, { { 0x00, 0xE0, 0x4C }, "Realtek" },
        { { 0x00, 0x17, 0xF2 }, "Apple" }, { { 0x00, 0x0B, 0x86 }, "Aruba" }, { { 0x00, 0x40, 0x96 }, "Cisco" }, { { 0x00, 0x0C, 0x42 }, "MikroTik" }, { { 0x00, 0x15, 0x6D }, "Ubiquiti" },
        { { 0x00, 0x26, 0x86 }, "Quantenna" }, { { 0x00, 0x50, 0x43 }, "Marvell" }, { { 0x00, 0xE0, 0xFC }, "Huawei" }, { { 0x00, 0x1A, 0x11 }, "Google" },
    };
    for (uint32_t k = 0; k < sizeof T / sizeof T[0]; k++) if (T[k].o[0] == o[0] && T[k].o[1] == o[1] && T[k].o[2] == o[2]) return T[k].n;
    return "";
}
/* los elementos de una baliza (lo que va tras los 12 bytes fijos). tsf e intervalo los pone quien llama */
static inline void obs_wmeta_lee(const uint8_t *d, uint32_t n, struct obs_wmeta *m)
{
    for (uint32_t k = 0; k < sizeof *m; k++) ((uint8_t *)m)[k] = 0;
    m->clientes = 0xFFFF; m->ancho = 20;
    int ht = 0, vht = 0, cisco_cli = -1;
    for (uint32_t i = 0; i + 2 <= n && i + 2 + d[i + 1] <= n; i += 2u + d[i + 1]) {
        uint8_t id = d[i], l = d[i + 1]; const uint8_t *v = d + i + 2;
        if (id == 11 && l >= 5) { m->clientes = (uint16_t)(v[0] | v[1] << 8); m->ocup = v[2]; m->hay_carga = 1; }      /* BSS Load */
        else if (id == 7 && l >= 3 && v[0] >= 'A' && v[0] <= 'Z' && v[1] >= 'A' && v[1] <= 'Z') { m->pais[0] = (char)v[0]; m->pais[1] = (char)v[1]; }
        else if (id == 45 && l >= 26) {                                  /* HT Capabilities: los cuatro primeros bytes de MCS = un flujo cada uno */
            ht = 1; uint8_t s = 0; for (int k = 0; k < 4; k++) if (v[3 + k]) s++;
            if (!vht && s) m->flujos = s;
        }
        else if (id == 61 && l >= 2) { if ((v[1] & 3) && m->ancho < 40) m->ancho = 40; }                                /* HT Operation: hay canal secundario */
        else if (id == 191 && l >= 12) {                                 /* VHT Capabilities: mapa de MCS de recepcion, 2 bits por flujo (3 = no) */
            vht = 1; uint16_t q = (uint16_t)(v[4] | v[5] << 8); uint8_t s = 0; for (int k = 0; k < 8; k++) if (((q >> (2 * k)) & 3) != 3) s++;
            if (s) m->flujos = s;
        }
        else if (id == 192 && l >= 3) {                                  /* VHT Operation */
            if (v[0] == 1) { int dif = (int)v[2] - (int)v[1]; if (dif < 0) dif = -dif; m->ancho = v[2] && dif == 8 ? 160 : 80; }
            else if (v[0] == 2 || v[0] == 3) m->ancho = 160;
        }
        else if (id == 255 && l >= 1) { if (v[0] == 35 && m->gen < 6) m->gen = 6; else if (v[0] == 108) m->gen = 7; }    /* HE y EHT Capabilities */
        else if (id == 133 && l >= 27) { if (!m->aparato[0]) obs_meta_txt(m->aparato, sizeof m->aparato, v + 10, 16); cisco_cli = v[26]; }   /* Cisco: nombre del punto de acceso y clientes */
        else if (id == 221 && l >= 4) {
            if (v[0] == 0x00 && v[1] == 0x50 && v[2] == 0xF2) {
                if (v[3] != 4) continue;                                 /* WPS: atributos [tipo 2][longitud 2] con el byte alto primero */
                for (uint32_t k = 4; k + 4 <= l; ) {
                    uint32_t t = (uint32_t)v[k] << 8 | v[k + 1], q = (uint32_t)v[k + 2] << 8 | v[k + 3]; k += 4; if (k + q > l) break;
                    if (t == 0x1021) obs_meta_txt(m->fab, sizeof m->fab, v + k, q);
                    else if (t == 0x1023) obs_meta_txt(m->modelo, sizeof m->modelo, v + k, q);
                    else if (t == 0x1011) obs_meta_txt(m->aparato, sizeof m->aparato, v + k, q);
                    k += q;                                              /* el identificador permanente (0x1047) se salta a proposito */
                }
            } else if (!(v[0] == 0x50 && v[1] == 0x6F && v[2] == 0x9A) && !(v[0] == 0x00 && v[1] == 0x0F && v[2] == 0xAC)) {
                if (!m->hay_chip) { m->hay_chip = 1; m->chip[0] = v[0]; m->chip[1] = v[1]; m->chip[2] = v[2]; }
                if (v[0] == 0x00 && v[1] == 0x0B && v[2] == 0x86 && l >= 7 && v[3] == 1 && v[4] == 3) obs_meta_txt(m->aparato, sizeof m->aparato, v + 6, l - 6u);   /* Aruba: nombre del punto de acceso */
            }
        }
    }
    if (m->gen < 6) m->gen = vht ? 5 : ht ? 4 : 0;
    if (!m->hay_carga && cisco_cli >= 0) m->clientes = (uint16_t)cisco_cli;
    if (m->fab[0] == '?' || m->modelo[0] == '?') { m->fab[0] = 0; m->modelo[0] = 0; }
}

/* el reloj de un router, seguido baliza a baliza */
struct obs_wreloj {
    uint64_t tsf0, tsf_ult, loc, t_ult, salto_t;      /* loc: microsegundos nuestros desde la primera baliza de esta serie */
    uint32_t gp_ult, n;
    int32_t  deriva_dppm;                             /* decimas de parte por millon respecto a nuestro reloj */
    uint16_t reinicios; uint8_t hay, deriva_ok, doble, saltos;
};
/* una baliza mas. Devuelve 1 si el router se acaba de reiniciar (su reloj volvio a empezar) */
static inline int obs_wreloj_mide(struct obs_wreloj *r, uint64_t tsf, uint32_t gp2, uint64_t t_ms)
{
    int reinicio = 0, nueva = !r->hay;
    if (r->hay) {
        uint64_t dms = t_ms - r->t_ult; uint32_t dgp = gp2 - r->gp_ult;
        int64_t dif = (int64_t)(dgp / 1000u) - (int64_t)dms; if (dif < 0) dif = -dif;
        if (t_ms < r->t_ult || dms > 600000u || dif > 2000) nueva = 1;       /* mucho callado, o nuestra tarjeta se reinicio: nuestra cuenta ya no vale */
        else {
            r->loc += dgp;
            int64_t dt = (int64_t)(tsf - r->tsf_ult) - (int64_t)dgp;
            if (dt < -1000000 || dt > 1000000) nueva = 1;
        }
        if (tsf + 1000000u < r->tsf_ult) {                                   /* su reloj fue hacia atras */
            if (tsf < (dms + 120000u) * 1000u) { reinicio = 1; if (r->reinicios < 0xFFFF) r->reinicios++; }
            else {                                                           /* no es un arranque: dos relojes distintos con la misma direccion */
                if (t_ms - r->salto_t > 60000u) r->saltos = 0;
                r->salto_t = t_ms; if (r->saltos < 255) r->saltos++;
                if (r->saltos >= 3) r->doble = 1;
            }
        }
    }
    if (nueva) { r->tsf0 = tsf; r->loc = 0; r->hay = 1; r->n = 0; if (reinicio) r->deriva_ok = 0; }
    r->tsf_ult = tsf; r->gp_ult = gp2; r->t_ult = t_ms; r->n++;
    if (r->loc >= 30000000u && r->n >= 8) {
        int64_t d = ((int64_t)(tsf - r->tsf0) - (int64_t)r->loc) * 10000000 / (int64_t)r->loc;
        if (d > -5000 && d < 5000) { r->deriva_dppm = (int32_t)d; r->deriva_ok = 1; }
    }
    return reinicio;
}

/* ------------------------------------------------------------------ Bluetooth */
enum { OBS_S_TEMP = 1, OBS_S_HUM = 2, OBS_S_PRES = 4, OBS_S_BAT = 8, OBS_S_MV = 16, OBS_S_LUZ = 32, OBS_S_PUERTA = 64, OBS_S_MOV = 128 };
enum { OBS_SF_NADA = 0, OBS_SF_BTHOME, OBS_SF_RUUVI, OBS_SF_EDDYSTONE, OBS_SF_BATERIA };
enum { OBS_K_NADA = 0, OBS_K_CASCOS, OBS_K_TV, OBS_K_RELOJ, OBS_K_APPLE, OBS_K_PC, OBS_K_MOVIL, OBS_K_CONSOLA, OBS_K_CASA, OBS_K_LOCALIZADOR, OBS_K_N };
enum { OBS_B_NADA = 0, OBS_B_IBEACON, OBS_B_URL, OBS_B_UID };
#define OBS_META_SERV 4
#define OBS_META_URL  26
struct obs_bmeta {
    uint8_t  banderas;                         /* las del anuncio (0xFF = no las dice): bit 0 y 1, se deja descubrir; bit 2, solo LE */
    uint8_t  cat;                              /* OBS_K_*: que clase de aparato es, por lo que emite su fabricante */
    uint8_t  s_hay, s_de;                      /* OBS_S_* que trae; OBS_SF_* de donde salen */
    int16_t  temp_c;                           /* centesimas de grado */
    uint16_t hum_c;                            /* centesimas de % */
    uint16_t pres_dpa;                         /* decenas de pascal (10132 = 1013,2 hPa) */
    uint16_t mv;                               /* milivoltios de su pila */
    uint16_t luz;                              /* lux (tope 65535) */
    uint8_t  bat;                              /* % */
    uint8_t  estados;                          /* OBS_S_PUERTA: abierta; OBS_S_MOV: hay movimiento */
    uint8_t  n_serv; uint16_t serv[OBS_META_SERV];   /* servicios de 16 bits que anuncia */
    uint32_t fastpair;                         /* modelo de 24 bits que anuncia al emparejar (0 = no) */
    uint16_t ritmo_ms;                         /* cada cuanto se anuncia (0 = aun no se sabe) */
    uint8_t  baliza;                           /* OBS_B_* */
    uint8_t  ib_uuid[16]; uint16_t ib_mayor, ib_menor;
    char     url[OBS_META_URL];
};
static inline void obs_bmeta_inicia(struct obs_bmeta *m) { for (uint32_t k = 0; k < sizeof *m; k++) ((uint8_t *)m)[k] = 0; m->banderas = 0xFF; }
static inline void obs_bmeta_serv(struct obs_bmeta *m, uint16_t u)
{
    for (uint32_t k = 0; k < m->n_serv; k++) if (m->serv[k] == u) return;
    if (m->n_serv < OBS_META_SERV) m->serv[m->n_serv++] = u;
}
/* BTHome v2 sin cifrar: [info][objeto][valor]... Longitud del valor de cada objeto (0 = no se conoce: se deja de leer) */
static inline uint32_t obs_bthome_lon(uint8_t id)
{
    static const uint8_t L[0x5E] = {
        1, 1, 2, 2, 3, 3, 2, 2, 2, 1, 3, 3, 2, 2, 2, 1,   1, 1, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 2, 2, 4, 2,
        2, 2, 3, 2, 2, 2, 1, 2, 2, 2, 2, 3, 4, 4, 4, 4,   4, 2, 2, 0, 0, 4, 2, 1, 1, 1, 2, 4, 4, 2 };
    return id < sizeof L ? L[id] : id == 0xF0 ? 2 : id == 0xF1 ? 4 : id == 0xF2 ? 3 : 0;
}
static inline void obs_bthome_lee(const uint8_t *v, uint32_t n, struct obs_bmeta *m)
{
    if (n < 1 || (v[0] & 1) || (v[0] >> 5) != 2) return;                 /* cifrado, o no es la version 2: no se toca */
    for (uint32_t i = 1; i < n; ) {
        uint8_t id = v[i]; uint32_t l = obs_bthome_lon(id); if (!l || i + 1 + l > n) break;
        const uint8_t *q = v + i + 1; uint32_t u = q[0]; if (l >= 2) u |= (uint32_t)q[1] << 8; if (l >= 3) u |= (uint32_t)q[2] << 16;
        if (id == 0x01 && u <= 100) { m->bat = (uint8_t)u; m->s_hay |= OBS_S_BAT; }
        else if (id == 0x02) { m->temp_c = (int16_t)u; m->s_hay |= OBS_S_TEMP; }
        else if (id == 0x45) { int32_t t = (int16_t)u * 10; if (t > -30000 && t < 30000) { m->temp_c = (int16_t)t; m->s_hay |= OBS_S_TEMP; } }
        else if (id == 0x57) { m->temp_c = (int16_t)((int8_t)u * 100); m->s_hay |= OBS_S_TEMP; }
        else if (id == 0x03 && u <= 10000) { m->hum_c = (uint16_t)u; m->s_hay |= OBS_S_HUM; }
        else if (id == 0x2E && u <= 100) { m->hum_c = (uint16_t)(u * 100); m->s_hay |= OBS_S_HUM; }
        else if (id == 0x04 && u <= 655350u) { m->pres_dpa = (uint16_t)(u / 10); m->s_hay |= OBS_S_PRES; }   /* centesimas de hPa = pascales */
        else if (id == 0x05) { u /= 100; m->luz = (uint16_t)(u > 65535 ? 65535 : u); m->s_hay |= OBS_S_LUZ; }
        else if (id == 0x0C) { m->mv = (uint16_t)u; m->s_hay |= OBS_S_MV; }
        else if (id == 0x4A && u <= 655) { m->mv = (uint16_t)(u * 100); m->s_hay |= OBS_S_MV; }
        else if (id == 0x11 || id == 0x1A || id == 0x1B || id == 0x2D) { m->s_hay |= OBS_S_PUERTA; if (u) m->estados |= OBS_S_PUERTA; else m->estados &= (uint8_t)~OBS_S_PUERTA; }
        else if (id == 0x21 || id == 0x22 || id == 0x23 || id == 0x25) { m->s_hay |= OBS_S_MOV; if (u) m->estados |= OBS_S_MOV; else m->estados &= (uint8_t)~OBS_S_MOV; }
        i += 1 + l;
    }
    if (m->s_hay) m->s_de = OBS_SF_BTHOME;
}
/* Ruuvi: formatos 5 y 3, tras el numero de empresa */
static inline void obs_ruuvi_lee(const uint8_t *v, uint32_t n, struct obs_bmeta *m)
{
    if (n >= 18 && v[0] == 5) {
        int16_t t = (int16_t)(v[1] << 8 | v[2]); uint16_t h = (uint16_t)(v[3] << 8 | v[4]), p = (uint16_t)(v[5] << 8 | v[6]), e = (uint16_t)(v[13] << 8 | v[14]);
        if ((uint16_t)t != 0x8000) { m->temp_c = (int16_t)(t / 2); m->s_hay |= OBS_S_TEMP; }                       /* 0,005 grados */
        if (h != 0xFFFF && h <= 40000) { m->hum_c = (uint16_t)(h / 4); m->s_hay |= OBS_S_HUM; }                     /* 0,0025 % */
        if (p != 0xFFFF) { uint32_t pa = 50000u + p; m->pres_dpa = (uint16_t)(pa / 10); m->s_hay |= OBS_S_PRES; }
        if ((e >> 5) != 2047) { m->mv = (uint16_t)(1600 + (e >> 5)); m->s_hay |= OBS_S_MV; }
        m->s_de = OBS_SF_RUUVI;
    } else if (n >= 14 && v[0] == 3) {
        int32_t t = (v[2] & 0x7F) * 100 + (v[3] > 99 ? 99 : v[3]); if (v[2] & 0x80) t = -t;
        m->temp_c = (int16_t)t; m->hum_c = (uint16_t)(v[1] * 50u > 10000u ? 10000u : v[1] * 50u); m->pres_dpa = (uint16_t)((50000u + (uint32_t)(v[4] << 8 | v[5])) / 10);
        m->mv = (uint16_t)(v[12] << 8 | v[13]); m->s_hay |= OBS_S_TEMP | OBS_S_HUM | OBS_S_PRES | OBS_S_MV; m->s_de = OBS_SF_RUUVI;
    }
}
/* Eddystone (datos del servicio 0xFEAA, tras el UUID). *tx0: dBm a 0 m que dice (127 = no) */
static inline void obs_eddystone_lee(const uint8_t *v, uint32_t n, struct obs_bmeta *m, int *tx0)
{
    static const char *const ESQ[4] = { "http://www.", "https://www.", "http://", "https://" };
    static const char *const FIN[14] = { ".com/", ".org/", ".edu/", ".net/", ".info/", ".biz/", ".gov/", ".com", ".org", ".edu", ".net", ".info", ".biz", ".gov" };
    if (n < 1) return;
    if (v[0] == 0x00 && n >= 18) { m->baliza = OBS_B_UID; *tx0 = (int8_t)v[1]; }
    else if (v[0] == 0x10 && n >= 4 && v[2] < 4) {
        uint32_t k = 0; *tx0 = (int8_t)v[1];
        for (const char *s = ESQ[v[2]]; *s && k + 1 < sizeof m->url; s++) m->url[k++] = *s;
        for (uint32_t i = 3; i < n; i++) {
            if (v[i] < 14) { for (const char *s = FIN[v[i]]; *s && k + 1 < sizeof m->url; s++) m->url[k++] = *s; }
            else if (v[i] > 0x20 && v[i] < 0x7F) { if (k + 1 < sizeof m->url) m->url[k++] = (char)v[i]; }
            else break;
        }
        m->url[k] = 0; m->baliza = OBS_B_URL;
    } else if (v[0] == 0x20 && n >= 14 && v[1] == 0) {                   /* telemetria sin cifrar */
        uint16_t mv = (uint16_t)(v[2] << 8 | v[3]); int16_t t = (int16_t)(v[4] << 8 | v[5]);
        if (mv) { m->mv = mv; m->s_hay |= OBS_S_MV; }
        if ((uint16_t)t != 0x8000) { m->temp_c = (int16_t)(t * 100 / 256); m->s_hay |= OBS_S_TEMP; }                /* 8.8 en coma fija */
        if (m->s_hay && !m->s_de) m->s_de = OBS_SF_EDDYSTONE;
    }
}
/* los datos de un anuncio LE ([longitud][tipo][datos]...): se anade a m lo que traiga (un aparato reparte lo suyo en varios anuncios).
 * *tx0: si es una baliza Eddystone, los dBm que dice a 0 m (si no, no se toca) */
static inline void obs_bmeta_lee(const uint8_t *d, uint32_t n, struct obs_bmeta *m, int *tx0)
{
    for (uint32_t i = 0; i < n; ) {
        uint32_t l = d[i]; if (!l || i + 1 + l > n) break;
        uint8_t q = d[i + 1]; const uint8_t *v = d + i + 2; uint32_t vl = l - 1;
        if (q == 0x01 && vl >= 1) m->banderas = v[0];
        else if (q == 0x02 || q == 0x03) { for (uint32_t k = 0; k + 2 <= vl; k += 2) obs_bmeta_serv(m, (uint16_t)(v[k] | v[k + 1] << 8)); }
        else if (q == 0x16 && vl >= 2) {
            uint16_t u = (uint16_t)(v[0] | v[1] << 8); obs_bmeta_serv(m, u);
            if (u == 0xFCD2) obs_bthome_lee(v + 2, vl - 2, m);
            else if (u == 0xFEAA) obs_eddystone_lee(v + 2, vl - 2, m, tx0);
            else if (u == 0xFE2C && vl == 5) m->fastpair = (uint32_t)v[2] << 16 | (uint32_t)v[3] << 8 | v[4];       /* justo 3 bytes: el modelo (si no, son datos de cuenta) */
            else if (u == 0x180F && vl == 3 && v[2] <= 100 && !(m->s_hay & OBS_S_BAT)) { m->bat = v[2]; m->s_hay |= OBS_S_BAT; if (!m->s_de) m->s_de = OBS_SF_BATERIA; }
        }
        else if (q == 0xFF && vl >= 2) {
            uint16_t f = (uint16_t)(v[0] | v[1] << 8);
            if (f == 0x0499) obs_ruuvi_lee(v + 2, vl - 2, m);
            else if (f == 0x004C) {                                      /* Apple: mensajes [tipo][longitud][datos]. Solo se mira de que tipo son, no lo que llevan */
                for (uint32_t k = 2; k + 2 <= vl; ) {
                    uint8_t t = v[k], tl = v[k + 1]; if (k + 2 + tl > vl) break;
                    if (t == 0x02 && tl == 0x15) { m->baliza = OBS_B_IBEACON; for (int j = 0; j < 16; j++) m->ib_uuid[j] = v[k + 2 + j]; m->ib_mayor = (uint16_t)(v[k + 18] << 8 | v[k + 19]); m->ib_menor = (uint16_t)(v[k + 20] << 8 | v[k + 21]); }
                    else if (t == 0x12) m->cat = OBS_K_LOCALIZADOR;
                    else if (t == 0x07) m->cat = OBS_K_CASCOS;
                    else if (t == 0x09 && !m->cat) m->cat = OBS_K_TV;
                    else if (t == 0x0B && !m->cat) m->cat = OBS_K_RELOJ;
                    else if (t == 0x06 && !m->cat) m->cat = OBS_K_CASA;
                    else if ((t == 0x10 || t == 0x0C || t == 0x0F || t == 0x05) && !m->cat) m->cat = OBS_K_APPLE;   /* del 0x10 (estado de uso) no se lee nada mas */
                    k += 2u + tl;
                }
            }
            else if (f == 0x0006 && vl >= 4 && v[2] == 0x01) {           /* Microsoft: que clase de equipo es */
                uint8_t t = v[3] & 0x3F;
                m->cat = t == 1 ? OBS_K_CONSOLA : t == 9 || t == 12 || t == 14 || t == 15 ? OBS_K_PC : t == 6 || t == 7 || t == 8 || t == 11 || t == 16 ? OBS_K_MOVIL : m->cat;
            }
        }
        i += 1 + l;
    }
}
static inline const char *obs_cat_nombre(int k)
{
    static const char *const N[OBS_K_N] = { "", "Auriculares", "Televisi\303\263n o altavoz", "Reloj", "iPhone, iPad o Mac", "Ordenador", "M\303\263vil o tableta", "Consola", "Dom\303\263tica", "Localizador de objetos" };
    return k > 0 && k < OBS_K_N ? N[k] : "";
}
/* lo que quiere decir un servicio anunciado ("" = no se conoce) */
static inline const char *obs_serv_nombre(uint16_t u)
{
    switch (u) {
    case 0x1812: return "Teclado, rat\303\263n o mando"; case 0x180D: return "Pulso"; case 0x1816: case 0x1818: return "Ciclismo"; case 0x1814: return "Carrera"; case 0x1826: return "M\303\241quina de gimnasio";
    case 0x1809: return "Term\303\263metro cl\303\255nico"; case 0x1810: return "Tensi\303\263n arterial"; case 0x181D: case 0x181B: return "B\303\241scula"; case 0x1808: case 0x181F: return "Glucosa"; case 0x1822: return "Ox\303\255metro";
    case 0x181A: return "Sensor ambiental"; case 0xFCD2: return "Sensor BTHome"; case 0x180F: return "Bater\303\255a"; case 0x1805: return "Hora"; case 0x1811: case 0x7905: return "Avisos";
    case 0xFE2C: return "Emparejado r\303\241pido"; case 0xFD6F: return "Aviso de contactos"; case 0xFEAA: return "Baliza Eddystone"; case 0xFEED: case 0xFEEC: case 0xFD84: return "Localizador Tile";
    case 0xFD5A: return "Localizador Samsung"; case 0xFE95: return "Xiaomi"; case 0xFEE0: case 0xFEE1: return "Pulsera Mi Band"; case 0xFE07: return "Sonos"; case 0xFE03: return "Amazon";
    case 0xFEBE: return "Bose"; case 0x184E: case 0x184F: case 0x1850: case 0x1853: return "Audio LE"; case 0x1854: return "Aud\303\255fono"; case 0xFE9F: case 0xFEF3: return "Google";
    case 0x1843: case 0x1844: return "Volumen"; case 0xFDF0: return "Google"; case 0xFE78: return "HP"; case 0xFD3D: return "SwitchBot"; default: return "";
    }
}
/* numeros y textos para ensenar lo anterior */
static inline void obs_meta_pon(char *o, uint32_t cap, const char *s) { uint32_t i = 0; while (o[i]) i++; while (s && *s && i + 1 < cap) o[i++] = *s++; if (cap) o[i < cap ? i : cap - 1] = 0; }
static inline void obs_meta_num(char *o, uint32_t cap, int32_t v, int dec)   /* v con dec cifras decimales (coma), sin ceros de sobra a la derecha */
{
    char b[16]; int k = 0; uint32_t u = v < 0 ? (uint32_t)-v : (uint32_t)v, f = 1; for (int i = 0; i < dec; i++) f *= 10;
    uint32_t e = u / f, r = u % f; while (dec > 1 && r % 10 == 0) { r /= 10; dec--; }
    if (dec == 1 && r == 0) dec = 0;
    for (int i = 0; i < dec; i++) { b[k++] = (char)('0' + r % 10); r /= 10; } if (dec) b[k++] = ',';
    do { b[k++] = (char)('0' + e % 10); e /= 10; } while (e && k < 14);
    if (v < 0) b[k++] = '-';
    char t[2] = { 0, 0 }; while (k) { t[0] = b[--k]; obs_meta_pon(o, cap, t); }
}
/* las medidas de un sensor, en una linea: "21,4 \302\260C \302\267 48 % \302\267 1013 hPa \302\267 pila 85 %". Devuelve cuantas puso */
static inline int obs_bmeta_sensores(const struct obs_bmeta *m, char *o, uint32_t cap)
{
    int n = 0; if (cap) o[0] = 0;
    #define OBS_SEP() do { if (n++) obs_meta_pon(o, cap, " \302\267 "); } while (0)
    if (m->s_hay & OBS_S_TEMP) { OBS_SEP(); obs_meta_num(o, cap, (m->temp_c + (m->temp_c < 0 ? -5 : 5)) / 10, 1); obs_meta_pon(o, cap, " \302\260C"); }
    if (m->s_hay & OBS_S_HUM) { OBS_SEP(); obs_meta_num(o, cap, (m->hum_c + 50) / 100, 0); obs_meta_pon(o, cap, " %"); }
    if (m->s_hay & OBS_S_PRES) { OBS_SEP(); obs_meta_num(o, cap, (m->pres_dpa + 5) / 10, 0); obs_meta_pon(o, cap, " hPa"); }
    if (m->s_hay & OBS_S_LUZ) { OBS_SEP(); obs_meta_num(o, cap, m->luz, 0); obs_meta_pon(o, cap, " lux"); }
    if (m->s_hay & OBS_S_PUERTA) { OBS_SEP(); obs_meta_pon(o, cap, m->estados & OBS_S_PUERTA ? "abierto" : "cerrado"); }
    if (m->s_hay & OBS_S_MOV) { OBS_SEP(); obs_meta_pon(o, cap, m->estados & OBS_S_MOV ? "movimiento" : "sin movimiento"); }
    if (m->s_hay & OBS_S_BAT) { OBS_SEP(); obs_meta_pon(o, cap, "pila "); obs_meta_num(o, cap, m->bat, 0); obs_meta_pon(o, cap, " %"); }
    else if (m->s_hay & OBS_S_MV) { OBS_SEP(); obs_meta_pon(o, cap, "pila "); obs_meta_num(o, cap, (m->mv + 50) / 100, 1); obs_meta_pon(o, cap, " V"); }
    #undef OBS_SEP
    return n;
}
static inline const char *obs_sensor_de(int de) { return de == OBS_SF_BTHOME ? "BTHome" : de == OBS_SF_RUUVI ? "Ruuvi" : de == OBS_SF_EDDYSTONE ? "Eddystone" : ""; }
/* los servicios que se conocen, separados por comas ("" si ninguno) */
static inline void obs_bmeta_servicios(const struct obs_bmeta *m, char *o, uint32_t cap)
{
    if (cap) o[0] = 0;
    for (uint32_t k = 0; k < m->n_serv && k < OBS_META_SERV; k++) {
        const char *s = obs_serv_nombre(m->serv[k]); int rep = 0; if (!s[0]) continue;
        for (uint32_t j = 0; j < k; j++) if (obs_serv_nombre(m->serv[j]) == s) rep = 1;
        if (rep) continue;
        if (o[0]) obs_meta_pon(o, cap, ", ");
        obs_meta_pon(o, cap, s);
    }
}
#endif
