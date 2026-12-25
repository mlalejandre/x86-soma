/* SOMA_353_CACHE_HTTP: que se guarda (wn_cache_secs, con bloques de cabeceras reales) y como se sirve (web_hcache.c: frescura,
 * tope de memoria, la menos usada fuera, clave URL + binario, limite del que pide). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "web_net.h"
#include "web_hcache.h"
void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
static uint64_t reloj = 1000000;
uint64_t web_now_ms(void) { return reloj; }
void web_yield(void) {}
uint32_t web_stack_left(void) { return 1024u * 1024u; }
static int checks, fails;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO: %s (linea %d)\n", m, __LINE__); } } while (0)
static int32_t secs(const char *h, int status) { return wn_cache_secs(h, (uint32_t)strlen(h), status); }
static struct wn_resp resp(const char *body, int32_t cache_s)
{
    struct wn_resp r; memset(&r, 0, sizeof r); r.status = 200; r.len = (uint32_t)strlen(body); r.body = (char *)malloc(r.len + 1); memcpy(r.body, body, r.len + 1);
    strcpy(r.ctype, "text/css"); strcpy(r.charset, "utf-8"); strcpy(r.final_url, "https://cdn.example/final.css"); r.cache_s = cache_s; return r;
}
int main(void)
{
    /* --- que se puede guardar --- */
    CK(secs("HTTP/1.1 200 OK\r\ncontent-type: application/javascript\r\ncache-control: public, max-age=31536000, immutable\r\nvary: Accept-Encoding\r\nage: 158543\r\n\r\n", 200) == 31536000 - 158543,
       "20minutos global.bundle.js: un ano menos Age");
    CK(secs("HTTP/1.1 200 OK\r\nCache-Control: max-age=7200, public\r\nAge: 1422\r\n\r\n", 200) == 7200 - 1422, "loader.js: 2 h menos Age");
    CK(secs("HTTP/1.1 200 OK\r\ncache-control: public, max-age=0, s-maxage=15, stale-while-revalidate=5\r\nvary: Accept-Encoding\r\n\r\n", 200) == 0, "max-age=0 (la portada): no");
    CK(secs("HTTP/1.1 200 OK\r\ncache-control: public, s-maxage=600\r\n\r\n", 200) == 0, "solo s-maxage (cache compartida): no");
    CK(secs("HTTP/1.1 200 OK\r\ncache-control: max-age=600\r\nset-cookie: a=b; Path=/\r\n\r\n", 200) == 600, "con Set-Cookie: si (SOMA_1105: la galleta ya se ha apuntado)");
    CK(secs("HTTP/1.1 200 OK\r\ncache-control: max-age=600\r\nX-Soma-Set-Cookie: a=b\r\n\r\n", 200) == 600, "con cookie de la pasarela: si");
    CK(secs("HTTP/1.1 200 OK\r\ncache-control: max-age=600, no-store\r\n\r\n", 200) == 0, "no-store: no");
    CK(secs("HTTP/1.1 200 OK\r\ncache-control: no-cache, max-age=600\r\n\r\n", 200) == 0, "no-cache (habria que revalidar): no");
    CK(secs("HTTP/1.1 200 OK\r\ncache-control: no-cache=\"set-cookie\", max-age=600\r\n\r\n", 200) == 0, "no-cache con campos: no");
    CK(secs("HTTP/1.1 200 OK\r\ncache-control: max-age=600\r\nvary: Accept-Encoding, User-Agent\r\n\r\n", 200) == 600, "Vary: User-Agent: si (siempre es el mismo)");
    CK(secs("HTTP/1.1 200 OK\r\ncache-control: max-age=600\r\nvary: cookie\r\n\r\n", 200) == 0, "Vary: Cookie: no");
    CK(secs("HTTP/1.1 200 OK\r\ncache-control: max-age=600\r\nVary: Accept-Encoding\r\n\r\n", 200) == 600, "Vary: Accept-Encoding: si");
    CK(secs("HTTP/1.1 200 OK\r\ncache-control: max-age=600\r\nage: 700\r\n\r\n", 200) == 0, "ya caducada en la CDN: no");
    CK(secs("HTTP/1.1 404 Not Found\r\ncache-control: max-age=600\r\n\r\n", 404) == 0, "404: no");
    CK(secs("HTTP/1.1 200 OK\r\ncontent-type: text/css\r\n\r\n", 200) == 0, "sin Cache-Control: no");
    CK(secs("HTTP/1.1 200 OK\r\ncache-control: no-store\r\nX-Soma-Status: 200\r\n\r\n", 200) == 0, "respuesta de la pasarela (no-store): no");
    CK(secs("HTTP/1.1 200 OK\r\nCACHE-CONTROL: MAX-AGE=60\r\n\r\n", 200) == 60, "mayusculas");
    CK(secs("HTTP/1.1 200 OK\r\ncache-control: max-age=99999999999999\r\n\r\n", 200) > 0, "max-age enorme: sin desbordar");

    /* SOMA_1105_CACHE: Expires, la decima parte de la edad, con que preguntar despues y de que depende */
    struct wn_fresca f; const char *c;
#define LEE(t) (c = "HTTP/1.1 200 OK\r\n" t "\r\n", wn_cache_lee(c, (uint32_t)strlen(c), 200, &f), f)
    CK(LEE("Date: Fri, 25 Dec 2026 10:00:00 GMT\r\nExpires: Fri, 25 Dec 2026 11:00:00 GMT\r\nAge: 600\r\n").secs == 3000, "Expires menos Date menos Age");
    CK(LEE("Date: Fri, 25 Dec 2026 10:00:00 GMT\r\nExpires: 0\r\nLast-Modified: Fri, 25 Dec 2020 10:00:00 GMT\r\n").secs == 0 && f.modif[0], "Expires: 0 es caducada, aunque haya fecha");
    CK(LEE("Date: Fri, 25 Dec 2026 10:00:00 GMT\r\nExpires: Fri, 25 Dec 2027 10:00:00 GMT\r\nCache-Control: max-age=60\r\n").secs == 60, "max-age manda sobre Expires");
    CK(LEE("Date: Fri, 25 Dec 2026 10:00:00 GMT\r\nLast-Modified: Tue, 15 Dec 2026 10:00:00 GMT\r\n").secs == 86400, "sin nada: la decima parte de diez dias");
    CK(LEE("Date: Fri, 25 Dec 2026 10:00:00 GMT\r\nLast-Modified: Tue, 15 Dec 2015 10:00:00 GMT\r\n").secs == 7 * 86400, "y como mucho una semana");
    CK(LEE("Date: Fri, 25 Dec 2026 10:00:00 GMT\r\nLast-Modified: Tue, 15 Dec 2015 10:00:00 GMT\r\nCache-Control: no-cache\r\nETag: \"a,b\"\r\n").secs == 0 && !f.no && !strcmp(f.etag, "\"a,b\""), "no-cache: se guarda para preguntar");
    CK(LEE("Pragma: no-cache\r\nDate: Fri, 25 Dec 2026 10:00:00 GMT\r\nExpires: Fri, 25 Dec 2027 10:00:00 GMT\r\n").secs == 0, "Pragma sin Cache-Control");
    CK(LEE("Cache-Control: max-age=60, stale-while-revalidate=30\r\nETag: W/\"x\"\r\n").mientras == 30 && f.secs == 60 && !strcmp(f.etag, "W/\"x\""), "stale-while-revalidate y ETag debil");
    CK(LEE("Cache-Control: max-age=60\r\nVary: Origin, Accept-Encoding\r\n").varia == 1 && LEE("Cache-Control: max-age=60\r\nVary: x-lo-que-sea\r\n").varia == 1 && LEE("Cache-Control: max-age=60\r\nVary: User-Agent, X-Forwarded-Proto\r\n").varia == 0 && f.secs == 60, "de que depende");
    CK(LEE("Cache-Control: no-store\r\nETag: \"x\"\r\n").no && !f.etag[0] && LEE("Cache-Control: max-age=60\r\nVary: *\r\n").no, "no-store y Vary: *: nada");
    CK(LEE("Cache-Control: private=\"set-cookie, x\", max-age=60\r\n").secs == 60, "comas entre comillas");

    /* --- la cache --- */
    whc_set_budget(64u << 10);
    struct wn_resp a = resp("body{color:red}", 600), r;
    whc_put("https://cdn.example/a.css", 0, &a);
    CK(whc_count() == 1, "guardada");
    CK(whc_get("https://cdn.example/a.css", 0, 1u << 20, &r) == 1 && r.status == 200 && r.len == a.len && !memcmp(r.body, a.body, a.len) && r.body != a.body, "servida: copia nueva con el mismo cuerpo");
    CK(!strcmp(r.ctype, "text/css") && !strcmp(r.charset, "utf-8") && !strcmp(r.final_url, "https://cdn.example/final.css") && r.cache_s == 0, "tipo, juego de caracteres y URL final");
    free(r.body);
    a.body[0] = 'X'; CK(whc_get("https://cdn.example/a.css", 0, 0, &r) == 1 && r.body[0] == 'b', "la cache tiene su propia copia"); free(r.body);
    CK(whc_get("https://cdn.example/a.css", 1, 0, &r) == 0, "pedida como binario: otra clave");
    CK(whc_get("https://cdn.example/a.css", 0, 4, &r) == 0, "quien pide acepta menos bytes: a la red");
    CK(whc_get("https://cdn.example/b.css", 0, 0, &r) == 0, "otra URL: no");
    struct wn_resp nc = resp("x", 0); whc_put("https://cdn.example/n.css", 0, &nc);
    CK(whc_get("https://cdn.example/n.css", 0, 0, &r) == 0, "sin cache_s no se guarda");
    struct wn_resp e404 = resp("x", 600); e404.status = 404; whc_put("https://cdn.example/e.css", 0, &e404);
    CK(whc_get("https://cdn.example/e.css", 0, 0, &r) == 0, "un 404 no se guarda");
    reloj += 599000; CK(whc_get("https://cdn.example/a.css", 0, 0, &r) == 1, "fresca a los 599 s"); free(r.body);
    reloj += 2000; CK(whc_get("https://cdn.example/a.css", 0, 0, &r) == 0 && whc_count() == 0, "caducada a los 601 s: fuera");
    /* tope de memoria: la menos usada sale primero */
    char big[12000]; memset(big, 'z', sizeof big - 1); big[sizeof big - 1] = 0;
    char u[64];
    for (int i = 0; i < 4; i++) { struct wn_resp b = resp(big, 3600); snprintf(u, sizeof u, "https://cdn.example/g%d.js", i); whc_put(u, 0, &b); free(b.body); reloj += 10; }
    CK(whc_count() == 4, "cuatro de 12 KB en 64 KB");
    reloj += 10; CK(whc_get("https://cdn.example/g0.js", 0, 0, &r) == 1, "g0 usada otra vez"); free(r.body);
    for (int i = 4; i < 6; i++) { struct wn_resp b = resp(big, 3600); snprintf(u, sizeof u, "https://cdn.example/g%d.js", i); whc_put(u, 0, &b); free(b.body); reloj += 10; }
    CK(whc_bytes() <= (64u << 10), "nunca por encima del tope");
    CK(whc_get("https://cdn.example/g0.js", 0, 0, &r) == 1, "la usada hace poco sigue"); free(r.body);
    CK(whc_get("https://cdn.example/g1.js", 0, 0, &r) == 0, "la menos usada salio");
    struct wn_resp huge = resp(big, 3600); whc_set_budget(32u << 10); whc_put("https://cdn.example/huge.js", 0, &huge);
    CK(whc_get("https://cdn.example/huge.js", 0, 0, &r) == 0, "mas de un cuarto del tope: no se guarda");
    CK(whc_bytes() <= (64u << 10), "sigue dentro");
    struct wn_resp v1 = resp("uno", 600), v2 = resp("dos", 600);
    whc_put("https://cdn.example/v.js", 0, &v1); whc_put("https://cdn.example/v.js", 0, &v2);
    CK(whc_get("https://cdn.example/v.js", 0, 0, &r) == 1 && !strcmp(r.body, "dos"), "la ultima respuesta sustituye a la anterior"); free(r.body);
    whc_clear(); CK(whc_count() == 0 && whc_bytes() == 0, "vaciar");
    {   /* SOMA_1105: preguntar por lo caducado, usarlo mientras tanto, y lo que depende de quien pide */
        struct wn_fresca v, w; memset(&v, 0, sizeof v); v.secs = 60; v.mientras = 30; v.visto = 1; strcpy(v.etag, "\"e1\""); struct wn_resp x = resp("cuerpo", 0); strcpy(x.acao, "https://a.es"); x.acac = 1;
        whc_pon("https://c.es/x.js", 0, 5, &x, &v);
        CK(whc_busca("https://c.es/x.js", 0, 9, 0, &r, &w) == 1 && !strcmp(r.acao, "https://a.es") && r.acac, "vale para cualquiera, con sus permisos"); free(r.body);
        reloj += 61000; CK(whc_busca("https://c.es/x.js", 0, 9, 0, &r, &w) == 2 && !strcmp(w.etag, "\"e1\"") && !strcmp(r.body, "cuerpo"), "caducada pero se puede usar"); free(r.body);
        CK(whc_get("https://c.es/x.js", 0, 0, &r) == 0, "whc_get no da lo caducado");
        reloj += 31000; CK(whc_busca("https://c.es/x.js", 0, 9, 0, &r, &w) == 3 && whc_count() == 1, "hay que preguntar");
        memset(&w, 0, sizeof w); w.secs = 100; w.visto = 1; CK(whc_renueva("https://c.es/x.js", 0, 9, 0, &w, &r) == 1 && !strcmp(r.body, "cuerpo"), "304: vale la misma"); free(r.body);
        reloj += 99000; CK(whc_busca("https://c.es/x.js", 0, 9, 0, &r, &w) == 1, "y otra vez fresca"); free(r.body);
        v.varia = 1; struct wn_resp y = resp("para a", 0), z = resp("para b", 0); whc_pon("https://c.es/y", 1, 1, &y, &v); whc_pon("https://c.es/y", 1, 2, &z, &v);
        CK(whc_busca("https://c.es/y", 1, 1, 0, &r, &w) == 1 && !strcmp(r.body, "para a"), "cada uno la suya (a)"); free(r.body);
        CK(whc_busca("https://c.es/y", 1, 2, 0, &r, &w) == 1 && !strcmp(r.body, "para b"), "cada uno la suya (b)"); free(r.body);
        CK(whc_busca("https://c.es/y", 1, 3, 0, &r, &w) == 0, "y otro, ninguna");
        {   /* SOMA_1111: las cabeceras se guardan y se devuelven, y lo que hay aunque haya caducado */
            struct wn_resp c = resp("con cabeceras", 0); char cb[] = "HTTP/1.1 200 OK\r\nx-uno: 1\r\n\r\n"; c.cab = cb; c.cab_n = sizeof cb - 1; struct wn_fresca q; memset(&q, 0, sizeof q); q.secs = 5; strcpy(q.etag, "\"c\""); uint32_t b0 = whc_bytes();
            whc_pon("https://c.es/c", 1, 0, &c, &q); CK(whc_busca("https://c.es/c", 1, 0, 0, &r, &w) == 1 && r.cab_n == sizeof cb - 1 && !strcmp(r.cab, cb) && r.cab != cb, "las cabeceras"); free(r.body); free(r.cab);
            CK(whc_como_sea("https://c.es/c", 1, 0, 0, 0, &w) == 1 && !strcmp(w.etag, "\"c\""), "con que preguntar aunque este fresca"); reloj += 9000;
            CK(whc_como_sea("https://c.es/c", 1, 0, 0, &r, 0) == 1 && !strcmp(r.body, "con cabeceras"), "caducada, si se pide como sea"); free(r.body); free(r.cab);
            CK(!whc_como_sea("https://c.es/c", 1, 0, 3, &r, 0) && !whc_como_sea("https://c.es/otra", 1, 0, 0, &r, 0) && !whc_como_sea(0, 1, 0, 0, &r, 0), "no esta o no cabe");
            static char gr[20000]; memset(gr, 'a', sizeof gr); c.cab = gr; c.cab_n = sizeof gr; whc_pon("https://c.es/c", 1, 0, &c, &q); CK(whc_busca("https://c.es/c", 1, 0, 0, &r, &w) == 1 && !r.cab, "unas cabeceras enormes no se guardan"); free(r.body); CK(whc_bytes() > b0, "cuentan"); free(c.body);
        }
        v.no = 1; whc_pon("https://c.es/n", 0, 0, &x, &v); CK(whc_busca("https://c.es/n", 0, 0, 0, &r, &w) == 0, "no-store no entra");
        free(x.body); free(y.body); free(z.body); whc_clear();
    }
    free(a.body); free(nc.body); free(e404.body); free(huge.body); free(v1.body); free(v2.body);
    printf("test_web_cache_353: %d comprobaciones, %d fallos\n", checks, fails);
    return fails ? 1 : 0;
}
