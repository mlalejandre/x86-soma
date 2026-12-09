/* SOMA_636_PRES_IA: crear presentaciones a partir de una frase (ver pres_ia_core.h). Puro: sin memoria dinamica ni libc. */
#include "pres_ia_core.h"

static uint32_t sl(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }
static void cp(char *d, uint32_t cap, const char *s, uint32_t n)       /* n bytes como mucho, sin partir una letra UTF-8 */
{
    if (!cap) return;
    uint32_t i = 0; for (; i < n && s[i] && i + 1 < cap; i++) d[i] = s[i];
    while (i > 0 && i < n && s[i] && ((unsigned char)s[i] & 0xC0) == 0x80) i--;
    d[i] = 0;
}
static void cat(char *d, uint32_t cap, const char *s) { uint32_t n = sl(d); for (uint32_t i = 0; s[i] && n + 1 < cap; i++) d[n++] = s[i]; d[n] = 0; }
static void catn(char *d, uint32_t cap, int v) { char t[12]; int k = 0; if (v < 0) v = 0; do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v); char o[12]; int j = 0; while (k) o[j++] = t[--k]; o[j] = 0; cat(d, cap, o); }
/* minusculas y sin tildes (para entender la frase) */
static void normaliza(const char *s, char *o, uint32_t cap)
{
    uint32_t k = 0;
    for (const unsigned char *u = (const unsigned char *)s; *u && k + 1 < cap; u++) {
        unsigned char c = *u;
        if (c == 0xC3 && u[1]) {
            unsigned char d = u[1]; u++;
            c = (d == 0xA1 || d == 0x81) ? 'a' : (d == 0xA9 || d == 0x89) ? 'e' : (d == 0xAD || d == 0x8D) ? 'i' : (d == 0xB3 || d == 0x93) ? 'o' : (d == 0xBA || d == 0x9A || d == 0xBC || d == 0x9C) ? 'u' : (d == 0xB1 || d == 0x91) ? 'n' : '?';
        }
        else if (c >= 'A' && c <= 'Z') c = (unsigned char)(c + 32);
        o[k++] = (char)c;
    }
    o[k] = 0;
}
static const char *busca(const char *h, const char *w) { uint32_t n = sl(w); for (; *h; h++) { uint32_t i = 0; while (i < n && h[i] == w[i]) i++; if (i == n) return h; } return 0; }
static int hay(const char *h, const char *w) { return busca(h, w) != 0; }
static int palabra(const char *h, const char *w)                      /* w como palabra entera */
{
    uint32_t n = sl(w);
    for (const char *p = h; (p = busca(p, w)) != 0; p++) {
        int ini = p == h || !((p[-1] >= 'a' && p[-1] <= 'z') || (p[-1] >= '0' && p[-1] <= '9'));
        int fin = !((p[n] >= 'a' && p[n] <= 'z') || (p[n] >= '0' && p[n] <= '9'));
        if (ini && fin) return 1;
    }
    return 0;
}
static int numero_ante(const char *f, const char *palabra_)          /* "8 diapositivas", "ocho diapositivas" */
{
    static const char *const N[] = { "cero", "una", "dos", "tres", "cuatro", "cinco", "seis", "siete", "ocho", "nueve", "diez", "once", "doce", "trece", "catorce", "quince", "dieciseis", "diecisiete", "dieciocho", "diecinueve", "veinte", 0 };
    const char *p = busca(f, palabra_); if (!p || p == f) return 0;
    const char *e = p; while (e > f && e[-1] == ' ') e--;
    const char *b = e; while (b > f && b[-1] != ' ') b--;
    if (b < e && *b >= '0' && *b <= '9') { int v = 0; for (const char *q = b; q < e && *q >= '0' && *q <= '9'; q++) v = v * 10 + (*q - '0'); return v; }
    for (int k = 1; N[k]; k++) { uint32_t n = sl(N[k]); if ((uint32_t)(e - b) == n) { int ok = 1; for (uint32_t i = 0; i < n; i++) if (b[i] != N[k][i]) ok = 0; if (ok) return k; } }
    if (e - b == 2 && b[0] == 'u' && b[1] == 'n') return 1;
    return 0;
}
int pr_ia_tema_para(const char *t)
{
    char f[200]; normaliza(t, f, sizeof f);
    static const struct { const char *w; int tema; } R[] = {
        { "empresa", 6 }, { "negocio", 6 }, { "ventas", 6 }, { "resultados", 6 }, { "informe", 6 }, { "trimestr", 6 }, { "estrategia", 6 }, { "proyecto", 6 }, { "cliente", 6 }, { "marketing", 6 }, { "presupuesto", 6 },
        { "naturaleza", 3 }, { "bosque", 3 }, { "planta", 3 }, { "ecolog", 3 }, { "medio ambiente", 3 }, { "jardin", 3 }, { "agricult", 3 }, { "animal", 3 }, { "sostenib", 3 }, { "clima", 3 },
        { "mar", 2 }, { "oceano", 2 }, { "agua", 2 }, { "playa", 2 }, { "viaje", 2 }, { "rio", 2 },
        { "arte", 5 }, { "historia", 5 }, { "literatura", 5 }, { "poesia", 5 }, { "filosof", 5 }, { "museo", 5 }, { "libro", 5 },
        { "programa", 7 }, { "software", 7 }, { "datos", 7 }, { "inteligencia artificial", 7 }, { "ordenador", 7 }, { "informatica", 7 }, { "codigo", 7 }, { "red", 7 }, { "ciberseg", 7 }, { "matemat", 7 }, { "fisica", 7 },
        { "fiesta", 4 }, { "musica", 4 }, { "cumpleanos", 4 }, { "verano", 4 }, { "atardecer", 4 }, { "cine", 4 }, { "deporte", 4 },
        { "colegio", 1 }, { "ninos", 1 }, { "clase", 1 }, { "salud", 1 }, { "medicina", 1 }, { "cocina", 1 }, { "receta", 1 },
        { 0, 0 } };
    for (int k = 0; R[k].w; k++) if (R[k].w[0] && (sl(R[k].w) > 3 ? hay(f, R[k].w) : palabra(f, R[k].w))) return R[k].tema;
    return 0;
}
int pr_ia_entiende(const char *frase, struct pr_ia_pide *p)
{
    char f[600]; normaliza(frase, f, sizeof f);
    for (uint32_t i = 0; i < sizeof *p; i++) ((uint8_t *)p)[i] = 0;
    p->tema_visual = -1;
    static const char *const QUE[] = { "presentacion", "diapositiva", "powerpoint", "power point", "keynote", "slides", "transparencias", 0 };
    static const char *const HAZ[] = { "haz", "hazme", "crea", "creame", "genera", "generame", "prepara", "preparame", "monta", "diseña", "disena", "disename", "elabora", "elaborame",
                                       "necesito", "quiero", "me hace falta", "convierte", "conviertelo", "conviertela", "pasa", "pasalo", "pasame", "transforma", "construye", "redacta", "escribe", "podrias", "puedes", 0 };
    int q = 0, h = 0; for (int k = 0; QUE[k]; k++) if (hay(f, QUE[k])) q = 1;
    for (int k = 0; HAZ[k]; k++) if (palabra(f, HAZ[k])) h = 1;
    if (!q || !h) return 0;
    /* lo que no es crear una: abrir, presentar la que hay, preguntas */
    static const char *const NO[] = { "que es una presentacion", "como se hace una presentacion", "como hago una presentacion", "abre la presentacion", "abre mi presentacion", "presenta la", 0 };
    for (int k = 0; NO[k]; k++) if (hay(f, NO[k])) return 0;
    p->n = numero_ante(f, "diapositiva"); if (!p->n) p->n = numero_ante(f, "transparencia"); if (!p->n) p->n = numero_ante(f, "slide");
    if (p->n > PR_MAX) p->n = PR_MAX;
    if (hay(f, "4:3") || hay(f, "4 por 3") || hay(f, "cuadrad") || hay(f, "antigu")) p->ancho43 = 1;
    if (hay(f, "animacion") || hay(f, "animad") || hay(f, "efectos")) p->animar = 1;
    if (hay(f, "pdf")) p->pdf = 1;
    if (hay(f, "powerpoint") && (hay(f, "exporta") || hay(f, "guarda") || hay(f, "en powerpoint") || hay(f, "pptx") || hay(f, "formato powerpoint"))) p->pptx = 1;
    if (hay(f, "pptx")) p->pptx = 1;
    if (hay(f, "y presentala") || hay(f, "y empieza a presentar") || hay(f, "pantalla completa")) p->presentar = 1;
    if (hay(f, "este documento") || hay(f, "el documento abierto") || hay(f, "del documento") || hay(f, "mi documento") || hay(f, "el documento que tengo")) p->del_documento = 1;
    if (hay(f, "ninos") || hay(f, "infantil") || hay(f, "primaria")) p->publico = 1;
    else if (hay(f, "empresa") || hay(f, "cliente") || hay(f, "inversor") || hay(f, "directiv") || hay(f, "profesional") || hay(f, "reunion")) p->publico = 2;
    else if (hay(f, "clase") || hay(f, "universidad") || hay(f, "alumnos") || hay(f, "examen") || hay(f, "tesis")) p->publico = 3;
    for (int k = 0; k < PR_TEMAS; k++) { char tn[40]; normaliza(pr_tema(k)->nombre, tn, sizeof tn); char a[60] = "tema "; cat(a, sizeof a, tn); char b[60] = "estilo "; cat(b, sizeof b, tn);
        if (hay(f, a) || hay(f, b) || (k != 0 && palabra(f, tn) && (hay(f, "tema") || hay(f, "estilo") || hay(f, "colores")))) p->tema_visual = k; }
    if (p->tema_visual < 0) { if (hay(f, "oscur") || hay(f, "noche") || hay(f, "negra")) p->tema_visual = 7; else if (hay(f, "elegante") || hay(f, "minimal") || hay(f, "sobri")) p->tema_visual = 5; else if (hay(f, "seria") || hay(f, "formal") || hay(f, "corporativ")) p->tema_visual = 6; else if (hay(f, "clara") || hay(f, "blanca")) p->tema_visual = 1; else if (hay(f, "alegre") || hay(f, "colorid")) p->tema_visual = 4; }
    /* la fuente: "a partir de /ruta" */
    const char *o = frase; const char *r = 0;
    for (const char *z = o; *z; z++) if (*z == '/' && (z == o || z[-1] == ' ')) { r = z; break; }
    if (r) { uint32_t k = 0; while (r[k] && r[k] != ' ' && r[k] != ',' && k + 1 < sizeof p->fuente) { p->fuente[k] = r[k]; k++; } while (k && (p->fuente[k - 1] == '.' || p->fuente[k - 1] == ')')) k--; p->fuente[k] = 0; }
    /* el tema: lo que va detras de "sobre", "acerca de", "de" (sin lo que viene despues: ", estilo...", " con ", " para ") */
    static const char *const SOBRE[] = { "sobre ", "acerca de ", "acerca del ", "que hable de ", "que trate de ", "titulada ", "llamada ", "explicando ", "para explicar ", 0 };
    const char *a = 0; uint32_t off = 0;
    for (int k = 0; SOBRE[k] && !a; k++) { const char *x = busca(f, SOBRE[k]); if (x) { a = x + sl(SOBRE[k]); off = (uint32_t)(a - f); } }
    if (!a) {                                                             /* "una presentacion de la revolucion francesa" */
        const char *x = busca(f, "presentacion de "); if (x && !busca(x, "diapositiva")) { a = x + 16; off = (uint32_t)(a - f); }
        if (!a) { x = busca(f, "diapositivas de "); if (x) { a = x + 16; off = (uint32_t)(a - f); } }
    }
    if (a) {
        uint32_t fin = sl(a);
        static const char *const CORTA[] = { ",", ".", " con ", " para ", " en pdf", " en powerpoint", " y exporta", " y guarda", " y presenta", " estilo ", " tema ", " de unas ", " de unos ", " en 4:3", " en formato", " que dure", " de ", 0 };
        for (int k = 0; CORTA[k]; k++) { const char *c = busca(a, CORTA[k]); if (c && (uint32_t)(c - a) < fin && (k != 16 || (c - a) > 12)) fin = (uint32_t)(c - a); }
        static const char *const CUANTAS[] = { " diapositiva", " transparencia", " slide", " pagina", 0 };   /* "... de 5 diapositivas": fuera */
        for (int k = 0; CUANTAS[k]; k++) { const char *c = busca(a, CUANTAS[k]); if (!c || (uint32_t)(c - a) >= fin) continue;
            uint32_t e = (uint32_t)(c - a); while (e && a[e - 1] != ' ') e--;                       /* el numero */
            while (e && a[e - 1] == ' ') e--;
            static const char *const CON[] = { " de", " con", " en", " y", " unas", 0 };
            for (int m = 0; CON[m]; m++) { uint32_t n = sl(CON[m]); if (e >= n && busca(a + e - n, CON[m]) == a + e - n) { e -= n; break; } }
            if (e < fin) fin = e; }
        for (;;) {                                                       /* y sin un " y" o " e" colgando */
            while (fin && (a[fin - 1] == ' ' || a[fin - 1] == ',')) fin--;
            if (fin >= 2 && a[fin - 1] == 'y' && a[fin - 2] == ' ') { fin -= 2; continue; }
            if (fin >= 2 && a[fin - 1] == 'e' && a[fin - 2] == ' ') { fin -= 2; continue; }
            break; }
        if (fin > sizeof p->tema - 1) fin = sizeof p->tema - 1;
        /* el tema con sus mayusculas y tildes: el mismo trozo en la frase original (la normalizada mide lo mismo salvo las tildes) */
        uint32_t i = 0, j = 0;                                            /* avanzar en la original hasta el desplazamiento "off" de la normalizada */
        const unsigned char *u = (const unsigned char *)frase;
        while (u[i] && j < off) { i += u[i] == 0xC3 && u[i + 1] ? 2 : 1; j++; }
        uint32_t i0 = i, jj = 0; while (u[i] && jj < fin) { i += u[i] == 0xC3 && u[i + 1] ? 2 : 1; jj++; }
        cp(p->tema, sizeof p->tema, frase + i0, i - i0);
        uint32_t L = sl(p->tema); while (L && (p->tema[L - 1] == ' ' || p->tema[L - 1] == '.' || p->tema[L - 1] == '?')) p->tema[--L] = 0;
    }
    return 1;
}
void pr_ia_prompt(const struct pr_ia_pide *p, char *sys, uint32_t scap, char *usr, uint32_t ucap)
{
    sys[0] = 0; usr[0] = 0;
    cat(sys, scap, "Eres un experto en presentaciones claras y bonitas. Escribe el guion de una presentacion en espanol, en Markdown y SOLO en Markdown, con este formato exacto:\n"
                   "# Titulo de la presentacion\nUna frase de subtitulo.\n\n## Titulo de la diapositiva\n- Idea breve (como mucho 12 palabras)\n  - Detalle opcional\n- Otra idea\nNotas: lo que dira el orador en esta diapositiva (2 o 3 frases).\n\n"
                   "Reglas: cada diapositiva con 3 a 5 vinetas cortas (nunca parrafos largos); empieza con una diapositiva de agenda; incluye datos concretos y ejemplos; "
                   "si conviene, una diapositiva con una cita en una linea que empiece por '> ' y termine con ' -- autor'; termina con una diapositiva de conclusiones. "
                   "Si hay cifras que comparar, una diapositiva puede llevar (en lugar de vinetas) una tabla Markdown corta (| Columna | Columna |, como mucho 6 filas) "
                   "o un grafico asi: una linea ```grafico columnas (o barras, lineas, tarta), una linea | | Serie |, una linea por categoria | Nombre | 12 |, y ```. "
                   "No pongas nada antes del titulo ni despues de la ultima diapositiva.");
    cat(usr, ucap, "Tema: "); cat(usr, ucap, p->tema[0] ? p->tema : "el tema que pida la persona");
    /* SOMA_646_ORQUESTA: la portada y el cierre ("Gracias") los pone SOMA y cuentan en lo pedido: con "ocho diapositivas" se le pedian
     * 7 al modelo y luego se quitaba la ultima (las conclusiones) para que cupiera el cierre */
    cat(usr, ucap, "\nNumero de diapositivas (sin contar la portada ni la de cierre, que las pone SOMA): "); catn(usr, ucap, p->n ? (p->n > 3 ? p->n - 2 : 1) : 8);
    if (p->publico == 1) cat(usr, ucap, "\nPublico: ninos de primaria (frases sencillas, ejemplos cercanos).");
    else if (p->publico == 2) cat(usr, ucap, "\nPublico: profesional (directo, con cifras, conclusiones accionables).");
    else if (p->publico == 3) cat(usr, ucap, "\nPublico: una clase (didactico, con definiciones y ejemplos).");
}

/* ------------------------------------------------------------------ guion -> diapositivas */
struct arma { struct pr_pres *p; const struct pr_ia_pide *q; int d, cuerpo; uint32_t lineas; char titulo[160]; int cont; };
static void recorta(char *t, uint32_t max)                            /* una vineta: como mucho max bytes, por una palabra */
{
    uint32_t n = sl(t); if (n <= max) return;
    uint32_t k = max; while (k > max / 2 && t[k] != ' ') k--;
    if (k <= max / 2) { k = max; while (k && ((unsigned char)t[k] & 0xC0) == 0x80) k--; }
    t[k] = 0; cat(t, max + 8, "\xe2\x80\xa6");
}
static int nueva(struct arma *A, int diseno, const char *titulo)
{
    if (A->p->n >= PR_MAX) return -1;
    int i = pr_diapo_anade(A->p, (int)A->p->n - 1, diseno); if (i < 0) return -1;
    A->d = i; A->cuerpo = pr_hueco(&A->p->d[i], PR_P_CUERPO); A->lineas = 0;
    if (titulo) { int t = pr_hueco(&A->p->d[i], PR_P_TITULO); if (t >= 0) cp(A->p->d[i].e[t].texto, PR_TEXTO, titulo, PR_TEXTO); }
    return i;
}
static void vineta(struct arma *A, const char *t, int nivel, int numerada)
{
    if (A->d < 0 || A->cuerpo < 0) { if (nueva(A, PR_D_TITULO_TEXTO, A->titulo[0] ? A->titulo : 0) < 0) return; }
    if (A->lineas >= 6) {                                                /* no cabe: sigue en otra con el mismo titulo */
        char tt[180]; cp(tt, sizeof tt, A->titulo, sizeof tt); cat(tt, sizeof tt, " (cont.)");
        if (nueva(A, PR_D_TITULO_TEXTO, tt) < 0) return;
    }
    struct pr_elem *e = &A->p->d[A->d].e[A->cuerpo];
    char v[180]; cp(v, sizeof v, t, sizeof v); recorta(v, 110);
    uint32_t n = sl(e->texto);
    if (n + sl(v) + 8 >= PR_TEXTO) return;
    if (n) e->texto[n++] = '\n';
    for (int k = 0; k < nivel && k < 3; k++) e->texto[n++] = '\t';
    e->texto[n] = 0; cat(e->texto, PR_TEXTO, v);
    if (numerada) { e->flags &= (uint8_t)~PR_VINETAS; e->flags |= PR_NUMERADA; }
    A->lineas++;
}
/* lo generado no puede llevar UTF-8 roto ni caracteres de control (el archivo de SOMA no los admite): '?' o espacio */
static void sano(char *s, int lineas)
{
    uint8_t *u = (uint8_t *)s;
    while (*u) {
        uint32_t n = *u < 0x80 ? 0 : (*u & 0xE0) == 0xC0 && *u >= 0xC2 ? 1 : (*u & 0xF0) == 0xE0 ? 2 : (*u & 0xF8) == 0xF0 && *u <= 0xF4 ? 3 : 9, ok = n != 9;
        for (uint32_t k = 1; ok && k <= n; k++) if ((u[k] & 0xC0) != 0x80) ok = 0;
        if (!ok) { *u++ = '?'; continue; }
        if (!n && *u < 0x20 && !(lineas && (*u == '\n' || *u == '\t'))) *u = ' ';
        u += n + 1;
    }
}
static void mayus1(char *t)                                            /* la primera letra en mayuscula (ASCII y a-con-tilde, n-con-virgulilla...) */
{
    unsigned char *u = (unsigned char *)t;
    if (u[0] >= 'a' && u[0] <= 'z') u[0] = (unsigned char)(u[0] - 32);
    else if (u[0] == 0xC3 && u[1] >= 0xA0 && u[1] <= 0xBE && u[1] != 0xB7) u[1] = (unsigned char)(u[1] - 0x20);
}
/* SOMA_639_PRES_PRO: una fila "| a | b |" (o "a; b") -> las celdas separadas por '\t'; 0 si es la raya "|---|---|" */
static int fila_md(const char *t, char *o, uint32_t cap)
{
    uint32_t k = 0; int celdas = 0, raya = 1; char sep = '|'; o[0] = 0;
    { const char *z = t; int hay = 0; while (*z) { if (*z == '|') hay = 1; z++; } if (!hay) sep = ';'; }
    if (*t == sep) t++;
    while (*t) {
        const char *a = t; while (*t && *t != sep) t++;
        const char *b = t; while (a < b && *a == ' ') a++;
        while (b > a && b[-1] == ' ') b--;
        if (!*t && a == b) break;                                          /* tras el ultimo '|' */
        for (const char *z = a; z < b; z++) if (*z != '-' && *z != ':' && *z != ' ') raya = 0;
        if (celdas && k + 1 < cap) o[k++] = '\t';
        for (const char *z = a; z < b && k + 1 < cap; z++) o[k++] = (*z == '\t') ? ' ' : *z;
        o[k] = 0; celdas++;
        if (*t) t++;
        if (celdas >= PR_TAB_COL) break;
    }
    return raya ? 0 : celdas;
}
/* una tabla o un grafico en su diapositiva: la de ahora si aun no tiene texto en el cuerpo; si no, otra con el mismo titulo */
static void pon_datos(struct arma *A, int tipo, int forma, const char *datos)
{
    struct pr_pres *p = A->p; int d = A->d;
    int vacia = d > 0 && A->cuerpo >= 0 && !p->d[d].e[A->cuerpo].texto[0] && p->d[d].diseno == PR_D_TITULO_TEXTO;
    if (vacia) pr_diapo_diseno(p, d, PR_D_SOLO_TITULO);
    else { d = nueva(A, PR_D_SOLO_TITULO, A->titulo[0] ? A->titulo : 0); if (d < 0) return; }
    int k = pr_elem_anade(p, d, tipo); if (k < 0) return;
    struct pr_elem *e = &p->d[d].e[k]; int W = pr_ancho(p), m = W >= 1900 ? 120 : 96, nf = 1, nc = 1;
    cp(e->texto, PR_TEXTO, datos, PR_TEXTO); pr_celdas(e->texto, &nf, &nc);
    e->forma = (uint8_t)forma; e->x = (int16_t)m; e->y = 260; e->w = (int16_t)(W - 2 * m);
    e->h = (int16_t)(tipo == PR_E_TABLA ? (nf * 90 < 720 ? nf * 90 : 720) : 720);
    if (tipo == PR_E_TABLA && nc <= 3) { e->w = (int16_t)(W * 2 / 3); e->x = (int16_t)((W - e->w) / 2); }
    if (A->q->animar) { e->anim = PR_AN_FUNDIDO; e->anim_orden = 1; }
    A->d = d; A->cuerpo = -1; A->lineas = 0;
}
static int espacios(const char *s) { int n = 0; while (*s == ' ' || *s == '\t') { n += *s == '\t' ? 2 : 1; s++; } return n; }
static void limpia_md(char *t)                                         /* sin ** __ ` y con los enlaces como su texto */
{
    char o[600]; uint32_t k = 0;
    for (uint32_t i = 0; t[i] && k + 1 < sizeof o; i++) {
        if ((t[i] == '*' && t[i + 1] == '*') || (t[i] == '_' && t[i + 1] == '_')) { i++; continue; }
        if (t[i] == '`') continue;
        if (t[i] == '[') { uint32_t j = i + 1; while (t[j] && t[j] != ']') j++; if (t[j] == ']' && t[j + 1] == '(') { uint32_t z = j + 2; while (t[z] && t[z] != ')') z++; if (t[z] == ')') { for (uint32_t a = i + 1; a < j && k + 1 < sizeof o; a++) o[k++] = t[a]; i = z; continue; } } }
        o[k++] = t[i];
    }
    o[k] = 0; cp(t, 600, o, sizeof o);
}
int pr_ia_markdown(const char *md, const struct pr_ia_pide *q, struct pr_pres *out)
{
    int tema = q->tema_visual >= 0 ? q->tema_visual : pr_ia_tema_para(q->tema[0] ? q->tema : md);
    pr_nueva(out, q->tema[0] ? q->tema : "Presentaci\xc3\xb3n", tema, q->ancho43);
    struct arma A = { out, q, 0, -1, 0, { 0 }, 0 };
    int portada_tit = 0, portada_sub = 0, hay_algo = 0;
    const char *s = md; char ln[600];
    while (*s) {
        const char *e = s; while (*e && *e != '\n') e++;
        uint32_t n = (uint32_t)(e - s); cp(ln, sizeof ln, s, n < sizeof ln - 1 ? n : sizeof ln - 1);
        s = *e ? e + 1 : e;
        uint32_t L = sl(ln); while (L && (ln[L - 1] == '\r' || ln[L - 1] == ' ')) ln[--L] = 0;
        int sp = espacios(ln); const char *t = ln; while (*t == ' ' || *t == '\t') t++;
        if (!*t) continue;
        if (t[0] == '`' && t[1] == '`' && t[2] == '`' && t[3] == 'g' && t[4] == 'r' && t[5] == 'a' && t[6] == 'f') {   /* SOMA_639: ```grafico tipo */
            const char *ti = t + 3; while (*ti && *ti != ' ') ti++;
            while (*ti == ' ') ti++;
            int forma = PR_G_COLUMNAS;
            if (ti[0] == 'b') forma = PR_G_BARRAS;
            else if (ti[0] == 'l') forma = PR_G_LINEAS;
            else if (ti[0] == 't' || ti[0] == 'q') forma = PR_G_TARTA;
            else if (ti[0] == 'a' || ti[0] == 'd') forma = PR_G_ANILLO;
            char datos[PR_TEXTO]; uint32_t dn = 0; datos[0] = 0; int filas = 0;
            while (*s) {
                const char *e2 = s; while (*e2 && *e2 != '\n') e2++;
                char l2[600]; uint32_t n2 = (uint32_t)(e2 - s); cp(l2, sizeof l2, s, n2 < sizeof l2 - 1 ? n2 : sizeof l2 - 1); s = *e2 ? e2 + 1 : e2;
                const char *u2 = l2; while (*u2 == ' ') u2++;
                if (u2[0] == '`' && u2[1] == '`' && u2[2] == '`') break;
                char f2[600]; if (!*u2 || !fila_md(u2, f2, sizeof f2) || filas >= PR_TAB_FIL) continue;
                limpia_md(f2);
                if (filas && dn + 1 < sizeof datos) datos[dn++] = '\n';
                for (uint32_t z = 0; f2[z] && dn + 1 < sizeof datos; z++) datos[dn++] = f2[z];
                datos[dn] = 0; filas++;
            }
            if (filas >= 2) { pon_datos(&A, PR_E_GRAFICO, forma, datos); hay_algo = 1; }
            continue;
        }
        if (t[0] == '|') {                                                /* SOMA_639: una tabla Markdown */
            char datos[PR_TEXTO]; uint32_t dn = 0; datos[0] = 0; int filas = 0; const char *u2 = t;
            for (;;) {
                char f2[600]; if (fila_md(u2, f2, sizeof f2) && filas < PR_TAB_FIL) { limpia_md(f2); if (filas && dn + 1 < sizeof datos) datos[dn++] = '\n'; for (uint32_t z = 0; f2[z] && dn + 1 < sizeof datos; z++) datos[dn++] = f2[z]; datos[dn] = 0; filas++; }
                const char *e2 = s; while (*e2 && *e2 != '\n') e2++;
                const char *v2 = s; while (v2 < e2 && *v2 == ' ') v2++;
                if (v2 >= e2 || *v2 != '|') break;
                cp(ln, sizeof ln, v2, (uint32_t)(e2 - v2) < sizeof ln - 1 ? (uint32_t)(e2 - v2) : sizeof ln - 1); u2 = ln;
                s = *e2 ? e2 + 1 : e2;
            }
            if (filas >= 2) { pon_datos(&A, PR_E_TABLA, PR_TB_CABECERA | PR_TB_BANDAS, datos); hay_algo = 1; }
            continue;
        }
        if ((t[0] == '`' && t[1] == '`' && t[2] == '`') || (t[0] == '-' && t[1] == '-' && t[2] == '-' && !t[3])) continue;   /* vallas y rayas */
        if (t[0] == '#' && t[1] == ' ') {                                 /* # titulo (o, mas tarde, una seccion) */
            char x[600]; cp(x, sizeof x, t + 2, sizeof x); limpia_md(x);
            if (!portada_tit) { int h = pr_hueco(&out->d[0], PR_P_TITULO); cp(out->d[0].e[h].texto, PR_TEXTO, x, PR_TEXTO); cp(out->nombre, sizeof out->nombre, x, sizeof out->nombre); portada_tit = 1; A.d = 0; A.cuerpo = -1; continue; }
            int i = nueva(&A, PR_D_SECCION, x); if (i >= 0) A.cuerpo = -1;
            continue;
        }
        int wiki = t[0] == '=' && t[1] == '=' && t[2] != '=';
        if ((t[0] == '#' && t[1] == '#' && t[2] == ' ') || wiki) {          /* ## diapositiva (o == Seccion == de la Wikipedia) */
            const char *x0 = wiki ? t + 2 : t + 3; while (*x0 == ' ' || *x0 == '=') x0++;
            char x[600]; cp(x, sizeof x, x0, sizeof x); uint32_t k = sl(x); while (k && (x[k - 1] == '=' || x[k - 1] == ' ')) x[--k] = 0; limpia_md(x);
            cp(A.titulo, sizeof A.titulo, x, sizeof A.titulo);
            if (nueva(&A, PR_D_TITULO_TEXTO, x) < 0) break;
            hay_algo = 1; continue;
        }
        if (t[0] == '=' && t[1] == '=' && t[2] == '=') {                    /* === seccion === */
            const char *x0 = t; while (*x0 == '=' || *x0 == ' ') x0++; char x[600]; cp(x, sizeof x, x0, sizeof x); uint32_t k = sl(x); while (k && (x[k - 1] == '=' || x[k - 1] == ' ')) x[--k] = 0;
            if (nueva(&A, PR_D_SECCION, x) >= 0) A.cuerpo = -1;
            continue;
        }
        if (t[0] == '#' && t[1] == '#' && t[2] == '#') {                    /* ### subtitulo: una vineta de primer nivel */
            const char *x0 = t; while (*x0 == '#' || *x0 == ' ') x0++; char x[600]; cp(x, sizeof x, x0, sizeof x); limpia_md(x);
            if (A.d > 0) vineta(&A, x, 0, 0);
            continue;
        }
        if ((t[0] == 'N' || t[0] == 'n') && t[1] == 'o' && t[2] == 't' && t[3] == 'a' && t[4] == 's' && t[5] == ':') {   /* Notas: ... */
            const char *x = t + 6; while (*x == ' ') x++;
            char *no = out->d[A.d].notas; uint32_t k = sl(no); if (k && k + 2 < PR_NOTAS) no[k++] = '\n'; no[k] = 0; cat(no, PR_NOTAS, x);
            continue;
        }
        if (t[0] == '>' ) {                                                 /* > cita -- autor */
            char x[600]; const char *x0 = t + 1; while (*x0 == ' ') x0++; cp(x, sizeof x, x0, sizeof x); limpia_md(x);
            char autor[160] = { 0 }; char *g = (char *)busca(x, " -- "); if (!g) g = (char *)busca(x, " \xe2\x80\x94 ");
            if (g) { cp(autor, sizeof autor, g + (g[1] == '-' ? 4 : 5), sizeof autor); *g = 0; }
            uint32_t k = sl(x); while (k && (x[k - 1] == ' ' || x[k - 1] == '"')) x[--k] = 0; char *xx = x; while (*xx == '"' || *xx == ' ') xx++;
            int i = nueva(&A, PR_D_CITA, 0);
            if (i >= 0) { int c = pr_hueco(&out->d[i], PR_P_CUERPO), su = pr_hueco(&out->d[i], PR_P_SUBTITULO); cp(out->d[i].e[c].texto, PR_TEXTO, xx, PR_TEXTO);
                if (autor[0] && su >= 0) { char a2[170] = "\xe2\x80\x94 "; cat(a2, sizeof a2, autor); cp(out->d[i].e[su].texto, PR_TEXTO, a2, PR_TEXTO); } A.cuerpo = -1; hay_algo = 1; }
            continue;
        }
        if (t[0] == '!' && t[1] == '[') {                                   /* ![texto](ruta): imagen y texto */
            const char *a = t + 2; const char *b = a; while (*b && *b != ']') b++;
            if (*b == ']' && b[1] == '(') { const char *r = b + 2, *z = r; while (*z && *z != ')' && *z != ' ') z++;
                int i = nueva(&A, PR_D_IMAGEN_TEXTO, A.titulo[0] ? A.titulo : 0);
                if (i >= 0) { int im = pr_hueco(&out->d[i], PR_P_IMAGEN), c = pr_hueco(&out->d[i], PR_P_CUERPO); cp(out->d[i].e[im].ruta, PR_RUTA, r, (uint32_t)(z - r)); if (b > a && c >= 0) cp(out->d[i].e[c].texto, PR_TEXTO, a, (uint32_t)(b - a)); A.cuerpo = c; A.lineas = 1; hay_algo = 1; } }
            continue;
        }
        int nivel = sp >= 2 ? (sp >= 6 ? 2 : 1) : 0, numerada = 0;
        const char *x0 = 0;
        if ((t[0] == '-' || t[0] == '*' || t[0] == '+') && t[1] == ' ') x0 = t + 2;
        else if (t[0] >= '0' && t[0] <= '9') { const char *z = t; while (*z >= '0' && *z <= '9') z++; if ((*z == '.' || *z == ')') && z[1] == ' ') { x0 = z + 2; numerada = 1; } }
        if (x0) { char x[600]; cp(x, sizeof x, x0, sizeof x); limpia_md(x); if (A.d == 0 && !portada_sub && !A.titulo[0]) { A.d = -1; } vineta(&A, x, nivel, numerada); hay_algo = 1; continue; }
        /* un parrafo: el primero tras el titulo es el subtitulo; los demas, sus frases como vinetas */
        char x[600]; cp(x, sizeof x, t, sizeof x); limpia_md(x);
        if (!portada_tit && A.d == 0 && out->n == 1 && sl(x) < 80 && x[sl(x) - 1] != '.' && !busca(x, ". ")) {   /* sin "# ": la primera linea corta es el titulo (la Wikipedia) */
            int h = pr_hueco(&out->d[0], PR_P_TITULO); cp(out->d[0].e[h].texto, PR_TEXTO, x, PR_TEXTO); cp(out->nombre, sizeof out->nombre, x, sizeof out->nombre); portada_tit = 1; continue;
        }
        if (A.d == 0 && portada_tit && !portada_sub) { int su = pr_hueco(&out->d[0], PR_P_SUBTITULO); char y[160]; cp(y, sizeof y, x, sizeof y); recorta(y, 140); if (su >= 0) cp(out->d[0].e[su].texto, PR_TEXTO, y, PR_TEXTO); portada_sub = 1; continue; }
        if (A.d <= 0 && !A.titulo[0]) { cp(A.titulo, sizeof A.titulo, q->tema[0] ? q->tema : "Introducci\xc3\xb3n", sizeof A.titulo); }
        for (char *f = x; *f; ) {                                          /* frase a frase */
            char *g = f; while (*g && !((*g == '.' || *g == '!' || *g == '?' || *g == ';') && (g[1] == ' ' || !g[1]))) g++;
            char c = *g; if (c) g[0] = 0;
            while (*f == ' ') f++;
            if (sl(f) > 3) { vineta(&A, f, 0, 0); hay_algo = 1; }
            if (!c) break;
            f = g + 1;
            if (A.p->n >= PR_MAX) break;
        }
    }
    if (!portada_tit) { int h = pr_hueco(&out->d[0], PR_P_TITULO); cp(out->d[0].e[h].texto, PR_TEXTO, q->tema[0] ? q->tema : "Presentaci\xc3\xb3n", PR_TEXTO); }
    if (!hay_algo && out->n <= 1) return -1;
    mayus1(out->nombre); { int h = pr_hueco(&out->d[0], PR_P_TITULO); if (h >= 0) mayus1(out->d[0].e[h].texto); }   /* "los volcanes" -> "Los volcanes" */
    /* lo pedido: como mucho n diapositivas (con la de cierre); si sobran, fuera las del final */
    int max = q->n > 0 ? q->n : PR_MAX;
    while ((int)out->n > (max > 1 ? max - 1 : 1)) (void)pr_diapo_quita(out, (int)out->n - 1);
    if ((int)out->n < max && out->n < PR_MAX) {                          /* el cierre */
        int i = pr_diapo_anade(out, (int)out->n - 1, PR_D_PORTADA);
        if (i >= 0) { pr_texto(out, i, 0, "Gracias"); pr_texto(out, i, 1, "\xc2\xbfPreguntas?"); }
    }
    sano(out->nombre, 0);
    for (uint32_t i = 0; i < out->n; i++) { sano(out->d[i].notas, 1); for (int k = 0; k < out->d[i].nelem; k++) { sano(out->d[i].e[k].texto, 1); sano(out->d[i].e[k].ruta, 0); } }
    for (uint32_t i = 0; i < out->n; i++) {                              /* transiciones y, si se pide, animaciones */
        out->d[i].trans = i == 0 ? PR_T_CORTE : out->d[i].diseno == PR_D_SECCION ? PR_T_ZOOM : PR_T_FUNDIDO; out->d[i].trans_ms = 600;
        if (q->animar) { int c = pr_hueco(&out->d[i], PR_P_CUERPO); if (c >= 0 && out->d[i].e[c].texto[0]) { out->d[i].e[c].anim = PR_AN_SUBE; out->d[i].e[c].anim_orden = 1; } }
        for (int k = 0; k < out->d[i].nelem; k++) {                       /* los huecos vacios de lo generado, fuera */
            struct pr_elem *e = &out->d[i].e[k];
            if (e->papel != PR_P_LIBRE && e->papel != PR_P_TITULO && e->tipo == PR_E_TEXTO && !e->texto[0] && out->d[i].diseno != PR_D_PORTADA) { (void)pr_elem_quita(out, (int)i, k); k--; }
        }
    }
    return 0;
}
void pr_ia_esqueleto(const struct pr_ia_pide *q, struct pr_pres *out)
{
    const char *t = q->tema[0] ? q->tema : "Mi presentaci\xc3\xb3n";
    char md[2400]; md[0] = 0;
    cat(md, sizeof md, "# "); cat(md, sizeof md, t); cat(md, sizeof md, "\nUna presentaci\xc3\xb3n para completar\n\n");
    static const char *const S[][4] = {
        { "Agenda", "Qu\xc3\xa9 es y por qu\xc3\xa9 importa", "Las ideas clave", "Ejemplos y conclusiones" },
        { "Introducci\xc3\xb3n", "De qu\xc3\xa9 vamos a hablar", "Por qu\xc3\xa9 importa", "Lo que te llevar\xc3\xa1s" },
        { "Contexto", "De d\xc3\xb3nde viene", "La situaci\xc3\xb3n de hoy", "Cifras que lo explican" },
        { "Ideas clave", "Primera idea", "Segunda idea", "Tercera idea" },
        { "Ejemplos", "Un caso real", "Lo que funcion\xc3\xb3", "Lo que aprendimos" },
        { "Conclusiones", "Lo m\xc3\xa1s importante", "Siguientes pasos", "D\xc3\xb3nde saber m\xc3\xa1s" } };
    int n = q->n > 2 ? q->n - 2 : 6; if (n > 6) n = 6;
    for (int k = 0; k < n; k++) { cat(md, sizeof md, "## "); cat(md, sizeof md, S[k][0]); cat(md, sizeof md, "\n"); for (int j = 1; j < 4; j++) { cat(md, sizeof md, "- "); cat(md, sizeof md, S[k][j]); cat(md, sizeof md, "\n"); }
        cat(md, sizeof md, "Notas: Esqueleto generado sin modelo de lenguaje: cambia estas vi\xc3\xb1" "etas por el contenido sobre "); cat(md, sizeof md, t); cat(md, sizeof md, ".\n\n"); }
    struct pr_ia_pide q2 = *q; if (!q2.n) q2.n = n + 2;
    if (pr_ia_markdown(md, &q2, out) != 0) pr_nueva(out, t, q->tema_visual >= 0 ? q->tema_visual : 0, q->ancho43);
}
