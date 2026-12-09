/* SOMA_632_PRES_NUCLEO: el nucleo de Presentaciones en el anfitrion (con ASan): disenos y huecos, operaciones con diapositivas y
 * elementos, cambio de diseno sin perder texto, formato 4:3, el archivo (ida y vuelta identica, rechazo de lo malo y mutaciones al
 * azar), la maquetacion del texto (cortes, vinetas, autoajuste) y el dibujo (fondo del tema, formas con antialias, animaciones). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/apps/pres_core.h"

static int fallos, comprob;
#define CHECK(c, ...) do { comprob++; if (!(c)) { fallos++; if (fallos < 40) { printf("  FALLO (linea %d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)
static uint32_t rnd = 632; static uint32_t al(void) { rnd = rnd * 1103515245u + 12345u; return rnd >> 8; }

/* letra de mentira: cada byte mide px/2 (los de continuacion UTF-8, 0); el texto se pinta como una caja de su color */
static int ancho(void *u, const char *s, uint32_t n, int px, int fl) { (void)u; (void)fl; int w = 0; for (uint32_t i = 0; i < n; i++) if (((unsigned char)s[i] & 0xC0) != 0x80) w += px / 2; return w; }
static int ntextos;
static void pinta_txt(void *u, uint32_t *buf, int W, int H, int x, int y, const char *s, uint32_t n, int px, uint32_t rgb, int fl, int alpha)
{
    (void)u; (void)fl; ntextos++;
    int w = ancho(0, s, n, px, 0);
    for (int yy = y - px * 7 / 10; yy < y; yy++) for (int xx = x; xx < x + w; xx++) if (yy >= 0 && yy < H && xx >= 0 && xx < W && alpha > 128) buf[yy * W + xx] = rgb;
}
static int asc(void *u, int px) { (void)u; return px * 8 / 10; }
static uint32_t img_px[64 * 32];
static const uint32_t *img(void *u, const char *ruta, uint32_t *w, uint32_t *h) { (void)u; if (strcmp(ruta, "/foto.png")) return 0; *w = 64; *h = 32; return img_px; }
static const struct pr_lienzo LZ = { 0, ancho, pinta_txt, asc, img };

int main(void)
{
    static struct pr_pres p, q; static char t1[1 << 20], t2[1 << 20];
    for (int i = 0; i < 64 * 32; i++) img_px[i] = (i % 64) < 32 ? 0xFF0000 : 0x0000FF;
    /* ---- nueva y disenos */
    pr_nueva(&p, "Mi charla", 0, 0);
    CHECK(p.n == 1 && p.d[0].diseno == PR_D_PORTADA && pr_ancho(&p) == 1920, "nueva: una portada 16:9");
    CHECK(pr_hueco(&p.d[0], PR_P_TITULO) == 0 && pr_hueco(&p.d[0], PR_P_SUBTITULO) == 1, "portada: titulo y subtitulo");
    for (int d = 0; d < PR_D_N; d++) {
        int i = pr_diapo_anade(&p, (int)p.n - 1, d); CHECK(i == (int)p.n - 1, "anadir diseno %d", d);
        const struct pr_diapo *dp = &p.d[i];
        for (int k = 0; k < dp->nelem; k++) { const struct pr_elem *e = &dp->e[k]; CHECK(e->x >= 0 && e->y >= 0 && e->x + e->w <= 1920 && e->y + e->h <= PR_ALTO && e->w > 0 && e->h > 0, "diseno %s: hueco %d dentro del lienzo", pr_nombre_diseno(d), k); }
    }
    CHECK(pr_hueco(&p.d[3], PR_P_CUERPO2) >= 0, "dos columnas: cuerpo 2");
    CHECK(p.d[8].nelem == 0, "en blanco: nada");
    CHECK(pr_diapo_anade(&p, 99, 0) < 0 && pr_diapo_anade(&p, 0, 99) < 0, "anadir fuera de sitio: no");
    { int n0 = pr_guarda(&p, t1, sizeof t1); CHECK(n0 > 0 && pr_lee(&q, t1, (uint32_t)n0) == 0, "todos los disenos se guardan y se leen");
      int n0b = pr_guarda(&q, t2, sizeof t2); CHECK(n0b == n0 && !memcmp(t1, t2, (size_t)n0), "todos los disenos: ida y vuelta identica"); }
    /* ---- operaciones */
    pr_nueva(&p, "Ops", 1, 0);
    int a = pr_diapo_anade(&p, 0, PR_D_TITULO_TEXTO); CHECK(a == 1, "anadir detras de la portada");
    CHECK(pr_texto(&p, 1, pr_hueco(&p.d[1], PR_P_TITULO), "Uno") == 0, "texto");
    int b = pr_diapo_anade(&p, -1, PR_D_SECCION); CHECK(b == 0 && p.d[2].e[0].texto[0] == 'U', "anadir al principio empuja");
    CHECK(pr_diapo_mueve(&p, 2, 0) == 0 && !strcmp(p.d[0].e[0].texto, "Uno"), "mover al principio");
    CHECK(pr_diapo_duplica(&p, 0) == 1 && p.n == 4 && !strcmp(p.d[1].e[0].texto, "Uno"), "duplicar");
    CHECK(pr_diapo_quita(&p, 1) == 0 && p.n == 3, "quitar");
    { struct pr_pres *u = &q; pr_nueva(u, "x", 0, 0); CHECK(pr_diapo_quita(u, 0) < 0, "la ultima no se quita"); }
    int e = pr_elem_anade(&p, 0, PR_E_FORMA); CHECK(e == 2 && p.d[0].e[e].relleno == PR_C(PR_CT_ACENTO), "forma con el acento del tema");
    CHECK(pr_elem_orden(&p, 0, e, 0) == 0 && p.d[0].e[0].tipo == PR_E_FORMA && p.d[0].e[1].papel == PR_P_TITULO, "enviar al fondo");
    CHECK(pr_elem_orden(&p, 0, 0, 1) == 2 && p.d[0].e[2].tipo == PR_E_FORMA, "traer al frente");
    CHECK(pr_elem_quita(&p, 0, 2) == 0 && p.d[0].nelem == 2, "quitar elemento");
    for (int k = 0; k < PR_ELEM + 3; k++) (void)pr_elem_anade(&p, 2, PR_E_TEXTO);
    CHECK(p.d[2].nelem == PR_ELEM, "como mucho %d elementos", PR_ELEM);
    /* ---- cambiar de diseno no pierde nada */
    pr_nueva(&p, "Dis", 0, 0); a = pr_diapo_anade(&p, 0, PR_D_DOS_COLUMNAS);
    pr_texto(&p, a, pr_hueco(&p.d[a], PR_P_TITULO), "T"); pr_texto(&p, a, pr_hueco(&p.d[a], PR_P_CUERPO), "izq"); pr_texto(&p, a, pr_hueco(&p.d[a], PR_P_CUERPO2), "der");
    { int f = pr_elem_anade(&p, a, PR_E_FORMA); pr_texto(&p, a, f, "libre"); }
    CHECK(pr_diapo_diseno(&p, a, PR_D_TITULO_TEXTO) == 0, "a titulo y texto");
    { const struct pr_diapo *dp = &p.d[a]; int c = pr_hueco(dp, PR_P_CUERPO);
      CHECK(!strcmp(dp->e[pr_hueco(dp, PR_P_TITULO)].texto, "T") && c >= 0 && !strcmp(dp->e[c].texto, "izq\nder"), "las dos columnas se juntan en el cuerpo (%s)", c >= 0 ? dp->e[c].texto : "?");
      int hay = 0; for (int k = 0; k < dp->nelem; k++) if (!strcmp(dp->e[k].texto, "libre")) hay = 1; CHECK(hay, "el elemento libre sigue"); }
    CHECK(pr_diapo_diseno(&p, a, PR_D_BLANCO) == 0, "a en blanco");
    { const struct pr_diapo *dp = &p.d[a]; int t = 0; for (int k = 0; k < dp->nelem; k++) { if (!strcmp(dp->e[k].texto, "T")) t |= 1; if (!strcmp(dp->e[k].texto, "izq\nder")) t |= 2; }
      CHECK(t == 3, "en blanco: los textos pasan a elementos libres"); }
    /* ---- formato 4:3 */
    pr_nueva(&p, "F", 0, 0); { int x0 = p.d[0].e[0].x, w0 = p.d[0].e[0].w;
      CHECK(pr_pon_formato(&p, 1) == 0 && pr_ancho(&p) == 1440 && p.d[0].e[0].x == x0 * 1440 / 1920 && p.d[0].e[0].w == w0 * 1440 / 1920, "4:3 reescala"); }
    /* ---- archivo */
    pr_nueva(&p, "Archivo \\ con \"cosas\"", 4, 0);
    a = pr_diapo_anade(&p, 0, PR_D_TITULO_TEXTO);
    pr_texto(&p, a, 0, "T\xc3\xadtulo con \xc3\xb1");
    pr_texto(&p, a, 1, "Uno\n\tdos\n\t\ttres\\cuatro\n");
    strcpy(p.d[a].notas, "Notas del orador\ncon dos lineas");
    p.d[a].fondo = 0x123456; p.d[a].trans = PR_T_EMPUJA; p.d[a].trans_ms = 800; p.d[a].oculta = 1;
    e = pr_elem_anade(&p, a, PR_E_IMAGEN); strcpy(p.d[a].e[e].ruta, "/foto.png"); p.d[a].e[e].recorte = 1; p.d[a].e[e].flags = PR_SOMBRA;
    e = pr_elem_anade(&p, a, PR_E_FORMA); p.d[a].e[e].forma = PR_F_ESTRELLA; p.d[a].e[e].anim = PR_AN_SUBE; p.d[a].e[e].anim_orden = 2; p.d[a].e[e].borde = PR_C(PR_CT_SUAVE); p.d[a].e[e].relleno = PR_NADA; p.d[a].e[e].x = -50;
    pr_pon_formato(&p, 1);
    int n1 = pr_guarda(&p, t1, sizeof t1); CHECK(n1 > 0, "guardar");
    CHECK(pr_lee(&q, t1, (uint32_t)n1) == 0, "leer:\n%s", t1);
    int n2 = pr_guarda(&q, t2, sizeof t2); CHECK(n2 == n1 && !memcmp(t1, t2, (size_t)n1), "ida y vuelta identica");
    CHECK(!strcmp(q.nombre, p.nombre) && q.tema == 4 && q.ancho43 == 1 && q.n == p.n, "cabecera");
    CHECK(!strcmp(q.d[a].e[1].texto, "Uno\n\tdos\n\t\ttres\\cuatro\n") && !strcmp(q.d[a].notas, p.d[a].notas), "texto y notas con \\n, \\t y \\\\");
    CHECK(q.d[a].fondo == 0x123456 && q.d[a].trans == PR_T_EMPUJA && q.d[a].trans_ms == 800 && q.d[a].oculta == 1, "la diapositiva");
    CHECK(!memcmp(&q.d[a].e[3], &p.d[a].e[3], sizeof p.d[a].e[3]) && !memcmp(&q.d[a].e[2], &p.d[a].e[2], sizeof p.d[a].e[2]), "elementos identicos");
    CHECK(pr_guarda(&p, t2, 50) < 0, "si no cabe: -1");
    static const char *const MALOS[] = {
        "", "SOMA-PRES 2\n", "SOMA-PRES 1\n", "SOMA-PRES 1\ndiapo portada corte 0 - 0\nelem texto 0 0 0 10 10 rectangulo 0 0 0 0 40 t2 - - 4 100 nada 0 0 9\n",
        "SOMA-PRES 1\ndiapo nada corte 0 - 0\n", "SOMA-PRES 1\ndiapo portada corte 0 t9 0\n", "SOMA-PRES 1\ndiapo portada corte 0 zzzzzz 0\n",
        "SOMA-PRES 1\ntexto hola\ndiapo portada corte 0 - 0\n", "SOMA-PRES 1\ndiapo portada corte 0 - 0\nelem texto 0 0 0 0 10 rectangulo 0 0 0 0 40 t2 - - 4 100 nada 0 0\n",
        "SOMA-PRES 1\ndiapo portada corte 0 - 0\nelem texto 0 0 0 10 10 rectangulo 0 0 0 0 40 t2 - - 4 100 nada 0 0\ntexto a\\qb\n",
        "SOMA-PRES 1\ndiapo portada corte 0 - 0\nelem texto 0 0 0 10 10 rectangulo 0 0 0 0 40 t2 - - 4 100 nada 0 0\ntexto \xff\xfe\n",
        "SOMA-PRES 1\ntema 8\ndiapo portada corte 0 - 0\n", "SOMA-PRES 1\nformato 3:2\ndiapo portada corte 0 - 0\n", "SOMA-PRES 1\ndiapo portada corte 99999 - 0\n" };
    for (unsigned k = 0; k < sizeof MALOS / sizeof *MALOS; k++) CHECK(pr_lee(&q, MALOS[k], (uint32_t)strlen(MALOS[k])) != 0, "malo %u rechazado", k);
    { const char *bien = "SOMA-PRES 1\ndiapo blanco corte 0 - 0\n"; CHECK(pr_lee(&q, bien, (uint32_t)strlen(bien)) == 0 && q.n == 1 && q.d[0].nelem == 0, "minimo valido"); }
    { char big[200000]; int k = snprintf(big, sizeof big, "SOMA-PRES 1\n"); for (int i = 0; i < PR_MAX + 1; i++) k += snprintf(big + k, sizeof big - (size_t)k, "diapo blanco corte 0 - 0\n");
      CHECK(pr_lee(&q, big, (uint32_t)k) != 0, "mas de %d diapositivas: no", PR_MAX); }
    for (int it = 0; it < 3000; it++) {                               /* mutaciones al azar: nada se rompe; si se lee, se vuelve a guardar */
        memcpy(t2, t1, (size_t)n1); int n = n1;
        for (int m = 0; m < 1 + (int)(al() % 6); m++) { int pos = (int)(al() % (uint32_t)n); int op = (int)(al() % 3);
            if (op == 0) t2[pos] = (char)(al() & 0xFF); else if (op == 1 && n > 2) { memmove(t2 + pos, t2 + pos + 1, (size_t)(n - pos - 1)); n--; } else t2[pos] = "0123456789 \n-t\\"[al() % 15]; }
        if (pr_lee(&q, t2, (uint32_t)n) == 0) { static char t3[1 << 20]; int n3 = pr_guarda(&q, t3, sizeof t3); CHECK(n3 > 0, "mutacion %d: se vuelve a guardar", it);
            static struct pr_pres r; CHECK(n3 > 0 && pr_lee(&r, t3, (uint32_t)n3) == 0, "mutacion %d: y se vuelve a leer", it); }
    }
    /* ---- maquetar */
    struct pr_linea L[PR_LINEAS];
    int nl = pr_maqueta("hola mundo que tal", 200, 20, 0, 0, ancho, 0, L, PR_LINEAS);     /* 10 px por letra: 20 letras por linea */
    CHECK(nl == 1, "cabe en una linea (%d)", nl);
    nl = pr_maqueta("hola mundo que tal", 100, 20, 0, 0, ancho, 0, L, PR_LINEAS);
    CHECK(nl == 3 && L[0].len == 4 && L[1].len == 9 && L[2].len == 3, "corta por palabras: %d (%d %d %d)", nl, L[0].len, L[1].len, L[2].len);
    nl = pr_maqueta("supercalifragilistico", 100, 20, 0, 0, ancho, 0, L, PR_LINEAS);
    CHECK(nl == 3 && L[0].len == 10, "una palabra larga se parte (%d)", nl);
    nl = pr_maqueta("a\n\nb", 100, 20, 0, 0, ancho, 0, L, PR_LINEAS); CHECK(nl == 3 && L[1].len == 0, "parrafo vacio");
    nl = pr_maqueta("uno\n\tdos\n\t\ttres\ncuatro", 400, 20, 0, 1, ancho, 0, L, PR_LINEAS);
    CHECK(nl == 4 && L[0].nivel == 0 && L[1].nivel == 1 && L[2].nivel == 2 && L[3].nivel == 0 && L[3].num == 2 && L[1].num == 1, "niveles y numeracion");
    nl = pr_maqueta("\xc3\xb1\xc3\xb1\xc3\xb1\xc3\xb1\xc3\xb1", 20, 20, 0, 0, ancho, 0, L, PR_LINEAS);
    CHECK(nl == 3 && L[0].len == 4, "no parte una letra UTF-8 (%d, %d)", nl, L[0].len);
    for (int it = 0; it < 3000; it++) {                               /* al azar: ninguna linea se pasa (salvo una sola letra) y se cubre todo */
        char t[PR_TEXTO]; int n = (int)(al() % (PR_TEXTO - 1));
        for (int i = 0; i < n; i++) { uint32_t r = al() % 20; t[i] = r < 4 ? ' ' : r == 4 ? '\n' : r == 5 ? '\t' : (char)('a' + r); }
        t[n] = 0; int w = 20 + (int)(al() % 500), px = 8 + (int)(al() % 60), vin = (int)(al() & 1);
        nl = pr_maqueta(t, w, px, 0, vin, ancho, 0, L, PR_LINEAS);
        int ok = nl >= 0 && nl <= PR_LINEAS, letras = 0;
        for (int k = 0; k < nl; k++) {
            int sangra = (vin ? L[k].nivel + 1 : L[k].nivel) * px * 11 / 10, ww = w - sangra < px ? px : w - sangra;
            if (L[k].len > 1 && ancho(0, t + L[k].ini, L[k].len, px, 0) > ww) ok = 0;
            if (L[k].ini + L[k].len > n) ok = 0;
            for (int i = 0; i < L[k].len; i++) if (t[L[k].ini + i] != ' ') letras++;
        }
        int total = 0; for (int i = 0; i < n; i++) if (t[i] != ' ' && t[i] != '\n') total++;
        int tabs_ini = 0; { int i = 0; while (i < n) { int pe = i; while (pe < n && t[pe] != '\n') pe++; int a2 = i, lv = 0; while (a2 < pe && t[a2] == '\t' && lv < 4) { a2++; lv++; tabs_ini += 1; } i = pe + 1; } }
        CHECK(ok, "maqueta %d: lineas dentro", it);
        if (nl < PR_LINEAS) CHECK(letras == total - tabs_ini, "maqueta %d: no se pierde nada (%d de %d)", it, letras, total - tabs_ini);
    }
    { int px = pr_autoajuste("una frase bastante larga que no cabe en tan poco sitio de ninguna manera", 200, 60, 40, 0, 0, ancho, 0);
      nl = pr_maqueta("una frase bastante larga que no cabe en tan poco sitio de ninguna manera", 200, px, 0, 0, ancho, 0, L, PR_LINEAS);
      CHECK(px < 40 && px >= 20 && (pr_alto_texto(nl, L, px, 0) <= 60 || px == 20), "autoajuste: %d px", px); }
    CHECK(pr_autoajuste("corto", 400, 100, 40, 0, 0, ancho, 0) == 40, "si cabe, no cambia");
    /* ---- dibujar */
    static uint32_t buf[480 * 270];
    pr_nueva(&p, "Dibujo", 1, 0);                                     /* Claro: fondo blanco, barra azul a la izquierda */
    pr_pinta(&p, 0, buf, 480, 270, &LZ, 0, 0);
    CHECK(buf[135 * 480 + 240] == 0xFFFFFF || (buf[135 * 480 + 240] & 0xF0F0F0) == 0xF0F0F0, "fondo claro (%06x)", buf[135 * 480 + 240]);
    CHECK(buf[135 * 480 + 2] == 0x2563EB, "la barra del tema (%06x)", buf[135 * 480 + 2]);
    ntextos = 0; pr_pinta(&p, 0, buf, 480, 270, &LZ, 0, 0); CHECK(ntextos == 0, "presentando, los huecos vacios no se ven");
    ntextos = 0; pr_pinta(&p, 0, buf, 480, 270, &LZ, PR_MODO_EDITAR, 0); CHECK(ntextos == 2, "editando, sus pistas (%d)", ntextos);
    e = pr_elem_anade(&p, 0, PR_E_FORMA); struct pr_elem *f = &p.d[0].e[e];
    f->forma = PR_F_ELIPSE; f->x = 0; f->y = 0; f->w = 1920; f->h = 1080; f->relleno = 0x00FF00; f->texto[0] = 0;
    pr_pinta(&p, 0, buf, 480, 270, &LZ, 0, 0);
    CHECK(buf[135 * 480 + 240] == 0x00FF00, "elipse: el centro (%06x)", buf[135 * 480 + 240]);
    CHECK(buf[1 * 480 + 1] != 0x00FF00, "elipse: la esquina no");
    { uint32_t c = buf[135 * 480 + 0]; CHECK(c != 0x00FF00 && ((c >> 8) & 255) > 0x40, "elipse: el borde con antialias (%06x)", c); }
    f->forma = PR_F_TRIANGULO; pr_pinta(&p, 0, buf, 480, 270, &LZ, 0, 0);
    CHECK(buf[260 * 480 + 240] == 0x00FF00 && buf[10 * 480 + 20] != 0x00FF00 && buf[10 * 480 + 240] == 0x00FF00, "triangulo");
    f->forma = PR_F_ESTRELLA; pr_pinta(&p, 0, buf, 480, 270, &LZ, 0, 0);
    CHECK(buf[150 * 480 + 240] == 0x00FF00 && buf[5 * 480 + 5] != 0x00FF00, "estrella");
    f->anim = PR_AN_FUNDIDO; f->anim_orden = 1;
    struct pr_anim an = { 0, 0 }; pr_pinta(&p, 0, buf, 480, 270, &LZ, 0, &an); CHECK(buf[150 * 480 + 240] != 0x00FF00, "animacion: antes de su paso no se ve");
    an.paso = 1; an.fase = 500; pr_pinta(&p, 0, buf, 480, 270, &LZ, 0, &an); { uint32_t c = buf[150 * 480 + 240]; CHECK(c != 0x00FF00 && ((c >> 8) & 255) > 0x80, "a medias: mezclado (%06x)", c); }
    an.fase = 1000; pr_pinta(&p, 0, buf, 480, 270, &LZ, 0, &an); CHECK(buf[150 * 480 + 240] == 0x00FF00, "al final de su paso: entero");
    CHECK(pr_pasos(&p.d[0]) == 1, "pasos");
    f->anim = 0; f->tipo = PR_E_IMAGEN; strcpy(f->ruta, "/foto.png"); f->recorte = 0; f->x = 0; f->y = 0; f->w = 1920; f->h = 1080;
    pr_pinta(&p, 0, buf, 480, 270, &LZ, 0, 0);
    CHECK(buf[135 * 480 + 100] == 0xFF0000 && buf[135 * 480 + 380] == 0x0000FF, "imagen (llenar): izquierda roja, derecha azul (%06x %06x)", buf[135 * 480 + 100], buf[135 * 480 + 380]);
    f->recorte = 1; f->w = 960; pr_pinta(&p, 0, buf, 480, 270, &LZ, 0, 0);
    CHECK(buf[2 * 480 + 100] != 0xFF0000 && buf[100 * 480 + 100] == 0xFF0000, "imagen (encajar): bandas arriba");
    /* texto de verdad en una forma y vinetas */
    pr_nueva(&p, "T", 0, 0); a = pr_diapo_anade(&p, 0, PR_D_TITULO_TEXTO); pr_texto(&p, a, 0, "Hola"); pr_texto(&p, a, 1, "uno\ndos\n\ttres");
    ntextos = 0; pr_pinta(&p, a, buf, 480, 270, &LZ, 0, 0); CHECK(ntextos == 1 + 3 + 3, "titulo, tres lineas y tres vinetas (%d)", ntextos);
    /* al azar: presentaciones raras se dibujan sin salirse (ASan) a tamanos raros */
    for (int it = 0; it < 400; it++) {
        pr_nueva(&p, "azar", (int)(al() % PR_TEMAS), (int)(al() & 1));
        for (int d = 0; d < 3; d++) {
            int i = pr_diapo_anade(&p, (int)p.n - 1, (int)(al() % PR_D_N)); if (i < 0) break;
            for (int k = 0; k < 6; k++) { int el = pr_elem_anade(&p, i, 1 + (int)(al() % 3)); if (el < 0) break; struct pr_elem *x = &p.d[i].e[el];
                x->x = (int16_t)((int)(al() % 4000) - 1500); x->y = (int16_t)((int)(al() % 3000) - 1000); x->w = (int16_t)(1 + al() % 3000); x->h = (int16_t)(al() % 2000);
                x->forma = (uint8_t)(al() % PR_F_N); x->tam = (uint16_t)(6 + al() % 300); x->flags = (uint8_t)(al() & 31); x->borde = al() & 1 ? PR_C(al() % PR_CT_N) : PR_NADA;
                x->grosor = (uint8_t)(al() % 65); strcpy(x->texto, al() & 1 ? "Texto\n\tcon\n\t\tniveles y palabras muy largasssssssssssssssssssss" : ""); if (al() & 1) strcpy(x->ruta, "/foto.png");
                x->anim = (uint8_t)(al() % PR_AN_N); x->anim_orden = (uint8_t)(al() % 3); }
            int W = 8 + (int)(al() % 692), H = 8 + (int)(al() % 392); static uint32_t b2[700 * 400];
            struct pr_anim an2 = { (int)(al() % 3), (int)(al() % 1100) };
            pr_pinta(&p, i, b2, W, H, &LZ, al() & 1, al() & 1 ? &an2 : 0);
        }
    }
    printf("[pres_632] %d comprobaciones, %d fallos\n", comprob, fallos);
    return fallos ? 1 : 0;
}
