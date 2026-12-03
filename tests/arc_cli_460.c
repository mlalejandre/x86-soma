/* SOMA_460_COMPRESOR: herramienta del host para las pruebas (tests/test_arc_460.py): la misma logica que usa el nucleo
 * (arc_core, arc_ops, arc_inflate, arc_deflate) sobre archivos del host.
 *   arc_cli lista ARCHIVO                       -> formato y una linea por entrada
 *   arc_cli saca ARCHIVO DESTINO [CLAVE]        -> todo, con nombres saneados
 *   arc_cli crea FORMATO SALIDA NIVEL CLAVE|- RAIZ NOMBRE...   (FORMATO zip, tar, tgz, gz) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <errno.h>
#include <dirent.h>
#include <time.h>
#include "arc_ops.h"

void *arc_alloc(uint32_t n) { return malloc(n ? n : 1); }
void arc_free(void *p) { free(p); }

static int lee_f(void *ctx, uint64_t off, void *b, uint32_t n)
{
    FILE *f = (FILE *)ctx;
    if (fseeko(f, (off_t)off, SEEK_SET)) return -1;
    return (int)fread(b, 1, n, f);
}
static int esc_f(void *ctx, uint64_t off, const void *p, uint32_t n)
{
    FILE *f = (FILE *)ctx;
    if (fseeko(f, (off_t)off, SEEK_SET)) return -1;
    return fwrite(p, 1, n, f) == n ? 0 : -1;
}
static int infla_d(void *ctx, struct ainf *z, const uint8_t *in, uint32_t n, int fin, uint8_t *out, uint32_t cap, uint32_t *u, uint32_t *h)
{
    (void)ctx; return ainf_paso(z, in, n, fin, out, cap, u, h);
}
static int sale_f(void *ctx, const uint8_t *p, uint32_t n) { return fwrite(p, 1, n, (FILE *)ctx) == n ? 0 : -1; }

static void mkdirs(const char *ruta)
{
    char b[4096]; snprintf(b, sizeof b, "%s", ruta);
    for (char *p = b + 1; *p; p++) if (*p == '/') { *p = 0; mkdir(b, 0755); *p = '/'; }
    mkdir(b, 0755);
}
static int abre(const char *ruta, FILE **f, struct arc_io *io)
{
    *f = fopen(ruta, "rb");
    if (!*f) return -1;
    memset(io, 0, sizeof *io);
    fseeko(*f, 0, SEEK_END); io->tam = (uint64_t)ftello(*f);
    io->lee = lee_f; io->lctx = *f; io->infla = infla_d;
    return 0;
}
static int formato(struct arc_io *io, const char *nombre)
{
    uint8_t c[512]; memset(c, 0, sizeof c);
    int k = io->lee(io->lctx, 0, c, io->tam < 512 ? (uint32_t)io->tam : 512);
    int fm = arc_formato(c, k < 0 ? 0 : (uint32_t)k, nombre);
    if (fm == ARC_GZ) {                     /* gzip: mira si dentro hay un TAR */
        struct arc_gzf g; struct arc_flujo fl;
        if (arc_gzf_abre(&g, &fl, io) == 0) {
            uint8_t b[512]; int n = fl.lee(fl.ctx, b, 512);
            if (n == 512 && arc_es_tar(b, 512)) fm = ARC_TGZ;
            arc_gzf_cierra(&g);
        }
    }
    return fm;
}
/* lista (ZIP / TAR / TGZ); GZ: una entrada con el nombre de dentro */
static int lista(struct arc_io *io, int fm, const char *nombre, struct arc_lista *l)
{
    arc_lista_ini(l, fm);
    if (fm == ARC_ZIP) return arc_zip_lista(l, io->lee, io->lctx, io->tam);
    if (fm == ARC_TAR) { struct arc_ff ff; struct arc_flujo f; arc_ff_ini(&ff, &f, io); return arc_tar_lista(l, &f); }
    if (fm == ARC_TGZ) {
        struct arc_gzf g; struct arc_flujo f;
        int r = arc_gzf_abre(&g, &f, io);
        if (r) return r;
        r = arc_tar_lista(l, &f);
        arc_gzf_cierra(&g);
        return r;
    }
    if (fm == ARC_GZ) {
        struct arc_gzf g; struct arc_flujo f;
        int r = arc_gzf_abre(&g, &f, io);
        if (r) return r;
        char nm[256];
        if (g.nombre[0]) snprintf(nm, sizeof nm, "%s", g.nombre);
        else { const char *b = strrchr(nombre, '/'); b = b ? b + 1 : nombre; snprintf(nm, sizeof nm, "%s", b); size_t k = strlen(nm); if (k > 3 && !strcmp(nm + k - 3, ".gz")) nm[k - 3] = 0; }
        uint64_t total = 0;
        r = 0;
        for (;;) { uint8_t b[65536]; int k = f.lee(f.ctx, b, sizeof b); if (k < 0) { r = k; break; } if (k == 0) break; total += (uint32_t)k; }
        struct arc_ent e; memset(&e, 0, sizeof e);
        e.tam = total; e.comp = io->tam; e.fecha = arc_dos_de_unix(g.mtime);
        arc_gzf_cierra(&g);
        if (!r) r = arc_lista_pon(l, &e, nm, (uint32_t)strlen(nm));
        return r;
    }
    return ARC_E_METODO;
}

static int cmd_lista(const char *ruta)
{
    FILE *f; struct arc_io io;
    if (abre(ruta, &f, &io)) { perror(ruta); return 2; }
    int fm = formato(&io, ruta);
    printf("formato %s\n", arc_formato_nombre(fm));
    struct arc_lista l;
    int r = lista(&io, fm, ruta, &l);
    if (r) { printf("error %d %s\n", r, arc_error(r)); arc_lista_libera(&l); fclose(f); return 1; }
    for (uint32_t i = 0; i < l.n; i++) {
        const struct arc_ent *e = &l.e[i];
        printf("%c %llu %llu %08x %d %d %s\n", e->tipo == ARC_T_CARPETA ? 'd' : e->tipo == ARC_T_ENLACE ? 'l' : e->tipo == ARC_T_OTRO ? 'o' : 'f',
               (unsigned long long)e->tam, (unsigned long long)e->comp, e->crc, e->cifrado, e->metodo, arc_nombre(&l, i));
    }
    printf("total %u\n", l.n);
    arc_lista_libera(&l); fclose(f);
    return 0;
}

struct tarsaca { const char *dest; int errores; };
static int saca_uno(const char *dest, const char *nombre, int tipo, FILE **fo)
{
    char seg[2048], ruta[4096];
    *fo = 0;
    if (!arc_ruta_segura(nombre, seg, sizeof seg)) { printf("salta %s\n", nombre); return 0; }
    snprintf(ruta, sizeof ruta, "%s/%s", dest, seg);
    if (tipo == ARC_T_CARPETA) { mkdirs(ruta); return 0; }
    if (tipo != ARC_T_ARCHIVO) { printf("salta %s\n", nombre); return 0; }
    char *b = strrchr(ruta, '/'); if (b) { *b = 0; mkdirs(ruta); *b = '/'; }
    *fo = fopen(ruta, "wb");
    return *fo ? 1 : -1;
}
static int cmd_saca(const char *ruta, const char *dest, const char *clave)
{
    FILE *f; struct arc_io io;
    if (abre(ruta, &f, &io)) { perror(ruta); return 2; }
    int fm = formato(&io, ruta);
    mkdirs(dest);
    int malos = 0;
    if (fm == ARC_ZIP) {
        struct arc_lista l; arc_lista_ini(&l, fm);
        int r = arc_zip_lista(&l, io.lee, io.lctx, io.tam);
        if (r) { printf("error %d %s\n", r, arc_error(r)); fclose(f); arc_lista_libera(&l); return 1; }
        for (uint32_t i = 0; i < l.n; i++) {
            FILE *fo; int k = saca_uno(dest, arc_nombre(&l, i), l.e[i].tipo, &fo);
            if (k <= 0) { if (k < 0) malos++; continue; }
            r = arc_zip_saca(&io, &l.e[i], clave, sale_f, fo);
            fclose(fo);
            if (r) { printf("fallo %s: %d %s\n", arc_nombre(&l, i), r, arc_error(r)); malos++; }
        }
        arc_lista_libera(&l);
    } else if (fm == ARC_TAR || fm == ARC_TGZ) {
        struct arc_ff ff; struct arc_gzf g; struct arc_flujo fl;
        int r = 0;
        if (fm == ARC_TAR) arc_ff_ini(&ff, &fl, &io); else r = arc_gzf_abre(&g, &fl, &io);
        if (r) { printf("error %d %s\n", r, arc_error(r)); fclose(f); return 1; }
        struct arc_ent e; char nombre[ARC_MAX_NOMBRE + 1];
        while ((r = arc_tar_siguiente(&fl, &e, nombre, sizeof nombre)) == 1) {
            FILE *fo; int k = saca_uno(dest, nombre, e.tipo, &fo);
            if (k < 0) malos++;
            r = arc_flujo_copia(&fl, e.tam, k > 0 ? sale_f : 0, fo, &io);
            if (fo) fclose(fo);
            if (r) break;
            r = arc_flujo_salta(&fl, arc_tar_relleno(e.tam));
            if (r) break;
        }
        if (r < 0) { printf("error %d %s\n", r, arc_error(r)); malos++; }
        if (fm == ARC_TGZ) arc_gzf_cierra(&g);
    } else if (fm == ARC_GZ) {
        struct arc_gzf g; struct arc_flujo fl;
        int r = arc_gzf_abre(&g, &fl, &io);
        if (r) { printf("error %d %s\n", r, arc_error(r)); fclose(f); return 1; }
        char nm[300];
        if (g.nombre[0]) snprintf(nm, sizeof nm, "%s", g.nombre);
        else { const char *b = strrchr(ruta, '/'); b = b ? b + 1 : ruta; snprintf(nm, sizeof nm, "%s", b); size_t k = strlen(nm); if (k > 3 && !strcmp(nm + k - 3, ".gz")) nm[k - 3] = 0; }
        FILE *fo; if (saca_uno(dest, nm, ARC_T_ARCHIVO, &fo) == 1) {
            for (;;) { uint8_t b[65536]; int k = fl.lee(fl.ctx, b, sizeof b); if (k < 0) { printf("error %d %s\n", k, arc_error(k)); malos++; break; } if (!k) break; fwrite(b, 1, (size_t)k, fo); }
            fclose(fo);
        }
        arc_gzf_cierra(&g);
    } else { printf("error formato %s\n", arc_formato_nombre(fm)); fclose(f); return 1; }
    fclose(f);
    printf("malos %d\n", malos);
    return malos ? 1 : 0;
}

/* ---- crear */
struct src { FILE *f; };
static int lee_src(void *ctx, uint64_t off, void *b, uint32_t n) { return lee_f(ctx, off, b, n); }
struct crea { const char *fmt; struct arc_zipw zw; struct arc_sw sw; int nivel; const char *clave; int errores; };
static void mete(struct crea *c, const char *raiz, const char *rel)
{
    char ruta[4096]; snprintf(ruta, sizeof ruta, "%s/%s", raiz, rel);
    struct stat st;
    if (stat(ruta, &st)) { c->errores++; return; }
    int carpeta = S_ISDIR(st.st_mode);
    uint32_t fecha = arc_dos_de_unix((uint64_t)st.st_mtime);
    struct arc_fuente fu; FILE *f = 0;
    if (!carpeta) { f = fopen(ruta, "rb"); if (!f) { c->errores++; return; } fu.lee = lee_src; fu.ctx = f; fu.tam = (uint64_t)st.st_size; }
    int r;
    if (!strcmp(c->fmt, "zip")) {
        uint8_t sal[16]; for (int i = 0; i < 16; i++) sal[i] = (uint8_t)rand();
        int nivel = (!carpeta && arc_ya_comprimido(rel)) ? 0 : c->nivel;
        r = arc_zip_mete(&c->zw, rel, carpeta, fecha, (uint32_t)st.st_mode & 0177777u, carpeta ? 0 : &fu, nivel, c->clave, sal, 0, 0);
    } else r = arc_tar_mete(&c->sw, rel, carpeta, (uint64_t)st.st_mtime, (uint32_t)st.st_mode & 07777u, carpeta ? 0 : &fu, 0, 0);
    if (f) fclose(f);
    if (r) { printf("fallo %s: %s\n", rel, arc_error(r)); c->errores++; return; }
    if (carpeta) {
        DIR *d = opendir(ruta); struct dirent *de; char *nombres[4096]; int nn = 0;
        while (d && (de = readdir(d)) && nn < 4096) { if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, "..")) continue; nombres[nn++] = strdup(de->d_name); }
        if (d) closedir(d);
        for (int i = 0; i < nn; i++) for (int j = i + 1; j < nn; j++) if (strcmp(nombres[i], nombres[j]) > 0) { char *t = nombres[i]; nombres[i] = nombres[j]; nombres[j] = t; }
        for (int i = 0; i < nn; i++) { char sub[4096]; snprintf(sub, sizeof sub, "%s/%s", rel, nombres[i]); mete(c, raiz, sub); free(nombres[i]); }
    }
}
static int cmd_crea(int argc, char **argv)
{
    struct crea c; memset(&c, 0, sizeof c);
    c.fmt = argv[2]; const char *salida = argv[3]; c.nivel = atoi(argv[4]); c.clave = strcmp(argv[5], "-") ? argv[5] : 0;
    const char *raiz = argv[6];
    FILE *o = fopen(salida, "w+b");
    if (!o) { perror(salida); return 2; }
    srand(1234);
    int r = 0;
    if (!strcmp(c.fmt, "zip")) {
        arc_zipw_ini(&c.zw, esc_f, o);
        for (int i = 7; i < argc; i++) mete(&c, raiz, argv[i]);
        r = arc_zipw_fin(&c.zw, 0);
        arc_zipw_libera(&c.zw);
    } else if (!strcmp(c.fmt, "tar") || !strcmp(c.fmt, "tgz")) {
        r = arc_sw_ini(&c.sw, esc_f, o, !strcmp(c.fmt, "tgz"), c.nivel, 0, (uint32_t)time(0));
        for (int i = 7; !r && i < argc; i++) mete(&c, raiz, argv[i]);
        if (!r) r = arc_tar_cierra(&c.sw);
        if (!r) r = arc_sw_fin(&c.sw);
        arc_sw_libera(&c.sw);
    } else if (!strcmp(c.fmt, "gz")) {
        char ruta[4096]; snprintf(ruta, sizeof ruta, "%s/%s", raiz, argv[7]);
        FILE *f = fopen(ruta, "rb");
        if (!f) { perror(ruta); return 2; }
        r = arc_sw_ini(&c.sw, esc_f, o, 1, c.nivel, argv[7], 0);
        for (;;) { uint8_t b[100000]; size_t k = fread(b, 1, sizeof b, f); if (!k || r) break; r = arc_sw_escribe(&c.sw, b, (uint32_t)k); }
        if (!r) r = arc_sw_fin(&c.sw);
        arc_sw_libera(&c.sw);
        fclose(f);
    }
    fclose(o);
    if (r) printf("error %d %s\n", r, arc_error(r));
    return (r || c.errores) ? 1 : 0;
}

int main(int argc, char **argv)
{
    if (argc >= 3 && !strcmp(argv[1], "lista")) return cmd_lista(argv[2]);
    if (argc >= 4 && !strcmp(argv[1], "saca")) return cmd_saca(argv[2], argv[3], argc > 4 ? argv[4] : 0);
    if (argc >= 8 && !strcmp(argv[1], "crea")) return cmd_crea(argc, argv);
    if (argc >= 3 && !strcmp(argv[1], "segura")) { char o[2048]; uint32_t n = arc_ruta_segura(argv[2], o, sizeof o); printf("[%s] %u\n", o, n); return 0; }
    fprintf(stderr, "uso: arc_cli lista|saca|crea ...\n");
    return 2;
}
