/* SOMA_371_VPN: pruebas de wg_core (sin red): el .conf (los de los proveedores, con IPv6 mezclado, comentarios, CRLF...), errores,
 * claves en base64, AllowedIPs y la decision de ruta (la red local directa, el servidor directo), perfiles, el transporte (ventana
 * contra repeticiones, desorden, manipulacion, otra sesion), temporizadores y basura al azar (ASan).
 *   cc -Isrc/core -Isrc/net tests/test_vpn_371.c src/net/wg_core.c src/core/wgcrypto.c src/core/tlscrypto.c src/core/crypto.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "wg_core.h"
#include "wgcrypto.h"

static int fallos, n;
#define OK(c, m) do { n++; if (!(c)) { fallos++; printf("FALLO %s (linea %d)\n", m, __LINE__); } } while (0)
static unsigned semilla = 371;
static void rng(uint8_t *d, size_t k) { for (size_t i = 0; i < k; i++) { semilla = semilla * 1103515245u + 12345u; d[i] = (uint8_t)(semilla >> 16); } }
static const uint8_t IPV[4][4] = { { 0 } };

static const char MULLVAD[] =
    "# Mullvad (ejemplo)\r\n"
    "[Interface]\r\n"
    "# Device: Sabrosa Ostra\r\n"
    "PrivateKey = +JfL6ZzgsJr5lwBpeEEPZrDtS7hsE2LZufMjkVZeMVE=\r\n"
    "Address = 10.64.12.34/32,fc00:bbbb:bbbb:bb01::1:c21/128\r\n"
    "DNS = 10.64.0.1\r\n"
    "\r\n"
    "[Peer]\r\n"
    "PublicKey = 1493vtFUbIfSpQKRBki/1d0YgWIQwMV4AQAvGxjCNVM=\r\n"
    "AllowedIPs = 0.0.0.0/0,::0/0\r\n"
    "Endpoint = 185.204.1.203:51820\r\n";
static const char ROUTER[] =
    "[interface]\n"
    "privatekey=EJk3AjnnYG3lvBdYnuEKHX7Q8yIBr0MdTx2pvdwS73E=\n"
    "address = 192.168.178.201/24\n"
    "dns = 192.168.178.1, fritz.box\n"
    "mtu = 1380\n"
    "[peer]\n"
    "publickey = xTIBA5rboUvnH4htodjb6e697QjLERt1NAB4mZqp8Dg=\n"
    "presharedkey = FpCyhws9cxwWoV4xELtfJvjJN+zQVRPISllRWgeopVE=\n"
    "allowedips = 192.168.178.0/24, 0.0.0.0/0 # todo\n"
    "endpoint = abc123.myfritz.net:51234\n"
    "persistentkeepalive = 25\n"
    "[Peer]\n"
    "PublicKey = 1493vtFUbIfSpQKRBki/1d0YgWIQwMV4AQAvGxjCNVM=\n"
    "Endpoint = 1.2.3.4:1\n"
    "AllowedIPs = 10.0.0.0/8\n";

static int lee(const char *t, struct wg_conf *c, char *e) { return wg_conf_lee(t, c, e, 160); }

/* dos extremos de una sesion ya establecida (sin saludo): A envia con la clave que B recibe */
static void par(struct wg *a, struct wg *b, uint32_t id_a, uint32_t id_b)
{
    struct wg_conf c; char e[160];
    lee(MULLVAD, &c, e);
    wg_inicia(a, &c, rng); wg_inicia(b, &c, rng);
    rng(a->actual.k_env, 32); rng(a->actual.k_rec, 32);
    memcpy(b->actual.k_env, a->actual.k_rec, 32); memcpy(b->actual.k_rec, a->actual.k_env, 32);
    a->actual.id_local = id_a; a->actual.id_remoto = id_b; b->actual.id_local = id_b; b->actual.id_remoto = id_a;
    a->actual.valido = b->actual.valido = 1; a->actual.t_creado = b->actual.t_creado = 1000;
    /* b acepta paquetes de cualquier origen (AllowedIPs 0.0.0.0/0) */
}
static int paquete(uint8_t *ip, int len, uint8_t ultimo)
{
    memset(ip, 0, len); ip[0] = 0x45; ip[2] = (uint8_t)(len >> 8); ip[3] = (uint8_t)len; ip[8] = 64; ip[9] = 17;
    ip[12] = 8; ip[13] = 8; ip[14] = 8; ip[15] = 8; ip[16] = 10; ip[17] = 64; ip[18] = 12; ip[19] = 34;
    for (int i = 20; i < len; i++) ip[i] = (uint8_t)(i * 7 + ultimo);
    return len;
}

int main(void)
{
    struct wg_conf c; char e[160], t[4096];
    (void)IPV;
    /* ---- el .conf de un proveedor */
    OK(lee(MULLVAD, &c, e) == 0, e);
    OK(c.dir[0] == 10 && c.dir[1] == 64 && c.dir[2] == 12 && c.dir[3] == 34 && c.pref == 32, "Address IPv4 (se salta la IPv6)");
    OK(c.hay_dns && c.dns[0] == 10 && c.dns[3] == 1, "DNS");
    OK(!strcmp(c.endpoint, "185.204.1.203") && c.puerto == 51820, "Endpoint");
    OK(c.nperm == 1 && c.perm[0].pref == 0, "AllowedIPs 0.0.0.0/0 (::/0 no cuenta)");
    OK(c.mtu == WG_MTU && !c.hay_psk && !c.keepalive, "valores por defecto");
    { char b[45]; wg_clave_b64(c.pub_srv, b); OK(!strcmp(b, "1493vtFUbIfSpQKRBki/1d0YgWIQwMV4AQAvGxjCNVM="), "la clave vuelve igual en base64"); }
    /* ---- el de un router: minusculas, sin espacios, comentarios al final, PSK, MTU, keepalive y dos [Peer] */
    OK(lee(ROUTER, &c, e) == 0, e);
    OK(c.pref == 24 && c.dir[3] == 201 && c.hay_psk && c.keepalive == 25 && c.mtu == 1380, "router: Address/PSK/keepalive/MTU");
    OK(!strcmp(c.endpoint, "abc123.myfritz.net") && c.puerto == 51234, "Endpoint con nombre");
    OK(c.nperm == 2 && c.dns[3] == 1, "router: AllowedIPs (comentario al final) y DNS con un nombre detras");
    { char b[45]; wg_clave_b64(c.pub_srv, b); OK(!strcmp(b, "xTIBA5rboUvnH4htodjb6e697QjLERt1NAB4mZqp8Dg="), "solo cuenta el primer [Peer]"); }
    /* ---- escribir y volver a leer */
    {   struct wg_conf d; wg_conf_escribe(&c, t, sizeof t); OK(lee(t, &d, e) == 0, e);
        OK(!memcmp(c.priv, d.priv, 32) && !memcmp(c.pub_srv, d.pub_srv, 32) && !memcmp(c.psk, d.psk, 32) && d.hay_psk && d.puerto == c.puerto && d.nperm == c.nperm &&
           d.keepalive == 25 && !strcmp(d.endpoint, c.endpoint) && d.pref == 24, "escribir y leer da lo mismo"); }
    /* ---- errores claros */
    struct { const char *txt, *esp; } MAL[] = {
        { "[Peer]\nPublicKey = 1493vtFUbIfSpQKRBki/1d0YgWIQwMV4AQAvGxjCNVM=\nEndpoint = 1.2.3.4:5\nAllowedIPs = 0.0.0.0/0\n", "PrivateKey" },
        { "[Interface]\nPrivateKey = corta=\nAddress = 10.0.0.2/32\n", "PrivateKey no es" },
        { "[Interface]\nPrivateKey = +JfL6ZzgsJr5lwBpeEEPZrDtS7hsE2LZufMjkVZeMVE=\n[Peer]\nPublicKey = 1493vtFUbIfSpQKRBki/1d0YgWIQwMV4AQAvGxjCNVM=\nEndpoint = 1.2.3.4:5\nAllowedIPs = 0.0.0.0/0\n", "Address" },
        { "[Interface]\nPrivateKey = +JfL6ZzgsJr5lwBpeEEPZrDtS7hsE2LZufMjkVZeMVE=\nAddress = 10.0.0.2/32\n", "[Peer]" },
        { "[Interface]\nPrivateKey = +JfL6ZzgsJr5lwBpeEEPZrDtS7hsE2LZufMjkVZeMVE=\nAddress = 10.0.0.2/32\n[Peer]\nPublicKey = 1493vtFUbIfSpQKRBki/1d0YgWIQwMV4AQAvGxjCNVM=\nAllowedIPs = 0.0.0.0/0\n", "Endpoint" },
        { "[Interface]\nPrivateKey = +JfL6ZzgsJr5lwBpeEEPZrDtS7hsE2LZufMjkVZeMVE=\nAddress = 10.0.0.2/32\n[Peer]\nPublicKey = 1493vtFUbIfSpQKRBki/1d0YgWIQwMV4AQAvGxjCNVM=\nEndpoint = 1.2.3.4\nAllowedIPs = 0.0.0.0/0\n", "sin puerto" },
        { "[Interface]\nPrivateKey = +JfL6ZzgsJr5lwBpeEEPZrDtS7hsE2LZufMjkVZeMVE=\nAddress = 10.0.0.2/32\n[Peer]\nPublicKey = 1493vtFUbIfSpQKRBki/1d0YgWIQwMV4AQAvGxjCNVM=\nEndpoint = [2001:db8::1]:51820\nAllowedIPs = 0.0.0.0/0\n", "IPv6" },
        { "[Interface]\nPrivateKey = +JfL6ZzgsJr5lwBpeEEPZrDtS7hsE2LZufMjkVZeMVE=\nAddress = 10.0.0.2/32\n[Peer]\nPublicKey = 1493vtFUbIfSpQKRBki/1d0YgWIQwMV4AQAvGxjCNVM=\nEndpoint = 1.2.3.4:70000\nAllowedIPs = 0.0.0.0/0\n", "puerto imposible" },
        { "[Interface]\nPrivateKey = +JfL6ZzgsJr5lwBpeEEPZrDtS7hsE2LZufMjkVZeMVE=\nAddress = 10.0.0.2/32\n[Peer]\nPublicKey = 1493vtFUbIfSpQKRBki/1d0YgWIQwMV4AQAvGxjCNVM=\nEndpoint = 1.2.3.4:5\nAllowedIPs = ::/0\n", "AllowedIPs" },
        { "", "PrivateKey" }, { "basura sin secciones\n= = =\n", "PrivateKey" } };
    for (unsigned i = 0; i < sizeof MAL / sizeof MAL[0]; i++) { int r = lee(MAL[i].txt, &c, e); OK(r != 0 && strstr(e, MAL[i].esp), MAL[i].esp); }
    /* ---- base64 */
    {   uint8_t k[32], k2[32]; char b[45]; int bien = 1;
        for (int i = 0; i < 200; i++) { rng(k, 32); wg_clave_b64(k, b); if (strlen(b) != 44 || b[43] != '=' || wg_b64_clave(b, k2) || memcmp(k, k2, 32)) bien = 0; }
        OK(bien, "base64 ida y vuelta");
        OK(wg_b64_clave("1493vtFUbIfSpQKRBki/1d0YgWIQwMV4AQAvGxjCNVM", k) != 0 && wg_b64_clave("1493vtFUbIfSpQKRBki/1d0YgWIQwMV4AQAvGxjC*VM=", k) != 0, "base64 mala"); }
    /* ---- la decision de ruta */
    {   lee(ROUTER, &c, e);   /* AllowedIPs 192.168.178.0/24 y 0.0.0.0/0 */
        uint8_t srv[4] = { 85, 1, 2, 3 }, yo[4] = { 192, 168, 1, 50 }, m24[4] = { 255, 255, 255, 0 };
        uint8_t inter[4] = { 142, 250, 1, 1 }, casa[4] = { 192, 168, 1, 7 }, otra[4] = { 192, 168, 178, 20 }, bc[4] = { 255, 255, 255, 255 }, mc[4] = { 224, 0, 0, 251 }, lo[4] = { 127, 0, 0, 1 };
        OK(wg_decide(&c, srv, yo, m24, inter) == 1, "internet por el tunel");
        OK(wg_decide(&c, srv, yo, m24, srv) == 0, "el servidor de la VPN, directo");
        OK(wg_decide(&c, srv, yo, m24, casa) == 0, "la red de casa, directa (0.0.0.0/0 no la tapa)");
        OK(wg_decide(&c, srv, yo, m24, otra) == 1, "la red remota (192.168.178.0/24) por el tunel");
        OK(!wg_decide(&c, srv, yo, m24, bc) && !wg_decide(&c, srv, yo, m24, mc) && !wg_decide(&c, srv, yo, m24, lo), "difusion, multidifusion y 127/8 directos");
        uint8_t yo2[4] = { 192, 168, 178, 5 };   /* la red local es la misma que la remota y AllowedIPs la nombra con su mascara */
        OK(wg_decide(&c, srv, yo2, m24, otra) == 1, "AllowedIPs que nombra la red local con su mascara: por el tunel");
        lee(MULLVAD, &c, e); c.nperm = 1; c.perm[0].ip[0] = 10; c.perm[0].ip[1] = 64; c.perm[0].ip[2] = 0; c.perm[0].ip[3] = 0; c.perm[0].pref = 16;
        OK(wg_decide(&c, srv, yo, m24, inter) == 0 && wg_decide(&c, srv, yo, m24, (uint8_t[4]){ 10, 64, 200, 1 }) == 1, "solo algunas redes: lo demas directo");
        OK(wg_permitida(&c, (uint8_t[4]){ 10, 64, 1, 1 }) && !wg_permitida(&c, (uint8_t[4]){ 10, 65, 1, 1 }), "wg_permitida"); }
    /* ---- perfiles */
    {   struct wg_perfil p[3], q[WG_PERF_MAX]; memset(p, 0, sizeof p);
        strcpy(p[0].nombre, "Casa"); strcpy(p[0].conf, MULLVAD); strcpy(p[1].nombre, "Oficina de Ana"); strcpy(p[1].conf, "[Interface]\nPrivateKey = x\n");
        static char b[8192]; wg_perfiles_escribe(p, 2, b, sizeof b);
        int k = wg_perfiles_lee(b, q, WG_PERF_MAX);
        OK(k == 2 && !strcmp(q[0].nombre, "Casa") && !strcmp(q[1].nombre, "Oficina de Ana"), "perfiles: nombres");
        OK(lee(q[0].conf, &c, e) == 0 && c.dir[1] == 64, "perfiles: el .conf sobrevive (sin los \\r)");
        OK(wg_perfiles_lee("", q, 4) == 0 && wg_perfiles_lee("basura\n### \n", q, 4) == 1, "perfiles: vacio y nombre vacio");
        char nm[48]; wg_nombre_de_ruta("/home/ana/mullvad-es-mad-wg-001.conf", nm, sizeof nm); OK(!strcmp(nm, "mullvad-es-mad-wg-001"), "nombre del archivo");
        wg_nombre_de_ruta("wg0.CONF", nm, sizeof nm); OK(!strcmp(nm, "wg0"), "nombre sin .conf (mayusculas)"); }
    /* ---- transporte: sellar, abrir, desorden, repeticiones, manipulacion */
    {   static struct wg a, b; par(&a, &b, 0x11111111u, 0x22222222u);
        uint8_t ip[1500], m[1600], o[1600]; uint32_t on;
        int len = paquete(ip, 84, 1);
        int k = wg_cifra(&a, ip, len, 2000, m, sizeof m);
        OK(k == 32 + 96 && m[0] == 4 && (k - 32) % 16 == 0, "relleno a 16");
        OK(wg_recibe(&b, m, k, 2000, o, &on) == WG_IP && on == 84 && !memcmp(o, ip, 84), "llega igual");
        OK(wg_recibe(&b, m, k, 2001, o, &on) == WG_NADA, "repetido: fuera");
        static uint8_t guard[40][1600]; int gl[40];
        for (int i = 0; i < 40; i++) { paquete(ip, 60 + i, (uint8_t)i); gl[i] = wg_cifra(&a, ip, 60 + i, 2002, guard[i], sizeof guard[i]); }
        int bien = 1; for (int i = 39; i >= 0; i--) if (wg_recibe(&b, guard[i], gl[i], 2003, o, &on) != WG_IP || on != (uint32_t)(60 + i)) bien = 0;
        OK(bien, "en desorden: todos llegan");
        bien = 1; for (int i = 0; i < 40; i++) if (wg_recibe(&b, guard[i], gl[i], 2004, o, &on) != WG_NADA) bien = 0;
        OK(bien, "en desorden y repetidos: ninguno pasa dos veces");
        /* uno muy viejo (mas de 1024 por detras) */
        uint8_t viejo[1600]; paquete(ip, 60, 9); int lv = wg_cifra(&a, ip, 60, 2005, viejo, sizeof viejo);
        for (int i = 0; i < 1100; i++) { paquete(ip, 40, 3); int z = wg_cifra(&a, ip, 40, 2006, m, sizeof m); wg_recibe(&b, m, z, 2006, o, &on); }
        OK(wg_recibe(&b, viejo, lv, 2007, o, &on) == WG_NADA, "demasiado viejo: fuera");
        paquete(ip, 200, 5); k = wg_cifra(&a, ip, 200, 2008, m, sizeof m);
        uint8_t mm[1600]; bien = 1;
        for (int i = 0; i < k; i++) { memcpy(mm, m, k); mm[i] ^= 0x20; int r = wg_recibe(&b, mm, k, 2008, o, &on); if (i >= 8 && r != WG_NADA) bien = 0; if (i >= 4 && i < 8 && r != WG_NADA) bien = 0; }
        OK(bien, "un bit cambiado en cualquier sitio: fuera");
        OK(wg_recibe(&b, m, k, 2008, o, &on) == WG_IP, "el original si pasa (la manipulacion no movio la ventana)");
        /* keepalive: 0 bytes */
        k = wg_cifra(&a, ip, 0, 2009, m, sizeof m); OK(k == 32 && wg_recibe(&b, m, k, 2009, o, &on) == WG_NADA && on == 0, "keepalive");
        /* paquete demasiado grande para el MTU */
        OK(wg_cifra(&a, ip, WG_MTU + 1, 2010, m, sizeof m) < 0, "mas que el MTU: no");
        paquete(ip, WG_MTU, 1); k = wg_cifra(&a, ip, WG_MTU, 2010, m, sizeof m); OK(k == 32 + WG_MTU && wg_recibe(&b, m, k, 2010, o, &on) == WG_IP && on == WG_MTU, "justo el MTU (sin relleno de mas)");
        /* in situ (ip == out) */
        paquete(m, 100, 4); memcpy(ip, m, 100); k = wg_cifra(&a, m, 100, 2011, m, sizeof m); OK(k > 0 && wg_recibe(&b, m, k, 2011, o, &on) == WG_IP && !memcmp(o, ip, 100), "cifrar en el mismo buffer");
        /* otro destinatario (id) */
        paquete(ip, 60, 1); k = wg_cifra(&a, ip, 60, 2012, m, sizeof m); m[4] ^= 1; OK(wg_recibe(&b, m, k, 2012, o, &on) == WG_NADA, "otro id: fuera");
        /* caducidad: pasado RECHAZO (180 s) no se usa la sesion */
        paquete(ip, 60, 1); OK(wg_cifra(&a, ip, 60, 1000 + 180001, m, sizeof m) < 0, "sesion caducada: no se cifra");
        /* origen fuera de AllowedIPs */
        {   static struct wg x, y; par(&x, &y, 5, 6); y.c.nperm = 1; y.c.perm[0].ip[0] = 10; y.c.perm[0].ip[1] = 0; y.c.perm[0].ip[2] = 0; y.c.perm[0].ip[3] = 0; y.c.perm[0].pref = 8;
            paquete(ip, 60, 1); k = wg_cifra(&x, ip, 60, 2000, m, sizeof m); OK(wg_recibe(&y, m, k, 2000, o, &on) == WG_NADA, "origen (8.8.8.8) fuera de AllowedIPs: fuera"); }
        /* paquete IP con longitud mentirosa */
        paquete(ip, 60, 1); ip[2] = 5; ip[3] = 0xDC; k = wg_cifra(&a, ip, 60, 2013, m, sizeof m); OK(wg_recibe(&b, m, k, 2013, o, &on) == WG_NADA, "longitud IP mayor que lo recibido: fuera");
        /* la anterior sigue valiendo tras una renovacion (paquetes en vuelo) */
        uint8_t envuelo[1600]; paquete(ip, 60, 2); int le = wg_cifra(&a, ip, 60, 2014, envuelo, sizeof envuelo);
        b.anterior = b.actual; memset(&b.actual, 0, sizeof b.actual); b.actual.valido = 1; b.actual.id_local = 99; b.actual.t_creado = 2014;
        OK(wg_recibe(&b, envuelo, le, 2015, o, &on) == WG_IP, "la sesion anterior sigue valiendo"); }
    /* ---- temporizadores */
    {   static struct wg a, b; par(&a, &b, 1, 2); a.c.keepalive = 25; a.t_env = 1000;
        OK(wg_tarea(&a, 1000 + 1000) == WG_T_NADA, "recien creada: nada");
        OK(wg_tarea(&a, 1000 + 26000) == WG_T_KEEPALIVE, "keepalive persistente a los 25 s");
        a.t_env = 1000 + 26000;
        OK(wg_tarea(&a, 1000 + 120000) == WG_T_SALUDO, "renovar a los 120 s");
        uint8_t m[148], tai[12]; wg_tai64n(1700000000, 0, tai); wg_saludo(&a, 1000 + 120000, tai, m);
        OK(m[0] == 1 && a.hs_activo, "saludo en marcha");
        OK(wg_tarea(&a, 1000 + 121000) == WG_T_NADA, "saludo en marcha: esperar");
        OK(wg_tarea(&a, 1000 + 125001) == WG_T_SALUDO, "sin respuesta en 5 s: otro saludo");
        static struct wg z; struct wg_conf cc; lee(MULLVAD, &cc, e); wg_inicia(&z, &cc, rng);
        OK(wg_tarea(&z, 5) == WG_T_SALUDO, "sin sesion: saludo");
        b.t_rec = 3000; b.t_env = 1000; b.c.keepalive = 0;
        OK(wg_tarea(&b, 13001) == WG_T_KEEPALIVE, "keepalive pasivo: recibio y no contesto en 10 s");
        uint8_t t1[12], t2[12]; wg_tai64n(1700000000, 999999999, t1); wg_tai64n(1700000001, 0, t2);
        OK(memcmp(t1, t2, 12) < 0 && t1[0] == 0x40, "TAI64N crece y empieza por 0x40"); }
    /* ---- basura al azar: ni respuestas falsas ni paquetes (ASan vigila la memoria) */
    {   static struct wg a; struct wg_conf cc; lee(MULLVAD, &cc, e); wg_inicia(&a, &cc, rng);
        uint8_t m[148], tai[12]; wg_tai64n(1700000000, 0, tai); wg_saludo(&a, 10, tai, m);
        int raros = 0; uint8_t d[2000], o[2000]; uint32_t on;
        for (int i = 0; i < 200000; i++) {
            int len; rng((uint8_t *)&len, 2); len &= 2047; if (len > 1600) len = len % 200;
            rng(d, len);
            if (len >= 4) { d[0] = (uint8_t)(1 + (d[0] & 3)); d[1] = d[2] = d[3] = 0; }
            if (i % 3 == 0 && len >= 12) { d[0] = 2; memcpy(d + 8, m + 4, 4); len = 92; }   /* respuesta con nuestro id: debe fallar mac1 */
            int r = wg_recibe(&a, d, len, 20, o, &on);
            if (r != WG_NADA) raros++;
        }
        OK(raros == 0 && a.hs_activo && !a.actual.valido, "200000 paquetes de basura: nada pasa y el saludo sigue esperando"); }
    printf("%d comprobaciones, %d fallos\n", n, fallos);
    return fallos != 0;
}
