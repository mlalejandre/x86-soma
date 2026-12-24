/* SOMA_1065_OBS_APP: el servicio del Observatorio. Ver obs_srv.h. */
#define OBS_ACT_CEDE() do { if (obs_cede) obs_cede(); } while (0)   /* SOMA_1075_OBS_HILOS: el mapa del movimiento cede la CPU una vez por fila */
#include "obs_srv.h"
#include "obs_radio.h"
#include "obs_suelo.h"                                     /* SOMA_1080_OBS_ARREGLOS */
#include "red_proto.h"
#include "wpa.h"
#include "fs.h"
#include "mem.h"
#include "mutex.h"
#include "thread.h"
#include "idt.h"
#include "hora.h"
#include "clipboard.h"
#include "http.h"
#include "web_net.h"
#ifdef __x86_64__
#include "bt.h"
#endif

#define DIR_OBS  "/etc/secreto/observatorio/"
#define F_AGENDA DIR_OBS "nombres.txt"
#define F_DIARIO DIR_OBS "diario.txt"
#define F_ESCENA DIR_OBS "escena_"              /* escena_1.txt ... */
#define F_CONF   "/etc/observatorio.conf"
#define DIARIO_CAP (128u * 1024u)
#define DIARIO_DEJA (96u * 1024u)               /* al llenarse se tira lo mas viejo hasta aqui */
#define REC_VECES 5u                            /* SOMA_1078_OBS_REPASO: barridos que acaban en cada punto: el primero ya iba empezado */
#define REC_TOPE  45000u
#define REC_MS  10000u                          /* SOMA_1066_OBS_RECORRIDO: lo minimo en cada punto */
#define GIRO_MS 6000u                           /* lo minimo quieto en cada orientacion */

static struct kmutex g_lk; static int g_lk_ok;
static struct obs *O;                           /* el nucleo (grande: del monton) */
static struct obs_agenda *AG, *AG_DEMO;
static struct obs_escena *ES;
static struct obs_escena *ES_REAL; static char *DI_REAL; static uint32_t g_dn_real;   /* durante la demostracion, lo de verdad se aparta */
static char *DI; static uint32_t g_dn; static int g_dsucio; static uint64_t g_dt;
static uint8_t g_marcas[OBS_MAX_EMISORES], g_canal[OBS_MAX_EMISORES];
/* SOMA_1067_OBS_PREGUNTA: la direccion de verdad de cada emisor Bluetooth (la del nucleo puede salir de su nombre) y lo que contesto */
#ifdef __x86_64__
static uint8_t g_dir[OBS_MAX_EMISORES][6], g_alea[OBS_MAX_EMISORES];
#endif
static struct resp { uint8_t est; char fab[24], modelo[24]; } *g_resp;
/* SOMA_1068_OBS_METADATOS: lo que cada emisor dice de si mismo, y el reloj de cada router */
static struct meta { uint8_t hay_w, hay_b; struct obs_wmeta w; struct obs_wreloj r; struct obs_bmeta b; } *g_meta;
static volatile int g_q_activo; static int g_q_i, g_q_ok; static uint8_t g_q_tipo, g_q_id[6]; static uint32_t g_q_fin; static const char *g_q_porque = "";
/* SOMA_1067_OBS_LUGARES */
static int g_lugar = -1, g_lugar_pct, g_lugar_cambios, g_plano_de = -1; static uint8_t g_esc_sucio[OBS_NESC]; static uint64_t g_aprende_t, g_esc_t, g_fuera_t;
/* SOMA_1069_OBS_POSICION: donde esta el equipo */
#define F_POS     DIR_OBS "posicion_"           /* posicion_1.txt ...: las anclas y los sitios con nombre de cada lugar */
#define F_MAPA    "/etc/observatorio_mapa.conf" /* la direccion del servicio que situa en el mapa (una linea) */
#define MAPA_DEF  "https://api.beacondb.net/v1/geolocate"
#define LP_SESION OBS_NESC                      /* lo de ahora, mientras no sea de ningun lugar guardado */
static struct obs_pos *PO; static struct obs_lugar_pos *LP;
#ifdef __x86_64__
static struct obs_suelo g_suelo;                       /* SOMA_1080_OBS_ARREGLOS: el suelo de la segunda antena en cada canal */
#endif
/* el recorrido terminado y aun por calcular; los que se han intentado; si hay uno hecho, y los routers y Bluetooth que situo */
static int g_fin_rec, g_fin_int, g_rec_hecho, g_rec_routers, g_rec_bt;
static struct obs *O2; static struct obs_pos *PO2; static struct obs_ancla *AN2;   /* SOMA_1075_OBS_HILOS: las copias sobre las que se hacen las cuentas largas */
static struct obs_plano *PL;                    /* SOMA_1071_OBS_PLANO: las habitaciones de cada lugar (y las de ahora, en LP_SESION) */
/* SOMA_1072_OBS_MOVIMIENTO: lo que tiembla cada senal fija, el mapa, si se vigila, y desde donde */
static struct obs_act *AC, *AC2; static struct obs_act_mapa *AM, *AM2; static int g_act, g_act_activo, g_act_seg, g_act_calma; static int32_t g_act_x, g_act_y; static uint64_t g_act_apunte;
#define F_CASA    DIR_OBS "casa_"               /* casa_1.txt ...: el plano de habitaciones de cada lugar; el ultimo, el de fuera de todos */
static struct { struct obs_ancla an[OBS_POS_ANCLAS], ant[OBS_POS_ANCLAS]; uint16_t ai[OBS_POS_ANCLAS]; int32_t xa[OBS_MAX_EMISORES], ya[OBS_MAX_EMISORES]; uint8_t oa[OBS_MAX_EMISORES]; } *TS;   /* para trabajar: del monton, que en aarch64 la imagen no puede crecer */
static struct obs_ancla *g_an; static uint16_t g_an_i[OBS_POS_ANCLAS]; static uint32_t g_nan;   /* g_an: en TS (del monton) */
static volatile int g_situarme = 1, g_plantas = 1, g_mapa;
static volatile int g_p_arriba = 1, g_p_abajo = 1, g_p_alto = 2800, g_p_ver = 1;   /* SOMA_1070_OBS_ESFERA: los pisos del edificio, como los dice la persona */
static int g_yo, g_quieto; static int32_t g_yo_x, g_yo_y, g_dm_x, g_dm_y, g_dm_z;
static int32_t g_tr_x[12], g_tr_y[12]; static uint32_t g_tr_n;
static uint32_t g_pt_err[OBS_MAX_PUNTOS]; static uint64_t g_situa_t; static int g_pt_nuevo; static uint8_t g_auto[OBS_MAX_EMISORES];
static int g_sitio = -1, g_sitio_mil; static int32_t g_sitio_rms;
static volatile int g_geo; static int32_t g_geo_lat, g_geo_lon; static uint32_t g_geo_m; static const char *g_geo_porque = "";
static struct obs_mov g_mov;
static volatile int g_on, g_demo, g_fondo, g_red = 1, g_avisar, g_hilo, g_ent = 1, g_nombres, g_rec;
static uint32_t g_ver = 1; static uint64_t g_desde, g_paso_t;
static uint32_t g_giro_b0; static uint64_t g_giro_t;
static int g_cargado;

#ifdef __x86_64__
static uint64_t g_bt_t;
#endif
static void g_bt_t_cero(void)
{
#ifdef __x86_64__
    g_bt_t = 0;                                                          /* que el hilo reponga la exploracion cuanto antes */
#endif
}
/* SOMA_1075_OBS_HILOS: como convive el servicio con el resto del sistema.
 *  - El cerrojo g_lk guarda los datos, y se tiene cogido solo ratos cortos: nada de disco ni de cuentas largas con el puesto.
 *  - Las cuentas largas de cada segundo (la posicion, situar emisores, el mapa del movimiento) se hacen sobre una copia, sin el cerrojo
 *    y cediendo la CPU cada poco; al acabar se vuelve a coger y el resultado se da por bueno solo si entre tanto nadie de fuera cambio
 *    nada (g_ajeno). Quien solo lee (lkr) no estorba; quien cambia algo (lk, desde otro hilo) hace que ese resultado se tire.
 *  - Escribir en disco se apunta en una cola y se hace despues de soltar el cerrojo, de uno en uno y en orden.
 *  - El hilo del servicio y los de preguntar corren con prioridad de fondo. */
static struct tcb *volatile g_lk_de, *volatile g_hilo_tcb; static volatile uint32_t g_ajeno;
static uint64_t g_lk_t0; static uint32_t g_lk_max_us, g_carga_us, g_carga_seg_us, g_cesiones, g_cesiones_seg, g_descartes, g_escrituras; static uint64_t g_carga_t;
#if defined(__x86_64__) && !defined(WEB_HOST_TEST)
#include "medida_us.h"
static uint64_t us_ahora(void) { return mus_us(mus_ciclos()); }
#else
static uint64_t us_ahora(void) { return timer_get_uptime_ms() * 1000; }
#endif
static void vacia_cola(void);
static void lkr(void) { kmutex_lock(&g_lk); g_lk_de = thread_current(); g_lk_t0 = us_ahora(); }                 /* para leer */
static void lk(void) { lkr(); if (g_lk_de != g_hilo_tcb) g_ajeno++; }                                           /* para cambiar algo */
static void ulk(void) { uint64_t d = us_ahora() - g_lk_t0; if (d > g_lk_max_us && d < 60000000u) g_lk_max_us = (uint32_t)d; g_lk_de = 0; kmutex_unlock(&g_lk); vacia_cola(); }
static void cede(void) { g_cesiones++; thread_preempt_point(); }
/* escribir (o borrar, con n = 0 y datos = 0) mas tarde, fuera del cerrojo. Si no cabe en la cola, se hace ya, como antes */
#define COLA_N 12
static struct { char ruta[64]; char *d; uint32_t n; uint8_t borra; } g_cola[COLA_N]; static volatile int g_cola_n, g_cola_en; static struct kmutex g_ck; static int g_ck_ok;
static void escribe_luego(const char *ruta, const void *d, uint32_t n, int borra)
{
    char *c = 0; int cabe = 0;
    if (!g_ck_ok) { kmutex_init(&g_ck, "observatorio-disco"); g_ck_ok = 1; }
    if (!borra) { c = (char *)kmalloc(n ? n : 1); if (c) for (uint32_t i = 0; i < n; i++) c[i] = ((const char *)d)[i]; }
    if (borra || c) {
        kmutex_lock(&g_ck);
        if (g_cola_n < COLA_N) { int k = g_cola_n++; int i = 0; for (; ruta[i] && i < 63; i++) g_cola[k].ruta[i] = ruta[i]; g_cola[k].ruta[i] = 0; g_cola[k].d = c; g_cola[k].n = n; g_cola[k].borra = (uint8_t)borra; cabe = 1; }
        kmutex_unlock(&g_ck);
    }
    if (!cabe) { if (c) kfree(c); if (borra) (void)vfs_delete(ruta); else (void)vfs_write(ruta, d, n); return; }
    if (g_lk_de != thread_current()) vacia_cola();                      /* sin el cerrojo cogido: se puede escribir ya */
}
static void vacia_cola(void)
{
    if (!g_ck_ok || !g_cola_n) return;
    for (;;) {
        char ruta[64]; char *d; uint32_t n; int borra;
        kmutex_lock(&g_ck);
        if (!g_cola_n || g_cola_en) { kmutex_unlock(&g_ck); return; }  /* nada, o ya hay otro escribiendo (el seguira con lo que quede) */
        for (int i = 0; i < 64; i++) ruta[i] = g_cola[0].ruta[i];
        d = g_cola[0].d; n = g_cola[0].n; borra = g_cola[0].borra; for (int k = 1; k < g_cola_n; k++) g_cola[k - 1] = g_cola[k];
        g_cola_n--; g_cola_en = 1;
        kmutex_unlock(&g_ck);
        if (borra) (void)vfs_delete(ruta); else (void)vfs_write(ruta, d, n);
        if (d) kfree(d);
        g_escrituras++;
        kmutex_lock(&g_ck); g_cola_en = 0; kmutex_unlock(&g_ck);
    }
}
static void cero(void *p, uint32_t n) { memset(p, 0, n); }
static void scpy(char *d, const char *s, uint32_t cap) { uint32_t i = 0; if (!cap) return; while (s && s[i] && i + 1 < cap) { d[i] = s[i]; i++; } d[i] = 0; }
static uint32_t raiz_u(uint64_t v) { return obs_pos_raiz(v); }
static uint32_t slen(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void scat(char *d, const char *s, uint32_t cap) { uint32_t n = slen(d); if (n + 1 < cap) scpy(d + n, s, cap - n); }

/* ---------------------------------------------------------------- que es cada cosa */
const char *obs_clase_nombre(int c)
{
    static const char *const N[OC_N] = { "Sin identificar", "Router o red Wi-Fi", "M\303\263vil", "Ordenador", "Reloj o pulsera", "Auriculares", "Altavoz", "Teclado", "Rat\303\263n", "Televisi\303\263n",
        "Baliza", "Localizador de objetos", "Dom\303\263tica o sensor", "Impresora", "Coche" };
    return c >= 0 && c < OC_N ? N[c] : N[0];
}
/* minusculas sin acentos, con un espacio delante y otro detras, para buscar palabras */
static void normal(const char *s, char *o, uint32_t cap)
{
    uint32_t n = 0; o[n++] = ' ';
    for (const uint8_t *p = (const uint8_t *)s; p && *p && n + 2 < cap; p++) {
        char c = ' ';
        if (*p == 0xC3 && p[1]) { uint8_t d = (uint8_t)(p[1] | 0x20); p++; c = d == 0xA1 ? 'a' : d == 0xA9 ? 'e' : d == 0xAD ? 'i' : d == 0xB3 ? 'o' : d == 0xBA || d == 0xBC ? 'u' : d == 0xB1 ? 'n' : ' '; }
        else if (*p >= 'A' && *p <= 'Z') c = (char)(*p + 32);
        else if ((*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9')) c = (char)*p;
        o[n++] = c;
    }
    o[n++] = ' '; o[n] = 0;
}
int obs_clase_de(const char *t)
{
    /* un espacio delante: empieza palabra; detras: acaba palabra */
    static const struct { const char *w; uint8_t c; } P[] = {
        { " auricular", OC_CASCOS }, { " cascos", OC_CASCOS }, { "buds", OC_CASCOS }, { "airpods", OC_CASCOS }, { "headphone", OC_CASCOS }, { "headset", OC_CASCOS }, { "earphone", OC_CASCOS }, { " wh 1000", OC_CASCOS },
        { " reloj", OC_RELOJ }, { "watch", OC_RELOJ }, { " pulsera", OC_RELOJ }, { " band ", OC_RELOJ }, { "fitbit", OC_RELOJ }, { "amazfit", OC_RELOJ }, { "garmin", OC_RELOJ },
        { " llave", OC_LLAVES }, { "airtag", OC_LLAVES }, { "smarttag", OC_LLAVES }, { " tile ", OC_LLAVES }, { " mochila", OC_LLAVES }, { " cartera", OC_LLAVES }, { " maleta", OC_LLAVES },
        { " movil", OC_MOVIL }, { "iphone", OC_MOVIL }, { "phone", OC_MOVIL }, { " telefono", OC_MOVIL }, { " galaxy ", OC_MOVIL }, { "redmi", OC_MOVIL }, { " pixel ", OC_MOVIL }, { "ipad", OC_MOVIL }, { " tablet", OC_MOVIL },
        { " tele ", OC_TV }, { " television", OC_TV }, { " tv", OC_TV }, { "bravia", OC_TV }, { "chromecast", OC_TV }, { "roku", OC_TV },
        { " altavoz", OC_ALTAVOZ }, { "speaker", OC_ALTAVOZ }, { "soundbar", OC_ALTAVOZ }, { " barra de sonido", OC_ALTAVOZ }, { " echo ", OC_ALTAVOZ }, { " sonos", OC_ALTAVOZ }, { " jbl", OC_ALTAVOZ },
        { " teclado", OC_TECLADO }, { "keyboard", OC_TECLADO }, { " raton", OC_RATON }, { "mouse", OC_RATON }, { " mx ", OC_RATON },
        { " impresora", OC_IMPRESORA }, { "printer", OC_IMPRESORA }, { " direct ", OC_IMPRESORA }, { "officejet", OC_IMPRESORA }, { "laserjet", OC_IMPRESORA }, { " epson", OC_IMPRESORA },
        { " coche", OC_COCHE }, { " car ", OC_COCHE }, { " carplay", OC_COCHE }, { " baliza", OC_BALIZA }, { "beacon", OC_BALIZA },
        { " portatil", OC_PC }, { " ordenador", OC_PC }, { "laptop", OC_PC }, { "macbook", OC_PC }, { "thinkpad", OC_PC }, { "imac", OC_PC }, { " pc ", OC_PC }, { "desktop", OC_PC },
        { " bombilla", OC_CASA }, { " sensor", OC_CASA }, { " termostato", OC_CASA }, { " enchufe", OC_CASA }, { " lampara", OC_CASA }, { " luz ", OC_CASA }, { " hue ", OC_CASA }, { " thermo", OC_CASA }, { " govee", OC_CASA },
        { " router", OC_ROUTER }, { " repetidor", OC_ROUTER }, { " wifi", OC_ROUTER },
    };
    char b[80]; normal(t, b, sizeof b);
    for (uint32_t k = 0; k < sizeof P / sizeof P[0]; k++)
        for (uint32_t i = 0; b[i]; i++) { uint32_t j = 0; while (P[k].w[j] && b[i + j] == P[k].w[j]) j++; if (!P[k].w[j]) return P[k].c; }
    return OC_NADA;
}
const char *obs_empresa(uint16_t f)
{
    switch (f) {
    case 0x004C: return "Apple"; case 0x0075: return "Samsung"; case 0x0006: return "Microsoft"; case 0x00E0: return "Google"; case 0x038F: return "Xiaomi"; case 0x027D: return "Huawei";
    case 0x012D: return "Sony"; case 0x009E: return "Bose"; case 0x0087: return "Garmin"; case 0x00C4: return "LG"; case 0x0059: return "Nordic Semiconductor"; case 0x02E5: return "Espressif";
    case 0x0171: return "Amazon"; case 0x0157: return "Amazfit"; case 0x01DA: return "Logitech"; case 0x0002: return "Intel"; case 0x0499: return "Ruuvi"; case 0x0057: return "Harman";
    case 0x0103: return "Bang & Olufsen"; default: return "";
    }
}
static int clase_apar(uint16_t a)               /* la apariencia que anuncia un LE (categoria = a >> 6) */
{
    switch (a >> 6) {
    case 1: return OC_MOVIL; case 2: return OC_PC; case 3: return OC_RELOJ; case 5: return OC_TV; case 8: case 9: return OC_LLAVES; case 12: case 13: case 14: return OC_CASA;
    case 15: return (a & 63) == 1 ? OC_TECLADO : (a & 63) == 2 ? OC_RATON : OC_NADA;
    case 21: case 22: case 23: return OC_CASA; case 33: return OC_ALTAVOZ; case 37: return OC_CASCOS; default: return OC_NADA;
    }
}
static struct obs_agenda *agenda(void) { return g_demo ? AG_DEMO : AG; }
static int clase_emisor(const struct obs_emisor *e, uint32_t i, const char *eti)
{
    int c = eti ? obs_clase_de(eti) : OC_NADA;
    if (c) return c;
    if (e->tipo == OBS_T_WIFI) { c = obs_clase_de(e->nombre); return c == OC_IMPRESORA || c == OC_TV || c == OC_MOVIL || c == OC_COCHE || c == OC_ALTAVOZ ? c : OC_ROUTER; }
    if ((c = clase_apar(e->extra)) || (c = obs_clase_de(e->nombre))) return c;
    if (g_meta && g_meta[i].hay_b) {                                    /* SOMA_1068_OBS_METADATOS: por lo que emite su fabricante, por sus servicios o porque publica medidas */
        const struct obs_bmeta *b = &g_meta[i].b;
        static const uint8_t K[OBS_K_N] = { OC_NADA, OC_CASCOS, OC_TV, OC_RELOJ, OC_NADA, OC_PC, OC_MOVIL, OC_TV, OC_CASA, OC_LLAVES };
        if (b->cat && K[b->cat]) return K[b->cat];
        if (b->s_hay) return OC_CASA;
        for (uint32_t k = 0; k < b->n_serv; k++) switch (b->serv[k]) {
            case 0x180D: case 0x1814: case 0x1816: case 0x1818: case 0xFEE0: case 0xFEE1: return OC_RELOJ;
            case 0xFEED: case 0xFEEC: case 0xFD84: case 0xFD5A: return OC_LLAVES;
            case 0x181A: case 0xFCD2: case 0xFE95: case 0xFD3D: case 0x1809: case 0x1810: case 0x181D: case 0x181B: case 0x1808: case 0x1822: return OC_CASA;
            case 0xFE07: case 0xFE03: return OC_ALTAVOZ;
            case 0x184E: case 0x184F: case 0x1850: case 0x1853: case 0x1854: case 0xFEBE: return OC_CASCOS;
            case 0xFD6F: return OC_MOVIL;
            case 0xFEAA: return OC_BALIZA;
            default: break;
        }
        if (b->fastpair) return OC_CASCOS;
        if (b->baliza) return OC_BALIZA;
    }
#ifdef __x86_64__
    if (g_marcas[i] & BT_OB_LOCALIZA) return OC_LLAVES;
    if (g_marcas[i] & BT_OB_BALIZA) return OC_BALIZA;
#endif
    (void)i;
    return OC_NADA;
}
static const char *marca_de(const struct obs_emisor *e)
{
    const char *m = "";
    if (e->tipo == OBS_T_WIFI) { int p = 0; uint8_t id[6]; for (int k = 0; k < 6; k++) id[k] = e->id[k]; id[0] &= 0xFD; m = red_fabricante(id, &p); }   /* las redes extra de un router llevan la suya con un bit cambiado */
    else { m = obs_empresa(e->fab); if (!m[0] && e->dir == OBS_D_PUBLICA) { int p = 0; m = red_fabricante(e->id, &p); } }
    return m ? m : "";
}
static void titulo(const struct obs_emisor *e, uint32_t i, char *o, uint32_t cap, int *conocido)
{
    const char *t = obs_ag_busca(agenda(), e->tipo, e->id);
    if (conocido) *conocido = t != 0;
    if (t) { scpy(o, t, cap); return; }
    if (e->nombre[0]) { scpy(o, e->nombre, cap); return; }
    if (e->tipo == OBS_T_WIFI) { scpy(o, "Red oculta", cap); return; }
    const char *m = marca_de(e); int c = clase_emisor(e, i, 0);
    if (g_meta && g_meta[i].hay_b && g_meta[i].b.cat) {                 /* SOMA_1068_OBS_METADATOS: no dice su nombre, pero si que clase de aparato es */
        int k = g_meta[i].b.cat; scpy(o, obs_cat_nombre(k), cap);
        if (m[0] && k != OBS_K_APPLE) { scat(o, " ", cap); scat(o, m, cap); }
        return;
    }
    if (c) { scpy(o, obs_clase_nombre(c), cap); if (m[0]) { scat(o, " ", cap); scat(o, m, cap); } return; }
    scpy(o, m[0] ? m : e->dir == OBS_D_ROTATORIA ? "An\303\263nimo" : "Sin nombre", cap);
}

/* ---------------------------------------------------------------- lo guardado */
static void conf_guarda(void)
{
    char b[112]; scpy(b, "fondo=0 red=0 avisar=0 entorno=0 nombres=0 situarme=0 plantas=0 mapa=0 arriba=0 abajo=0 alto=28 pisos=0\n", sizeof b); b[41] = (char)('0' + (g_nombres != 0));
    b[78] = (char)('0' + g_p_arriba); b[86] = (char)('0' + g_p_abajo); b[93] = (char)('0' + g_p_alto / 1000); b[94] = (char)('0' + g_p_alto / 100 % 10); b[102] = (char)('0' + (g_p_ver != 0));   /* SOMA_1070_OBS_ESFERA */
    b[52] = (char)('0' + (g_situarme != 0)); b[62] = (char)('0' + (g_plantas != 0)); b[69] = (char)('0' + (g_mapa != 0));
    b[6] = (char)('0' + (g_fondo != 0)); b[12] = (char)('0' + (g_red != 0)); b[21] = (char)('0' + (g_avisar != 0)); b[31] = (char)('0' + g_ent);
    escribe_luego(F_CONF, b, slen(b), 0);
}
static void ruta_pos(int k, char *r) { scpy(r, F_POS "1.txt", 64); r[sizeof(F_POS) - 1] = (char)('1' + k); }
static void lp_carga(void)                      /* SOMA_1069_OBS_POSICION: las anclas y los sitios de cada lugar */
{
    cero(LP, sizeof *LP * (OBS_NESC + 1));
    for (int k = 0; k < OBS_NESC; k++) { char r[64]; uint32_t n = 0; ruta_pos(k, r); char *t = vfs_read_alloc(r, &n); if (t) { obs_lugar_pos_lee(&LP[k], t, n); kfree(t); } }
}
static void ruta_casa(int k, char *r) { scpy(r, F_CASA "1.txt", 64); r[sizeof(F_CASA) - 1] = (char)('1' + k); }
static void pl_carga(void)
{
    cero(PL, sizeof *PL * (OBS_NESC + 1));
    for (int k = 0; k <= OBS_NESC; k++) { char r[64]; uint32_t n = 0; ruta_casa(k, r); char *t = vfs_read_alloc(r, &n); if (t) { obs_plano_lee(&PL[k], t, n); kfree(t); } }
}
static void pl_guarda(int k)
{
    if (g_demo || k < 0 || k > OBS_NESC) return;
    char r[64]; ruta_casa(k, r); uint32_t cap = 8192; char *b = (char *)kmalloc(cap); if (!b) return;
    uint32_t n = obs_plano_guarda(&PL[k], b, cap);
    if (n) escribe_luego(r, b, n, 0); else escribe_luego(r, 0, 0, 1);
    kfree(b);
}
static void ruta_esc(int k, char *r) { scpy(r, F_ESCENA "1.txt", 64); r[sizeof(F_ESCENA) - 1] = (char)('1' + k); }
static void entorno_aplica(void) { static const int32_t N[3] = { 2 * 256, 3 * 256, 3 * 256 + 205 }; O->conf.n_q8 = N[g_ent]; }
/* SOMA_1071_OBS_PLANO: el plano de ahora (el del lugar en que se esta, o el de fuera de todos) */
static int pl_cual(void) { return g_plano_de >= 0 ? g_plano_de : g_lugar >= 0 ? g_lugar : LP_SESION; }
static void demo_casa(void)                     /* la casa de la demostracion: un piso de cuatro piezas y, encima, el salon del vecino */
{
    static const struct { const char *n; int8_t piso; int16_t x0, y0, x1, y1; } C[] = {
        { "Sal\303\263n", 0, -30, -25, 25, 30 }, { "Cocina", 0, 25, -25, 60, 10 }, { "Pasillo", 0, 25, 10, 60, 30 }, { "Dormitorio", 0, -30, 30, 25, 70 }, { "Despacho", 0, 25, 30, 60, 70 },
        { "Sal\303\263n del vecino", 1, -30, -25, 25, 30 }, { "Trastero", -1, -30, -25, 10, 10 } };
    struct obs_plano *p = &PL[LP_SESION];
    for (uint32_t k = 0; k < sizeof C / sizeof C[0]; k++) { struct obs_hab h; cero(&h, sizeof h); scpy(h.nombre, C[k].n, sizeof h.nombre); h.piso = C[k].piso; obs_hab_rect(&h, C[k].x0 * 100, C[k].y0 * 100, C[k].x1 * 100, C[k].y1 * 100); obs_plano_pon(p, -1, &h); }
}
static int carga(void)
{
    if (g_cargado) return 0;
    if (!g_lk_ok) { kmutex_init(&g_lk, "observatorio"); g_lk_ok = 1; }
    if (!O) O = (struct obs *)kmalloc(sizeof *O);
    if (!AG) AG = (struct obs_agenda *)kmalloc(sizeof *AG);
    if (!AG_DEMO) AG_DEMO = (struct obs_agenda *)kmalloc(sizeof *AG_DEMO);
    if (!ES) ES = (struct obs_escena *)kmalloc(sizeof *ES * OBS_NESC);
    if (!DI) DI = (char *)kmalloc(DIARIO_CAP);
    if (!g_resp) g_resp = (struct resp *)kmalloc(sizeof *g_resp * OBS_MAX_EMISORES);
    if (!g_meta) g_meta = (struct meta *)kmalloc(sizeof *g_meta * OBS_MAX_EMISORES);
    if (!PO) PO = (struct obs_pos *)kmalloc(sizeof *PO);
    if (!LP) LP = (struct obs_lugar_pos *)kmalloc(sizeof *LP * (OBS_NESC + 1));
    if (!TS && (TS = kmalloc(sizeof *TS))) { cero(TS, sizeof *TS); g_an = TS->an; }
    if (!PL) PL = (struct obs_plano *)kmalloc(sizeof *PL * (OBS_NESC + 1));
    if (!PL) return -1;
    if (!AC) AC = (struct obs_act *)kmalloc(sizeof *AC);
    if (!AM) AM = (struct obs_act_mapa *)kmalloc(sizeof *AM);
    if (!AC || !AM) return -1;
    obs_act_inicia(AC); cero(AM, sizeof *AM);
    if (!AC2) AC2 = (struct obs_act *)kmalloc(sizeof *AC2);
    if (!AM2) AM2 = (struct obs_act_mapa *)kmalloc(sizeof *AM2);
    if (!O || !AG || !AG_DEMO || !ES || !DI || !g_resp || !g_meta || !PO || !LP || !TS) return -1;
    if (!O2) O2 = (struct obs *)kmalloc(sizeof *O2);                    /* SOMA_1075_OBS_HILOS: si no hay sitio para las copias, las cuentas se hacen con el cerrojo, como antes */
    if (!PO2) PO2 = (struct obs_pos *)kmalloc(sizeof *PO2);
    if (!AN2) AN2 = (struct obs_ancla *)kmalloc(sizeof *AN2 * OBS_POS_ANCLAS);
    obs_cede = cede;
    cero(g_resp, sizeof *g_resp * OBS_MAX_EMISORES); cero(g_meta, sizeof *g_meta * OBS_MAX_EMISORES);
    cero(AG, sizeof *AG); cero(AG_DEMO, sizeof *AG_DEMO); cero(ES, sizeof *ES * OBS_NESC);
    obs_inicia(O, timer_get_uptime_ms()); obs_mov_inicia(&g_mov);
    uint32_t n = 0; char *t = vfs_read_alloc(F_AGENDA, &n);
    if (t) { obs_ag_lee(AG, t, n); kfree(t); }
    if ((t = vfs_read_alloc(F_DIARIO, &n))) {
        uint32_t d = 0; if (n > DIARIO_DEJA) { d = n - DIARIO_DEJA; while (d < n && t[d] != '\n') d++; if (d < n) d++; }
        g_dn = n - d; memcpy(DI, t + d, g_dn); kfree(t);
    }
    for (int k = 0; k < OBS_NESC; k++) { char r[64]; ruta_esc(k, r); if ((t = vfs_read_alloc(r, &n))) { if (!obs_escena_lee(t, n, &ES[k])) ES[k].utc_seg = 0; kfree(t); } }
    lp_carga();
    pl_carga();
    char c[128]; int m = vfs_read(F_CONF, c, sizeof c - 1);
    if (m >= 32) { g_fondo = c[6] == '1'; g_red = c[12] == '1'; g_avisar = c[21] == '1'; if (c[31] >= '0' && c[31] <= '2') g_ent = c[31] - '0'; }
    if (m >= 42) g_nombres = c[41] == '1';
    if (m >= 70 && c[43] == 's' && c[54] == 'p' && c[64] == 'm') { g_situarme = c[52] == '1'; g_plantas = c[62] == '1'; g_mapa = c[69] == '1'; }   /* SOMA_1069_OBS_POSICION */
    if (m >= 103 && c[71] == 'a' && c[80] == 'a' && c[88] == 'a' && c[96] == 'p' && c[78] >= '0' && c[78] <= '3' && c[86] >= '0' && c[86] <= '3' && c[93] >= '2' && c[93] <= '4' && c[94] >= '0' && c[94] <= '9') {   /* SOMA_1070_OBS_ESFERA */
        int a = (c[93] - '0') * 1000 + (c[94] - '0') * 100; g_p_arriba = c[78] - '0'; g_p_abajo = c[86] - '0'; g_p_alto = a < 2200 ? 2200 : a > 4500 ? 4500 : a; g_p_ver = c[102] == '1';
    }
    entorno_aplica();
    g_cargado = 1;
    return 0;
}
/* la demostracion tiene su diario y sus escenas: los de verdad se apartan y vuelven al salir. 0 = hecho */
static void apunta(const struct obs_apunte *a);
static int aparta(int demo)
{
    if (demo) {
        char *d = (char *)kmalloc(DIARIO_CAP); struct obs_escena *e = (struct obs_escena *)kmalloc(sizeof *e * OBS_NESC);
        if (!d || !e) { if (d) kfree(d); if (e) kfree(e); return -1; }
        cero(e, sizeof *e * OBS_NESC);
        ES_REAL = ES; DI_REAL = DI; g_dn_real = g_dn; ES = e; DI = d; g_dn = 0; cero(LP, sizeof *LP * (OBS_NESC + 1));
        cero(PL, sizeof *PL * (OBS_NESC + 1)); demo_casa();
    } else if (DI_REAL) { kfree(DI); kfree(ES); DI = DI_REAL; ES = ES_REAL; g_dn = g_dn_real; DI_REAL = 0; ES_REAL = 0; lp_carga();
        pl_carga();
    }
    return 0;
}
static void agenda_guarda(void)                 /* con el cerrojo cogido */
{
    if (g_demo) return;
    uint32_t cap = AG->n * 90 + 64; char *b = (char *)kmalloc(cap); if (!b) return;
    uint32_t n = obs_ag_guarda(AG, b, cap);
    if (n || !AG->n) escribe_luego(F_AGENDA, b, n, 0);
    kfree(b);
}
static void apunta(const struct obs_apunte *a)
{
    if (g_dn + 80 > DIARIO_CAP) { uint32_t d = g_dn - DIARIO_DEJA; while (d < g_dn && DI[d] != '\n') d++; if (d < g_dn) d++; for (uint32_t i = d; i < g_dn; i++) DI[i - d] = DI[i]; g_dn -= d; }
    uint32_t k = obs_diario_pon(a, DI + g_dn, DIARIO_CAP - g_dn);
    if (k) { g_dn += k; g_dsucio = 1; }
}
static void diario_guarda(void) { if (g_dsucio && !g_demo) { g_dsucio = 0; escribe_luego(F_DIARIO, DI, g_dn, 0); } }
static void apunta_solo(uint8_t ev) { struct obs_apunte a; cero(&a, sizeof a); a.utc_seg = hora_utc_seg(); a.ev = ev; apunta(&a); diario_guarda(); }

/* ---------------------------------------------------------------- las fuentes */
/* SOMA_1074_OBS_FOCO: en que se centra la escucha y las cuentas. Lo que de verdad cambia: la Wi-Fi mira casi siempre solo los canales de lo
 * enfocado (se oye varias veces por segundo en vez de una cada varios segundos) y la rejilla del movimiento cubre solo esa zona, mas fina */
static int g_foco, g_foco_a, g_foco_n, g_foco_nc, g_foco_hz10; static int32_t g_foco_x, g_foco_y, g_foco_r; static uint32_t g_foco_cta[6]; static uint8_t g_foco_c[8];
static int piso_emisor(const struct obs_emisor *e) { int64_t a = e->pos_z < 0 ? -(int64_t)e->pos_z : e->pos_z; int k = (int)((a + g_p_alto / 2) / g_p_alto); return e->pos_z_ok == 2 ? (e->pos_z < 0 ? -k : k) : 0; }
static int en_foco(uint32_t i)
{
    const struct obs_emisor *e = &O->e[i]; if (!g_foco || e->estado == OBS_E_LIBRE) return 0;
    if (g_foco == 1) return (int)i == g_foco_a;
    if (g_foco == 3) return piso_emisor(e) == g_foco_a;
    if (!e->pos_ok) return 0;                                           /* una habitacion o una zona: solo lo que esta situado */
    if (g_foco == 2) { const struct obs_plano *p = &PL[g_plano_de >= 0 ? g_plano_de : g_lugar >= 0 ? g_lugar : LP_SESION]; return (uint32_t)g_foco_a < p->n && p->h[g_foco_a].piso == piso_emisor(e) && obs_hab_dentro(&p->h[g_foco_a], e->pos_x, e->pos_y); }
    int64_t dx = (int64_t)e->pos_x - g_foco_x, dy = (int64_t)e->pos_y - g_foco_y; return dx * dx + dy * dy <= (int64_t)g_foco_r * g_foco_r;
}
static void foco_paso(void)                     /* cada segundo: que canales Wi-Fi son los de lo enfocado, y cuantas medidas por segundo llegan */
{
    uint8_t c[8]; int nc = 0, n = 0, muchos = 0; uint32_t cta = 0;
    if (g_foco == 1 && ((uint32_t)g_foco_a >= O->n || O->e[g_foco_a].estado == OBS_E_LIBRE)) g_foco = 0;
    for (uint32_t i = 0; g_foco && i < O->n; i++) {
        if (!en_foco(i)) continue;
        n++; cta += O->e[i].n_medidas;
        if (O->e[i].tipo != OBS_T_WIFI || !g_canal[i]) continue;
        int ya = 0; for (int k = 0; k < nc; k++) ya |= c[k] == g_canal[i];
        if (!ya) { if (nc < 8) c[nc++] = g_canal[i]; else muchos = 1; }
    }
    if (muchos) nc = 0;                                                 /* mas de ocho canales: ya no es centrarse en nada */
    g_foco_n = n; g_foco_hz10 = g_foco && g_foco_cta[5] && cta >= g_foco_cta[5] ? (int)((cta - g_foco_cta[5]) * 10 / 6) : 0;
    for (int k = 5; k > 0; k--) g_foco_cta[k] = g_foco_cta[k - 1];
    g_foco_cta[0] = cta;
    int cambia = nc != g_foco_nc; for (int k = 0; k < nc && !cambia; k++) cambia = c[k] != g_foco_c[k];
    if (cambia) { g_foco_nc = nc; for (int k = 0; k < nc; k++) g_foco_c[k] = c[k];
#ifdef __x86_64__
        if (!g_demo) iwl_obs_canales(c, nc);                            /* SOMA_1077_OBS_CIERRE: la Wi-Fi Intel solo esta en x86_64 */
#endif
    }
}
/* SOMA_1072_OBS_MOVIMIENTO: las senales fijas con las que se vigila: los routers y lo que sirve de ancla (lo que se mueve por si mismo no vale) */
static int ancla_defecto(const struct obs_emisor *e, uint32_t i);
static int act_fijo(uint32_t i) { const struct obs_emisor *e = &O->e[i]; return e->estado != OBS_E_LIBRE && e->dir != OBS_D_ROTATORIA && (e->tipo == OBS_T_WIFI || e->ancla || ancla_defecto(e, i)); }
/* SOMA_1076_OBS_GRABADORA: lo que se oye, apuntado en memoria (hasta GRABA_CAP) y al parar, al archivo. Y la comprobacion del equipo */
#define GRABA_CAP (1536u * 1024u)
static struct obs_graba GR; static volatile int g_graba, g_graba_fin, g_chk, g_chk_fin, g_chk_toca; static uint64_t g_graba_t0, g_chk_t0; static uint32_t g_cnt_w, g_cnt_b;
static char g_notas[1200]; static char *g_inf; static uint32_t g_inf_n;
static void graba_emisores(void)
{
    for (uint32_t i = 0; i < O->n; i++) { const struct obs_emisor *e = &O->e[i]; if (e->estado == OBS_E_LIBRE) continue;
        int64_t v[9] = { i, e->dir, obs_ag_busca(g_demo ? AG_DEMO : AG, e->tipo, e->id) != 0, e->pos_ok, e->pos_x, e->pos_y, e->pos_z, e->pos_z_ok, e->ancla }; obs_graba_linea(&GR, 'E', v, 9); }
}
static void graba_medida(int i, const struct obs_medida *m, uint8_t canal)
{
    struct obs_graba_m q; q.t = m->t_ms; q.i = (uint32_t)i; q.tipo = m->tipo == OBS_T_WIFI ? 'W' : m->tipo == OBS_T_BT_LE ? 'L' : 'C'; q.dir = m->dir; q.r1 = m->rssi; q.r2 = m->rssi2; q.canal = canal; q.tx = m->tx; q.fijo = act_fijo((uint32_t)i);
    obs_graba_medida(&GR, &q);
}
static void graba_punto(int32_t x, int32_t y, int32_t z) { if (g_graba) { int64_t v[5] = { (int64_t)timer_get_uptime_ms(), O->n_puntos, x, y, z }; obs_graba_linea(&GR, 'P', v, 5); } }   /* donde dice la persona que esta */
static int entra(struct obs_medida *m, uint8_t marcas, uint8_t canal)
{
    int i = obs_mide(O, m);
    if (i >= 0) { if (m->tipo == OBS_T_WIFI) g_cnt_w++; else g_cnt_b++; if (g_graba) graba_medida(i, m, canal); }
    if (i >= 0 && g_act && AC && act_fijo((uint32_t)i)) obs_act_mide(AC, (uint16_t)i, m->t_ms, m->rssi2 != OBS_SIN_DATO && m->rssi2 > m->rssi ? m->rssi2 : m->rssi);
    if (i >= 0) { if (O->e[i].n_medidas == 1) { g_marcas[i] = 0; g_auto[i] = 0; cero(&g_resp[i], sizeof g_resp[i]); cero(&g_meta[i], sizeof g_meta[i]); } g_marcas[i] |= marcas; g_canal[i] = canal; }
    return i;
}
/* SOMA_1066_OBS_NOMBRES: un Bluetooth que cambia de direccion pero dice su nombre ("iPhone de Marcos") es siempre el mismo emisor: su
 * identidad sale del nombre. Dos aparatos con el mismo nombre se veran como uno. A los que no dicen nada no se les sigue. */
/* SOMA_1068_OBS_METADATOS: lo que la baliza de un router dice de si mismo. Lo que una baliza calla y otra dijo, se conserva. Si su reloj
 * vuelve a empezar, es que se ha reiniciado: al diario */
static void meta_wifi(int i, const struct obs_wmeta *w, uint64_t t_ms)
{
    struct meta *g = &g_meta[i]; struct obs_wmeta v = g->w;
    g->w = *w; g->hay_w = 1;
    if (!w->fab[0]) scpy(g->w.fab, v.fab, sizeof g->w.fab);
    if (!w->modelo[0]) scpy(g->w.modelo, v.modelo, sizeof g->w.modelo);
    if (!w->aparato[0]) scpy(g->w.aparato, v.aparato, sizeof g->w.aparato);
    if (!w->pais[0]) { g->w.pais[0] = v.pais[0]; g->w.pais[1] = v.pais[1]; }
    if (obs_wreloj_mide(&g->r, w->tsf, w->gp2, t_ms)) {
        struct obs_apunte a; cero(&a, sizeof a); a.utc_seg = hora_utc_seg(); a.ev = OBS_EV_REINICIO; a.tipo = O->e[i].tipo;
        for (int k = 0; k < 6; k++) a.id[k] = O->e[i].id[k];
        apunta(&a);
    }
}
static void por_nombre(struct obs_medida *m)
{
    if (m->dir != OBS_D_ROTATORIA || slen(m->nombre) < 3) return;
    obs_id_de_nombre(m->nombre, m->id); m->dir = OBS_D_NOMBRE;
}
#ifdef __x86_64__
static void fuente_wifi(void)
{
    struct obs_wifi_ev w; struct obs_wifi_estado es; iwl_obs_estado(&es);
    while (iwl_obs_lee(&w)) {
        struct obs_medida m; cero(&m, sizeof m);
        m.t_ms = w.t_ms; m.tipo = OBS_T_WIFI; m.dir = (uint8_t)obs_dir_wifi(w.bssid);
        for (int k = 0; k < 6; k++) m.id[k] = w.bssid[k];
        if (obs_suelo_mira(&g_suelo, w.canal, w.a, w.b)) w.b = OBS_SIN_DATO;          /* SOMA_1080_OBS_ARREGLOS */
        m.rssi = w.a; m.rssi2 = w.b; if (m.rssi == OBS_SIN_DATO) { m.rssi = m.rssi2; m.rssi2 = OBS_SIN_DATO; }
        m.tx = w.tx; m.fab = OBS_FAB_NO; m.mhz = obs_canal_a_mhz(w.canal); m.extra = (uint16_t)(w.seg + 1);
        scpy(m.nombre, w.ssid, sizeof m.nombre);
        int i = entra(&m, 0, w.canal);
        if (i >= 0) meta_wifi(i, &w.m, w.t_ms);                          /* SOMA_1068_OBS_METADATOS */
        int mio = es.asociada; for (int k = 0; k < 6; k++) if (es.bssid[k] != w.bssid[k]) mio = 0;
        if (mio) obs_mov_mide(&g_mov, w.t_ms, w.a > w.b ? w.a : w.b);
    }
}
static void fuente_bt(void)
{
    struct obs_bt_ev b;
    while (bt_obs_lee(&b)) {
        if (b.con_meta) {                                                /* SOMA_1068_OBS_METADATOS: no es una medida: lo que ese aparato dice de si mismo */
            for (uint32_t i = 0; i < O->n; i++) {
                if (O->e[i].tipo != OBS_T_BT_LE || O->e[i].estado == OBS_E_LIBRE || g_alea[i] != b.aleatoria) continue;
                int ig = 1; for (int k = 0; k < 6; k++) if (g_dir[i][k] != b.addr[k]) ig = 0;
                if (ig) { g_meta[i].b = b.m; g_meta[i].hay_b = 1; break; }
            }
            continue;
        }
        struct obs_medida m; cero(&m, sizeof m);
        m.t_ms = b.t_ms; m.tipo = OBS_T_BT_LE; m.dir = (uint8_t)obs_dir_bt_le(b.addr, b.aleatoria);
        for (int k = 0; k < 6; k++) m.id[k] = b.addr[k];
        m.rssi = b.rssi; m.rssi2 = OBS_SIN_DATO; m.tx = b.tx; m.fab = b.fab; m.extra = b.apar;
        scpy(m.nombre, b.nombre, sizeof m.nombre);
        por_nombre(&m);
        int i = entra(&m, b.marcas, 0);
        if (i >= 0) { for (int k = 0; k < 6; k++) g_dir[i][k] = b.addr[k]; g_alea[i] = b.aleatoria; }
    }
}
#endif
/* la demostracion: una casa inventada. Todo pasa por el mismo nucleo que lo de verdad */
static uint32_t g_az = 77;
static int azar(int n) { g_az = g_az * 1664525u + 1013904223u; return (int)((g_az >> 10) % (uint32_t)n); }
static const struct dm { uint8_t tipo, dir, id0, id5, canal, seg; uint16_t apar, fab; int16_t db, rumbo; const char *nombre, *eti; } DM[] = {
    { OBS_T_WIFI, 0, 0x10, 0xA0, 6, SEC_WPA2_WPA3, 0, 0xFFFF, -47, 20, "MiCasa", "Router del sal\303\263n" }, { OBS_T_WIFI, 0, 0x10, 0xA1, 44, SEC_WPA2_WPA3, 0, 0xFFFF, -55, 20, "MiCasa 5G", 0 },
    { OBS_T_WIFI, 0, 0x5C, 0x31, 11, SEC_WPA2_PSK, 0, 0xFFFF, -71, 110, "Vecinos_3B", 0 }, { OBS_T_WIFI, 0, 0x64, 0x72, 1, SEC_WPA2_PSK, 0, 0xFFFF, -78, 200, "Fibra_9F20", 0 },
    { OBS_T_WIFI, 0, 0x90, 0x18, 1, SEC_WPA2_PSK, 0, 0xFFFF, -66, 285, "DIRECT-Impresora", "Impresora" }, { OBS_T_WIFI, 0, 0x38, 0x55, 100, SEC_WPA3_SAE, 0, 0xFFFF, -81, 330, "", 0 },
    { OBS_T_BT_LE, 1, 0xD1, 0x02, 0, 0, 0xC1, 0x0157, -52, 75, "Amazfit Band", "Pulsera de Ana" }, { OBS_T_BT_LE, 0, 0xC4, 0x04, 0, 0, 0x941, 0x012D, -61, 250, "WH-1000XM4", 0 },
    { OBS_T_BT_LE, 0, 0x7C, 0x06, 0, 0, 0x140, 0x0075, -68, 305, "TV Samsung", "Tele" }, { OBS_T_BT_LE, 1, 0xE2, 0x07, 0, 0, 0x240, 0xFFFF, -58, 160, "Llavero", "Llaves de Marcos" },
    { OBS_T_BT_LE, 1, 0xC9, 0x09, 0, 0, 0x300, 0xFFFF, -74, 135, "Sensor cocina", 0 }, { OBS_T_BT_LE, 2, 0x41, 0x11, 0, 0, 0, 0x004C, -70, 40, "", 0 }, { OBS_T_BT_LE, 2, 0x5A, 0x12, 0, 0, 0, 0x004C, -83, 220, "", 0 },
    { OBS_T_BT_LE, 2, 0x6B, 0x13, 0, 0, 0, 0x0006, -79, 180, "", 0 },
    { OBS_T_BT_LE, 2, 0x4E, 0x14, 0, 0, 0x40, 0x004C, -63, 345, "iPhone de Marcos", 0 },   /* SOMA_1066_OBS_NOMBRES: cambia de direccion, pero dice su nombre */
    /* SOMA_1069_OBS_POSICION: un repetidor y otro punto de acceso: con el router, tres anclas para situar el equipo */
    { OBS_T_WIFI, 0, 0x74, 0xB0, 6, SEC_WPA2_WPA3, 0, 0xFFFF, -54, 215, "MiCasa_EXT", "Repetidor del pasillo" }, { OBS_T_WIFI, 0, 0x2C, 0xC0, 11, SEC_WPA2_WPA3, 0, 0xFFFF, -56, 95, "Despacho", 0 },
    /* SOMA_1070_OBS_ESFERA: es un piso: la tele del vecino de arriba y el altavoz del de abajo, casi en la vertical */
    { OBS_T_BT_LE, 0, 0x8C, 0x21, 0, 0, 0x140, 0x00C4, -75, 300, "[LG] webOS TV", 0 }, { OBS_T_BT_LE, 0, 0xA6, 0x22, 0, 0, 0x841, 0x0057, -74, 150, "JBL Flip 6", 0 },
};
/* a que altura esta cada uno respecto a la del equipo (mm): los de los vecinos, una planta mas arriba o mas abajo */
static int32_t demo_z(int k) { return k == 2 || k == 17 ? 3000 : k == 3 || k == 18 ? -2800 : k == 5 ? 3000 : 0; }
#define NDM ((int)(sizeof DM / sizeof DM[0]))
static uint64_t g_dm_t[NDM], g_dm_mov; static int16_t g_dm_i[NDM];   /* SOMA_1074_OBS_FOCO: que emisor es cada uno de los inventados */
static void demo_id(int k, uint8_t id[6]) { const struct dm *d = &DM[k]; id[0] = d->id0; id[1] = 0x27; id[2] = 0x4A; id[3] = d->tipo == OBS_T_WIFI ? d->id0 : d->id5; id[4] = 0x33; id[5] = d->id5; }
static void demo_diario(void)                    /* algo que ver en el diario desde el principio: la manana de una casa inventada */
{
    static const struct { int16_t hace_min; uint8_t ev; int8_t k; } L[] = { { 600, OBS_EV_EMPIEZA, -1 }, { 599, OBS_EV_APARECE, 0 }, { 599, OBS_EV_APARECE, 8 }, { 598, OBS_EV_APARECE, 9 }, { 597, OBS_EV_APARECE, 6 },
        { 500, OBS_EV_DESAPARECE, 9 }, { 460, OBS_EV_VUELVE, 9 }, { 380, OBS_EV_DESAPARECE, 6 }, { 340, OBS_EV_APARECE, 7 }, { 125, OBS_EV_VUELVE, 6 }, { 60, OBS_EV_DESAPARECE, 7 }, { 12, OBS_EV_PARA, -1 } };
    for (uint32_t i = 0; i < sizeof L / sizeof L[0]; i++) {
        struct obs_apunte a; cero(&a, sizeof a); a.utc_seg = hora_utc_seg() - L[i].hace_min * 60 - (int64_t)i; a.ev = L[i].ev;
        if (L[i].k >= 0) { const struct dm *d = &DM[L[i].k]; a.tipo = d->tipo; demo_id(L[i].k, a.id); if (d->eti) (void)obs_ag_pon(AG_DEMO, d->tipo, a.id, d->eti); }
        apunta(&a);
    }
}
/* SOMA_1068_OBS_METADATOS: lo que dirian de si mismos los emisores de la casa inventada */
static void demo_meta(int k, int i, uint64_t now)
{
    static const struct { uint16_t cli; uint8_t ocup, gen, flujos; uint16_t ancho; uint32_t dias; int16_t ppm10; const char *modelo; } W[6] = {
        { 7, 87, 6, 2, 20, 12, 34, "RF-600" }, { 3, 31, 6, 2, 80, 12, 34, "RF-600" }, { 2, 140, 4, 2, 20, 203, -118, 0 }, { 11, 156, 5, 3, 40, 41, 76, 0 }, { 0xFFFF, 0, 4, 1, 20, 0, -12, 0 }, { 0xFFFF, 0, 6, 4, 160, 5, 203, 0 } };
    struct meta *g = &g_meta[i];
    if (DM[k].tipo == OBS_T_WIFI && k >= 6) k = 4;                      /* los puntos de acceso anadidos despues: sin nada especial que decir */
    if (DM[k].tipo == OBS_T_WIFI) {
        struct obs_wmeta w; cero(&w, sizeof w); uint64_t us = (now - g_desde) * 1000u;
        w.clientes = W[k].cli; w.hay_carga = W[k].cli != 0xFFFF; w.ocup = W[k].ocup; w.gen = W[k].gen; w.flujos = W[k].flujos; w.ancho = W[k].ancho; w.intervalo = 100;
        if (k != 4) { w.pais[0] = 'E'; w.pais[1] = 'S'; }
        if (W[k].modelo) { scpy(w.modelo, W[k].modelo, sizeof w.modelo); scpy(w.fab, "Fibra Hogar", sizeof w.fab); }
        w.tsf = (uint64_t)W[k].dias * 86400000000u + 7260000000u + us + (uint64_t)((int64_t)us * W[k].ppm10 / 10000000); w.gp2 = (uint32_t)(now * 1000u);
        meta_wifi(i, &w, now);
        return;
    }
    struct obs_bmeta *b = &g->b; if (!g->hay_b) obs_bmeta_inicia(b);
    g->hay_b = 1; b->banderas = 0x06;
    switch (k) {
    case 6: obs_bmeta_serv(b, 0x180D); b->bat = 62; b->s_hay = OBS_S_BAT; b->s_de = OBS_SF_BATERIA; b->ritmo_ms = 1022; break;
    case 7: b->banderas = 0x1A; b->fastpair = 0x0A51C2; obs_bmeta_serv(b, 0xFE2C); b->ritmo_ms = 180; break;
    case 8: b->banderas = 0x1A; b->ritmo_ms = 100; break;
    case 9: obs_bmeta_serv(b, 0xFD84); b->ritmo_ms = 2000; break;
    case 10: obs_bmeta_serv(b, 0xFCD2); b->s_hay = OBS_S_TEMP | OBS_S_HUM | OBS_S_BAT; b->s_de = OBS_SF_BTHOME; b->bat = 85; b->hum_c = 4800;
             b->temp_c = (int16_t)(2140 + 60 * obs_seno((int)((now - g_desde) / 500 % 360)) / 1000); b->ritmo_ms = 5000; break;
    case 11: case 14: b->cat = OBS_K_APPLE; b->ritmo_ms = 290; break;
    case 12: b->cat = OBS_K_CASCOS; b->ritmo_ms = 180; break;
    case 13: b->cat = OBS_K_PC; b->ritmo_ms = 100; break;
    default: break;
    }
}
static void fuente_demo(uint64_t now)
{
    uint64_t s = (now - g_desde) / 1000;
    for (int k = 0; k < NDM; k++) {
        const struct dm *d = &DM[k];
        if (now - g_dm_t[k] < (d->tipo == OBS_T_WIFI ? (g_foco_nc && g_dm_i[k] >= 0 && en_foco((uint32_t)g_dm_i[k]) ? 300u : 2500u) : 700u)) continue;   /* SOMA_1074_OBS_FOCO: lo enfocado, varias veces por segundo */
        g_dm_t[k] = now;
        int db = d->db + azar(5) - 2;
        if (k == 6) db += (int)(12 * obs_seno((int)(s * 4 % 360)) / 1000);            /* Ana va y viene */
        if (k == 9 && s % 260 > 90 && s % 260 < 190) continue;                        /* Marcos sale y vuelve */
        if (O->giro.activo) { int a = 45 * O->giro.sector - d->rumbo; db += 5 * obs_seno(a + 90) / 1000; }
        if (g_act && d->dir != OBS_D_ROTATORIA) {                       /* SOMA_1072_OBS_MOVIMIENTO: alguien inventado: 80 s nadie, 80 hacia un lado y 80 hacia otro (un router se oye cada 2,5 s: hace falta tiempo) */
            uint64_t f = s % 240; int rb = f < 80 ? -1 : f < 160 ? 95 : 215; int64_t R = f < 160 ? 2500 : 2000;
            if (rb >= 0) {
                int64_t d0 = obs_distancia_mm(d->db * 256, (d->tipo == OBS_T_WIFI ? -38 : -59) * 256, O->conf.n_q8), c = obs_seno(d->rumbo - rb + 90);
                int64_t ex = R + raiz_u((uint64_t)(R * R + d0 * d0 - 2 * R * d0 * c / 1000)) - d0;
                if (ex < 300) db += azar(11) - 5;
            }
        }
        if (g_dm_x || g_dm_y || g_dm_z) {                                /* SOMA_1066_OBS_RECORRIDO: desde otro punto se oye mas o menos fuerte, segun lo que se acerca */
            uint32_t d0 = obs_distancia_mm(d->db * 256, (d->tipo == OBS_T_WIFI ? -38 : -59) * 256, O->conf.n_q8);
            int64_t ez = demo_z(k), h0 = (int64_t)d0 * d0 > ez * ez + 90000 ? (int64_t)raiz_u((uint64_t)((int64_t)d0 * d0 - ez * ez)) : 300;   /* SOMA_1070_OBS_ESFERA: d0 es la distancia en el espacio; en planta queda mas cerca */
            int64_t ex = h0 * obs_seno(d->rumbo) / 1000 - g_dm_x, ey = h0 * obs_seno(d->rumbo + 90) / 1000 - g_dm_y;   /* SOMA_1069_OBS_POSICION: donde esta de verdad el equipo inventado */
            ez -= g_dm_z;
            uint64_t q = (uint64_t)(ex * ex + ey * ey + ez * ez), r = 0, b = (uint64_t)1 << 62; while (b > q) b >>= 2;
            while (b) { if (q >= r + b) { q -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; }
            db += (obs_perdida_q8(d0, O->conf.n_q8) - obs_perdida_q8(r < 300 ? 300 : (uint32_t)r, O->conf.n_q8)) / 256;
            if (db > 0) db = 0;
            if (db < -110) continue;
        }
        struct obs_medida m; cero(&m, sizeof m);
        m.t_ms = now; m.tipo = d->tipo; m.dir = d->dir; demo_id(k, m.id);
        m.rssi = (int8_t)db; m.rssi2 = OBS_SIN_DATO; m.tx = OBS_TX_NO; m.fab = d->fab; m.mhz = obs_canal_a_mhz(d->canal); m.extra = d->tipo == OBS_T_WIFI ? (uint16_t)(d->seg + 1) : d->apar;
        scpy(m.nombre, d->nombre, sizeof m.nombre);
        if (d->tipo == OBS_T_WIFI && k < 2) m.tx = 23;                  /* el router de casa dice su potencia */
        por_nombre(&m);
        int i = entra(&m, d->tipo == OBS_T_BT_LE && d->nombre[0] ? 4 : 0, d->canal);   /* los que dicen su nombre, ademas, dejan que se les pregunte */
        g_dm_i[k] = (int16_t)i;
        if (i >= 0) demo_meta(k, i, now);
        if (d->eti && !obs_ag_busca(AG_DEMO, d->tipo, m.id)) (void)obs_ag_pon(AG_DEMO, d->tipo, m.id, d->eti);
    }
    for (; g_dm_mov < now; g_dm_mov += 100) {
        uint64_t q = (g_dm_mov - g_desde) / 100 % 900;
        obs_mov_mide(&g_mov, g_dm_mov, -47 + azar(3) - 1 + (q > 500 && q < 640 ? (int)(6 * obs_seno((int)(q * 26 % 360)) / 1000) : 0));
    }
}

/* ---------------------------------------------------------------- SOMA_1069_OBS_POSICION: donde esta el equipo
 * Los emisores situados que no se mueven (los routers; cualquier otro si la persona lo dice) son las anclas. Cada segundo, con lo
 * fuerte que se oye cada una, obs_pos_paso dice donde esta el equipo. Cuando lleva un rato quieto en un sitio, ese sitio pasa a ser
 * un punto de medida mas: con tres o mas se situan solos los demas emisores (obs_situa_resto), sin que nadie escriba donde esta. */
static struct obs_lugar_pos *lp(void) { return &LP[g_plano_de >= 0 ? g_plano_de : g_lugar >= 0 ? g_lugar : LP_SESION]; }
static void lp_guarda(int k)
{
    if (g_demo || k < 0 || k >= OBS_NESC) return;
    char r[64]; ruta_pos(k, r); uint32_t cap = 16384; char *b = (char *)kmalloc(cap); if (!b) return;
    uint32_t n = obs_lugar_pos_guarda(&LP[k], b, cap);
    if (n) escribe_luego(r, b, n, 0); else escribe_luego(r, 0, 0, 1);
    kfree(b);
}
static int lp_cual(void) { return g_plano_de >= 0 ? g_plano_de : g_lugar; }   /* -1 = lo de ahora no es de ningun lugar guardado */
/* lo que no se mueve: los routers y, de los Bluetooth de direccion fija, las teles, las impresoras y los altavoces */
static int ancla_defecto(const struct obs_emisor *e, uint32_t i)
{
    int c = clase_emisor(e, i, obs_ag_busca(agenda(), e->tipo, e->id));
    if (e->tipo == OBS_T_WIFI) return e->dir != OBS_D_ROTATORIA && c == OC_ROUTER;
    return (e->dir == OBS_D_PUBLICA || e->dir == OBS_D_ALEATORIA_FIJA) && (c == OC_TV || c == OC_IMPRESORA || c == OC_ALTAVOZ);
}
/* la intensidad a 1 m de cada ancla se guarda con el lugar: sale del recorrido y hace falta para situarse otro dia */
static void anclas_anota(int k)
{
    if (k < 0 || k >= OBS_NESC) return;
    for (uint32_t i = 0; i < O->n; i++) {
        const struct obs_emisor *e = &O->e[i]; if (e->estado == OBS_E_LIBRE || !e->pos_ok || !e->calibrado) continue;
        struct obs_ancla_g *c = obs_ancla_g_de(&LP[k], e->tipo, e->id, 0);
        if (!c && ancla_defecto(e, i)) c = obs_ancla_g_de(&LP[k], e->tipo, e->id, 1);
        if (c) c->p0_q8 = e->p0_q8;
    }
    LP[k].nz = 0;                                                        /* SOMA_1070_OBS_ESFERA: y la altura de cada uno */
    for (uint32_t i = 0; i < O->n; i++) {
        const struct obs_emisor *e = &O->e[i]; if (e->estado == OBS_E_LIBRE || !e->pos_ok || !e->pos_z_ok) continue;
        struct obs_alto_g *z = obs_alto_g_de(&LP[k], e->tipo, e->id, 1); if (z) { z->z = e->pos_z; z->ok = e->pos_z_ok; }
    }
    lp_guarda(k);
}
/* al poner el plano de un lugar: cada ancla, con su intensidad a 1 m. Si no se guardo, sale de lo que alli se oia y de su distancia */
static void anclas_p0(int k)
{
    for (uint32_t i = 0; i < O->n; i++) {
        struct obs_emisor *e = &O->e[i]; if (e->estado == OBS_E_LIBRE || !e->pos_ok) continue;
        { const struct obs_alto_g *z = obs_alto_g_de(&LP[k], e->tipo, e->id, 0); if (z) { e->pos_z = z->z; e->pos_z_ok = z->ok; } }   /* SOMA_1070_OBS_ESFERA */
        if (e->calibrado == 1) continue;
        const struct obs_ancla_g *c = obs_ancla_g_de(&LP[k], e->tipo, e->id, 0);
        if (c && c->p0_q8) { e->p0_q8 = c->p0_q8; e->calibrado = 2; continue; }
        for (uint32_t j = 0; j < ES[k].n && j < OBS_ESC_MAX; j++) {
            const struct obs_esc_e *x = &ES[k].e[j]; int ig = x->tipo == e->tipo && x->situado && x->veces; for (int b = 0; b < 6; b++) if (x->id[b] != e->id[b]) ig = 0;
            if (!ig) continue;
            uint32_t d = raiz_u((uint64_t)((int64_t)x->x_mm * x->x_mm + (int64_t)x->y_mm * x->y_mm)); if (d < 300) d = 300;
            e->p0_q8 = x->med_q4 * 16 + obs_perdida_q8(d, O->conf.n_q8); e->calibrado = 2; break;
        }
    }
}
/* SOMA_1070_OBS_ESFERA: cuando se sabe cuanto sube o baja pero no hacia donde, lo decide el edificio: en un bajo no hay nadie debajo, ni en un
 * atico nadie encima. Solo si la altura es de otro piso (dentro del propio no hay duda que resolver) */
static void piso_dicho(int64_t *dz, uint8_t *zok)
{
    int64_t a = *dz < 0 ? -*dz : *dz; if (*zok != 1 || a < g_p_alto / 2) return;
    if (g_p_arriba && !g_p_abajo) { *dz = a; *zok = 2; } else if (g_p_abajo && !g_p_arriba) { *dz = -a; *zok = 2; }
}
/* SOMA_1070_OBS_ESFERA: en que planta esta un emisor: lo que diga la persona; si no, lo que salio del recorrido */
static int planta_de(const struct obs_emisor *e, const struct obs_ancla_g *c)
{
    if (c && c->planta) return c->planta;
    return e->pos_z_ok == 2 ? (e->pos_z > g_p_alto / 2 ? 1 : e->pos_z < -g_p_alto / 2 ? -1 : 0) : 0;
}
/* SOMA_1072_OBS_MOVIMIENTO: cada segundo: donde esta cada senal fija, la rejilla que las cubre, el mapa, y si se da por cierto que algo se mueve */
static int32_t g_act_x0, g_act_y0, g_act_celda; static int g_act_mejor;
static int act_antes(uint64_t now)              /* SOMA_1075_OBS_HILOS: lo de antes del mapa (devuelve 1 si hay que calcularlo) */
{
    (void)now; if (!g_act || !AC || !AM) return 0;
    int32_t qx = g_yo == 2 ? g_yo_x : O->puntos[O->punto].x_mm, qy = g_yo == 2 ? g_yo_y : O->puntos[O->punto].y_mm; int64_t mx = qx - g_act_x, my = qy - g_act_y;
    if (g_rec || O->giro.activo || mx * mx + my * my > 3000ll * 3000) {   /* el equipo se esta moviendo, o ya esta en otro sitio: el reposo de antes no vale */
        obs_act_olvida(AC); g_act_x = qx; g_act_y = qy; g_act_activo = g_act_seg = g_act_calma = 0; AM->p_mil = 0; AM->enlaces = AM->alterados = AM->junto = 0; AM->smax_q6 = 0; for (int c = 0; c < OBS_ACT_G * OBS_ACT_G; c++) AM->S[c] = 0;
        return 0;
    }
    int32_t x0 = g_act_x, x1 = g_act_x, y0 = g_act_y, y1 = g_act_y; int mejor = -1;
    for (int k = 0; k < OBS_ACT_ENLACES; k++) {
        struct obs_act_enlace *l = &AC->e[k]; if (!l->usado) continue;
        if (l->emisor >= O->n || !act_fijo(l->emisor)) { l->usado = 0; continue; }
        const struct obs_emisor *e = &O->e[l->emisor]; int64_t dx = (int64_t)e->pos_x - g_act_x, dy = (int64_t)e->pos_y - g_act_y;
        l->situado = e->pos_ok && dx * dx + dy * dy < 25000ll * 25000 && dx * dx + dy * dy > 800ll * 800; l->x = e->pos_x; l->y = e->pos_y;
        if (!l->situado) continue;
        x0 = l->x < x0 ? l->x : x0; x1 = l->x > x1 ? l->x : x1; y0 = l->y < y0 ? l->y : y0; y1 = l->y > y1 ? l->y : y1;
        if (mejor < 0 || l->llr_q8 > AC->e[mejor].llr_q8) mejor = k;
    }
    x0 -= 1500; y0 -= 1500; x1 += 1500; y1 += 1500;
    int fino = 0;                                                       /* SOMA_1074_OBS_FOCO: con una habitacion o una zona enfocada, la rejilla cubre solo eso (celdas de 10 cm si cabe) */
    if (g_foco == 2 && (uint32_t)g_foco_a < PL[pl_cual()].n) { const struct obs_hab *h = &PL[pl_cual()].h[g_foco_a]; x0 = x1 = h->x[0]; y0 = y1 = h->y[0]; for (int k = 1; k < h->n; k++) { x0 = h->x[k] < x0 ? h->x[k] : x0; x1 = h->x[k] > x1 ? h->x[k] : x1; y0 = h->y[k] < y0 ? h->y[k] : y0; y1 = h->y[k] > y1 ? h->y[k] : y1; } x0 -= 300; y0 -= 300; x1 += 300; y1 += 300; fino = 1; }
    else if (g_foco == 4) { x0 = g_foco_x - g_foco_r; x1 = g_foco_x + g_foco_r; y0 = g_foco_y - g_foco_r; y1 = g_foco_y + g_foco_r; fino = 1; }
    int32_t lado = x1 - x0 > y1 - y0 ? x1 - x0 : y1 - y0, celda = (lado / OBS_ACT_G + 49) / 50 * 50; if (celda < (fino ? 100 : 200)) celda = fino ? 100 : 200;
    g_act_x0 = (x0 + x1) / 2 - celda * OBS_ACT_G / 2; g_act_y0 = (y0 + y1) / 2 - celda * OBS_ACT_G / 2; g_act_celda = celda; g_act_mejor = mejor;
    return 1;
}
static void act_despues(uint64_t now)           /* con el mapa ya en AM: si se da por cierto que algo se mueve, y el apunte */
{
    int mejor = g_act_mejor;
    if (AM->p_mil >= 800) {
        g_act_calma = 0;
        if (++g_act_seg >= 2 && !g_act_activo) {
            g_act_activo = 1;
            if (mejor >= 0 && now - g_act_apunte > 60000) {             /* al diario, una vez por minuto como mucho: hacia que emisor se movio algo */
                const struct obs_emisor *e = &O->e[AC->e[mejor].emisor]; struct obs_apunte a; cero(&a, sizeof a); a.utc_seg = hora_utc_seg(); a.ev = OBS_EV_MOVIMIENTO; a.tipo = e->tipo;
                for (int k = 0; k < 6; k++) a.id[k] = e->id[k];
                a.valor_q8 = AM->p_mil * 256 / 1000; apunta(&a); diario_guarda(); g_act_apunte = now;
            }
        }
    } else { g_act_seg = 0; if (g_act_activo && AM->p_mil < 300 && ++g_act_calma >= 8) g_act_activo = 0; }
}
static int g_resitua; static uint32_t g_resitua_ep;               /* SOMA_1075_OBS_HILOS: toca situar el resto de emisores; y el margen de los puntos */
static void yo_olvida(void) { g_yo = 0; g_tr_n = 0; g_quieto = 0; g_pt_nuevo = 0; g_nan = 0; cero(g_auto, sizeof g_auto); cero(g_pt_err, sizeof g_pt_err); if (PO) { struct obs_pos_conf c; obs_pos_conf_defecto(&c); obs_pos_inicia(PO, &c); } if (O) O->sin_punto = 0; }
/* las anclas de ahora (lo que cada una traia de antes, su prueba de encaje, se conserva) */
static void anclas_monta(uint64_t now)
{
    struct obs_ancla *ant = TS->ant; uint16_t *ai = TS->ai; uint32_t na = g_nan;
    for (uint32_t k = 0; k < na; k++) { ant[k] = g_an[k]; ai[k] = g_an_i[k]; }
    struct obs_lugar_pos *L = lp(); g_nan = 0;
    for (uint32_t i = 0; i < O->n; i++) {
        struct obs_emisor *e = &O->e[i]; e->ancla = 0; if (e->estado == OBS_E_LIBRE || !e->pos_ok || g_auto[i]) continue;
        const struct obs_ancla_g *c = obs_ancla_g_de(L, e->tipo, e->id, 0);
        if (!(c ? c->usar : ancla_defecto(e, i))) continue;
        e->ancla = 1; if (g_nan >= OBS_POS_ANCLAS) continue;
        struct obs_ancla *a = &g_an[g_nan]; cero(a, sizeof *a);
        for (uint32_t k = 0; k < na; k++) if (ai[k] == i && ant[k].tipo == e->tipo) { int ig = 1; for (int b = 0; b < 6; b++) if (ant[k].id[b] != e->id[b]) ig = 0; if (ig) *a = ant[k]; }
        a->tipo = e->tipo; for (int b = 0; b < 6; b++) a->id[b] = e->id[b];
        a->x = e->pos_x; a->y = e->pos_y; a->planta = (int8_t)planta_de(e, c); a->p0_q8 = e->p0_q8; a->rssi_q8 = e->rssi_q8; a->err_mm = e->pos_err_mm / 2;   /* su margen es lo mas que puede fallar: la mitad, como desviacion tipica */
        a->oida = e->estado == OBS_E_PRESENTE && (now < e->ultima_ms || now - e->ultima_ms < 20000);
        g_an_i[g_nan++] = (uint16_t)i;
    }
}
static int fijo_para_huella(const struct obs_emisor *e, uint32_t i)
{
    if (e->estado != OBS_E_PRESENTE) return 0;
    if (e->tipo == OBS_T_WIFI) return e->dir != OBS_D_ROTATORIA && clase_emisor(e, i, obs_ag_busca(agenda(), e->tipo, e->id)) == OC_ROUTER;
    if (e->dir != OBS_D_PUBLICA && e->dir != OBS_D_ALEATORIA_FIJA) return 0;
    int c = clase_emisor(e, i, obs_ag_busca(agenda(), e->tipo, e->id));
    return c == OC_TV || c == OC_IMPRESORA || c == OC_ALTAVOZ || c == OC_CASA || c == OC_BALIZA;
}
/* como se oye todo lo que no se mueve desde aqui: los 24 mas fuertes */
static void huella_ahora(struct obs_huella *h)
{
    cero(h, sizeof *h);
    for (uint32_t i = 0; i < O->n; i++) {
        const struct obs_emisor *e = &O->e[i]; if (!fijo_para_huella(e, i)) continue;
        int16_t v = (int16_t)(e->rssi_q8 / 16); uint32_t k = h->n;
        if (k == OBS_SITIO_E) { if (v <= h->e[k - 1].med_q4) continue; k--; } else h->n++;
        while (k > 0 && h->e[k - 1].med_q4 < v) { h->e[k] = h->e[k - 1]; k--; }
        h->e[k].tipo = e->tipo; for (int b = 0; b < 6; b++) h->e[k].id[b] = e->id[b];
        h->e[k].med_q4 = v;
    }
}
/* situar en el mapa: solo se mandan redes Wi-Fi fijas, con nombre, y que no hayan pedido quedarse fuera (las que acaban en _nomap) */
static int vale_geo(const struct obs_emisor *e)
{
    if (e->estado != OBS_E_PRESENTE || e->tipo != OBS_T_WIFI || e->dir != OBS_D_PUBLICA || !e->nombre[0]) return 0;
    uint32_t n = slen(e->nombre); static const char F[] = "_nomap";
    if (n >= 6) { int ig = 1; for (int k = 0; k < 6; k++) if (e->nombre[n - 6 + k] != F[k]) ig = 0; if (ig) return 0; }
    return 1;
}
/* SOMA_1075_OBS_HILOS: la posicion va en tres trozos. Lo de antes de la cuenta larga (devuelve 1 si hay que hacerla)... */
static int posiciona_antes(uint64_t now)
{
    g_sitio = -1;                                                        /* en que sitio con nombre del lugar se esta */
    if (g_lugar >= 0 && LP[g_lugar].s.n) {
        struct obs_huella h; int mil = 0; int32_t rms = 0; huella_ahora(&h);
        int r = obs_sitio_reconoce(&LP[g_lugar].s, &h, 5 * 256, &mil, &rms);
        if (r >= 0 && mil >= 600) { g_sitio = r; g_sitio_mil = mil; g_sitio_rms = rms; }
    }
    anclas_monta(now);
    if (!g_situarme || g_rec || O->giro.activo || !g_nan) { g_yo = 0; g_tr_n = 0; g_quieto = 0; O->sin_punto = 0; return 0; }
    PO->conf.n_q8 = O->conf.n_q8; PO->conf.plantas = (uint8_t)(g_plantas != 0); PO->conf.alto_mm = g_p_alto;
    return 1;
}
/* ... y lo de despues, con lo que salio (bien = se pudo situar) */
static void posiciona_despues(uint64_t now, int bien)
{
    if (!bien) { g_yo = 1; g_tr_n = 0; g_quieto = 0; O->sin_punto = 1; return; }
    g_yo = 2; g_yo_x = PO->x; g_yo_y = PO->y;
    g_tr_x[g_tr_n % 12] = PO->x; g_tr_y[g_tr_n % 12] = PO->y; g_tr_n++;
    int quieto = g_tr_n >= 12 && PO->pasos >= 8 && PO->r68 <= 5000;       /* 12 segundos sin moverse mas de 80 cm, y sabiendo donde */
    for (int k = 0; k < 12 && quieto; k++) { int64_t dx = g_tr_x[k] - PO->x, dy = g_tr_y[k] - PO->y; if (dx * dx + dy * dy > 800 * 800) quieto = 0; }
    g_quieto = quieto;
    if (quieto) {                                                         /* este sitio es un punto de medida mas (cada metro, para que al volver sea el mismo) */
        int32_t px = (PO->x + (PO->x < 0 ? -500 : 500)) / 1000 * 1000, py = (PO->y + (PO->y < 0 ? -500 : 500)) / 1000 * 1000; uint8_t n0 = O->n_puntos;
        int k = obs_punto_pon(O, px, py, 0, "");
        O->sin_punto = k < 0;
        if (k >= 0 && O->n_puntos > n0) { g_pt_err[k] = PO->r68; g_pt_nuevo = 1; }
    } else O->sin_punto = 1;
    if ((g_pt_nuevo || now - g_situa_t >= 60000) && now - g_situa_t >= 20000 && O->n_puntos >= 3 && obs_puntos_valen(O)) {
        uint64_t e2 = 0; uint32_t ne = 0; for (int k = 0; k < O->n_puntos; k++) if (g_pt_err[k]) { e2 += (uint64_t)g_pt_err[k] * g_pt_err[k]; ne++; }
        uint32_t ep = ne ? raiz_u(e2 / ne) : PO->r68;                    /* lo que se falla, de media, al decir donde estaba cada punto */
        g_situa_t = now; g_pt_nuevo = 0; g_resitua_ep = ep; g_resitua = 1;   /* SOMA_1075_OBS_HILOS: situar el resto es largo: lo hace resitua(), fuera del cerrojo */
    }
}
static void resitua_antes(void)
{
    int32_t *xa = TS->xa, *ya = TS->ya; uint8_t *oa = TS->oa;
    for (uint32_t i = 0; i < O->n; i++) { struct obs_emisor *e = &O->e[i]; xa[i] = e->pos_x; ya[i] = e->pos_y; oa[i] = e->pos_ok; if (e->pos_ok && !g_auto[i]) e->ancla = 1; }   /* lo situado a mano o por el plano no se toca */
}
static void resitua_despues(void)
{
    int32_t *xa = TS->xa, *ya = TS->ya; uint8_t *oa = TS->oa; uint32_t ep = g_resitua_ep;
    {
        for (uint32_t i = 0; i < O->n; i++) {
            struct obs_emisor *e = &O->e[i]; if (e->ancla || !e->pos_ok || (oa[i] && xa[i] == e->pos_x && ya[i] == e->pos_y)) continue;
            g_auto[i] = 1; e->pos_err_mm = raiz_u((uint64_t)e->pos_err_mm * e->pos_err_mm + (uint64_t)ep * ep);   /* su margen, mas el de los puntos */
        }
    }
}

/* ---------------------------------------------------------------- el hilo */
/* SOMA_1067_OBS_LUGARES: cada segundo: a que lugar guardado se parece esto; si se esta en uno, se va aprendiendo lo normal alli (una vez por
 * minuto) y, si tiene plano y no hay otro puesto, se pone el suyo. Al salir del lugar, su plano se quita. Con el cerrojo cogido */
static void esc_guarda(int k)
{
    if (g_demo || !ES[k].utc_seg) return;
    uint32_t cap = ES[k].n * 170 + 200; char *b = (char *)kmalloc(cap), r[64]; ruta_esc(k, r);
    if (b) { uint32_t n = obs_escena_guarda(&ES[k], b, cap); if (n) escribe_luego(r, b, n, 0); kfree(b); }
    g_esc_sucio[k] = 0;
}
static void plano_quita(void) { for (uint32_t i = 0; i < O->n; i++) { O->e[i].pos_ok = 0; O->e[i].pos_z = 0; O->e[i].pos_z_ok = 0; } g_plano_de = -1; obs_puntos_limpia(O); yo_olvida(); }
/* SOMA_1069_OBS_POSICION: el plano de un lugar: sus emisores, donde estaban; el origen, donde estaba el equipo al guardarlo */
static uint32_t plano_pon(int k) { plano_quita(); uint32_t n = obs_escena_plano(O, &ES[k]); if (n) { g_plano_de = k; anclas_p0(k); } return n; }
static void lugares(uint64_t now)
{
    struct obs_cambio c[64];
    int lugar = -1, pct = 0, cambios = 0;
    if (O->ahora_ms - O->t0_ms > 15000) for (int k = 0; k < OBS_NESC; k++) {
        int p = 0; if (!ES[k].utc_seg || ES[k].n < 2) continue;
        uint32_t n = obs_escena_compara(O, &ES[k], c, 64, &p); if (p >= 70 && p > pct) { pct = p; lugar = k; cambios = (int)n; }
    }
    g_lugar = lugar; g_lugar_pct = pct; g_lugar_cambios = cambios;
    if (lugar >= 0) g_fuera_t = now;
    if (g_plano_de >= 0 && g_plano_de != lugar && now - g_fuera_t > 30000) plano_quita();
    if (lugar < 0 || g_rec || O->giro.activo) return;
    if (g_plano_de < 0) { int hay = 0; for (uint32_t i = 0; i < O->n; i++) if (O->e[i].pos_ok) hay = 1; if (!hay) (void)plano_pon(lugar); }
    if (pct >= 80 && now - g_aprende_t >= 60000) { g_aprende_t = now; obs_escena_aprende(O, &ES[lugar]); g_esc_sucio[lugar] = 1; }
    if (now - g_esc_t >= 600000) { g_esc_t = now; for (int k = 0; k < OBS_NESC; k++) if (g_esc_sucio[k]) esc_guarda(k); }
}
static void avisos_del_nucleo(void)
{
    struct obs_evento ev; int64_t utc = hora_utc_seg(); uint64_t now = timer_get_uptime_ms();
    while (obs_evento_saca(O, &ev)) {
        struct obs_apunte a;
        if (ev.tipo == OBS_EV_SE_ACERCA || ev.tipo == OBS_EV_SE_ALEJA) continue;          /* se ve en el radar; en el diario seria ruido */
        if (!obs_apunte_de(O, &ev, utc - (int64_t)(now > ev.t_ms ? (now - ev.t_ms) / 1000 : 0), &a)) continue;
        const struct obs_emisor *e = &O->e[ev.emisor]; int con = 0; char t[OBS_ETIQUETA]; titulo(e, ev.emisor, t, sizeof t, &con);
        if (e->dir == OBS_D_ROTATORIA && e->tipo != OBS_T_WIFI && !con) continue;          /* un anonimo que cambia de direccion no dice nada */
        apunta(&a);
        if (con && g_avisar && !g_demo && now - g_desde > 60000) {
            char m[OBS_ETIQUETA + 40]; scpy(m, t, sizeof m); uint32_t n = slen(m);
            scpy(m + n, ev.tipo == OBS_EV_DESAPARECE ? " ha salido de la zona" : ev.tipo == OBS_EV_VUELVE ? " ha vuelto" : " est\303\241 en la zona", sizeof m - n);
            clip_toast_ms(m, 5000);
        }
    }
}
static int giro_pct(uint64_t now, uint32_t ms, uint32_t veces, uint32_t tope, int *listo)                            /* cuanto falta en esta orientacion: tiempo y, con Wi-Fi, un barrido entero */
{
    uint32_t q = (uint32_t)((now - g_giro_t) * 100 / ms); if (q > 100) q = 100;
#ifdef __x86_64__
    if (!g_demo) {
        struct obs_wifi_estado es; iwl_obs_estado(&es);
        if (es.lista && (!es.asociada || es.con_red) && now - g_giro_t < tope) {            /* el barrido que ya iba empezado no vale: hacen falta dos fines */
            uint32_t h = es.barridos - g_giro_b0, d = es.dura_ms ? es.dura_ms : 5000, p = h >= veces ? 100 : (uint32_t)((now - g_giro_t) * 95 / (veces * d + 2000)); if (p > 95 && h < veces) p = 95;
            if (p < q) q = p;
        }
    }
#endif
    *listo = q >= 100;
    return (int)q;
}
static uint32_t barridos(void)
{
#ifdef __x86_64__
    if (!g_demo) { struct obs_wifi_estado es; iwl_obs_estado(&es); return es.barridos; }
#endif
    return 0;
}
/* SOMA_1075_OBS_HILOS: una cuenta larga sobre una copia. Con el cerrojo se prepara y se copia; sin el, se calcula (cediendo la CPU); con el
 * otra vez, se da por buena si nadie de fuera cambio nada entre tanto. Sin memoria para la copia, se hace como antes, con el cerrojo */
static void paso_posicion(uint64_t now)
{
    lkr();
    if (!posiciona_antes(now)) { ulk(); return; }
    int bien; uint32_t gen = g_ajeno, n = g_nan;
    if (PO2 && AN2) {
        *PO2 = *PO; for (uint32_t k = 0; k < n; k++) AN2[k] = g_an[k];
        ulk(); bien = obs_pos_paso(PO2, AN2, n); lkr();
        if (g_ajeno != gen || g_nan != n) { g_descartes++; ulk(); return; }
        *PO = *PO2; for (uint32_t k = 0; k < n; k++) g_an[k] = AN2[k];
    } else bien = obs_pos_paso(PO, g_an, g_nan);
    posiciona_despues(now, bien);
    ulk();
}
static void paso_resitua(void)
{
    lkr();
    if (!g_resitua) { ulk(); return; }
    g_resitua = 0; resitua_antes(); uint32_t gen = g_ajeno;
    if (O2) {
        *O2 = *O;
        ulk(); (void)obs_situa_resto(O2); lkr();
        if (g_ajeno != gen) { g_descartes++; g_pt_nuevo = 1; ulk(); return; }   /* se intentara otra vez */
        *O = *O2;
    } else (void)obs_situa_resto(O);
    resitua_despues();
    ulk();
}
/* SOMA_1080_OBS_ARREGLOS: situar a todos al acabar el recorrido tarda medio segundo largo y se hacia con el cerrojo cogido, parando la
 * ventana. Ahora se hace como paso_resitua(), sobre una copia. Si alguien cambia algo cinco veces seguidas, se hace con el cerrojo */
static void paso_fin_recorrido(void)
{
    lkr();
    if (!g_fin_rec) { ulk(); return; }
    uint32_t gen = g_ajeno;
    if (O2 && g_fin_int < 5) {
        *O2 = *O;
        ulk(); (void)obs_situa(O2); lkr();
        if (!g_fin_rec) { ulk(); return; }                               /* se ha empezado otro, o se ha borrado todo */
        if (g_ajeno != gen) { g_fin_int++; g_descartes++; ulk(); return; }
        *O = *O2;
    } else (void)obs_situa(O);
    g_fin_rec = 0; g_rec_hecho = 1; g_rec_routers = g_rec_bt = 0;
    for (uint32_t i = 0; i < O->n; i++) if (O->e[i].estado != OBS_E_LIBRE && O->e[i].pos_ok) { if (O->e[i].tipo == OBS_T_WIFI) g_rec_routers++; else g_rec_bt++; }
    g_plano_de = -1; yo_olvida(); if (g_lugar >= 0) anclas_anota(g_lugar);
    g_ver++; ulk();
}
static void graba_paso(uint64_t now)            /* SOMA_1076_OBS_GRABADORA: cada segundo, donde cree el programa que esta el equipo y lo que dice del movimiento */
{
    if (!g_graba) return;
    { int64_t v[5] = { (int64_t)now, g_yo, g_yo_x, g_yo_y, g_yo == 2 ? PO->r68 : 0 }; obs_graba_linea(&GR, 'Y', v, 5); }
    if (g_act) { int64_t v[5] = { (int64_t)now, AM->p_mil, AM->mx, AM->my, AM->celda_mm }; obs_graba_linea(&GR, 'A', v, 5); }
    if (GR.llena) g_chk_toca |= 2;                                      /* no cabe mas: se cierra y se guarda */
}
/* la comprobacion del equipo: 30 s tal cual, 20 s con el foco en el router que mejor se oye (que no sea el propio) y 10 s otra vez sin el */
static struct { uint32_t w0, b0, w30, b30, f_i, f_n0, f_n30, f_n50, bar0, barf0, barf50, fallos0, perd0; int f_ok, foco_antes, f_canal, f_rssi; } CK;
static void chk_paso(uint64_t now)
{
    if (!g_chk) return;
    uint32_t s = (uint32_t)((now - g_chk_t0) / 1000); struct obs_wifi_estado es; cero(&es, sizeof es);
#ifdef __x86_64__
    if (!g_demo) iwl_obs_estado(&es);
#endif
    if (s >= 30 && !CK.w30) {
        CK.w30 = g_cnt_w - CK.w0 + 1; CK.b30 = g_cnt_b - CK.b0;
        if (CK.f_ok == 1 && O->e[CK.f_i].estado != OBS_E_LIBRE) { CK.f_n30 = O->e[CK.f_i].n_medidas; CK.foco_antes = g_foco; CK.barf0 = CK.barf50 = es.barridos_foco;
            if (!g_foco) { g_foco = 1; g_foco_a = (int)CK.f_i; cero(g_foco_cta, sizeof g_foco_cta); foco_paso(); } }
        else CK.f_ok = 0;
    }
    if (s >= 50 && CK.f_ok == 1) { CK.f_ok = 2; CK.f_n50 = O->e[CK.f_i].estado != OBS_E_LIBRE ? O->e[CK.f_i].n_medidas : CK.f_n30; CK.barf50 = es.barridos_foco; if (!CK.foco_antes && g_foco == 1 && g_foco_a == (int)CK.f_i) { g_foco = 0; foco_paso(); } }
    if (s >= OBS_CHK_SEG) g_chk_toca |= 1;
}
static void paso_actividad(uint64_t now)
{
    lkr(); foco_paso(); graba_paso(now); chk_paso(now);
    if (!act_antes(now)) { ulk(); return; }
    uint32_t gen = g_ajeno;
    if (AC2 && AM2) {
        *AC2 = *AC;
        ulk(); obs_act_mapa(AC2, now, g_act_x, g_act_y, g_act_x0, g_act_y0, g_act_celda, AM2); lkr();
        if (g_ajeno != gen || !g_act) { g_descartes++; ulk(); return; }
        *AM = *AM2; for (int k = 0; k < OBS_ACT_ENLACES; k++) { AC->e[k].llr_q8 = AC2->e[k].llr_q8; AC->e[k].nivel = AC2->e[k].nivel; AC->e[k].nv = AC2->e[k].nv; }   /* los enlaces callados dejan de opinar */
    } else obs_act_mapa(AC, now, g_act_x, g_act_y, g_act_x0, g_act_y0, g_act_celda, AM);
    act_despues(now);
    ulk();
}
/* guardar algo para llevarselo: en la unidad del usuario; si no la hay, en la raiz (sin "/usuario"). 1, 2 o -1 */
static int guarda_fuera(const char *ruta, const char *b, uint32_t n)
{
    if (vfs_write(ruta, b, n) == (int)n) return 1;
    return vfs_write(ruta + 8, b, n) == (int)n ? 2 : -1;               /* "/usuario" son 8 letras */
}
/* cerrar la grabacion y guardarla. Sin el cerrojo cogido (escribe en disco) */
static void graba_cierra(void)
{
    char *b = 0; uint32_t n = 0;
    lk(); if (g_graba) { graba_emisores(); obs_graba_nota(&GR, GR.llena ? "fin: no cabia mas" : "fin"); b = GR.b; n = GR.n; g_graba = 0; GR.b = 0; g_ver++; } ulk();
    if (!b) return;
    g_graba_fin = guarda_fuera(OBS_F_GRABA, b, n); kfree(b); g_ver++;
}
static uint32_t cat_num(char *o, uint32_t n, uint32_t cap, uint64_t v); static uint32_t cat_txt(char *o, uint32_t n, uint32_t cap, const char *t);
static uint32_t cat_d1(char *o, uint32_t n, uint32_t cap, uint64_t x10) { n = cat_num(o, n, cap, x10 / 10); n = cat_txt(o, n, cap, ","); return cat_num(o, n, cap, x10 % 10); }
/* el informe de la comprobacion: lo que se midio en ese minuto y como esta todo. Sin el cerrojo: usa lo mismo que la ventana */
static void chk_informe(void)
{
    uint32_t cap = 9000, n = 0; char *o = (char *)kmalloc(cap); struct obs_resumen r; struct obs_wifi_estado es; cero(&es, sizeof es);
    if (!o) { g_chk = 0; g_chk_fin = -1; return; }
#ifdef __x86_64__
    if (!g_demo) iwl_obs_estado(&es);
#endif
    obs_srv_resumen(&r); o[0] = 0;
    n = cat_txt(o, n, cap, "SOMA Observatorio: comprobacion del equipo\n"); if (g_demo) n = cat_txt(o, n, cap, "ATENCION: hecha con la demostracion, no con radios de verdad\n");
    n = cat_txt(o, n, cap, "hora (segundos UTC): "); n = cat_num(o, n, cap, (uint64_t)hora_utc_seg()); n = cat_txt(o, n, cap, "\n\nWi-Fi\n  tarjeta: "); n = cat_txt(o, n, cap, es.presente ? "si" : "no"); n = cat_txt(o, n, cap, "; firmware en marcha: "); n = cat_txt(o, n, cap, es.lista ? "si" : "no");
    n = cat_txt(o, n, cap, "; conectada a una red: "); n = cat_txt(o, n, cap, es.asociada ? "si" : "no"); n = cat_txt(o, n, cap, "; barre estando conectada: "); n = cat_txt(o, n, cap, es.con_red ? "si" : "no");
    n = cat_txt(o, n, cap, "\n  barridos en el minuto: "); n = cat_num(o, n, cap, es.barridos - CK.bar0); n = cat_txt(o, n, cap, " (cortos, de foco: "); n = cat_num(o, n, cap, CK.barf50 - CK.barf0); n = cat_txt(o, n, cap, "); fallos: "); n = cat_num(o, n, cap, es.fallos - CK.fallos0);
    n = cat_txt(o, n, cap, "; balizas perdidas por ir llena la cola: "); n = cat_num(o, n, cap, es.perdidas - CK.perd0); n = cat_txt(o, n, cap, "; el ultimo barrido duro "); n = cat_num(o, n, cap, es.dura_ms); n = cat_txt(o, n, cap, " ms; canales con routers: "); n = cat_num(o, n, cap, es.canales); n = cat_txt(o, n, cap, "\n");
    if (es.porque && es.porque[0]) { n = cat_txt(o, n, cap, "  aviso de la tarjeta: "); n = cat_txt(o, n, cap, es.porque); n = cat_txt(o, n, cap, "\n"); }
    n = cat_txt(o, n, cap, "\nEmisores\n  Wi-Fi: "); n = cat_num(o, n, cap, (uint64_t)r.n_wifi); n = cat_txt(o, n, cap, "; Bluetooth: "); n = cat_num(o, n, cap, (uint64_t)r.n_bt); n = cat_txt(o, n, cap, " (anonimos: "); n = cat_num(o, n, cap, (uint64_t)r.n_anon); n = cat_txt(o, n, cap, "); situados: "); n = cat_num(o, n, cap, (uint64_t)r.n_situados);
    n = cat_txt(o, n, cap, "\n  medidas por segundo, sin foco (30 s): Wi-Fi "); n = cat_d1(o, n, cap, (uint64_t)(CK.w30 ? CK.w30 - 1 : 0) * 10 / 30); n = cat_txt(o, n, cap, "; Bluetooth "); n = cat_d1(o, n, cap, (uint64_t)CK.b30 * 10 / 30); n = cat_txt(o, n, cap, "\n");
    n = cat_txt(o, n, cap, "\nFoco\n");
    if (CK.f_ok == 2) { n = cat_txt(o, n, cap, "  en el emisor numero "); n = cat_num(o, n, cap, CK.f_i); n = cat_txt(o, n, cap, " (Wi-Fi, canal "); n = cat_num(o, n, cap, (uint64_t)CK.f_canal); n = cat_txt(o, n, cap, ", -"); n = cat_num(o, n, cap, (uint64_t)(-CK.f_rssi)); n = cat_txt(o, n, cap, " dB): sin foco, ");
        n = cat_d1(o, n, cap, (uint64_t)(CK.f_n30 - CK.f_n0) * 10 / 30); n = cat_txt(o, n, cap, " medidas por segundo; con foco (20 s), "); n = cat_d1(o, n, cap, (uint64_t)(CK.f_n50 - CK.f_n30) * 10 / 20); n = cat_txt(o, n, cap, CK.foco_antes ? "\n  (ya habia un foco puesto: no se cambio)\n" : "\n"); }
    else n = cat_txt(o, n, cap, "  no se probo: no se oye ningun router que no sea el propio\n");
    n = cat_txt(o, n, cap, "\nServicio\n"); obs_srv_carga_texto(o + n, cap - n); while (o[n]) n++;
    n = cat_txt(o, n, cap, "\nPosicion\n");                                /* en numeros, sin nombres: los calculos enteros, con red observatorio posicion */
    if (r.yo) { n = cat_txt(o, n, cap, "  anclas: "); n = cat_num(o, n, cap, (uint64_t)r.yo_anclas); n = cat_txt(o, n, cap, "; oidas ahora: "); n = cat_num(o, n, cap, (uint64_t)r.yo_oidas); n = cat_txt(o, n, cap, "; apartadas: "); n = cat_num(o, n, cap, (uint64_t)r.yo_apartadas); n = cat_txt(o, n, cap, "; puntos de medida: "); n = cat_num(o, n, cap, (uint64_t)r.yo_puntos);
        if (r.yo == 2) { n = cat_txt(o, n, cap, "\n  situado, con el 68 % a menos de "); n = cat_num(o, n, cap, r.yo_r68); n = cat_txt(o, n, cap, " mm y el 95 % a menos de "); n = cat_num(o, n, cap, r.yo_r95); n = cat_txt(o, n, cap, " mm\n"); } else n = cat_txt(o, n, cap, "\n  no se oyen bastantes anclas para situarse\n"); }
    else if (r.rec || r.calculando) n = cat_txt(o, n, cap, "  recorrido sin terminar\n");    /* SOMA_1080_OBS_ARREGLOS: se dice la razon de verdad */
    else if (!r.situarme) n = cat_txt(o, n, cap, "  situar el equipo esta apagado\n");
    else if (!r.rec_hecho) n = cat_txt(o, n, cap, "  sin anclas: aun no se ha hecho el recorrido\n");
    else n = cat_txt(o, n, cap, "  todavia sin posicion\n");
    if (r.rec_hecho) { n = cat_txt(o, n, cap, "  ultimo recorrido: situados "); n = cat_num(o, n, cap, (uint64_t)r.rec_routers); n = cat_txt(o, n, cap, " routers y "); n = cat_num(o, n, cap, (uint64_t)r.rec_bt); n = cat_txt(o, n, cap, " Bluetooth\n");
        if (!r.rec_routers) n = cat_txt(o, n, cap, "  sin ningun router no hay anclas: repetirlo midiendo en sitios separados 5 m o mas\n"); }
    n = cat_txt(o, n, cap, "\nMovimiento\n  "); if (r.act) { n = cat_txt(o, n, cap, "senales fijas: "); n = cat_num(o, n, cap, (uint64_t)r.act_enlaces); n = cat_txt(o, n, cap, "; con el reposo aprendido: "); n = cat_num(o, n, cap, (uint64_t)r.act_listos); n = cat_txt(o, n, cap, "; situadas: "); n = cat_num(o, n, cap, (uint64_t)r.act_situados); n = cat_txt(o, n, cap, "; probabilidad ahora: "); n = cat_num(o, n, cap, (uint64_t)r.act_p_mil); n = cat_txt(o, n, cap, " por mil\n"); } else n = cat_txt(o, n, cap, "no se vigila\n");
    n = cat_txt(o, n, cap, "\nNotas\n"); lkr(); n = cat_txt(o, n, cap, g_notas[0] ? g_notas : "  ninguna\n"); ulk();
    n = cat_txt(o, n, cap, "\nGrabacion\n  lineas: "); n = cat_num(o, n, cap, GR.lineas); n = cat_txt(o, n, cap, "; en " OBS_F_GRABA "\n");
    graba_cierra();
    n = cat_txt(o, n, cap, g_graba_fin == 1 ? "  guardada\n" : g_graba_fin == 2 ? "  guardada en la raiz (no hay unidad del usuario)\n" : "  no se pudo guardar\n");
    int bien = guarda_fuera(OBS_F_INFORME, o, n);
    lk(); if (g_inf) kfree(g_inf); g_inf = o; g_inf_n = n; g_chk = 0; g_chk_fin = bien; g_ver++; ulk();
}
static void hilo(void *a)
{
    (void)a; g_hilo_tcb = thread_current();
    while (g_on) {
        uint64_t now = timer_get_uptime_ms();
#ifdef __x86_64__
        if (!g_demo && now - g_bt_t > 2000) { g_bt_t = now; bt_obs_mantiene(); }     /* puede esperar al proceso del Bluetooth: sin el cerrojo */
#endif
#ifdef __x86_64__
        if (!g_demo) iwl_obs_medir(g_rec);                              /* SOMA_1078_OBS_REPASO: en el recorrido, los canales con routers y seguidos */
#endif
        int toca = 0; uint64_t u0 = us_ahora();
        lk();
        if (g_demo) fuente_demo(now);
#ifdef __x86_64__
        else { fuente_wifi(); fuente_bt(); }
#endif
        if (now - g_paso_t >= 1000) { g_paso_t = now; obs_tic(O, now); lugares(now); toca = 1; g_ver++; }
        avisos_del_nucleo();
        if (g_dsucio && now - g_dt > 20000) { g_dt = now; diario_guarda(); }
        ulk();
        paso_fin_recorrido();                                           /* SOMA_1080_OBS_ARREGLOS */
        if (toca) {                                                     /* SOMA_1075_OBS_HILOS: las cuentas largas de cada segundo, cada una sobre su copia y sin el cerrojo */
            paso_posicion(now); paso_resitua();
            paso_actividad(now);
            lkr(); g_ver++; ulk();
            if (g_chk_toca) { int q = g_chk_toca; g_chk_toca = 0; if (q & 1) chk_informe(); else graba_cierra(); }   /* SOMA_1076_OBS_GRABADORA: sin el cerrojo */
        }
        g_carga_us += (uint32_t)(us_ahora() - u0);
        if (now - g_carga_t >= 1000) { g_carga_t = now; g_carga_seg_us = g_carga_us; g_carga_us = 0; g_cesiones_seg = g_cesiones; g_cesiones = 0; }
        thread_sleep(100);
    }
#ifdef __x86_64__
    bt_obs_mantiene();                                                   /* que el adaptador deje de explorar */
#endif
    g_hilo = 0;
    thread_exit();
}
static void radios(int on)
{
#ifdef __x86_64__
    iwl_obs_pon(on && !g_demo, g_red); bt_obs_pon(on && !g_demo ? (g_nombres ? 2 : 1) : 0);
#endif
    (void)on;
}
static void reinicia(void) { obs_inicia(O, timer_get_uptime_ms()); entorno_aplica(); obs_mov_inicia(&g_mov); cero(g_marcas, sizeof g_marcas); cero(g_resp, sizeof *g_resp * OBS_MAX_EMISORES); cero(g_meta, sizeof *g_meta * OBS_MAX_EMISORES); g_rec = 0; g_fin_rec = g_rec_hecho = 0; g_lugar = -1; g_plano_de = -1; yo_olvida(); g_dm_x = g_dm_y = g_dm_z = 0; g_sitio = -1; g_geo = 0; cero(&LP[LP_SESION], sizeof LP[LP_SESION]); g_aprende_t = g_esc_t = g_desde = timer_get_uptime_ms(); g_dm_mov = g_desde; cero(g_dm_t, sizeof g_dm_t); g_ver++; }

void obs_srv_pon(int on)
{
    if (carga()) return;
    if (on == g_on) return;
    if (on) {
        while (g_hilo) thread_sleep(5);
        lk(); reinicia(); g_on = 1; if (g_demo) demo_diario(); apunta_solo(OBS_EV_EMPIEZA); ulk();
        g_hilo = 1; { struct tcb *t = thread_create("observatorio", hilo, 0); if (!t) { g_hilo = 0; g_on = 0; return; } thread_set_prio(t, PRIO_FONDO); }   /* SOMA_1075_OBS_HILOS: de fondo: nunca por delante del escritorio ni del sonido */
        radios(1);
    } else {
        radios(0);
        lk(); obs_giro_cancela(O); g_rec = 0; for (int k = 0; k < OBS_NESC; k++) if (g_esc_sucio[k]) esc_guarda(k);
        avisos_del_nucleo(); apunta_solo(OBS_EV_PARA); g_on = 0; g_ver++; ulk();
    }
}
void obs_srv_abre(void) { obs_srv_pon(1); }
void obs_srv_cierra(void) { if (!g_cargado) return; if (g_demo) obs_srv_demo(0); if (!g_fondo) obs_srv_pon(0); }
void obs_srv_demo(int on)
{
    if (carga() || on == g_demo) return;
    int iba = g_on; if (iba) obs_srv_pon(0);
    while (g_hilo) thread_sleep(5);
    lk(); int r = aparta(on); if (!r) { g_demo = on; cero(AG_DEMO, sizeof *AG_DEMO); reinicia(); } ulk();
    if (iba || on) obs_srv_pon(1);
}
void obs_srv_fondo(int on) { if (carga()) return; g_fondo = on; g_ver++; conf_guarda(); }
void obs_srv_con_red(int on) { if (carga()) return; g_red = on; g_ver++; conf_guarda(); if (g_on) radios(1); }
void obs_srv_nombres(int on) { if (carga()) return; g_nombres = on; g_ver++; conf_guarda(); if (g_on) radios(1); }
void obs_srv_avisar(int on) { if (carga()) return; g_avisar = on; g_ver++; conf_guarda(); }
void obs_srv_entorno(int k) { if (carga() || k < 0 || k > 2) return; lk(); g_ent = k; entorno_aplica(); g_ver++; ulk(); conf_guarda(); }
uint32_t obs_srv_ver(void) { return g_ver; }
int obs_srv_on(void) { return g_on; }

/* ---------------------------------------------------------------- lo que ve la ventana */
static void llena(uint32_t i, struct obs_fila *f)
{
    const struct obs_emisor *e = &O->e[i]; int con = 0;
    cero(f, sizeof *f); f->hab = -1;
    f->en_foco = (uint8_t)en_foco(i);

    f->i = (int)i; f->tipo = e->tipo; f->dir = e->dir; f->presente = e->estado == OBS_E_PRESENTE;
    titulo(e, i, f->titulo, sizeof f->titulo, &con); f->conocido = (uint8_t)con; f->clase = (uint8_t)clase_emisor(e, i, con ? f->titulo : 0);
    f->calibrado = e->calibrado; f->marcas = g_marcas[i]; f->canal = g_canal[i]; f->mhz = e->mhz; f->fab = e->fab; f->grupo = e->grupo;
    f->rssi = (int)((e->rssi_q8 - 128) / 256); f->seg = e->tipo == OBS_T_WIFI && e->extra ? e->extra - 1 : -1;
    f->rumbo = e->rumbo; f->rumbo_conf = e->rumbo_conf;
    f->dist_mm = obs_distancia_mm(e->rssi_q8, e->p0_q8, O->conf.n_q8); f->lo_mm = e->dist_lo_mm; f->hi_mm = e->dist_hi_mm;   /* con el entorno elegido ahora */
    if (f->lo_mm > f->dist_mm) f->lo_mm = f->dist_mm;
    if (f->hi_mm < f->dist_mm) f->hi_mm = f->dist_mm;
    if (e->pos_ok) {                                                    /* SOMA_1066_OBS_RECORRIDO: su sitio, visto desde donde se esta ahora */
        int64_t dx = (int64_t)e->pos_x - (g_yo == 2 ? g_yo_x : O->puntos[O->punto].x_mm), dy = (int64_t)e->pos_y - (g_yo == 2 ? g_yo_y : O->puntos[O->punto].y_mm);   /* SOMA_1069_OBS_POSICION: desde donde esta el equipo */
        /* SOMA_1070_OBS_ESFERA: y su altura sobre la del equipo: la que diga la persona (su planta); si no, la del recorrido */
        const struct obs_ancla_g *ca = obs_ancla_g_de(lp(), e->tipo, e->id, 0); int64_t dz = 0; uint8_t zok = 0;
        if (ca && ca->planta) { dz = (int64_t)ca->planta * PO->conf.alto_mm; zok = 2; } else if (e->pos_z_ok) { dz = e->pos_z; zok = e->pos_z_ok; }
        piso_dicho(&dz, &zok);
        if (zok == 2 && g_yo == 2 && PO->planta && (PO->p_planta[0] > 2 * PO->p_planta[2] || PO->p_planta[2] > 2 * PO->p_planta[0])) dz -= (int64_t)PO->planta * PO->conf.alto_mm;   /* el equipo esta en otra planta */
        uint64_t r = raiz_u((uint64_t)(dx * dx + dy * dy + dz * dz)), rh = raiz_u((uint64_t)(dx * dx + dy * dy));
        uint32_t d = r < OBS_DIST_MIN ? OBS_DIST_MIN : (uint32_t)r, viva = f->dist_mm;
        if (!f->presente || (viva <= 2 * d + 1000 && d <= 2 * viva + 1000)) {   /* si ahora se le oye muy distinto es que se ha movido: vale lo de ahora */
            f->situado = 1; f->x_mm = (int32_t)dx; f->y_mm = (int32_t)dy; f->err_mm = e->pos_err_mm; f->dist_mm = d;
            f->alto_mm = (int32_t)dz; f->alto_ok = zok; f->elev = (int16_t)(zok ? 90 - obs_rumbo((int32_t)rh, (int32_t)dz) : 0);
            f->hab = (int8_t)obs_plano_donde(&PL[pl_cual()], zok == 2 ? (int)((dz + (dz < 0 ? -g_p_alto / 2 : g_p_alto / 2)) / g_p_alto) : 0, e->pos_x, e->pos_y);   /* SOMA_1071_OBS_PLANO */
            { int64_t a = dz < 0 ? -dz : dz; int k = (int)((a + g_p_alto / 2) / g_p_alto); if (k > 3) k = 3; f->piso = (int8_t)(zok ? (dz < 0 ? -k : k) : 0); }   /* en que piso cae, con lo que mide cada uno */
            f->rumbo = obs_rumbo((int32_t)dx, (int32_t)dy); f->rumbo_conf = 100;
            f->lo_mm = d > e->pos_err_mm + OBS_DIST_MIN ? d - e->pos_err_mm : OBS_DIST_MIN; f->hi_mm = d + e->pos_err_mm;
            f->abre = e->pos_err_mm >= d ? 90 : (int)((uint64_t)e->pos_err_mm * 60 / d); if (f->abre < 8) f->abre = 8;
        }
    }
    f->n_medidas = e->n_medidas; f->primera_ms = e->primera_ms; f->ultima_ms = e->ultima_ms;
    /* la tendencia: el nivel de ahora frente al de hace unos 20 s, en la grafica */
    f->tend = OBS_TEND_QUIETO;
    if (e->h_n > 5) { int32_t d = e->rssi_q8 - e->hist[(e->h_pos + OBS_HIST - 5) % OBS_HIST].filt_q8; if (d > 4 * 256) f->tend = OBS_TEND_CERCA; else if (d < -4 * 256) f->tend = OBS_TEND_LEJOS; }
    for (int k = 0; k < 6; k++) f->id[k] = e->id[k];
    scpy(f->nombre, e->nombre, sizeof f->nombre);
    f->marca = marca_de(e);
    f->conectable = e->tipo == OBS_T_BT_LE && (g_marcas[i] & 4) != 0; f->preguntado = g_resp[i].est; scpy(f->r_fab, g_resp[i].fab, sizeof f->r_fab); scpy(f->r_modelo, g_resp[i].modelo, sizeof f->r_modelo);
    f->puede_ancla = e->pos_ok && !g_auto[i]; f->p0_q8 = e->p0_q8; f->rssi_q8 = e->rssi_q8; f->var_q8 = e->var_q8;   /* SOMA_1069_OBS_POSICION */
    if (e->ancla) { f->ancla = 1; for (uint32_t k = 0; k < g_nan; k++) if (g_an_i[k] == i) { f->ancla_planta = g_an[k].planta; if (g_an[k].movida) f->ancla = 2; } }
    const struct meta *g = &g_meta[i];                                   /* SOMA_1068_OBS_METADATOS */
    if (g->hay_w) {
        f->hay_w = 1; f->w = g->w; f->reinicios = g->r.reinicios; f->doble = g->r.doble; f->deriva_ok = g->r.deriva_ok; f->deriva_dppm = g->r.deriva_dppm;
        f->encendido_s = g->w.tsf / 1000000u + (f->presente && O->ahora_ms > e->ultima_ms ? (O->ahora_ms - e->ultima_ms) / 1000u : 0);
        if (!f->marca[0] && g->w.hay_chip) f->marca = obs_chip_nombre(g->w.chip);
    }
    if (g->hay_b) { f->hay_b = 1; f->b = g->b; }
    if (e->tipo == OBS_T_WIFI) for (uint32_t k = 0; k < O->n; k++) if (O->e[k].estado == OBS_E_PRESENTE && O->e[k].tipo == OBS_T_WIFI && O->e[k].grupo == e->grupo && f->nredes < 99) f->nredes++;
}
int obs_srv_lista(struct obs_fila *o, int max)
{
    if (!g_cargado) return 0;
    int n = 0; lkr();
    for (uint32_t i = 0; i < O->n && n < max; i++) {
        const struct obs_emisor *e = &O->e[i];
        if (e->estado != OBS_E_PRESENTE && !(e->estado == OBS_E_PERDIDO && obs_ag_busca(agenda(), e->tipo, e->id))) continue;
        llena(i, &o[n++]);
    }
    ulk();
    for (int i = 1; i < n; i++) {                                        /* presentes primero; luego por distancia (ordenado por insercion: casi siempre ya lo esta) */
        struct obs_fila t = o[i]; int j = i - 1; uint32_t kt = t.presente ? t.dist_mm : 0xFFFFFFFFu;
        while (j >= 0 && (o[j].presente ? o[j].dist_mm : 0xFFFFFFFFu) > kt) { o[j + 1] = o[j]; j--; }
        o[j + 1] = t;
    }
    return n;
}
int obs_srv_grafica(int i, struct obs_muestra *o, int max, uint32_t *ahora)
{
    if (!g_cargado || i < 0) return 0;
    int n = 0; lkr();
    if ((uint32_t)i < O->n && O->e[i].estado != OBS_E_LIBRE) {
        const struct obs_emisor *e = &O->e[i]; n = e->h_n < max ? e->h_n : max;
        for (int k = 0; k < n; k++) o[k] = e->hist[(e->h_pos + OBS_HIST - (n - 1 - k)) % OBS_HIST];
    }
    if (ahora) *ahora = (uint32_t)((O->ahora_ms - O->t0_ms) / 100);
    ulk();
    return n;
}
void obs_srv_resumen(struct obs_resumen *r)
{
    cero(r, sizeof *r);
    r->situarme = g_situarme; r->plantas = g_plantas; r->mapa = g_mapa; r->geo_porque = "";
    r->pisos_arriba = g_p_arriba; r->pisos_abajo = g_p_abajo; r->alto_planta_mm = g_p_alto; r->pisos_ver = g_p_ver;
    r->on = g_on; r->demo = g_demo; r->fondo = g_fondo; r->con_red = g_red; r->avisar = g_avisar; r->ver = g_ver; r->entorno = g_ent; r->wifi_porque = "";
    if (!g_cargado) return;
#ifdef __x86_64__
    struct obs_wifi_estado w; iwl_obs_estado(&w);
    r->wifi_hay = w.presente; r->wifi_va = w.lista && g_on; r->wifi_barre = w.barriendo; r->asociada = w.asociada; r->wifi_porque = w.porque; r->barridos = w.barridos; r->balizas = w.balizas;
    if (!w.con_red && g_on && !g_demo && g_red && w.porque[0]) r->con_red = 0;
    struct obs_bt_estado b; bt_obs_estado(&b);
    r->bt_hay = b.presente; r->bt_encendido = b.encendido; r->bt_va = b.escucha; r->anuncios = b.anuncios;
#else
    r->wifi_porque = "A\303\272n no en esta placa";
#endif
    if (g_demo) { r->wifi_hay = r->wifi_va = r->bt_hay = r->bt_encendido = r->bt_va = r->asociada = 1; r->wifi_porque = ""; }
    lkr();
    int peso[14]; cero(peso, sizeof peso);
    for (int k = 0; k < 14; k++) r->dicho24[k] = -1;
    for (uint32_t i = 0; i < O->n; i++) {
        const struct obs_emisor *e = &O->e[i]; if (e->estado != OBS_E_PRESENTE) continue;
        if (e->rumbo >= 0 || e->pos_ok) r->hay_rumbos = 1;
        if (e->pos_ok) r->n_situados++;
        int con = obs_ag_busca(agenda(), e->tipo, e->id) != 0; if (con) r->n_conocidos++;
        if (e->tipo == OBS_T_WIFI) {
            r->n_wifi++;
            if (g_meta[i].hay_w && g_meta[i].w.clientes != 0xFFFF) { r->clientes += g_meta[i].w.clientes; r->routers_carga++; }
            if (g_meta[i].hay_w && g_meta[i].w.hay_carga && g_canal[i] >= 1 && g_canal[i] <= 13) { int q = g_meta[i].w.ocup * 100 / 255; if (q > r->dicho24[g_canal[i]]) r->dicho24[g_canal[i]] = q; }
            int c = g_canal[i]; if (c >= 1 && c <= 13) { int f = (int)(e->rssi_q8 / 256) + 95; if (f < 2) f = 2; if (f > 60) f = 60; for (int k = c - 3; k <= c + 3; k++) if (k >= 1 && k <= 13) peso[k] += f * (4 - (k > c ? k - c : c - k)) / 4; }
        } else { r->n_bt++; if (e->dir == OBS_D_ROTATORIA && !con) r->n_anon++; if (g_meta[i].hay_b && (g_meta[i].b.s_hay & ~(OBS_S_BAT | OBS_S_MV))) r->sensores++; }
    }
    for (int k = 1; k <= 13; k++) r->ocup24[k] = peso[k] > 150 ? 100 : peso[k] * 100 / 150;
    r->mejor24 = 1; if (peso[6] < peso[r->mejor24]) r->mejor24 = 6;
    if (peso[11] < peso[r->mejor24]) r->mejor24 = 11;
    r->mov_listo = g_mov.aprendidas >= OBS_MOV_APRENDE; r->mov_aprende = g_mov.aprendidas * 100 / OBS_MOV_APRENDE; r->mov_nivel = g_mov.nivel; r->mov_activo = g_mov.activo;
    if (g_mov.t_ult + 5000 < timer_get_uptime_ms()) { r->mov_listo = 0; r->mov_nivel = r->mov_activo = 0; }
    r->giro = O->giro.activo; r->giro_sector = O->giro.sector;
    if (r->giro) { r->giro_pct = giro_pct(timer_get_uptime_ms(), GIRO_MS, 2, 30000, &r->giro_listo); r->giro_oidos = obs_giro_medidas(O, O->giro.sector); }
    r->calculando = g_fin_rec; r->rec_hecho = g_rec_hecho; r->rec_routers = g_rec_routers; r->rec_bt = g_rec_bt;   /* SOMA_1080_OBS_ARREGLOS */
    r->rec = g_rec; r->rec_n = O->n_puntos; r->nombres = g_nombres;
    r->lugar = g_lugar; r->lugar_pct = g_lugar_pct; r->lugar_cambios = g_lugar_cambios; r->plano_de = g_plano_de;
    r->q_fin = g_q_fin; r->q_ok = g_q_ok; r->q_porque = g_q_porque;
    r->graba = g_graba; r->graba_seg = g_graba ? (int)((timer_get_uptime_ms() - g_graba_t0) / 1000) : 0; r->graba_kb = g_graba ? (int)(GR.n / 1024) : 0; r->graba_fin = g_graba_fin;   /* SOMA_1076_OBS_GRABADORA */
    r->chk = g_chk; r->chk_seg = g_chk ? (int)((timer_get_uptime_ms() - g_chk_t0) / 1000) : 0; r->chk_fin = g_chk_fin;
    r->carga_us = g_carga_seg_us; r->cerrojo_max_us = g_lk_max_us; r->cesiones = g_cesiones_seg; r->descartes = g_descartes;   /* SOMA_1075_OBS_HILOS */
    r->aqui_x = g_yo == 2 ? g_yo_x : O->puntos[O->punto].x_mm; r->aqui_y = g_yo == 2 ? g_yo_y : O->puntos[O->punto].y_mm; r->yo_hab = -1;   /* SOMA_1071_OBS_PLANO */
    r->yo_hab = obs_plano_donde(&PL[pl_cual()], 0, r->aqui_x, r->aqui_y); r->n_hab = (int)PL[pl_cual()].n;
    r->foco = g_foco; r->foco_a = g_foco_a; r->foco_n = g_foco_n; r->foco_canales = g_foco_nc; r->foco_hz10 = g_foco_hz10; r->foco_x = g_foco_x; r->foco_y = g_foco_y; r->foco_r = g_foco_r;   /* SOMA_1074_OBS_FOCO */
    if (g_act) {                                                        /* SOMA_1072_OBS_MOVIMIENTO */
        r->act_listos = obs_act_listos(AC, &r->act_enlaces); for (int k = 0; k < OBS_ACT_ENLACES; k++) r->act_situados += AC->e[k].usado && AC->e[k].situado;
        r->act = r->act_listos >= 2 && r->act_listos * 2 >= r->act_enlaces ? 2 : 1; r->act_activo = g_act_activo; r->act_p_mil = AM->p_mil; r->act_junto = AM->junto; r->act_sin_sitio = AM->sin_sitio; r->act_x = g_act_x; r->act_y = g_act_y;
    }
    r->yo = g_yo; r->yo_x = g_yo_x; r->yo_y = g_yo_y; r->yo_anclas = (int)g_nan; r->yo_quieto = g_quieto; r->yo_puntos = O->n_puntos;   /* SOMA_1069_OBS_POSICION */
    for (uint32_t k = 0; k < g_nan; k++) { if (g_an[k].oida && !g_an[k].movida) r->yo_oidas++; if (g_an[k].movida) r->yo_apartadas++; }
    if (g_yo == 2) { r->yo_r68 = PO->r68; r->yo_r95 = PO->r95; r->yo_planta = PO->planta == 0 ? 0 : PO->p_planta[0] > 2 * PO->p_planta[2] ? -1 : PO->p_planta[2] > 2 * PO->p_planta[0] ? 1 : 2; }
    if (g_sitio >= 0 && g_lugar >= 0) { scpy(r->sitio, LP[g_lugar].s.s[g_sitio].nombre, sizeof r->sitio); r->sitio_mil = g_sitio_mil; }
    if (g_lugar >= 0) r->n_sitios = (int)LP[g_lugar].s.n;
    r->n_q8 = O->conf.n_q8; r->sombra_q8 = O->conf.sombra_q8;
    r->geo = g_geo; r->geo_lat = g_geo_lat; r->geo_lon = g_geo_lon; r->geo_m = g_geo_m; r->geo_porque = g_geo_porque;
    for (uint32_t i = 0; i < O->n; i++) if (vale_geo(&O->e[i])) r->geo_n++;
    for (int k = 0; k < O->n_puntos && k < OBS_MAX_PUNTOS; k++) { r->rec_p[k].x = O->puntos[k].x_mm; r->rec_p[k].y = O->puntos[k].y_mm; r->rec_p[k].z = O->puntos[k].z_mm; }
    if (g_rec) { r->rec_pct = giro_pct(timer_get_uptime_ms(), REC_MS, REC_VECES, REC_TOPE, &r->rec_listo); r->rec_vale = obs_puntos_valen(O); }
    ulk();
}
int obs_srv_etiqueta(int i, const char *t)
{
    if (!g_cargado || i < 0) return -1;
    int r = -1; lk();
    if ((uint32_t)i < O->n && O->e[i].estado != OBS_E_LIBRE) { r = obs_ag_pon(agenda(), O->e[i].tipo, O->e[i].id, t); if (!r) { agenda_guarda(); g_ver++; } }
    ulk();
    return r;
}
int obs_srv_calibra(int i, uint32_t mm) { if (!g_cargado || i < 0) return -1; lk(); int r = obs_calibra(O, (uint32_t)i, mm); g_ver++; ulk(); return r; }
void obs_srv_giro(int que)
{
    if (!g_cargado || !g_on) return;
    lk();
    if (que) g_rec = 0;
    if (que == 1) { obs_giro_empieza(O); g_giro_t = timer_get_uptime_ms(); g_giro_b0 = barridos(); }
    else if (que == 2 && O->giro.activo) {
        if (O->giro.sector + 1 >= OBS_GIRO_S) (void)obs_giro_fin(O);
        else { obs_giro_sector(O, O->giro.sector + 1u); g_giro_t = timer_get_uptime_ms(); g_giro_b0 = barridos(); }
    } else if (!que) obs_giro_cancela(O);
    g_ver++; ulk();
}

void obs_srv_recorrido(int que, int32_t x, int32_t y)
{
    if (!g_cargado || !g_on) return;
    lk();
    if (que == 1) { obs_giro_cancela(O); obs_puntos_borra(O); g_plano_de = -1; yo_olvida(); g_dm_x = g_dm_y = g_dm_z = 0; g_rec = 1; g_fin_rec = g_rec_hecho = 0; g_giro_t = timer_get_uptime_ms(); g_giro_b0 = barridos(); }
    else if (que == 2 && g_rec) { if (obs_punto_pon(O, x, y, 0, "") >= 0) { graba_punto(x, y, 0); g_dm_x = x; g_dm_y = y; g_dm_z = 0; g_giro_t = timer_get_uptime_ms(); g_giro_b0 = barridos(); } }
    else if (que == 3 && g_rec) { g_rec = 0; g_dm_z = 0; g_fin_rec = 1; g_fin_int = 0; }   /* SOMA_1080_OBS_ARREGLOS: lo calcula paso_fin_recorrido() */
    else if (!que) g_rec = 0;
    g_ver++; ulk();
}

/* ---------------------------------------------------------------- el diario */
static void quien(uint8_t tipo, const uint8_t id[6], char *o, uint32_t cap, uint8_t *clase, uint8_t *con)
{
    const char *t = obs_ag_busca(agenda(), tipo, id);
    *con = t != 0; *clase = OC_NADA; o[0] = 0;
    for (uint32_t i = 0; i < O->n; i++) {
        const struct obs_emisor *e = &O->e[i]; int ig = e->estado != OBS_E_LIBRE && e->tipo == tipo; for (int k = 0; k < 6; k++) if (e->id[k] != id[k]) ig = 0;
        if (ig) { int c; titulo(e, i, o, cap, &c); *clase = (uint8_t)clase_emisor(e, i, t); return; }
    }
    if (t) { scpy(o, t, cap); *clase = (uint8_t)obs_clase_de(t); if (!*clase && tipo == OBS_T_WIFI) *clase = OC_ROUTER; return; }
    for (int k = 0; k < OBS_NESC; k++) for (uint32_t j = 0; j < ES[k].n; j++) {              /* quiza estaba en una escena, con su nombre */
        const struct obs_esc_e *x = &ES[k].e[j]; int ig = x->tipo == tipo && x->nombre[0]; for (int b = 0; b < 6; b++) if (x->id[b] != id[b]) ig = 0;
        if (ig) { scpy(o, x->nombre, cap); *clase = (uint8_t)(tipo == OBS_T_WIFI ? OC_ROUTER : obs_clase_de(o)); return; }
    }
    static const char H[] = "0123456789ABCDEF"; char m[18]; for (int k = 0; k < 6; k++) { m[3 * k] = H[id[k] >> 4]; m[3 * k + 1] = H[id[k] & 15]; m[3 * k + 2] = k < 5 ? ':' : 0; }
    scpy(o, m, cap); if (tipo == OBS_T_WIFI) *clase = OC_ROUTER;
}
int obs_srv_diario(struct obs_linea *o, int desde, int max, int solo, int *total)
{
    int n = 0, vistos = 0;
    if (total) *total = 0;
    if (!g_cargado) return 0;
    lkr();
    uint32_t fin = g_dn;
    while (fin > 0 && (total || n < max)) {
        uint32_t e = fin; if (DI[e - 1] == '\n') e--;
        uint32_t ini = e; while (ini > 0 && DI[ini - 1] != '\n') ini--;
        struct obs_apunte a; int ok = obs_diario_lee(DI + ini, e - ini, &a);
        if (ok && solo && a.tipo && !obs_ag_busca(agenda(), a.tipo, a.id)) ok = 0;
        if (ok) {
            if (vistos >= desde && n < max) {
                struct obs_linea *l = &o[n++]; cero(l, sizeof *l); l->a = a; l->fuera_seg = -1;
                if (a.tipo) quien(a.tipo, a.id, l->quien, sizeof l->quien, &l->clase, &l->conocido);
                if (a.ev == OBS_EV_VUELVE) {                              /* cuando se fue: el "desaparece" anterior del mismo */
                    uint32_t q = ini; int tope = 4000;
                    while (q > 0 && tope--) {
                        uint32_t z = q - 1, y = z; while (y > 0 && DI[y - 1] != '\n') y--;
                        struct obs_apunte b; int ig = obs_diario_lee(DI + y, z - y, &b); q = y;
                        if (!ig) continue;
                        if (b.ev == OBS_EV_PARA || b.ev == OBS_EV_EMPIEZA) break;
                        ig = b.tipo == a.tipo; for (int k = 0; k < 6; k++) if (b.id[k] != a.id[k]) ig = 0;
                        if (ig && b.ev == OBS_EV_DESAPARECE) { l->fuera_seg = a.utc_seg - b.utc_seg; break; }
                    }
                }
            }
            vistos++;
        }
        fin = ini;
    }
    ulk();
    if (total) *total = vistos;
    return n;
}
void obs_srv_diario_borra(void) { if (carga()) return; lk(); g_dn = 0; g_dsucio = 1; diario_guarda(); if (g_on && !g_demo) apunta_solo(OBS_EV_EMPIEZA); g_ver++; ulk(); }

/* ---------------------------------------------------------------- las escenas */
int obs_srv_escenas(struct obs_ficha_esc o[OBS_NESC])
{
    int n = 0; cero(o, sizeof *o * OBS_NESC);
    if (!g_cargado) return 0;
    lkr();
    for (int k = 0; k < OBS_NESC; k++) {
        if (!ES[k].utc_seg) continue;
        struct obs_cambio c[1]; int p = 0; if (g_on) (void)obs_escena_compara(O, &ES[k], c, 1, &p);
        o[k].hay = 1; o[k].utc_seg = ES[k].utc_seg; o[k].n = ES[k].n; o[k].rotatorios = ES[k].rotatorios; o[k].visitas = ES[k].visitas;
        for (uint32_t j = 0; j < ES[k].n && j < OBS_ESC_MAX; j++) if (ES[k].e[j].situado) o[k].situados++;
        scpy(o[k].nombre, ES[k].nombre, sizeof o[k].nombre);
        o[k].parecido = g_on && O->ahora_ms - O->t0_ms > 15000 ? p : -1; n++;                /* recien puesto a escuchar aun falta gente */
    }
    ulk();
    return n;
}
int obs_srv_escena_guarda(const char *nombre)
{
    if (!g_cargado || !g_on) return -1;
    int k = 0; lk();
    while (k < OBS_NESC && ES[k].utc_seg) k++;
    if (k == OBS_NESC) { ulk(); return -1; }
    obs_escena_toma(O, nombre, hora_utc_seg(), &ES[k]);
    esc_guarda(k);
    PL[k] = PL[LP_SESION]; pl_guarda(k);                                 /* SOMA_1071_OBS_PLANO: y las habitaciones que se hubieran dibujado */
    LP[k] = LP[LP_SESION]; cero(&LP[k].s, sizeof LP[k].s); anclas_anota(k);   /* SOMA_1069_OBS_POSICION: sus anclas, con lo que se haya dicho de ellas */
    g_ver++; ulk();
    return k;
}
void obs_srv_escena_borra(int k)
{
    if (!g_cargado || k < 0 || k >= OBS_NESC) return;
    char r[64]; ruta_esc(k, r); lk(); cero(&ES[k], sizeof ES[k]); g_esc_sucio[k] = 0; if (g_plano_de == k) plano_quita(); if (!g_demo) escribe_luego(r, 0, 0, 1); cero(&LP[k], sizeof LP[k]); ruta_pos(k, r); if (!g_demo) escribe_luego(r, 0, 0, 1);
    cero(&PL[k], sizeof PL[k]); pl_guarda(k);
    g_ver++; ulk();
}
int obs_srv_escena_dif(int k, struct obs_dif *o, int max)
{
    struct obs_cambio c[64];
    if (!g_cargado || k < 0 || k >= OBS_NESC || !g_on) return 0;
    lkr();
    int p; uint32_t n = obs_escena_compara(O, &ES[k], c, 64, &p); if ((int)n > max) n = (uint32_t)max;
    for (uint32_t i = 0; i < n; i++) {
        cero(&o[i], sizeof o[i]); o[i].clase = c[i].clase; o[i].dif_db = c[i].dif_db; uint8_t con;
        if (c[i].emisor >= 0) quien(O->e[c[i].emisor].tipo, O->e[c[i].emisor].id, o[i].quien, sizeof o[i].quien, &o[i].oc, &con);
        else { const struct obs_esc_e *x = &ES[k].e[c[i].escena]; quien(x->tipo, x->id, o[i].quien, sizeof o[i].quien, &o[i].oc, &con); if (!con && x->nombre[0]) scpy(o[i].quien, x->nombre, sizeof o[i].quien); }
    }
    ulk();
    return (int)n;
}

/* ---------------------------------------------------------------- SOMA_1067_OBS_LUGARES: el plano de un lugar */
int obs_srv_escena_puntos(int k, struct obs_pt *o, int max)
{
    int n = 0;
    if (!g_cargado || k < 0 || k >= OBS_NESC) return 0;
    lkr();
    for (uint32_t j = 0; j < ES[k].n && j < OBS_ESC_MAX && n < max; j++) {
        const struct obs_esc_e *x = &ES[k].e[j]; if (!x->situado) continue;
        struct obs_pt *p = &o[n++]; uint8_t con; cero(p, sizeof *p); p->x_mm = x->x_mm; p->y_mm = x->y_mm; p->err_mm = x->err_mm; p->tipo = x->tipo;
        quien(x->tipo, x->id, p->quien, sizeof p->quien, &p->oc, &con); if (!con && x->nombre[0]) scpy(p->quien, x->nombre, sizeof p->quien);
    }
    ulk();
    return n;
}
int obs_srv_escena_usa(int k)
{
    if (!g_cargado || !g_on || k < 0 || k >= OBS_NESC || !ES[k].utc_seg) return 0;
    lk(); int n = (int)plano_pon(k); g_fuera_t = timer_get_uptime_ms(); g_ver++; ulk();
    return n;
}

/* ---------------------------------------------------------------- SOMA_1067_OBS_PREGUNTA: preguntarle a un emisor quien es */
static void hilo_q(void *a)
{
    (void)a; int res = -1; const char *porque = "en este equipo no se puede"; char nom[40], fab[32], mod[32]; nom[0] = fab[0] = mod[0] = 0;
    if (g_demo) {                                                         /* la casa inventada contesta lo que se esperaria */
        thread_sleep(2500); res = 0; porque = "";
        for (int k = 0; k < NDM; k++) { uint8_t id[6]; demo_id(k, id); int ig = DM[k].tipo == g_q_tipo; for (int b = 0; b < 6; b++) if (id[b] != g_q_id[b]) ig = 0;
            if (ig) { scpy(nom, DM[k].nombre, sizeof nom); scpy(fab, obs_empresa(DM[k].fab), sizeof fab); scpy(mod, "Modelo de ejemplo", sizeof mod); } }
        if (!nom[0]) { scpy(nom, "iPhone de Marcos", sizeof nom); scpy(fab, "Apple", sizeof fab); scpy(mod, "Modelo de ejemplo", sizeof mod); }
    }
#ifdef __x86_64__
    else { struct obs_bt_resp r; res = bt_obs_pregunta(g_dir[g_q_i], g_alea[g_q_i], &r); porque = r.porque; scpy(nom, r.nombre, sizeof nom); scpy(fab, r.fab, sizeof fab); scpy(mod, r.modelo, sizeof mod); }
#endif
    lk();
    struct obs_emisor *e = &O->e[g_q_i]; int ig = e->estado != OBS_E_LIBRE && e->tipo == g_q_tipo; for (int b = 0; b < 6; b++) if (e->id[b] != g_q_id[b]) ig = 0;
    if (ig) {                                                             /* sigue siendo el mismo emisor */
        g_resp[g_q_i].est = res == 0 ? 2 : 3;
        if (res == 0) { scpy(g_resp[g_q_i].fab, fab, sizeof g_resp[g_q_i].fab); scpy(g_resp[g_q_i].modelo, mod, sizeof g_resp[g_q_i].modelo); if (nom[0] && !e->nombre[0]) scpy(e->nombre, nom, sizeof e->nombre); }
    }
    g_q_ok = res == 0; g_q_porque = porque; g_q_fin++; g_ver++; g_bt_t_cero();
    ulk();
    g_q_activo = 0;
    thread_exit();
}
uint32_t obs_srv_preguntas(void) { return g_q_fin; }
int obs_srv_pregunta(int i)
{
    if (!g_cargado || !g_on || i < 0 || g_q_activo) return -1;
    int r = -1; lk();
    if ((uint32_t)i < O->n && O->e[i].estado == OBS_E_PRESENTE && O->e[i].tipo == OBS_T_BT_LE) {
        g_q_i = i; g_q_tipo = O->e[i].tipo; for (int b = 0; b < 6; b++) g_q_id[b] = O->e[i].id[b];
        g_resp[i].est = 1; g_q_activo = 1; g_ver++; r = 0;
    }
    ulk();
    struct tcb *tq = r ? 0 : thread_create("obs-pregunta", hilo_q, 0); if (tq) thread_set_prio(tq, PRIO_FONDO);
    if (!r && !tq) { g_q_activo = 0; lk(); g_resp[i].est = 3; ulk(); r = -1; }
    return r;
}

/* ---------------------------------------------------------------- SOMA_1069_OBS_POSICION: lo que pide la ventana */
void obs_srv_situarme(int on) { if (carga()) return; g_situarme = on; g_ver++; conf_guarda(); }
void obs_srv_plantas(int on) { if (carga()) return; g_plantas = on; g_ver++; conf_guarda(); }
void obs_srv_pisos(int arriba, int abajo, int alto_mm, int ver)
{
    if (carga()) return;
    g_p_arriba = arriba < 0 ? 0 : arriba > 3 ? 3 : arriba; g_p_abajo = abajo < 0 ? 0 : abajo > 3 ? 3 : abajo;
    alto_mm = alto_mm / 100 * 100; g_p_alto = alto_mm < 2200 ? 2200 : alto_mm > 4500 ? 4500 : alto_mm; g_p_ver = ver != 0; g_ver++; conf_guarda();
}
void obs_srv_mapa(int on) { if (carga()) return; g_mapa = on; if (!on) g_geo = 0; g_ver++; conf_guarda(); }
void obs_srv_demo_mueve(int32_t x, int32_t y) { if (!g_cargado || !g_demo) return; lk(); g_dm_x = x; g_dm_y = y; g_dm_z = 0; ulk(); }
void obs_srv_recorrido_alto(int32_t x, int32_t y, int32_t z)
{
    if (!g_cargado || !g_on || !g_rec) return;
    lk(); if (obs_punto_pon(O, x, y, z, "") >= 0) { graba_punto(x, y, z); g_dm_x = x; g_dm_y = y; g_dm_z = z; g_giro_t = timer_get_uptime_ms(); g_giro_b0 = barridos(); } g_ver++; ulk();
}
int obs_srv_ancla(int i, int que)
{
    if (!g_cargado || !g_on || i < 0) return -1;
    int r = -1; lk();
    if ((uint32_t)i < O->n && O->e[i].estado != OBS_E_LIBRE && O->e[i].pos_ok && !g_auto[i]) {
        struct obs_emisor *e = &O->e[i]; struct obs_ancla_g *c = obs_ancla_g_de(lp(), e->tipo, e->id, 0);
        if (!c && (c = obs_ancla_g_de(lp(), e->tipo, e->id, 1))) { c->usar = (uint8_t)ancla_defecto(e, (uint32_t)i); c->p0_q8 = e->calibrado ? e->p0_q8 : 0; }
        if (c && que == 2 && !c->planta) c->planta = (int8_t)planta_de(e, 0);   /* se parte de la que salio del recorrido */
        if (c) {
            if (que == 2) c->planta = (int8_t)(c->planta == 0 ? 1 : c->planta == 1 ? -1 : 0); else c->usar = que != 0;
            lp_guarda(lp_cual()); { struct obs_pos_conf cf = PO->conf; obs_pos_inicia(PO, &cf); } g_tr_n = 0; g_ver++; r = 0;
        }
    }
    ulk();
    return r;
}
int obs_srv_sitio_marca(const char *nombre)
{
    if (!g_cargado || !g_on || !nombre || !nombre[0]) return -1;
    int r = -1; lk();
    if (g_lugar >= 0) {
        struct obs_huella h; huella_ahora(&h);
        if (h.n >= 2 && obs_sitio_pon(&LP[g_lugar].s, nombre, &h, g_yo == 2, g_yo_x, g_yo_y) >= 0) { lp_guarda(g_lugar); g_ver++; r = 0; }
    }
    ulk();
    return r;
}
void obs_srv_sitio_borra(int k)
{
    if (!g_cargado || k < 0) return;
    lk(); if (g_lugar >= 0) { obs_sitio_quita(&LP[g_lugar].s, (uint32_t)k); lp_guarda(g_lugar); g_sitio = -1; g_ver++; } ulk();
}
void obs_srv_calculo(struct obs_calculo *c)
{
    cero(c, sizeof *c); c->sitio = -1; c->lugar = -1;
    if (!g_cargado || !PO) return;
    lkr();
    c->hay = g_yo; c->n_anclas = (int)g_nan; c->conf = PO->conf; c->lugar = g_lugar; c->quieto = g_quieto;
    for (uint32_t k = 0; k < g_nan; k++) {
        const struct obs_ancla *a = &g_an[k]; struct obs_calc_ancla *o = &c->a[k]; int con;
        o->i = g_an_i[k]; titulo(&O->e[g_an_i[k]], g_an_i[k], o->quien, sizeof o->quien, &con);
        o->x = a->x; o->y = a->y; o->planta = a->planta; o->oida = a->oida; o->movida = a->movida; o->rssi_q8 = a->rssi_q8; o->p0_q8 = a->p0_q8;
        if (g_yo == 2) { o->esp_q8 = a->esp_q8; o->res_q8 = a->res_q8; o->z_q8 = a->z_q8; o->d_mm = a->d_mm; }
        if (a->oida && !a->movida) c->n_oidas++;
    }
    if (g_yo == 2) {
        c->x = PO->x; c->y = PO->y; c->mx = PO->mx; c->my = PO->my; c->planta = PO->planta; for (int f = 0; f < OBS_POS_F; f++) c->p_planta[f] = PO->p_planta[f];
        c->r50 = PO->r50; c->r68 = PO->r68; c->r95 = PO->r95; c->cota_mm = PO->cota_mm; c->vxx = PO->vxx; c->vyy = PO->vyy; c->vxy = PO->vxy;
        c->chi2_q8 = PO->chi2_q8; c->gl = PO->gl; c->rms_q8 = PO->rms_q8; c->sesgo_q8 = PO->sesgo_est_q8; c->escala_q8 = PO->escala_q8;
        c->gx0 = PO->x0; c->gy0 = PO->y0; c->celda = PO->celda; memcpy(c->mapa, PO->mapa, sizeof c->mapa);
    }
    c->n_puntos = O->n_puntos; for (int k = 0; k < O->n_puntos && k < OBS_MAX_PUNTOS; k++) { c->pt[k].x = O->puntos[k].x_mm; c->pt[k].y = O->puntos[k].y_mm; c->pt[k].err = g_pt_err[k]; }
    if (g_lugar >= 0) {
        const struct obs_sitios *t = &LP[g_lugar].s; c->n_sitios = (int)t->n; c->sitio = g_sitio; c->sitio_mil = g_sitio_mil; c->sitio_rms_q8 = g_sitio_rms;
        for (uint32_t k = 0; k < t->n && k < OBS_SITIOS; k++) { scpy(c->s[k].nombre, t->s[k].nombre, sizeof c->s[k].nombre); c->s[k].con_pos = t->s[k].con_pos; c->s[k].veces = t->s[k].veces; c->s[k].x = t->s[k].x; c->s[k].y = t->s[k].y; }
    }
    ulk();
}
/* situar en el mapa: se pregunta a un servicio de internet, y solo cuando la persona lo pide. Le llegan el identificador y la
 * intensidad de las redes Wi-Fi que se oyen (hasta 24); contesta con una latitud, una longitud y un margen */
static void hilo_geo(void *arg)
{
    (void)arg;
    struct obs_geo_ap ap[24]; uint32_t n = 0; const char *porque = "";
    lk();
    for (uint32_t i = 0; i < O->n; i++) {
        const struct obs_emisor *e = &O->e[i]; if (!vale_geo(e)) continue;
        int8_t v = (int8_t)(e->rssi_q8 / 256); uint32_t k = n;
        if (k == 24) { if (v <= ap[k - 1].rssi) continue; k--; } else n++;
        while (k > 0 && ap[k - 1].rssi < v) { ap[k] = ap[k - 1]; k--; }
        for (int b = 0; b < 6; b++) ap[k].id[b] = e->id[b];
        ap[k].rssi = v;
    }
    ulk();
    char *body = (char *)kmalloc(2400), *buf = (char *)kmalloc(2048); char url[160]; int ok = 0;
    int m = vfs_read(F_MAPA, url, sizeof url - 1); if (m < 12) scpy(url, MAPA_DEF, sizeof url); else { url[m] = 0; for (int k = 0; k < m; k++) if (url[k] == '\n' || url[k] == '\r' || url[k] == ' ') { url[k] = 0; break; } }
    if (!body || !buf) porque = "Falta memoria";
    else if (!obs_geo_pide(ap, n, body, 2400)) porque = "Hacen falta dos redes Wi-Fi fijas y con nombre";
    else {
#ifdef __x86_64__
        struct http_response r; int st = wn_http_simple(url, body, buf, 2048, &r, 15000, 0);
        if (st == 200 && r.body && obs_geo_lee(r.body, r.body_len, &g_geo_lat, &g_geo_lon, &g_geo_m)) ok = 1;
        else porque = st == 404 ? "El servicio no conoce estas redes" : st <= 0 ? "Sin conexi\303\263n, o el servicio no contesta" : "El servicio ha contestado con un error";
#else
        porque = "A\303\272n no en esta placa";
#endif
    }
    if (body) kfree(body);
    if (buf) kfree(buf);
    g_geo_porque = porque; g_geo = ok ? 2 : 3; g_ver++;
    thread_exit();
}
int obs_srv_geo(void)
{
    if (!g_cargado || !g_on || !g_mapa || g_geo == 1) return -1;
    if (g_demo) { g_geo_porque = "En la demostraci\303\263n no se pregunta a nadie"; g_geo = 3; g_ver++; return -1; }
    g_geo = 1; g_geo_porque = ""; g_ver++;
    struct tcb *tg = thread_create("obs-geo", hilo_geo, 0); if (tg) thread_set_prio(tg, PRIO_FONDO);
    if (!tg) { g_geo = 3; g_geo_porque = "No se pudo empezar"; return -1; }
    return 0;
}
/* los calculos de la posicion, en texto (la orden "red observatorio posicion") */
static void tnum(char *o, uint32_t cap, int32_t q8) { char u[16]; u[0] = 0; obs_meta_num(u, sizeof u, (q8 * 10 + (q8 < 0 ? -128 : 128)) / 256, 1); scat(o, u, cap); }
static void tm(char *o, uint32_t cap, uint32_t mm) { char u[16]; u[0] = 0; obs_meta_num(u, sizeof u, (int32_t)((mm + 50) / 100), 1); scat(o, u, cap); scat(o, " m", cap); }
static void tent(char *o, uint32_t cap, int32_t v) { char u[16]; u[0] = 0; obs_meta_num(u, sizeof u, v, 0); scat(o, u, cap); }
void obs_srv_posicion_texto(char *o, uint32_t cap)
{
    if (!cap) return;
    o[0] = 0; struct obs_calculo *c = (struct obs_calculo *)kmalloc(sizeof *c); if (!c) return;
    obs_srv_calculo(c);
    scat(o, c->hay == 2 ? "posicion: situado\n" : c->hay == 1 ? "posicion: hay anclas, pero no se oyen tres que no esten en linea\n" : g_situarme ? "posicion: no hay anclas (hace falta un recorrido, o estar en un lugar guardado con su plano)\n" : "posicion: desactivado en Opciones\n", cap);
    scat(o, "modelo: P = P0 - 10 n log10(d) - F plantas + comun + error;  n = ", cap); tnum(o, cap, c->conf.n_q8); scat(o, ", s = ", cap); tnum(o, cap, c->conf.sigma_q8);
    scat(o, " dB (s2 x ", cap); tnum(o, cap, c->hay == 2 ? c->escala_q8 : 256); scat(o, "), sb = ", cap); tnum(o, cap, c->conf.sesgo_q8); scat(o, " dB, F = ", cap); tnum(o, cap, c->conf.faf_q8); scat(o, " dB\n", cap);
    for (int k = 0; k < c->n_anclas; k++) {
        const struct obs_calc_ancla *a = &c->a[k];
        scat(o, "  ", cap); tent(o, cap, k + 1); scat(o, " ", cap); scat(o, a->quien, cap); scat(o, "  en (", cap); tent(o, cap, a->x); scat(o, ", ", cap); tent(o, cap, a->y); scat(o, ") mm, planta ", cap); tent(o, cap, a->planta);
        scat(o, ", P0 ", cap); tnum(o, cap, a->p0_q8);
        if (!a->oida) scat(o, "; no se oye", cap);
        else { scat(o, "; oido ", cap); tnum(o, cap, a->rssi_q8); if (c->hay == 2) { scat(o, ", esperado ", cap); tnum(o, cap, a->esp_q8 + c->sesgo_q8); scat(o, ", resto ", cap); tnum(o, cap, a->res_q8); scat(o, " dB, a ", cap); tm(o, cap, a->d_mm); } }
        if (a->movida) scat(o, " [apartada: no encaja]", cap);
        scat(o, "\n", cap);
    }
    if (c->hay == 2) {
        scat(o, "sitio: x = ", cap); tent(o, cap, c->x); scat(o, " mm, y = ", cap); tent(o, cap, c->y); scat(o, " mm; a menos de (50, 68, 95 %): ", cap); tm(o, cap, c->r50); scat(o, ", ", cap); tm(o, cap, c->r68); scat(o, ", ", cap); tm(o, cap, c->r95);
        scat(o, "\najuste: chi2 = ", cap); tnum(o, cap, c->chi2_q8); scat(o, " con ", cap); tent(o, cap, c->gl); scat(o, " g.l.; resto medio ", cap); tnum(o, cap, c->rms_q8); scat(o, " dB; comun ", cap); tnum(o, cap, c->sesgo_q8);
        scat(o, " dB; cota de Cramer-Rao ", cap); tm(o, cap, c->cota_mm);
        scat(o, "\nplanta: esta ", cap); tent(o, cap, (c->p_planta[1] + 5) / 10); scat(o, " %, arriba ", cap); tent(o, cap, (c->p_planta[2] + 5) / 10); scat(o, " %, abajo ", cap); tent(o, cap, (c->p_planta[0] + 5) / 10); scat(o, " %\n", cap);
    }
    { int np = 0; for (int k = 0; k < c->n_puntos; k++) np += c->pt[k].err != 0; scat(o, "puntos de medida propios: ", cap); tent(o, cap, np); scat(o, c->quieto ? " (ahora quieto)" : "", cap); }
    if (c->sitio >= 0) { scat(o, "; sitio con nombre: ", cap); scat(o, c->s[c->sitio].nombre, cap); scat(o, " (", cap); tent(o, cap, (c->sitio_mil + 5) / 10); scat(o, " %)", cap); }
    scat(o, "\n", cap);
    kfree(c);
}

/* ---------------------------------------------------------------- SOMA_1071_OBS_PLANO: las habitaciones del lugar de ahora */
int obs_srv_habs(struct obs_hab *o, int max)
{
    if (!g_cargado || !o) return 0;
    lkr(); const struct obs_plano *p = &PL[pl_cual()]; int n = (int)p->n < max ? (int)p->n : max; for (int k = 0; k < n; k++) o[k] = p->h[k]; ulk();
    return n;
}
int obs_srv_hab_pon(int k, const struct obs_hab *h)
{
    if (carga() || !h) return -1;
    lk(); int c = pl_cual(), r = obs_plano_pon(&PL[c], k, h); if (r >= 0) { pl_guarda(c); g_ver++; } ulk();
    return r;
}
int obs_srv_hab_quita(int k)
{
    if (!g_cargado) return -1;
    lk(); int c = pl_cual(), r = obs_plano_quita(&PL[c], k); if (!r) { pl_guarda(c); g_ver++; } ulk();
    return r;
}

/* ---------------------------------------------------------------- SOMA_1072_OBS_MOVIMIENTO: por donde se mueve algo, con el equipo quieto */
void obs_srv_actividad(int on)
{
    if (carga()) return;
    lk(); g_act = on != 0; obs_act_inicia(AC); cero(AM, sizeof *AM); g_act_activo = g_act_seg = g_act_calma = 0;
    g_act_x = g_yo == 2 ? g_yo_x : O->puntos[O->punto].x_mm; g_act_y = g_yo == 2 ? g_yo_y : O->puntos[O->punto].y_mm; g_ver++; ulk();
}
int obs_srv_act_mapa(struct obs_act_mapa *o)
{
    if (!g_cargado || !g_act || !o) return 0;
    lkr(); *o = *AM; ulk();
    return 1;
}
int obs_srv_act_enlaces(struct obs_act_fila *o, int max)
{
    if (!g_cargado || !g_act || !o) return 0;
    int n = 0; lkr();
    for (int k = 0; k < OBS_ACT_ENLACES && n < max; k++) {
        const struct obs_act_enlace *l = &AC->e[k]; if (!l->usado) continue;
        struct obs_act_fila *f = &o[n++]; f->emisor = l->emisor; f->situado = l->situado; f->x = l->x; f->y = l->y; f->base_q8 = l->base_q8; f->ahora_q8 = l->ahora_q8; f->llr_q8 = l->llr_q8;
        f->gl = l->gl[0] + (l->nv > 1 ? l->gl[1] : 0) + (l->nv > 2 ? l->gl[2] : 0); f->nivel = l->nivel; f->listo = l->aprendidas >= OBS_ACT_APRENDE;
    }
    ulk(); return n;
}
/* SOMA_1074_OBS_FOCO */
void obs_srv_foco(int tipo, int a, int32_t x, int32_t y, int32_t r)
{
    if (carga()) return;
    lk();
    if (tipo < 0 || tipo > 4 || (tipo == 1 && ((uint32_t)a >= O->n || O->e[a].estado == OBS_E_LIBRE)) || (tipo == 2 && (uint32_t)a >= PL[pl_cual()].n) || (tipo == 3 && (a < -3 || a > 3)) || (tipo == 4 && r < 300)) tipo = 0;
    if (g_graba) { int64_t v[3] = { (int64_t)timer_get_uptime_ms(), tipo, a }; obs_graba_linea(&GR, 'F', v, 3); }
    g_foco = tipo; g_foco_a = a; g_foco_x = x; g_foco_y = y; g_foco_r = r > 60000 ? 60000 : r; cero(g_foco_cta, sizeof g_foco_cta); g_foco_hz10 = 0; foco_paso(); g_ver++;
    ulk();
}

/* ---------------------------------------------------------------- SOMA_1075_OBS_HILOS: lo que gasta el servicio, en texto (red observatorio carga) */
static uint32_t cat_num(char *o, uint32_t n, uint32_t cap, uint64_t v) { char b[24]; int k = 0; do { b[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 22); while (k && n + 1 < cap) o[n++] = b[--k]; o[n] = 0; return n; }
static uint32_t cat_txt(char *o, uint32_t n, uint32_t cap, const char *t) { while (*t && n + 1 < cap) o[n++] = *t++; o[n] = 0; return n; }
void obs_srv_carga_texto(char *o, uint32_t cap)
{
    uint32_t n = 0; if (!o || !cap) return; o[0] = 0; if (!g_cargado) return;
    n = cat_txt(o, n, cap, "observatorio: el servicio "); n = cat_txt(o, n, cap, g_hilo ? "esta en marcha, con prioridad de fondo\n" : "esta parado\n");
    n = cat_txt(o, n, cap, "  procesador en el ultimo segundo: "); n = cat_num(o, n, cap, g_carga_seg_us / 1000); n = cat_txt(o, n, cap, ","); n = cat_num(o, n, cap, g_carga_seg_us % 1000 / 100); n = cat_txt(o, n, cap, " ms de 1000\n");
    n = cat_txt(o, n, cap, "  veces que cedio la CPU en ese segundo: "); n = cat_num(o, n, cap, g_cesiones_seg); n = cat_txt(o, n, cap, "\n");
    n = cat_txt(o, n, cap, "  el rato mas largo con el cerrojo cogido: "); n = cat_num(o, n, cap, g_lk_max_us / 1000); n = cat_txt(o, n, cap, ","); n = cat_num(o, n, cap, g_lk_max_us % 1000 / 100); n = cat_txt(o, n, cap, " ms\n");
    n = cat_txt(o, n, cap, "  cuentas tiradas porque algo cambio mientras se hacian: "); n = cat_num(o, n, cap, g_descartes); n = cat_txt(o, n, cap, "\n");
    n = cat_txt(o, n, cap, "  escrituras en disco hechas fuera del cerrojo: "); n = cat_num(o, n, cap, g_escrituras); n = cat_txt(o, n, cap, "; en cola: "); n = cat_num(o, n, cap, (uint64_t)g_cola_n); n = cat_txt(o, n, cap, "\n");
    n = cat_txt(o, n, cap, O2 && PO2 && AN2 ? "  las cuentas largas se hacen sobre una copia, sin el cerrojo\n" : "  sin memoria para las copias: las cuentas largas se hacen con el cerrojo\n");
    (void)n;
}

/* ---------------------------------------------------------------- SOMA_1076_OBS_GRABADORA: grabar lo que se oye, y comprobar el equipo */
int obs_srv_graba(int on)
{
    if (carga()) return -1;
    if (!on) { graba_cierra(); return 0; }
    lk();
    if (!g_graba) {
        char *b = (char *)kmalloc(GRABA_CAP); if (!b) { ulk(); return -1; }
        obs_graba_inicia(&GR, b, GRABA_CAP); g_graba_t0 = timer_get_uptime_ms(); g_graba_fin = 0;
        obs_graba_nota(&GR, g_demo ? "SOMA Observatorio: grabacion (DEMOSTRACION, no son radios de verdad)" : "SOMA Observatorio: grabacion");
        { int64_t v[2] = { (int64_t)g_graba_t0, (int64_t)hora_utc_seg() }; obs_graba_linea(&GR, 'T', v, 2); }   /* el reloj del equipo y la hora */
        graba_emisores(); g_graba = 1; g_ver++;
    }
    ulk(); return 0;
}
void obs_srv_nota(const char *t)
{
    if (!g_cargado || !t) return;
    lk(); if (g_graba) obs_graba_nota(&GR, t);
    { uint32_t n = slen(g_notas), i = 0; if (n + 4 < sizeof g_notas) { g_notas[n++] = ' '; g_notas[n++] = ' '; while (t[i] && n + 2 < sizeof g_notas) g_notas[n++] = t[i++]; g_notas[n++] = '\n'; g_notas[n] = 0; } }
    ulk();
}
void obs_srv_graba_camara(int vuelta, int calidad, const int16_t *perfil, int n, int marca)
{
    if (!g_cargado || !g_graba) return;
    lkr(); if (marca >= 0) { int64_t v[3] = { (int64_t)timer_get_uptime_ms(), vuelta, marca }; obs_graba_linea(&GR, 'K', v, 3); } else if (perfil) obs_graba_perfil(&GR, timer_get_uptime_ms(), vuelta, calidad, perfil, n); ulk();
}
void obs_srv_comprueba(void)
{
    if (carga() || g_chk || !g_on) return;
    (void)obs_srv_graba(1);
    struct obs_wifi_estado es; cero(&es, sizeof es);
#ifdef __x86_64__
    if (!g_demo) iwl_obs_estado(&es);
#endif
    lk(); cero(&CK, sizeof CK); CK.w0 = g_cnt_w; CK.b0 = g_cnt_b; CK.bar0 = es.barridos; CK.fallos0 = es.fallos; CK.perd0 = es.perdidas; g_chk_t0 = timer_get_uptime_ms(); g_chk_fin = 0; g_chk = 1;
    { int mejor = -1, suyo = 0;                                         /* el router que mejor se oye y que no es el propio: en ese se probara el foco */
      for (uint32_t i = 0; es.asociada && i < O->n; i++) { int mio = 1; for (int k = 0; k < 6; k++) if (es.bssid[k] != O->e[i].id[k]) mio = 0; if (mio && O->e[i].tipo == OBS_T_WIFI) suyo = g_canal[i]; }
      /* SOMA_1078_OBS_REPASO: mejor uno de otro canal: el del canal propio ya se oye sin barrer y el foco no se notaria */
      for (int otro = 1; otro >= 0 && mejor < 0; otro--)
      for (uint32_t i = 0; i < O->n; i++) { const struct obs_emisor *e = &O->e[i]; int mio = es.asociada; for (int k = 0; k < 6; k++) if (es.bssid[k] != e->id[k]) mio = 0;
          if (e->estado != OBS_E_LIBRE && e->tipo == OBS_T_WIFI && !mio && g_canal[i] && (!otro || g_canal[i] != suyo) && (mejor < 0 || e->rssi_q8 > O->e[mejor].rssi_q8)) mejor = (int)i; }
      if (mejor >= 0) { CK.f_ok = 1; CK.f_i = (uint32_t)mejor; CK.f_n0 = O->e[mejor].n_medidas; CK.f_canal = g_canal[mejor]; CK.f_rssi = O->e[mejor].rssi_q8 / 256; } }
    obs_graba_nota(&GR, "comprobacion del equipo: 30 s tal cual, 20 s con foco, 10 s sin el"); g_ver++; ulk();
}
uint32_t obs_srv_informe(char *o, uint32_t cap)
{
    uint32_t n = 0; if (!o || !cap) return 0; o[0] = 0; if (!g_cargado) return 0;
    lkr(); for (; g_inf && n < g_inf_n && n + 1 < cap; n++) o[n] = g_inf[n]; o[n] = 0; ulk();
    return n;
}
