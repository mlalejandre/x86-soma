/* SOMA_1205_PC_COMPARTIDA: ver pc_comparte.h. Lo que llega es de un proceso en el que no se confia: la ruta se parte en trozos, cada uno se
 * busca en la carpeta por su nombre de 8.3, y solo se crean nombres validos. No hay forma de salir de PCS_CARPETA.
 *
 * Los nombres que no caben en 8.3 salen como CART~3K7.TXT: cuatro letras y tres cifras que dependen del nombre entero, no del orden, para que
 * un archivo se llame siempre igual aunque se borren otros. */
#include "pc_comparte.h"
#include "pc_fat.h"
#include "../core/unidades.h"
#include "mem.h"
#define RMAX 700
#define HUECO_MAX (64u << 20)

static uint32_t sl(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }
void pcs_alias(const char *n, uint8_t *e)
{
    if (pcf_corto(n, e)) return;
    uint32_t h = 2166136261u; for (const char *s = n; *s; s++) h = (h ^ (uint8_t)*s) * 16777619u;
    h ^= h >> 15;
    int k = 0; while (k < 4 && e[k] != ' ') k++;
    e[k++] = '~';
    for (int i = 0; i < 3; i++, h >>= 5) e[k++] = (uint8_t)"0123456789ABCDEFGHJKLMNPQRSTUVWX"[h & 31];
    while (k < 8) e[k++] = ' ';
}
static int igual(const uint8_t *a, const uint8_t *b) { for (int i = 0; i < 11; i++) if (a[i] != b[i]) return 0; return 1; }
/* un trozo de la ruta de DOS a 11 bytes; 0 si no es un nombre */
static int trozo(const char *s, uint32_t n, uint8_t *e)
{
    int i = 0, x = 0, punto = 0;
    for (int k = 0; k < 11; k++) e[k] = ' ';
    for (uint32_t k = 0; k < n; k++) {
        uint8_t c = (uint8_t)s[k]; if (c >= 'a' && c <= 'z') c = (uint8_t)(c - 32);
        if (c == '.') { if (punto || !i) return 0; punto = 1; continue; }
        if (c <= 32 || c == '"' || c == '*' || c == '/' || c == ':' || c == '<' || c == '>' || c == '?' || c == '\\' || c == '|' || c == 127) return 0;
        if (!punto) { if (i == 8) return 0; e[i++] = c; } else { if (x == 3) return 0; e[8 + x++] = c; }
    }
    return i > 0;
}
static struct exfat_dirent *g_d; static int g_nd, g_cap; static char g_dir[RMAX];       /* la ultima carpeta leida (la usa un solo hilo) */
static int lee_carpeta(const char *r)
{
    int t = 0, n;
    g_dir[0] = 0;
    for (;;) {
        if (!g_d) { if (!g_cap) g_cap = 128; if (!(g_d = (struct exfat_dirent *)kmalloc((size_t)g_cap * sizeof *g_d))) return -5; }
        n = unid_listar(r, g_d, g_cap, &t);
        if (n < 0) return -3;
        if (t <= g_cap || g_cap >= 4096) break;
        kfree(g_d); g_d = 0; g_cap = t + 64 > 4096 ? 4096 : t + 64;
    }
    g_nd = n; uint32_t k = 0; for (; r[k] && k + 1 < RMAX; k++) g_dir[k] = r[k];
    g_dir[k] = 0;
    return 0;
}
/* la ruta de SOMA de una de DOS. 0: existe (y *d, como esta; 0 si es la raiz). -2: falta solo lo ultimo (o acaba con el nombre que tendria).
 * -3: falta una carpeta de en medio.
 * SOMA_1233_MAQ_DISCOS: basta: de lo ultimo solo hace falta el tamano (o la carpeta que lo contiene esta lista). Un nombre normal de 8.3, sin ~, solo puede ser el de un
 * archivo que se llame asi: se pregunta por el. Antes se leia la carpeta entera, y las de en medio, en cada peticion: un juego que lee de 512 en 512 bytes, miles de veces */
static int busca(const char *s, char *o, struct exfat_dirent *d, int basta)
{
    uint32_t p = 0; for (const char *c = PCS_CARPETA; *c; ) o[p++] = *c++;
    o[p] = 0; if (d) { d->name[0] = 0; d->is_dir = 1; d->size = 0; d->mtime = 0; d->attr = 0x10; }
    for (uint32_t i = 0; i < PCR_RUTA && s[i]; ) {
        if (s[i] == '\\' || s[i] == '/') { i++; continue; }
        uint32_t j = i; while (j < PCR_RUTA && s[j] && s[j] != '\\' && s[j] != '/') j++;
        uint8_t e[11], f[11]; int ult = 1, k, r; if (!trozo(s + i, j - i, e)) return -3;
        for (uint32_t q = j; q < PCR_RUTA && s[q]; q++) if (s[q] != '\\' && s[q] != '/') ult = 0;
        int fijo = 1; for (k = 0; k < 11; k++) if (e[k] == '~' || e[k] > 126) fijo = 0;
        if (fijo && (!ult || basta)) {
            char nm[40]; uint64_t t = 0; int c = 0; pcf_de_corto(e, nm); uint32_t l = sl(nm); if (p + l + 2 > RMAX) return -3;
            o[p++] = '/'; for (uint32_t q = 0; q <= l; q++) o[p + q] = nm[q];
            p += l; r = unid_tam(o, &t, &c);
            if (r) return ult && r == EXFAT_E_NOENT ? -2 : -3;
            if (!ult && !c) return -3;
            if (d && ult) { for (uint32_t q = 0; q <= l; q++) d->name[q] = nm[q];
                d->is_dir = (uint8_t)c; d->size = c ? 0 : t; }
            i = j; continue;
        }
        if ((r = lee_carpeta(o))) return -3;
        for (k = 0; k < g_nd; k++) { pcs_alias(g_d[k].name, f); if (igual(e, f)) break; }
        char nuevo[40]; const char *n; if (k < g_nd) n = g_d[k].name; else { pcf_de_corto(e, nuevo); n = nuevo; }
        uint32_t l = sl(n); if (p + l + 2 > RMAX) return -3;
        o[p++] = '/'; for (uint32_t q = 0; q < l; q++) o[p++] = n[q];
        o[p] = 0;
        if (k == g_nd) return ult ? -2 : -3;
        if (!ult && !g_d[k].is_dir) return -3;
        if (d && ult) *d = g_d[k];
        i = j;
    }
    return 0;
}
static void ficha(const struct exfat_dirent *d, struct pcr_ent *e)
{
    pcs_alias(d->name, e->nombre); e->attr = (uint8_t)(d->is_dir ? 0x10 : 0x20); e->hora = (uint16_t)d->mtime; e->fecha = (uint16_t)(d->mtime >> 16);
    if (!e->fecha) e->fecha = 0x21;
    e->tam = d->is_dir ? 0 : d->size > 0x7FFFFFFFu ? 0x7FFFFFFFu : (uint32_t)d->size;
}
static int err(int e) { return e == EXFAT_E_NOENT ? -2 : e == EXFAT_E_NOTDIR ? -3 : e == EXFAT_E_NOSPC ? -39 : e == EXFAT_E_EXIST ? -80 : e < 0 ? -5 : 0; }
/* n bytes en off de un archivo que mide tam: lo que cae dentro, por sectores enteros; lo demas, al final */
static int escribe(const char *r, uint32_t tam, uint32_t off, const uint8_t *b, uint32_t n)
{
    static uint8_t s[512]; uint32_t h = 0; int e;
    if (off > 0x7FFFFFFFu - n) return -5;
    if (tam < off) {                                 /* SOMA_1230: el hueco, de 64 en 64 KB (era de 512 en 512 bytes) y solo si cabe: un programa que se colocaba en el byte 2.000 millones llenaba el pendrive durante horas */
        uint64_t l = 0, t = 0; int u = unid_ruta(r, 0); if (off - tam > HUECO_MAX || u < 0 || unid_info(u, &l, &t, 0, 0) || (uint64_t)off - tam + n + (1u << 20) > l) return -39;
        uint8_t *c = (uint8_t *)kmalloc(65536); if (!c) return -5;
        __builtin_memset(c, 0, 65536); for (e = 0; tam < off && !e; ) { uint32_t k = off - tam > 65536 ? 65536 : off - tam; e = unid_anadir(r, c, k, 0); tam += k; }
        kfree(c); if (e) return err(e);
    }
    while (h < n && off + h < tam) {
        uint32_t o = (off + h) & 511, q = 512 - o; if (q > n - h) q = n - h;
        if (q > tam - off - h) q = tam - off - h;
        if (!o && n - h >= 512 && tam - off - h >= 512) { q = (n - h < tam - off - h ? n - h : tam - off - h) & ~511u; if ((e = unid_pwrite(r, off + h, b + h, q, 0)) < 0) return err(e); h += q; continue; }
        uint32_t base = off + h - o, hay = tam - base > 512 ? 512 : tam - base;
        if (unid_leer(r, base, s, hay) != (int)hay) return -5;
        __builtin_memcpy(s + o, b + h, q);
        if ((e = unid_pwrite(r, base, s, hay, 0)) < 0) return err(e);      /* SOMA_1230: tambien el ultimo, a medias (antes se volvia a escribir el archivo entero) */
        h += q;
    }
    if (h < n && (e = unid_anadir(r, b + h, n - h, 0))) return err(e);
    return (int)n;
}
void pcs_atiende(struct pcr_op *o, uint8_t *b)
{
    static char r[RMAX], r2[RMAX]; struct exfat_dirent *d = 0; int e;
    uint32_t op = o->op, off = o->off, n = o->n; o->res = -5; o->mas = 0;
    o->ruta[PCR_RUTA - 1] = o->a[PCR_RUTA - 1] = 0;
    static struct exfat_dirent dd; d = &dd;
    if (op == PCR_SITIO) { uint64_t l = 0, t = 0; int u = unid_ruta(PCS_CARPETA, 0); if (u >= 0 && !unid_info(u, &l, &t, 0, 0)) { o->mas = (uint32_t)(l >> 10); o->total = (uint32_t)(t >> 10); o->res = 0; } return; }
    e = busca(o->ruta, r, d, op == PCR_LEE || op == PCR_ESCRIBE || op == PCR_LISTA);
    int raiz = !e && !d->name[0];
    switch (op) {
    case PCR_ATTR: if (e) { o->res = e; return; } if (raiz) { __builtin_memset(&o->e, 0, sizeof o->e); o->e.attr = 0x10; o->e.fecha = 0x21; } else ficha(d, &o->e); o->res = 0; return;
    case PCR_LISTA: {
        if (e || !d->is_dir) { o->res = -3; return; }
        if ((e = lee_carpeta(r))) { o->res = e; return; }
        struct pcr_ent *q = (struct pcr_ent *)(void *)b; uint32_t k = 0;
        for (uint32_t i = off; i < (uint32_t)g_nd && k < PCR_ENTS; i++) ficha(&g_d[i], &q[k++]);
        o->mas = off + k < (uint32_t)g_nd; o->res = (int32_t)k; return; }
    case PCR_LEE: if (e || d->is_dir) { o->res = e ? e : -5; return; } if (n > PCR_MAX) n = PCR_MAX; e = unid_leer(r, off, b, n); o->res = e < 0 ? err(e) : e; return;
    case PCR_ESCRIBE:
        if (e || d->is_dir) { o->res = e ? e : -5; return; }
        if (n > PCR_MAX || d->size > 0x7FFFFFFFu) return;          /* SOMA_1233: DOS no llega a 2 GB: su tamano, recortado a 32 bits, haria escribir en otro sitio */
        if (n) { o->res = escribe(r, (uint32_t)d->size, off, b, n); return; }
        if (off == d->size) { o->res = 0; return; }
        if (off > d->size) { o->res = escribe(r, (uint32_t)d->size, off, b, 0); return; }
        if (off > 32u << 20) return;
        { uint8_t *t = (uint8_t *)kmalloc(off ? off : 1); if (!t) return; if (off && unid_leer(r, 0, t, off) != (int)off) { kfree(t); return; } e = unid_escribir(r, t, off, 0); kfree(t); o->res = err(e); }
        return;
    case PCR_CREA: if (e == -3 || (!e && d->is_dir)) { o->res = e ? e : -5; return; } e = unid_escribir(r, "", 0, 0); o->res = err(e); if (!e && !busca(o->ruta, r, d, 0)) ficha(d, &o->e); return;
    case PCR_BORRA: if (e || d->is_dir) { o->res = e ? e : -5; return; } o->res = err(unid_borrar(r, 0)); return;
    case PCR_RENOMBRA: if (e || raiz) { o->res = e ? e : -5; return; } e = busca(o->a, r2, 0, 0); if (e != -2) { o->res = e ? e : -5; return; } o->res = err(unid_renombrar(r, r2, 0)); return;
    case PCR_MKDIR: if (e != -2) { o->res = e ? e : -5; return; } o->res = err(unid_mkdir(r, 0)); return;
    case PCR_RMDIR: if (e || raiz || !d->is_dir) { o->res = e ? -3 : -5; return; } { int t = 0; if (unid_listar(r, 0, 0, &t) < 0 || t) return; } o->res = err(unid_borrar(r, 0)); return;
    case PCR_FECHA: if (e) { o->res = e; return; } o->res = raiz ? 0 : err(unid_fecha(r, (uint32_t)o->e.fecha << 16 | o->e.hora, 0, 0)); return;
    default: return;
    }
}
