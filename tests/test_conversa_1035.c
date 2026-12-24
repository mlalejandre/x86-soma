/* SOMA_1035_CONVERSA: la respuesta del modelo mientras llega, en el panel del navegador (src/apps/web_conversa.h) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/apps/web_conversa.h"
static int bien, mal; static long medidas;
#define CK(c, ...) do { if (c) bien++; else { mal++; printf("FALLO: " __VA_ARGS__); printf("\n"); } } while (0)
static int mide(const char *s, int n) { int w = 0; medidas += n; for (int i = 0; i < n; i++) if (((unsigned char)s[i] & 0xC0) != 0x80) w += s[i] == 'i' || s[i] == ' ' ? 4 : s[i] == 'm' ? 11 : 7; return w; }
static void limpia(const char *s, const char *q) { char o[4000]; uint32_t n = cv_limpia(o, sizeof o, s); CK(!strcmp(o, q) && n == strlen(q), "cv_limpia(\"%s\") = \"%s\"", s, o); }
int main(void)
{
    limpia("Hola **mundo**, `x`.", "Hola mundo, x.");
    limpia("## Titulo\n\n- uno\n- **dos**\n  * tres\n", "Titulo\n\n\342\200\242 uno\n\342\200\242 dos\n  \342\200\242 tres");
    limpia("a\n---\nb\n\n\n\nc", "a\nb\n\nc");
    limpia("```c\nint x;\n```\nfin", "int x;\nfin");
    limpia("mira [la web](https://a.b/c) y [esto] y [a medias](http", "mira la web y [esto] y [a medias](http");
    limpia("3 * 4 = 12 y -5", "3 * 4 = 12 y -5");
    { char o[12]; uint32_t n = cv_limpia(o, sizeof o, "\303\241\303\241\303\241\303\241\303\241\303\241\303\241"); CK(n < sizeof o && !strcmp(o + n - 3, "\342\200\246") && ((n - 3) & 1) == 0, "sin caracteres a medias"); }

    /* al azar: un texto que llega a trozos queda partido igual que de una vez, y ningun renglon se sale */
    srand(1035);
    for (int v = 0; v < 400; v++) {
        static char t[6000], o[6000]; int n = 0, w = 60 + rand() % 300; int tam = 50 + rand() % 1500;
        while (n < tam) { int l = 1 + rand() % (rand() % 20 ? 11 : 70); for (int i = 0; i < l; i++) { if (!(rand() % 9)) { t[n++] = (char)0xC3; t[n++] = (char)0xA1; } else t[n++] = "abcimnop"[rand() & 7]; } t[n++] = rand() % 12 ? ' ' : '\n'; if (!(rand() % 30)) t[n++] = ' '; }
        t[n] = 0;
        struct cv_tab a, b; memset(&a, 0, sizeof a); memset(&b, 0, sizeof b); o[0] = 0;
        for (int k = 0; k < n; ) { k += 1 + rand() % 40; if (k > n) k = n; char c = t[k]; t[k] = 0; cv_pon(&a, o, sizeof o, t); (void)cv_renglones(&a, o, w, mide); t[k] = c; }
        cv_renglones(&b, t, w, mide);
        CK(!strcmp(o, t) && a.n == b.n && !memcmp(a.ini, b.ini, (size_t)a.n * 2) && !memcmp(a.len, b.len, (size_t)a.n * 2), "a trozos y de una vez (%d): %d y %d renglones", v, a.n, b.n);
        int fuera = 0, perdido = 0, fin = 0; for (int i = 0; i < b.n; i++) { if (b.len[i] > 2 && mide(t + b.ini[i], b.len[i]) > w) fuera++; for (int k = fin; k < b.ini[i]; k++) if (t[k] != ' ' && t[k] != '\n') perdido++; fin = b.ini[i] + b.len[i]; }
        CK(!fuera && !perdido, "renglones que se salen %d, letras perdidas %d", fuera, perdido);
        /* un cambio en medio (el Markdown se cierra) */
        t[n / 2] = 'm'; cv_pon(&a, o, sizeof o, t); cv_renglones(&a, o, w, mide); memset(&b, 0, sizeof b); cv_renglones(&b, t, w, mide);
        CK(a.n == b.n && !memcmp(a.ini, b.ini, (size_t)a.n * 2), "un cambio en medio");
    }
    {   /* que el texto crezca no obliga a partirlo entero otra vez */
        static char t[7000], o[7000]; for (int i = 0; i < 6000; i++) t[i] = i % 7 == 6 ? ' ' : 'n';
        struct cv_tab a; memset(&a, 0, sizeof a); t[5900] = 0; cv_pon(&a, o, sizeof o, t); medidas = 0; cv_renglones(&a, o, 340, mide); long todo = medidas;
        t[5900] = 'n'; t[5910] = 0; cv_pon(&a, o, sizeof o, t); medidas = 0; cv_renglones(&a, o, 340, mide);
        CK(medidas * 20 < todo, "crecer cuesta %ld de %ld", medidas, todo);
    }
    char p[80];
    CK(!cv_accion("PIENSO: voy a bus", p, sizeof p) && !strcmp(p, "voy a bus"), "pienso a medias: '%s'", p);
    CK(!cv_accion("PIENSO: voy\nACCION: CLIC 1", p, sizeof p) && !strcmp(p, "voy"), "CLIC 1 puede acabar siendo CLIC 12");
    CK(cv_accion("PIENSO: voy\nACCION: CLIC 12\n", p, sizeof p), "accion entera");
    CK(cv_accion("**PIENSO:** voy\n**ACCION:** ESCRIBE 3 hola\nY luego", p, sizeof p) && !strcmp(p, "voy"), "con negritas: '%s'", p);
    CK(!cv_accion("PIENSO: ya\nACCION: FIN Cuesta 3 euros.\nY hay dos mas", p, sizeof p), "FIN puede seguir");
    CK(!cv_accion("ACCION: PREGUNTA cual\n", p, sizeof p), "PREGUNTA puede seguir");
    CK(!cv_accion("la ACCION: CLIC 3\n", p, sizeof p) && !cv_accion("", p, sizeof p), "solo al principio del renglon");
    printf("test_conversa_1035: %d bien, %d mal\n", bien, mal); return mal != 0;
}
