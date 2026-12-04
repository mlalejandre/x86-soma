/* SOMA_493_NOTICIAS_DDG: prueba del anfitrion: la busqueda en DuckDuckGo (direccion y periodo), los resultados de DuckDuckGo
 * convertidos en titulares enlazados (bw_parse_ddg_lite -> nt_ddg_items), los canales de medios que van antes que Google Noticias
 * y las frases de noticias que ahora se reconocen ("las noticias actuales sobre criptomonedas"). */
#include <stdio.h>
#include <string.h>
#include "noticias_rss.h"
#include "busca_web.h"
#include "agent_ruta.h"

static int n, fallos;
static void ck(int c, const char *q) { n++; if (!c) { fallos++; printf("FALLO: %s\n", q); } }

int main(void)
{
    char u[600];
    ck(nt_ddg_url("criptomonedas", 0, 7, u, sizeof u) && !strcmp(u, "https://lite.duckduckgo.com/lite/?kl=es-es&q=criptomonedas+noticias&df=w"), "DuckDuckGo en espanol, de la semana");
    ck(nt_ddg_url("bitcoin ETF", 1, 1, u, sizeof u) && !strcmp(u, "https://lite.duckduckgo.com/lite/?kl=us-en&q=bitcoin+ETF+news&df=d"), "en ingles, de hoy");
    ck(nt_ddg_url("a", 0, 30, u, sizeof u) && strstr(u, "&df=m") && nt_ddg_url("a", 0, 90, u, sizeof u) && strstr(u, "&df=y"), "mes y ano");
    ck(nt_ddg_url("se\303\261al \"x\"", 0, 3, u, sizeof u) && strstr(u, "se%C3%B1al+%22x%22"), "codifica tildes y comillas");
    ck(!nt_ddg_url("", 0, 7, u, sizeof u) && !nt_ddg_url("x", 0, 7, u, 40), "vacia o sin sitio: nada");

    /* lo que devuelve DuckDuckGo lite (el mismo formato que lee leesvc) */
    const char *html =
        "<table><tr><td>1.&nbsp;</td><td><a rel=\"nofollow\" href=\"//duckduckgo.com/l/?uddg=https%3A%2F%2Fwww.elpais.com%2Feconomia%2Fbitcoin-record.html&amp;rut=x\" class='result-link'>El <b>bitcoin</b> marca un nuevo r\303\251cord</a></td></tr>"
        "<tr><td></td><td class='result-snippet'>La criptomoneda supera los 100.000 d\303\263lares (a \"m\303\241ximos\").</td></tr>"
        "<tr><td>2.</td><td><a rel=\"nofollow\" href=\"https://m.expansion.com/mercados/cripto.html\" class='result-link'>Ethereum: lo que hay que saber</a></td></tr>"
        "<tr><td>3.</td><td><a rel=\"nofollow\" href=\"javascript:alert(1)\" class='result-link'>Malo</a></td></tr></table>";
    char txt[4096]; int k = bw_parse_ddg_lite(html, txt, sizeof txt, 10);
    ck(k == 3, "tres resultados leidos");
    static struct nt_item it[10];
    int m = nt_ddg_items(txt, it, 10);
    ck(m == 2, "dos titulares (el de javascript: no se abre)");
    ck(!strcmp(it[0].tit, "El bitcoin marca un nuevo r\303\251cord") && !strcmp(it[0].url, "https://www.elpais.com/economia/bitcoin-record.html"), "titular y enlace del medio (sin el salto de DuckDuckGo)");
    ck(!strcmp(it[0].fuente, "elpais.com") && it[0].t == 0 && strstr(it[0].desc, "100.000 d\303\263lares (a \"m\303\241ximos\")"), "medio por la direccion, sin fecha, con la entradilla (y sus parentesis)");
    ck(!strcmp(it[1].fuente, "expansion.com") && !it[1].desc[0] && !strcmp(it[1].tit, "Ethereum: lo que hay que saber"), "sin entradilla; el titulo con dos puntos no se parte");
    { static struct nt_item e[2]; ck(nt_ddg_items("- Regulaci&oacute;n de &#233;xito &amp; m&aacute;s (https://a.es/x?a=1&amp;b=2)\n", e, 2) == 1 && !strcmp(e[0].tit, "Regulaci\303\263n de \303\251xito & m\303\241s") && !strcmp(e[0].url, "https://a.es/x?a=1&b=2"), "entidades del buscador resueltas"); }
    ck(nt_ddg_items("", it, 10) == 0 && nt_ddg_items("- sin enlace\n- otro: (nada)\n", it, 10) == 0, "sin direcciones: nada");
    ck(nt_ddg_items(txt, it, 1) == 1, "respeta el maximo");

    /* canales de medios antes que Google Noticias */
    int con = 0; for (int c = 0; c < NTC_N; c++) if (nt_cat_alt(c, 0)) { con++; for (int i = 0; nt_cat_alt(c, i); i++) if (strncmp(nt_cat_alt(c, i), "https://", 8) || strstr(nt_cat_alt(c, i), "google")) con = -99; }
    ck(con >= 8, "casi todas las categorias tienen medios propios (https, ninguno de Google)");
    ck(!nt_cat_alt(NTC_LOCAL, 0) && !nt_cat_alt(NTC_PORTADA, 3) && !nt_cat_alt(-1, 0) && !nt_cat_alt(NTC_N, 0), "Local sigue con la busqueda del lugar; fuera de rango, nada");

    /* las frases que antes no llegaban a la busqueda de noticias */
    ck(ar_noticias("busca las noticias actuales sobre criptomonedas y hazme un resumen"), "noticias actuales sobre");
    ck(ar_noticias("dime las noticias mas recientes sobre la vivienda"), "noticias mas recientes sobre");
    ck(ar_noticias("noticias de hoy sobre el Real Madrid") && ar_noticias("ultimas noticias sobre Apple"), "de hoy sobre; ultimas noticias sobre");
    ck(!ar_noticias("noticias actuales de hoy") && !ar_noticias("abre las noticias actuales sobre cine"), "sin tema o pidiendo abrir: no");
    printf("%s test_noticias_493: %d comprobaciones, %d fallos\n", fallos ? "FALLO" : "ok ", n, fallos);
    return fallos ? 1 : 0;
}
