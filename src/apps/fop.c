/* SOMA_762_MOTOR_ARCHIVOS: el motor de copiar y mover de Archivos (ver fop.h). Codigo puro: sin memoria del nucleo ni discos, todo por fop_ops,
 * para que tests/test_fop_762.c lo pruebe entero en el anfitrion. Recursivo con poca pila: las dos rutas viven en el monton
 * (t->rs, t->rd) y cada nivel solo guarda su longitud y el listado de su carpeta. */
#include "fop.h"

static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static int igual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static void cpy(char *d, const char *s, uint32_t max)
{
    uint32_t i = 0;
    if (!max) return;
    for (; s && s[i] && i + 1 < max; i++) d[i] = s[i];
    d[i] = 0;
}
static void err(struct fop_trabajo *t, const char *m, const char *nombre)
{
    if (t->error[0]) return;
    cpy(t->error, m, sizeof t->error);
    if (nombre && nombre[0]) {
        uint32_t p = sl(t->error);
        const char *n = fop_base(nombre);
        for (uint32_t i = 0; n[i] && p + 1 < sizeof t->error; i++) t->error[p++] = n[i];
        t->error[p] = 0;
    }
}

const char *fop_base(const char *ruta)
{
    const char *b = ruta;
    for (const char *p = ruta; p && *p; p++) if (*p == '/' && p[1]) b = p + 1;
    return b;
}
int fop_dentro(const char *ruta, const char *dir)
{
    uint32_t l = sl(dir);
    while (l > 1 && dir[l - 1] == '/') l--;
    if (l == 1 && dir[0] == '/') return ruta && ruta[0] == '/';
    for (uint32_t i = 0; i < l; i++) if (ruta[i] != dir[i]) return 0;
    return ruta[l] == 0 || ruta[l] == '/';
}
/* anade "/nombre" a la ruta de longitud l; devuelve la nueva longitud o 0 si no cabe */
static uint32_t une(char *r, uint32_t l, const char *nombre)
{
    uint32_t n = sl(nombre), p = l;
    if (p == 0 || r[p - 1] != '/') { if (p + 1 >= FOP_RUTA) return 0; r[p++] = '/'; }
    if (p + n + 1 > FOP_RUTA) { r[l] = 0; return 0; }
    for (uint32_t i = 0; i < n; i++) r[p++] = nombre[i];
    r[p] = 0;
    return p;
}
static uint32_t padre_len(const char *r)
{
    uint32_t l = sl(r);
    while (l > 0 && r[l - 1] != '/') l--;
    if (l > 1) l--;                                     /* sin la barra final, salvo la raiz */
    return l;
}

/* el listado de una carpeta en el monton; *n = bytes */
static char *lista(struct fop_trabajo *t, const char *dir, uint32_t *n)
{
    uint32_t cap = 4096;
    for (int vuelta = 0; vuelta < 3; vuelta++) {
        char *b = (char *)t->o->reserva(t->o->ctx, cap + 1);
        if (!b) return 0;
        int r = t->o->lista(t->o->ctx, dir, b, cap);
        if (r < 0) { t->o->libera(t->o->ctx, b); return 0; }
        if ((uint32_t)r <= cap) { b[r] = 0; *n = (uint32_t)r; return b; }
        t->o->libera(t->o->ctx, b);
        cap = (uint32_t)r + 64;
    }
    return 0;
}

int fop_nombre_libre(const struct fop_ops *o, const char *dir, const char *nombre, int es_dir, char *out, uint32_t max)
{
    uint32_t nl = sl(nombre), ext = nl;
    if (!es_dir) for (uint32_t i = nl; i > 1; i--) if (nombre[i - 1] == '.') { ext = i - 1; break; }
    uint32_t raiz = ext;                                 /* "foto (copia 3)" -> "foto": no se apilan las copias */
    if (raiz > 1 && nombre[raiz - 1] == ')') {
        uint32_t a = raiz - 1;
        while (a > 0 && nombre[a - 1] >= '0' && nombre[a - 1] <= '9') a--;
        if (a < raiz - 1 && a > 0 && nombre[a - 1] == ' ') a--;
        static const char cop[] = " (copia";
        if (a >= 7) {
            uint32_t k = 0;
            while (k < 7 && nombre[a - 7 + k] == cop[k]) k++;
            if (k == 7 && a - 7 > 0) raiz = a - 7;
        }
    }
    char *c = (char *)o->reserva(o->ctx, FOP_RUTA);
    if (!c) return -1;
    int r = -1;
    for (uint32_t k = 1; k < 10000 && r; k++) {
        char suf[24]; uint32_t s = 0;
        const char *b = " (copia";
        while (*b) suf[s++] = *b++;
        if (k > 1) {
            char d[8]; uint32_t nd = 0, v = k;
            while (v) { d[nd++] = (char)('0' + v % 10); v /= 10; }
            suf[s++] = ' ';
            while (nd) suf[s++] = d[--nd];
        }
        suf[s++] = ')'; suf[s] = 0;
        uint32_t p = sl(dir);
        if (p + 1 + raiz + s + (nl - ext) + 1 > FOP_RUTA || p + 1 + raiz + s + (nl - ext) + 1 > max) break;
        for (uint32_t i = 0; i < p; i++) c[i] = dir[i];
        if (!p || c[p - 1] != '/') c[p++] = '/';
        for (uint32_t i = 0; i < raiz; i++) c[p++] = nombre[i];
        for (uint32_t i = 0; i < s; i++) c[p++] = suf[i];
        for (uint32_t i = ext; i < nl; i++) c[p++] = nombre[i];
        c[p] = 0;
        uint64_t tam; int d;
        if (o->info(o->ctx, c, &tam, &d) != 0) { cpy(out, c, max); r = 0; }
    }
    o->libera(o->ctx, c);
    return r;
}

/* ------------------------------------------------------------------ contar */
static int cuenta(struct fop_trabajo *t, uint32_t l, int prof, uint32_t *na, uint64_t *nb)
{
    uint64_t tam = 0; int dir = 0;
    if (t->cancelar) return FOP_E_CANCELADO;
    if (t->o->info(t->o->ctx, t->rs, &tam, &dir)) return 0;
    if (!dir) { (*na)++; *nb += tam; return 0; }
    (*na)++;
    if (prof >= FOP_PROF) return 0;
    uint32_t n = 0; char *ls = lista(t, t->rs, &n);
    if (!ls) return 0;
    int r = 0;
    for (uint32_t p = 0; p < n && !r; p += sl(ls + p) + 1) {
        if (!ls[p]) continue;
        uint32_t l2 = une(t->rs, l, ls + p);
        if (l2) r = cuenta(t, l2, prof + 1, na, nb);
        t->rs[l] = 0;
    }
    t->o->libera(t->o->ctx, ls);
    return r;
}

static int reserva_rutas(struct fop_trabajo *t)
{
    if (!t->rs) t->rs = (char *)t->o->reserva(t->o->ctx, FOP_RUTA);
    if (!t->rd) t->rd = (char *)t->o->reserva(t->o->ctx, FOP_RUTA);
    return t->rs && t->rd ? 0 : FOP_E_MEMORIA;
}

int fop_prepara(struct fop_trabajo *t)
{
    uint64_t tam; int dir = 0;
    t->fase = 0; t->bytes_tot = t->bytes_hechos = 0; t->arch_tot = t->arch_hechos = 0;
    t->fallos = t->saltados = t->sin_borrar = 0; t->error[0] = 0; t->primero[0] = 0; t->actual[0] = 0;
    if (reserva_rutas(t)) { err(t, "Memoria insuficiente", 0); return FOP_E_MEMORIA; }
    if (!t->destino || t->o->info(t->o->ctx, t->destino, &tam, &dir) || !dir) { err(t, "La carpeta de destino ya no existe", 0); return FOP_E_DESTINO; }
    if (!t->o->escribible(t->o->ctx, t->destino)) { err(t, "Aqu\303\255 no se puede pegar: la carpeta es de solo lectura", 0); return FOP_E_DESTINO; }
    for (int i = 0; i < t->nf; i++) {
        const char *s = t->fuentes[i];
        if (!s || t->o->info(t->o->ctx, s, &tam, &dir)) continue;
        if (dir && fop_dentro(t->destino, s)) {                    /* pegar una carpeta en ella misma o mas abajo */
            err(t, t->modo == FOP_MOVER ? "No se puede mover una carpeta dentro de s\303\255 misma: "
                                        : "No se puede copiar una carpeta dentro de s\303\255 misma: ", s);
            return FOP_E_DENTRO;
        }
    }
    for (int i = 0; i < t->nf; i++) {
        const char *s = t->fuentes[i];
        if (!s) continue;
        cpy(t->rs, s, FOP_RUTA);
        cpy(t->rd, t->destino, FOP_RUTA);
        une(t->rd, sl(t->rd), fop_base(s));
        uint32_t na = 0; uint64_t nb = 0;
        if (t->modo == FOP_MOVER && t->o->mismo_vol(t->o->ctx, t->rs, t->rd) && t->o->info(t->o->ctx, t->rd, &tam, &dir)) na = 1;   /* renombrar */
        else if (cuenta(t, sl(t->rs), 0, &na, &nb) == FOP_E_CANCELADO) return FOP_E_CANCELADO;
        t->arch_tot += na; t->bytes_tot += nb;
    }
    return FOP_BIEN;
}

/* ------------------------------------------------------------------ hacer */
static int decide(struct fop_trabajo *t, const char *ruta, int es_dir)
{
    if (t->politica) return t->politica;
    int r = t->pregunta ? t->pregunta(t, ruta, es_dir) : FOP_D_AMBOS;
    if (r & FOP_D_TODOS) { r &= 0xF; if (r != FOP_D_CANCELAR) t->politica = r; }
    if (r < FOP_D_REEMPLAZAR || r > FOP_D_CANCELAR) r = FOP_D_SALTAR;
    return r;
}
static void cuenta_hecho(struct fop_trabajo *t, uint64_t tam)
{
    if (t->arch_hechos < t->arch_tot) t->arch_hechos++;
    t->bytes_hechos += tam;
    if (t->bytes_hechos > t->bytes_tot) t->bytes_hechos = t->bytes_tot;
}
/* rd = otro nombre libre junto a rd */
static int otro_nombre(struct fop_trabajo *t, int es_dir)
{
    uint32_t p = padre_len(t->rd);
    char *nom = (char *)t->o->reserva(t->o->ctx, FOP_RUTA);
    if (!nom) return -1;
    cpy(nom, fop_base(t->rd), FOP_RUTA);
    t->rd[p] = 0;
    if (p == 0) { t->rd[0] = '/'; t->rd[1] = 0; }
    int r = fop_nombre_libre(t->o, t->rd, nom, es_dir, t->rd, FOP_RUTA);
    t->o->libera(t->o->ctx, nom);
    return r;
}

/* 0 = bien, 1 = fallo (ya dicho en t->error), FOP_E_CANCELADO */
static int copia_archivo(struct fop_trabajo *t, const char *de, const char *a, uint64_t tam)
{
    const struct fop_ops *o = t->o;
    uint64_t off = 0;
    if (tam == 0) {
        if (o->escribe(o->ctx, a, 0, t->buf, 0, 0, 1) < 0) { err(t, "No se pudo crear ", a); return 1; }
        return 0;
    }
    while (off < tam) {
        if (t->cancelar) { o->borra(o->ctx, a, 0); return FOP_E_CANCELADO; }
        uint32_t n = tam - off > t->nbuf ? t->nbuf : (uint32_t)(tam - off);
        int r = o->lee(o->ctx, de, off, t->buf, n);
        if (r <= 0) { o->borra(o->ctx, a, 0); err(t, "No se pudo leer ", de); return 1; }
        if ((uint32_t)r > n) r = (int)n;
        if (o->escribe(o->ctx, a, off, t->buf, (uint32_t)r, tam, off + (uint32_t)r >= tam) < 0) {
            o->borra(o->ctx, a, 0);
            err(t, "No se pudo escribir (\302\277sin espacio?): ", a);
            return 1;
        }
        off += (uint32_t)r;
        t->bytes_hechos += (uint32_t)r;
        if (t->bytes_hechos > t->bytes_tot) t->bytes_hechos = t->bytes_tot;
        if (o->cede) o->cede(o->ctx);
    }
    return 0;
}

/* SOMA_941_REEMPLAZO_SEGURO: un nombre LIBRE junto a rd para apartar algo al reemplazar: ".~nombre<suf>" y, si ya existe (de
 * otra vez que se corto, o de la persona), ".~nombre.2<suf>", ".~nombre.3<suf>"... Nunca se borra lo que ya hubiera con ese nombre. */
static int nombre_aparte(struct fop_trabajo *t, const char *suf, char *out)
{
    uint32_t p = padre_len(t->rd);
    const char *b = fop_base(t->rd);
    for (int n = 1; n < 100; n++) {
        cpy(out, t->rd, FOP_RUTA);
        out[p] = 0;
        char nom[112]; uint32_t k = 0;
        nom[k++] = '.'; nom[k++] = '~';
        for (uint32_t i = 0; b[i] && k < 80; i++) nom[k++] = b[i];
        if (n > 1) { nom[k++] = '.'; if (n >= 10) nom[k++] = (char)('0' + n / 10); nom[k++] = (char)('0' + n % 10); }
        for (const char *e = suf; *e; ) nom[k++] = *e++;
        nom[k] = 0;
        if (!une(out, p ? p : 0, nom)) return -1;
        uint64_t tam; int dir;
        if (t->o->info(t->o->ctx, out, &tam, &dir) != 0) return 0;
    }
    return -1;
}

static int elemento(struct fop_trabajo *t, uint32_t ls, uint32_t ld, int prof);

static int carpeta(struct fop_trabajo *t, uint32_t ls, uint32_t ld, int prof)
{
    const struct fop_ops *o = t->o;
    uint32_t f0 = t->fallos, s0 = t->saltados, b0 = t->sin_borrar;
    if (prof >= FOP_PROF) { t->fallos++; err(t, "Demasiadas carpetas una dentro de otra: ", t->rs); return 0; }
    uint32_t n = 0; char *lis = lista(t, t->rs, &n);
    if (!lis) { t->fallos++; err(t, "No se pudo leer la carpeta ", t->rs); return 0; }
    int r = 0;
    for (uint32_t p = 0; p < n && r != FOP_E_CANCELADO; p += sl(lis + p) + 1) {
        if (!lis[p]) continue;
        uint32_t l2 = une(t->rs, ls, lis + p), d2 = une(t->rd, ld, lis + p);
        if (!l2 || !d2) { t->fallos++; err(t, "Nombre demasiado largo: ", lis + p); }
        else r = elemento(t, l2, d2, prof + 1);
        t->rs[ls] = 0; t->rd[ld] = 0;
        if (t->cancelar) r = FOP_E_CANCELADO;
    }
    o->libera(o->ctx, lis);
    if (r == FOP_E_CANCELADO) return r;
    if (t->modo == FOP_MOVER && t->fallos == f0 && t->saltados == s0 && t->sin_borrar == b0)
        if (o->borra(o->ctx, t->rs, 1)) t->sin_borrar++;
    return 0;
}

static int elemento(struct fop_trabajo *t, uint32_t ls, uint32_t ld, int prof)
{
    const struct fop_ops *o = t->o;
    uint64_t tam = 0, dtam = 0; int sdir = 0, ddir = 0;
    if (t->cancelar) return FOP_E_CANCELADO;
    if (o->cede) o->cede(o->ctx);
    if (o->info(o->ctx, t->rs, &tam, &sdir)) { t->fallos++; err(t, "Ya no existe: ", t->rs); return 0; }
    cpy(t->actual, fop_base(t->rs), sizeof t->actual);
    int existe = o->info(o->ctx, t->rd, &dtam, &ddir) == 0;
    if (t->modo == FOP_MOVER && !existe && o->mismo_vol(o->ctx, t->rs, t->rd) && o->renombra(o->ctx, t->rs, t->rd) == 0) {
        cuenta_hecho(t, tam);
        return 0;
    }
    if (sdir) {
        if (existe && !ddir) {                                    /* hay un archivo con el nombre de la carpeta */
            int d = decide(t, t->rd, 0);
            if (d == FOP_D_CANCELAR) { t->cancelar = 1; return FOP_E_CANCELADO; }
            if (d == FOP_D_SALTAR) { t->saltados++; return 0; }
            if (otro_nombre(t, 1)) { t->fallos++; err(t, "No hay un nombre libre para ", t->rs); return 0; }
            ld = sl(t->rd); existe = 0;
        }
        if (!existe && o->mkdir(o->ctx, t->rd)) { t->fallos++; err(t, "No se pudo crear la carpeta ", t->rd); return 0; }
        cuenta_hecho(t, 0);
        return carpeta(t, ls, ld, prof);
    }
    int reemplaza = 0;
    if (existe) {
        int d = decide(t, t->rd, ddir);
        if (d == FOP_D_CANCELAR) { t->cancelar = 1; return FOP_E_CANCELADO; }
        if (d == FOP_D_SALTAR) { t->saltados++; cuenta_hecho(t, tam); return 0; }
        if (d == FOP_D_AMBOS || ddir) {                           /* una carpeta no se reemplaza por un archivo */
            if (otro_nombre(t, 0)) { t->fallos++; err(t, "No hay un nombre libre para ", t->rs); return 0; }
            ld = sl(t->rd);
        } else reemplaza = 1;
    }
    if (!reemplaza) {
        int r = copia_archivo(t, t->rs, t->rd, tam);
        if (r == FOP_E_CANCELADO) return r;
        if (r) { t->fallos++; return 0; }
    } else {
        /* SOMA_941_REEMPLAZO_SEGURO: el original no se borra hasta que el nuevo esta en su sitio. Antes se borraba el destino y
         * luego se renombraba el temporal: en RamFS y en los pendrives (FAT), donde no se puede renombrar, eso fallaba SIEMPRE y
         * el original se perdia (y el nuevo se quedaba como ".~nombre.soma-tmp"). */
        char *tmp = (char *)o->reserva(o->ctx, FOP_RUTA), *viejo = (char *)o->reserva(o->ctx, FOP_RUTA);
        if (!tmp || !viejo || nombre_aparte(t, ".soma-tmp", tmp) || nombre_aparte(t, ".soma-viejo", viejo)) {
            if (tmp) o->libera(o->ctx, tmp);
            if (viejo) o->libera(o->ctx, viejo);
            t->fallos++; err(t, tmp && viejo ? "No hay un nombre libre para reemplazar " : "Memoria insuficiente", tmp && viejo ? t->rd : 0); return 0;
        }
        int r;
        if (t->modo == FOP_MOVER && o->mismo_vol(o->ctx, t->rs, t->rd)) {
            /* mover encima de otro en el mismo volumen: el viejo se aparta, el nuevo ocupa su sitio y el viejo se borra */
            r = o->renombra(o->ctx, t->rd, viejo) ? -1 : 0;
            if (!r && o->renombra(o->ctx, t->rs, t->rd)) { o->renombra(o->ctx, viejo, t->rd); r = -1; }
            if (r) { t->fallos++; err(t, "No se pudo reemplazar ", t->rd); }
            else { o->borra(o->ctx, viejo, 0); cuenta_hecho(t, tam); }
            o->libera(o->ctx, tmp); o->libera(o->ctx, viejo);
            return 0;
        }
        if (o->mismo_vol(o->ctx, tmp, t->rd)) {
            /* se puede renombrar en la carpeta de destino: el nuevo entero en el temporal, el viejo se aparta, el nuevo a su sitio */
            r = copia_archivo(t, t->rs, tmp, tam);
            if (r == 0) {
                if (o->renombra(o->ctx, t->rd, viejo)) { o->borra(o->ctx, tmp, 0); err(t, "No se pudo reemplazar ", t->rd); r = 1; }
                else if (o->renombra(o->ctx, tmp, t->rd)) {
                    if (o->renombra(o->ctx, viejo, t->rd) == 0) { o->borra(o->ctx, tmp, 0); err(t, "No se pudo reemplazar ", t->rd); }
                    else { t->error[0] = 0; err(t, "No se pudo reemplazar; el original esta en ", viejo); }
                    r = 1;
                } else o->borra(o->ctx, viejo, 0);
            }
        } else {
            /* sin renombrar (RamFS, pendrive FAT): una copia del original aparte, el nuevo encima y, si falla o se cancela, el
             * original vuelve desde la copia. La copia se borra al final. */
            r = copia_archivo(t, t->rd, viejo, dtam);
            if (r == 1) { t->error[0] = 0; err(t, "No se pudo apartar una copia del original (\302\277sin espacio?): ", t->rd); }
            else if (r == 0) {
                r = copia_archivo(t, t->rs, t->rd, tam);         /* si falla o se cancela, borra lo que escribio en t->rd */
                if (r) {
                    int c = t->cancelar; t->cancelar = 0;
                    int v = copia_archivo(t, viejo, t->rd, dtam);
                    t->cancelar = c;
                    if (v == 0) o->borra(o->ctx, viejo, 0);
                    else { t->error[0] = 0; err(t, "No se pudo reemplazar; el original esta en ", viejo); }
                } else o->borra(o->ctx, viejo, 0);
            }
        }
        o->libera(o->ctx, tmp); o->libera(o->ctx, viejo);
        if (r == FOP_E_CANCELADO) return r;
        if (r) { t->fallos++; return 0; }
    }
    if (t->arch_hechos < t->arch_tot) t->arch_hechos++;
    if (t->modo == FOP_MOVER && o->borra(o->ctx, t->rs, 0)) t->sin_borrar++;
    return 0;
}

int fop_ejecuta(struct fop_trabajo *t)
{
    const struct fop_ops *o = t->o;
    if (reserva_rutas(t)) return FOP_E_MEMORIA;
    if (!t->buf) {
        uint32_t n = t->trozo ? t->trozo : 256u * 1024u;
        while (n >= 4096 && !(t->buf = (uint8_t *)o->reserva(o->ctx, n))) n /= 2;
        if (!t->buf) { err(t, "Memoria insuficiente", 0); return FOP_E_MEMORIA; }
        t->nbuf = n;
    }
    t->fase = 1;
    int r = 0;
    for (int i = 0; i < t->nf && r != FOP_E_CANCELADO; i++) {
        const char *s = t->fuentes[i];
        uint64_t tam; int dir;
        if (!s) continue;
        if (o->info(o->ctx, s, &tam, &dir)) { t->fallos++; err(t, "Ya no existe: ", s); continue; }
        cpy(t->rs, s, FOP_RUTA);
        cpy(t->rd, t->destino, FOP_RUTA);
        uint32_t ls = sl(t->rs), ld = une(t->rd, sl(t->rd), fop_base(s));
        if (!ld) { t->fallos++; err(t, "Nombre demasiado largo: ", s); continue; }
        if (igual(t->rs, t->rd)) {                                    /* pegar en la misma carpeta */
            if (t->modo == FOP_MOVER) { if (!t->primero[0]) cpy(t->primero, t->rd, FOP_RUTA); continue; }
            if (fop_nombre_libre(o, t->destino, fop_base(s), dir, t->rd, FOP_RUTA)) { t->fallos++; err(t, "No hay un nombre libre para ", s); continue; }
            ld = sl(t->rd);
        }
        r = elemento(t, ls, ld, 0);
        if (!t->primero[0] && o->info(o->ctx, t->rd, &tam, &dir) == 0) cpy(t->primero, t->rd, FOP_RUTA);
    }
    t->fase = 2;
    if (r == FOP_E_CANCELADO || t->cancelar) return FOP_E_CANCELADO;
    if (t->arch_hechos < t->arch_tot && !t->fallos && !t->saltados) t->arch_hechos = t->arch_tot;
    if (!t->fallos && !t->saltados) t->bytes_hechos = t->bytes_tot;
    return t->fallos ? FOP_E_ALGUNOS : FOP_BIEN;
}

void fop_termina(struct fop_trabajo *t)
{
    if (t->rs) t->o->libera(t->o->ctx, t->rs);
    if (t->rd) t->o->libera(t->o->ctx, t->rd);
    if (t->buf) t->o->libera(t->o->ctx, t->buf);
    t->rs = t->rd = 0; t->buf = 0; t->nbuf = 0;
}

/* ------------------------------------------------------------------ buscar (SOMA_767_BUSCAR) */
/* una letra en minusculas y sin tilde (las latinas de dos bytes, 0xC3 xx, pasan a su letra base); devuelve los bytes leidos */
static int pliega(const char *s, char *c)
{
    uint8_t a = (uint8_t)s[0];
    if (a >= 'A' && a <= 'Z') { *c = (char)(a + 32); return 1; }
    if (a == 0xC3 && s[1]) {
        static const char T[65] = "aaaaaaaceeeeiiiidnooooo/ouuuuyts" "aaaaaaaceeeeiiiidnooooo/ouuuuyty";
        uint8_t b = (uint8_t)s[1];
        if (b >= 0x80 && b <= 0xBF) { *c = T[b - 0x80]; return 2; }
    }
    *c = (char)a;
    return 1;
}
int fop_contiene(const char *nombre, const char *patron)
{
    if (!patron || !patron[0]) return 1;
    if (!nombre) return 0;
    char p[96]; uint32_t np = 0;
    for (const char *s = patron; *s && np + 1 < sizeof p; ) s += pliega(s, &p[np++]);
    for (const char *s = nombre; *s; ) {
        const char *q = s; uint32_t k = 0; char c;
        while (k < np && *q) { q += pliega(q, &c); if (c != p[k]) break; k++; }
        if (k == np) return 1;
        s += pliega(s, &c);
    }
    return 0;
}
struct busca_ctx {
    const struct fop_ops *o; const char *patron;
    int (*encontrado)(void *ctx, const char *ruta, int es_dir, uint64_t tam); void *ctx;
    volatile int *cancelar; volatile uint32_t *carpetas;
    char *r; int parar;
};
static int busca_rec(struct busca_ctx *b, uint32_t l, int prof)
{
    const struct fop_ops *o = b->o;
    if (b->cancelar && *b->cancelar) return FOP_E_CANCELADO;
    if (b->carpetas) (*b->carpetas)++;
    if (o->cede) o->cede(o->ctx);
    uint32_t cap = 4096, n = 0; char *ls = 0;
    for (int vuelta = 0; vuelta < 3 && !ls; vuelta++) {
        char *x = (char *)o->reserva(o->ctx, cap + 1);
        if (!x) return FOP_E_MEMORIA;
        int r = o->lista(o->ctx, b->r, x, cap);
        if (r < 0) { o->libera(o->ctx, x); return 0; }
        if ((uint32_t)r <= cap) { x[r] = 0; n = (uint32_t)r; ls = x; }
        else { o->libera(o->ctx, x); cap = (uint32_t)r + 64; }
    }
    if (!ls) return 0;
    int res = 0;
    for (uint32_t p = 0; p < n && !res && !b->parar; p += sl(ls + p) + 1) {
        const char *nom = ls + p;
        if (!nom[0]) continue;
        uint32_t l2 = une(b->r, l, nom);
        if (!l2) continue;
        uint64_t tam = 0; int dir = 0;
        if (o->info(o->ctx, b->r, &tam, &dir) == 0) {
            if (fop_contiene(nom, b->patron) && b->encontrado(b->ctx, b->r, dir, tam)) b->parar = 1;
            if (dir && nom[0] != '.' && prof + 1 < FOP_PROF && !b->parar) res = busca_rec(b, l2, prof + 1);
        }
        b->r[l] = 0;
        if (b->cancelar && *b->cancelar) res = FOP_E_CANCELADO;
    }
    o->libera(o->ctx, ls);
    return res;
}
int fop_busca(const struct fop_ops *o, const char *raiz, const char *patron,
              int (*encontrado)(void *ctx, const char *ruta, int es_dir, uint64_t tam), void *ctx,
              volatile int *cancelar, volatile uint32_t *carpetas)
{
    struct busca_ctx b;
    b.o = o; b.patron = patron; b.encontrado = encontrado; b.ctx = ctx; b.cancelar = cancelar; b.carpetas = carpetas; b.parar = 0;
    b.r = (char *)o->reserva(o->ctx, FOP_RUTA);
    if (!b.r) return FOP_E_MEMORIA;
    cpy(b.r, raiz, FOP_RUTA);
    uint32_t l = sl(b.r);
    while (l > 1 && b.r[l - 1] == '/') b.r[--l] = 0;
    int r = busca_rec(&b, l, 0);
    o->libera(o->ctx, b.r);
    return r;
}

int fop_haz(struct fop_trabajo *t)
{
    int r = fop_prepara(t);
    if (r == FOP_BIEN) r = fop_ejecuta(t);
    else t->fase = 2;
    fop_termina(t);
    return r;
}
