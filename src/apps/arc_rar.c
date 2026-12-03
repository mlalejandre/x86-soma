/* SOMA_462_RAR: ver arc_rar.h */
#include "arc_rar.h"
#include "tlscrypto.h"

static void zero(void *d, uint32_t n) { uint8_t *a = (uint8_t *)d; while (n--) *a++ = 0; }
static void cpy(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; while (n--) *a++ = *b++; }
static int igual(const void *a, const void *b, uint32_t n) { const uint8_t *x = (const uint8_t *)a, *y = (const uint8_t *)b; while (n--) if (*x++ != *y++) return 0; return 1; }
static void scpy(char *d, const char *s, uint32_t cap) { uint32_t i = 0; if (!cap) return; while (s[i] && i + 1 < cap) { d[i] = s[i]; i++; } d[i] = 0; }
static uint32_t r16(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8); }
static uint32_t r32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint64_t r64(const uint8_t *p) { return (uint64_t)r32(p) | ((uint64_t)r32(p + 4) << 32); }
static void w32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static void av(char *a, uint32_t cap, const char *m) { if (a && cap && !a[0]) scpy(a, m, cap); }

#define MAX_CAB (2u << 20)                  /* una cabecera de RAR 5 no pasa de 2 MiB */
#define V_RAR5 5
#define V_RAR3 29

struct rar_e {                              /* lo que hace falta para sacar una entrada con datos */
    uint64_t dat, pack, tam, dic;
    uint32_t crc;
    uint8_t ver, metodo, solido, v7, hay_crc, hay_blake, cifrado, hashmac, usa_check, lg2, hay_sal, malo, por;
    uint8_t blake[32], sal[16], iv[16], check[8];
};
struct k5 { uint8_t sal[16], key[32], hk[32], chk[8]; uint32_t lg2; int ok; uint8_t usada; };
struct k3 { uint8_t sal[8], key[16], iv[16]; int hay_sal, ok; };
struct arc_rar {
    int v5;
    struct rar_e *e; uint32_t n, cap;
    struct k5 c5[4]; uint32_t c5n;
    struct k3 c3[4]; uint32_t c3n;
    char clave[128];
};

/* ---------------------------------------------------------------- claves (con una pequena cache: cuestan) */
static struct k5 *clave5(struct arc_rar *r, const char *clave, const uint8_t sal[16], uint32_t lg2)
{
    for (uint32_t i = 0; i < 4; i++) if (r->c5[i].ok && r->c5[i].lg2 == lg2 && igual(r->c5[i].sal, sal, 16)) return &r->c5[i];
    struct k5 *k = &r->c5[r->c5n++ % 4];
    zero(k, sizeof *k);
    if (arc_rar5_clave(clave, sal, lg2, k->key, k->hk, k->chk)) return 0;
    cpy(k->sal, sal, 16); k->lg2 = lg2; k->ok = 1;
    return k;
}
static struct k3 *clave3(struct arc_rar *r, const char *clave, const uint8_t *sal)
{
    for (uint32_t i = 0; i < 4; i++)
        if (r->c3[i].ok && r->c3[i].hay_sal == (sal != 0) && (!sal || igual(r->c3[i].sal, sal, 8))) return &r->c3[i];
    struct k3 *k = &r->c3[r->c3n++ % 4];
    zero(k, sizeof *k);
    arc_rar3_clave(clave, sal, k->key, k->iv);
    if (sal) { cpy(k->sal, sal, 8); k->hay_sal = 1; }
    k->ok = 1;
    return k;
}
static void descifra_cbc(const struct arc_aes *a, uint8_t iv[16], uint8_t *b, uint32_t n)
{
    for (uint32_t i = 0; i + 16 <= n; i += 16) {
        uint8_t c[16], p[16];
        cpy(c, b + i, 16);
        arc_aes_descifra(a, c, p);
        for (int j = 0; j < 16; j++) b[i + j] = (uint8_t)(p[j] ^ iv[j]);
        cpy(iv, c, 16);
    }
}

/* ---------------------------------------------------------------- la lista */
static int pon_e(struct arc_rar *r, const struct rar_e *e)
{
    if (r->n == r->cap) {
        uint32_t nc = r->cap ? r->cap * 2 : 64;
        if (nc > ARC_MAX_ENTRADAS) return ARC_E_LIMITE;
        struct rar_e *ne = (struct rar_e *)arc_alloc(nc * (uint32_t)sizeof *ne);
        if (!ne) return ARC_E_MEMORIA;
        if (r->e) { cpy(ne, r->e, r->n * (uint32_t)sizeof *ne); arc_free(r->e); }
        r->e = ne; r->cap = nc;
    }
    r->e[r->n++] = *e;
    return 0;
}
/* una entrada: a la lista del Compresor y, si tiene datos, a la nuestra */
static int anota(struct arc_rar *r, struct arc_lista *l, const char *nombre, uint32_t nlen, int tipo, const struct rar_e *re,
                 uint32_t fecha, uint32_t modo, int sin_tam)
{
    struct arc_ent e;
    zero(&e, sizeof e);
    e.tipo = (uint8_t)tipo; e.cifrado = re->cifrado ? ARC_C_AES : ARC_C_NO;
    e.metodo = re->malo ? 0xFFFF : re->metodo;
    e.crc = re->crc; e.fecha = fecha; e.modo = modo;
    e.tam = sin_tam ? 0 : re->tam; e.comp = re->pack;
    if (sin_tam) e.extra |= ARC_X_TAM_NO;
    if (!re->hay_crc) e.extra |= ARC_X_SIN_CRC;
    e.off = ~0ull;
    int con_datos = tipo == ARC_T_ARCHIVO && (re->pack || (!sin_tam && re->tam));
    if (con_datos) { int q = pon_e(r, re); if (q) return q; e.off = r->n - 1; }
    else if (tipo == ARC_T_ENLACE && re->pack) { int q = pon_e(r, re); if (q) return q; }   /* (en un bloque solido hay que pasar por el) */
    if (re->malo) l->raras++;
    if (re->cifrado) l->cifradas++;
    return arc_lista_pon(l, &e, nombre, nlen) ? ARC_E_MEMORIA : 0;
}
static int leer(const struct arc_io *io, uint64_t pos, uint8_t *b, uint32_t n)
{
    if (pos > io->tam || n > io->tam - pos) return ARC_E_CORTADO;
    return io->lee(io->lctx, pos, b, n) == (int)n ? 0 : ARC_E_LEER;
}

/* ================================================================ RAR 5 */
static int vi(const uint8_t *h, uint32_t n, uint32_t *p, uint64_t *v)
{
    *v = 0;
    for (uint32_t s = 0; s < 70 && *p < n; s += 7) {
        uint8_t c = h[(*p)++];
        *v |= (uint64_t)(c & 0x7f) << s;
        if (!(c & 0x80)) return 0;
    }
    return -1;
}
/* lee una cabecera entera (y la descifra si hace falta). *sig = donde sigue el archivo. 0 bien */
static int cab5(const struct arc_io *io, uint64_t pos, const struct arc_aes *aes, uint8_t **hp, uint32_t *hl, uint64_t *sig)
{
    uint8_t ini[16], iv[16];
    *hp = 0;
    if (aes) {
        if (leer(io, pos, iv, 16) || leer(io, pos + 16, ini, 16)) return ARC_E_CORTADO;
        uint8_t ivc[16]; cpy(ivc, iv, 16);
        descifra_cbc(aes, ivc, ini, 16);
        pos += 16;
    } else {
        uint32_t k = io->tam - pos < 16 ? (uint32_t)(io->tam - pos) : 16;
        if (pos >= io->tam || k < 7 || leer(io, pos, ini, k)) return ARC_E_CORTADO;
    }
    uint32_t p = 4; uint64_t tam;
    if (vi(ini, 7, &p, &tam) || p > 7 || tam == 0 || tam > MAX_CAB) return ARC_E_FORMATO;
    uint32_t n = p + (uint32_t)tam, tot = aes ? ((n + 15) & ~15u) : n;
    uint8_t *h = (uint8_t *)arc_alloc(tot);
    if (!h) return ARC_E_MEMORIA;
    if (leer(io, pos, h, tot)) { arc_free(h); return ARC_E_CORTADO; }
    if (aes) descifra_cbc(aes, iv, h, tot);
    if (arc_crc32(0, h + 4, n - 4) != r32(h)) { arc_free(h); return ARC_E_CRC; }
    *hp = h; *hl = n; *sig = pos + tot;
    return 0;
}
static uint32_t dos_win(uint64_t ft)         /* FILETIME de Windows -> fecha DOS */
{
    if (ft < 116444736000000000ull) return 0;
    return arc_dos_de_unix((ft - 116444736000000000ull) / 10000000ull);
}
static int archivo5(struct arc_rar *r, struct arc_lista *l, const uint8_t *h, uint32_t n, uint32_t p, uint64_t hflags,
                    uint64_t ext_ini, uint64_t datos, uint64_t dtam, char *aviso, uint32_t cap)
{
    uint64_t ff, unp, attr, ci, host, nl;
    struct rar_e e; zero(&e, sizeof e);
    uint32_t mtime = 0, fecha = 0;
    if (vi(h, n, &p, &ff) || vi(h, n, &p, &unp) || vi(h, n, &p, &attr)) return ARC_E_FORMATO;
    if (ff & 2) { if (p + 4 > n) return ARC_E_FORMATO; mtime = r32(h + p); p += 4; fecha = arc_dos_de_unix(mtime); }
    if (ff & 4) { if (p + 4 > n) return ARC_E_FORMATO; e.crc = r32(h + p); e.hay_crc = 1; p += 4; }
    if (vi(h, n, &p, &ci) || vi(h, n, &p, &host) || vi(h, n, &p, &nl) || nl > n - p || nl > 4096) return ARC_E_FORMATO;
    const char *nombre = (const char *)(h + p);
    p += (uint32_t)nl;
    int sin_tam = (ff & 8) != 0, tipo = (ff & 1) ? ARC_T_CARPETA : ARC_T_ARCHIVO;
    e.dat = datos; e.pack = dtam; e.tam = sin_tam ? ARD_TAM_NO : unp;
    e.ver = V_RAR5; e.metodo = (uint8_t)((ci >> 7) & 7); e.solido = (ci >> 6) & 1;
    uint32_t av_ = (uint32_t)(ci & 0x3f);
    if (av_ == 0) e.dic = 0x20000ull << ((ci >> 10) & 0x0f);
    else if (av_ == 1) {
        uint64_t b = 0x20000ull << ((ci >> 10) & 0x1f);
        e.dic = b + b / 32 * ((ci >> 15) & 0x1f);
        e.v7 = (ci & 0x100000) ? 0 : 1;
    } else { e.malo = 1; e.por = 4; }
    if (e.metodo > 5) { e.malo = 1; e.por = 4; }
    if (hflags & 0x18) { e.malo = 1; e.por = 3; }             /* sigue en otro volumen */
    uint32_t modo = host == 1 ? (uint32_t)(attr & 07777) : 0;
    if (host == 1 && (attr & 0170000) == 0120000) tipo = ARC_T_ENLACE;
    /* los registros de la zona extra */
    if (ext_ini < p || ext_ini > n) return ARC_E_FORMATO;
    uint32_t q = (uint32_t)ext_ini;
    while (q < n) {
        uint64_t rt, ty;
        if (vi(h, n, &q, &rt) || rt == 0 || rt > n - q) break;
        uint32_t fin = q + (uint32_t)rt;
        if (vi(h, fin, &q, &ty)) break;
        if (ty == 1) {                                          /* cifrado */
            uint64_t ver, fl;
            if (vi(h, fin, &q, &ver) || vi(h, fin, &q, &fl) || q + 1 + 32 > fin) return ARC_E_FORMATO;
            if (ver != 0) { e.malo = 1; e.por = 2; av(aviso, cap, "un cifrado de RAR que no se conoce"); }
            e.cifrado = 1; e.lg2 = h[q++];
            cpy(e.sal, h + q, 16); cpy(e.iv, h + q + 16, 16); q += 32;
            e.hashmac = (fl & 2) != 0;
            if (fl & 1) {
                if (q + 12 > fin) return ARC_E_FORMATO;
                uint8_t d[32]; sha256(h + q, 8, d);
                if (igual(d, h + q + 8, 4)) { cpy(e.check, h + q, 8); e.usa_check = 1; }
                q += 12;
            }
            if (e.lg2 > 24) { e.malo = 1; e.por = 2; }
        } else if (ty == 2) {                                   /* suma */
            uint64_t t;
            if (vi(h, fin, &q, &t)) return ARC_E_FORMATO;
            if (t == 0 && q + 32 <= fin) { cpy(e.blake, h + q, 32); e.hay_blake = 1; }
        } else if (ty == 3) {                                   /* fechas */
            uint64_t fl;
            if (!vi(h, fin, &q, &fl) && (fl & 2)) {
                if (fl & 1) { if (q + 4 <= fin) fecha = arc_dos_de_unix(r32(h + q)); }
                else if (q + 8 <= fin) fecha = dos_win(r64(h + q));
            }
        } else if (ty == 5) tipo = ARC_T_ENLACE;               /* enlaces, uniones y copias: se listan, no se crean */
        q = fin;
    }
    if (tipo == ARC_T_CARPETA) { e.pack = 0; e.tam = 0; sin_tam = 0; }
    return anota(r, l, nombre, (uint32_t)nl, tipo, &e, fecha, modo, sin_tam);
}
static int abre5(struct arc_rar *r, const struct arc_io *io, uint64_t pos, const char *clave, struct arc_lista *l, char *aviso, uint32_t cap)
{
    struct arc_aes aes; int cifr = 0;
    for (uint32_t nh = 0; nh < 4000000u; nh++) {
        if (pos >= io->tam) return 0;                           /* sin cabecera final: lo que hay vale */
        uint8_t *h; uint32_t n; uint64_t sig;
        int q = cab5(io, pos, cifr ? &aes : 0, &h, &n, &sig);
        if (q) return (cifr && (q == ARC_E_CRC || q == ARC_E_FORMATO)) ? ARC_E_CLAVE : q == ARC_E_CRC ? ARC_E_FORMATO : q;
        uint32_t p = 4; uint64_t tam, tipo, fl, ext = 0, dat = 0;
        vi(h, n, &p, &tam);
        if (vi(h, n, &p, &tipo) || vi(h, n, &p, &fl) || ((fl & 1) && vi(h, n, &p, &ext)) || ((fl & 2) && vi(h, n, &p, &dat)) || ext > n) { arc_free(h); return ARC_E_FORMATO; }
        uint64_t datos = sig, ext_ini = n - ext;
        if (dat > io->tam || datos > io->tam - dat) { arc_free(h); return ARC_E_CORTADO; }
        int rr = 0;
        if (tipo == 4) {                                        /* las cabeceras que siguen van cifradas */
            uint64_t ver, efl;
            if (vi(h, n, &p, &ver) || vi(h, n, &p, &efl) || p + 17 > n || ver != 0) rr = ARC_E_FORMATO;
            else {
                uint32_t lg2 = h[p];
                uint8_t sal[16]; cpy(sal, h + p + 1, 16);
                int hay_chk = 0; uint8_t chk[8];
                if ((efl & 1) && p + 17 + 12 <= n) {
                    uint8_t d[32]; sha256(h + p + 17, 8, d);
                    if (igual(d, h + p + 25, 4)) { hay_chk = 1; cpy(chk, h + p + 17, 8); }
                }
                if (!clave || !*clave) rr = ARC_E_CLAVE;
                else if (lg2 > 24) rr = ARC_E_METODO;
                else {
                    struct k5 *k = clave5(r, clave, sal, lg2);
                    if (!k) rr = ARC_E_MEMORIA;
                    else if (hay_chk && !igual(k->chk, chk, 8)) rr = ARC_E_CLAVE;
                    else { arc_aes_ini(&aes, k->key, 32); cifr = 1; }
                }
            }
        } else if (tipo == 1) {
            uint64_t afl;
            if (vi(h, n, &p, &afl)) rr = ARC_E_FORMATO;
            else if (afl & 1) { av(aviso, cap, "es parte de un RAR en varios vol\303\272menes: todav\303\255a no se sabe leer"); rr = ARC_E_METODO; }
        } else if (tipo == 2) rr = archivo5(r, l, h, n, p, fl, ext_ini, datos, dat, aviso, cap);
        else if (tipo == 5) { arc_free(h); return 0; }
        arc_free(h);
        if (rr) return rr;
        pos = datos + dat;
    }
    return ARC_E_LIMITE;
}

/* ================================================================ RAR 1.5 - 4.x */
/* el nombre "unicode" de RAR 3 (el nombre en ASCII y, detras, como pasarlo a UTF-16) */
static uint32_t nombre_unicode(const uint8_t *nm, uint32_t nsz, const uint8_t *enc, uint32_t esz, uint16_t *w, uint32_t wcap)
{
    uint32_t ep = 0, dp = 0, flags = 0, fbits = 0;
    uint32_t hb = ep < esz ? enc[ep++] : 0;
    while (ep < esz && dp < wcap) {
        if (fbits == 0) { flags = enc[ep++]; fbits = 8; }
        switch (flags >> 6) {
        case 0: if (ep >= esz) break; w[dp++] = enc[ep++]; break;
        case 1: if (ep >= esz) break; w[dp++] = (uint16_t)(enc[ep++] + (hb << 8)); break;
        case 2: if (ep + 1 >= esz) break; w[dp++] = (uint16_t)(enc[ep] + (enc[ep + 1] << 8)); ep += 2; break;
        case 3: {
            if (ep >= esz) break;
            uint32_t len = enc[ep++];
            if (len & 0x80) {
                if (ep >= esz) break;
                uint32_t corr = enc[ep++];
                for (len = (len & 0x7f) + 2; len > 0 && dp < nsz && dp < wcap; len--, dp++) w[dp] = (uint16_t)(((nm[dp] + corr) & 0xff) + (hb << 8));
            } else for (len += 2; len > 0 && dp < nsz && dp < wcap; len--, dp++) w[dp] = nm[dp];
            break;
        }
        }
        flags = (flags << 2) & 0xff; fbits -= 2;
    }
    return dp;
}
static int archivo3(struct arc_rar *r, struct arc_lista *l, const uint8_t *h, uint32_t hs, uint32_t flags, uint64_t datos, char *aviso, uint32_t cap)
{
    if (hs < 32) return ARC_E_FORMATO;
    struct rar_e e; zero(&e, sizeof e);
    uint64_t pack = r32(h + 7), unp = r32(h + 11);
    uint32_t host = h[15], ftime = r32(h + 20), uver = h[24], met = h[25], nsz = r16(h + 26), attr = r32(h + 28), p = 32;
    int sin_tam = 0;
    if (flags & 0x100) {
        if (hs < 40) return ARC_E_FORMATO;
        pack |= (uint64_t)r32(h + 32) << 32; unp |= (uint64_t)r32(h + 36) << 32; p = 40;
        sin_tam = r32(h + 11) == 0xffffffffu && r32(h + 36) == 0xffffffffu;
    } else sin_tam = r32(h + 11) == 0xffffffffu;
    if (nsz > hs - p || nsz > 4096) return ARC_E_FORMATO;
    const uint8_t *nm = h + p;
    p += nsz;
    if (flags & 0x400) { if (p + 8 > hs) return ARC_E_FORMATO; cpy(e.sal, h + p, 8); e.hay_sal = 1; p += 8; }
    /* el nombre (en memoria aparte: hasta 4096 caracteres) */
    uint8_t *mem = (uint8_t *)arc_alloc(4096 * 2 + 8192 + 4096 * 3 + 4);
    if (!mem) return ARC_E_MEMORIA;
    uint16_t *w = (uint16_t *)(void *)mem;
    uint8_t *wb = mem + 4096 * 2;
    char *nombre = (char *)(mem + 4096 * 2 + 8192);
    uint32_t ncap = 4096 * 3 + 4, nl = 0;
    uint32_t alen = 0; while (alen < nsz && nm[alen]) alen++;
    if ((flags & 0x200) && alen + 1 < nsz) {
        uint32_t nw = nombre_unicode(nm, alen, nm + alen + 1, nsz - alen - 1, w, 4096);
        for (uint32_t i = 0; i < nw; i++) { wb[2 * i] = (uint8_t)w[i]; wb[2 * i + 1] = (uint8_t)(w[i] >> 8); }
        nl = arc_utf16le_a_utf8(wb, nw, nombre, ncap);
    }
    if (!nl) {
        int alto = 0; for (uint32_t i = 0; i < alen; i++) if (nm[i] & 0x80) alto = 1;
        if (alto && host != 3) nl = arc_cp437_a_utf8(nm, alen, nombre, ncap);
        else { cpy(nombre, nm, alen); nl = alen; nombre[nl] = 0; }
    }
    if (host != 3 && host != 5) for (uint32_t i = 0; i < nl; i++) if (nombre[i] == '\\') nombre[i] = '/';
    int tipo = ((flags & 0xE0) == 0xE0 || (uver < 20 && (attr & 0x10))) ? ARC_T_CARPETA : ARC_T_ARCHIVO;
    uint32_t modo = host == 3 ? (attr & 07777) : 0;
    if (host == 3 && (attr & 0xF000) == 0xA000) tipo = ARC_T_ENLACE;
    e.dat = datos; e.pack = pack; e.tam = sin_tam ? ARD_TAM_NO : unp;
    e.crc = r32(h + 16); e.hay_crc = 1;
    e.metodo = (uint8_t)(met - 0x30); e.solido = (flags & 0x10) ? 1 : 0;
    e.dic = 0x10000ull << ((flags & 0xE0) >> 5);
    if (met < 0x30 || met > 0x35) { e.malo = 1; e.por = 4; }
    else if (e.metodo != 0) {
        if (uver == 29 || uver == 36) e.ver = V_RAR3;
        else { e.malo = 1; e.por = 1; av(aviso, cap, "RAR antiguo (1.5 o 2.0): todav\303\255a no se sabe descomprimir"); }
    } else e.ver = V_RAR3;
    if (flags & 0x04) {
        e.cifrado = 1;
        if (uver < 29) { e.malo = 1; e.por = 2; av(aviso, cap, "cifrado de RAR antiguo (1.5 o 2.0): no se sabe"); }
    }
    if (flags & 0x03) { e.malo = 1; e.por = 3; }               /* partido entre volumenes */
    if (tipo == ARC_T_CARPETA) { e.pack = 0; e.tam = 0; sin_tam = 0; }
    int q = anota(r, l, nombre, nl, tipo, &e, ftime, modo, sin_tam);
    arc_free(mem);
    return q;
}
static int abre3(struct arc_rar *r, const struct arc_io *io, uint64_t pos, const char *clave, struct arc_lista *l, char *aviso, uint32_t cap)
{
    int cifr = 0, descifradas = 0;          /* (si la primera cabecera cifrada no tiene sentido, es la contrasena) */
    for (uint32_t nh = 0; nh < 4000000u; nh++) {
        if (pos + 7 > io->tam) return 0;
        uint8_t b7[16], *h = 0;
        uint32_t hs;
        uint64_t sig;
        if (cifr) {
            uint8_t sal[8];
            if (leer(io, pos, sal, 8) || leer(io, pos + 8, b7, 16)) return 0;   /* (relleno al final) */
            struct k3 *k = clave3(r, clave, sal);
            struct arc_aes aes; arc_aes_ini(&aes, k->key, 16);
            uint8_t iv[16]; cpy(iv, k->iv, 16);
            uint8_t t[16]; cpy(t, b7, 16); descifra_cbc(&aes, iv, t, 16);
            hs = r16(t + 5);
            if (hs < 7) return ARC_E_CLAVE;
            uint32_t tot = (hs + 15) & ~15u;
            h = (uint8_t *)arc_alloc(tot);
            if (!h) return ARC_E_MEMORIA;
            if (leer(io, pos + 8, h, tot)) { arc_free(h); return descifradas ? ARC_E_CORTADO : ARC_E_CLAVE; }
            cpy(iv, k->iv, 16); descifra_cbc(&aes, iv, h, tot);
            sig = pos + 8 + tot;
        } else {
            if (leer(io, pos, b7, 7)) return ARC_E_CORTADO;
            hs = r16(b7 + 5);
            if (hs < 7) return ARC_E_FORMATO;
            h = (uint8_t *)arc_alloc(hs);
            if (!h) return ARC_E_MEMORIA;
            if (leer(io, pos, h, hs)) { arc_free(h); return ARC_E_CORTADO; }
            sig = pos + hs;
        }
        uint32_t tipo = h[2], fl = r16(h + 3);
        int crc_ok = (arc_crc32(0, h + 2, hs - 2) & 0xffff) == r16(h);
        if (cifr && crc_ok) descifradas++;
        uint64_t add = 0;
        int rr = 0;
        if (tipo == 0x73) {
            if (!crc_ok && !(fl & 0x02)) rr = cifr ? ARC_E_CLAVE : ARC_E_FORMATO;
            else if (fl & 0x01) { av(aviso, cap, "es parte de un RAR en varios vol\303\272menes: todav\303\255a no se sabe leer"); rr = ARC_E_METODO; }
            else if (fl & 0x80) { if (!clave || !*clave) rr = ARC_E_CLAVE; else cifr = 1; }
        } else if (tipo == 0x74) {
            if (!crc_ok && !(fl & 0x08)) rr = cifr ? ARC_E_CLAVE : ARC_E_FORMATO;
            else if (hs < 11) rr = ARC_E_FORMATO;
            else {
                add = r32(h + 7);
                if ((fl & 0x100) && hs >= 36) add |= (uint64_t)r32(h + 32) << 32;
                if (add > io->tam || sig > io->tam - add) rr = ARC_E_CORTADO;
                else rr = archivo3(r, l, h, hs, fl, sig, aviso, cap);
            }
        } else if (tipo == 0x7b) { arc_free(h); return 0; }
        else {
            if (!crc_ok && cifr && tipo != 0x7a) { arc_free(h); return ARC_E_CLAVE; }
            if (tipo == 0x7a || (fl & 0x8000)) {
                if (hs < 11) rr = ARC_E_FORMATO;
                else {
                    add = r32(h + 7);
                    if (tipo == 0x7a && (fl & 0x100) && hs >= 36) add |= (uint64_t)r32(h + 32) << 32;
                }
            }
        }
        arc_free(h);
        if (rr) return rr;
        pos = sig + add;
    }
    return ARC_E_LIMITE;
}

/* ================================================================ abrir */
int arc_rar_abre(const struct arc_io *io, const char *clave, struct arc_lista *l, struct arc_rar **rp, char *aviso, uint32_t cap)
{
    *rp = 0;
    if (aviso && cap) aviso[0] = 0;
    /* la firma (puede haber un programa delante: autoextraibles) */
    uint8_t *b = (uint8_t *)arc_alloc(65536 + 8);
    if (!b) return ARC_E_MEMORIA;
    uint64_t sigpos = ~0ull; int v5 = 0;
    for (uint64_t base = 0; base < io->tam && base < (4u << 20) && sigpos == ~0ull; base += 65536) {
        uint32_t k = io->tam - base < 65536 + 8 ? (uint32_t)(io->tam - base) : 65536 + 8;
        if (leer(io, base, b, k)) break;
        for (uint32_t i = 0; i + 7 <= k && i < 65536; i++)
            if (b[i] == 'R' && b[i + 1] == 'a' && b[i + 2] == 'r' && b[i + 3] == '!' && b[i + 4] == 0x1a && b[i + 5] == 0x07 && (b[i + 6] == 0 || b[i + 6] == 1)) {
                if (b[i + 6] == 1 && (i + 8 > k || b[i + 7] != 0)) continue;
                sigpos = base + i; v5 = b[i + 6] == 1;
                break;
            }
    }
    arc_free(b);
    if (sigpos == ~0ull) return ARC_E_FORMATO;
    struct arc_rar *r = (struct arc_rar *)arc_alloc(sizeof *r);
    if (!r) return ARC_E_MEMORIA;
    zero(r, sizeof *r);
    r->v5 = v5;
    if (clave) scpy(r->clave, clave, sizeof r->clave);
    int q = v5 ? abre5(r, io, sigpos + 8, clave, l, aviso, cap) : abre3(r, io, sigpos + 7, clave, l, aviso, cap);
    if (q) { arc_rar_cierra(r); return q; }
    *rp = r;
    return ARC_OK;
}
void arc_rar_cierra(struct arc_rar *r)
{
    if (!r) return;
    if (r->e) arc_free(r->e);
    zero(r, sizeof *r);
    arc_free(r);
}

/* ================================================================ sacar */
/* la entrada (descifrada si hace falta) de una entrada; *err el porque si no */
static struct arc_et *entrada(struct arc_rar *r, const struct arc_io *io, const struct rar_e *e, const char *clave, const uint8_t **hk, int *err)
{
    *hk = 0;
    struct arc_et *g = arc_et_rango(io, e->dat, e->pack);
    if (!g) { *err = ARC_E_MEMORIA; return 0; }
    if (!e->cifrado) return g;
    if (!clave || !*clave) { arc_et_cierra(g); *err = ARC_E_CLAVE; return 0; }
    struct arc_et *a;
    if (e->ver == V_RAR5) {
        struct k5 *k = clave5(r, clave, e->sal, e->lg2);
        if (!k) { arc_et_cierra(g); *err = ARC_E_MEMORIA; return 0; }
        if (e->usa_check && !igual(k->chk, e->check, 8)) { arc_et_cierra(g); *err = ARC_E_CLAVE; return 0; }
        if (e->hashmac) *hk = k->hk;
        a = arc_et_aes(g, k->key, e->iv);
    } else {
        struct k3 *k = clave3(r, clave, e->hay_sal ? e->sal : 0);
        a = arc_et_aes128(g, k->key, k->iv);
    }
    if (!a) { arc_et_cierra(g); *err = ARC_E_MEMORIA; return 0; }
    return a;
}
int arc_rar_saca(struct arc_rar *r, const struct arc_io *io, const struct arc_lista *l, const char *clave, const uint8_t *sel,
                 arc_rar_quiere_fn quiere, arc_rar_hecha_fn hecha, void *ctx, char *aviso, uint32_t cap)
{
    if (aviso && cap) aviso[0] = 0;
    uint32_t *ent = (uint32_t *)arc_alloc((r->n + 1) * 4u);
    uint8_t *b = (uint8_t *)arc_alloc(65536);
    if (!ent || !b) { if (ent) arc_free(ent); if (b) arc_free(b); return ARC_E_MEMORIA; }
    for (uint32_t k = 0; k < r->n; k++) ent[k] = 0xFFFFFFFFu;
    for (uint32_t i = 0; i < l->n; i++) if (l->e[i].off != ~0ull && l->e[i].off < r->n) ent[l->e[i].off] = i;
    int res = ARC_OK;
    uint32_t k0 = 0;
    while (k0 < r->n && res != ARC_E_CANCELA) {
        /* un bloque: desde k0 hasta antes del siguiente que no es solido */
        uint32_t k1 = k0 + 1;
        while (k1 < r->n && (r->e[k1].solido || r->e[k1].metodo == 0)) k1++;   /* (los guardados no tocan el descompresor) */
        uint32_t ult = 0xFFFFFFFFu;
        for (uint32_t k = k0; k < k1; k++) { uint32_t i = ent[k]; if (i != 0xFFFFFFFFu && (!sel || sel[i])) ult = k; }
        if (ult == 0xFFFFFFFFu) { k0 = k1; continue; }
        int solido = k1 - k0 > 1;
        uint64_t dic = 0;
        for (uint32_t k = k0; k < k1; k++) if (r->e[k].metodo && r->e[k].dic > dic) dic = r->e[k].dic;
        if (dic > 0xFFFFFFFFull) dic = 0xFFFFFFFFull;
        struct arc_et *dec = 0;
        int roto = 0;
        for (uint32_t k = k0; k <= ult; k++) {
            const struct rar_e *e = &r->e[k];
            uint32_t i = ent[k];
            int quiero = i != 0xFFFFFFFFu && (!sel || sel[i]);
            arc_sale_fn sale = 0; void *sctx = 0;
            if (e->metodo == 0 && !quiero) continue;
            if (!roto && e->malo) {
                static const char *const por[5] = { "", "RAR antiguo (1.5 o 2.0): todav\303\255a no se sabe descomprimir",
                    "un cifrado de RAR que no se sabe descifrar", "parte de un RAR en varios vol\303\272menes: todav\303\255a no se sabe leer",
                    "una versi\303\263n de RAR que no se conoce" };
                roto = ARC_E_METODO;
                if (e->por < 5 && e->por) av(aviso, cap, por[e->por]);
            }
            if (roto) { if (quiero) hecha(ctx, i, roto); continue; }
            if (quiero) { int q = quiere(ctx, i, &sale, &sctx); if (q < 0) { res = q; break; } if (!q) sale = 0; }
            int err = 0;
            const uint8_t *hk = 0;
            struct arc_et *g = entrada(r, io, e, clave, &hk, &err), *s = 0;
            if (g) {
                if (e->metodo == 0) {
                    s = e->tam != ARD_TAM_NO ? arc_et_limite(g, e->tam) : g;
                    if (!s) { arc_et_cierra(g); err = ARC_E_MEMORIA; }
                } else if (!dec) {
                    dec = arc_et_rar(g, e->ver == V_RAR5 ? AV_RAR5 : AV_RAR3, e->v7, (uint32_t)dic, e->tam, solido, &err);
                    if (!dec) { arc_et_cierra(g); if (err == ARC_E_LIMITE) av(aviso, cap, "el diccionario es demasiado grande"); }
                    s = dec;
                } else { arc_et_rar_sigue(dec, g, e->tam); s = dec; }
            }
            int q = s ? 0 : err;
            uint32_t crc = 0; struct arc_b2sp bl; arc_b2sp_ini(&bl);
            uint64_t total = 0;
            while (!q) {
                int n = arc_et_lee_todo(s, b, 65536);
                if (n < 0) { q = n; break; }
                if (!n) break;
                total += (uint32_t)n;
                if (sale) {
                    if (e->hay_crc) crc = arc_crc32(crc, b, (uint32_t)n);
                    if (e->hay_blake) arc_b2sp_pon(&bl, b, (uint32_t)n);
                    if (sale(sctx, b, (uint32_t)n)) { q = ARC_E_ESCRIBIR; break; }
                }
            }
            if (!q && e->tam != ARD_TAM_NO && total != e->tam) q = ARC_E_CORTADO;
            if (!q && sale) {
                if (e->hay_crc) {
                    uint32_t c = crc;
                    if (hk) {
                        uint8_t raw[4], d[32]; w32(raw, crc);
                        hmac_sha256(hk, 32, raw, 4, d);
                        c = 0;
                        for (uint32_t j = 0; j < 32; j++) c ^= (uint32_t)d[j] << ((j & 3) * 8);
                    }
                    if (c != e->crc) q = ARC_E_CRC;
                }
                if (e->hay_blake) {
                    uint8_t d[32]; arc_b2sp_fin(&bl, d);
                    if (hk) { uint8_t m[32]; hmac_sha256(hk, 32, d, 32, m); cpy(d, m, 32); }
                    if (!igual(d, e->blake, 32)) q = ARC_E_CRC;
                }
            }
            if (s && s != dec) arc_et_cierra(s);
            if (q && s == dec && dec && dec->aviso[0]) av(aviso, cap, dec->aviso);
            /* RAR 3 cifrado no comprueba la contrasena: si sale mal, casi seguro es ella */
            if (q && e->cifrado && !(e->ver == V_RAR5 && e->usa_check) && (q == ARC_E_CRC || q == ARC_E_FORMATO || q == ARC_E_CORTADO)) q = ARC_E_CLAVE;
            if (q == ARC_E_LIMITE) av(aviso, cap, "supera los l\303\255mites (el modelo PPMd o el diccionario es demasiado grande)");
            if (sale) hecha(ctx, i, q);
            if (q) {
                if (q == ARC_E_CANCELA || q == ARC_E_ESCRIBIR || q == ARC_E_CLAVE || q == ARC_E_MEMORIA) { res = q; break; }
                if (e->metodo != 0) roto = q;                 /* lo que sigue de este bloque ya no se puede sacar */
            }
        }
        if (dec) arc_et_cierra(dec);
        if (res) break;
        k0 = k1;
    }
    arc_free(ent); arc_free(b);
    return res;
}
