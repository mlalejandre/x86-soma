/* SOMA_588_COMPRESOR_AISLADO: ver arc_motor.h. Lo que antes hacia arc.c con el archivo abierto (reconocer, listar, sacar), sin
 * nada del sistema: la memoria por arc_alloc/arc_free y todo lo demas por struct arc_io y struct arcm_sal. */
#include <stdint.h>
#include "arc_motor.h"
#include "arc_flujos.h"
#include "arc_7z.h"
#include "arc_rar.h"

/* ================================================================ cadenas */
static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void put(char *d, uint32_t cap, uint32_t *p, const char *s) { while (s && *s && *p + 1 < cap) d[(*p)++] = *s++; if (cap) d[*p < cap ? *p : cap - 1] = 0; }
static void cpy(char *d, const char *s, uint32_t cap) { uint32_t p = 0; if (!cap) return; d[0] = 0; put(d, cap, &p, s); }
static void zero(void *p, uint32_t n) { uint8_t *b = (uint8_t *)p; while (n--) *b++ = 0; }
static char minus(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }
static int termina(const char *s, const char *suf)
{
    uint32_t a = sl(s), b = sl(suf);
    if (b > a) return 0;
    for (uint32_t i = 0; i < b; i++) if (minus(s[a - b + i]) != suf[i]) return 0;
    return 1;
}
static void error(char *err, uint32_t cap, const char *a, const char *b)
{
    if (!err || !cap) return;
    uint32_t p = 0; err[0] = 0; put(err, cap, &p, a); if (b) put(err, cap, &p, b);
}
static void error_de(char *err, uint32_t cap, const char *nombre, const char *av)
{
    if (!err || !cap) return;
    error(err, cap, nombre, ": "); uint32_t q = sl(err); put(err, cap, &q, av);
}
static int cancelado(const struct arcm_sal *s) { return s && s->cancelado && s->cancelado(s->ctx); }

/* ================================================================ formatos */
static int base_de(int fm)
{
    switch (fm) {
    case ARC_TGZ: return ARC_GZ;
    case ARC_TXZ: return ARC_XZ;
    case ARC_TBZ2: return ARC_BZ2;
    case ARC_TZST: return ARC_ZST;
    default: return fm;
    }
}
static int es_flujo(int fm) { fm = base_de(fm); return fm == ARC_GZ || fm == ARC_XZ || fm == ARC_BZ2 || fm == ARC_ZST || fm == ARC_LZMA; }
static int con_tar(int fm) { return fm == ARC_TGZ ? 1 : fm == ARC_TXZ || fm == ARC_TBZ2 || fm == ARC_TZST; }
static int tar_de(int fm) { return fm == ARC_GZ ? ARC_TGZ : fm == ARC_XZ ? ARC_TXZ : fm == ARC_BZ2 ? ARC_TBZ2 : fm == ARC_ZST ? ARC_TZST : fm; }

static int lee(const struct arc_io *io, uint64_t off, void *b, uint32_t n) { return io->lee(io->lctx, off, b, n); }
static int formato_de(const struct arc_io *io, const char *nombre, const struct arcm_sal *s)
{
    uint8_t c[512]; zero(c, sizeof c);
    uint32_t n = io->tam < 512 ? (uint32_t)io->tam : 512;
    int k = n ? lee(io, 0, c, n) : 0;
    int fm = arc_formato(c, k > 0 ? (uint32_t)k : 0, nombre);
    if (es_flujo(fm) && base_de(fm) != ARC_LZMA) {          /* un TAR dentro? se mira el principio de lo descomprimido */
        int err = 0;
        struct arc_et *e = arc_et_formato(io, base_de(fm), &err, 0, 0);
        if (e) {
            uint8_t *b = (uint8_t *)arc_alloc(512);
            int m = b ? arc_et_lee_todo(e, b, 512) : -1;
            fm = (m == 512 && arc_es_tar(b, 512)) ? tar_de(base_de(fm)) : base_de(fm);
            if (b) arc_free(b);
            arc_et_cierra(e);
        }
        if (s && s->total) s->total(s->ctx, io->tam);
    }
    if (fm == ARC_DESCONOCIDO && k >= 4 && ((c[0] == 'M' && c[1] == 'Z') || (c[0] == 0x7F && c[1] == 'E' && c[2] == 'L' && c[3] == 'F') || arc_formato_de_nombre(nombre) == ARC_RAR)) {   /* SOMA_462_RAR: un autoextraible de RAR (un .exe, un programa de Linux o renombrado .rar) */
        uint8_t *b = (uint8_t *)arc_alloc(65536 + 8);
        for (uint64_t base = 0; b && base < io->tam && base < (4u << 20) && fm == ARC_DESCONOCIDO; base += 65536) {
            uint32_t m = io->tam - base < 65536 + 8 ? (uint32_t)(io->tam - base) : 65536 + 8;
            if (lee(io, base, b, m) != (int)m) break;
            for (uint32_t i = 0; i + 7 <= m && i < 65536; i++)
                if (b[i] == 'R' && b[i + 1] == 'a' && b[i + 2] == 'r' && b[i + 3] == '!' && b[i + 4] == 0x1A && b[i + 5] == 0x07 && b[i + 6] <= 1) { fm = ARC_RAR; break; }
        }
        if (b) arc_free(b);
    }
    return fm;
}

/* ================================================================ listar */
static const char *const ext_flujo[] = { ".gz", ".xz", ".bz2", ".zst", ".lzma", ".tlz", 0 };
int arcm_abre(const struct arc_io *io, const char *nombre, const char *clave, int *fmo, struct arc_lista *l,
              const struct arcm_sal *s, char *err, uint32_t cap)
{
    int fm = formato_de(io, nombre, s), r;
    *fmo = fm;
    arc_lista_ini(l, fm);
    if (fm == ARC_ZIP) r = arc_zip_lista(l, io->lee, io->lctx, io->tam);
    else if (fm == ARC_TAR) { struct arc_ff ff; struct arc_flujo f; arc_ff_ini(&ff, &f, io); r = arc_tar_lista(l, &f); }
    else if (con_tar(fm)) {
        char av[96]; int e2 = 0; av[0] = 0;
        struct arc_et *e = arc_et_formato(io, base_de(fm), &e2, av, sizeof av);
        if (!e) r = e2;
        else { struct arc_flujo f; arc_et_flujo(e, &f); r = arc_tar_lista(l, &f); if (r && e->aviso[0]) cpy(av, e->aviso, sizeof av); arc_et_cierra(e); }
        if (r && av[0]) error_de(err, cap, nombre, av);
    } else if (es_flujo(fm)) {
        /* un solo archivo: su nombre (el de dentro del gzip, o el del archivo sin la extension) y su tamano si se sabe */
        char nm[256]; uint64_t tam = 0; int tam_ok = 0; uint32_t mt = 0;
        r = arc_flujo_info(io, fm, &tam, &tam_ok, nm, sizeof nm, &mt);
        if (!r) {
            char sg[256];
            if (nm[0]) { if (!arc_ruta_segura(nm, sg, sizeof sg)) sg[0] = 0; } else sg[0] = 0;
            if (!sg[0]) {
                cpy(sg, nombre, sizeof sg); uint32_t k = sl(sg), hecho = 0;
                for (int x = 0; ext_flujo[x]; x++) if (termina(sg, ext_flujo[x]) && k > sl(ext_flujo[x])) { sg[k - sl(ext_flujo[x])] = 0; if (ext_flujo[x][1] == 't') { k = sl(sg); put(sg, sizeof sg, &k, ".tar"); } hecho = 1; break; }
                if (!hecho) { k = sl(sg); put(sg, sizeof sg, &k, ".descomprimido"); }
            }
            struct arc_ent e; zero(&e, sizeof e);
            e.tam = tam; e.comp = io->tam; e.fecha = mt ? arc_dos_de_unix(mt) : 0;
            if (!tam_ok) e.extra |= ARC_X_TAM_NO;
            r = arc_lista_pon(l, &e, sg, sl(sg));
        }
    } else if (fm == ARC_7Z) {
        struct arc_7z *z = 0; char av[96]; av[0] = 0;
        r = arc_7z_abre(io, clave, l, &z, av, sizeof av);
        if (z) arc_7z_cierra(z);
        if (r == ARC_E_CLAVE) error(err, cap, clave && *clave ? "La contrase\303\261a no es correcta" : "Este 7z tiene cifrados hasta los nombres: hace falta la contrase\303\261a", 0);
        else if (r && av[0]) error_de(err, cap, nombre, av);
    } else if (fm == ARC_RAR) {                                       /* SOMA_462_RAR */
        struct arc_rar *z = 0; char av[96]; av[0] = 0;
        r = arc_rar_abre(io, clave, l, &z, av, sizeof av);
        if (z) arc_rar_cierra(z);
        if (r == ARC_E_CLAVE) error(err, cap, clave && *clave ? "La contrase\303\261a no es correcta" : "Este RAR tiene cifrados hasta los nombres: hace falta la contrase\303\261a", 0);
        else if (r && av[0]) error_de(err, cap, nombre, av);
    } else r = ARC_E_FORMATO;
    l->formato = fm;
    return r;
}

/* ================================================================ sacar */
static int grave(int r) { return r == ARC_E_CLAVE || r == ARC_E_CANCELA || r == ARC_E_ESCRIBIR || r == ARC_E_MEMORIA || r == ARC_E_LEER; }

static int saca_zip(const struct arc_io *io, const struct arc_lista *l, const uint8_t *sel, const char *clave, const struct arcm_sal *s, char *err, uint32_t cap)
{
    /* la contrasena se comprueba antes de escribir nada */
    for (uint32_t i = 0; i < l->n; i++) {
        if (sel && !sel[i]) continue;
        const struct arc_ent *e = &l->e[i];
        if (!e->cifrado || e->tipo != ARC_T_ARCHIVO) continue;
        if (!clave || !*clave) { error(err, cap, "Hace falta la contrase\303\261a", 0); return ARC_E_CLAVE; }
        int r = arc_zip_prueba_clave(io, e, clave);
        if (r == ARC_E_CLAVE) { error(err, cap, "La contrase\303\261a no es correcta", 0); return r; }
        break;
    }
    uint64_t total = 0;
    for (uint32_t i = 0; i < l->n; i++) if (!sel || sel[i]) total += l->e[i].comp;
    s->total(s->ctx, total);
    for (uint32_t i = 0; i < l->n; i++) {
        if (sel && !sel[i]) continue;
        if (cancelado(s)) return ARC_E_CANCELA;
        const struct arc_ent *e = &l->e[i];
        int k = s->quiere(s->ctx, i);
        if (k < 0) return k;                                         /* quiere() ya lo anoto */
        if (!k) continue;
        int r = arc_zip_saca(io, e, clave, s->sale, s->ctx);
        r = s->hecha(s->ctx, i, r);
        if (r && grave(r)) return r;
    }
    return ARC_OK;
}
static int saca_tar(const struct arc_io *io, const struct arc_lista *l, const uint8_t *sel, struct arc_flujo *f, const struct arcm_sal *s)
{
    uint32_t quedan = 0;
    for (uint32_t i = 0; i < l->n; i++) if (!sel || sel[i]) quedan++;
    char *nombre = (char *)arc_alloc(ARC_MAX_NOMBRE + 1);
    if (!nombre) return ARC_E_MEMORIA;
    int r = 0; uint32_t i = 0;
    struct arc_ent e;
    while (quedan && (r = arc_tar_siguiente(f, &e, nombre, ARC_MAX_NOMBRE + 1)) == 1) {
        int quiero = i < l->n && (!sel || sel[i]);
        uint32_t esta = i++;
        int k = 0;
        if (quiero) { quedan--; k = s->quiere(s->ctx, esta); if (k < 0) { r = k; break; } }
        if (k > 0) {
            r = arc_flujo_copia(f, e.tam, s->sale, s->ctx, io);
            r = s->hecha(s->ctx, esta, r);
            if (r && (grave(r) || r == ARC_E_CORTADO || r == ARC_E_FORMATO || r == ARC_E_CRC)) break;
        } else { r = arc_flujo_salta(f, e.tam); if (r) break; }
        r = arc_flujo_salta(f, arc_tar_relleno(e.tam));
        if (r) break;
        if (cancelado(s)) { r = ARC_E_CANCELA; break; }
    }
    if (!quedan && r == 1) r = 0;
    arc_free(nombre);
    if (r < 0) s->falla(s->ctx, ARCM_TODO, r);
    return r < 0 ? r : ARC_OK;
}
static int saca_uno(const struct arc_lista *l, struct arc_flujo *f, const struct arcm_sal *s)
{
    if (l->n != 1) return ARC_E_FORMATO;
    int k = s->quiere(s->ctx, 0);
    if (k <= 0) return k;
    uint8_t *b = (uint8_t *)arc_alloc(65536);
    int r = b ? 0 : ARC_E_MEMORIA;
    while (!r) {
        int m = f->lee(f->ctx, b, 65536);
        if (m < 0) { r = m; break; }
        if (!m) break;
        r = s->sale(s->ctx, b, (uint32_t)m);
    }
    if (b) arc_free(b);
    return s->hecha(s->ctx, 0, r);
}

/* SOMA_461_FORMATOS: 7z y (SOMA_462_RAR) RAR. Las carpetas y los archivos vacios salen de la lista; lo demas, por el lector */
struct s7 { const struct arcm_sal *s; int abierto; uint32_t i; };
static int s7_quiere(void *ctx, uint32_t i, arc_sale_fn *sale, void **sctx)
{
    struct s7 *x = (struct s7 *)ctx;
    if (cancelado(x->s)) return ARC_E_CANCELA;
    int k = x->s->quiere(x->s->ctx, i);
    if (k <= 0) return k;
    x->abierto = 1; x->i = i;
    *sale = x->s->sale; *sctx = x->s->ctx;
    return 1;
}
static int s7_hecha(void *ctx, uint32_t i, int r)
{
    struct s7 *x = (struct s7 *)ctx;
    if (!x->abierto) { x->s->falla(x->s->ctx, i, r); return 0; }
    x->abierto = 0;
    x->s->hecha(x->s->ctx, i, r);
    return 0;
}
static int sin_datos(const struct arc_lista *l, const uint8_t *sel, const char *clave, int rar, const struct arcm_sal *s, char *err, uint32_t cap)
{
    for (uint32_t i = 0; i < l->n; i++) {
        if (sel && !sel[i]) continue;
        if (l->e[i].cifrado && (!clave || !*clave)) { error(err, cap, "Hace falta la contrase\303\261a", 0); return ARC_E_CLAVE; }
    }
    for (uint32_t i = 0; i < l->n; i++) {                            /* carpetas y archivos vacios */
        if ((sel && !sel[i]) || l->e[i].off != ~0ull || (rar && l->e[i].tipo == ARC_T_ENLACE)) continue;
        int k = s->quiere(s->ctx, i);
        if (k < 0) return k;
        if (k > 0) s->hecha(s->ctx, i, 0);
    }
    return 0;
}
static int saca_7z(const struct arc_io *io, const struct arc_lista *l, const uint8_t *sel, const char *clave, const struct arcm_sal *s, char *err, uint32_t cap)
{
    int r = sin_datos(l, sel, clave, 0, s, err, cap);
    if (r) return r;
    struct arc_7z *z = 0; char av[96]; av[0] = 0;
    struct arc_lista l2; arc_lista_ini(&l2, ARC_7Z);
    r = arc_7z_abre(io, clave, &l2, &z, av, sizeof av);
    if (!r && l2.n != l->n) r = ARC_E_FORMATO;
    arc_lista_libera(&l2);
    if (r) { if (z) arc_7z_cierra(z); if (r == ARC_E_CLAVE) error(err, cap, "La contrase\303\261a no es correcta", 0); return r; }
    struct s7 x; zero(&x, sizeof x); x.s = s;
    s->total(s->ctx, io->tam);
    r = arc_7z_saca(z, io, l, clave, sel, s7_quiere, s7_hecha, &x, av, sizeof av);
    if (x.abierto) s->hecha(s->ctx, x.i, r ? r : ARC_E_CANCELA);
    arc_7z_cierra(z);
    if (r == ARC_E_CLAVE) error(err, cap, clave && *clave ? "La contrase\303\261a no es correcta" : "Hace falta la contrase\303\261a", 0);
    else if (r && av[0]) error(err, cap, av, 0);
    return r;
}
static int saca_rar(const struct arc_io *io, const struct arc_lista *l, const uint8_t *sel, const char *clave, const struct arcm_sal *s, char *err, uint32_t cap)
{
    int r = sin_datos(l, sel, clave, 1, s, err, cap);
    if (r) return r;
    struct arc_rar *z = 0; char av[96]; av[0] = 0;
    struct arc_lista l2; arc_lista_ini(&l2, ARC_RAR);
    r = arc_rar_abre(io, clave, &l2, &z, av, sizeof av);
    if (!r && l2.n != l->n) r = ARC_E_FORMATO;
    arc_lista_libera(&l2);
    if (r) { if (z) arc_rar_cierra(z); if (r == ARC_E_CLAVE) error(err, cap, "La contrase\303\261a no es correcta", 0); return r; }
    struct s7 x; zero(&x, sizeof x); x.s = s;
    s->total(s->ctx, io->tam);
    r = arc_rar_saca(z, io, l, clave, sel, s7_quiere, s7_hecha, &x, av, sizeof av);
    if (x.abierto) s->hecha(s->ctx, x.i, r ? r : ARC_E_CANCELA);
    arc_rar_cierra(z);
    if (!r && av[0]) s->explica(s->ctx, av);                        /* el porque mas claro (si algo fue mal) */
    if (r == ARC_E_CLAVE) error(err, cap, clave && *clave ? "La contrase\303\261a no es correcta" : "Hace falta la contrase\303\261a", 0);
    else if (r && av[0]) error(err, cap, av, 0);
    return r;
}

int arcm_saca(const struct arc_io *io, int fm, const char *nombre, const struct arc_lista *l, const uint8_t *sel, const char *clave,
              const struct arcm_sal *s, char *err, uint32_t cap)
{
    int r;
    if (fm == ARC_ZIP) r = saca_zip(io, l, sel, clave, s, err, cap);
    else if (fm == ARC_TAR) { struct arc_ff ff; struct arc_flujo f; arc_ff_ini(&ff, &f, io); r = saca_tar(io, l, sel, &f, s); }
    else if (es_flujo(fm)) {
        int e2 = 0; char av[96]; av[0] = 0;
        struct arc_et *e = arc_et_formato(io, base_de(fm), &e2, av, sizeof av);
        if (!e) r = e2;
        else {
            struct arc_flujo f; arc_et_flujo(e, &f);
            r = con_tar(fm) ? saca_tar(io, l, sel, &f, s) : saca_uno(l, &f, s);
            if (e->aviso[0]) cpy(av, e->aviso, sizeof av);
            arc_et_cierra(e);
        }
        if (r && av[0] && err && !err[0]) error_de(err, cap, nombre, av);
    } else if (fm == ARC_7Z) r = saca_7z(io, l, sel, clave, s, err, cap);
    else if (fm == ARC_RAR) r = saca_rar(io, l, sel, clave, s, err, cap);              /* SOMA_462_RAR */
    else r = ARC_E_METODO;
    return r;
}

