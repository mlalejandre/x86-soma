/* SOMA_365_CODER_VISUAL: ver coder_visual.h */
#include "coder_visual.h"

const char CV_SYS_PROBADOR[] =
    "Eres el probador de programas de SOMA. Te doy el encargo de un programa con ventana y la captura de su ventana recien abierta "
    "(las coordenadas van en pixeles desde la esquina superior izquierda de la captura). Disena UNA prueba corta que demuestre si "
    "hace lo que se pide: pulsar sus botones o zonas y teclear lo que haga falta. Responde SOLO con lineas de este formato, de 1 a 6 "
    "acciones y una linea VERSE al final:\n"
    "CLIC x y            (pulsa en ese punto de la captura, en el centro del boton o zona)\n"
    "TECLA texto         (teclea ese texto; [INTRO], [ESPACIO], [BORRAR] y [TAB] para esas teclas)\n"
    "ESPERA ms           (espera, para animaciones o temporizadores; maximo 3000)\n"
    "VERSE descripcion   (lo que deberia verse en la ventana al terminar si el programa funciona bien)\n"
    "Si el programa no necesita interaccion (por ejemplo, solo dibuja), usa ESPERA 1000 y describe en VERSE lo que deberia verse.";

const char CV_SYS_JUEZ[] =
    "Eres el probador de programas de SOMA. Te doy el encargo, la prueba que se ha hecho y DOS capturas de la ventana: la primera "
    "recien abierto y la segunda despues de la prueba. Decide si el programa HACE LO QUE SE PIDE (no si es bonito): que la ventana "
    "no este vacia ni con errores, que los botones respondan, que los resultados y textos sean correctos y legibles, que nada quede "
    "cortado o encima de otra cosa. Responde con una primera linea VEREDICTO: FUNCIONA o VEREDICTO: FALLA y, si falla, debajo "
    "una lista breve de problemas concretos (que se ve, que deberia verse y donde), sin codigo.";

static void put(char *o, uint32_t cap, uint32_t *p, const char *s) { if (!cap) return; uint32_t q = *p; if (q >= cap) { o[cap - 1] = 0; return; } while (s && *s && q + 1 < cap) o[q++] = *s++; o[q] = 0; *p = q; }   /* SOMA_642_GCC15 */
static void putn(char *o, uint32_t cap, uint32_t *p, int v)
{
    char b[16]; int i = 15; b[i] = 0; int neg = v < 0; unsigned u = neg ? (unsigned)-v : (unsigned)v;
    do { b[--i] = (char)('0' + u % 10); u /= 10; } while (u && i > 1);
    if (neg) b[--i] = '-';
    put(o, cap, p, b + i);
}
static char baja(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static int empieza(const char *s, const char *k) { while (*k) { if (baja(*s) != *k) return 0; s++; k++; } return 1; }
static const char *salta(const char *s)                      /* vinetas, numeros de lista y adornos de Markdown */
{
    for (;;) {
        while (*s == ' ' || *s == '\t' || *s == '*' || *s == '-' || *s == '`' || *s == '>' || *s == '#') s++;
        const char *q = s; while (*q >= '0' && *q <= '9') q++;
        if (q > s && (*q == '.' || *q == ')')) { s = q + 1; continue; }
        return s;
    }
}
static int numero(const char **s, int *v)
{
    const char *p = *s; while (*p && !(*p >= '0' && *p <= '9') && *p != '\n') p++;
    if (!(*p >= '0' && *p <= '9')) return 0;
    int n = 0; while (*p >= '0' && *p <= '9') { n = n * 10 + (*p - '0'); if (n > 100000) n = 100000; p++; }
    *v = n; *s = p; return 1;
}

void cv_prompt_plan(char *o, uint32_t cap, const char *mision, int w, int h)
{
    uint32_t p = 0; if (cap) o[0] = 0;
    put(o, cap, &p, "ENCARGO DEL PROGRAMA:\n"); put(o, cap, &p, mision);
    put(o, cap, &p, "\n\nLa captura adjunta es su ventana recien abierta: "); putn(o, cap, &p, w); put(o, cap, &p, " x "); putn(o, cap, &p, h);
    put(o, cap, &p, " pixeles. Escribe la prueba.");
}

int cv_plan(const char *r, int w, int h, struct cv_paso *ps, int max, char *verse, uint32_t vcap)
{
    int n = 0; uint32_t vp = 0; if (vcap) verse[0] = 0;
    if (max > CV_PASOS) max = CV_PASOS;
    for (const char *l = r; l && *l; ) {
        const char *e = l; while (*e && *e != '\n') e++;
        const char *s = salta(l);
        if ((empieza(s, "clic") || empieza(s, "click")) && n < max) {
            const char *q = s + 4; int x, y;
            if (numero(&q, &x) && numero(&q, &y) && q <= e) {
                if (x >= w) x = w - 1;
                if (y >= h) y = h - 1;
                ps[n].tipo = CV_CLIC; ps[n].x = x; ps[n].y = y; ps[n].nteclas = 0; ps[n].teclas[0] = 0; n++;
            }
        } else if ((empieza(s, "tecla") || empieza(s, "teclea") || empieza(s, "escribe")) && n < max) {
            const char *q = s; while (q < e && *q != ' ' && *q != ':') q++;
            while (q < e && (*q == ' ' || *q == ':')) q++;
            const char *z = e; while (z > q && (z[-1] == '\r' || z[-1] == ' ')) z--;
            if (z - q >= 2 && (*q == '"' || *q == '\'') && z[-1] == *q) { q++; z--; }   /* entre comillas */
            struct cv_paso *t = &ps[n]; t->tipo = CV_TECLAS; t->nteclas = 0; t->x = t->y = 0;
            while (q < z && t->nteclas < (int)sizeof t->teclas - 1) {
                if (*q == '[') {
                    const char *c = q; while (c < z && *c != ']') c++;
                    if (c < z) {
                        char k = 0;
                        if (empieza(q + 1, "intro") || empieza(q + 1, "enter")) k = '\n';
                        else if (empieza(q + 1, "espacio") || empieza(q + 1, "space")) k = ' ';
                        else if (empieza(q + 1, "borrar") || empieza(q + 1, "backspace")) k = 8;
                        else if (empieza(q + 1, "tab")) k = '\t';
                        if (k) { t->teclas[t->nteclas++] = k; q = c + 1; continue; }
                    }
                }
                t->teclas[t->nteclas++] = *q++;
            }
            t->teclas[t->nteclas] = 0;
            if (t->nteclas) n++;
        } else if (empieza(s, "espera") && n < max) {
            const char *q = s + 6; int ms;
            if (numero(&q, &ms) && q <= e) { if (ms > 3000) ms = 3000; ps[n].tipo = CV_ESPERA; ps[n].x = ms; ps[n].y = 0; ps[n].nteclas = 0; ps[n].teclas[0] = 0; n++; }
        } else if (empieza(s, "verse") || empieza(s, "deberia verse") || empieza(s, "esperado")) {
            const char *q = s; while (q < e && *q != ' ' && *q != ':') q++;
            if (empieza(s, "deberia verse")) q = s + 13;
            while (q < e && (*q == ' ' || *q == ':')) q++;
            vp = 0; while (q < e && *q != '\r' && vp + 1 < vcap) verse[vp++] = *q++;
            if (vcap) verse[vp] = 0;
        }
        l = *e ? e + 1 : e;
    }
    return n;
}

void cv_prompt_juicio(char *o, uint32_t cap, const char *mision, const struct cv_paso *ps, int n, const char *verse)
{
    uint32_t p = 0; if (cap) o[0] = 0;
    put(o, cap, &p, "ENCARGO DEL PROGRAMA:\n"); put(o, cap, &p, mision);
    put(o, cap, &p, "\n\nPRUEBA HECHA:\n");
    if (!n) put(o, cap, &p, "(ninguna accion: solo se miro la ventana)\n");
    for (int i = 0; i < n; i++) {
        put(o, cap, &p, "- ");
        if (ps[i].tipo == CV_CLIC) { put(o, cap, &p, "clic en ("); putn(o, cap, &p, ps[i].x); put(o, cap, &p, ", "); putn(o, cap, &p, ps[i].y); put(o, cap, &p, ")"); }
        else if (ps[i].tipo == CV_ESPERA) { put(o, cap, &p, "espera "); putn(o, cap, &p, ps[i].x); put(o, cap, &p, " ms"); }
        else {
            put(o, cap, &p, "teclear \"");
            for (int k = 0; k < ps[i].nteclas; k++) { char c = ps[i].teclas[k]; put(o, cap, &p, c == '\n' ? "[INTRO]" : c == 8 ? "[BORRAR]" : c == '\t' ? "[TAB]" : (char[2]){ c, 0 }); }
            put(o, cap, &p, "\"");
        }
        put(o, cap, &p, "\n");
    }
    if (verse && verse[0]) { put(o, cap, &p, "\nLO QUE DEBERIA VERSE AL TERMINAR: "); put(o, cap, &p, verse); put(o, cap, &p, "\n"); }
    put(o, cap, &p, "\nCaptura 1: recien abierto. Captura 2: despues de la prueba.");
}

static int linea_veredicto(const char *s, const char *e)        /* 1 funciona, 0 falla, -1 nada */
{
    for (const char *q = s; q + 5 <= e; q++) {
        if (empieza(q, "no funciona") || empieza(q, "falla")) return 0;
        if (empieza(q, "funciona")) return 1;
    }
    return -1;
}
int cv_veredicto(const char *r, char *prob, uint32_t cap)
{
    uint32_t p = 0; if (cap) prob[0] = 0;
    int v = -1; const char *resto = r;
    for (int pasada = 0; pasada < 2 && v < 0; pasada++) {         /* primero la linea VEREDICTO; si no hay, la primera que lo diga */
        for (const char *l = r; l && *l; ) {
            const char *e = l; while (*e && *e != '\n') e++;
            const char *s = salta(l);
            if (!pasada) { const char *q = s; int hay = 0; for (; q + 9 <= e; q++) if (empieza(q, "veredicto")) { hay = 1; break; } if (hay) { v = linea_veredicto(q + 9, e); if (v >= 0) { resto = *e ? e + 1 : e; break; } } }
            else { v = linea_veredicto(s, e); if (v >= 0) { resto = v == 0 ? l : (*e ? e + 1 : e); break; } }
            l = *e ? e + 1 : e;
        }
    }
    if (v == 0) {
        while (*resto == '\n' || *resto == '\r' || *resto == ' ') resto++;
        put(prob, cap, &p, resto[0] ? resto : "la prueba visual no ha salido bien (sin detalles)");
        while (p && (prob[p - 1] == '\n' || prob[p - 1] == ' ' || prob[p - 1] == '\r')) prob[--p] = 0;
    }
    return v;
}

void cv_mision_arreglo(char *o, uint32_t cap, const char *mision, const char *prob, const struct cv_paso *ps, int n)
{
    uint32_t p = 0; if (cap) o[0] = 0;
    put(o, cap, &p, "corrige el programa: una prueba REAL de su ventana (clics y teclas sobre el programa en marcha, con capturas revisadas) "
                    "ha encontrado estos problemas. Arreglalos sin romper lo que funciona:\n");
    put(o, cap, &p, prob);
    if (n) {
        put(o, cap, &p, "\nLa prueba fue: ");
        for (int i = 0; i < n; i++) {
            if (i) put(o, cap, &p, ", ");
            if (ps[i].tipo == CV_CLIC) { put(o, cap, &p, "clic en ("); putn(o, cap, &p, ps[i].x); put(o, cap, &p, ","); putn(o, cap, &p, ps[i].y); put(o, cap, &p, ")"); }
            else if (ps[i].tipo == CV_ESPERA) { put(o, cap, &p, "esperar"); }
            else { put(o, cap, &p, "teclear '"); for (int k = 0; k < ps[i].nteclas; k++) { char c = ps[i].teclas[k]; put(o, cap, &p, c == '\n' ? "[INTRO]" : c == 8 ? "[BORRAR]" : c == '\t' ? "[TAB]" : (char[2]){ c, 0 }); } put(o, cap, &p, "'"); }
        }
        put(o, cap, &p, ".");
    }
    put(o, cap, &p, "\nEncargo original: "); put(o, cap, &p, mision);
}
