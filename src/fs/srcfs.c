#include <stdint.h>

#include "console.h"
#include "mem.h"
#include "srcfs.h"
#include "sysdisk.h"
#include "web_inflate.h"   /* PARCHE 140: SRCFS v02 comprimido (en x86_64 se descomprime en el servicio aislado zdec) */
#if defined(__x86_64__) && !defined(SRCFS_LZMA_DIRECTO)
#include "sandbox.h"       /* SOMA_453_SRCFS_LZMA: los bloques LZMA tambien se descomprimen en zdec */
#else
#include "lzma_dec.h"
#endif

/*
 * Formato (lo escribe ejecutar.py::pack_sources):
 *   LBA 8192..8319  indice (128 sectores), entradas de 64 bytes. La entrada 0 es la
 *                   cabecera: "SRCFSv01" + u32 count (little-endian).
 *                   Entradas 1..count: char name[48]; u32 lba; u32 size; pad[8].
 *   LBA 8320..      datos, cada archivo alineado a sector (hasta LBA 16383).
 * SOMA_PARCHE_011_SRCFS: el indice tenia 8 sectores (63 entradas) y solo se empaquetaba la
 * mitad de las fuentes; con 32 caben 255. SRCFS_INDEX_SECTORS debe coincidir con
 * SRCFS_INDEX_SECTORS de ejecutar.py y con SOMA_LBA_SRCFS_DATA - SOMA_LBA_SRCFS_INDEX
 * (python3 tools/audit.py lo comprueba).
 * PARCHE 107: con 32 sectores (255 entradas) y mas de 320 fuentes, el empaquetado cortaba por orden alfabetico y dejaba fuera net/,
 * lang/, ui/ y user/ (el agente no podia leerlas con src_cat). Ahora 64 sectores = 511 entradas.
 * SOMA_267_SRCFS: 128 sectores = 1023 entradas (543 fuentes tras los parches 265 y 267: las ultimas por orden alfabetico, user/, quedaban fuera).
 * Un disco antiguo (indice de 64 sectores) se sigue leyendo: sus entradas estan en los primeros 64 y cada una lleva su LBA.
 * PARCHE 140: "SRCFSv02": entrada = name[48], u32 lba, u32 tamano original, u32 tamano guardado, u32 flags (bit 0 = zlib). El codigo C
 * ocupa ~4 veces menos y vuelve a caber todo. Se siguen leyendo discos "SRCFSv01" (sin comprimir).
 * SOMA_426_SRCFS: los archivos pueden ir seguidos, sin empezar en sector nuevo: el byte donde empieza cada uno dentro de su sector
 * va en los bits 8..16 de flags (si son 0, como antes).
 * SOMA_453_SRCFS_LZMA: "SRCFSv03": las fuentes van juntas en BLOQUES de ~512 KiB comprimidos con LZMA (el de xz y 7-Zip): un archivo
 * comprimido solo no aprovecha lo que se parece a sus vecinos y la region (4 MiB, pegada a BIGFS) se habia llenado. Con bloques
 * caben con mas de 800 KiB de sobra. Cabecera: "SRCFSv03" u32 count, u32 nbloques, u32 lba de la tabla, u32 sectores de la tabla.
 * Tabla: por bloque (32 bytes), u32 byte del disco donde empieza, u32 tamano guardado, u32 tamano original, u32 metodo (0 tal cual,
 * 1 zlib, 2 LZMA) | propiedades LZMA << 8, u32 CRC-32 de lo descomprimido (un sector estropeado se detecta) y 12 de reserva. Entrada: name[48], u32 bloque, u32 tamano, u32 donde empieza dentro del bloque, u32 flags (4).
 * En x86_64 los bloques se descomprimen en el servicio aislado zdec (como el zlib); se guardan los dos ultimos en memoria.
 */
#define SRCFS_LBA            8192
#define SRCFS_INDEX_SECTORS  128   /* SOMA_267_SRCFS: 1023 entradas (con el compilador de C del 265 hay mas de 511 fuentes) */
#define SRCFS_ENTRY_SIZE     64
#define SRCFS_NAME_MAX       48
#define SRCFS_PAGE           768
#define SRCFS_LINE_MAX       160

static uint8_t srcfs_index_disco[SRCFS_INDEX_SECTORS * 512];
/* SOMA_607_FUENTES: las fuentes tambien pueden venir en un modulo de GRUB (fuentes.srcfs, "SRCFSv04"): va con el nucleo (se
 * actualiza con el), no tiene el limite de 4 MiB de la region del disco ni el de 1023 entradas del indice (lo dice su cabecera),
 * y esta en memoria desde el arranque. Con el, el indice se lee en su sitio y el disco no se toca. */
static uint8_t *srcfs_index = srcfs_index_disco;
static uint32_t srcfs_isect = SRCFS_INDEX_SECTORS;                   /* sectores del indice */
static int srcfs_mod;                                                /* 1 = las fuentes son el modulo */

/* SOMA_269_RAM: con el modo RAM las fuentes empaquetadas se copian a memoria una vez y ya no se lee el pendrive */
static uint8_t *ram_img; static uint32_t ram_sect;
static int srcfs_rd(uint64_t lba, void *buf)
{
    if (ram_img && lba >= SRCFS_LBA && lba < (uint64_t)SRCFS_LBA + ram_sect) { memcpy(buf, ram_img + (lba - SRCFS_LBA) * 512u, 512); return 0; }
    if (srcfs_mod) return -1;                                          /* SOMA_607_FUENTES: fuera del modulo no hay nada */
    return sysdisk_read(lba, buf);
}
static uint32_t le32(const uint8_t *p);
/* SOMA_607_FUENTES: hasta donde llegan las fuentes (LBA exclusivo) */
static uint64_t srcfs_lim(void) { return srcfs_mod ? (uint64_t)SRCFS_LBA + ram_sect : (uint64_t)SOMA_LBA_SRCFS_LIMIT; }
/* SOMA_607_FUENTES: usar una imagen "SRCFSv04" en memoria (el modulo de GRUB; las pruebas del anfitrion la pasan a mano).
 * 0 = aceptada. La imagen empieza en el LBA virtual 8192, como la region del disco. */
int srcfs_usa_imagen(const uint8_t *img, uint32_t len)
{
    if (!img || len < 1024 || memcmp(img, "SRCFSv04", 8) != 0) return -1;
    uint32_t isect = le32(img + 24), sect = len / 512u;
    if (isect < 2 || isect > sect || isect > 65536u) return -1;
    ram_img = (uint8_t *)img; ram_sect = sect; srcfs_mod = 1;
    srcfs_index = ram_img; srcfs_isect = isect;
    return 0;
}
#if defined(__x86_64__) && !defined(SOMA_HOST_TEST) && !defined(SRCFS_LZMA_DIRECTO)
#include "bootfb.h"
static void srcfs_modulo(void)
{
    static int visto; if (visto) return; visto = 1;
    uint64_t a, l;
    if (!bootinfo_module("fuentes.srcfs", &a, &l) || !l) return;
    if (a + l > 0x40000000ULL || l > 0xFFFFFFFFULL) { kprint("SRCFS: el modulo de fuentes queda fuera del primer GiB; se usa el disco\n"); return; }
    if (srcfs_usa_imagen((const uint8_t *)(uintptr_t)a, (uint32_t)l) == 0) {
        kprint("SRCFS: fuentes del modulo de arranque ("); kprint_dec((uint32_t)(l >> 10)); kprint(" KiB)\n");
    }
}
#elif defined(__aarch64__) && !defined(SOMA_HOST_TEST) && !defined(SRCFS_LZMA_DIRECTO)
/* SOMA_836_FUENTES_ARM: en aarch64 no hay GRUB que cargue el modulo. QEMU lo deja con -device loader y la Pi 5 con "initramfs ... "
 * en config.txt, los dos en una direccion fija de la plataforma (SOMA_SRCFS_MOD_ADDR). Al arrancar, antes de que los marcos o las
 * pilas puedan pisarla, srcfs_temprano() lo copia al monton; sin modulo (RAM con cualquier cosa) no se reconoce la cabecera. */
#include "platform.h"
static uint8_t *srcfs_copia; static uint32_t srcfs_copia_n;
void srcfs_temprano(void)
{
    const uint8_t *p = (const uint8_t *)(uintptr_t)SOMA_SRCFS_MOD_ADDR;
    if (memcmp(p, "SRCFSv04", 8) != 0) return;
    uint32_t n = le32(p + 28);
    if (n < 1024 || n > SOMA_SRCFS_MOD_MAX || (n & 511u)) return;
    uint8_t *c = (uint8_t *)kmalloc(n); if (!c) return;
    memcpy(c, p, n);
    srcfs_copia = c; srcfs_copia_n = n;
}
static void srcfs_modulo(void)
{
    static int visto; if (visto) return; visto = 1;
    if (srcfs_copia && srcfs_usa_imagen(srcfs_copia, srcfs_copia_n) == 0) {
        kprint("SRCFS: fuentes del modulo de arranque ("); kprint_dec(srcfs_copia_n >> 10); kprint(" KiB)\n");
    }
}
#else
static void srcfs_modulo(void) {}
#endif
static uint8_t srcfs_sec[512];
static int srcfs_v2;
static int srcfs_v3;                                                   /* SOMA_453_SRCFS_LZMA */
#define SRCFS_BLOQUES_MAX 256
#define SRCFS_TE 32                                                    /* bytes por bloque en la tabla */
static uint8_t srcfs_tabla[SRCFS_BLOQUES_MAX * SRCFS_TE]; static uint32_t srcfs_nb;

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* SOMA_453_SRCFS_LZMA: un bloque LZMA, en el servicio aislado (x86_64) o aqui (aarch64 y pruebas del anfitrion). 0 = bien */
static int lz_bloque(const uint8_t *in, uint32_t n, uint32_t props, uint8_t *out, uint32_t tam)
{
#if defined(__x86_64__) && !defined(SRCFS_LZMA_DIRECTO)
    struct sbx_call *c = (struct sbx_call *)kmalloc(sizeof *c);
    if (!c) return -1;
    sbx_prepare(c, SBX_LZMA_DECODE, in, n, 0);
    c->in.arg[0] = (int32_t)tam; c->in.arg[1] = (int32_t)props;
    int r = -2;
    if (sbx_svc_call(SBX_SVC_ZLIB, c, 20000u) == 0 && c->out.status == 0 && c->out.val[0] == (int32_t)tam && c->out.data_len == (uint64_t)tam)
        r = sbx_copy_data(c, out, tam) == 0 ? 0 : -1;
    sbx_release(c); kfree(c);
    return r;
#else
    void *w = kmalloc(LZMA_TRABAJO);
    if (!w) return -1;
    int64_t r = lzma_descomprime(in, n, props, out, tam, w, LZMA_TRABAJO);
    kfree(w);
    return r == (int64_t)tam ? 0 : -2;
#endif
}
/* lee `n` bytes del disco a partir del byte `pos` (las fuentes van seguidas, sin alinear a sector) */
static int srcfs_bytes(uint32_t pos, uint8_t *dst, uint32_t n)
{
    for (uint32_t p = 0; p < n;) {
        uint32_t a = pos + p, o = a % 512u, take = 512u - o < n - p ? 512u - o : n - p;
        if (srcfs_rd((uint64_t)(a / 512u), srcfs_sec) != 0) return -1;
        memcpy(dst + p, srcfs_sec + o, take);
        p += take;
    }
    return 0;
}
static uint32_t srcfs_crc32(const uint8_t *p, uint32_t n)
{
    static uint32_t T[256]; static int hecha;
    if (!hecha) { for (uint32_t i = 0; i < 256u; i++) { uint32_t x = i; for (int k = 0; k < 8; k++) x = (x & 1u) ? 0xEDB88320u ^ (x >> 1) : x >> 1; T[i] = x; } hecha = 1; }
    uint32_t c = 0xFFFFFFFFu;
    for (uint32_t i = 0; i < n; i++) c = T[(c ^ p[i]) & 255u] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}
struct srcfs_bc { uint8_t *buf; uint32_t pos, csize, osize, uso; };
static struct srcfs_bc srcfs_bcache[2]; static uint32_t srcfs_reloj;
/* el bloque b descomprimido (de la cache si esta). 0 o <0 como srcfs_file */
static int srcfs_bloque(uint32_t b, const uint8_t **data, uint32_t *size)
{
    if (b >= srcfs_nb) return -2;
    const uint8_t *t = srcfs_tabla + b * SRCFS_TE;
    uint32_t pos = le32(t), csize = le32(t + 4), osize = le32(t + 8), met = le32(t + 12), crc = le32(t + 16);
    for (int i = 0; i < 2; ++i) {
        struct srcfs_bc *c = &srcfs_bcache[i];
        if (c->buf && c->pos == pos && c->csize == csize && c->osize == osize) { c->uso = ++srcfs_reloj; *data = c->buf; *size = osize; return 0; }
    }
    uint64_t ini = (uint64_t)(SRCFS_LBA + srcfs_isect) * 512u, fin = srcfs_lim() * 512u;   /* SOMA_607_FUENTES */
    if (pos < ini || (uint64_t)pos + csize > fin || osize > (64u << 20) || ((met & 255u) == 0 && csize != osize) || (met & 255u) > 2) return -2;
    uint8_t *raw = (uint8_t *)kmalloc(csize ? csize : 1);
    if (!raw) return -1;
    if (srcfs_bytes(pos, raw, csize) != 0) { kfree(raw); return -1; }
    uint8_t *buf;
    if ((met & 255u) == 0) buf = raw;
    else if ((met & 255u) == 1) {
        struct wb o; o.p = 0; o.len = o.cap = 0; o.err = 0;
        int r = wz_inflate(raw, csize, 1, &o, osize);
        kfree(raw);
        if (r < 0 || o.len != osize) { if (o.p) kfree(o.p); return o.err ? -1 : -2; }
        buf = (uint8_t *)o.p;
        if (!buf) { buf = (uint8_t *)kmalloc(1); if (!buf) return -1; }
    } else {
        buf = (uint8_t *)kmalloc(osize ? osize : 1);
        if (!buf) { kfree(raw); return -1; }
        int r = lz_bloque(raw, csize, met >> 8, buf, osize);
        kfree(raw);
        if (r) { kfree(buf); return r; }
    }
    if (srcfs_crc32(buf, osize) != crc) { kfree(buf); return -2; }  /* datos estropeados en el disco */
    struct srcfs_bc *v = srcfs_bcache[0].uso <= srcfs_bcache[1].uso ? &srcfs_bcache[0] : &srcfs_bcache[1];   /* se va el mas viejo */
    if (v->buf) kfree(v->buf);
    v->buf = buf; v->pos = pos; v->csize = csize; v->osize = osize; v->uso = ++srcfs_reloj;
    *data = buf; *size = osize;
    return 0;
}

/* PARCHE 140: contenido COMPLETO de una entrada (descomprimido si hace falta). Se guarda el ultimo en cache: paginar con src_cat
 * no vuelve a leer ni a descomprimir. Devuelve 0 o <0 (-1 E/S o memoria, -2 datos comprimidos corruptos). */
static uint8_t *cache_buf;
static uint32_t cache_lba, cache_size, cache_ok;
static uint32_t cache_off;                                             /* SOMA_426_SRCFS: dos archivos pueden empezar en el mismo sector */
static int srcfs_file(const uint8_t *e, const uint8_t **data, uint32_t *size)
{
    if (srcfs_v3) {                                                     /* SOMA_453_SRCFS_LZMA: un trozo de su bloque */
        const uint8_t *bd; uint32_t bn;
        uint32_t osize = le32(e + 52), off = le32(e + 56);
        int r = srcfs_bloque(le32(e + 48), &bd, &bn);
        if (r) return r;
        if (off > bn || osize > bn - off) return -2;
        *data = bd + off; *size = osize;
        return 0;
    }
    uint32_t lba = le32(e + 48), osize = le32(e + 52);
    uint32_t csize = srcfs_v2 ? le32(e + 56) : osize, flags = srcfs_v2 ? le32(e + 60) : 0;
    uint32_t off = (flags >> 8) & 511u;                                  /* SOMA_426_SRCFS */
    if (cache_ok && cache_off != off) cache_ok = 0;
    if (cache_ok && cache_lba == lba && cache_size == osize) { *data = cache_buf; *size = osize; return 0; }
    if (csize > (16u << 20) || osize > (64u << 20)) return -2;
    uint8_t *raw = (uint8_t *)kmalloc(csize ? csize : 1);
    if (!raw) return -1;
    if (off) {                                                          /* SOMA_426_SRCFS: empieza a mitad de un sector */
        for (uint32_t p = 0; p < csize;) {
            uint32_t a = off + p, o = a % 512u, take = 512u - o < csize - p ? 512u - o : csize - p;
            if (srcfs_rd((uint64_t)(lba + a / 512u), srcfs_sec) != 0) { kfree(raw); return -1; }
            memcpy(raw + p, srcfs_sec + o, take);
            p += take;
        }
    } else
    for (uint32_t p = 0; p < csize; p += 512) {
        if (srcfs_rd((uint64_t)(lba + p / 512), srcfs_sec) != 0) { kfree(raw); return -1; }
        uint32_t take = csize - p < 512 ? csize - p : 512;
        memcpy(raw + p, srcfs_sec, take);
    }
    uint8_t *buf = raw;
    if (flags & 1) {
        struct wb o; o.p = 0; o.len = o.cap = 0; o.err = 0;
        int r = wz_inflate(raw, csize, 1, &o, osize);
        kfree(raw);
        if (r < 0 || o.len != osize) { if (o.p) kfree(o.p); return o.err ? -1 : -2; }
        buf = (uint8_t *)o.p;
        if (!buf) { buf = (uint8_t *)kmalloc(1); if (!buf) return -1; }
    } else if (csize != osize) { kfree(raw); return -2; }
    if (cache_buf) kfree(cache_buf);
    cache_buf = buf; cache_lba = lba; cache_size = osize; cache_ok = 1;
    cache_off = off;                                                    /* SOMA_426_SRCFS */
    *data = buf; *size = osize;
    return 0;
}




static void out_char(char *out, uint32_t max, uint32_t *pos, char c)
{
    if (*pos + 1 < max) {
        out[*pos] = c;
        out[*pos + 1] = '\0';
        (*pos)++;
    }
}


static void out_str(char *out, uint32_t max, uint32_t *pos, const char *s)
{
    while (*s) {
        out_char(out, max, pos, *s++);
    }
}


static void out_dec(char *out, uint32_t max, uint32_t *pos, uint32_t v)
{
    char tmp[10];
    int n = 0;

    if (v == 0) {
        out_char(out, max, pos, '0');
        return;
    }

    while (v) {
        tmp[n++] = (char)('0' + v % 10);
        v /= 10;
    }

    while (n) {
        out_char(out, max, pos, tmp[--n]);
    }
}


static void console_dump(const char *s)
{
    for (; *s; ++s) {
        unsigned char c = (unsigned char)*s;

        if (c == '\n' || (c >= 32 && c < 127)) {
            kputc((char)c);
        } else if (c != '\r') {
            kputc('.');
        }
    }
}


static int name_eq(const char *a, const char *b)
{
    while (*a && *b) {
        if (*a != *b) return 0;
        a++;
        b++;
    }

    return *a == *b;
}


static const char *strip_src(const char *n)
{
    if (n[0] == '/') n++;
    if (n[0] == 's' && n[1] == 'r' && n[2] == 'c' && n[3] == '/') n += 4;
    return n;
}


static int word_is(const char *s, const char *w)
{
    while (*w) {
        if (*s != *w) return 0;
        s++;
        w++;
    }

    return *s == '\0' || *s == ' ';
}


/* Carga el indice. Devuelve el numero de archivos o <0 si no hay. */
static int srcfs_load_index(void)
{
    srcfs_modulo();                                                    /* SOMA_607_FUENTES */
    if (!srcfs_mod)
    for (int i = 0; i < SRCFS_INDEX_SECTORS; ++i) {
        if (srcfs_rd((uint64_t)(SRCFS_LBA + i), srcfs_index + i * 512) != 0) {
            return -1;
        }
    }

    srcfs_v3 = 0;
    if (srcfs_mod) {                                                   /* SOMA_607_FUENTES: v04 = v03 con el indice del tamano que diga */
        uint32_t nb = le32(srcfs_index + 12), tl = le32(srcfs_index + 16), ts = le32(srcfs_index + 20);
        if (nb > SRCFS_BLOQUES_MAX || ts > SRCFS_BLOQUES_MAX * SRCFS_TE / 512u || nb * SRCFS_TE > ts * 512u || tl < SRCFS_LBA + srcfs_isect || tl + ts > srcfs_lim()) return -2;
        for (uint32_t i = 0; i < ts; ++i) if (srcfs_rd((uint64_t)(tl + i), srcfs_tabla + i * 512u) != 0) return -1;
        srcfs_nb = nb; srcfs_v2 = 1; srcfs_v3 = 1;
    }
    else if (memcmp(srcfs_index, "SRCFSv01", 8) == 0) srcfs_v2 = 0;
    else if (memcmp(srcfs_index, "SRCFSv02", 8) == 0) srcfs_v2 = 1;
    else if (memcmp(srcfs_index, "SRCFSv03", 8) == 0) {               /* SOMA_453_SRCFS_LZMA: y su tabla de bloques */
        uint32_t nb = le32(srcfs_index + 12), tl = le32(srcfs_index + 16), ts = le32(srcfs_index + 20);
        if (nb > SRCFS_BLOQUES_MAX || ts > SRCFS_BLOQUES_MAX * SRCFS_TE / 512u || nb * SRCFS_TE > ts * 512u || tl < SRCFS_LBA + SRCFS_INDEX_SECTORS || tl + ts > SOMA_LBA_SRCFS_LIMIT) return -2;
        for (uint32_t i = 0; i < ts; ++i) if (srcfs_rd((uint64_t)(tl + i), srcfs_tabla + i * 512u) != 0) return -1;
        srcfs_nb = nb; srcfs_v2 = 1; srcfs_v3 = 1;
    }
    else return -2;

    uint32_t count = le32(srcfs_index + 8);
    uint32_t cap = srcfs_isect * 512 / SRCFS_ENTRY_SIZE - 1;

    return (int)(count > cap ? cap : count);
}


/* SOMA_269_RAM: copia a memoria el indice y los datos usados (hasta el final del ultimo archivo). 0 = bien (o ya estaba), <0 = no se pudo
 * (SOMA sigue leyendo del pendrive). */
int srcfs_a_ram(void)
{
    srcfs_modulo();                                                    /* SOMA_607_FUENTES: ya estan en memoria */
    if (ram_img) return 0;
    int count = srcfs_load_index();
    if (count < 0) return -1;
    uint32_t fin = SRCFS_LBA + SRCFS_INDEX_SECTORS;
    if (srcfs_v3) {                                                     /* SOMA_453_SRCFS_LZMA: hasta el final del ultimo bloque */
        for (uint32_t b = 0; b < srcfs_nb; ++b) {
            uint64_t f = ((uint64_t)le32(srcfs_tabla + b * SRCFS_TE) + le32(srcfs_tabla + b * SRCFS_TE + 4) + 511u) / 512u;
            if (f > fin && f <= SOMA_LBA_SRCFS_LIMIT) fin = (uint32_t)f;
        }
        count = 0;
    }
    for (int i = 1; i <= count; ++i) {
        const uint8_t *e = srcfs_index + i * SRCFS_ENTRY_SIZE;
        uint32_t lba = le32(e + 48), osize = le32(e + 52), csize = srcfs_v2 ? le32(e + 56) : osize;
        uint32_t f = lba + (csize + 511) / 512;
        if (srcfs_v2) f = lba + (((le32(e + 60) >> 8) & 511u) + csize + 511) / 512;   /* SOMA_426_SRCFS */
        if (lba >= SRCFS_LBA && f > fin && f <= SOMA_LBA_SRCFS_LIMIT) fin = f;
    }
    uint32_t n = fin - SRCFS_LBA;
    uint8_t *img = (uint8_t *)kmalloc((size_t)n * 512u);
    if (!img) return -2;
    for (uint32_t i = 0; i < n; ++i) if (sysdisk_read((uint64_t)(SRCFS_LBA + i), img + (size_t)i * 512u) != 0) { kfree(img); return -3; }
    ram_img = img; ram_sect = n;
    return 0;
}

static const uint8_t *find_entry(int count, const char *name)
{
    name = strip_src(name);
    uint32_t qlen = 0;
    while (name[qlen]) qlen++;

    /* SOMA_305_LIMPIEZA: primero la ruta exacta y solo despues por el final de la ruta. Antes valia la primera que
     * coincidiera de las dos formas: 'lang.h' devolvia lang/lang.h (va antes en el indice) en vez de src/lang.h. */
    for (int i = 1; i <= count; ++i)
        if (name_eq((const char *)(srcfs_index + i * SRCFS_ENTRY_SIZE), name)) return srcfs_index + i * SRCFS_ENTRY_SIZE;

    for (int i = 1; i <= count; ++i) {
        const uint8_t *e = srcfs_index + i * SRCFS_ENTRY_SIZE;
        const char *ename = (const char *)e;

        uint32_t elen = 0;
        while (ename[elen]) elen++;
        if (elen > qlen && ename[elen - qlen - 1] == '/') {
            if (name_eq(ename + (elen - qlen), name)) return e;
        }
    }

    return 0;
}


static int no_index(char *out, uint32_t max, int count)
{
    uint32_t pos = 0;

    out_str(out, max, &pos,
            count == -1 ? "Error de I/O leyendo el indice de fuentes."
                        : "Error: no hay fuentes en el disco (arranca con ejecutar.py).");
    return -1;
}


/* SOMA_PARCHE_011_SRCFS: lista con filtro opcional por prefijo ("net/", "core/mutex"). Antes el
 * listado se cortaba EN SILENCIO al llenarse el buffer de salida; ahora avisa de cuantas
 * entradas quedaron fuera y como verlas. Devuelve el numero de entradas que coinciden. */
static int has_prefix(const char *name, const char *prefix)
{
    if (!prefix) return 1;
    while (*prefix) {
        if (*name != *prefix) return 0;
        name++; prefix++;
    }
    return 1;
}

static uint32_t cstr_len(const char *s)
{
    uint32_t n = 0;
    while (s[n]) n++;
    return n;
}

int srcfs_ls_filter(const char *prefix, char *out, uint32_t max)
{
    uint32_t pos = 0;
    int matched = 0, shown = 0;

    if (max) out[0] = '\0';

    int count = srcfs_load_index();

    if (count < 0) {
        return no_index(out, max, count);
    }

    if (prefix && !*prefix) prefix = 0;
    out_str(out, max, &pos, "Archivos fuente (nombre bytes):\n");

    for (int i = 1; i <= count; ++i) {
        const uint8_t *e = srcfs_index + i * SRCFS_ENTRY_SIZE;
        const char *name = (const char *)e;

        if (!has_prefix(name, prefix)) continue;
        matched++;

        /* nombre + ' ' + hasta 10 digitos + '\n', dejando sitio para el aviso final (~96 bytes) */
        if (pos + cstr_len(name) + 12 + 96 >= max) continue;

        out_str(out, max, &pos, name);
        out_char(out, max, &pos, ' ');
        out_dec(out, max, &pos, le32(e + 52));
        out_char(out, max, &pos, '\n');
        shown++;
    }

    if (shown < matched) {
        out_str(out, max, &pos, "... y ");
        out_dec(out, max, &pos, (uint32_t)(matched - shown));
        out_str(out, max, &pos, " mas: acota con src_ls <prefijo> (p. ej. src_ls net/)\n");
    }

    return matched;
}


int srcfs_cat(const char *name, uint32_t offset, char *out, uint32_t max)
{
    uint32_t pos = 0;

    if (max) out[0] = '\0';

    int count = srcfs_load_index();

    if (count < 0) {
        return no_index(out, max, count);
    }

    const uint8_t *e = find_entry(count, name);

    if (!e) {
        out_str(out, max, &pos, "Error: archivo fuente no encontrado: ");
        out_str(out, max, &pos, strip_src(name));
        out_str(out, max, &pos, " (usa src_ls)");
        return -1;
    }

    const uint8_t *data; uint32_t size;
    int fr = srcfs_file(e, &data, &size);
    if (fr < 0) {
        out_str(out, max, &pos, fr == -1 ? "Error de I/O (o sin memoria) leyendo el disco." : "Error: datos de fuente corruptos en el disco.");
        return -1;
    }

    if (offset >= size) {
        out_str(out, max, &pos, "Fin del archivo (tamano ");
        out_dec(out, max, &pos, size);
        out_str(out, max, &pos, " bytes).");
        return 0;
    }

    uint32_t n = size - offset;

    if (n > SRCFS_PAGE) n = SRCFS_PAGE;
    if (max > 160 && n > max - 160) n = max - 160;

    for (uint32_t k = 0; k < n; ++k) {
        char c = (char)data[offset + k];
        if (c != '\r') out_char(out, max, &pos, c);
    }

    if (offset + n < size) {
        out_str(out, max, &pos, "\n--- siguiente OFFSET: ");
        out_dec(out, max, &pos, offset + n);
        out_str(out, max, &pos, " (total ");
        out_dec(out, max, &pos, size);
        out_str(out, max, &pos, " bytes) ---");
    } else {
        out_str(out, max, &pos, "\n--- fin del archivo (total ");
        out_dec(out, max, &pos, size);
        out_str(out, max, &pos, " bytes) ---");
    }

    return (int)n;
}


static int contains(const char *hay, const char *needle)
{
    if (!*needle) return 1;

    for (; *hay; ++hay) {
        const char *h = hay;
        const char *n = needle;

        while (*h && *n && *h == *n) {
            h++;
            n++;
        }

        if (!*n) return 1;
    }

    return 0;
}


int srcfs_grep(const char *name, const char *pat, char *out, uint32_t max)
{
    uint32_t pos = 0;

    if (max) out[0] = '\0';

    int count = srcfs_load_index();

    if (count < 0) {
        return no_index(out, max, count);
    }

    const uint8_t *e = find_entry(count, name);

    if (!e) {
        out_str(out, max, &pos, "Error: archivo fuente no encontrado: ");
        out_str(out, max, &pos, strip_src(name));
        return -1;
    }

    /* Limpiar espacios iniciales y comillas envolventes (' o ") */
    while (*pat == ' ' || *pat == '\t') pat++;

    char clean_pat[SRCFS_LINE_MAX + 1];
    uint32_t pat_len = 0;
    char quote = 0;
    if (*pat == '\'' || *pat == '"') {
        quote = *pat++;
    }

    while (*pat && pat_len < sizeof(clean_pat) - 1) {
        if (quote && *pat == quote) {
            break;
        }
        clean_pat[pat_len++] = *pat++;
    }
    clean_pat[pat_len] = '\0';

    if (!quote) {
        while (pat_len > 0 && (clean_pat[pat_len - 1] == ' ' || clean_pat[pat_len - 1] == '\t' ||
                               clean_pat[pat_len - 1] == '\r' || clean_pat[pat_len - 1] == '\n')) {
            clean_pat[--pat_len] = '\0';
        }
    }
    pat = clean_pat;

    if (!*pat) {
        out_str(out, max, &pos, "Uso: src_grep archivo.c texto");
        return -1;
    }

    const uint8_t *data; uint32_t size;
    int fr = srcfs_file(e, &data, &size);                  /* PARCHE 140 */
    if (fr < 0) {
        out_str(out, max, &pos, fr == -1 ? "Error de I/O (o sin memoria) leyendo el disco." : "Error: datos de fuente corruptos en el disco.");
        return -1;
    }

    char line[SRCFS_LINE_MAX + 1];
    uint32_t ll = 0;
    uint32_t line_start = 0;
    int hits = 0;
    int truncated = 0;

    for (uint32_t p = 0; p < size; ++p) {

        char c = (char)data[p];

        if (c != '\n' && c != '\r' && ll < SRCFS_LINE_MAX) {
            line[ll++] = c;
        }

        if (c == '\n' || p + 1 == size) {

            line[ll] = '\0';

            if (contains(line, pat)) {

                if (max > 100 && pos + ll + 16 < max - 100) {
                    out_dec(out, max, &pos, line_start);
                    out_str(out, max, &pos, ": ");
                    out_str(out, max, &pos, line);
                    out_char(out, max, &pos, '\n');
                    hits++;
                } else {
                    truncated = 1;
                }
            }

            ll = 0;
            line_start = p + 1;
        }
    }

    if (hits == 0 && !truncated) {
        out_str(out, max, &pos, "Sin coincidencias.");
    }

    if (truncated) {
        out_str(out, max, &pos, "... (hay mas coincidencias; usa un texto mas especifico)");
    }

    return hits;
}


int src_tool(const char *cmd, char *out, uint32_t max)
{
    while (*cmd == ' ') cmd++;

    if (word_is(cmd, "src_ls")) {
        const char *a = cmd + 6;
        char prefix[SRCFS_NAME_MAX];
        uint32_t k = 0;

        while (*a == ' ') a++;
        while (*a && *a != ' ' && *a != '\n' && *a != '\r' && k < sizeof(prefix) - 1) prefix[k++] = *a++;
        prefix[k] = '\0';
        srcfs_ls_filter(k ? prefix : 0, out, max);
        console_dump(out);
        kputc('\n');
        return 1;
    }

    if (word_is(cmd, "src_cat") || word_is(cmd, "src_grep")) {

        int is_cat = word_is(cmd, "src_cat");
        const char *p = cmd + (is_cat ? 7 : 8);

        while (*p == ' ') p++;

        char name[SRCFS_NAME_MAX];
        uint32_t n = 0;

        if (*p == '\'' || *p == '"') {
            char q = *p++;
            while (*p && *p != q && n < sizeof(name) - 1) {
                name[n++] = *p++;
            }
            if (*p == q) p++;
        } else {
            while (*p && *p != ' ' && n < sizeof(name) - 1) {
                name[n++] = *p++;
            }
        }

        name[n] = '\0';

        while (*p == ' ') p++;

        if (n == 0) {
            uint32_t pos = 0;

            if (max) out[0] = '\0';
            out_str(out, max, &pos,
                    is_cat ? "Uso: src_cat archivo.c [offset]"
                           : "Uso: src_grep archivo.c texto");

        } else if (is_cat) {

            uint32_t off = 0;

            while (*p >= '0' && *p <= '9') {
                off = off * 10 + (uint32_t)(*p - '0');
                p++;
            }

            srcfs_cat(name, off, out, max);

        } else {
            srcfs_grep(name, p, out, max);
        }

        console_dump(out);
        kputc('\n');
        return 1;
    }

    return 0;
}
