/* SOMA_646_ORQUESTA: ver arch_lista.h */
#include "arch_lista.h"

static uint32_t al_len(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void al_put(char *o, uint32_t cap, uint32_t *p, const char *s)
{
    if (!cap) return;
    while (s && *s && *p + 1 < cap) o[(*p)++] = *s++;
    o[*p < cap ? *p : cap - 1] = 0;
}
static void al_putn(char *o, uint32_t cap, uint32_t *p, uint64_t v)
{
    char t[24]; int k = 0;
    do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 23);
    char r[24]; int j = 0; while (k) r[j++] = t[--k]; r[j] = 0;
    al_put(o, cap, p, r);
}
static void al_cpy(char *d, uint32_t cap, const char *s) { uint32_t p = 0; if (cap) d[0] = 0; al_put(d, cap, &p, s); }

void al_pliega(const char *in, char *out, uint32_t cap)
{
    uint32_t n = 0;
    if (!cap) return;
    for (const unsigned char *p = (const unsigned char *)(in ? in : ""); *p && n + 1 < cap; p++) {
        unsigned char c = *p; char r = (char)c;
        if (c == 0xC3 && p[1]) {
            unsigned char d = *++p;
            switch (d) {
            case 0xA1: case 0x81: case 0xA0: case 0x80: case 0xA4: case 0x84: case 0xA2: case 0x82: r = 'a'; break;
            case 0xA9: case 0x89: case 0xA8: case 0x88: case 0xAB: case 0x8B: case 0xAA: case 0x8A: r = 'e'; break;
            case 0xAD: case 0x8D: case 0xAC: case 0x8C: case 0xAF: case 0x8F: case 0xAE: case 0x8E: r = 'i'; break;
            case 0xB3: case 0x93: case 0xB2: case 0x92: case 0xB6: case 0x96: case 0xB4: case 0x94: r = 'o'; break;
            case 0xBA: case 0x9A: case 0xB9: case 0x99: case 0xBC: case 0x9C: case 0xBB: case 0x9B: r = 'u'; break;
            case 0xB1: case 0x91: r = 'n'; break;
            case 0xA7: case 0x87: r = 'c'; break;
            default: r = '?'; break;
            }
        } else if (c >= 'A' && c <= 'Z') r = (char)(c + 32);
        else if (c >= 0x80) { r = '?'; while ((p[1] & 0xC0) == 0x80) p++; }
        out[n++] = r;
    }
    out[n] = 0;
}

/* un patron (sin ',' ni '|') contra un nombre ya plegados */
static int al_glob1(const char *pa, const char *pe, const char *s)
{
    const char *star = 0, *ss = 0;
    while (*s) {
        if (pa < pe && (*pa == '?' || *pa == *s)) { pa++; s++; continue; }
        if (pa < pe && *pa == '*') { star = pa++; ss = s; continue; }
        if (star) { pa = star + 1; s = ++ss; continue; }
        return 0;
    }
    while (pa < pe && *pa == '*') pa++;
    return pa == pe;
}
int al_glob(const char *patron, const char *nombre)
{
    if (!patron || !*patron) return 1;
    char p[256], n[AL_NOMBRE * 2];
    al_pliega(patron, p, sizeof p);
    al_pliega(nombre, n, sizeof n);
    const char *a = p;
    for (;;) {
        const char *e = a; while (*e && *e != ',' && *e != '|') e++;
        const char *a2 = a; while (a2 < e && *a2 == ' ') a2++;
        const char *e2 = e; while (e2 > a2 && e2[-1] == ' ') e2--;
        if (e2 > a2 && al_glob1(a2, e2, n)) return 1;
        if (!*e) return 0;
        a = e + 1;
    }
}

static int al_eq_pleg(const char *a, const char *b)
{
    char x[AL_NOMBRE * 2], y[AL_NOMBRE * 2];
    al_pliega(a, x, sizeof x); al_pliega(b, y, sizeof y);
    uint32_t i = 0; while (x[i] && x[i] == y[i]) i++;
    return x[i] == y[i];
}
static void al_une(char *o, uint32_t cap, const char *a, const char *b)
{
    uint32_t p = 0; if (cap) o[0] = 0;
    al_put(o, cap, &p, a);
    if (p && o[p - 1] != '/') al_put(o, cap, &p, "/");
    al_put(o, cap, &p, b);
}

/* busca un componente (sin '/') como carpeta dentro de `dir` (o de sus subcarpetas hasta `prof`): la menos profunda */
static int al_busca_comp(al_lee_fn lee, void *ctx, struct al_trabajo *w, const char *dir, const char *comp, int prof, char *ruta, uint32_t cap)
{
    if (!w->cola || w->max_cola < 1) return -1;
    int ini = 0, fin = 0;
    al_cpy(w->cola[fin++], AL_RUTA, dir);
    for (int nivel = 0; nivel <= prof && ini < fin; nivel++) {          /* nivel a nivel: gana la menos profunda */
        int tope = fin;
        for (; ini < tope; ini++) {
            const char *d = w->cola[ini];
            int n = lee(ctx, d, w->ents, w->max_ents);
            for (int i = 0; i < n; i++)
                if (w->ents[i].carpeta && al_eq_pleg(w->ents[i].nombre, comp)) { al_une(ruta, cap, d, w->ents[i].nombre); return 0; }
            for (int i = 0; i < n && fin < w->max_cola; i++)
                if (w->ents[i].carpeta && w->ents[i].nombre[0] != '.' && w->ents[i].nombre[0] != '$') al_une(w->cola[fin++], AL_RUTA, d, w->ents[i].nombre);
        }
    }
    return -1;
}

int al_resuelve(al_lee_fn lee, void *ctx, struct al_trabajo *w, const char *base, const char *nombre, char *ruta, uint32_t cap)
{
    if (!nombre) nombre = "";
    while (*nombre == ' ') nombre++;
    if (!*nombre) { al_cpy(ruta, cap, base); return 0; }
    if (nombre[0] == '/') {                                   /* una ruta: tal cual si existe; si no, sus partes con otra grafia */
        if (lee(ctx, nombre, w->ents, w->max_ents) >= 0) { al_cpy(ruta, cap, nombre); while (al_len(ruta) > 1 && ruta[al_len(ruta) - 1] == '/') ruta[al_len(ruta) - 1] = 0; return 0; }
        uint32_t bl = al_len(base);
        uint32_t k = 0; while (k < bl && base[k] == nombre[k]) k++;
        if (k == bl && (nombre[k] == '/' || !nombre[k])) { nombre += k; while (*nombre == '/') nombre++; }
        else return -1;
        if (!*nombre) { al_cpy(ruta, cap, base); return 0; }
    }
    /* "Proyectos/web": la primera parte se busca (en cualquier nivel), las demas dentro */
    char cur[AL_RUTA]; al_cpy(cur, sizeof cur, base);
    const char *s = nombre; int primera = 1;
    while (*s) {
        char comp[AL_NOMBRE]; uint32_t c = 0;
        while (*s && *s != '/' && c + 1 < sizeof comp) comp[c++] = *s++;
        comp[c] = 0;
        while (*s == '/') s++;
        while (c && comp[c - 1] == ' ') comp[--c] = 0;
        if (!c) continue;
        char sig[AL_RUTA];
        if (al_busca_comp(lee, ctx, w, cur, comp, primera ? 3 : 0, sig, sizeof sig) != 0) return -1;
        al_cpy(cur, sizeof cur, sig);
        primera = 0;
    }
    al_cpy(ruta, cap, cur);
    return 0;
}

void al_tam_texto(uint64_t n, char *out, uint32_t cap)
{
    uint32_t p = 0; if (cap) out[0] = 0;
    if (n < 1024) { al_putn(out, cap, &p, n); al_put(out, cap, &p, " B"); return; }
    static const char *const u[] = { " KB", " MB", " GB", " TB" };
    uint64_t div = 1024; int i = 0;
    while (i < 3 && n >= div * 1024) { div *= 1024; i++; }
    uint64_t ent = n / div, dec = (n % div) * 10 / div;
    al_putn(out, cap, &p, ent);
    if (ent < 10 && dec) { al_put(out, cap, &p, ","); al_putn(out, cap, &p, dec); }
    al_put(out, cap, &p, u[i]);
}

static int al_menor(const struct al_hit *a, const struct al_hit *b)
{
    if (a->carpeta != b->carpeta) return a->carpeta;          /* primero las carpetas */
    char x[AL_RUTA], y[AL_RUTA];
    al_pliega(a->rel, x, sizeof x); al_pliega(b->rel, y, sizeof y);
    uint32_t i = 0; while (x[i] && x[i] == y[i]) i++;
    return (unsigned char)x[i] < (unsigned char)y[i];
}

static int al_mayor_tam(const struct al_hit *a, const struct al_hit *b)   /* SOMA_687_UNIX2 */
{
    if (a->carpeta != b->carpeta) return a->carpeta;
    if (a->tam != b->tam) return a->tam > b->tam;
    return al_menor(a, b);
}
int al_lista(al_lee_fn lee, void *ctx, struct al_trabajo *w, const char *ruta, const char *patron, uint32_t flags, char *out, uint32_t cap)
{
    uint32_t p = 0; if (cap) out[0] = 0;
    if (!patron) patron = "";
    int nh = 0, ini = 0, fin = 0, truncado = 0;
    uint64_t total = 0;
    if (!w->cola || w->max_cola < 1) return -1;
    al_cpy(w->cola[fin++], AL_RUTA, ruta);
    uint32_t base_len = al_len(ruta);
    while (ini < fin) {
        const char *d = w->cola[ini++];
        int n = lee(ctx, d, w->ents, w->max_ents);
        if (n < 0) {
            if (ini == 1) { al_put(out, cap, &p, "No existe la carpeta "); al_put(out, cap, &p, ruta); al_put(out, cap, &p, ".\n"); return -1; }
            continue;
        }
        if (n >= w->max_ents) truncado = 1;
        for (int i = 0; i < n; i++) {
            const struct al_ent *e = &w->ents[i];
            if (e->nombre[0] == '.' || (e->nombre[0] == '$')) continue;          /* ocultos (._ de macOS, $RECYCLE...) */
            char full[AL_RUTA]; al_une(full, sizeof full, d, e->nombre);
            if (e->carpeta && (flags & AL_RECURSIVO) && fin < w->max_cola) al_cpy(w->cola[fin++], AL_RUTA, full);
            if ((flags & AL_CARPETAS) && !e->carpeta) continue;
            if ((flags & AL_ARCHIVOS) && e->carpeta) continue;
            if (!al_glob(patron, e->nombre)) continue;
            if (nh >= w->max_hits) { truncado = 1; continue; }
            struct al_hit *h = &w->hits[nh++];
            const char *rel = full + base_len; while (*rel == '/') rel++;
            al_cpy(h->rel, sizeof h->rel, rel);
            h->tam = e->tam; h->carpeta = e->carpeta;
            if (!e->carpeta) total += e->tam;
        }
    }
    /* orden: insercion (pocas decenas o cientos) */
    for (int i = 1; i < nh; i++) {
        struct al_hit t = w->hits[i]; int j = i - 1;
        while (j >= 0 && ((flags & AL_TAMANO) ? al_mayor_tam(&t, &w->hits[j]) : al_menor(&t, &w->hits[j]))) { w->hits[j + 1] = w->hits[j]; j--; }
        w->hits[j + 1] = t;
    }
    int ncar = 0, narch = 0;
    for (int i = 0; i < nh; i++) { if (w->hits[i].carpeta) ncar++; else narch++; }
    /* cabecera */
    al_put(out, cap, &p, ruta);
    if (patron[0]) { al_put(out, cap, &p, "  (filtro: "); al_put(out, cap, &p, patron); al_put(out, cap, &p, ")"); }
    if (flags & AL_RECURSIVO) al_put(out, cap, &p, "  [con subcarpetas]");
    al_put(out, cap, &p, "\n");
    if (!nh) { al_put(out, cap, &p, "  (nada coincide)\n"); return 0; }
    if (!(flags & AL_CUENTA)) {
        for (int i = 0; i < nh; i++) {
            const struct al_hit *h = &w->hits[i];
            if (p + 120 >= cap) { al_put(out, cap, &p, "  ...\n"); truncado = 1; break; }
            al_put(out, cap, &p, "  ");
            al_put(out, cap, &p, h->rel);
            uint32_t col = 2;                                                    /* SOMA_647_TERMINAL: letras, no bytes (las tildes) */
            for (const char *z = h->rel; *z; z++) if (((unsigned char)*z & 0xC0) != 0x80) col++;
            if (h->carpeta) { al_put(out, cap, &p, "/"); col++; }
            while (col < 40) { al_put(out, cap, &p, " "); col++; }
            if (h->carpeta) al_put(out, cap, &p, "  carpeta");
            else { char t[24]; al_tam_texto(h->tam, t, sizeof t); al_put(out, cap, &p, "  "); al_put(out, cap, &p, t); }
            al_put(out, cap, &p, "\n");
        }
    }
    al_put(out, cap, &p, "Total: ");
    if (narch) { al_putn(out, cap, &p, (uint64_t)narch); al_put(out, cap, &p, narch == 1 ? " archivo" : " archivos"); }
    if (narch && ncar) al_put(out, cap, &p, " y ");
    if (ncar) { al_putn(out, cap, &p, (uint64_t)ncar); al_put(out, cap, &p, ncar == 1 ? " carpeta" : " carpetas"); }
    if (narch) { char t[24]; al_tam_texto(total, t, sizeof t); al_put(out, cap, &p, " ("); al_put(out, cap, &p, t); al_put(out, cap, &p, ")"); }
    if (truncado) al_put(out, cap, &p, " (lista recortada)");
    al_put(out, cap, &p, "\n");
    return nh;
}

/* SOMA_646_ORQUESTA: ver arch_lista.h (al_busca) */
static int al_vacia(const char *f)
{
    static const char *const v[] = { "el", "la", "los", "las", "de", "del", "un", "una", "mi", "mis", "que", "con", "para", "por", "archivo", "fichero",
                                     "documento", "carpeta", "nota", "notas", "txt", "sobre", "y", "en", 0 };
    for (int i = 0; v[i]; i++) { uint32_t k = 0; while (v[i][k] && v[i][k] == f[k]) k++; if (!v[i][k] && !f[k]) return 1; }
    return 0;
}
static int al_contiene(const char *h, const char *a)
{
    for (; *h; h++) { uint32_t k = 0; while (a[k] && h[k] == a[k]) k++; if (!a[k]) return 1; }
    return 0;
}
int al_busca(al_lee_fn lee, void *ctx, struct al_trabajo *w, const char *base, const char *desc, int que, char *ruta, uint32_t cap, char *otros, uint32_t ocap)
{
    if (cap) ruta[0] = 0;
    if (ocap) otros[0] = 0;
    if (!desc) return -1;
    while (*desc == ' ') desc++;
    if (!*desc) return -1;
    if (desc[0] == '/') {                                    /* una ruta: si existe, esa */
        uint32_t l = al_len(desc); char dir[AL_RUTA]; al_cpy(dir, sizeof dir, desc);
        while (l > 1 && dir[l - 1] == '/') dir[--l] = 0;
        uint32_t b = l; while (b && dir[b - 1] != '/') b--;
        char nom[AL_NOMBRE]; al_cpy(nom, sizeof nom, dir + b);
        dir[b > 1 ? b - 1 : 1] = 0;
        int n = lee(ctx, dir, w->ents, w->max_ents);
        for (int i = 0; i < n; i++) if (al_eq_pleg(w->ents[i].nombre, nom) && (que != 1 || !w->ents[i].carpeta) && (que != 2 || w->ents[i].carpeta)) {
            al_une(ruta, cap, dir, w->ents[i].nombre); return 0; }
        desc = nom[0] ? desc + b : desc;                     /* si no, se busca por su nombre */
        if (!*desc) return -1;
    }
    /* las palabras que cuentan */
    char d[AL_NOMBRE]; al_pliega(desc, d, sizeof d);
    int nombre_unico = 1; for (uint32_t i = 0; d[i]; i++) if (d[i] == ' ') nombre_unico = 0;
    char tok[8][40]; int nt = 0;
    for (const char *s = d; *s && nt < 8; ) {
        while (*s && !((*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9'))) s++;
        uint32_t k = 0; while (*s && ((*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9')) && k + 1 < sizeof tok[0]) tok[nt][k++] = *s++;
        while (*s && ((*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9'))) s++;
        tok[nt][k] = 0;
        if (k >= 2 && !al_vacia(tok[nt])) nt++;
    }
    int solo_exacto = !nombre_unico && !nt;                  /* SOMA_671_CONFIRMA: "mi nota.txt": solo palabras vacias, pero puede ser el nombre */
    int mejor = -1, mprof = 99, mlen = 9999, empate = 0;
    char mruta[AL_RUTA]; mruta[0] = 0;
    int ini = 0, fin = 0;
    if (!w->cola || w->max_cola < 1) return -1;
    al_cpy(w->cola[fin++], AL_RUTA, base);
    for (int prof = 0; prof <= 4 && ini < fin; prof++) {
        int tope = fin;
        for (; ini < tope; ini++) {
            char dir[AL_RUTA]; al_cpy(dir, sizeof dir, w->cola[ini]);
            int n = lee(ctx, dir, w->ents, w->max_ents);
            for (int i = 0; i < n; i++) {
                const struct al_ent *e = &w->ents[i];
                if (e->nombre[0] == '.' || e->nombre[0] == '$') continue;
                if (e->carpeta && fin < w->max_cola) al_une(w->cola[fin++], AL_RUTA, dir, e->nombre);
                if ((que == 1 && e->carpeta) || (que == 2 && !e->carpeta)) continue;
                char f[AL_NOMBRE * 2]; al_pliega(e->nombre, f, sizeof f);
                int punt = 0;
                {   uint32_t k = 0; while (d[k] && d[k] == f[k]) k++;
                    if (!d[k] && !f[k]) punt = 1000;                                 /* el nombre exacto */
                    else if (nombre_unico && !d[k] && f[k] == '.') punt = 900;       /* sin la extension */
                }
                if (!punt && solo_exacto) continue;
                if (!punt && nt) {
                    int hay = 0; for (int t = 0; t < nt; t++) if (al_contiene(f, tok[t])) hay++;
                    if (hay == nt) punt = 100 + hay;                                 /* todas las palabras en el nombre */
                }
                if (!punt) continue;
                int len = (int)al_len(e->nombre);
                if (punt > mejor || (punt == mejor && (prof < mprof || (prof == mprof && len < mlen)))) {
                    if (punt == mejor && prof == mprof && mruta[0] && ocap) { uint32_t q = al_len(otros); if (q) al_put(otros, ocap, &q, ", "); al_put(otros, ocap, &q, mruta); }
                    empate = punt == mejor && prof == mprof;
                    mejor = punt; mprof = prof; mlen = len; al_une(mruta, sizeof mruta, dir, e->nombre);
                } else if (punt == mejor && prof == mprof) {
                    empate = 1;
                    if (ocap) { uint32_t q = al_len(otros); if (q) al_put(otros, ocap, &q, ", "); char x[AL_RUTA]; al_une(x, sizeof x, dir, e->nombre); al_put(otros, ocap, &q, x); }
                }
            }
        }
        if (mejor >= 900) break;                                                     /* el nombre exacto, en el nivel menos hondo */
    }
    if (mejor < 0) return -1;
    al_cpy(ruta, cap, mruta);
    return empate && mejor < 900 ? -2 : 0;
}
