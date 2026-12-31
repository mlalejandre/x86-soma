/* SOMA_1418_NEOGEO_IA: la IA en el estudio (incluido en neo_est.c). Nada pasa si no se le pide. Dos maneras: "una cosa" (una peticion; ensena lo que
 * cambiaria y espera el visto bueno) y "un trabajo" (varios pasos: cambia, monta, mira los errores, prueba y corrige, con todo a la vista, y se
 * puede parar o deshacer entero). El modelo solo escribe texto; aqui se lee, se comprueba y se cambia, y solo dentro del proyecto. */
#ifndef WEB_HOST_TEST
#include "llm.h"
#include "thread.h"
#endif
#define IA_RESP 60000
#define IA_PASOS 14
enum { IA_LIBRE, IA_PENSANDO, IA_RESPUESTA, IA_ENSENA, IA_MONTA, IA_PRUEBA };
int (*neo_ia_modelo)(const char *sistema, const char *peticion, char *resp, uint32_t cap);   /* las pruebas ponen uno suyo */
static volatile int g_ia; static int g_ia_ver, g_ia_foco, g_ia_trabajo, g_ia_pregunta = 1, g_ia_paso, g_ia_mal, g_ia_desp, g_ia_ok; static volatile int g_ia_para;
static char *g_ia_sis, *g_ia_pet, *g_ia_resp, g_ia_buf[600], g_ia_mision[600], g_ia_lee[400], g_ia_nota[300], g_ia_quiere[40]; static struct tfield g_iatf; static uint64_t g_ia_t0; static uint32_t g_ia_g0;
static struct { char q[320]; int c; } g_ial[80]; static int g_nial;       /* lo que se va contando. c: 0 normal, 1 lo pide el autor, 2 bien, 3 mal, 4 entra, 5 sale, 6 gris */
static void ial(int c, const char *a, const char *b) { if (g_nial == 80) { memmove(g_ial, g_ial + 1, sizeof g_ial[0] * 79); g_nial--; } g_ial[g_nial].c = c; cpy(g_ial[g_nial].q, a, sizeof g_ial[0].q); cat(g_ial[g_nial++].q, b, sizeof g_ial[0].q); g_ia_desp = 0; g_ver++; }

/* ---------------------------------------------------------------- lo que se le cuenta */
static struct tx_ { char *d; uint32_t n, cap; } g_iat;
static void ia_t(const char *s) { uint32_t L = sl(s); if (g_iat.n + L + 1 > g_iat.cap) { uint32_t c = (g_iat.n + L + 1) * 2 + 1024; char *q = (char *)kmalloc(c); if (!q) return; if (g_iat.d) { memcpy(q, g_iat.d, g_iat.n); kfree(g_iat.d); } g_iat.d = q; g_iat.cap = c; } memcpy(g_iat.d + g_iat.n, s, L); g_iat.n += L; g_iat.d[g_iat.n] = 0; }
static void ia_n(int v) { char t[16]; t[0] = 0; num(t, sizeof t, v); ia_t(t); }
static char *ia_saca(void) { char *d = g_iat.d; g_iat.d = 0; g_iat.n = g_iat.cap = 0; return d; }
static void ia_nivel(const char *n)                                       /* un nivel, para que lo entienda: letras y las cosas por casillas */
{
    struct niv *v = niv_lee(n); if (!v) return; char r[96]; ruta_de(r, sizeof r, "niveles", n); struct fich *f = fi(r); ia_t("\nNIVEL "); ia_t(n); ia_t("\n");
    for (const char *p = f ? (const char *)f->d : ""; *p; ) { const char *e = p; while (*e && *e != '\n') e++; if (empieza(salta(p), "mapa") || empieza(salta(p), "objeto")) break; char b[200]; uint32_t k = (uint32_t)(e - p); if (k > 198) k = 198; memcpy(b, p, k); b[k] = '\n'; b[k + 1] = 0; ia_t(b); p = *e ? e + 1 : e; }
    ia_t("mide "); ia_n(v->w); ia_t(" columnas y "); ia_n(v->h); ia_t(" filas. El mapa (. aire, # suelo, = tablon, ^ pincho, / y \\ rampas), una linea por fila, desde la fila 0:\n"); char *b = (char *)kmalloc((uint32_t)v->w + 2); if (!b) return;
    int w = v->w > 240 ? 240 : v->w; for (int y = 0; y < v->h; y++) { for (int x = 0; x < w; x++) { int m = v->m[y * v->w + x]; b[x] = !m ? '.' : ".#=^/\\//\\\\"[v->tipo[m & 4095] % 10]; } b[w] = '\n'; b[w + 1] = 0; ia_t(b); }
    kfree(b); ia_t("cosas, con la columna y la fila donde pisan:\n"); for (int i = 0; i < v->no; i++) { struct persj *p = pers_lee(v->o[i].q); ia_t(v->o[i].q); ia_t(" "); ia_n((v->o[i].x + (p ? p->fw : 16) / 2) / 16); ia_t(" "); ia_n((v->o[i].y + (p ? p->fh : 16)) / 16 - 1); ia_t(i + 1 < v->no ? ", " : "\n"); }
}
static void ia_archivo(const char *ruta)
{
    if (empieza(ruta, "niveles/")) { char n[40]; cpy(n, ruta + 8, sizeof n); for (char *p = n; *p; p++) if (*p == '.') { *p = 0; break; } ia_nivel(n); return; }
    if (acaba(ruta, ".png") || acaba(ruta, ".wav")) return;
    struct fich *f = fi(ruta); ia_t("\nARCHIVO "); ia_t(ruta); if (!f) { ia_t(" (no existe)\n"); return; } ia_t("\n"); uint32_t n = f->n > 9000 ? 9000 : f->n; char *b = (char *)kmalloc(n + 1); if (!b) return; memcpy(b, f->d, n); b[n] = 0; ia_t(b); kfree(b); ia_t(n < f->n ? "\n(sigue)\nFIN\n" : "\nFIN\n");
}
static void ia_resumen(void)
{
    ia_archivo("proyecto.txt"); ia_t("\nPersonajes: "); for (int i = 0; i < g_lpe.k; i++) { char r[96], v[60]; ruta_de(r, sizeof r, "personajes", g_lpe.n[i]); ia_t(g_lpe.n[i]); ia_t(" ("); ia_t(dt(r, "comportamiento", v, sizeof v) ? v : "decorado"); if (dt(r, "imagen", v, sizeof v)) { ia_t(", "); ia_t(v); } if (dt(r, "cuadro", v, sizeof v)) { ia_t(" "); ia_t(v); } ia_t(")"); ia_t(i + 1 < g_lpe.k ? "; " : ".\n"); }
    ia_t("Niveles, en orden: "); for (int i = 0; i < g_lni.k; i++) { ia_t(g_lni.n[i]); ia_t(i + 1 < g_lni.k ? ", " : ".\n"); } ia_t("Canciones: "); for (int i = 0; i < g_lca.k; i++) { ia_t(g_lca.n[i]); ia_t(i + 1 < g_lca.k ? ", " : ".\n"); } ia_t("Efectos: "); for (int i = 0; i < g_lef.k; i++) { ia_t(g_lef.n[i]); ia_t(i + 1 < g_lef.k ? ", " : ".\n"); }
    ia_t("Escenas: "); for (int i = 0; i < g_les.k; i++) { ia_t(g_les.n[i]); ia_t(", "); } ia_t("\nDibujos: "); for (int i = 0; i < g_ndib; i++) { char r[96] = "graficos/"; cat(r, g_dib[i], sizeof r); struct img *m = im(r); ia_t(r); if (m) { ia_t(" "); ia_n(m->w); ia_t("x"); ia_n(m->h); } ia_t(i + 1 < g_ndib ? ", " : ".\n"); }
}
static const char IA_SIS[] =
    "Eres el ayudante del programa Crear juegos de SOMA, con el que se hacen juegos de Neo Geo sin programar. Un juego son archivos de texto. Tu haces los cambios que te pide el autor.\n"
    "Responde SOLO con ordenes, una detras de otra, y una linea NOTA. Nada de explicaciones ni vallas de codigo. Las ordenes:\n"
    "CAMBIA <archivo>\n<clave>: <valor>\nFIN\n   cambia o pone esas claves y deja lo demas como esta. Una clave sin valor se quita. Es la mejor para personajes, proyecto.txt y la cabecera de un nivel.\n"
    "ARCHIVO <archivo>\n<todo el texto>\nFIN\n   lo escribe entero. Para cosas nuevas (personajes/, escenas/, sonido/, codigo/, textos.txt, creditos.txt). Lo nuevo entra solo en la lista de proyecto.txt.\n"
    "NIVEL <nombre>\npon <personaje> <columna> <fila>\nquita <personaje> <columna> <fila>\nbloque <columna> <fila> <ancho> <alto> <suelo|tablon|pincho|aire>\nmide <columnas> <filas>\nFIN\n   cambia un nivel. Una casilla son 16 puntos; la fila 0 es la de arriba y pon deja al personaje pisando la fila de debajo de esa. Si el nivel no existe, se hace copiando el aspecto del primero, con suelo en las dos ultimas filas.\n"
    "DIBUJO graficos/<nombre>.png <ancho>x<alto>\n<letra>=#RRGGBB ...\n<una linea por fila, con una letra por punto; . es transparente>\nFIN\n   un dibujo nuevo, de 16 en 16 y hasta 64x32, con 15 colores como mucho. Varios cuadros del mismo personaje van uno al lado de otro.\n"
    "BORRA <archivo>\n   quita ese personaje, nivel, escena o cancion.\n"
    "NOTA: <una frase en castellano, sencilla, que diga lo que has hecho>\n"
    "Reglas:\n- Los nombres, en minusculas, sin tildes ni espacios. No toques motor/ ni salida/.\n- Usa los personajes, dibujos y efectos que ya hay, o hazlos antes de usarlos.\n- El heroe salta unas 4 casillas de alto y 5 de largo con salto 6 y velocidad 2: no hagas huecos ni escalones mas grandes.\n- Un personaje nuevo necesita imagen y cuadro que cuadren con el dibujo. Puedes usar el dibujo de otro.\n- No copies personajes, nombres ni musica de juegos que existan.\n- Cambia solo lo que haga falta.\n";
static const char IA_TRA[] =
    "Este es un trabajo de varios pasos. En cada paso haz una parte y espera: SOMA lo monta y te dice como ha ido. Ademas de las ordenes de antes tienes:\nLEE <archivo>\n   para verlo en el paso siguiente (tambien niveles/<nombre>.txt).\n"
    "PRUEBA <nivel>\n   SOMA lo juega solo y te dice si se puede pasar. Hazlo con cada nivel que cambies o hagas.\nACABADO\n   cuando este todo hecho, montado sin errores y probado.\nEmpieza por lo mas importante. Si hay un error, arreglalo antes de seguir.\n";
static void ia_formatos(void) { struct fich *f = fi("motor/LEEME.txt"); if (f) { ia_t("\nASI SON LOS ARCHIVOS\n"); ia_t((const char *)f->d); } }

/* ---------------------------------------------------------------- lo que responde */
static int ia_vale(const char *r, int leer)                               /* se puede tocar ese archivo */
{
    for (const char *p = r; *p; p++) if ((p[0] == '.' && p[1] == '.') || *p == '\\' || *p == ' ') return 0;
    if (r[0] == '/' || sl(r) > 80) return 0;
    if (leer && empieza(r, "motor/")) return 1;
    if (igual(r, "proyecto.txt") || igual(r, "textos.txt") || igual(r, "creditos.txt")) return 1;
    if (empieza(r, "codigo/")) return acaba(r, ".ns") || acaba(r, ".asm");
    return (empieza(r, "personajes/") || empieza(r, "niveles/") || empieza(r, "escenas/") || empieza(r, "sonido/")) && acaba(r, ".txt");
}
static int ia_tipo(const char *r, char *n, uint32_t cap)                  /* de que lista es, y su nombre */
{
    int t = empieza(r, "personajes/") ? N_PERS : empieza(r, "niveles/") ? N_NIVEL : empieza(r, "escenas/") ? N_ESCENA : empieza(r, "sonido/") && !igual(r, "sonido/efectos.txt") && !igual(r, "sonido/instrumentos.txt") ? N_CANCION : N_NADA; n[0] = 0; if (!t) return 0;
    const char *p = r; while (*p != '/') p++;
    cpy(n, p + 1, cap); for (char *q = n; *q; q++) if (*q == '.') { *q = 0; break; } return t;
}
static void ia_apunta(const char *r) { char n[40], c[40]; int t = ia_tipo(r, n, sizeof n); if (!t || !limpio(n, c, sizeof c) || !igual(n, c)) return; lee_lista(clave_de(t), lista_de(t)); struct lista *L = lista_de(t); if (en_lista(L, n) < 0 && L->k < 64) { cpy(L->n[L->k++], n, 32); escribe_lista(clave_de(t), L); } }
static const char *ia_linea(const char *p, char *o, uint32_t cap) { uint32_t k = 0; while (*p && *p != '\n') { if (*p != '\r' && k + 1 < cap) o[k++] = *p; p++; } while (k && o[k - 1] == ' ') k--; o[k] = 0; return *p ? p + 1 : p; }
static void ia_pal(const char **ps, char *o, uint32_t cap) { const char *p = salta(*ps); uint32_t k = 0; while (*p && *p != ' ' && *p != '\t') { if (k + 1 < cap) o[k++] = *p; p++; } o[k] = 0; *ps = p; }
static int ia_num(const char **ps, int *v) { const char *p = salta(*ps); if (!entero(&p, v)) return 0; *ps = p; return 1; }
/* la casilla que mas se usa para ese tipo: arriba (con aire encima) o dentro */
static int ia_casilla(int tipo, int dentro) { static uint16_t c[4096]; memset(c, 0, sizeof c); int m = 0; for (int y = 0; y < g_n.h; y++) for (int x = 0; x < g_n.w; x++) { int q = g_n.m[y * g_n.w + x]; if (!q || g_n.tipo[q] != tipo) continue; int en_ = y && g_n.m[(y - 1) * g_n.w + x] && g_n.tipo[g_n.m[(y - 1) * g_n.w + x]] == tipo; if (tipo == 1 && en_ != dentro) continue; if (c[q] < 65535) c[q]++; if (c[q] > c[m] || !m) m = q; } if (!m) for (int i = 1; i < 4096 && !m; i++) if (g_n.tipo[i] == tipo) m = i; return m; }
static int ia_hace_nivel(const char *n)                                   /* uno que no existe: con el aspecto del primero */
{
    char c[40], r[96], q[96], v[200]; if (!limpio(n, c, sizeof c) || !igual(c, n) || !g_lni.k) return 0;
    static char t[9000]; ruta_de(q, sizeof q, "niveles", g_lni.n[0]); if (!niv_lee(g_lni.n[0])) return 0;
    int s = ia_casilla(1, 0), d = ia_casilla(1, 1); if (!d) d = s; cpy(t, "titulo: ", sizeof t); cat(t, n, sizeof t); cat(t, "\n", sizeof t); static const char *const K[] = { "casillas", "tipos", "fondo", "fondo_velocidad", "color", "musica" }; for (int i = 0; i < 6; i++) if (dt(q, K[i], v, sizeof v) && v[0]) { cat(t, K[i], sizeof t); cat(t, ": ", sizeof t); cat(t, v, sizeof t); cat(t, "\n", sizeof t); }
    cat(t, "mapa: 60x14\n", sizeof t); for (int y = 0; y < 14; y++) { for (int x = 0; x < 60; x++) if (y < 12) cat(t, " .", sizeof t); else { cat(t, " ", sizeof t); num(t, sizeof t, y == 12 ? s : d); } cat(t, "\n", sizeof t); }
    ruta_de(r, sizeof r, "niveles", n); texto_pon(r, t, sl(t), 0); ia_apunta(r); return 1;
}
static const char *ia_dibujo(const char *p, const char *r, int w, int h, int *mal)
{
    char b[600]; uint32_t pal[128]; memset(pal, 0, sizeof pal); uint32_t *px = (uint32_t *)kmalloc((uint32_t)(w * h) * 4); if (px) memset(px, 0, (uint32_t)(w * h) * 4); int y = 0, nc = 0;
    while (*p) {
        p = ia_linea(p, b, sizeof b); const char *s = salta(b); if (igual(s, "FIN")) break;
        if (!y && s[0] && s[1] == '=' && s[2] == '#') { while (*s) { s = salta(s); if (!s[0] || s[1] != '=' || s[2] != '#') break; uint32_t v = 0; int k = 3; for (; k < 9; k++) { int c = s[k] | 32; v = v << 4 | (uint32_t)(cifra(s[k]) ? s[k] - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 0); if (!s[k]) break; } pal[s[0] & 127] = 0xFF000000u | v; nc++; while (*s && *s != ' ') s++; } continue; }
        if (!*s) continue;
        if (px && y < h) for (int x = 0; x < w && s[x]; x++) px[y * w + x] = s[x] == '.' ? 0 : pal[s[x] & 127];
        y++;
    }
    if (px && y >= h / 2 && nc && nc <= 15) im_guarda(r, px, w, h, 0); else *mal = 1;
    if (px) kfree(px);
    return p;
}
/* hace lo que dice la respuesta. Lo que no se pueda, a g_ia_lee (se le cuenta) y a la lista. Devuelve cuantas cosas ha cambiado */
static int ia_aplica(const char *resp, char *mal, uint32_t cap)
{
    int n = 0; char b[700], r[100], q[100]; mal[0] = 0; g_ia_nota[0] = 0; g_ia_quiere[0] = 0; g_ia_lee[0] = 0; g_ia_ok = 0; texto_cierra();
#define MAL_(a, c) do { cat(mal, a, cap); cat(mal, c, cap); cat(mal, "\n", cap); } while (0)
    for (const char *p = resp; *p; ) {
        p = ia_linea(p, b, sizeof b); const char *s = salta(b); while (*s == '*' || *s == '`') s++;
        if (empieza(s, "NOTA:")) { cpy(g_ia_nota, salta(s + 5), sizeof g_ia_nota); continue; }
        if (empieza(s, "ACABADO")) { g_ia_ok = 1; continue; }
        if (empieza(s, "LEE ")) { s += 4; ia_pal(&s, r, sizeof r); if (ia_vale(r, 1)) { cat(g_ia_lee, r, sizeof g_ia_lee); cat(g_ia_lee, " ", sizeof g_ia_lee); } else MAL_("no puedes leer ", r); continue; }
        if (empieza(s, "PRUEBA")) { s += 6; ia_pal(&s, g_ia_quiere, sizeof g_ia_quiere); if (en_lista(&g_lni, g_ia_quiere) < 0) { lee_lista("niveles", &g_lni); if (en_lista(&g_lni, g_ia_quiere) < 0) { MAL_("no hay ningun nivel que se llame ", g_ia_quiere); g_ia_quiere[0] = 0; } } continue; }
        if (empieza(s, "BORRA ")) { s += 6; ia_pal(&s, r, sizeof r); int t = ia_tipo(r, q, sizeof q); if (t && ia_vale(r, 0)) { arbol(); if (en_lista(lista_de(t), q) >= 0) { g_borra_t = t; cpy(g_borra_n, q, sizeof g_borra_n); quita_nodo(); n++; continue; } } if (empieza(r, "codigo/") && ia_vale(r, 0) && !igual(r, "codigo/principal.ns") && fi(r)) { fi_pon(r, 0, 0, 0); n++; } else MAL_("no se puede borrar ", r); continue; }
        if (empieza(s, "CAMBIA ")) {
            s += 7; ia_pal(&s, r, sizeof r); int si = ia_vale(r, 0) && !empieza(r, "codigo/") && !empieza(r, "sonido/") && fi(r); if (!si) MAL_("CAMBIA no vale con ", r);
            while (*p) { p = ia_linea(p, b, sizeof b); s = salta(b); if (igual(s, "FIN")) break; if (!*s || empieza(s, "```")) continue; uint32_t k = 0; while (s[k] && s[k] != ':') k++; if (!s[k] || !k || k > 30) { if (si) MAL_("esto no es clave: valor: ", s); continue; } char cl[32]; memcpy(cl, s, k); while (k && cl[k - 1] == ' ') k--; cl[k] = 0; const char *v = s + k; while (*v && *v != ':') v++; v = salta(*v ? v + 1 : v); if (si && !empieza(cl, "mapa") && !empieza(cl, "objeto") && !((igual(cl, "personajes") || igual(cl, "niveles") || igual(cl, "canciones")) && !*v)) { dt_pon(r, cl, *v ? v : 0); n++; } }
            continue;
        }
        if (empieza(s, "ARCHIVO ")) {
            s += 8; ia_pal(&s, r, sizeof r); int si = ia_vale(r, 0) && !(empieza(r, "niveles/") && fi(r)); if (!si) MAL_(empieza(r, "niveles/") ? "para cambiar un nivel usa NIVEL, no ARCHIVO: " : "no puedes escribir ", r);
            const char *a = p, *e = p; while (*p) { const char *l = p; p = ia_linea(p, b, sizeof b); if (igual(salta(b), "FIN")) { e = l; break; } e = p; }
            uint32_t L = (uint32_t)(e - a); if (si && L) { char *t = (char *)kmalloc(L + 2); if (t) { uint32_t k = 0; for (const char *z = a; z < e; ) { const char *f = z; while (f < e && *f != '\n') f++; if (f < e) f++; if (!empieza(salta(z), "```")) { memcpy(t + k, z, (size_t)(f - z)); k += (uint32_t)(f - z); } z = f; } if (k && t[k - 1] != '\n') t[k++] = '\n'; t[k] = 0; texto_pon(r, t, k, 0); kfree(t); ia_apunta(r); n++; } }
            continue;
        }
        if (empieza(s, "DIBUJO ")) {
            s += 7; ia_pal(&s, r, sizeof r); int w = 0, h = 0, m = 0; if (ia_num(&s, &w) && *s == 'x') { s++; (void)ia_num(&s, &h); } if (!empieza(r, "graficos/") || !acaba(r, ".png") || sl(r) > 60 || w < 16 || h < 16 || w > 256 || h > 64 || (w & 15) || (h & 15)) { MAL_("ese dibujo no vale (graficos/x.png, de 16 en 16): ", r); while (*p) { p = ia_linea(p, b, sizeof b); if (igual(salta(b), "FIN")) break; } continue; }
            for (const char *z = r + 9; *z; z++) if (*z == '/' || (*z == '.' && z[1] == '.')) m = 1;
            if (!m) p = ia_dibujo(p, r, w, h, &m);
            if (m) MAL_("al dibujo le faltan filas o colores: ", r); else { n++; vuelca(1); lee_carpetas(); } continue;
        }
        if (empieza(s, "NIVEL ")) {
            s += 6; ia_pal(&s, r, sizeof r); arbol(); if (en_lista(&g_lni, r) < 0) (void)ia_hace_nivel(r);
            int si = niv_lee(r) != 0, c0 = n; if (!si) MAL_("no hay ningun nivel que se llame ", r);
            while (*p) {
                p = ia_linea(p, b, sizeof b); s = salta(b); if (igual(s, "FIN")) break; if (!si || !*s || empieza(s, "```")) continue; char o[20]; ia_pal(&s, o, sizeof o); int x, y, w, h;
                if (igual(o, "mide")) { if (ia_num(&s, &w) && ia_num(&s, &h)) { niv_tam(w, h); n++; } }
                else if (igual(o, "bloque")) { char t[20]; if (!ia_num(&s, &x) || !ia_num(&s, &y) || !ia_num(&s, &w) || !ia_num(&s, &h)) { MAL_("bloque lleva columna, fila, ancho, alto y tipo: ", b); continue; } ia_pal(&s, t, sizeof t); int k = igual(t, "aire") ? 0 : igual(t, "suelo") || igual(t, "solido") ? 1 : igual(t, "tablon") ? 2 : igual(t, "pincho") ? 3 : -1; if (k < 0) { MAL_("no conozco el tipo de casilla ", t); continue; } int a = k ? ia_casilla(k, 0) : 0, d = k == 1 ? ia_casilla(1, 1) : a; if (k && !a) { MAL_("en las casillas de este nivel no hay ninguna de ", t); continue; } if (!d) d = a; for (int j = y; j < y + h && j < g_n.h; j++) for (int i = x; i < x + w && i < g_n.w; i++) if (i >= 0 && j >= 0) { int arr = j > y || (j && g_n.m[(j - 1) * g_n.w + i] && g_n.tipo[g_n.m[(j - 1) * g_n.w + i]] == 1); g_n.m[j * g_n.w + i] = (uint16_t)(k == 1 && arr ? d : a); } n++; }
                else if (igual(o, "pon") || igual(o, "quita")) {
                    char t[40]; ia_pal(&s, t, sizeof t); lee_lista("personajes", &g_lpe); if (en_lista(&g_lpe, t) < 0) { MAL_("no hay ningun personaje que se llame ", t); continue; } if (!ia_num(&s, &x) || !ia_num(&s, &y)) { MAL_("faltan la columna y la fila: ", b); continue; }
                    struct persj *q2 = pers_lee(t); int fw = q2 ? q2->fw : 16, fh = q2 ? q2->fh : 16, X = x * 16 + 8 - fw / 2, Y = (y + 1) * 16 - fh; if (X < 0) X = 0; if (X > g_n.w * 16 - 16) X = g_n.w * 16 - 16;
                    if (o[0] == 'p') { if (g_n.no >= MAX_OBJ) { MAL_("en un nivel caben 250 cosas", ""); continue; } struct objn *z = &g_n.o[g_n.no++]; cpy(z->q, t, sizeof z->q); z->x = X; z->y = Y; z->d = 0; n++; }
                    else { int m = -1, md = 1 << 20; for (int i = 0; i < g_n.no; i++) if (igual(g_n.o[i].q, t)) { int dx = g_n.o[i].x - X, dy = g_n.o[i].y - Y; dx = dx < 0 ? -dx : dx; dy = dy < 0 ? -dy : dy; if (dx + dy < md) { md = dx + dy; m = i; } } if (m >= 0 && md < 96) { for (; m + 1 < g_n.no; m++) g_n.o[m] = g_n.o[m + 1]; g_n.no--; n++; } else MAL_("ahi no hay ningun ", t); }
                } else MAL_("no entiendo esto en NIVEL: ", b);
            }
            if (si && n != c0) niv_escribe(0);
            continue;
        }
    }
#undef MAL_
    if (g_arbol_mal) arbol();
    return n;
}

/* ---------------------------------------------------------------- que ha cambiado: lo de antes esta en lo que se puede deshacer */
static int ia_lineas(const char *t, uint32_t n, const char **v, int max) { int k = 0; for (uint32_t i = 0; i < n && k < max; ) { v[k++] = t + i; while (i < n && t[i] != '\n') i++; i++; } return k; }
static int ia_ig(const char *a, const char *fa, const char *b, const char *fb) { while (a < fa && b < fb && *a != '\n' && *b != '\n') { if (*a != *b) return 0; a++; b++; } return (a >= fa || *a == '\n' || *a == '\r') && (b >= fb || *b == '\n' || *b == '\r'); }
static void ia_lin(int c, const char *p, const char *f) { char t[300]; uint32_t k = 0; t[0] = 0; while (p < f && *p != '\n' && *p != '\r' && k < 290) t[k++] = *p++; t[k] = 0; ial(c, c == 4 ? "+ " : "- ", t); }
static void ia_difiere(const char *ruta, const struct des *d)
{
    struct fich *f = fi(ruta); if (!d->hay && f) { ial(0, "Nuevo: ", ruta); if (acaba(ruta, ".png")) return; const char *v[400]; int n = ia_lineas((const char *)f->d, f->n, v, 400); for (int i = 0; i < n && i < 6; i++) ia_lin(4, v[i], (const char *)f->d + f->n); if (n > 6) ial(6, "  \342\200\246", ""); return; }
    if (d->hay && !f) { ial(0, "Se quita: ", ruta); return; } if (!f || !d->d) return;
    ial(0, "Cambia: ", ruta); if (acaba(ruta, ".png")) return;
    static const char *a[600], *b[600]; int na = ia_lineas((const char *)d->d, d->n, a, 600), nb = ia_lineas((const char *)f->d, f->n, b, 600), i = 0, j = 0, m = 0; const char *fa = (const char *)d->d + d->n, *fb = (const char *)f->d + f->n;
    while ((i < na || j < nb) && m < 24) {
        if (i < na && j < nb && ia_ig(a[i], fa, b[j], fb)) { i++; j++; continue; }
        int k = 1, hecho = 0; for (; k < 60 && !hecho; k++) { if (j + k < nb && i < na && ia_ig(a[i], fa, b[j + k], fb)) { for (int q = 0; q < k && m < 24; q++, m++) ia_lin(4, b[j + q], fb); j += k; hecho = 1; } else if (i + k < na && j < nb && ia_ig(a[i + k], fa, b[j], fb)) { for (int q = 0; q < k && m < 24; q++, m++) ia_lin(5, a[i + q], fa); i += k; hecho = 1; } }
        if (!hecho) { if (i < na) { ia_lin(5, a[i++], fa); m++; } if (j < nb) { ia_lin(4, b[j++], fb); m++; } }
    }
    if (m >= 24) ial(6, "  \342\200\246 y m\303\241s", "");
}
static void ia_que(uint32_t g)                                            /* los archivos de ese grupo de cambios */
{
    for (int i = 0; i < g_ndes; i++) if (g_des[i].grupo > g) { int ya = 0; for (int j = 0; j < i; j++) if (g_des[j].grupo > g && igual(g_des[j].ruta, g_des[i].ruta)) ya = 1; if (!ya) { if (empieza(g_des[i].ruta, "niveles/")) { struct fich *f = fi(g_des[i].ruta); char nn[48]; cpy(nn, g_des[i].ruta + 8, sizeof nn); for (char *z = nn; *z; z++) if (*z == '.') { *z = 0; break; } ial(0, !f ? "Se quita el nivel: " : g_des[i].hay ? "Cambia el nivel: " : "Nuevo nivel: ", nn); } else ia_difiere(g_des[i].ruta, &g_des[i]); } }
}
static void ia_atras(uint32_t g) { while (g_ndes && g_des[g_ndes - 1].grupo > g) if (!deshaz(g_des, &g_ndes, g_reh, &g_nreh)) break; arbol(); }

/* ---------------------------------------------------------------- pedirselo */
#ifndef WEB_HOST_TEST
static int ia_soma(const char *sis, const char *pet, char *resp, uint32_t cap) { llm_trace_tag("neogeo"); resp[0] = 0; if (llm_chat_texto(sis, pet, 6000, resp, cap, 420000u) == 1) return 1; cpy(resp, llm_last_error[0] ? llm_last_error : "El modelo de lenguaje no ha contestado (mira Ajustes > Inteligencia artificial).", cap); return 0; }
#endif
static volatile int g_ia_bien;
static void ia_hilo(void *a)
{
    (void)a; int (*f)(const char *, const char *, char *, uint32_t) = neo_ia_modelo;
#ifndef WEB_HOST_TEST
    if (!f) f = ia_soma;
#endif
    g_ia_bien = f ? f(g_ia_sis, g_ia_pet, g_ia_resp, IA_RESP) : 0; __atomic_store_n(&g_ia, IA_RESPUESTA, __ATOMIC_RELEASE);
}
static void ia_lanza(void)
{
    if (!g_ia_resp && !(g_ia_resp = (char *)kmalloc(IA_RESP))) return;
    g_ia_resp[0] = 0; g_ia = IA_PENSANDO; g_ia_t0 = ahora(); g_ver++;
#ifdef WEB_HOST_TEST
    ia_hilo(0);
#else
    if (!thread_create("neogeo-ia", ia_hilo, 0)) { g_ia = IA_LIBRE; ial(3, "No se pudo empezar.", ""); }
#endif
}
static void ia_peticion(const char *mas)                                  /* mas: como ha ido lo anterior */
{
    if (g_ia_sis) kfree(g_ia_sis);
    if (g_ia_pet) kfree(g_ia_pet);
    texto_cierra(); arbol(); ia_t(IA_SIS); if (g_ia_trabajo) ia_t(IA_TRA); ia_formatos(); g_ia_sis = ia_saca();
    ia_t("EL JUEGO\n"); ia_resumen();
    if (!g_ia_trabajo || !g_ia_paso) { if (g_sel.tipo != N_NADA && g_sel.tipo != N_JUEGO && g_sel.ruta[0]) { ia_t("\nEl autor tiene delante esto:"); ia_archivo(g_sel.ruta); } }
    if (g_ia_lee[0]) { char q[100]; ia_t("\nLO QUE HAS PEDIDO VER"); for (const char *p = g_ia_lee; *p; ) { ia_pal(&p, q, sizeof q); if (q[0]) ia_archivo(q); p = salta(p); } g_ia_lee[0] = 0; }
    if (g_ia_trabajo) { ia_t("\nPASO "); ia_n(g_ia_paso + 1); ia_t(" DE "); ia_n(IA_PASOS); ia_t(" COMO MUCHO\n"); }
    if (mas && mas[0]) { ia_t("\nCOMO HA IDO LO ANTERIOR\n"); ia_t(mas); ia_t("\n"); }
    ia_t("\nLO QUE PIDE EL AUTOR\n"); ia_t(g_ia_mision); ia_t("\n"); g_ia_pet = ia_saca(); if (g_ia_sis && g_ia_pet) ia_lanza();
}
static void ia_empieza(const char *que)
{
    if (g_ia != IA_LIBRE || !que[0]) return;
    cpy(g_ia_mision, que, sizeof g_ia_mision); g_ia_paso = g_ia_mal = g_ia_para = 0; g_ia_lee[0] = 0; ial(1, que, ""); g_grupo++; g_des_t = 0; g_ia_g0 = g_grupo; ia_peticion(0);
}
static void ia_fin(int c, const char *t) { g_ia = IA_LIBRE; if (t[0]) ial(c, t, ""); g_ver++; }
static char g_ia_ido[3000];                                              /* lo que se le contara en el paso siguiente */
static void ia_sigue(void) { if (g_ia_para) { ia_fin(6, "Parado. Lo hecho hasta aqu\303\255 se queda; se puede deshacer."); return; } if (++g_ia_paso >= IA_PASOS) { ia_fin(6, "Se han gastado los pasos. P\303\255dele que siga si falta algo."); return; } ia_peticion(g_ia_ido); }
/* con lo cambiado puesto: montar, y ver que pasa */
static void ia_monta(void) { g_ia = IA_MONTA; int m = g_j.jugando || g_nerr ? M_VIVO : M_JUGAR; g_cambio = 0; monta(m); }
static void ia_responde(void)
{
    if (!g_ia_bien) { ia_fin(3, g_ia_resp && g_ia_resp[0] ? g_ia_resp : "La IA no ha contestado."); return; }
    if (g_ia_para) { ia_fin(6, "Parado."); return; }
    static char mal[1500]; uint32_t g = g_grupo; g_grupo++; g_des_t = 0; uint32_t g1 = g_grupo; int n = ia_aplica(g_ia_resp, mal, sizeof mal); for (int i = 0; i < g_ndes; i++) if (g_des[i].grupo > g1) g_des[i].grupo = g1;   /* todo el paso, de una vez */
    (void)g; g_grupo = g1; g_des_t = 0; g_ia_ido[0] = 0; if (mal[0]) { cat(g_ia_ido, "No se ha podido:\n", sizeof g_ia_ido); cat(g_ia_ido, mal, sizeof g_ia_ido); }
    if (g_ia_nota[0]) ial(0, g_ia_nota, "");
    if (!n) {
        if (g_ia_trabajo && (g_ia_lee[0] || g_ia_quiere[0]) && !g_ia_ok) { if (g_ia_quiere[0]) { ia_monta(); return; } ia_sigue(); return; }
        if (g_ia_trabajo && g_ia_ok) { ia_fin(2, "Trabajo acabado."); return; }
        if (++g_ia_mal > 1) { ia_fin(3, mal[0] ? mal : "No ha sabido hacerlo. Prueba a pedirlo de otra manera, o por partes."); return; }
        if (!mal[0]) cpy(g_ia_ido, "No has dado ninguna orden que se entienda. Responde solo con las ordenes.", sizeof g_ia_ido);
        ia_sigue(); return;
    }
    g_ia_mal = 0; ia_que(g1 - 1);
    if (!g_ia_trabajo || g_ia_pregunta) { ia_atras(g1 - 1); g_ia = IA_ENSENA; g_ver++; return; }   /* se ensena y se deja como estaba, hasta el visto bueno */
    ia_monta();
}
static void ia_acepta(int si)
{
    if (g_ia != IA_ENSENA) return;
    if (!si) { if (g_ia_trabajo) { cpy(g_ia_ido, "El autor no ha querido esos cambios. Propon otra cosa.", sizeof g_ia_ido); ial(6, "No.", ""); ia_fin(6, ""); } else ia_fin(6, "Lo dejo como estaba."); return; }
    static char mal[1500]; g_grupo++; g_des_t = 0; uint32_t g1 = g_grupo; char ido[3000]; cpy(ido, g_ia_ido, sizeof ido); (void)ia_aplica(g_ia_resp, mal, sizeof mal); for (int i = 0; i < g_ndes; i++) if (g_des[i].grupo > g1) g_des[i].grupo = g1;
    g_grupo = g1; g_des_t = 0; cpy(g_ia_ido, ido, sizeof g_ia_ido); ia_monta();
}
/* ha acabado de montarse, o de probarse */
static void ia_tras_montar(void)
{
    if (g_ia == IA_MONTA) {
        if (g_nerr) { cat(g_ia_ido, "Al montar hay errores:\n", sizeof g_ia_ido); for (int i = 0; i < g_nerr; i++) { cat(g_ia_ido, g_err_t[i], sizeof g_ia_ido); cat(g_ia_ido, "\n", sizeof g_ia_ido); } ial(3, "Al montarlo: ", g_err_t[0]); if (++g_ia_mal > 3) { ia_fin(3, "No consigue arreglarlo. Deshazlo, o p\303\255dele otra cosa."); return; } if (!g_ia_trabajo && g_ia_mal > 1) { ia_fin(3, "Se queda con ese error. Se puede deshacer."); return; } ial(6, "Lo corrige\342\200\246", ""); ia_sigue(); return; }
        g_ia_mal = 0; if (!g_ia_trabajo) { ia_fin(2, "Hecho. Ya est\303\241 en el juego."); return; }
        cat(g_ia_ido, "Se monta bien.\n", sizeof g_ia_ido); ial(2, "Montado.", ""); if (g_ia_quiere[0]) { g_ia = IA_PRUEBA; ial(6, "Jugando el nivel ", g_ia_quiere); pru_antes(); g_pr_cuanto = 0; g_pr_hace = 0; pru_empieza(g_ia_quiere); if (g_monta != M_PRUEBA) { cat(g_ia_ido, "No se ha podido probar.\n", sizeof g_ia_ido); ia_sigue(); } return; }
    } else if (g_ia == IA_PRUEBA) {
        struct prue q; if (pru_lee("nivel ", g_ia_quiere, &q, 0)) { cat(g_ia_ido, "El nivel ", sizeof g_ia_ido); cat(g_ia_ido, g_ia_quiere, sizeof g_ia_ido); if (q.pasa) { cat(g_ia_ido, " se puede pasar, en ", sizeof g_ia_ido); con_decimas(g_ia_ido, sizeof g_ia_ido, q.decimas); cat(g_ia_ido, ".\n", sizeof g_ia_ido); ial(2, "Se puede pasar: ", g_ia_quiere); } else { cat(g_ia_ido, " no se ha podido pasar. Donde mas se muere (columna, fila, veces):", sizeof g_ia_ido); for (int i = 0; i < q.nmue && i < 4; i++) { cat(g_ia_ido, " ", sizeof g_ia_ido); num(g_ia_ido, sizeof g_ia_ido, q.mue[i].x / 16); cat(g_ia_ido, ",", sizeof g_ia_ido); num(g_ia_ido, sizeof g_ia_ido, q.mue[i].y / 16); cat(g_ia_ido, ",", sizeof g_ia_ido); num(g_ia_ido, sizeof g_ia_ido, q.mue[i].n); cat(g_ia_ido, ";", sizeof g_ia_ido); } cat(g_ia_ido, " Lo mas lejos que llega: columna ", sizeof g_ia_ido); num(g_ia_ido, sizeof g_ia_ido, q.llega / 16); cat(g_ia_ido, ".\n", sizeof g_ia_ido); g_ia_ok = 0; ial(3, "No consigue pasarlo: ", g_ia_quiere); } }
        if (g_nerr) { cat(g_ia_ido, g_err_t[0], sizeof g_ia_ido); ial(3, g_err_t[0], ""); }
    }
    if (g_ia_ok) { ia_fin(2, "Trabajo acabado."); return; }
    ia_sigue();
}
static void ia_tick(void)
{
    int e = __atomic_load_n(&g_ia, __ATOMIC_ACQUIRE); if (e == IA_PENSANDO) { static uint64_t t; if (ahora() - t > 300) { t = ahora(); g_ver++; } return; }
    if (e == IA_RESPUESTA) { ia_responde(); return; }
    if ((e == IA_MONTA || e == IA_PRUEBA) && !g_monta && !g_monta_luego) ia_tras_montar();
}

/* ---------------------------------------------------------------- lo que se ve */
static struct rc g_ria;
static void pinta_ia(int x, int y, int w, int h)
{
    int e = g_ia, yy = y; g_ria.x = x; g_ria.y = y; g_ria.w = w; g_ria.h = h; ico(x, yy + 5, 20, I_IA, K_ACC); tx(x + 26, yy, 30, "Ayudante", 14, K_TXT, WF_BOLD); int xd = x + w; xd -= 28; (void)boton(xd, yy, 28, 28, I_CIERRA, 0, 0, A_IA, 0, "Cerrarlo. Sin \303\251l, no se usa ninguna IA"); xd -= 6;
    if (e == IA_LIBRE) { static const char *const Q[] = { "Una cosa", "Un trabajo" }; for (int i = 1; i >= 0; i--) { int q = tw(Q[i], 12, 0) + 18; xd -= q + 4; (void)boton(xd, yy, q, 28, 0, Q[i], g_ia_trabajo == i, A_IA, 1 + i, i ? "Varios pasos seguidos: cambia, monta, prueba y corrige" : "Un cambio en lo que tienes delante"); } }
    yy += 36; int ab = y + h - 38;                                        /* abajo, lo que se le pide */
    if (e == IA_LIBRE) { int bw = 36; tf_render(&g_iatf, x, ab, w - bw - 6, 34, g_ia_foco && !g_dlg.si, g_ia_trabajo ? "Hazme un nivel de nieve con\342\200\246" : g_sel.tipo == N_NIVEL ? "Pon m\303\241s monedas arriba\342\200\246" : g_sel.tipo == N_PERS ? "Que salte m\303\241s y dispare\342\200\246" : "P\303\255dele algo\342\200\246", K_TXT); zona(x, ab, w - bw - 6, 34, A_IA, 5); (void)boton(x + w - bw, ab, bw, 34, I_FLECHA, 0, g_ia_buf[0] ? 2 : -1, A_IA, 6, "Ped\303\255rselo (Intro)"); if (g_ia_trabajo) { ab -= 34; int q = g_ia_pregunta; rr(x, ab + 5, 34, 18, 9, q ? K_ACC : 0x00364257u); rr(x + (q ? 18 : 2), ab + 7, 14, 14, 7, 0x00FFFFFFu); tx(x + 42, ab, 28, "Preguntarme antes de cada paso", 12, K_DIM, 0); zona(x, ab, w, 28, A_IA, 7); } }
    else if (e == IA_ENSENA) { int q = boton(x, ab, 0, 34, I_BIEN, "Adelante", 2, A_IA, 3, "Hacer esos cambios"); q += 8 + boton(x + q + 8, ab, 0, 34, 0, "No", 0, A_IA, 4, "Dejarlo como estaba"); if (g_ia_trabajo) (void)boton(x + q + 8, ab, 0, 34, 0, "S\303\255 a todo", 0, A_IA, 10, "Los pasos que quedan, sin preguntar"); }
    else { char t[80]; cpy(t, e == IA_PENSANDO ? "Pensando" : e == IA_MONTA ? "Montando" : e == IA_PRUEBA ? "Jugando solo" : "Leyendo", sizeof t); if (g_ia_trabajo) { cat(t, " \302\267 paso ", sizeof t); num(t, sizeof t, g_ia_paso + 1); } cat(t, "\342\200\246 ", sizeof t); num(t, sizeof t, (int)((ahora() - g_ia_t0) / 1000)); cat(t, " s", sizeof t); tx(x, ab, 34, t, 13, K_ACC, 0); (void)boton(x + w - 74, ab, 74, 34, 0, g_ia_para ? "Parando" : "Parar", g_ia_para ? -1 : 0, A_IA, 8, "Acaba lo que est\303\241 haciendo y se para"); }
    if (e == IA_LIBRE && g_ndes && g_ia_g0 && g_des[g_ndes - 1].grupo > g_ia_g0) { ab -= 38; (void)boton(x, ab, 0, 32, I_DES, "Deshacer lo de la IA", 0, A_IA, 9, "Todo lo que ha cambiado con esta petici\303\263n, y lo de despu\303\251s"); }
    int al = ab - 8 - yy; if (al < 20) return;
    corta(x, yy, w, al); int tot = 0; static int lt[80]; for (int i = 0; i < g_nial; i++) { int c = g_ial[i].c, mono = c == 4 || c == 5; lt[i] = mono ? 17 : (parrafo(-4000, 0, w - (c == 1 ? 20 : 4), 18, g_ial[i].q, 13, 0, 8) * 18 + (c == 1 ? 14 : 5)); tot += lt[i]; }
    if (g_ia_desp > tot - al) g_ia_desp = tot - al;
    if (g_ia_desp < 0) g_ia_desp = 0;
    int f = tot > al ? yy + al - tot + g_ia_desp : yy;
    if (!g_nial) { static const char *const E[] = { "Cuenta lo que quieres con tus palabras. Antes de cambiar nada te lo ense\303\261a.", "Ejemplos: \302\253que el baboso vaya m\303\241s deprisa\302\273, \302\253a\303\261ade tres plataformas sobre el foso\302\273, \302\253una escena de despedida\302\273." }; int l = parrafo(x, yy, w, 18, E[0], 13, K_DIM, 4); (void)parrafo(x, yy + l * 18 + 8, w, 18, E[1], 13, K_DIM, 5); }
    for (int i = 0; i < g_nial; i++) { static const uint32_t K[] = { K_TXT, K_TXT, K_OK, 0x00F3A0A8u, 0x0074DDA8u, 0x00F08A94u, K_DIM }; int c = g_ial[i].c; if (f + lt[i] > yy && f < yy + al) { if (c == 1) { rr(x, f, w, lt[i] - 6, 8, K_CAJA2); (void)parrafo(x + 10, f + 3, w - 20, 18, g_ial[i].q, 13, K_TXT, 8); } else if (c == 4 || c == 5) { rect(x, f, w, 17, c == 4 ? 0x00122B25u : 0x002D1720u); txc(x + 4, f, w - 8, 17, g_ial[i].q, 11, K[c], WF_FAM_MONO); } else (void)parrafo(x, f, w - 4, 18, g_ial[i].q, 13, K[c], 8); } f += lt[i]; }
    corta_no();
}
static int ia_accion(int a, int v, int mx, int my)
{
    if (a != A_IA) return 0;
    g_ia_foco = 0; g_foco_juego = 0;
    switch (v) {
    case 0: g_ia_ver = !g_ia_ver; if (g_ia_ver) { if (!g_iatf.buf) { tf_init(&g_iatf, g_ia_buf, sizeof g_ia_buf, 0); g_iatf.prop = 1; } g_ia_foco = 1; } else if (g_ia == IA_ENSENA) ia_acepta(0); break;
    case 1: case 2: g_ia_trabajo = v - 1; g_ia_foco = 1; break;
    case 3: ia_acepta(1); break;
    case 4: ia_acepta(0); break;
    case 5: g_ia_foco = 1; tf_press(&g_iatf, mx, my, keyboard_shift_held()); break;
    case 6: if (g_ia_buf[0] && g_ia == IA_LIBRE) { char t[600]; cpy(t, g_ia_buf, sizeof t); tf_set(&g_iatf, ""); ia_empieza(t); } break;
    case 7: g_ia_pregunta = !g_ia_pregunta; break;
    case 8: g_ia_para = 1; if (g_ia == IA_PRUEBA) nj_cancela(); break;
    case 9: ia_atras(g_ia_g0); ial(6, "Deshecho.", ""); break;
    case 10: g_ia_pregunta = 0; ia_acepta(1); break;
    case 11: { char t[600] = "Arregla este error del juego: "; if (g_nerr) cat(t, g_err_t[0], sizeof t); g_ia_ver = 1; if (!g_iatf.buf) { tf_init(&g_iatf, g_ia_buf, sizeof g_ia_buf, 0); g_iatf.prop = 1; } g_ia_trabajo = 0; ia_empieza(t); break; }
    default: break;
    }
    return 1;
}
/* al cerrar el proyecto: lo que este pensando ya no vale (el hilo acaba solo y su respuesta se tira) */
static void ia_cierra(void) { if (g_ia == IA_PENSANDO) { g_ia_para = 1; } else g_ia = IA_LIBRE; g_nial = 0; g_ia_ver = g_ia_foco = 0; g_ia_g0 = 0; }
