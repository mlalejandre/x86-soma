/* SOMA_460_COMPRESOR: ver arc_core.h. */
#include "arc_core.h"
#include "arc_motor.h"   /* SOMA_588 */

/* ================================================================ utilidades */
static uint32_t slen(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }
static void cpy(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; while (n--) *a++ = *b++; }
static void zero(void *d, uint32_t n) { uint8_t *a = (uint8_t *)d; while (n--) *a++ = 0; }
static int igual(const void *a, const void *b, uint32_t n) { const uint8_t *x = (const uint8_t *)a, *y = (const uint8_t *)b; while (n--) if (*x++ != *y++) return 0; return 1; }
static char minus(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }
static int termina(const char *s, const char *suf)
{
    uint32_t a = slen(s), b = slen(suf);
    if (b > a) return 0;
    for (uint32_t i = 0; i < b; i++) if (minus(s[a - b + i]) != suf[i]) return 0;
    return 1;
}
static uint32_t r16(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8); }
static uint32_t r32(const uint8_t *p) { return r16(p) | (r16(p + 2) << 16); }
static uint64_t r64(const uint8_t *p) { return (uint64_t)r32(p) | ((uint64_t)r32(p + 4) << 32); }
static void w16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void w32(uint8_t *p, uint32_t v) { w16(p, v & 0xFFFFu); w16(p + 2, v >> 16); }
static void w64(uint8_t *p, uint64_t v) { w32(p, (uint32_t)v); w32(p + 4, (uint32_t)(v >> 32)); }

const char *arc_error(int e)
{
    switch (e) {
    case ARC_OK: return "bien";
    case ARC_E_LEER: return "no se pudo leer";
    case ARC_E_FORMATO: return "el archivo est\303\241 da\303\261ado o no tiene ese formato";
    case ARC_E_MEMORIA: return "no hay memoria suficiente";
    case ARC_E_METODO: return "usa un m\303\251todo de compresi\303\263n que todav\303\255a no se sabe leer";
    case ARC_E_CLAVE: return "la contrase\303\261a no es correcta";
    case ARC_E_CRC: return "los datos no coinciden con su suma de comprobaci\303\263n (archivo da\303\261ado)";
    case ARC_E_ESCRIBIR: return "no se pudo escribir";
    case ARC_E_LIMITE: return "pasa de los l\303\255mites";
    case ARC_E_CORTADO: return "el archivo se acaba antes de tiempo";
    case ARC_E_CANCELA: return "cancelado";
    default: return "error";
    }
}

/* ================================================================ CRC-32 */
static uint32_t crc_tab[256];
static volatile int crc_listo;
static void crc_ini(void)
{
    if (crc_listo) return;
    for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u))); crc_tab[i] = c; }
    crc_listo = 1;
}
uint32_t arc_crc32(uint32_t crc, const void *p, uint32_t n)
{
    crc_ini();
    const uint8_t *b = (const uint8_t *)p;
    crc = ~crc;
    while (n--) crc = crc_tab[(crc ^ *b++) & 0xFFu] ^ (crc >> 8);
    return ~crc;
}
static uint32_t crc_byte(uint32_t crc, uint8_t b) { return crc_tab[(crc ^ b) & 0xFFu] ^ (crc >> 8); }

/* ================================================================ formatos */
static const char *const fnombre[ARC_NFORMATOS] = { "desconocido", "ZIP", "TAR", "GZ", "TAR.GZ", "7Z", "RAR", "XZ", "BZ2", "ZST", "LZMA", "TAR.XZ", "TAR.BZ2", "TAR.ZST" };
const char *arc_formato_nombre(int f) { return (f >= 0 && f < ARC_NFORMATOS) ? fnombre[f] : fnombre[0]; }

static uint64_t octal(const uint8_t *p, uint32_t n, int *ok)
{
    if (n && (p[0] & 0x80u)) {                                 /* base 256 (GNU) */
        if (p[0] != 0x80u) { *ok = 0; return 0; }
        uint64_t v = 0;
        for (uint32_t i = 1; i < n; i++) { if (v >> 55) { *ok = 0; return 0; } v = (v << 8) | p[i]; }
        return v;
    }
    uint32_t i = 0; uint64_t v = 0;
    while (i < n && p[i] == ' ') i++;
    for (; i < n && p[i] >= '0' && p[i] <= '7'; i++) { if (v >> 60) { *ok = 0; return 0; } v = v * 8 + (uint64_t)(p[i] - '0'); }
    for (; i < n; i++) if (p[i] != ' ' && p[i] != 0) { *ok = 0; return 0; }
    return v;
}
static int tar_suma_ok(const uint8_t *b)
{
    int ok = 1;
    uint64_t dicha = octal(b + 148, 8, &ok);
    if (!ok) return 0;
    uint32_t su = 0; int32_t ss = 0;
    for (int i = 0; i < 512; i++) { uint8_t c = (i >= 148 && i < 156) ? (uint8_t)' ' : b[i]; su += c; ss += (int8_t)c; }
    return dicha == su || (int64_t)dicha == (int64_t)ss;
}
int arc_es_tar(const uint8_t *b, uint32_t n)
{
    if (n < 512) return 0;
    if (igual(b + 257, "ustar", 5)) return tar_suma_ok(b);
    /* tar antiguo (v7): nombre presente, suma bien, campos numericos en octal */
    if (!b[0]) return 0;
    int ok = 1;
    (void)octal(b + 124, 12, &ok);
    return ok && tar_suma_ok(b);
}
int arc_formato_de_nombre(const char *nombre)
{
    if (!nombre) return ARC_DESCONOCIDO;
    if (termina(nombre, ".zip")) return ARC_ZIP;
    if (termina(nombre, ".tar.gz") || termina(nombre, ".tgz")) return ARC_TGZ;
    if (termina(nombre, ".tar")) return ARC_TAR;
    if (termina(nombre, ".gz")) return ARC_GZ;
    if (termina(nombre, ".7z")) return ARC_7Z;
    if (termina(nombre, ".rar")) return ARC_RAR;
    if (termina(nombre, ".tar.xz") || termina(nombre, ".txz")) return ARC_TXZ;
    if (termina(nombre, ".tar.bz2") || termina(nombre, ".tbz2") || termina(nombre, ".tbz")) return ARC_TBZ2;
    if (termina(nombre, ".tar.zst") || termina(nombre, ".tzst")) return ARC_TZST;
    if (termina(nombre, ".xz")) return ARC_XZ;
    if (termina(nombre, ".bz2")) return ARC_BZ2;
    if (termina(nombre, ".zst")) return ARC_ZST;
    if (termina(nombre, ".lzma") || termina(nombre, ".tlz")) return ARC_LZMA;
    return ARC_DESCONOCIDO;
}
int arc_formato(const uint8_t *c, uint32_t n, const char *nombre)
{
    if (n >= 4 && c[0] == 'P' && c[1] == 'K' && ((c[2] == 3 && c[3] == 4) || (c[2] == 5 && c[3] == 6) || (c[2] == 7 && c[3] == 8))) return ARC_ZIP;
    if (n >= 3 && c[0] == 0x1F && c[1] == 0x8B && c[2] == 8) {
        int f = arc_formato_de_nombre(nombre);
        return f == ARC_TGZ ? ARC_TGZ : ARC_GZ;
    }
    if (n >= 6 && igual(c, "7z\xBC\xAF\x27\x1C", 6)) return ARC_7Z;
    if (n >= 6 && igual(c, "Rar!\x1A\x07", 6)) return ARC_RAR;
    if (n >= 6 && igual(c, "\xFD" "7zXZ\x00", 6)) return arc_formato_de_nombre(nombre) == ARC_TXZ ? ARC_TXZ : ARC_XZ;
    if (n >= 4 && c[0] == 'B' && c[1] == 'Z' && c[2] == 'h' && c[3] >= '1' && c[3] <= '9') return arc_formato_de_nombre(nombre) == ARC_TBZ2 ? ARC_TBZ2 : ARC_BZ2;
    if (n >= 4 && c[0] == 0x28 && c[1] == 0xB5 && c[2] == 0x2F && c[3] == 0xFD) return arc_formato_de_nombre(nombre) == ARC_TZST ? ARC_TZST : ARC_ZST;
    if (n >= 13 && c[0] < 225 && arc_formato_de_nombre(nombre) == ARC_LZMA) return ARC_LZMA;   /* .lzma no tiene firma: el nombre y las propiedades */
    if (arc_es_tar(c, n)) return ARC_TAR;
    int f = arc_formato_de_nombre(nombre);
    if (f == ARC_ZIP) return ARC_ZIP;       /* ZIP autoextraible: el directorio central esta al final */
    return ARC_DESCONOCIDO;
}

/* ================================================================ lista */
void arc_lista_ini(struct arc_lista *l, int formato) { zero(l, sizeof *l); l->formato = formato; }
void arc_lista_libera(struct arc_lista *l)
{
    if (l->e) arc_free(l->e);
    if (l->nombres) arc_free(l->nombres);
    int f = l->formato; zero(l, sizeof *l); l->formato = f;
}
int arc_lista_pon(struct arc_lista *l, const struct arc_ent *e, const char *nombre, uint32_t nlen)
{
    if (l->n >= ARC_MAX_ENTRADAS) return ARC_E_LIMITE;
    if (nlen > ARC_MAX_NOMBRE) nlen = ARC_MAX_NOMBRE;
    if (l->n == l->cap) {
        uint32_t nc = l->cap ? l->cap * 2 : 64;
        struct arc_ent *ne = (struct arc_ent *)arc_alloc(nc * (uint32_t)sizeof *ne);
        if (!ne) return ARC_E_MEMORIA;
        if (l->e) { cpy(ne, l->e, l->n * (uint32_t)sizeof *ne); arc_free(l->e); }
        l->e = ne; l->cap = nc;
    }
    if (l->nn + nlen + 1 > l->ncap) {
        uint32_t nc = l->ncap ? l->ncap : 4096;
        while (l->nn + nlen + 1 > nc) nc *= 2;
        char *nn = (char *)arc_alloc(nc);
        if (!nn) return ARC_E_MEMORIA;
        if (l->nombres) { cpy(nn, l->nombres, l->nn); arc_free(l->nombres); }
        l->nombres = nn; l->ncap = nc;
    }
    struct arc_ent *d = &l->e[l->n++];
    *d = *e;
    d->nombre = l->nn; d->nlen = (uint16_t)nlen;
    cpy(l->nombres + l->nn, nombre, nlen); l->nombres[l->nn + nlen] = 0;
    for (uint32_t i = 0; i < nlen; i++) if (l->nombres[l->nn + i] == '\\') l->nombres[l->nn + i] = '/';
    l->nn += nlen + 1;
    l->total_tam += e->tam; l->total_comp += e->comp;
    if (e->cifrado) l->cifradas++;
    return ARC_OK;
}

/* ================================================================ nombres */
int arc_utf8_valido(const uint8_t *s, uint32_t n)
{
    uint32_t i = 0;
    while (i < n) {
        uint8_t c = s[i];
        if (c < 0x80) { i++; continue; }
        uint32_t k = (c >= 0xC2 && c <= 0xDF) ? 1 : (c >= 0xE0 && c <= 0xEF) ? 2 : (c >= 0xF0 && c <= 0xF4) ? 3 : 0;
        if (!k || i + k >= n) return 0;
        for (uint32_t j = 1; j <= k; j++) if ((s[i + j] & 0xC0u) != 0x80u) return 0;
        if (c == 0xE0 && s[i + 1] < 0xA0) return 0;
        if (c == 0xED && s[i + 1] > 0x9F) return 0;
        if (c == 0xF0 && s[i + 1] < 0x90) return 0;
        if (c == 0xF4 && s[i + 1] > 0x8F) return 0;
        i += k + 1;
    }
    return 1;
}
static const uint16_t cp437[128] = {
    0x00C7,0x00FC,0x00E9,0x00E2,0x00E4,0x00E0,0x00E5,0x00E7,0x00EA,0x00EB,0x00E8,0x00EF,0x00EE,0x00EC,0x00C4,0x00C5,
    0x00C9,0x00E6,0x00C6,0x00F4,0x00F6,0x00F2,0x00FB,0x00F9,0x00FF,0x00D6,0x00DC,0x00A2,0x00A3,0x00A5,0x20A7,0x0192,
    0x00E1,0x00ED,0x00F3,0x00FA,0x00F1,0x00D1,0x00AA,0x00BA,0x00BF,0x2310,0x00AC,0x00BD,0x00BC,0x00A1,0x00AB,0x00BB,
    0x2591,0x2592,0x2593,0x2502,0x2524,0x2561,0x2562,0x2556,0x2555,0x2563,0x2551,0x2557,0x255D,0x255C,0x255B,0x2510,
    0x2514,0x2534,0x252C,0x251C,0x2500,0x253C,0x255E,0x255F,0x255A,0x2554,0x2569,0x2566,0x2560,0x2550,0x256C,0x2567,
    0x2568,0x2564,0x2565,0x2559,0x2558,0x2552,0x2553,0x256B,0x256A,0x2518,0x250C,0x2588,0x2584,0x258C,0x2590,0x2580,
    0x03B1,0x00DF,0x0393,0x03C0,0x03A3,0x03C3,0x00B5,0x03C4,0x03A6,0x0398,0x03A9,0x03B4,0x221E,0x03C6,0x03B5,0x2229,
    0x2261,0x00B1,0x2265,0x2264,0x2320,0x2321,0x00F7,0x2248,0x00B0,0x2219,0x00B7,0x221A,0x207F,0x00B2,0x25A0,0x00A0 };
uint32_t arc_cp437_a_utf8(const uint8_t *s, uint32_t n, char *out, uint32_t cap)
{
    uint32_t o = 0;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t u = s[i] < 0x80 ? s[i] : cp437[s[i] - 0x80];
        uint8_t b[3]; uint32_t k;
        if (u < 0x80) { b[0] = (uint8_t)u; k = 1; }
        else if (u < 0x800) { b[0] = (uint8_t)(0xC0 | (u >> 6)); b[1] = (uint8_t)(0x80 | (u & 63)); k = 2; }
        else { b[0] = (uint8_t)(0xE0 | (u >> 12)); b[1] = (uint8_t)(0x80 | ((u >> 6) & 63)); b[2] = (uint8_t)(0x80 | (u & 63)); k = 3; }
        if (o + k + 1 > cap) break;
        cpy(out + o, b, k); o += k;
    }
    if (cap) out[o < cap ? o : cap - 1] = 0;
    return o;
}

uint32_t arc_ruta_segura(const char *nombre, char *out, uint32_t cap)
{
    uint32_t o = 0, i = 0;
    if (!cap) return 0;
    out[0] = 0;
    int primero = 1;
    while (nombre[i]) {
        while (nombre[i] == '/' || nombre[i] == '\\') i++;
        uint32_t a = i;
        while (nombre[i] && nombre[i] != '/' && nombre[i] != '\\') i++;
        uint32_t n = i - a;
        if (!n) continue;
        const char *c = nombre + a;
        if (n == 1 && c[0] == '.') continue;
        if (n == 2 && c[0] == '.' && c[1] == '.') continue;
        if (primero && n == 2 && c[1] == ':' && ((c[0] >= 'A' && c[0] <= 'Z') || (c[0] >= 'a' && c[0] <= 'z'))) continue;
        primero = 0;
        /* sin espacios ni puntos al final (Windows no los admite) */
        while (n && (c[n - 1] == ' ' || c[n - 1] == '.')) n--;
        if (n > 255) { n = 255; while (n && ((uint8_t)c[n] & 0xC0u) == 0x80u) n--; }
        uint32_t need = (o ? 1 : 0) + (n ? n : 1);
        if (o + need + 1 > cap) { out[0] = 0; return 0; }
        if (o) out[o++] = '/';
        if (!n) { out[o++] = '_'; continue; }
        for (uint32_t k = 0; k < n; k++) {
            uint8_t ch = (uint8_t)c[k];
            if (ch < 0x20 || ch == 0x7F || ch == '"' || ch == '*' || ch == ':' || ch == '<' || ch == '>' || ch == '?' || ch == '|') ch = '_';
            out[o++] = (char)ch;
        }
    }
    out[o] = 0;
    return o;
}

static const char *const ya_comp[] = { ".zip", ".gz", ".tgz", ".bz2", ".xz", ".7z", ".rar", ".zst", ".jpg", ".jpeg", ".png", ".gif", ".webp",
    ".mp3", ".mp4", ".m4a", ".ogg", ".opus", ".flac", ".mkv", ".webm", ".avi", ".mov", ".docx", ".xlsx", ".pptx", ".odt", ".ods", ".odp",
    ".epub", ".jar", ".apk", ".gguf", ".zim", ".pdf", 0 };
int arc_ya_comprimido(const char *nombre)
{
    for (int i = 0; ya_comp[i]; i++) if (termina(nombre, ya_comp[i])) return 1;
    return 0;
}

/* ================================================================ fechas */
static int bisiesto(uint32_t y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }
static const uint8_t dias_mes[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
uint32_t arc_dos_de_unix(uint64_t t)
{
    if (t < 315532800ull) t = 315532800ull;                    /* 1980-01-01 */
    if (t > 4354819199ull) t = 4354819199ull;                  /* 2107-12-31 */
    uint32_t dias = (uint32_t)(t / 86400u), s = (uint32_t)(t % 86400u);
    uint32_t y = 1970;
    for (;;) { uint32_t dy = bisiesto(y) ? 366u : 365u; if (dias < dy) break; dias -= dy; y++; }
    uint32_t m = 0;
    for (;;) { uint32_t dm = dias_mes[m] + (m == 1 && bisiesto(y) ? 1u : 0u); if (dias < dm) break; dias -= dm; m++; }
    return ((y - 1980) << 25) | ((m + 1) << 21) | ((dias + 1) << 16) | ((s / 3600) << 11) | (((s / 60) % 60) << 5) | ((s % 60) / 2);
}
uint64_t arc_unix_de_dos(uint32_t dos)
{
    uint32_t y = 1980 + (dos >> 25), m = (dos >> 21) & 15, d = (dos >> 16) & 31, h = (dos >> 11) & 31, mi = (dos >> 5) & 63, s = (dos & 31) * 2;
    if (m < 1 || m > 12) m = 1;
    if (d < 1) d = 1;
    uint64_t dias = 0;
    for (uint32_t a = 1970; a < y; a++) dias += bisiesto(a) ? 366u : 365u;
    for (uint32_t k = 0; k + 1 < m; k++) dias += dias_mes[k] + (k == 1 && bisiesto(y) ? 1u : 0u);
    dias += d - 1;
    return dias * 86400u + h * 3600u + mi * 60u + s;
}

/* ================================================================ ZIP: leer */
#define ZIP_LOCAL   0x04034b50u
#define ZIP_CENTRAL 0x02014b50u
#define ZIP_FIN     0x06054b50u
#define ZIP_FIN64   0x06064b50u
#define ZIP_LOC64   0x07064b50u
#define ZIP_CD_MAX  (256u * 1024u * 1024u)

static int lee_ex(arc_lee_fn f, void *ctx, uint64_t tam, uint64_t off, void *b, uint32_t n)
{
    if (off > tam || n > tam - off) return ARC_E_FORMATO;
    return f(ctx, off, b, n) == (int)n ? ARC_OK : ARC_E_LEER;
}

int arc_zip_lista(struct arc_lista *l, arc_lee_fn f, void *ctx, uint64_t tam)
{
    if (tam < 22) return ARC_E_FORMATO;
    uint32_t cola = tam > 65557u ? 65557u : (uint32_t)tam;
    uint8_t *t = (uint8_t *)arc_alloc(cola);
    if (!t) return ARC_E_MEMORIA;
    int r = lee_ex(f, ctx, tam, tam - cola, t, cola);
    if (r) { arc_free(t); return r; }
    int64_t fin = -1;
    for (uint32_t i = cola - 22 + 1; i-- > 0; ) {
        if (r32(t + i) != ZIP_FIN) continue;
        if (i + 22u + r16(t + i + 20) <= cola) { fin = i; break; }
    }
    if (fin < 0) { arc_free(t); return ARC_E_FORMATO; }
    uint64_t pos_fin = tam - cola + (uint64_t)fin;
    uint64_t nent = r16(t + fin + 10), cdtam = r32(t + fin + 12), cdoff = r32(t + fin + 16);
    uint64_t pos_cd_fin = pos_fin;                             /* el directorio central acaba aqui */
    if (fin >= 20 && r32(t + fin - 20) == ZIP_LOC64) {
        uint64_t off64 = r64(t + fin - 20 + 8);
        uint8_t z[56];
        if (lee_ex(f, ctx, tam, off64, z, 56) == ARC_OK && r32(z) == ZIP_FIN64) {
            nent = r64(z + 32); cdtam = r64(z + 40); cdoff = r64(z + 48);
            pos_cd_fin = off64;
        }
    }
    arc_free(t);
    if (cdtam > ZIP_CD_MAX || nent > ARC_MAX_ENTRADAS || cdtam > pos_cd_fin) return ARC_E_FORMATO;
    /* ZIP con algo delante (autoextraible): el directorio esta justo antes del final; todos los desplazamientos se corren */
    uint64_t real = pos_cd_fin - cdtam;
    uint64_t delta = real >= cdoff ? real - cdoff : 0;
    if (real < cdoff) return ARC_E_FORMATO;
    if (!cdtam) return nent ? ARC_E_FORMATO : ARC_OK;
    uint8_t *cd = (uint8_t *)arc_alloc((uint32_t)cdtam);
    if (!cd) return ARC_E_MEMORIA;
    r = lee_ex(f, ctx, tam, real, cd, (uint32_t)cdtam);
    if (r) { arc_free(cd); return r; }
    uint32_t p = 0;
    char *nb = (char *)arc_alloc(ARC_MAX_NOMBRE * 3 + 4);
    if (!nb) { arc_free(cd); return ARC_E_MEMORIA; }
    r = ARC_OK;
    for (uint64_t k = 0; k < nent || (nent == 0xFFFFu && p + 46 <= cdtam); k++) {
        if (p + 46 > cdtam) { if (k < nent) r = ARC_E_FORMATO; break; }
        const uint8_t *h = cd + p;
        if (r32(h) != ZIP_CENTRAL) { if (k < nent) r = ARC_E_FORMATO; break; }
        uint32_t hecho = r16(h + 4), flags = r16(h + 8), met = r16(h + 10), hora = r16(h + 12), fecha = r16(h + 14);
        uint32_t crc = r32(h + 16), comp = r32(h + 20), tamu = r32(h + 24), nl = r16(h + 28), xl = r16(h + 30), cl = r16(h + 32);
        uint32_t ext = r32(h + 38), off = r32(h + 42);
        if (p + 46u + nl + xl + cl > cdtam) { r = ARC_E_FORMATO; break; }
        struct arc_ent e; zero(&e, sizeof e);
        e.flags = (uint16_t)flags; e.metodo = (uint16_t)met; e.crc = crc; e.fecha = (fecha << 16) | hora;
        e.tam = tamu; e.comp = comp; e.off = off;
        const uint8_t *nm = h + 46, *x = h + 46 + nl;
        const uint8_t *nom_u = 0; uint32_t nom_ul = 0;
        for (uint32_t q = 0; q + 4 <= xl; ) {
            uint32_t id = r16(x + q), sz = r16(x + q + 2);
            if (q + 4 + sz > xl) break;
            const uint8_t *d = x + q + 4;
            if (id == 0x0001) {                                   /* ZIP64: solo los campos que valen 0xFFFFFFFF, en orden */
                uint32_t z = 0;
                if (tamu == 0xFFFFFFFFu && z + 8 <= sz) { e.tam = r64(d + z); z += 8; }
                if (comp == 0xFFFFFFFFu && z + 8 <= sz) { e.comp = r64(d + z); z += 8; }
                if (off == 0xFFFFFFFFu && z + 8 <= sz) { e.off = r64(d + z); z += 8; }
            } else if (id == 0x9901 && sz >= 7 && d[2] == 'A' && d[3] == 'E') {
                e.aes_ver = (uint8_t)r16(d); e.aes_fuerza = d[4]; e.metodo = (uint16_t)r16(d + 5);
                e.cifrado = ARC_C_AES;
            } else if (id == 0x7075 && sz >= 5 && d[0] == 1) {     /* Info-ZIP: el nombre en UTF-8 */
                if (r32(d + 1) == arc_crc32(0, nm, nl)) { nom_u = d + 5; nom_ul = sz - 5; }
            }
            q += 4 + sz;
        }
        if ((flags & 1u) && !e.cifrado) e.cifrado = ARC_C_ZIPCRYPTO;
        if (e.cifrado == ARC_C_AES && (met != 99 || e.aes_fuerza < 1 || e.aes_fuerza > 3)) e.cifrado = ARC_C_ZIPCRYPTO, e.metodo = 0xFFFF;
        if (flags & 0x40u) e.metodo = 0xFFFF;                      /* cifrado fuerte de PKWARE: no */
        uint32_t hn;
        if (nom_u && arc_utf8_valido(nom_u, nom_ul)) { hn = nom_ul > ARC_MAX_NOMBRE ? ARC_MAX_NOMBRE : nom_ul; cpy(nb, nom_u, hn); }
        else if ((flags & 0x800u) || arc_utf8_valido(nm, nl)) { hn = nl > ARC_MAX_NOMBRE ? ARC_MAX_NOMBRE : nl; cpy(nb, nm, hn); }
        else hn = arc_cp437_a_utf8(nm, nl > ARC_MAX_NOMBRE ? ARC_MAX_NOMBRE : nl, nb, ARC_MAX_NOMBRE * 3 + 4);
        nb[hn] = 0;
        uint32_t sist = hecho >> 8;
        if (sist == 3) e.modo = ext >> 16;
        e.tipo = ARC_T_ARCHIVO;
        if ((hn && (nb[hn - 1] == '/' || nb[hn - 1] == '\\')) || (ext & 0x10u) || (sist == 3 && (e.modo & 0170000u) == 0040000u)) e.tipo = ARC_T_CARPETA;
        else if (sist == 3 && (e.modo & 0170000u) == 0120000u) e.tipo = ARC_T_ENLACE;
        e.off += delta;
        if (e.off >= tam || e.comp > tam) { r = ARC_E_FORMATO; break; }
        if (e.tipo == ARC_T_ARCHIVO && e.metodo != 0 && e.metodo != 8) l->raras++;
        r = arc_lista_pon(l, &e, nb, hn);
        if (r) break;
        p += 46u + nl + xl + cl;
    }
    arc_free(nb); arc_free(cd);
    return r;
}

int arc_zip_datos(arc_lee_fn f, void *ctx, uint64_t tam, const struct arc_ent *e, uint64_t *off)
{
    uint8_t h[30];
    int r = lee_ex(f, ctx, tam, e->off, h, 30);
    if (r) return r;
    if (r32(h) != ZIP_LOCAL) return ARC_E_FORMATO;
    uint64_t d = e->off + 30u + r16(h + 26) + r16(h + 28);
    if (d > tam || e->comp > tam - d) return ARC_E_CORTADO;
    *off = d;
    return ARC_OK;
}

/* ================================================================ flujo y TAR */
int arc_flujo_lee(struct arc_flujo *f, void *b, uint32_t n)
{
    int k = f->lee(f->ctx, (uint8_t *)b, n);
    if (k < 0) return ARC_E_LEER;
    f->pos += (uint32_t)k;
    return (uint32_t)k == n ? (int)n : ARC_E_CORTADO;
}
int arc_flujo_salta(struct arc_flujo *f, uint64_t n)
{
    if (!n) return ARC_OK;
    int r = f->salta(f->ctx, n);
    if (r < 0) return r == ARC_E_CORTADO ? r : ARC_E_LEER;
    f->pos += n;
    return ARC_OK;
}
uint64_t arc_tar_relleno(uint64_t tam) { return (512u - (tam & 511u)) & 511u; }

static int todo_ceros(const uint8_t *b, uint32_t n) { for (uint32_t i = 0; i < n; i++) if (b[i]) return 0; return 1; }
static uint32_t campo(const uint8_t *p, uint32_t n) { uint32_t k = 0; while (k < n && p[k]) k++; return k; }

/* lee el contenido de una cabecera especial (nombre largo, pax) de tam bytes (con su relleno); hasta cap bytes se guardan */
static int lee_especial(struct arc_flujo *f, uint64_t tam, char *dst, uint32_t cap, uint32_t *n)
{
    uint8_t blk[512];
    uint64_t quedan = tam + arc_tar_relleno(tam);
    uint32_t o = 0;
    while (quedan) {
        int r = arc_flujo_lee(f, blk, 512);
        if (r < 0) return r;
        uint32_t k = tam > 512 ? 512 : (uint32_t)tam;
        for (uint32_t i = 0; i < k && o + 1 < cap; i++) dst[o++] = (char)blk[i];
        tam -= k; quedan -= 512;
    }
    dst[o] = 0; *n = o;
    return ARC_OK;
}
static uint64_t dec(const char *s, uint32_t n, uint32_t *k)
{
    uint64_t v = 0; uint32_t i = 0;
    while (i < n && s[i] >= '0' && s[i] <= '9') { if (v > 100000000000000000ull) break; v = v * 10 + (uint64_t)(s[i] - '0'); i++; }
    *k = i; return v;
}

int arc_tar_siguiente(struct arc_flujo *f, struct arc_ent *e, char *nombre, uint32_t cap)
{
    uint8_t b[512];
    char *largo = 0; uint32_t largo_n = 0;
    int pax_tam = 0, pax_mtime = 0; uint64_t ptam = 0, pmtime = 0;
    char *pnom = 0; uint32_t pnom_n = 0;
    int r = 0, ceros = 0;
    for (int vueltas = 0; ; vueltas++) {
        if (vueltas > 16) { r = ARC_E_FORMATO; break; }
        int k = f->lee(f->ctx, b, 512);
        if (k == 0) { r = 0; break; }                              /* fin sin bloques de ceros: se acepta */
        if (k != 512) { r = k < 0 ? ARC_E_LEER : ARC_E_CORTADO; break; }
        f->pos += 512;
        if (todo_ceros(b, 512)) { if (++ceros >= 1) { r = 0; break; } continue; }
        if (!tar_suma_ok(b)) { r = ARC_E_FORMATO; break; }
        int ok = 1;
        uint64_t tam = octal(b + 124, 12, &ok);
        uint64_t mtime = octal(b + 136, 12, &ok);
        uint32_t modo = (uint32_t)octal(b + 100, 8, &ok);
        if (!ok) { r = ARC_E_FORMATO; break; }
        char t = (char)b[156];
        if (t == 'L' || t == 'x' || t == 'g' || t == 'K') {
            if (tam > (1u << 20)) { r = ARC_E_LIMITE; break; }
            char *buf = (char *)arc_alloc((uint32_t)tam + 1);
            if (!buf) { r = ARC_E_MEMORIA; break; }
            uint32_t n = 0;
            r = lee_especial(f, tam, buf, (uint32_t)tam + 1, &n);
            if (r) { arc_free(buf); break; }
            if (t == 'L') { if (largo) arc_free(largo); largo = buf; largo_n = campo((const uint8_t *)buf, n); continue; }
            if (t == 'x') {
                for (uint32_t q = 0; q < n; ) {                     /* "len clave=valor\n" */
                    uint32_t kk; uint64_t len = dec(buf + q, n - q, &kk);
                    if (!kk || len < 4 || len > n - q || buf[q + kk] != ' ') break;
                    const char *kv = buf + q + kk + 1; uint32_t kvn = (uint32_t)len - kk - 2;
                    uint32_t eq = 0; while (eq < kvn && kv[eq] != '=') eq++;
                    if (eq < kvn) {
                        const char *v = kv + eq + 1; uint32_t vn = kvn - eq - 1;
                        if (eq == 4 && igual(kv, "path", 4)) {
                            if (pnom) arc_free(pnom);
                            pnom = (char *)arc_alloc(vn + 1);
                            if (pnom) { cpy(pnom, v, vn); pnom[vn] = 0; pnom_n = vn; }
                        } else if (eq == 4 && igual(kv, "size", 4)) { uint32_t z; ptam = dec(v, vn, &z); pax_tam = z > 0; }
                        else if (eq == 5 && igual(kv, "mtime", 5)) { uint32_t z; pmtime = dec(v, vn, &z); pax_mtime = z > 0; }
                    }
                    q += (uint32_t)len;
                }
            }
            arc_free(buf);
            continue;
        }
        zero(e, sizeof *e);
        if (pax_tam) tam = ptam;
        if (pax_mtime) mtime = pmtime;
        e->tam = e->comp = tam; e->modo = modo; e->fecha = arc_dos_de_unix(mtime);
        e->tipo = (t == '0' || t == 0 || t == '7') ? ARC_T_ARCHIVO : t == '5' ? ARC_T_CARPETA : (t == '2' || t == '1') ? ARC_T_ENLACE : ARC_T_OTRO;
        /* como tarfile: solo los archivos normales (y los tipos desconocidos) llevan datos detras */
        if (t == '1' || t == '2' || t == '3' || t == '4' || t == '5' || t == '6') e->tam = e->comp = 0;
        uint32_t o = 0;
        if (pnom && pnom_n) { for (uint32_t i = 0; i < pnom_n && o + 1 < cap; i++) nombre[o++] = pnom[i]; }
        else if (largo && largo_n) { for (uint32_t i = 0; i < largo_n && o + 1 < cap; i++) nombre[o++] = largo[i]; }
        else {
            if (igual(b + 257, "ustar\0", 6) && b[345]) {          /* POSIX: prefijo/nombre */
                uint32_t pn = campo(b + 345, 155);
                for (uint32_t i = 0; i < pn && o + 1 < cap; i++) nombre[o++] = (char)b[345 + i];
                if (o + 1 < cap) nombre[o++] = '/';
            }
            uint32_t nn = campo(b, 100);
            for (uint32_t i = 0; i < nn && o + 1 < cap; i++) nombre[o++] = (char)b[i];
        }
        nombre[o] = 0;
        if (e->tipo == ARC_T_ARCHIVO && o && nombre[o - 1] == '/') e->tipo = ARC_T_CARPETA;
        e->off = f->pos;
        r = 1;
        break;
    }
    if (largo) arc_free(largo);
    if (pnom) arc_free(pnom);
    return r;
}

int arc_tar_lista(struct arc_lista *l, struct arc_flujo *f)
{
    char *nombre = (char *)arc_alloc(ARC_MAX_NOMBRE + 1);
    if (!nombre) return ARC_E_MEMORIA;
    int r;
    struct arc_ent e;
    while ((r = arc_tar_siguiente(f, &e, nombre, ARC_MAX_NOMBRE + 1)) == 1) {
        uint32_t n = slen(nombre);
        int vale = arc_utf8_valido((const uint8_t *)nombre, n);
        if (!vale) {
            char *u = (char *)arc_alloc(n * 3 + 1);
            if (!u) { r = ARC_E_MEMORIA; break; }
            uint32_t k = arc_cp437_a_utf8((const uint8_t *)nombre, n, u, n * 3 + 1);
            r = arc_lista_pon(l, &e, u, k);
            arc_free(u);
        } else r = arc_lista_pon(l, &e, nombre, n);
        if (r) break;
        uint64_t datos = e.tam;
        r = arc_flujo_salta(f, datos + arc_tar_relleno(datos));
        if (r) break;
    }
    arc_free(nombre);
    return r < 0 ? r : ARC_OK;
}

/* ================================================================ gzip */
int arc_gz_cabecera(const uint8_t *p, uint32_t n, char *nombre, uint32_t cap, uint32_t *mtime)
{
    if (nombre && cap) nombre[0] = 0;
    if (n < 10) {
        if ((n >= 1 && p[0] != 0x1F) || (n >= 2 && p[1] != 0x8B) || (n >= 3 && p[2] != 8)) return -1;
        return 0;
    }
    if (p[0] != 0x1F || p[1] != 0x8B || p[2] != 8) return -1;
    uint32_t fl = p[3];
    if (fl & 0xE0u) return -1;
    if (mtime) *mtime = r32(p + 4);
    uint32_t o = 10;
    if (fl & 4u) { if (o + 2 > n) return 0; uint32_t x = r16(p + o); o += 2; if (o + x > n) return 0; o += x; }
    if (fl & 8u) {
        uint32_t a = o;
        while (o < n && p[o]) o++;
        if (o >= n) return 0;
        if (nombre && cap) { uint32_t k = o - a; if (k >= cap) k = cap - 1; cpy(nombre, p + a, k); nombre[k] = 0; }
        o++;
    }
    if (fl & 16u) { while (o < n && p[o]) o++; if (o >= n) return 0; o++; }
    if (fl & 2u) { if (o + 2 > n) return 0; o += 2; }
    return (int)o;
}
int arc_gz_escribe_cabecera(uint8_t *out, uint32_t cap, const char *nombre, uint32_t mtime)
{
    uint32_t nl = nombre ? slen(nombre) : 0;
    if (cap < 10 + nl + 1) return -1;
    out[0] = 0x1F; out[1] = 0x8B; out[2] = 8; out[3] = (uint8_t)(nl ? 8 : 0);
    w32(out + 4, mtime); out[8] = 0; out[9] = 3;
    uint32_t o = 10;
    if (nl) { cpy(out + o, nombre, nl); o += nl; out[o++] = 0; }
    return (int)o;
}

/* ================================================================ TAR: escribir */
static void oct(uint8_t *p, uint32_t n, uint64_t v)
{
    /* n-1 cifras octales y un NUL; si no cabe, base 256 */
    uint64_t lim = 1; for (uint32_t i = 0; i < n - 1; i++) lim *= 8;
    if (v < lim) {
        p[n - 1] = 0;
        for (uint32_t i = n - 1; i-- > 0; ) { p[i] = (uint8_t)('0' + (v & 7u)); v >>= 3; }
        return;
    }
    p[0] = 0x80;
    for (uint32_t i = n; i-- > 1; ) { p[i] = (uint8_t)v; v >>= 8; }
}
static void tar_bloque(uint8_t *b, const char *nom, uint32_t nl, const char *prefijo, uint32_t pl, char tipo, uint64_t tam, uint64_t mtime, uint32_t modo)
{
    zero(b, 512);
    cpy(b, nom, nl > 100 ? 100 : nl);
    oct(b + 100, 8, modo & 07777u); oct(b + 108, 8, 0); oct(b + 116, 8, 0);
    oct(b + 124, 12, tam); oct(b + 136, 12, mtime);
    b[156] = (uint8_t)tipo;
    cpy(b + 257, "ustar\0" "00", 8);
    cpy(b + 265, "soma", 4); cpy(b + 297, "soma", 4);
    if (pl) cpy(b + 345, prefijo, pl > 155 ? 155 : pl);
    for (int i = 148; i < 156; i++) b[i] = ' ';
    uint32_t s = 0; for (int i = 0; i < 512; i++) s += b[i];
    oct(b + 148, 7, s); b[155] = ' ';
}
int arc_tar_cabecera(uint8_t *out, uint32_t cap, const char *nombre, int carpeta, uint64_t tam, uint64_t mtime, uint32_t modo)
{
    char nb[ARC_MAX_NOMBRE + 2];
    uint32_t nl = slen(nombre);
    if (nl == 0 || nl > ARC_MAX_NOMBRE) return ARC_E_LIMITE;
    cpy(nb, nombre, nl);
    if (carpeta && nb[nl - 1] != '/') nb[nl++] = '/';
    nb[nl] = 0;
    if (!modo) modo = carpeta ? 0755u : 0644u;
    char tipo = carpeta ? '5' : '0';
    if (carpeta) tam = 0;
    if (nl <= 100) { if (cap < 512) return ARC_E_LIMITE; tar_bloque(out, nb, nl, 0, 0, tipo, tam, mtime, modo); return 512; }
    /* prefijo/nombre (POSIX) si se puede partir por una barra */
    for (uint32_t i = nl; i-- > 0; ) {
        if (nb[i] != '/' || i == nl - 1) continue;
        if (i <= 155 && nl - i - 1 <= 100 && nl - i - 1 > 0) {
            if (cap < 512) return ARC_E_LIMITE;
            tar_bloque(out, nb + i + 1, nl - i - 1, nb, i, tipo, tam, mtime, modo);
            return 512;
        }
        if (i < nl - 101) break;
    }
    /* nombre largo GNU: una cabecera 'L' con el nombre entero detras */
    uint32_t datos = nl + 1, bloques = (datos + 511) / 512;
    uint32_t total = 512 + bloques * 512 + 512;
    if (cap < total) return ARC_E_LIMITE;
    tar_bloque(out, "././@LongLink", 13, 0, 0, 'L', datos, 0, 0644u);
    zero(out + 512, bloques * 512);
    cpy(out + 512, nb, nl);
    tar_bloque(out + 512 + bloques * 512, nb, 100, 0, 0, tipo, tam, mtime, modo);
    return (int)total;
}

/* ================================================================ AES (cifrar; con tablas) */
static const uint8_t aes_s[256] = {
    0x63, 0x7c, 0x77, 0x7b, 0xf2, 0x6b, 0x6f, 0xc5, 0x30, 0x01, 0x67, 0x2b, 0xfe, 0xd7, 0xab, 0x76,
    0xca, 0x82, 0xc9, 0x7d, 0xfa, 0x59, 0x47, 0xf0, 0xad, 0xd4, 0xa2, 0xaf, 0x9c, 0xa4, 0x72, 0xc0,
    0xb7, 0xfd, 0x93, 0x26, 0x36, 0x3f, 0xf7, 0xcc, 0x34, 0xa5, 0xe5, 0xf1, 0x71, 0xd8, 0x31, 0x15,
    0x04, 0xc7, 0x23, 0xc3, 0x18, 0x96, 0x05, 0x9a, 0x07, 0x12, 0x80, 0xe2, 0xeb, 0x27, 0xb2, 0x75,
    0x09, 0x83, 0x2c, 0x1a, 0x1b, 0x6e, 0x5a, 0xa0, 0x52, 0x3b, 0xd6, 0xb3, 0x29, 0xe3, 0x2f, 0x84,
    0x53, 0xd1, 0x00, 0xed, 0x20, 0xfc, 0xb1, 0x5b, 0x6a, 0xcb, 0xbe, 0x39, 0x4a, 0x4c, 0x58, 0xcf,
    0xd0, 0xef, 0xaa, 0xfb, 0x43, 0x4d, 0x33, 0x85, 0x45, 0xf9, 0x02, 0x7f, 0x50, 0x3c, 0x9f, 0xa8,
    0x51, 0xa3, 0x40, 0x8f, 0x92, 0x9d, 0x38, 0xf5, 0xbc, 0xb6, 0xda, 0x21, 0x10, 0xff, 0xf3, 0xd2,
    0xcd, 0x0c, 0x13, 0xec, 0x5f, 0x97, 0x44, 0x17, 0xc4, 0xa7, 0x7e, 0x3d, 0x64, 0x5d, 0x19, 0x73,
    0x60, 0x81, 0x4f, 0xdc, 0x22, 0x2a, 0x90, 0x88, 0x46, 0xee, 0xb8, 0x14, 0xde, 0x5e, 0x0b, 0xdb,
    0xe0, 0x32, 0x3a, 0x0a, 0x49, 0x06, 0x24, 0x5c, 0xc2, 0xd3, 0xac, 0x62, 0x91, 0x95, 0xe4, 0x79,
    0xe7, 0xc8, 0x37, 0x6d, 0x8d, 0xd5, 0x4e, 0xa9, 0x6c, 0x56, 0xf4, 0xea, 0x65, 0x7a, 0xae, 0x08,
    0xba, 0x78, 0x25, 0x2e, 0x1c, 0xa6, 0xb4, 0xc6, 0xe8, 0xdd, 0x74, 0x1f, 0x4b, 0xbd, 0x8b, 0x8a,
    0x70, 0x3e, 0xb5, 0x66, 0x48, 0x03, 0xf6, 0x0e, 0x61, 0x35, 0x57, 0xb9, 0x86, 0xc1, 0x1d, 0x9e,
    0xe1, 0xf8, 0x98, 0x11, 0x69, 0xd9, 0x8e, 0x94, 0x9b, 0x1e, 0x87, 0xe9, 0xce, 0x55, 0x28, 0xdf,
    0x8c, 0xa1, 0x89, 0x0d, 0xbf, 0xe6, 0x42, 0x68, 0x41, 0x99, 0x2d, 0x0f, 0xb0, 0x54, 0xbb, 0x16,
};
static const uint32_t aes_t[256] = {
    0xc66363a5u, 0xf87c7c84u, 0xee777799u, 0xf67b7b8du, 0xfff2f20du, 0xd66b6bbdu, 0xde6f6fb1u, 0x91c5c554u,
    0x60303050u, 0x02010103u, 0xce6767a9u, 0x562b2b7du, 0xe7fefe19u, 0xb5d7d762u, 0x4dababe6u, 0xec76769au,
    0x8fcaca45u, 0x1f82829du, 0x89c9c940u, 0xfa7d7d87u, 0xeffafa15u, 0xb25959ebu, 0x8e4747c9u, 0xfbf0f00bu,
    0x41adadecu, 0xb3d4d467u, 0x5fa2a2fdu, 0x45afafeau, 0x239c9cbfu, 0x53a4a4f7u, 0xe4727296u, 0x9bc0c05bu,
    0x75b7b7c2u, 0xe1fdfd1cu, 0x3d9393aeu, 0x4c26266au, 0x6c36365au, 0x7e3f3f41u, 0xf5f7f702u, 0x83cccc4fu,
    0x6834345cu, 0x51a5a5f4u, 0xd1e5e534u, 0xf9f1f108u, 0xe2717193u, 0xabd8d873u, 0x62313153u, 0x2a15153fu,
    0x0804040cu, 0x95c7c752u, 0x46232365u, 0x9dc3c35eu, 0x30181828u, 0x379696a1u, 0x0a05050fu, 0x2f9a9ab5u,
    0x0e070709u, 0x24121236u, 0x1b80809bu, 0xdfe2e23du, 0xcdebeb26u, 0x4e272769u, 0x7fb2b2cdu, 0xea75759fu,
    0x1209091bu, 0x1d83839eu, 0x582c2c74u, 0x341a1a2eu, 0x361b1b2du, 0xdc6e6eb2u, 0xb45a5aeeu, 0x5ba0a0fbu,
    0xa45252f6u, 0x763b3b4du, 0xb7d6d661u, 0x7db3b3ceu, 0x5229297bu, 0xdde3e33eu, 0x5e2f2f71u, 0x13848497u,
    0xa65353f5u, 0xb9d1d168u, 0x00000000u, 0xc1eded2cu, 0x40202060u, 0xe3fcfc1fu, 0x79b1b1c8u, 0xb65b5bedu,
    0xd46a6abeu, 0x8dcbcb46u, 0x67bebed9u, 0x7239394bu, 0x944a4adeu, 0x984c4cd4u, 0xb05858e8u, 0x85cfcf4au,
    0xbbd0d06bu, 0xc5efef2au, 0x4faaaae5u, 0xedfbfb16u, 0x864343c5u, 0x9a4d4dd7u, 0x66333355u, 0x11858594u,
    0x8a4545cfu, 0xe9f9f910u, 0x04020206u, 0xfe7f7f81u, 0xa05050f0u, 0x783c3c44u, 0x259f9fbau, 0x4ba8a8e3u,
    0xa25151f3u, 0x5da3a3feu, 0x804040c0u, 0x058f8f8au, 0x3f9292adu, 0x219d9dbcu, 0x70383848u, 0xf1f5f504u,
    0x63bcbcdfu, 0x77b6b6c1u, 0xafdada75u, 0x42212163u, 0x20101030u, 0xe5ffff1au, 0xfdf3f30eu, 0xbfd2d26du,
    0x81cdcd4cu, 0x180c0c14u, 0x26131335u, 0xc3ecec2fu, 0xbe5f5fe1u, 0x359797a2u, 0x884444ccu, 0x2e171739u,
    0x93c4c457u, 0x55a7a7f2u, 0xfc7e7e82u, 0x7a3d3d47u, 0xc86464acu, 0xba5d5de7u, 0x3219192bu, 0xe6737395u,
    0xc06060a0u, 0x19818198u, 0x9e4f4fd1u, 0xa3dcdc7fu, 0x44222266u, 0x542a2a7eu, 0x3b9090abu, 0x0b888883u,
    0x8c4646cau, 0xc7eeee29u, 0x6bb8b8d3u, 0x2814143cu, 0xa7dede79u, 0xbc5e5ee2u, 0x160b0b1du, 0xaddbdb76u,
    0xdbe0e03bu, 0x64323256u, 0x743a3a4eu, 0x140a0a1eu, 0x924949dbu, 0x0c06060au, 0x4824246cu, 0xb85c5ce4u,
    0x9fc2c25du, 0xbdd3d36eu, 0x43acacefu, 0xc46262a6u, 0x399191a8u, 0x319595a4u, 0xd3e4e437u, 0xf279798bu,
    0xd5e7e732u, 0x8bc8c843u, 0x6e373759u, 0xda6d6db7u, 0x018d8d8cu, 0xb1d5d564u, 0x9c4e4ed2u, 0x49a9a9e0u,
    0xd86c6cb4u, 0xac5656fau, 0xf3f4f407u, 0xcfeaea25u, 0xca6565afu, 0xf47a7a8eu, 0x47aeaee9u, 0x10080818u,
    0x6fbabad5u, 0xf0787888u, 0x4a25256fu, 0x5c2e2e72u, 0x381c1c24u, 0x57a6a6f1u, 0x73b4b4c7u, 0x97c6c651u,
    0xcbe8e823u, 0xa1dddd7cu, 0xe874749cu, 0x3e1f1f21u, 0x964b4bddu, 0x61bdbddcu, 0x0d8b8b86u, 0x0f8a8a85u,
    0xe0707090u, 0x7c3e3e42u, 0x71b5b5c4u, 0xcc6666aau, 0x904848d8u, 0x06030305u, 0xf7f6f601u, 0x1c0e0e12u,
    0xc26161a3u, 0x6a35355fu, 0xae5757f9u, 0x69b9b9d0u, 0x17868691u, 0x99c1c158u, 0x3a1d1d27u, 0x279e9eb9u,
    0xd9e1e138u, 0xebf8f813u, 0x2b9898b3u, 0x22111133u, 0xd26969bbu, 0xa9d9d970u, 0x078e8e89u, 0x339494a7u,
    0x2d9b9bb6u, 0x3c1e1e22u, 0x15878792u, 0xc9e9e920u, 0x87cece49u, 0xaa5555ffu, 0x50282878u, 0xa5dfdf7au,
    0x038c8c8fu, 0x59a1a1f8u, 0x09898980u, 0x1a0d0d17u, 0x65bfbfdau, 0xd7e6e631u, 0x844242c6u, 0xd06868b8u,
    0x824141c3u, 0x299999b0u, 0x5a2d2d77u, 0x1e0f0f11u, 0x7bb0b0cbu, 0xa85454fcu, 0x6dbbbbd6u, 0x2c16163au,
};
uint8_t arc_aes_caja(uint8_t x) { return aes_s[x]; }   /* SOMA_461_FORMATOS: para descifrar (arc_util.c) */
static uint32_t ror8(uint32_t w) { return (w >> 8) | (w << 24); }
void arc_aes_ini(struct arc_aes *a, const uint8_t *clave, uint32_t bytes)
{
    uint32_t nk = bytes / 4, nr = nk + 6, w[60];
    static const uint8_t rcon[10] = { 1, 2, 4, 8, 16, 32, 64, 128, 27, 54 };
    for (uint32_t i = 0; i < nk; i++) w[i] = ((uint32_t)clave[4 * i] << 24) | ((uint32_t)clave[4 * i + 1] << 16) | ((uint32_t)clave[4 * i + 2] << 8) | clave[4 * i + 3];
    for (uint32_t i = nk; i < 4 * (nr + 1); i++) {
        uint32_t t = w[i - 1];
        if (i % nk == 0) {
            t = (t << 8) | (t >> 24);
            t = ((uint32_t)aes_s[t >> 24] << 24) | ((uint32_t)aes_s[(t >> 16) & 255] << 16) | ((uint32_t)aes_s[(t >> 8) & 255] << 8) | aes_s[t & 255];
            t ^= (uint32_t)rcon[i / nk - 1] << 24;
        } else if (nk > 6 && i % nk == 4) {
            t = ((uint32_t)aes_s[t >> 24] << 24) | ((uint32_t)aes_s[(t >> 16) & 255] << 16) | ((uint32_t)aes_s[(t >> 8) & 255] << 8) | aes_s[t & 255];
        }
        w[i] = w[i - nk] ^ t;
    }
    a->nr = nr;
    for (uint32_t i = 0; i < 4 * (nr + 1); i++) { a->rk[4 * i] = (uint8_t)(w[i] >> 24); a->rk[4 * i + 1] = (uint8_t)(w[i] >> 16); a->rk[4 * i + 2] = (uint8_t)(w[i] >> 8); a->rk[4 * i + 3] = (uint8_t)w[i]; }
}
static uint32_t be32(const uint8_t *p) { return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3]; }
static void pbe32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
void arc_aes_bloque(const struct arc_aes *a, const uint8_t in[16], uint8_t out[16])
{
    const uint8_t *rk = a->rk;
    uint32_t s0 = be32(in) ^ be32(rk), s1 = be32(in + 4) ^ be32(rk + 4), s2 = be32(in + 8) ^ be32(rk + 8), s3 = be32(in + 12) ^ be32(rk + 12);
    for (uint32_t r = 1; r < a->nr; r++) {
        rk += 16;
        uint32_t t0 = aes_t[s0 >> 24] ^ ror8(aes_t[(s1 >> 16) & 255]) ^ ror8(ror8(aes_t[(s2 >> 8) & 255])) ^ ror8(ror8(ror8(aes_t[s3 & 255]))) ^ be32(rk);
        uint32_t t1 = aes_t[s1 >> 24] ^ ror8(aes_t[(s2 >> 16) & 255]) ^ ror8(ror8(aes_t[(s3 >> 8) & 255])) ^ ror8(ror8(ror8(aes_t[s0 & 255]))) ^ be32(rk + 4);
        uint32_t t2 = aes_t[s2 >> 24] ^ ror8(aes_t[(s3 >> 16) & 255]) ^ ror8(ror8(aes_t[(s0 >> 8) & 255])) ^ ror8(ror8(ror8(aes_t[s1 & 255]))) ^ be32(rk + 8);
        uint32_t t3 = aes_t[s3 >> 24] ^ ror8(aes_t[(s0 >> 16) & 255]) ^ ror8(ror8(aes_t[(s1 >> 8) & 255])) ^ ror8(ror8(ror8(aes_t[s2 & 255]))) ^ be32(rk + 12);
        s0 = t0; s1 = t1; s2 = t2; s3 = t3;
    }
    rk += 16;
    uint32_t s[4] = { s0, s1, s2, s3 };
    for (int c = 0; c < 4; c++) {
        uint32_t v = ((uint32_t)aes_s[s[c] >> 24] << 24) | ((uint32_t)aes_s[(s[(c + 1) & 3] >> 16) & 255] << 16) |
                     ((uint32_t)aes_s[(s[(c + 2) & 3] >> 8) & 255] << 8) | aes_s[s[(c + 3) & 3] & 255];
        pbe32(out + 4 * c, v ^ be32(rk + 4 * c));
    }
}

/* ================================================================ ZipCrypto y AES de WinZip */
static void zc_pon(struct arc_cifra *c, uint8_t b)
{
    c->k0 = crc_byte(c->k0, b);
    c->k1 = (c->k1 + (c->k0 & 0xFFu)) * 134775813u + 1u;
    c->k2 = crc_byte(c->k2, (uint8_t)(c->k1 >> 24));
}
static uint8_t zc_byte(const struct arc_cifra *c) { uint32_t t = (c->k2 | 2u) & 0xFFFFu; return (uint8_t)((t * (t ^ 1u)) >> 8); }
int arc_zc_ini(struct arc_cifra *c, const char *clave, const uint8_t cab[12], uint8_t check)
{
    crc_ini();
    zero(c, sizeof *c);
    c->tipo = ARC_C_ZIPCRYPTO;
    c->k0 = 0x12345678u; c->k1 = 0x23456789u; c->k2 = 0x34567890u;
    for (const char *p = clave; *p; p++) zc_pon(c, (uint8_t)*p);
    uint8_t h[12]; cpy(h, cab, 12);
    arc_descifra(c, h, 12);
    return h[11] == check ? 0 : ARC_E_CLAVE;
}
uint32_t arc_aes_sal_len(int fuerza) { return fuerza == 1 ? 8u : fuerza == 2 ? 12u : 16u; }
static void hmac_ini(struct arc_cifra *c, const uint8_t *k, uint32_t kn)
{
    uint8_t ip[64];
    for (int i = 0; i < 64; i++) { uint8_t b = (uint32_t)i < kn ? k[i] : 0; ip[i] = (uint8_t)(b ^ 0x36u); c->hopad[i] = (uint8_t)(b ^ 0x5Cu); }
    sha1_init(&c->hin); sha1_update(&c->hin, ip, 64);
}
static int aes_deriva(struct arc_cifra *c, const char *clave, int fuerza, const uint8_t *sal, uint8_t verif[2])
{
    uint32_t kl = fuerza == 1 ? 16u : fuerza == 2 ? 24u : 32u;
    uint8_t k[66];
    pbkdf2_sha1(clave, slen(clave), sal, arc_aes_sal_len(fuerza), 1000, k, 2 * kl + 2);
    zero(c, sizeof *c);
    c->tipo = ARC_C_AES;
    arc_aes_ini(&c->aes, k, kl);
    hmac_ini(c, k + kl, kl);
    verif[0] = k[2 * kl]; verif[1] = k[2 * kl + 1];
    c->ksn = 16;
    return 0;
}
int arc_aes_zip_ini(struct arc_cifra *c, const char *clave, int fuerza, const uint8_t *sal, const uint8_t verif[2])
{
    if (fuerza < 1 || fuerza > 3) return ARC_E_METODO;
    uint8_t v[2];
    aes_deriva(c, clave, fuerza, sal, v);
    return (v[0] == verif[0] && v[1] == verif[1]) ? 0 : ARC_E_CLAVE;
}
int arc_aes_zip_nuevo(struct arc_cifra *c, const char *clave, const uint8_t sal[16], uint8_t verif[2])
{
    return aes_deriva(c, clave, 3, sal, verif);
}
static void ctr_xor(struct arc_cifra *c, uint8_t *p, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) {
        if (c->ksn == 16) {
            for (int j = 0; j < 16; j++) if (++c->ctr[j]) break;   /* contador little-endian; el primero vale 1 */
            arc_aes_bloque(&c->aes, c->ctr, c->ks);
            c->ksn = 0;
        }
        p[i] ^= c->ks[c->ksn++];
    }
}
void arc_descifra(struct arc_cifra *c, uint8_t *p, uint32_t n)
{
    if (c->tipo == ARC_C_ZIPCRYPTO) {
        for (uint32_t i = 0; i < n; i++) { uint8_t b = (uint8_t)(p[i] ^ zc_byte(c)); zc_pon(c, b); p[i] = b; }
    } else if (c->tipo == ARC_C_AES) {
        sha1_update(&c->hin, p, n);
        ctr_xor(c, p, n);
    }
}
void arc_cifra_aes(struct arc_cifra *c, uint8_t *p, uint32_t n)
{
    ctr_xor(c, p, n);
    sha1_update(&c->hin, p, n);
}
void arc_aes_zip_mac(struct arc_cifra *c, uint8_t mac[10])
{
    uint8_t in[20], out[20];
    sha1_final(&c->hin, in);
    struct sha1_ctx o; sha1_init(&o); sha1_update(&o, c->hopad, 64); sha1_update(&o, in, 20); sha1_final(&o, out);
    cpy(mac, out, 10);
}
int arc_aes_zip_mac_ok(struct arc_cifra *c, const uint8_t mac[10])
{
    uint8_t m[10]; arc_aes_zip_mac(c, m);
    uint8_t d = 0; for (int i = 0; i < 10; i++) d |= (uint8_t)(m[i] ^ mac[i]);
    return d == 0;
}

/* ================================================================ ZIP: escribir */
void arc_zipw_ini(struct arc_zipw *w, arc_escribe_fn esc, void *ctx) { zero(w, sizeof *w); w->esc = esc; w->ctx = ctx; }
void arc_zipw_libera(struct arc_zipw *w)
{
    for (uint32_t i = 0; i < w->n; i++) if (w->e[i].nombre) arc_free(w->e[i].nombre);
    if (w->e) arc_free(w->e);
    w->e = 0; w->n = w->cap = 0;
}
static int esc(struct arc_zipw *w, const void *p, uint32_t n)
{
    if (w->err) return w->err;
    if (w->esc(w->ctx, w->pos, p, n)) { w->err = ARC_E_ESCRIBIR; return w->err; }
    w->pos += n;
    return 0;
}
int arc_zipw_entrada(struct arc_zipw *w, const char *nombre, int carpeta, uint32_t fecha, uint32_t modo, int metodo, int aes, int grande)
{
    if (w->err) return w->err;
    uint32_t nl = slen(nombre);
    if (!nl || nl > 0xFFF0u) return ARC_E_LIMITE;
    if (w->n >= 0x7FFFFFFFu / sizeof(struct arc_zipw_ent) || w->n >= 4000000u) return ARC_E_LIMITE;
    if (w->n == w->cap) {
        uint32_t nc = w->cap ? w->cap * 2 : 64;
        struct arc_zipw_ent *ne = (struct arc_zipw_ent *)arc_alloc(nc * (uint32_t)sizeof *ne);
        if (!ne) return ARC_E_MEMORIA;
        if (w->e) { cpy(ne, w->e, w->n * (uint32_t)sizeof *ne); arc_free(w->e); }
        w->e = ne; w->cap = nc;
    }
    struct arc_zipw_ent *e = &w->e[w->n];
    zero(e, sizeof *e);
    e->nombre = (char *)arc_alloc(nl + 2);
    if (!e->nombre) return ARC_E_MEMORIA;
    cpy(e->nombre, nombre, nl);
    if (carpeta && e->nombre[nl - 1] != '/') e->nombre[nl++] = '/';
    e->nombre[nl] = 0;
    w->n++;
    e->carpeta = (uint8_t)(carpeta ? 1 : 0); e->fecha = fecha; e->modo = modo ? modo : (carpeta ? 040755u : 0100644u);
    e->metodo = (uint16_t)(carpeta ? 0 : metodo); e->aes = (uint8_t)(aes && !carpeta); e->z64 = (uint8_t)(grande && !carpeta);
    e->flags = 0x800u | (e->aes ? 1u : 0u);
    e->off = w->pos;
    uint8_t h[30 + 20 + 11];
    uint32_t xl = (e->z64 ? 20u : 0u) + (e->aes ? 11u : 0u);
    w32(h, ZIP_LOCAL);
    w16(h + 4, e->aes ? 51 : e->z64 ? 45 : 20);
    w16(h + 6, e->flags);
    w16(h + 8, e->aes ? 99u : e->metodo);
    w16(h + 10, fecha & 0xFFFFu); w16(h + 12, fecha >> 16);
    w32(h + 14, 0); w32(h + 18, e->z64 ? 0xFFFFFFFFu : 0); w32(h + 22, e->z64 ? 0xFFFFFFFFu : 0);
    w16(h + 26, nl); w16(h + 28, xl);
    uint8_t *x = h + 30;
    if (e->z64) { w16(x, 1); w16(x + 2, 16); w64(x + 4, 0); w64(x + 12, 0); x += 20; }
    if (e->aes) { w16(x, 0x9901); w16(x + 2, 7); w16(x + 4, 2); x[6] = 'A'; x[7] = 'E'; x[8] = 3; w16(x + 9, e->metodo); x += 11; }
    int r = esc(w, h, 30);
    if (!r) r = esc(w, e->nombre, nl);
    if (!r && xl) r = esc(w, h + 30, xl);
    return r;
}
int arc_zipw_cierra(struct arc_zipw *w, uint32_t crc, uint64_t tam, uint64_t comp)
{
    if (w->err) return w->err;
    if (!w->n) return ARC_E_FORMATO;
    struct arc_zipw_ent *e = &w->e[w->n - 1];
    if (!e->z64 && (tam >= 0xFFFFFFFFu || comp >= 0xFFFFFFFFu)) { w->err = ARC_E_LIMITE; return w->err; }
    e->crc = e->aes ? 0 : crc; e->tam = tam; e->comp = comp;
    uint8_t b[12];
    w32(b, e->crc);
    if (w->esc(w->ctx, e->off + 14, b, 4)) { w->err = ARC_E_ESCRIBIR; return w->err; }
    if (e->z64) {
        uint32_t nl = slen(e->nombre);
        uint8_t z[16]; w64(z, tam); w64(z + 8, comp);
        if (w->esc(w->ctx, e->off + 30 + nl + 4, z, 16)) { w->err = ARC_E_ESCRIBIR; return w->err; }
    } else {
        w32(b, (uint32_t)comp); w32(b + 4, (uint32_t)tam);
        if (w->esc(w->ctx, e->off + 18, b, 8)) { w->err = ARC_E_ESCRIBIR; return w->err; }
    }
    return 0;
}
int arc_zipw_fin(struct arc_zipw *w, const char *comentario)
{
    if (w->err) return w->err;
    uint64_t cd = w->pos;
    int r = 0;
    for (uint32_t i = 0; i < w->n && !r; i++) {
        struct arc_zipw_ent *e = &w->e[i];
        uint32_t nl = slen(e->nombre);
        int zt = e->tam >= 0xFFFFFFFFu, zc = e->comp >= 0xFFFFFFFFu, zo = e->off >= 0xFFFFFFFFu;
        uint32_t z64 = (zt ? 8u : 0u) + (zc ? 8u : 0u) + (zo ? 8u : 0u);
        uint32_t xl = (z64 ? 4 + z64 : 0) + (e->aes ? 11u : 0u);
        uint8_t h[46], x[4 + 24 + 11];
        w32(h, ZIP_CENTRAL);
        w16(h + 4, (3u << 8) | 63u);
        w16(h + 6, e->aes ? 51 : (z64 || e->z64) ? 45 : 20);
        w16(h + 8, e->flags); w16(h + 10, e->aes ? 99u : e->metodo);
        w16(h + 12, e->fecha & 0xFFFFu); w16(h + 14, e->fecha >> 16);
        w32(h + 16, e->crc);
        w32(h + 20, zc ? 0xFFFFFFFFu : (uint32_t)e->comp); w32(h + 24, zt ? 0xFFFFFFFFu : (uint32_t)e->tam);
        w16(h + 28, nl); w16(h + 30, xl); w16(h + 32, 0); w16(h + 34, 0); w16(h + 36, 0);
        w32(h + 38, (e->modo << 16) | (e->carpeta ? 0x10u : 0u));
        w32(h + 42, zo ? 0xFFFFFFFFu : (uint32_t)e->off);
        uint32_t q = 0;
        if (z64) {
            w16(x, 1); w16(x + 2, z64); q = 4;
            if (zt) { w64(x + q, e->tam); q += 8; }
            if (zc) { w64(x + q, e->comp); q += 8; }
            if (zo) { w64(x + q, e->off); q += 8; }
        }
        if (e->aes) { w16(x + q, 0x9901); w16(x + q + 2, 7); w16(x + q + 4, 2); x[q + 6] = 'A'; x[q + 7] = 'E'; x[q + 8] = 3; w16(x + q + 9, e->metodo); q += 11; }
        r = esc(w, h, 46);
        if (!r) r = esc(w, e->nombre, nl);
        if (!r && q) r = esc(w, x, q);
    }
    if (r) return r;
    uint64_t cdtam = w->pos - cd;
    uint32_t cl = comentario ? slen(comentario) : 0;
    if (cl > 0xFFFFu) cl = 0xFFFFu;
    if (w->n >= 0xFFFFu || cd >= 0xFFFFFFFFu || cdtam >= 0xFFFFFFFFu) {
        uint64_t p64 = w->pos;
        uint8_t z[56 + 20];
        w32(z, ZIP_FIN64); w64(z + 4, 44); w16(z + 12, (3u << 8) | 63u); w16(z + 14, 45);
        w32(z + 16, 0); w32(z + 20, 0); w64(z + 24, w->n); w64(z + 32, w->n); w64(z + 40, cdtam); w64(z + 48, cd);
        w32(z + 56, ZIP_LOC64); w32(z + 60, 0); w64(z + 64, p64); w32(z + 72, 1);
        r = esc(w, z, 76);
        if (r) return r;
    }
    uint8_t f[22];
    w32(f, ZIP_FIN); w16(f + 4, 0); w16(f + 6, 0);
    uint32_t n16 = w->n >= 0xFFFFu ? 0xFFFFu : w->n;
    w16(f + 8, n16); w16(f + 10, n16);
    w32(f + 12, cdtam >= 0xFFFFFFFFu ? 0xFFFFFFFFu : (uint32_t)cdtam);
    w32(f + 16, cd >= 0xFFFFFFFFu ? 0xFFFFFFFFu : (uint32_t)cd);
    w16(f + 20, cl);
    r = esc(w, f, 22);
    if (!r && cl) r = esc(w, comentario, cl);
    return r;
}

/* ================================================================ SOMA_588_COMPRESOR_AISLADO: la lista en bytes (arc_motor.h),
 * para pasarla entre el nucleo y arcsvc */
struct arcm_cab { uint32_t magic, formato, n, nn; uint64_t total_tam, total_comp; uint32_t cifradas, raras; };
#define ARCM_MAGIC 0x4C435241u   /* "ARCL" */
uint32_t arcm_lista_tam(const struct arc_lista *l)
{
    uint64_t t = (uint64_t)sizeof(struct arcm_cab) + (uint64_t)l->n * sizeof(struct arc_ent) + l->nn;
    return t > 0xFFFFFFF0u ? 0 : (uint32_t)t;
}
uint32_t arcm_lista_pon(const struct arc_lista *l, uint8_t *b, uint32_t cap)
{
    uint32_t t = arcm_lista_tam(l);
    if (!t || t > cap) return 0;
    struct arcm_cab h; zero(&h, sizeof h);
    h.magic = ARCM_MAGIC; h.formato = (uint32_t)l->formato; h.n = l->n; h.nn = l->nn;
    h.total_tam = l->total_tam; h.total_comp = l->total_comp; h.cifradas = l->cifradas; h.raras = l->raras;
    cpy(b, &h, sizeof h);
    if (l->n) cpy(b + sizeof h, l->e, l->n * (uint32_t)sizeof(struct arc_ent));
    if (l->nn) cpy(b + sizeof h + l->n * sizeof(struct arc_ent), l->nombres, l->nn);
    return t;
}
int arcm_lista_de(struct arc_lista *l, const uint8_t *b, uint32_t n)
{
    struct arcm_cab h;
    arc_lista_ini(l, ARC_DESCONOCIDO);
    if (n < sizeof h) return ARC_E_FORMATO;
    cpy(&h, b, sizeof h);
    if (h.magic != ARCM_MAGIC || h.formato >= ARC_NFORMATOS || h.n > ARC_MAX_ENTRADAS) return ARC_E_FORMATO;
    uint64_t t = (uint64_t)sizeof h + (uint64_t)h.n * sizeof(struct arc_ent) + h.nn;
    if (t != n) return ARC_E_FORMATO;
    l->formato = (int)h.formato;
    l->e = h.n ? (struct arc_ent *)arc_alloc(h.n * (uint32_t)sizeof(struct arc_ent)) : 0;
    l->nombres = (char *)arc_alloc(h.nn ? h.nn : 1);
    if ((h.n && !l->e) || !l->nombres) { arc_lista_libera(l); return ARC_E_MEMORIA; }
    if (h.n) cpy(l->e, b + sizeof h, h.n * (uint32_t)sizeof(struct arc_ent));
    if (h.nn) cpy(l->nombres, b + sizeof h + (uint64_t)h.n * sizeof(struct arc_ent), h.nn);
    l->n = l->cap = h.n; l->nn = l->ncap = h.nn;
    l->total_tam = h.total_tam; l->total_comp = h.total_comp; l->cifradas = h.cifradas; l->raras = h.raras;
    for (uint32_t i = 0; i < l->n; i++) {                           /* cada nombre, dentro y terminado; los tipos, conocidos */
        const struct arc_ent *e = &l->e[i];
        if (e->nlen > ARC_MAX_NOMBRE || (uint64_t)e->nombre + e->nlen >= l->nn || l->nombres[e->nombre + e->nlen] != 0 || e->tipo > ARC_T_OTRO)
            { int f = l->formato; arc_lista_libera(l); l->formato = f; return ARC_E_FORMATO; }
    }
    return 0;
}
