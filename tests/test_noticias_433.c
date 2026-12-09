/* SOMA_433_NOTICIAS_IA: buscar con IA las noticias de lo que se pida. El plan del modelo (src/apps/noticias_rss.c), el plan sin
 * modelo, las direcciones de busqueda y cuando el agente lo manda a Noticias (ar_noticias, src/agent/agent_ruta.c). */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "noticias_rss.h"
#include "agent_ruta.h"

static int g_n, g_mal;
#define CK(c) do { g_n++; if (!(c)) { g_mal++; printf("FALLO linea %d: %s\n", __LINE__, #c); } } while (0)

static int tiene(const struct nt_plan *p, const char *q, int en) { for (int i = 0; i < p->n; i++) if (!strcmp(p->q[i], q) && p->en[i] == en) return 1; return 0; }

int main(void)
{
    static struct nt_plan p;
    /* el plan que escribe el modelo (con los adornos que suele poner) */
    static const char R1[] =
        "TEMA: Apple\n"
        "DIAS: 7\n"
        "ES: Apple\n"
        "ES: iPhone 18\n"
        "- ES: \"Tim Cook\"\n"
        "**ES:** Apple inteligencia artificial\n"
        "es: apple\n"                                                /* repetida: fuera */
        "EN: Apple news\n"
        "EN: Apple Vision Pro <script>\n"
        "Nota: esto no es una busqueda\n";
    CK(nt_busca_plan(R1, &p) == 6);
    CK(!strcmp(p.tema, "Apple") && p.dias == 7);
    CK(tiene(&p, "Apple", 0) && tiene(&p, "iPhone 18", 0) && tiene(&p, "Tim Cook", 0) && tiene(&p, "Apple inteligencia artificial", 0));
    CK(tiene(&p, "Apple news", 1) && tiene(&p, "Apple Vision Pro script", 1));
    CK(nt_busca_plan("TEMA: la DANA en Valencia\nDIAS: 1\n1. ES: DANA Valencia\n2) ES: lluvias Valencia hoy\n", &p) == 2 && p.dias == 1 && !strcmp(p.tema, "la DANA en Valencia"));
    CK(nt_busca_plan("tema: x\ndias: 500\nES: x\n", &p) == 1 && p.dias == 90);
    CK(nt_busca_plan("tema: x\nperiodo: 0\nES: x\n", &p) == 1 && p.dias == 1);
    CK(nt_busca_plan("Lo siento, no puedo ayudar con eso.", &p) == 0);
    CK(nt_busca_plan("", &p) == 0 && nt_busca_plan(0, &p) == 0);
    {   char b[4000]; size_t k = 0; for (int i = 0; i < 20; i++) k += (size_t)snprintf(b + k, sizeof b - k, "ES: busqueda numero %d\n", i);
        CK(nt_busca_plan(b, &p) == NT_PLAN_MAX); }
    {   char b[600]; memset(b, 'a', sizeof b); memcpy(b, "ES: ", 4); b[sizeof b - 1] = 0;   /* larguisima: se corta */
        CK(nt_busca_plan(b, &p) == 1 && strlen(p.q[0]) < NT_PLAN_Q); }
    /* el tema va primero si el modelo no lo puso */
    CK(nt_busca_plan("TEMA: Nvidia\nES: chips IA\nEN: Nvidia earnings\n", &p) == 2);
    nt_busca_completa(&p);
    CK(p.n == 3 && !strcmp(p.q[0], "Nvidia") && p.en[0] == 0 && !strcmp(p.q[1], "chips IA") && !strcmp(p.q[2], "Nvidia earnings") && p.en[2] == 1);
    nt_busca_completa(&p); CK(p.n == 3);
    /* sin modelo: de la propia frase */
    nt_busca_heur("Quiero que me encuentres las \303\272ltimas noticias sobre apple, y haga una b\303\272squeda intensa de noticias relacionadas de forma reciente", &p);
    CK(!strcmp(p.tema, "apple") && p.dias == 7 && p.n == 2 && tiene(&p, "apple", 0) && tiene(&p, "apple", 1));
    nt_busca_heur("noticias de hoy sobre el Banco de Espa\303\261a", &p);
    CK(!strcmp(p.tema, "Banco de Espa\303\261a") && p.dias == 1);
    nt_busca_heur("\302\277Qu\303\251 noticias hay de la Champions esta semana?", &p);
    CK(!strcmp(p.tema, "Champions") && p.dias == 7);
    nt_busca_heur("Tesla", &p);
    CK(!strcmp(p.tema, "Tesla") && p.n == 2);
    nt_busca_heur("busca noticias de inteligencia artificial de este mes", &p);
    CK(!strcmp(p.tema, "inteligencia artificial") && p.dias == 30);
    nt_busca_heur("dame las \303\272ltimas noticias", &p);
    CK(!p.tema[0] && p.n == 0);
    nt_busca_heur("", &p); CK(p.n == 0);
    /* direcciones */
    char u[NT_URL];
    CK(nt_busca_url("Banco de Espa\303\261a", 0, 7, u, sizeof u) && !strcmp(u, "https://news.google.com/rss/search?q=Banco+de+Espa%C3%B1a+when%3A7d&hl=es&gl=ES&ceid=ES:es"));
    CK(nt_busca_url("Apple & co", 1, 200, u, sizeof u) && !strcmp(u, "https://news.google.com/rss/search?q=Apple+%26+co+when%3A90d&hl=en-US&gl=US&ceid=US:en"));
    CK(!nt_busca_url("", 0, 7, u, sizeof u) && !nt_busca_url("Apple", 0, 7, u, 30) && !u[0]);
    /* el agente: cuando son noticias de un tema */
    CK(ar_noticias("Quiero que me encuentres las \303\272ltimas noticias sobre apple"));
    CK(ar_noticias("\302\277qu\303\251 noticias hay de la DANA?"));
    CK(ar_noticias("dame las noticias de hoy sobre la bolsa"));
    CK(ar_noticias("titulares sobre el Barcelona"));
    CK(ar_noticias("noticias recientes de inteligencia artificial"));
    CK(!ar_noticias("dame las noticias de hoy"));
    CK(!ar_noticias("\303\272ltimas noticias"));
    CK(!ar_noticias("noticias de esta semana"));
    CK(!ar_noticias("abre la aplicaci\303\263n de noticias de deportes"));
    CK(!ar_noticias("busca en mi correo las noticias de Amazon"));
    CK(!ar_noticias("guarda las noticias de ciencia"));
    CK(!ar_noticias("investiga la historia de Roma"));
    CK(!ar_noticias("") && !ar_noticias(0));
    /* lo de antes sigue igual: investigar */
    CK(ar_investiga("ultimas noticias de Apple") == 2);
    /* hostil (con ASan) */
    static char b[3000]; uint32_t x = 362;
    static const char *const P[] = { "TEMA:", "DIAS:", "ES:", "EN:", "\n", " ", "-", "*", "\303\241", "\303", "noticias sobre ", "de ", "hoy", "9", ":", "\"" };
    for (int r = 0; r < 20000; r++) {
        uint32_t L = 0, lim = 1 + (x % (sizeof b - 1));
        while (L < lim) { x = x * 1103515245u + 12345u; if ((x >> 16) % 3) { const char *q = P[(x >> 8) % (sizeof P / sizeof P[0])]; while (*q && L < lim) b[L++] = *q++; } else b[L++] = (char)(x >> 20); }
        b[L] = 0;
        int k = nt_busca_plan(b, &p);
        if (k < 0 || k > NT_PLAN_MAX || p.dias < 1 || p.dias > 90 || strlen(p.tema) >= NT_PLAN_TEMA) { CK(0); break; }
        for (int i = 0; i < k; i++) if (strlen(p.q[i]) >= NT_PLAN_Q || !p.q[i][0]) { CK(0); r = 99999; break; }
        nt_busca_completa(&p); if (p.n > NT_PLAN_MAX) { CK(0); break; }
        nt_busca_heur(b, &p); if (p.n > 2 || strlen(p.tema) >= NT_PLAN_TEMA) { CK(0); break; }
        for (int i = 0; i < p.n; i++) (void)nt_busca_url(p.q[i], p.en[i], p.dias, u, sizeof u);
        (void)ar_noticias(b);
    }
    printf("test_noticias_433: %d comprobaciones, %d fallos\n", g_n, g_mal);
    return g_mal != 0;
}
