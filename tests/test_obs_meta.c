/* SOMA_1068_OBS_METADATOS: lo que un emisor dice de si mismo (src/core/obs_meta.h): balizas Wi-Fi y anuncios Bluetooth hechos a mano,
 * recortados por todas partes y al azar; el reloj de un router (deriva, reinicio y dos emisores con la misma direccion). */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/core/obs_meta.h"

static int fallos, hechas;
#define OK(c, ...) do { hechas++; if (!(c)) { fallos++; printf("FALLA (linea %d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static uint32_t semilla = 4242;
static uint32_t azar(void) { semilla = semilla * 1664525u + 1013904223u; return semilla >> 8; }

static uint32_t pon(uint8_t *b, uint32_t n, uint8_t id, const void *d, uint32_t l) { b[n] = id; b[n + 1] = (uint8_t)l; memcpy(b + n + 2, d, l); return n + 2 + l; }
/* un atributo WPS */
static uint32_t wps(uint8_t *b, uint32_t n, uint16_t t, const char *s) { uint32_t l = (uint32_t)strlen(s); b[n] = (uint8_t)(t >> 8); b[n + 1] = (uint8_t)t; b[n + 2] = 0; b[n + 3] = (uint8_t)l; memcpy(b + n + 4, s, l); return n + 4 + l; }

static void t_wifi(void)
{
    uint8_t b[400] = { 0 }; uint32_t n = 0; struct obs_wmeta m;
    obs_wmeta_lee(b, 0, &m); OK(m.clientes == 0xFFFF && !m.hay_carga && m.gen == 0 && m.ancho == 20 && !m.pais[0] && !m.fab[0], "una baliza sin nada: no se inventa nada");
    n = pon(b, n, 0, "casa", 4);
    { uint8_t v[5] = { 7, 0, 87, 0, 0 }; n = pon(b, n, 11, v, 5); }                                   /* 7 clientes, canal ocupado 87/255 */
    n = pon(b, n, 7, "ES \x01\x0d\x14", 6);
    { uint8_t v[26] = { 0 }; v[3] = 0xFF; v[4] = 0xFF; n = pon(b, n, 45, v, 26); }                  /* HT: dos flujos */
    { uint8_t v[22] = { 6, 0x05 }; n = pon(b, n, 61, v, 22); }                                       /* HT Operation: canal secundario */
    obs_wmeta_lee(b, n, &m);
    OK(m.clientes == 7 && m.hay_carga && m.ocup == 87, "BSS Load: %u clientes, ocupacion %u", m.clientes, m.ocup);
    OK(!strcmp(m.pais, "ES"), "el pais: %s", m.pais);
    OK(m.gen == 4 && m.flujos == 2 && m.ancho == 40, "Wi-Fi 4, 2 flujos, 40 MHz: %u %u %u", m.gen, m.flujos, m.ancho);
    { uint8_t v[12] = { 0 }; v[4] = 0xEA; v[5] = 0xFF; n = pon(b, n, 191, v, 12); }                 /* VHT: tres flujos (11 10 10 10 = 0xEA: el 3 es "no") */
    { uint8_t v[5] = { 1, 42, 0, 0, 0 }; n = pon(b, n, 192, v, 5); }
    obs_wmeta_lee(b, n, &m); OK(m.gen == 5 && m.flujos == 3 && m.ancho == 80, "Wi-Fi 5, 3 flujos, 80 MHz: %u %u %u", m.gen, m.flujos, m.ancho);
    { uint8_t v[5] = { 1, 42, 50, 0, 0 }; uint8_t c[400]; uint32_t k = pon(c, 0, 192, v, 5); obs_wmeta_lee(c, k, &m); OK(m.ancho == 160, "80+80 seguidos son 160 MHz: %u", m.ancho); }
    { uint8_t v[3] = { 35, 0, 0 }; n = pon(b, n, 255, v, 3); }
    obs_wmeta_lee(b, n, &m); OK(m.gen == 6, "con HE es Wi-Fi 6: %u", m.gen);
    { uint8_t v[3] = { 108, 0, 0 }; n = pon(b, n, 255, v, 3); }
    obs_wmeta_lee(b, n, &m); OK(m.gen == 7, "con EHT es Wi-Fi 7: %u", m.gen);
    /* WPS: fabricante, modelo y nombre; el identificador permanente no se guarda en ningun sitio */
    { uint8_t v[200] = { 0x00, 0x50, 0xF2, 0x04 }; uint32_t k = 4; k = wps(v, k, 0x104A, "\x10"); k = wps(v, k, 0x1021, "Fibra Hogar"); k = wps(v, k, 0x1023, "RF-600"); k = wps(v, k, 0x1047, "0123456789abcdef");
      k = wps(v, k, 0x1011, "  Router del sal\303\263n  "); n = pon(b, n, 221, v, k); }
    { uint8_t v[7] = { 0x00, 0x10, 0x18, 2, 0, 0, 0 }; n = pon(b, n, 221, v, 7); }
    obs_wmeta_lee(b, n, &m);
    OK(!strcmp(m.fab, "Fibra Hogar") && !strcmp(m.modelo, "RF-600"), "WPS: %s / %s", m.fab, m.modelo);
    OK(!strcmp(m.aparato, "Router del sal??n"), "el nombre, sin espacios a los lados y solo ASCII: [%s]", m.aparato);
    OK(m.hay_chip && !strcmp(obs_chip_nombre(m.chip), "Broadcom"), "el fabricante de la radio: %s", obs_chip_nombre(m.chip));
    OK(!memmem(&m, sizeof m, "0123456789abcdef", 16), "el identificador permanente de WPS no se lee");
    { uint8_t z[3] = { 1, 2, 3 }; OK(!obs_chip_nombre(z)[0], "una radio desconocida no tiene nombre"); }
    /* un texto mas largo que el sitio */
    { uint8_t c[300], v[100] = { 0x00, 0x50, 0xF2, 0x04 }; uint32_t k = wps(v, 4, 0x1023, "un modelo con un nombre larguisimo que no cabe en el sitio"); k = pon(c, 0, 221, v, k); obs_wmeta_lee(c, k, &m); OK(strlen(m.modelo) == OBS_META_TXT - 1, "el modelo se recorta: %zu", strlen(m.modelo)); }
    /* Cisco: nombre del punto de acceso y clientes */
    { uint8_t c[100], v[30] = { 0 }; memcpy(v + 10, "AP-Planta2", 10); v[26] = 12; uint32_t k = pon(c, 0, 133, v, 30); obs_wmeta_lee(c, k, &m); OK(!strcmp(m.aparato, "AP-Planta2") && m.clientes == 12 && !m.hay_carga, "Cisco: %s, %u", m.aparato, m.clientes); }
    /* recortada por cualquier sitio y al azar: no lee fuera (lo vigila el compilador con ASan) y no se cuelga */
    for (uint32_t k = 0; k <= n; k++) { uint8_t *c = malloc(k ? k : 1); memcpy(c, b, k); obs_wmeta_lee(c, k, &m); free(c); }
    for (int v = 0; v < 20000; v++) { uint32_t k = azar() % 120; uint8_t *c = malloc(k ? k : 1); for (uint32_t i = 0; i < k; i++) c[i] = (uint8_t)azar(); if (v & 1 && k > 8) { c[0] = 221; c[1] = (uint8_t)(k - 2); c[2] = 0; c[3] = 0x50; c[4] = 0xF2; c[5] = 4; }
        obs_wmeta_lee(c, k, &m); free(c);
        OK(m.fab[OBS_META_TXT - 1] == 0 && m.modelo[OBS_META_TXT - 1] == 0 && m.aparato[OBS_META_TXT - 1] == 0 && m.gen <= 7 && m.flujos <= 8, "al azar: todo en su sitio"); if (fallos) break; }
}

static void t_reloj(void)
{
    struct obs_wreloj r; memset(&r, 0, sizeof r);
    /* un router encendido hace 3 dias cuyo reloj corre 12,5 ppm mas deprisa que el nuestro; una baliza cada 102,4 ms, con algo de ruido */
    uint64_t base = 3ull * 86400 * 1000000; int rei = 0;
    for (int k = 0; k < 900; k++) { uint64_t us = (uint64_t)k * 102400; rei |= obs_wreloj_mide(&r, base + us + us * 125 / 10000000 + azar() % 7, (uint32_t)(4250000000u + us), 50000 + us / 1000); }
    OK(!rei && !r.reinicios && !r.doble, "un reloj que va seguido no se reinicia");
    OK(r.deriva_ok && r.deriva_dppm >= 120 && r.deriva_dppm <= 130, "la deriva, aunque nuestro contador de 32 bits de la vuelta: %d decimas de ppm", r.deriva_dppm);
    /* otro reloj mas lento: otra huella */
    struct obs_wreloj q; memset(&q, 0, sizeof q);
    for (int k = 0; k < 900; k++) { uint64_t us = (uint64_t)k * 102400; obs_wreloj_mide(&q, base + us - us * 310 / 10000000, (uint32_t)us, 50000 + us / 1000); }
    OK(q.deriva_ok && q.deriva_dppm >= -315 && q.deriva_dppm <= -305, "y uno lento: %d", q.deriva_dppm);
    /* pocas balizas o poco tiempo: aun no se dice nada */
    struct obs_wreloj p; memset(&p, 0, sizeof p);
    for (int k = 0; k < 50; k++) obs_wreloj_mide(&p, 1000000 + (uint64_t)k * 102400, (uint32_t)(k * 102400), 1000 + (uint64_t)k * 102);
    OK(!p.deriva_ok, "con 5 segundos no hay huella");
    /* se reinicia: tras 40 s callado, su reloj vuelve con 20 s */
    uint64_t t = 50000 + 900ull * 1024 / 10 + 40000;
    OK(obs_wreloj_mide(&r, 20000000, (uint32_t)(4250000000u + (t - 50000) * 1000), t) == 1 && r.reinicios == 1 && !r.doble, "un reloj que vuelve a empezar: reinicio");
    OK(!r.deriva_ok, "y la huella se mide otra vez");
    for (int k = 1; k < 600; k++) { uint64_t us = (uint64_t)k * 102400; rei = obs_wreloj_mide(&r, 20000000 + us + us * 125 / 10000000, (uint32_t)(4250000000u + (t - 50000) * 1000 + us), t + us / 1000); if (rei) break; }
    OK(!rei && r.reinicios == 1 && r.deriva_ok && r.deriva_dppm >= 120 && r.deriva_dppm <= 130, "despues sigue siendo el mismo reloj: %d", r.deriva_dppm);
    /* dos emisores con la misma direccion: sus relojes se alternan */
    struct obs_wreloj d; memset(&d, 0, sizeof d); rei = 0;
    for (int k = 0; k < 40; k++) { uint64_t us = (uint64_t)k * 500000; rei |= obs_wreloj_mide(&d, (k & 1 ? 9ull * 86400 * 1000000 : 2ull * 86400 * 1000000) + us, (uint32_t)us, 1000 + us / 1000); }
    OK(d.doble && !rei && !d.reinicios, "dos relojes que se alternan: doble, y no un reinicio (%u saltos)", d.saltos);
    /* nuestra tarjeta se reinicia (su contador vuelve a cero): no es cosa del router */
    struct obs_wreloj n; memset(&n, 0, sizeof n); rei = 0;
    for (int k = 0; k < 400; k++) { uint64_t us = (uint64_t)k * 102400; rei |= obs_wreloj_mide(&n, base + us, (uint32_t)(k < 200 ? us + 77000000 : us - 200 * 102400), 1000 + us / 1000); }
    OK(!rei && !n.doble && !n.reinicios, "si se reinicia nuestra tarjeta, el router no tiene la culpa");
    /* mucho tiempo sin oirlo: se empieza de nuevo, sin sustos */
    rei = obs_wreloj_mide(&n, base + 5000ull * 1000000, 123, 1000 + 5000000); OK(!rei && n.n == 1, "tras mucho callado se empieza la cuenta");
}

static uint32_t ad(uint8_t *b, uint32_t n, uint8_t tipo, const void *d, uint32_t l) { b[n] = (uint8_t)(l + 1); b[n + 1] = tipo; memcpy(b + n + 2, d, l); return n + 2 + l; }
static void t_bluetooth(void)
{
    uint8_t b[64] = { 0 }; uint32_t n; struct obs_bmeta m; int tx0 = 127; char t[120];
    obs_bmeta_inicia(&m); obs_bmeta_lee(b, 0, &m, &tx0); OK(m.banderas == 0xFF && !m.s_hay && !m.n_serv && !m.cat && !m.baliza && tx0 == 127, "un anuncio vacio: nada");
    /* BTHome v2: bateria 85 %, 21,43 grados, 48,05 %, puerta abierta */
    { uint8_t v[] = { 0xD2, 0xFC, 0x40, 0x01, 85, 0x02, 0x5F, 0x08, 0x03, 0xC5, 0x12, 0x1A, 1 }; n = ad(b, 0, 0x01, "\x06", 1); n = ad(b, n, 0x16, v, sizeof v); }
    obs_bmeta_lee(b, n, &m, &tx0);
    OK(m.banderas == 6 && m.s_de == OBS_SF_BTHOME && m.s_hay == (OBS_S_BAT | OBS_S_TEMP | OBS_S_HUM | OBS_S_PUERTA) && m.bat == 85 && m.temp_c == 2143 && m.hum_c == 4805 && (m.estados & OBS_S_PUERTA), "BTHome: %d %u %u %x", m.temp_c, m.hum_c, m.bat, m.s_hay);
    OK(m.n_serv == 1 && m.serv[0] == 0xFCD2, "y su servicio queda apuntado");
    OK(obs_bmeta_sensores(&m, t, sizeof t) == 4 && !strcmp(t, "21,4 \302\260C \302\267 48 % \302\267 abierto \302\267 pila 85 %"), "en una linea: [%s]", t);
    { uint8_t v[] = { 0xD2, 0xFC, 0x40, 0x1A, 0 }; n = ad(b, 0, 0x16, v, sizeof v); obs_bmeta_lee(b, n, &m, &tx0); OK(!(m.estados & OBS_S_PUERTA) && m.temp_c == 2143, "la puerta se cierra y lo demas se conserva"); }
    /* cifrado: no se toca */
    { struct obs_bmeta c; obs_bmeta_inicia(&c); uint8_t v[] = { 0xD2, 0xFC, 0x41, 0x02, 0x5F, 0x08, 1, 2, 3, 4, 5, 6, 7, 8 }; n = ad(b, 0, 0x16, v, sizeof v); obs_bmeta_lee(b, n, &c, &tx0); OK(!c.s_hay, "un BTHome cifrado no se intenta leer"); }
    /* temperatura bajo cero, con un objeto desconocido detras */
    { struct obs_bmeta c; obs_bmeta_inicia(&c); uint8_t v[] = { 0xD2, 0xFC, 0x40, 0x02, 0x0C, 0xFE, 0x30, 9, 9 }; n = ad(b, 0, 0x16, v, sizeof v); obs_bmeta_lee(b, n, &c, &tx0); OK(c.temp_c == -500 && c.s_hay == OBS_S_TEMP, "bajo cero: %d", c.temp_c);
      obs_bmeta_sensores(&c, t, sizeof t); OK(!strcmp(t, "-5 \302\260C"), "[%s]", t); }
    /* Ruuvi, formato 5 (el ejemplo de su documentacion: 24,3 grados, 53,49 %, 1000,44 hPa, 2,977 V) */
    { struct obs_bmeta c; obs_bmeta_inicia(&c); uint8_t v[] = { 0x99, 0x04, 0x05, 0x12, 0xFC, 0x53, 0x94, 0xC3, 0x7C, 0x00, 0x04, 0xFF, 0xFC, 0x04, 0x0C, 0xAC, 0x36, 0x42, 0x00, 0xCD, 0xCB, 0xB8, 0x33, 0x4C, 0x88, 0x4F };
      n = ad(b, 0, 0xFF, v, sizeof v); obs_bmeta_lee(b, n, &c, &tx0);
      OK(c.s_de == OBS_SF_RUUVI && c.temp_c == 2430 && c.hum_c == 5349 && c.pres_dpa == 10004 && c.mv == 2977, "Ruuvi 5: %d %u %u %u", c.temp_c, c.hum_c, c.pres_dpa, c.mv);
      obs_bmeta_sensores(&c, t, sizeof t); OK(!strcmp(t, "24,3 \302\260C \302\267 53 % \302\267 1000 hPa \302\267 pila 3 V"), "[%s]", t); }
    /* Ruuvi, formato 3 (su ejemplo: 26,3 grados, 20,5 %, 1027,66 hPa, 2,899 V) */
    { struct obs_bmeta c; obs_bmeta_inicia(&c); uint8_t v[] = { 0x99, 0x04, 0x03, 0x29, 0x1A, 0x1E, 0xCE, 0x1E, 0xFC, 0x18, 0xF9, 0x42, 0x02, 0xCA, 0x0B, 0x53 };
      n = ad(b, 0, 0xFF, v, sizeof v); obs_bmeta_lee(b, n, &c, &tx0); OK(c.temp_c == 2630 && c.hum_c == 2050 && c.pres_dpa == 10276 && c.mv == 2899, "Ruuvi 3: %d %u %u %u", c.temp_c, c.hum_c, c.pres_dpa, c.mv); }
    /* Eddystone: enlace y telemetria */
    { struct obs_bmeta c; obs_bmeta_inicia(&c); uint8_t v[] = { 0xAA, 0xFE, 0x10, 0xEE, 0x03, 's', 'o', 'm', 'a', 0x07 }; n = ad(b, 0, 0x16, v, sizeof v); tx0 = 127; obs_bmeta_lee(b, n, &c, &tx0);
      OK(c.baliza == OBS_B_URL && !strcmp(c.url, "https://soma.com") && tx0 == -18, "Eddystone con enlace: %s (%d)", c.url, tx0);
      uint8_t w[] = { 0xAA, 0xFE, 0x20, 0x00, 0x0B, 0xB8, 0x15, 0x80, 0, 0, 0, 9, 0, 0, 1, 0 }; n = ad(b, 0, 0x16, w, sizeof w); obs_bmeta_lee(b, n, &c, &tx0);
      OK(c.mv == 3000 && c.temp_c == 2150 && c.s_de == OBS_SF_EDDYSTONE, "y su telemetria: %u mV, %d", c.mv, c.temp_c); }
    { struct obs_bmeta c; obs_bmeta_inicia(&c); uint8_t v[40] = { 0xAA, 0xFE, 0x10, 0, 1 }; memset(v + 5, 'a', 35); n = ad(b, 0, 0x16, v, 29); obs_bmeta_lee(b, n, &c, &tx0); OK(strlen(c.url) == OBS_META_URL - 1, "un enlace largo se recorta: %zu", strlen(c.url)); }
    /* Fast Pair: solo cuando son justo los 3 bytes del modelo */
    { struct obs_bmeta c; obs_bmeta_inicia(&c); uint8_t v[] = { 0x2C, 0xFE, 0x0A, 0x51, 0xC2 }; n = ad(b, 0, 0x16, v, 5); obs_bmeta_lee(b, n, &c, &tx0); OK(c.fastpair == 0x0A51C2, "Fast Pair: %06X", c.fastpair);
      struct obs_bmeta e; obs_bmeta_inicia(&e); uint8_t w[] = { 0x2C, 0xFE, 0x00, 0x40, 1, 2, 3, 4 }; n = ad(b, 0, 0x16, w, 8); obs_bmeta_lee(b, n, &e, &tx0); OK(!e.fastpair && e.n_serv == 1, "los datos de cuenta no son un modelo"); }
    /* servicios anunciados */
    { struct obs_bmeta c; obs_bmeta_inicia(&c); uint8_t v[] = { 0x0D, 0x18, 0x0F, 0x18, 0x0D, 0x18, 0x12, 0x18, 0x34, 0x12, 0x99, 0x99 }; n = ad(b, 0, 0x03, v, sizeof v); obs_bmeta_lee(b, n, &c, &tx0);
      OK(c.n_serv == 4 && c.serv[0] == 0x180D && c.serv[3] == 0x1234, "cuatro servicios distintos como mucho: %u", c.n_serv);
      obs_bmeta_servicios(&c, t, sizeof t); OK(!strcmp(t, "Pulso, Bater\303\255a, Teclado, rat\303\263n o mando"), "[%s]", t); }
    /* Apple: de que clase es, por el tipo de mensaje; el estado de uso no se guarda */
    { struct obs_bmeta c; obs_bmeta_inicia(&c); uint8_t v[] = { 0x4C, 0x00, 0x10, 0x05, 0x4B, 0x1C, 0xAA, 0xBB, 0xCC }; n = ad(b, 0, 0xFF, v, sizeof v); obs_bmeta_lee(b, n, &c, &tx0);
      OK(c.cat == OBS_K_APPLE, "un iPhone, iPad o Mac"); struct obs_bmeta z; obs_bmeta_inicia(&z); z.cat = OBS_K_APPLE; OK(!memcmp(&c, &z, sizeof c), "y de lo que lleva ese mensaje no se guarda nada"); }
    { struct obs_bmeta c; obs_bmeta_inicia(&c); uint8_t v[] = { 0x4C, 0x00, 0x07, 0x03, 1, 2, 3, 0x10, 0x02, 0, 0 }; n = ad(b, 0, 0xFF, v, sizeof v); obs_bmeta_lee(b, n, &c, &tx0); OK(c.cat == OBS_K_CASCOS, "unos auriculares, aunque despues venga otro mensaje"); }
    { struct obs_bmeta c; obs_bmeta_inicia(&c); uint8_t v[27] = { 0x4C, 0x00, 0x02, 0x15 }; for (int k = 0; k < 16; k++) v[4 + k] = (uint8_t)(0xA0 + k); v[20] = 1; v[21] = 2; v[22] = 0; v[23] = 7; v[24] = 0xC5; n = ad(b, 0, 0xFF, v, 25); obs_bmeta_lee(b, n, &c, &tx0);
      OK(c.baliza == OBS_B_IBEACON && c.ib_uuid[0] == 0xA0 && c.ib_uuid[15] == 0xAF && c.ib_mayor == 258 && c.ib_menor == 7, "iBeacon: %u/%u", c.ib_mayor, c.ib_menor); }
    { struct obs_bmeta c; obs_bmeta_inicia(&c); uint8_t v[] = { 0x06, 0x00, 0x01, 0x0F, 0x20 }; n = ad(b, 0, 0xFF, v, sizeof v); obs_bmeta_lee(b, n, &c, &tx0); OK(c.cat == OBS_K_PC && !strcmp(obs_cat_nombre(c.cat), "Ordenador"), "Microsoft: un portatil");
      v[3] = 0x01; obs_bmeta_inicia(&c); n = ad(b, 0, 0xFF, v, sizeof v); obs_bmeta_lee(b, n, &c, &tx0); OK(c.cat == OBS_K_CONSOLA, "y una consola"); }
    /* numeros */
    t[0] = 0; obs_meta_num(t, sizeof t, 1250, 2); OK(!strcmp(t, "12,5"), "[%s]", t);
    t[0] = 0; obs_meta_num(t, sizeof t, -7, 1); OK(!strcmp(t, "-0,7"), "[%s]", t);
    t[0] = 0; obs_meta_num(t, sizeof t, 300, 1); OK(!strcmp(t, "30"), "[%s]", t);
    { char c[6]; c[0] = 0; obs_meta_num(c, sizeof c, 123456, 0); OK(strlen(c) == 5, "sin sitio, se corta"); }
    OK(!obs_serv_nombre(0x1234)[0] && !obs_cat_nombre(99)[0] && !obs_cat_nombre(0)[0], "lo que no se conoce no tiene nombre");
    /* recortado por todas partes y al azar */
    for (int v = 0; v < 40000; v++) {
        uint32_t k = azar() % 40; uint8_t *c = malloc(k ? k : 1); for (uint32_t i = 0; i < k; i++) c[i] = (uint8_t)azar();
        if (k > 6 && (v & 3) == 1) { c[0] = (uint8_t)(k - 1); c[1] = 0x16; c[2] = 0xD2; c[3] = 0xFC; c[4] = 0x40; }
        if (k > 6 && (v & 3) == 2) { c[0] = (uint8_t)(k - 1); c[1] = 0xFF; c[2] = 0x4C; c[3] = 0x00; }
        if (k > 6 && (v & 3) == 3) { c[0] = (uint8_t)(k - 1); c[1] = 0x16; c[2] = 0xAA; c[3] = 0xFE; c[4] = 0x10; c[6] = (uint8_t)(azar() % 4); }
        struct obs_bmeta z; obs_bmeta_inicia(&z); obs_bmeta_lee(c, k, &z, &tx0); free(c);
        OK(z.n_serv <= OBS_META_SERV && z.cat < OBS_K_N && z.baliza <= OBS_B_UID && z.url[OBS_META_URL - 1] == 0 && z.bat <= 100 && z.hum_c <= 10000, "al azar: todo en su sitio"); if (fallos) break;
        obs_bmeta_sensores(&z, t, sizeof t); obs_bmeta_servicios(&z, t, 20);
    }
}

int main(void)
{
    t_wifi(); t_reloj(); t_bluetooth();
    printf("test_obs_meta: %d comprobaciones, %d fallos\n", hechas, fallos);
    return fallos != 0;
}
