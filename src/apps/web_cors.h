/* SOMA_390_NAVEGADOR_ORIGEN: lo que una pagina puede pedir y leer de otros sitios. Funciones puras (tests/test_web_origen_390.c).
 *
 * 1. Mismo origen para fetch y XMLHttpRequest (como cualquier navegador desde 2009). Antes, una pagina cualquiera (malo.example)
 *    podia hacer fetch('https://tu-banco.example/cuenta') y LEER la respuesta, y la peticion llevaba las cookies de tu sesion en ese
 *    sitio (el tarro de cookies es uno para todo el navegador). Ahora, a otro origen:
 *      - la peticion va SIN cookies salvo que la pagina las pida (credentials: 'include' o xhr.withCredentials = true), y con la
 *        cabecera Origin;
 *      - la pagina solo ve la respuesta si el servidor la autoriza: Access-Control-Allow-Origin: * (sin cookies) o su origen exacto
 *        (y, con cookies, Access-Control-Allow-Credentials: true). Si no, fetch falla con TypeError, como en Chrome y Firefox.
 *    SOMA no envia las cabeceras que la pagina pone con setRequestHeader/headers (solo Content-Type), asi que no hay peticiones
 *    "no simples" y no hace falta la consulta previa (OPTIONS).
 *
 * 2. Una pagina de Internet no pide nada a la red local (Private Network Access de Chrome). Antes, cualquier pagina podia cargar
 *    <img src="http://192.168.1.1/..."> o hacer fetch a tu router, a tu NAS o al panel de SOMA en 127.0.0.1, con tu navegador como
 *    puente. Ahora un subrecurso (imagen, script, estilo, fetch, XHR) cuyo destino es una direccion privada solo se carga si la
 *    propia pagina tambien es de la red local. Escribir la direccion en la barra (o seguir un enlace) sigue funcionando. */
#ifndef SOMA_WEB_CORS_H
#define SOMA_WEB_CORS_H
#include <stdint.h>

static inline int wc_low(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static inline int wc_ieq(const char *a, const char *b)
{
    if (!a || !b) return 0;
    while (*a && *b && wc_low((unsigned char)*a) == wc_low((unsigned char)*b)) { a++; b++; }
    return *a == 0 && *b == 0;
}

/* 1 si la direccion IPv4 no es de Internet: 0/8, 10/8, 100.64/10 (CGNAT), 127/8, 169.254/16, 172.16/12, 192.168/16 */
static inline int web_ip_privada(const uint8_t ip[4])
{
    if (ip[0] == 0 || ip[0] == 10 || ip[0] == 127) return 1;
    if (ip[0] == 100 && (ip[1] & 0xC0) == 64) return 1;
    if (ip[0] == 169 && ip[1] == 254) return 1;
    if (ip[0] == 172 && (ip[1] & 0xF0) == 16) return 1;
    if (ip[0] == 192 && ip[1] == 168) return 1;
    return 0;
}

/* Lee una IPv4 en notacion decimal con puntos (exactamente cuatro numeros de 0 a 255). 1 = valida. */
static inline int web_ip_literal(const char *h, uint8_t ip[4])
{
    if (!h) return 0;
    for (int i = 0; i < 4; i++) {
        int v = 0, n = 0;
        while (*h >= '0' && *h <= '9') { v = v * 10 + (*h - '0'); h++; if (++n > 3 || v > 255) return 0; }
        if (!n) return 0;
        ip[i] = (uint8_t)v;
        if (i < 3) { if (*h != '.') return 0; h++; }
    }
    return *h == 0;
}

/* 1 si el NOMBRE de host ya dice que es la red local, sin resolverlo: localhost (y *.localhost), una IPv4 privada escrita tal cual
 * o la IPv6 de bucle local. Los nombres normales se juzgan por la direccion a la que resuelven (web_net.c). */
static inline int web_host_privado(const char *host)
{
    uint8_t ip[4];
    if (!host || !*host) return 0;
    if (wc_ieq(host, "localhost") || wc_ieq(host, "[::1]") || wc_ieq(host, "::1")) return 1;
    {   /* *.localhost */
        const char *e = host; while (*e) e++;
        if (e - host > 10 && wc_ieq(e - 10, ".localhost")) return 1;
    }
    return web_ip_literal(host, ip) && web_ip_privada(ip);
}

/* El host de una URL http(s) ("https://usuario@Host.example:8443/x" -> "host.example"; "[::1]" con corchetes), en minusculas.
 * 1 = hay host. No usa la pila (el analizador completo, wn_url_parse, lleva la URL entera). */
static inline int web_url_host(const char *url, char *out, unsigned cap)
{
    if (!url || !out || cap < 2) return 0;
    out[0] = 0;
    const char *p = url;
    while (*p && *p != ':' && *p != '/') p++;
    if (p[0] != ':' || p[1] != '/' || p[2] != '/') return 0;
    p += 3;
    const char *e = p; while (*e && *e != '/' && *e != '?' && *e != '#') e++;
    for (const char *q = p; q < e; q++) if (*q == '@') p = q + 1;                /* sin usuario:clave@ */
    const char *f = p;
    if (*f == '[') { while (f < e && *f != ']') f++; if (f < e) f++; }
    else while (f < e && *f != ':') f++;
    unsigned n = (unsigned)(f - p);
    if (n == 0 || n + 1 > cap) return 0;
    for (unsigned i = 0; i < n; i++) out[i] = (char)wc_low((unsigned char)p[i]);
    out[n] = 0;
    return 1;
}

/* 1 si dos origenes (esquema://host[:puerto], como los da wn_url_origin) son el mismo. Vacio = no es un origen web. */
static inline int web_mismo_origen(const char *a, const char *b) { return a && b && a[0] && wc_ieq(a, b); }

/* 1 si la pagina de origen `origen` puede leer una respuesta de otro origen con estas cabeceras. `acao` = valor de
 * Access-Control-Allow-Origin ("" si no vino), `acac` = 1 si vino Access-Control-Allow-Credentials: true, `con_cookies` = la
 * peticion llevaba credenciales. */
static inline int web_cors_permite(const char *origen, const char *acao, int acac, int con_cookies)
{
    if (!acao || !acao[0] || !origen || !origen[0]) return 0;
    const char *v = acao; while (*v == ' ' || *v == '\t') v++;
    char t[200]; unsigned n = 0;
    while (v[n] && v[n] != ' ' && v[n] != '\t' && v[n] != '\r' && v[n] != '\n' && n + 1 < sizeof t) { t[n] = v[n]; n++; }
    t[n] = 0;
    while (n > 1 && t[n - 1] == '/') t[--n] = 0;                                 /* "https://a.example/" == "https://a.example" */
    if (t[0] == '*' && t[1] == 0) return !con_cookies;                           /* el comodin no vale con cookies */
    if (!wc_ieq(t, origen)) return 0;
    return !con_cookies || acac;
}

/* 1 si una pagina con estos datos puede pedir un subrecurso a un destino de la red local. doc_es_web = la pagina es http(s);
 * doc_privada = la pagina misma se cargo de la red local. */
static inline int web_red_local_permitida(int doc_es_web, int doc_privada) { return !doc_es_web || doc_privada; }
#endif
