/* SOMA_432_NOTICIAS_ENLACE: la direccion de la noticia en el medio y no la de Google Noticias (src/apps/noticias_rss.c) */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "noticias_rss.h"

static int g_n, g_mal;
#define CK(c) do { g_n++; if (!(c)) { g_mal++; printf("FALLO linea %d: %s\n", __LINE__, #c); } } while (0)
static struct nt_item it[16];

/* id antiguo: 08 13 22 <largo> <direccion> d2 01 00 */
#define VIEJO "CBMiNWh0dHBzOi8vd3d3LmVsbXVuZG8uZXMvZXNwYW5hLzIwMjYvMTEvMzAvNjc0NWFiYy5odG1s0gEA"
/* id antiguo con largo de dos bytes (207) */
#define VIEJO2 "CBMizwFodHRwczovL3d3dy5sYXZhbmd1YXJkaWEuY29tL2ludGVybmFjaW9uYWwvMjAyNjExMzAvYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFh" \
    "YWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFh" \
    "YWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhLmh0bWw"
/* id nuevo (el de la documentacion de batchexecute): no lleva la direccion */
#define NUEVO "CBMiqwFBVV95cUxNMTRqdUZpNl9hQldXbGo2YVVLOGFQdkFLYldlMUxUVlNEaElsYjRRODVUMkF3R1RYdWxvT1NoVzdUYS0xSHg3eVdpTjdVODQ5cVJJLWt4dk9vZFBScVp2ZmpzQXZZRy1ncDM5c2tRbXBVVHVrQnpmMGVrQXNkQVItV3h4dVQ1V1BTbjhnM3k2ZUdPdnhVOFk1NmllN"

static const char FEED[] =
    "<rss><channel><title>Titulares principales - Google Noticias</title>"
    "<item><title>Titular viejo - El Mundo</title><link>https://news.google.com/rss/articles/" VIEJO "?oc=5</link>"
    "<pubDate>Mon, 30 Nov 2026 10:00:00 GMT</pubDate><source url=\"https://www.elmundo.es\">El Mundo</source></item>"
    "<item><title>Titular nuevo - EL PA\303\215S</title><link>https://news.google.com/rss/articles/" NUEVO "?oc=5</link>"
    "<pubDate>Mon, 30 Nov 2026 11:00:00 GMT</pubDate><source url=\"https://elpais.com\">EL PA\303\215S</source></item>"
    "<item><title>Titular largo - ABC</title><link>https://news.google.com/rss/articles/" NUEVO "0gG" NUEVO "?oc=5</link></item>"
    "</channel></rss>";

static const char HTML[] =
    "<!doctype html><html><body><c-wiz jsrenderer=\"x\"><div jscontroller=\"aLI87\" data-n-a-id=\"" NUEVO "\" "
    "data-n-a-sg=\"AZ5r3eQx_-9\" data-n-a-ts=\"1764512345\" data-n-vm=\"1\"></div></c-wiz></body></html>";

static const char RESP[] =
    ")]}'\n\n123\n"
    "[[\"wrb.fr\",\"Fbv4je\",\"[\\\"garturlres\\\",\\\"https://elpais.com/espana/2026-11-30/ley.html?utm\\\\u003d1\\\\u0026a\\\\u003db\\\",1]\",null,null,null,\"generic\"],"
    "[\"di\",42],[\"af.httprm\",41,\"-1234\",3]]\n25\n[[\"e\",4,null,null,180]]\n";

static const char CUERPO[] =
    "f.req=%5B%5B%5B%22Fbv4je%22%2C%22%5B%5C%22garturlreq%5C%22%2C%5B%5B%5C%22X%5C%22%2C%5C%22X%5C%22%2C%5B%5C%22X%5C%22%2C%5C%22X%5C%22%5D%2C"
    "null%2Cnull%2C1%2C1%2C%5C%22US%3Aen%5C%22%2Cnull%2C1%2Cnull%2Cnull%2Cnull%2Cnull%2Cnull%2C0%2C1%5D%2C%5C%22X%5C%22%2C%5C%22X%5C%22%2C1%2C"
    "%5B1%2C1%2C1%5D%2C1%2C1%2Cnull%2C0%2C0%2Cnull%2C0%5D%2C%5C%22CBMiAU_yqLtest-_1%5C%22%2C1764512345%2C%5C%22AZ5r3eQx_-9%5C%22%5D%22%2Cnull%2C"
    "%22generic%22%5D%5D%5D";

int main(void)
{
    static char id[NT_GN_ID], u[NT_URL], sg[NT_GN_SG], ts[NT_GN_TS], b[8192];
    /* el id */
    CK(nt_gn_id("https://news.google.com/rss/articles/" NUEVO "?oc=5", id, sizeof id) && !strcmp(id, NUEVO));
    CK(nt_gn_id("https://news.google.com/articles/CBMiABCDEFGH", id, sizeof id) && !strcmp(id, "CBMiABCDEFGH"));
    CK(nt_gn_id("https://news.google.com/read/CBMiABCDEFGH?hl=es", id, sizeof id) && !strcmp(id, "CBMiABCDEFGH"));
    CK(!nt_gn_id("https://elpais.com/rss/articles/CBMiABCDEFGH", id, sizeof id) && !id[0]);
    CK(!nt_gn_id("https://news.google.com.evil.example/rss/articles/CBMiABCDEFGH", id, sizeof id));
    CK(!nt_gn_id("https://news.google.com/rss/articles/CBMi\"><script>", id, sizeof id));
    CK(!nt_gn_id("https://news.google.com/rss/search?q=x", id, sizeof id));
    CK(!nt_gn_id("https://news.google.com/rss/articles/" NUEVO, id, 20));                 /* no cabe: nada */
    /* ids antiguos: la direccion va dentro */
    CK(nt_gn_directo(VIEJO, u, sizeof u) && !strcmp(u, "https://www.elmundo.es/espana/2026/11/30/6745abc.html"));
    CK(nt_gn_directo(VIEJO2, u, sizeof u) && strlen(u) == 207 && !strncmp(u, "https://www.lavanguardia.com/", 29));
    CK(!nt_gn_directo(VIEJO2, u, 100) && !u[0]);                                           /* no cabe */
    CK(!nt_gn_directo(NUEVO, u, sizeof u) && !u[0]);
    CK(!nt_gn_directo("CBMiAAA", u, sizeof u) && !nt_gn_directo("", u, sizeof u) && !nt_gn_directo("@@@@", u, sizeof u));
    /* al leer el canal ya se pone la del medio cuando se puede */
    int n = nt_rss(FEED, sizeof FEED - 1, it, 16, 0);
    CK(n == 3);
    CK(!strcmp(it[0].url, "https://www.elmundo.es/espana/2026/11/30/6745abc.html") && !strcmp(it[0].fuente, "El Mundo"));
    CK(!strcmp(it[1].url, "https://news.google.com/rss/articles/" NUEVO "?oc=5"));      /* entero: 320 lo cortaba */
    CK(!strcmp(it[2].url, "https://news.google.com/rss/articles/" NUEVO "0gG" NUEVO "?oc=5") && strlen(it[2].url) > 400);   /* con 320 se cortaba */
    /* pagina del articulo y firma */
    CK(nt_gn_pagina(NUEVO, u, sizeof u) && !strcmp(u, "https://news.google.com/rss/articles/" NUEVO "?hl=es&gl=ES&ceid=ES:es"));
    CK(!nt_gn_pagina("a/b", u, sizeof u) && !nt_gn_pagina(NUEVO, u, 40));
    CK(nt_gn_firma(HTML, sizeof HTML - 1, sg, sizeof sg, ts, sizeof ts) && !strcmp(sg, "AZ5r3eQx_-9") && !strcmp(ts, "1764512345"));
    CK(!nt_gn_firma("<div data-n-a-sg=\"abc\"></div>", (uint32_t)strlen("<div data-n-a-sg=\"abc\"></div>"), sg, sizeof sg, ts, sizeof ts) && !sg[0] && !ts[0]);
    { const char *t = "<div data-n-a-sg=\"a\\\"b\" data-n-a-ts=\"12\"></div>"; CK(!nt_gn_firma(t, (uint32_t)strlen(t), sg, sizeof sg, ts, sizeof ts)); }
    { const char *t = "<p data-n-a-ts=\"x1\"> <div data-n-a-sg='Q1' data-n-a-ts='77'>"; CK(nt_gn_firma(t, (uint32_t)strlen(t), sg, sizeof sg, ts, sizeof ts) && !strcmp(sg, "Q1") && !strcmp(ts, "77")); }
    /* peticion: igual que la de googlenewsdecoder (json.dumps y quote de Python) */
    uint32_t k = nt_gn_peticion("CBMiAU_yqLtest-_1", "1764512345", "AZ5r3eQx_-9", b, sizeof b);
    CK(k == sizeof CUERPO - 1 && !strcmp(b, CUERPO));
    CK(!nt_gn_peticion("CBMi\"x", "1", "s", b, sizeof b) && !nt_gn_peticion("CBMi", "1a", "s", b, sizeof b) && !nt_gn_peticion("CBMi", "1", "s&x", b, sizeof b));
    CK(!nt_gn_peticion("CBMiAU_yqLtest-_1", "1764512345", "AZ5r3eQx_-9", b, 100) && !b[0]);
    /* respuesta */
    CK(nt_gn_respuesta(RESP, sizeof RESP - 1, u, sizeof u) && !strcmp(u, "https://elpais.com/espana/2026-11-30/ley.html?utm=1&a=b"));
    CK(!nt_gn_respuesta(")]}'\n[[\"wrb.fr\",\"Fbv4je\",null,null,null,[3],\"generic\"]]", 50, u, sizeof u) && !u[0]);
    {   static const char R2[] = "[[\"wrb.fr\",\"Fbv4je\",\"[\\\"garturlres\\\",\\\"https://news.google.com/x\\\",1]\"]]";   /* otra vez Google: no */
        CK(!nt_gn_respuesta(R2, sizeof R2 - 1, u, sizeof u)); }
    {   static const char R3[] = "[[\"wrb.fr\",\"Fbv4je\",\"[\\\"garturlres\\\",\\\"javascript:alert(1)\\\",1]\"]]";
        CK(!nt_gn_respuesta(R3, sizeof R3 - 1, u, sizeof u)); }
    {   static const char R4[] = "[[\"wrb.fr\",\"Fbv4je\",\"[\\\"garturlres\\\",\\\"https://a.example/b c\\\",1]\"]]";   /* espacio: no */
        CK(!nt_gn_respuesta(R4, sizeof R4 - 1, u, sizeof u)); }
    CK(nt_url_medio("https://a.example/x") && !nt_url_medio("https:///x") && !nt_url_medio("ftp://a") && !nt_url_medio("https://a.example/\x01"));
    /* hostil: nada se sale (con ASan) */
    static char h[6000];
    uint32_t x = 361;
    static const char *const P[] = { "data-n-a-sg=\"", "data-n-a-ts=\"", "\"", "'", "\"[\\\"garturlres\\\",\\\"", "\\\"", "\\\\u003d", "\\u00",
        "https://", "CBMi", "\\", "]", "[", ",", "=", "0", "a" };
    for (int r = 0; r < 20000; r++) {
        uint32_t L = 0, lim = 1 + (x % (sizeof h - 1));
        while (L < lim) {
            x = x * 1103515245u + 12345u;
            if ((x >> 16) % 3) { const char *p = P[(x >> 8) % (sizeof P / sizeof P[0])]; while (*p && L < lim) h[L++] = *p++; }
            else h[L++] = (char)(x >> 20);
        }
        h[L] = 0;
        if (nt_gn_firma(h, L, sg, sizeof sg, ts, sizeof ts) && (strlen(sg) >= sizeof sg || strlen(ts) >= sizeof ts)) { CK(0); break; }
        if (nt_gn_respuesta(h, L, u, sizeof u) && !nt_url_medio(u)) { CK(0); break; }
        (void)nt_gn_directo(h, u, sizeof u);
        (void)nt_gn_id(h, id, sizeof id);
    }
    printf("test_noticias_432: %d comprobaciones, %d fallos\n", g_n, g_mal);
    return g_mal != 0;
}
