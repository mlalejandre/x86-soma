/* SOMA_926_SELECTOR: la logica del cuadro de abrir y guardar que comparten todas las aplicaciones (ver selector.h). Sin pantalla ni
 * disco: rutas, orden, filtro por extension, el nombre al guardar y la ruta en migas. Se prueba en el anfitrion
 * (tests/test_selector_926.c); selector.c le pone el dibujo y el disco. Solo cabeceras: todo static inline. */
#ifndef SOMA_SELECTOR_LOGICA_H
#define SOMA_SELECTOR_LOGICA_H
#include <stdint.h>

#define SEL_RUTA_MAX   256
#define SEL_NOMBRE_MAX 128
#define SEL_EXTS_MAX   12

struct sel_item {
    char nombre[SEL_NOMBRE_MAX];
    uint8_t carpeta;
    uint8_t vale;          /* se puede elegir (una carpeta siempre; un archivo, si su extension esta en el filtro) */
    uint64_t tam;
    uint32_t fecha;        /* la del medio (0 = no se sabe) */
    char destino[64];      /* en lo mas alto ("Mi unidad", cada USB): adonde lleva; vacio = carpeta + nombre */
    uint8_t rec;           /* SOMA_932_RECIENTES: en Recientes, el numero (desde 1) de su ruta en la lista; 0 = no */
};

/* ---------------------------------------------------------------- texto */
static inline uint32_t sel_len(const char *s) { uint32_t n = 0; while (s && s[n]) ++n; return n; }
static inline void sel_cpy(char *d, const char *s, uint32_t max)
{
    uint32_t i = 0;
    if (!max) return;
    while (s && s[i] && i + 1 < max) { d[i] = s[i]; ++i; }
    while (i > 0 && ((uint8_t)d[i] & 0xC0) == 0x80 && s[i] && ((uint8_t)s[i] & 0xC0) == 0x80) --i;   /* sin cortar un caracter UTF-8 */
    d[i] = 0;
}
static inline int sel_min(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static inline int sel_igual_ci(const char *a, const char *b)
{
    while (*a && *b) { if (sel_min((uint8_t)*a) != sel_min((uint8_t)*b)) return 0; ++a; ++b; }
    return *a == *b;
}

/* ---------------------------------------------------------------- rutas */
/* la carpeta de arriba ("/usuario/Documentos" -> "/usuario"; "/usuario" -> "/"); en su sitio */
static inline void sel_sube(char *r)
{
    uint32_t n = sel_len(r);
    while (n > 1 && r[n - 1] == '/') r[--n] = 0;
    while (n > 0 && r[n - 1] != '/') --n;
    if (n <= 1) { r[0] = '/'; r[1] = 0; return; }
    r[n - 1] = 0;
}
/* carpeta + "/" + nombre; 0 si no cabe (nunca se corta una ruta) */
static inline int sel_une(const char *carpeta, const char *nombre, char *out, uint32_t max)
{
    uint32_t a = sel_len(carpeta), b = sel_len(nombre), bar = (a > 0 && carpeta[a - 1] == '/') ? 0 : 1;
    if (a + bar + b + 1 > max) return 0;
    for (uint32_t i = 0; i < a; ++i) out[i] = carpeta[i];
    if (bar) out[a] = '/';
    for (uint32_t i = 0; i < b; ++i) out[a + bar + i] = nombre[i];
    out[a + bar + b] = 0;
    return 1;
}
/* parte una ruta en migas: devuelve cuantas y, de cada una, donde empieza su nombre y hasta donde llega su ruta (r[0..fin)) */
static inline int sel_migas(const char *r, int max, uint32_t *ini, uint32_t *fin)
{
    int n = 0; uint32_t i = 0, L = sel_len(r);
    if (max <= 0) return 0;
    ini[n] = 0; fin[n] = 1; ++n;                             /* "/": la raiz */
    while (i < L && n < max) {
        while (i < L && r[i] == '/') ++i;
        if (i >= L) break;
        uint32_t s = i; while (i < L && r[i] != '/') ++i;
        ini[n] = s; fin[n] = i; ++n;
    }
    return n;
}

/* ---------------------------------------------------------------- extensiones */
/* "txt,md, Markdown" -> {"txt","md","markdown"}; devuelve cuantas. Vacio o 0: todas */
static inline int sel_exts(const char *lista, char ext[][12], int max)
{
    int n = 0;
    const char *p = lista;
    while (p && *p && n < max) {
        while (*p == ',' || *p == ' ' || *p == '.') ++p;
        if (!*p) break;
        int k = 0;
        while (*p && *p != ',' && *p != ' ') { if (k < 11) ext[n][k++] = (char)sel_min((uint8_t)*p); ++p; }
        ext[n][k] = 0;
        if (k) ++n;
    }
    return n;
}
/* la extension de un nombre (sin el punto), o "" */
static inline const char *sel_ext_de(const char *nombre)
{
    const char *u = 0;
    for (const char *s = nombre; *s; ++s) if (*s == '.') u = s;
    return (u && u != nombre && u[1]) ? u + 1 : "";
}
static inline int sel_ext_vale(const char *nombre, char ext[][12], int n)
{
    if (n <= 0) return 1;
    const char *e = sel_ext_de(nombre);
    for (int i = 0; i < n; ++i) if (sel_igual_ci(e, ext[i])) return 1;
    return 0;
}

/* ---------------------------------------------------------------- orden: carpetas primero, luego por nombre (sin mayusculas y
 * con los numeros por su valor: "foto2" antes que "foto10") */
static inline int sel_cmp_nombre(const char *a, const char *b)
{
    while (*a && *b) {
        if (*a >= '0' && *a <= '9' && *b >= '0' && *b <= '9') {
            const char *x = a, *y = b;
            while (*x == '0' && x[1] >= '0' && x[1] <= '9') ++x;
            while (*y == '0' && y[1] >= '0' && y[1] <= '9') ++y;
            uint32_t nx = 0, ny = 0; while (x[nx] >= '0' && x[nx] <= '9') ++nx; while (y[ny] >= '0' && y[ny] <= '9') ++ny;
            if (nx != ny) return nx < ny ? -1 : 1;
            for (uint32_t i = 0; i < nx; ++i) if (x[i] != y[i]) return x[i] < y[i] ? -1 : 1;
            a = x + nx; b = y + ny; continue;
        }
        int ca = sel_min((uint8_t)*a), cb = sel_min((uint8_t)*b);
        if (ca != cb) return ca < cb ? -1 : 1;
        ++a; ++b;
    }
    return *a ? 1 : *b ? -1 : 0;
}
static inline int sel_cmp(const struct sel_item *a, const struct sel_item *b)
{
    if (a->carpeta != b->carpeta) return a->carpeta ? -1 : 1;
    return sel_cmp_nombre(a->nombre, b->nombre);
}
/* por insercion (pocas decenas o cientos; estable) */
static inline void sel_ordena(struct sel_item *v, int n)
{
    for (int i = 1; i < n; ++i) {
        struct sel_item t = v[i]; int j = i - 1;
        while (j >= 0 && sel_cmp(&v[j], &t) > 0) { v[j + 1] = v[j]; --j; }
        v[j + 1] = t;
    }
}

/* ---------------------------------------------------------------- el nombre al guardar */
enum { SEL_NOM_BIEN = 0, SEL_NOM_VACIO, SEL_NOM_BARRA, SEL_NOM_PUNTOS, SEL_NOM_LARGO, SEL_NOM_RARO };
/* comprueba el nombre escrito y, si no lleva una extension del filtro, le pone la primera ("notas" -> "notas.txt") */
static inline int sel_nombre_final(const char *escrito, char ext[][12], int n, char *out, uint32_t max)
{
    char t[SEL_NOMBRE_MAX]; uint32_t L = 0;
    const char *s = escrito ? escrito : "";
    while (*s == ' ') ++s;
    while (*s && L + 1 < sizeof t) t[L++] = *s++;
    while (L > 0 && (t[L - 1] == ' ' || t[L - 1] == '.')) --L;   /* sin espacios ni puntos al final */
    t[L] = 0;
    if (!L) return SEL_NOM_VACIO;
    for (uint32_t i = 0; i < L; ++i) {
        if (t[i] == '/' || t[i] == '\\') return SEL_NOM_BARRA;
        if ((uint8_t)t[i] < 32 || t[i] == ':' || t[i] == '*' || t[i] == '?' || t[i] == '"' || t[i] == '<' || t[i] == '>' || t[i] == '|') return SEL_NOM_RARO;
    }
    if (t[0] == '.' && (L == 1 || (L == 2 && t[1] == '.'))) return SEL_NOM_PUNTOS;
    if (n > 0 && !sel_ext_vale(t, ext, n)) {
        uint32_t e = sel_len(ext[0]);
        if (L + 1 + e + 1 > sizeof t) return SEL_NOM_LARGO;
        t[L++] = '.'; for (uint32_t i = 0; i < e; ++i) t[L++] = ext[0][i]; t[L] = 0;
    }
    if (L + 1 > max) return SEL_NOM_LARGO;
    for (uint32_t i = 0; i <= L; ++i) out[i] = t[i];
    return SEL_NOM_BIEN;
}
static inline const char *sel_nombre_error(int e)
{
    switch (e) {
    case SEL_NOM_VACIO:  return "Escribe un nombre";
    case SEL_NOM_BARRA:  return "El nombre no puede llevar / ni \\";
    case SEL_NOM_PUNTOS: return "Ese nombre no vale";
    case SEL_NOM_LARGO:  return "El nombre es demasiado largo";
    case SEL_NOM_RARO:   return "El nombre no puede llevar : * ? \" < > |";
    default:             return "";
    }
}

/* ---------------------------------------------------------------- buscar escribiendo: la primera fila cuyo nombre empieza asi
 * (desde la siguiente a la actual, dando la vuelta); -1 si ninguna */
static inline int sel_busca(const struct sel_item *v, int n, int desde, const char *pre)
{
    uint32_t L = sel_len(pre);
    if (!L || n <= 0) return -1;
    for (int k = 0; k < n; ++k) {
        int i = (desde + k) % n; if (i < 0) i += n;
        uint32_t j = 0;
        while (j < L && v[i].nombre[j] && sel_min((uint8_t)v[i].nombre[j]) == sel_min((uint8_t)pre[j])) ++j;
        if (j == L) return i;
    }
    return -1;
}

/* ---------------------------------------------------------------- la lista con el raton: que fila hay en y, con el desplazamiento */
static inline int sel_fila_en(int32_t y, int32_t y0, int32_t alto_fila, int desde, int n, int32_t alto_vista)
{
    if (y < y0 || y >= y0 + alto_vista || alto_fila <= 0) return -1;
    int i = desde + (int)((y - y0) / alto_fila);
    return i >= 0 && i < n ? i : -1;
}
/* el primer visible para que la fila sel se vea entera */
static inline int sel_desde_para(int sel, int desde, int caben, int n)
{
    if (caben < 1) caben = 1;
    if (sel < desde) desde = sel;
    if (sel >= desde + caben) desde = sel - caben + 1;
    if (desde > n - caben) desde = n - caben;
    if (desde < 0) desde = 0;
    return desde;
}
/* ---------------------------------------------------------------- SOMA_932_RECIENTES */
/* Lo ultimo abierto o guardado con el cuadro, de mas a menos reciente. Se guarda en texto, una ruta por linea; al leerlo solo entran
 * rutas absolutas de un largo valido, sin repetir y sin caracteres de control (el archivo puede estar roto o tocado a mano). */
#define SEL_REC_MAX 12
#define SEL_RECIENTES "recientes:"           /* la "carpeta" de Recientes en el cuadro (no es una ruta) */
struct sel_rec { char r[SEL_REC_MAX][SEL_RUTA_MAX]; int n; };

static inline int sel_rec_pos(const struct sel_rec *l, const char *ruta)
{
    for (int i = 0; i < l->n; ++i) if (sel_igual_ci(l->r[i], ruta)) return i;
    return -1;
}
static inline int sel_rec_valida(const char *r, uint32_t n)
{
    if (n < 2 || n >= SEL_RUTA_MAX || r[0] != '/') return 0;
    for (uint32_t i = 0; i < n; ++i) if ((uint8_t)r[i] < 0x20 || r[i] == 0x7F) return 0;
    return r[n - 1] != '/';
}
/* ruta se acaba de usar: pasa la primera (si no estaba, entra; si no cabe, sale la mas antigua) */
static inline void sel_rec_usa(struct sel_rec *l, const char *ruta)
{
    if (!ruta || !sel_rec_valida(ruta, sel_len(ruta))) return;
    int p = sel_rec_pos(l, ruta);
    if (p == 0) { sel_cpy(l->r[0], ruta, SEL_RUTA_MAX); return; }
    if (p < 0) p = l->n < SEL_REC_MAX ? l->n++ : SEL_REC_MAX - 1;
    for (int i = p; i > 0; --i) sel_cpy(l->r[i], l->r[i - 1], SEL_RUTA_MAX);
    sel_cpy(l->r[0], ruta, SEL_RUTA_MAX);
}
static inline void sel_rec_quita(struct sel_rec *l, const char *ruta)
{
    int p = sel_rec_pos(l, ruta);
    if (p < 0) return;
    for (int i = p; i + 1 < l->n; ++i) sel_cpy(l->r[i], l->r[i + 1], SEL_RUTA_MAX);
    l->n--;
}
static inline int sel_rec_lee(struct sel_rec *l, const char *t, uint32_t len)
{
    l->n = 0;
    uint32_t i = 0;
    while (i < len && l->n < SEL_REC_MAX) {
        uint32_t a = i; while (i < len && t[i] != '\n') ++i;
        uint32_t b = i; if (b > a && t[b - 1] == '\r') --b;
        ++i;
        if (!sel_rec_valida(t + a, b - a)) continue;
        char r[SEL_RUTA_MAX]; for (uint32_t k = 0; k < b - a; ++k) r[k] = t[a + k]; r[b - a] = 0;
        if (sel_rec_pos(l, r) >= 0) continue;
        sel_cpy(l->r[l->n++], r, SEL_RUTA_MAX);
    }
    return l->n;
}
static inline uint32_t sel_rec_escribe(const struct sel_rec *l, char *o, uint32_t cap)
{
    uint32_t p = 0;
    for (int i = 0; i < l->n; ++i) {
        uint32_t n = sel_len(l->r[i]);
        if (p + n + 2 > cap) break;
        for (uint32_t k = 0; k < n; ++k) o[p++] = l->r[i][k];
        o[p++] = '\n';
    }
    if (p < cap) o[p] = 0;
    return p;
}
/* el nombre (lo que va tras la ultima barra) y la carpeta de una ruta */
static inline const char *sel_rec_nombre(const char *r) { const char *n = r; for (const char *q = r; *q; ++q) if (*q == '/') n = q + 1; return n; }
static inline void sel_rec_carpeta(const char *r, char *o, uint32_t cap)
{
    sel_cpy(o, r, cap);
    uint32_t n = sel_len(o), k = 0;
    for (uint32_t i = 0; i < n; ++i) if (o[i] == '/') k = i;
    o[k ? k : 1] = 0;
}
#endif
