/* SOMA_731_DECONSTRUCTOR: el Deconstructor en Consolas (incluido en md_app.c). Ver src/apps/deco.h.
 *   - En la ficha de un juego que tienes (de Game Boy, Game Boy Color, Mega Drive, NES, Master System o Game Gear), el boton "Deconstruir": abre la vista del Deconstructor y
 *     lo hace (o, si ya se hizo, ensena lo que hay). La carpeta: /usuario/deconstruidos/<juego>.
 *   - En la vista: el avance por fases, y al acabar lo que salio (codigo, graficos, sprites, fondos, paletas, musica, ondas) con
 *     la vista previa; "Abrir la carpeta" (en Archivos), "Reconstruir la ROM" (la carpeta -> reconstruida.gb; dice si es identica a
 *     la original), "Jugar la reconstruida" y "Deconstruir otra vez" (borra la carpeta).
 *   - En la Terminal: megadrive deconstruye <juego>, megadrive reconstruye <juego o carpeta>, megadrive deconstructor (como va).
 * En x86_64 el trabajo lo hace el proceso aislado decosvc (ring 3): aqui solo se escriben y se leen los archivos que pide, con la
 * ruta comprobada. En AArch64 (y en las pruebas del anfitrion), aqui mismo. */
#include "deco.h"
#include "neo_proy.h"                                                  /* SOMA_1408_NEOGEO_PROYECTO: op 3 nuevo, 4 monta, 5 exporta */
#include "neo_prue.h"                                                  /* SOMA_1417_NEOGEO_PRUEBAS: 6, probarlo */
#if defined(__x86_64__) && !defined(WEB_HOST_TEST)
#define DECO_REMOTO 1
#include "deco_abi.h"
extern const uint8_t _binary_decosvc_elf_start[], _binary_decosvc_elf_end[];
#else
void *deco_alloc(uint32_t n) { return kmalloc(n ? n : 1); }
void  deco_free(void *p) { kfree(p); }
#endif
#define DC_BASE "/usuario/deconstruidos"
/* SOMA_785_DECO_CV: la BIOS del jugador que necesita la consola (la de la ColecoVision), leida de roms/bios como al jugar */
static uint8_t *g_dc_bios; static uint32_t g_dc_bios_n;

struct dc {
    volatile int fase, pct;
    volatile int estado;                 /* 0 nada, 1 trabajando, 2 acabado (lo recoge dc_tick), 3 visto */
    volatile int cancelar;
    int op, r, sis, consola, cat, lib;
    char err[300];
    uint32_t cuenta[16]; int identica; uint32_t cambios, archivos, bytes;
    char rom_nombre[64];
    char carpeta[200], titulo[96], rom[224];
    uint32_t partidas;                  /* SOMA_907_DECO_RECORRIDO: tus partidas que se copiaron a la carpeta */
    char plantilla[16];                  /* SOMA_1410_NEOGEO_MOTOR: la del proyecto nuevo */
    int estudio;                         /* SOMA_1411: lo ha pedido el estudio, que recoge el resultado */
    int jugar;                           /* SOMA_1408: al acabar de montar el proyecto, abrirlo */
    int hecho;                           /* la carpeta existe (de antes o recien hecha) */
    int rehecha, rehecha_r, rehecha_id; uint32_t rehecha_cambios; char rehecha_err[300];
    uint32_t *prev; int pw, ph;
    int visto_fase, visto_pct;
};
static struct dc g_dc;
static const char *const DC_FASES[DECO_F_N] = { "", "Leer la ROM", "Jugar para verlo todo", "Buscar los gr\303\241ficos en la ROM",
    "Desensamblar el c\303\263digo", "El sonido", "Comprobar que vuelve a dar la ROM", "Guardar la carpeta", "Montar la ROM" };

int dc_vale(int consola) { return consola == JT_GB || consola == JT_GBC || consola == JT_MD || consola == JT_NES || consola == JT_SMS || consola == JT_GG || consola == JT_SNES || consola == JT_PCE || consola == JT_GBA || consola == JT_A26 || consola == JT_SG || consola == JT_MSX || consola == JT_CV || consola == JT_A78 || consola == JT_NG || consola == JT_WS || consola == JT_WSC || consola == JT_LYNX || consola == JT_32X || consola == JT_C64 || consola == JT_CPC || consola == JT_NGP || consola == JT_NGPC; }    /* SOMA_734: y la Mega Drive; SOMA_777: y la NES; SOMA_778: Master System y Game Gear; SOMA_779: Super Nintendo; SOMA_780: PC Engine; SOMA_781: Game Boy Advance; SOMA_782: Atari 2600; SOMA_783: SG-1000; SOMA_784: MSX; SOMA_785: ColecoVision; SOMA_786: Atari 7800; SOMA_787: Neo Geo; SOMA_788: WonderSwan; SOMA_789: Lynx; SOMA_790: 32X; SOMA_791: Commodore 64; SOMA_792: Amstrad CPC; SOMA_793: Neo Geo Pocket */
static int dc_sis(int consola) { return consola == JT_NGP || consola == JT_NGPC ? DECO_NGP : consola == JT_CPC ? DECO_CPC : consola == JT_C64 ? DECO_C64 : consola == JT_32X ? DECO_32X : consola == JT_LYNX ? DECO_LYNX : consola == JT_WS || consola == JT_WSC ? DECO_WS : consola == JT_NG ? DECO_NG : consola == JT_A78 ? DECO_A78 : consola == JT_CV ? DECO_CV : consola == JT_MSX ? DECO_MSX : consola == JT_SG ? DECO_SG : consola == JT_A26 ? DECO_A26 : consola == JT_GBA ? DECO_GBA : consola == JT_PCE ? DECO_PCE : consola == JT_SNES ? DECO_SNES : consola == JT_SMS ? DECO_SMS : consola == JT_GG ? DECO_GG : consola == JT_NES ? DECO_NES : consola == JT_MD ? DECO_MD : consola == JT_GBC ? DECO_GBC : DECO_GB; }

/* una ruta de la carpeta, como la pide el Deconstructor: relativa, sin "..", con caracteres normales y poco profunda */
static int dc_ruta_ok(const char *r)
{
    uint32_t n = sl(r), barras = 0;
    if (!n || n >= 100 || r[0] == '/' || r[0] == '.') return 0;
    for (uint32_t i = 0; i < n; i++) {
        char c = r[i];
        if (c == '/') { if (++barras > 2 || r[i + 1] == '/' || r[i + 1] == '.' || !r[i + 1]) return 0; continue; }
        if (c == '.' && r[i + 1] == '.') return 0;
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.' || c == ' ')) return 0;
    }
    return 1;
}
static void dc_completa(char *o, uint32_t cap, const char *rel) { cpy(o, g_dc.carpeta, cap); cat(o, "/", cap); cat(o, rel, cap); }
static int dc_guarda(const char *rel, const uint8_t *d, uint32_t n)
{
    if (!dc_ruta_ok(rel)) return -1;
    char full[320]; dc_completa(full, sizeof full, rel);
    for (uint32_t i = 0; rel[i]; i++) if (rel[i] == '/') {                 /* sus carpetas */
        char sub[320]; cpy(sub, g_dc.carpeta, sizeof sub); cat(sub, "/", sizeof sub);
        uint32_t k = sl(sub); for (uint32_t j = 0; j < i && k + 1 < sizeof sub; j++) sub[k++] = rel[j];
        sub[k] = 0; (void)vfs_unid_mkdir(sub);
    }
    return vfs_write(full, (const char *)d, n) >= 0 ? 0 : -1;
}
/* donde van las carpetas: /usuario/deconstruidos (con su LEEME); sin la unidad del usuario (un SOMA sin disco), /tmp/deconstruidos */
static const char *dc_base(void)
{
    static const char L[] = "Aqu\303\255 guarda el Deconstructor de Consolas una carpeta por juego: su c\303\263digo, sus gr\303\241ficos y su m\303\272sica.\n"
                            "Cada una tiene su LEEME.txt. Desde la ficha del juego, \"Reconstruir la ROM\" la vuelve a montar con tus cambios.\n";
    (void)vfs_unid_mkdir("/usuario"); (void)vfs_unid_mkdir(DC_BASE);
    return vfs_write(DC_BASE "/LEEME.txt", L, sizeof L - 1) >= 0 ? DC_BASE : "/tmp/deconstruidos";
}
/* el nombre de la carpeta: el del juego, solo con letras, cifras y poco mas */
static void dc_nombre_de(const char *titulo, char *b, uint32_t bc)
{
    uint32_t k = 0; int esp = 0;
    for (const unsigned char *s = (const unsigned char *)titulo; *s && k + 1 < bc; s++) {
        unsigned char c = *s;
        if (c == 0xC3 && s[1]) { unsigned char d = s[1] | 0x20; s++; c = d == 0xA1 || d == 0xA0 ? 'a' : d == 0xA9 || d == 0xA8 ? 'e' : d == 0xAD ? 'i' : d == 0xB3 || d == 0xB6 ? 'o' : d == 0xBA || d == 0xBC ? 'u' : d == 0xB1 ? 'n' : '_'; }
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_') { b[k++] = (char)c; esp = 0; }
        else if (!esp && k) { b[k++] = ' '; esp = 1; }
    }
    while (k && b[k - 1] == ' ') k--;
    b[k] = 0;
}
static void dc_carpeta_de(const char *titulo, char *o, uint32_t cap)
{
    char b[80]; dc_nombre_de(titulo, b, sizeof b);
    cpy(o, dc_base(), cap); cat(o, "/", cap); cat(o, b[0] ? b : "juego", cap);
}
/* el resumen de una carpeta ya hecha (la linea "resumen:" de mapa.txt) */
static int dc_lee_resumen(void)
{
    char m[320]; dc_completa(m, sizeof m, "mapa.txt");
    uint32_t n = 0; char *t = vfs_read_alloc(m, &n);
    if (!t) return 0;
    const char *p = 0; for (uint32_t i = 0; i + 8 < n; i++) if ((i == 0 || t[i - 1] == '\n') && empieza_por(t + i, "resumen:")) { p = t + i + 8; break; }
    int ok = 0;
    if (p) { for (int i = 0; i < 14; i++) { while (*p == ' ') p++; uint32_t v = 0; while (*p >= '0' && *p <= '9') v = v * 10 + (uint32_t)(*p++ - '0'); g_dc.cuenta[i] = v; } ok = 1; }
    kfree(t);
    return ok;
}
static void dc_lee_previa(void)
{
    if (g_dc.prev) { kfree(g_dc.prev); g_dc.prev = 0; }
    char m[320]; dc_completa(m, sizeof m, "vista_previa.png");
    uint32_t n = 0; char *t = vfs_read_alloc(m, &n);
    if (!t) return;
    uint32_t *px = 0; int w = 0, h = 0;
    if (!jc_dec((const uint8_t *)t, n, 320, 180, &px, &w, &h)) { g_dc.prev = px; g_dc.pw = w; g_dc.ph = h; }
    kfree(t);
}

/* ---------------------------------------------------------------- el trabajo */
#ifdef DECO_REMOTO
#include "usermode.h"
#include "thread.h"
#define DBAR() __asm__ volatile ("" ::: "memory")
struct dc_remoto { struct sbx_call c; struct uregion sh; int idx; struct deco_ctl *ctl; uint8_t *arch; uint32_t arch_n; char arch_ruta[100]; };
static void dc_sh(struct dc_remoto *x, uint32_t off, uint8_t *p, uint32_t n, int escribe)
{
    while (n) {
        uint32_t k = off >> 12, o = off & 0xFFFu, c = 4096u - o; if (c > n) c = n;
        if (k >= x->sh.npages || !x->sh.frames[k]) return;
        uint8_t *f = (uint8_t *)(uintptr_t)x->sh.frames[k] + o;
        if (escribe) memcpy(f, p, c); else memcpy(p, f, c);
        off += c; p += c; n -= c;
    }
}
/* una peticion del proceso; 0 bien, <0 no tiene sentido (se para) */
static int dc_atiende(struct dc_remoto *x)
{
    struct deco_ctl *C = x->ctl;
    uint32_t que = C->que, off = C->off, len = C->len, total = C->total;
    char ruta[100]; memcpy(ruta, (const void *)C->ruta, sizeof ruta); ruta[sizeof ruta - 1] = 0;
    DBAR();
    int32_t res = 0;
    switch (que) {
    case DECO_P_ESCRIBE:
        if (!dc_ruta_ok(ruta) || len > DECO_BUF_MAX || total > DECO_ARCH_MAX || off > total || len > total - off) return -1;
        if (off == 0) { if (x->arch) kfree(x->arch); x->arch = (uint8_t *)kmalloc(total ? total : 1); x->arch_n = total; cpy(x->arch_ruta, ruta, sizeof x->arch_ruta); if (!x->arch) { res = -1; break; } }
        else if (!x->arch || x->arch_n != total || !iguales(x->arch_ruta, ruta)) return -1;
        dc_sh(x, DECO_BUF_OFF, x->arch + off, len, 0);
        if (off + len == total) { res = dc_guarda(ruta, x->arch, total); kfree(x->arch); x->arch = 0; }
        break;
    case DECO_P_LEE: {
        if (!dc_ruta_ok(ruta)) return -1;
        char full[320]; dc_completa(full, sizeof full, ruta);
        int t = vfs_size(full);
        if (t < 0) { res = -1; break; }
        if ((uint32_t)t > DECO_ARCH_MAX || off > (uint32_t)t) { res = -1; break; }
        uint32_t k = (uint32_t)t - off > DECO_BUF_MAX ? DECO_BUF_MAX : (uint32_t)t - off;
        uint8_t *b = (uint8_t *)kmalloc(k ? k : 1); if (!b) { res = -1; break; }
        int lr = k ? vfs_read_at(full, off, b, k) : 0;
        if (lr == (int)k) dc_sh(x, DECO_BUF_OFF, b, k, 1);
        kfree(b);
        C->total = (uint32_t)t; res = lr == (int)k ? (int32_t)k : -1;
        break; }
    case DECO_P_FASE: if (off < DECO_F_N && len <= 100) { g_dc.fase = (int)off; g_dc.pct = (int)len; } break;
    case DECO_P_PREVIA: break;                                         /* la vista previa se lee del PNG de la carpeta */
    default: return -1;
    }
    C->res = res;
    return 0;
}
static int dc_corre(const uint8_t *rom, uint32_t rn, const char *ficha)
{
    uint32_t fn = ficha ? sl(ficha) : 0, bn = rn ? g_dc_bios_n : 0, len = (uint32_t)sizeof(struct deco_req) + rn + fn + bn;
    uint8_t *buf = (uint8_t *)kmalloc(len);
    struct dc_remoto *x = (struct dc_remoto *)kmalloc(sizeof *x);
    if (!buf || !x) { if (buf) kfree(buf); if (x) kfree(x); cpy(g_dc.err, "Sin memoria", sizeof g_dc.err); return DECO_E_MEMORIA; }
    memset(x, 0, sizeof *x);
    struct deco_req *q = (struct deco_req *)buf; memset(q, 0, sizeof *q);
    q->op = (uint32_t)g_dc.op; q->sis = (uint32_t)g_dc.sis; q->rom_n = rn; q->ficha_n = fn; q->bios_n = bn; cpy(q->nombre, g_dc.titulo, sizeof q->nombre);
    if (rn) memcpy(buf + sizeof *q, rom, rn);
    if (fn) memcpy(buf + sizeof *q + rn, ficha, fn);
    if (bn) memcpy(buf + sizeof *q + rn + fn, g_dc_bios, bn);           /* SOMA_785 */
    sbx_prepare(&x->c, 0, buf, len, g_dc.op >= DECO_OP_NEO_NUEVO ? SBX_HEAP_TOPE : DECO_HEAP);   /* SOMA_1408 */
    x->idx = sbx_lanza_ex(&x->c, "deconstructor", _binary_decosvc_elf_start, (size_t)(_binary_decosvc_elf_end - _binary_decosvc_elf_start),
                          0x7FFFFFFFu, 1u << SYS_SLEEP, &x->sh, DECO_SH_VA, DECO_SH_PAGES, SBX_L_AVISO);
    kfree(buf);
    if (x->idx < 0) { kfree(x); cpy(g_dc.err, "No se pudo arrancar el Deconstructor aislado.", sizeof g_dc.err); return DECO_E_MEMORIA; }
    x->ctl = (struct deco_ctl *)(uintptr_t)x->sh.frames[0];
    struct deco_ctl *C = x->ctl;
    int r = DECO_E_FORMATO, roto = 0; uint32_t spin = 0;
    for (;;) {
        DBAR();
        int vivo = usermode_proc_alive(x->idx);
        if (C->pide != C->hecho) {
            uint32_t p = C->pide;
            if (C->magic != DECO_MAGIC || C->version != DECO_VERSION || dc_atiende(x)) { roto = 1; break; }
            DBAR(); C->hecho = p; usermode_avisa(x->idx); spin = 0;
            continue;
        }
        if (C->estado == DECO_EST_ACABADO || !vivo) break;
        if (g_dc.cancelar && !C->cancelar) { C->cancelar = 1; usermode_avisa(x->idx); }
        if (C->cancelar && ++spin > 200000) break;
        if (spin < 64) { thread_yield(); spin++; } else thread_sleep(1);
    }
    DBAR();
    if (C->estado == DECO_EST_ACABADO && C->magic == DECO_MAGIC && !roto) {
        r = C->resultado; if (r > 0 || r < DECO_E_BIOS) r = DECO_E_FORMATO;
        char t[sizeof C->err]; memcpy(t, C->err, sizeof t); t[sizeof t - 1] = 0; cpy(g_dc.err, t, sizeof g_dc.err);
        if (g_dc.op != 2) for (int i = 0; i < 16; i++) g_dc.cuenta[i] = C->cuenta[i];   /* al reconstruir, el resumen es el de la carpeta */
        g_dc.identica = C->identica != 0; g_dc.cambios = C->cambios; g_dc.archivos = C->archivos; g_dc.bytes = C->bytes;
        char rn2[64]; memcpy(rn2, C->rom_nombre, sizeof rn2); rn2[63] = 0; cpy(g_dc.rom_nombre, rn2, sizeof g_dc.rom_nombre);
    } else if (g_dc.cancelar) r = DECO_E_CANCELA;
    else { r = DECO_E_FORMATO; cpy(g_dc.err, g_dc.op > 2 ? "El montaje se ha roto en su proceso aislado (el resto del sistema sigue bien)." : "Esta ROM ha roto el Deconstructor aislado (el resto del sistema sigue bien).", sizeof g_dc.err); }
    sbx_termina(&x->c, x->idx, &x->sh);
    if (x->arch) kfree(x->arch);
    kfree(x);
    return r;
}
#else
static int dc_es_escribe(void *ctx, const char *ruta, const uint8_t *d, uint32_t n) { (void)ctx; return dc_guarda(ruta, d, n); }
static int dc_es_lee(void *ctx, const char *ruta, uint8_t **d)
{
    (void)ctx; if (!dc_ruta_ok(ruta)) return -1;
    char full[320]; dc_completa(full, sizeof full, ruta);
    uint32_t n = 0; char *t = vfs_read_alloc(full, &n);
    if (!t) return -1;
    *d = (uint8_t *)t; return (int)n;
}
static int dc_es_trozo(void *c, const char *ruta, uint32_t off, uint8_t *b, uint32_t n, uint32_t *total)   /* SOMA_1408_NEOGEO_PROYECTO */
{
    (void)c; if (!dc_ruta_ok(ruta)) return -1;
    char full[320]; dc_completa(full, sizeof full, ruta); int t = vfs_size(full); if (t < 0 || off > (uint32_t)t) return -1;
    *total = (uint32_t)t; if (n > (uint32_t)t - off) n = (uint32_t)t - off;
    return !n ? 0 : vfs_read_at(full, off, b, n) == (int)n ? (int)n : -1;
}
static void dc_es_fase(void *ctx, int f, int p) { (void)ctx; g_dc.fase = f; g_dc.pct = p; }
static int dc_es_cancela(void *ctx) { (void)ctx; return g_dc.cancelar; }
static const uint8_t *dc_pide_bios(const char *nombre, uint32_t *n)   /* SOMA_784: C-BIOS para el MSX; SOMA_785: la del jugador */
{
    const uint8_t *b = emu_bios_libre(nombre, n);
    if (b) return b;
    if (g_dc_bios_n) { *n = g_dc_bios_n; return g_dc_bios; }                /* SOMA_787: la que haya buscado dc_trabaja (ColecoVision o Neo Geo) */
    return 0;
}
static int dc_corre(const uint8_t *rom, uint32_t rn, const char *ficha)
{
    struct deco_es es = { 0, dc_es_escribe, dc_es_lee, dc_es_fase, dc_es_cancela, dc_es_trozo };
    struct deco_res r; memset(&r, 0, sizeof r);
    deco_pide_bios = dc_pide_bios;
    int x = g_dc.op == 3 ? neo_proy_nuevo(&es, g_dc.titulo, ficha, &r, g_dc.err, sizeof g_dc.err) : g_dc.op > 3 ? neo_proy_hace(g_dc.op, &es, &r, g_dc.err, sizeof g_dc.err)   /* SOMA_1408 */
          : g_dc.op == 1 ? deco_deshace(g_dc.sis, rom, rn, g_dc.titulo, ficha, &es, &r, g_dc.err, sizeof g_dc.err) : deco_rehace(&es, &r, g_dc.err, sizeof g_dc.err);
    uint32_t v[] = { r.codigo_archivos, r.instrucciones, r.datos, r.graficos, r.tiles_rom, r.tiles_vistos, r.tiles_fuera, r.sprites, r.fondos, r.paletas, r.musicas, r.ondas, r.ejecutado, r.rom_tam };
    if (g_dc.op != 2) for (uint32_t i = 0; i < 14; i++) g_dc.cuenta[i] = v[i];
    g_dc.identica = r.identica; g_dc.cambios = r.cambios; g_dc.archivos = r.archivos; g_dc.bytes = r.bytes; cpy(g_dc.rom_nombre, r.rom_nombre, sizeof g_dc.rom_nombre);
    deco_res_libera(&r);
    return x;
}
#endif
static void dc_trabaja(void)
{
    g_dc.r = 0; g_dc.err[0] = 0;
    if (g_dc.op == 1) {
        (void)vfs_unid_mkdir(g_dc.carpeta);
        g_dc.fase = DECO_F_LEE; g_dc.pct = 0;
        uint32_t n = 0; char *rom = vfs_read_alloc(g_dc.rom, &n);
        if (!rom) { g_dc.r = DECO_E_LEE; cpy(g_dc.err, "No se puede leer la ROM.", sizeof g_dc.err); return; }
        char ficha[1400]; ficha[0] = 0;
        if (g_dc.cat >= 0) {
            const struct jt_juego *j = jt_juego(g_dc.cat);
            cat(ficha, "titulo en la juegoteca: ", sizeof ficha); cat(ficha, j->titulo, sizeof ficha); cat(ficha, "\n", sizeof ficha);
            if (j->anio) { cat(ficha, "anio: ", sizeof ficha); num(ficha, sizeof ficha, j->anio); cat(ficha, "\n", sizeof ficha); }
            if (j->desarrolla[0]) { cat(ficha, "desarrolla: ", sizeof ficha); cat(ficha, j->desarrolla, sizeof ficha); cat(ficha, "\n", sizeof ficha); }
            if (j->edita[0]) { cat(ficha, "edita: ", sizeof ficha); cat(ficha, j->edita, sizeof ficha); cat(ficha, "\n", sizeof ficha); }
            if (j->genero[0]) { cat(ficha, "genero: ", sizeof ficha); cat(ficha, j->genero, sizeof ficha); cat(ficha, "\n", sizeof ficha); }
            const struct jt_libre *lb = jt_libre(j->libre);
            if (lb) { cat(ficha, "licencia: ", sizeof ficha); cat(ficha, lb->licencia, sizeof ficha); cat(ficha, " (", sizeof ficha); cat(ficha, lb->autor, sizeof ficha); cat(ficha, ")\n", sizeof ficha); }
            if (j->sinopsis[0]) { cat(ficha, "sinopsis: ", sizeof ficha); cat(ficha, j->sinopsis, sizeof ficha); cat(ficha, "\n", sizeof ficha); }
        }
        if (g_dc.sis == DECO_CV || g_dc.sis == DECO_NG) {              /* SOMA_785_DECO_CV: la BIOS de la ColecoVision, como al jugar; SOMA_787: o la de la Neo Geo */
            char bp[220]; int var = 0; uint32_t quiere = g_dc.sis == DECO_CV ? 8192u : 0x20000u;
            if (busca_bios(g_dc.sis == DECO_CV ? &EMU_CV : &EMU_NG, 1, g_dc.rom, bp, sizeof bp, &var) > 0) { uint32_t bn = 0; char *b = vfs_read_alloc(bp, &bn); if (b && bn == quiere) { g_dc_bios = (uint8_t *)b; g_dc_bios_n = bn; } else if (b) kfree(b); }
        }
        if (g_dc.sis == DECO_C64) {                                    /* SOMA_791_DECO_C64: el KERNAL, el BASIC y los caracteres, seguidos */
            uint8_t *b = (uint8_t *)kmalloc(20480); uint32_t bn = 0;
            static const uint32_t TAM[3] = { 8192, 8192, 4096 };
            for (uint32_t id = 1; b && id <= 3 && bn == (id == 1 ? 0u : id == 2 ? 8192u : 16384u); id++) {
                char bp[220]; int var = 0; uint32_t pn = 0;
                if (busca_bios(&EMU_C64, id, g_dc.rom, bp, sizeof bp, &var) <= 0) break;
                char *p = vfs_read_alloc(bp, &pn);
                if (p && pn == TAM[id - 1]) { memcpy(b + bn, p, pn); bn += pn; }
                if (p) kfree(p);
            }
            if (b && bn >= 8192) { g_dc_bios = b; g_dc_bios_n = bn; } else if (b) kfree(b);
        }
        if (g_dc.sis == DECO_CPC) {                                    /* SOMA_792_DECO_CPC: el sistema, AMSDOS y el BASIC aparte, con sus largos delante */
            uint8_t *b = (uint8_t *)kmalloc(12 + 32768 + 16384 + 16384); uint32_t bn = 12;
            for (uint32_t id = 1; b && id <= 3; id++) {
                char bp[220]; int var = 0; uint32_t pn = 0; char *p = 0;
                if (busca_bios(&EMU_CPC, id, g_dc.rom, bp, sizeof bp, &var) > 0) p = vfs_read_alloc(bp, &pn);
                if (!p || pn < 16384 || pn > 32768 || (id > 1 && pn != 16384)) pn = 0;
                if (pn) memcpy(b + bn, p, pn);
                b[(id - 1) * 4] = (uint8_t)pn; b[(id - 1) * 4 + 1] = (uint8_t)(pn >> 8); b[(id - 1) * 4 + 2] = (uint8_t)(pn >> 16); b[(id - 1) * 4 + 3] = 0;
                bn += pn;
                if (p) kfree(p);
            }
            if (b && bn > 12 + 16383 && (b[0] | b[1] << 8 | b[2] << 16)) { g_dc_bios = b; g_dc_bios_n = bn; } else if (b) kfree(b);
        }
        if (g_dc.sis == DECO_MD) {                                     /* SOMA_907_DECO_RECORRIDO: tus partidas, a la carpeta (partidas/NN.est) */
            char b[40]; md_base(g_dc.rom, b, sizeof b);
            static const char *const EXT[] = { ".e9", ".e0", ".e1", ".e2", ".e3", ".e4", ".e5", ".e6", ".e7", ".e8" };
            uint32_t k = 0;
            for (uint32_t i = 0; i < 10u + REC_N && k < 99; i++) {
                char e[6]; if (i < 10) cpy(e, EXT[i], sizeof e); else { e[0] = '.'; e[1] = 'r'; e[2] = (char)('0' + (i - 10) / 10); e[3] = (char)('0' + (i - 10) % 10); e[4] = 0; }
                char ru[200]; ru[0] = 0; cat(ru, EMU_MD.carpeta, sizeof ru); cat(ru, "/", sizeof ru); cat(ru, b, sizeof ru); cat(ru, e, sizeof ru);
                uint32_t pn = 0; char *pd = vfs_read_alloc(ru, &pn);
                if (pd && pn) { char rel[24] = "partidas/00.est"; rel[9] = (char)('0' + k / 10); rel[10] = (char)('0' + k % 10); if (!dc_guarda(rel, (const uint8_t *)pd, pn)) k++; }
                if (pd) kfree(pd);
            }
            g_dc.partidas = k;
        }
        g_dc.r = dc_corre((const uint8_t *)rom, n, ficha);
        if (g_dc_bios) { kfree(g_dc_bios); g_dc_bios = 0; g_dc_bios_n = 0; }
        kfree(rom);
        if (!g_dc.r) { g_dc.hecho = 1; g_dc.rehecha = 0; dc_lee_previa(); }
    } else if (g_dc.op > 2) {                                           /* SOMA_1408_NEOGEO_PROYECTO */
        (void)vfs_unid_mkdir(g_dc.carpeta);
        g_dc.r = dc_corre(0, 0, g_dc.op == 3 && g_dc.plantilla[0] ? g_dc.plantilla : 0);
    } else {
        g_dc.fase = DECO_F_MONTA; g_dc.pct = 0;
        int x = dc_corre(0, 0, 0);
        g_dc.rehecha = 1; g_dc.rehecha_r = x; g_dc.rehecha_id = g_dc.identica; g_dc.rehecha_cambios = g_dc.cambios; cpy(g_dc.rehecha_err, g_dc.err, sizeof g_dc.rehecha_err);
        g_dc.r = 0; g_dc.err[0] = 0;
    }
}
#ifndef WEB_HOST_TEST
static void dc_hilo(void *a) { (void)a; dc_trabaja(); __atomic_store_n(&g_dc.estado, 2, __ATOMIC_RELEASE); }
#endif
static int dc_empieza(int op)
{
    if (g_dc.estado == 1) { avisa("El Deconstructor ya est\303\241 trabajando."); return 0; }
    g_dc.op = op; g_dc.cancelar = 0; g_dc.fase = op == 1 ? DECO_F_LEE : DECO_F_MONTA; g_dc.pct = 0; g_dc.estado = 1;
#ifdef WEB_HOST_TEST
    dc_trabaja(); g_dc.estado = 2;
#else
    if (!thread_create("deconstructor", dc_hilo, 0)) { g_dc.estado = 0; avisa_t("No se pudo arrancar el Deconstructor.", 1); return 0; }
#endif
    return 1;
}
/* abre la vista con una ROM (de la biblioteca: k >= 0); si su carpeta no existe y se pide, empieza */
static int dc_abre_rom(const char *ruta, const char *ti, int consola, int catk, int k, int empezar)
{
    if (!dc_vale(consola)) { avisa_t("De momento se pueden deconstruir los juegos de Game Boy, Game Boy Color, Mega Drive, NES, Master System, Game Gear, Super Nintendo, PC Engine, Game Boy Advance, Atari 2600, Atari 7800, SG-1000, MSX, ColecoVision, Neo Geo (.neo), WonderSwan (la normal y la Color), Lynx, 32X, Commodore 64, Amstrad CPC y Neo Geo Pocket.", 1); return 0; }
    if (g_dc.estado == 1) { g_modo = MO_DECO; return 1; }
    if (!iguales(g_dc.rom, ruta)) { if (g_dc.prev) kfree(g_dc.prev); memset(&g_dc, 0, sizeof g_dc); }
    cpy(g_dc.titulo, ti, sizeof g_dc.titulo); cpy(g_dc.rom, ruta, sizeof g_dc.rom);
    g_dc.consola = consola; g_dc.sis = dc_sis(consola); g_dc.cat = catk; g_dc.lib = k;
    dc_carpeta_de(ti, g_dc.carpeta, sizeof g_dc.carpeta);
    g_modo = MO_DECO; if (g_jugando) g_pausa = 1;
    if (dc_lee_resumen()) { g_dc.hecho = 1; if (!g_dc.prev) dc_lee_previa(); return 1; }
    g_dc.hecho = 0;
    return empezar ? dc_empieza(1) : 1;
}
static int dc_abre(int k, int empezar)
{
    if (k < 0 || k >= g_nlib) return 0;
    char tmp[96]; const char *ti = lib_titulo(k, tmp, sizeof tmp);
    return dc_abre_rom(g_lib[k].ruta, ti, g_lib[k].jt, g_lib[k].cat, k, empezar);
}
/* en cada tick: el avance y el final */
static int dc_tick(void)
{
    int r = 0;
    if (g_dc.fase != g_dc.visto_fase || g_dc.pct != g_dc.visto_pct) { g_dc.visto_fase = g_dc.fase; g_dc.visto_pct = g_dc.pct; r = g_modo == MO_DECO; }
    if (!g_dc.estudio && __atomic_load_n(&g_dc.estado, __ATOMIC_ACQUIRE) == 2) {
        g_dc.estado = 3; r = 1;
        if (g_dc.op > 2) {                                              /* SOMA_1408 */
            if (g_dc.r) avisa_t(g_dc.err[0] ? g_dc.err : "No se pudo montar.", 1);
            else if (g_dc.jugar) { char ru[320]; dc_completa(ru, sizeof ru, NEO_PROY_NEO); md_app_abre(ru); }
            else avisa("Montado.");
        } else if (g_dc.op == 1) {
            if (!g_dc.r) avisa("Deconstruido: la carpeta vuelve a dar la misma ROM.");
            else if (g_dc.r == DECO_E_CANCELA) avisa("Deconstrucci\303\263n cancelada.");
            else avisa_t(g_dc.err[0] ? g_dc.err : "No se pudo deconstruir.", 1);
        } else {
            if (g_dc.rehecha_r) avisa_t(g_dc.rehecha_err[0] ? g_dc.rehecha_err : "No se pudo reconstruir.", 1);
            else avisa(g_dc.rehecha_id ? "Reconstruida: id\303\251ntica a la original." : "Reconstruida con tus cambios.");
        }
    }
    return r;
}
static void dc_accion(int a)
{
    switch (a) {
    case A_DECO: if (g_sel >= 0 && g_sel < g_nit && g_it[g_sel].lib >= 0) dc_abre(g_it[g_sel].lib, 1); break;
    case A_DECO_VOLVER: g_modo = g_sel >= 0 && g_sel < g_nit ? MO_FICHA : MO_BIBLIO; break;
    case A_DECO_PARA: g_dc.cancelar = 1; avisa("Parando\342\200\246"); break;
    case A_DECO_CARPETA: abre_archivos(g_dc.carpeta); { char m[260]; m[0] = 0; cat(m, "Abierta ", sizeof m); cat(m, g_dc.carpeta, sizeof m); cat(m, " en Archivos.", sizeof m); avisa(m); } break;
    case A_DECO_REHACE: if (g_dc.hecho) dc_empieza(2); break;
    case A_DECO_OTRA: if (g_dc.estado != 1) { (void)vfs_unid_borrar_rec(g_dc.carpeta); g_dc.hecho = 0; g_dc.rehecha = 0; if (g_dc.prev) { kfree(g_dc.prev); g_dc.prev = 0; } dc_empieza(1); } break;
    case A_DECO_ESTUDIO: { const char *q = g_dc.carpeta, *z = q; for (; *q; q++) if (*q == '/') z = q + 1; char n[96] = "*"; cat(n, z, sizeof n); abre_estudio(n); break; }   /* SOMA_1434_NEOGEO_DESMONTADO: ver neo_est_des.inc */
    case A_DECO_JUEGA: if (g_dc.rehecha && !g_dc.rehecha_r) { char r[320]; dc_completa(r, sizeof r, g_dc.rom_nombre); md_app_abre(r); } break;
    }
}

/* ---------------------------------------------------------------- la vista */
static void dc_tarjeta(int x, int y, int w, const char *titulo, const char *linea, uint32_t col)
{
    fb_fill_rrect_aa(x, y, w, 62, 10, 0xFF111A2Au);
    fb_fill_rrect_aa(x, y, 4, 62, 2, 0xFF000000u | col);
    tx(x + 16, y + 8, 22, titulo, 14, K_TXT, WF_BOLD);
    txc(x + 16, y + 32, w - 24, 22, linea, 12, K_DIM, 0);
}
static void pinta_deco(int x, int y, int w, int h)
{
    fb_gradient_v(x, y, w, h, 0x00111827u, 0x00090C12u);
    int cx = x + 30, yy = y + 18;
    ibtn(cx, yy, 0, I_ATRAS, "Volver", "Volver a la ficha (Esc)", 0, A_DECO_VOLVER, 0);
    tx(cx + 120, yy, 30, "El Deconstructor", 20, K_TXT, WF_BOLD);
    {   char t[200]; t[0] = 0; cat(t, g_dc.titulo, sizeof t); cat(t, "  \302\267  ", sizeof t); cat(t, g_dc.consola >= 0 && g_dc.consola < JT_N ? jt_consola(g_dc.consola)->nombre : "", sizeof t);
        txc(cx + 120 + tw("El Deconstructor", 20, WF_BOLD) + 20, yy, w - 360, 30, t, 14, K_ACC2, 0); }
    yy += 50;
    if (g_dc.estado == 1) {                                             /* trabajando: las fases */
        int fw = w - 60 > 620 ? 620 : w - 60, fx = x + (w - fw) / 2;
        txcen(x, yy, w, 26, g_dc.op == 1 ? "Desmontando el juego: se juega solo un rato, y se explora por ramas, para ver su c\303\263digo y sus gr\303\241ficos y o\303\255r su m\303\272sica." : "Volviendo a montar la ROM con lo que hay en la carpeta.", 13, K_DIM, 0);
        yy += 40;
        int desde = g_dc.op == 1 ? DECO_F_LEE : DECO_F_MONTA, hasta = g_dc.op == 1 ? DECO_F_GUARDA : DECO_F_MONTA;
        for (int f = desde; f <= hasta; f++) {
            int hecha = f < g_dc.fase, ahora = f == g_dc.fase;
            fb_fill_rrect_aa(fx, yy, fw, 38, 8, ahora ? 0xFF16243Au : 0xFF101826u);
            icono(hecha ? I_VISTO : ahora ? I_ADELANTE : I_MENOS, fx + 12, yy + 10, 18, hecha ? 0x0034D399u : ahora ? K_ACC2 : K_DIM);
            tx(fx + 40, yy + 4, 30, DC_FASES[f], 14, hecha || ahora ? K_TXT : K_DIM, ahora ? WF_BOLD : 0);
            if (ahora) {
                int bw = 160, bx = fx + fw - bw - 14;
                fb_fill_rrect_aa(bx, yy + 15, bw, 8, 4, 0xFF1F2937u);
                fb_fill_rrect_aa(bx, yy + 15, bw * (g_dc.pct > 100 ? 100 : g_dc.pct) / 100 + 1, 8, 4, 0xFF38BDF8u);
            }
            yy += 44;
        }
        yy += 10;
        ibtn(x + (w - 150) / 2, yy, 150, I_CERRAR, "Cancelar", "Parar el Deconstructor", 0, A_DECO_PARA, 0);
        return;
    }
    if (!g_dc.hecho) {                                                  /* sin carpeta: error o a punto de empezar */
        if (g_dc.err[0]) { fb_fill_rrect_aa(x + 30, yy, w - 60, 60, 10, 0xFF3B1111u); txc(x + 50, yy + 8, w - 100, 44, g_dc.err, 13, 0x00FCA5A5u, 0); yy += 76; }
        ibtn(x + (w - 220) / 2, yy, 220, I_CREA, "Deconstruir", "Sacar el c\303\263digo, los gr\303\241ficos y la m\303\272sica a una carpeta", 0, A_DECO_OTRA, 0);
        return;
    }
    /* hecho: la vista previa y lo que salio */
    int pw = 2 * 320, ph = 2 * 180;
    if (pw > (w - 90) / 2) { pw = (w - 90) / 2; ph = pw * 180 / 320; }
    int px = x + 30, py = yy;
    fb_fill_rrect_aa(px - 2, py - 2, pw + 4, ph + 4, 10, 0xFF1F2937u);
    if (g_dc.prev && g_dc.pw > 0 && g_dc.ph > 0) fb_blit_scale(px, py, pw, ph, g_dc.prev, g_dc.pw, g_dc.ph, g_dc.pw);
    else txcen(px, py + ph / 2 - 12, pw, 24, "Sin vista previa", 13, K_DIM, 0);
    int rx = px + pw + 30, rw = x + w - 30 - rx, cw = (rw - 12) / 2;
    if (cw < 160) { rx = px; rw = w - 60; cw = (rw - 12) / 2; py += ph + 20; } else py = yy;
    const uint32_t *k = g_dc.cuenta;
    char l[120];
#define LIN(...) do { l[0] = 0; __VA_ARGS__; } while (0)
    LIN(num(l, sizeof l, (int)k[0]); cat(l, k[0] == 1 ? " archivo \302\267 " : " archivos \302\267 ", sizeof l); num(l, sizeof l, (int)k[1]); cat(l, " instrucciones", sizeof l);
        if (k[13]) { cat(l, " \302\267 ", sizeof l); num(l, sizeof l, (int)((uint64_t)k[12] * 100u / k[13])); cat(l, "% ejecutado", sizeof l); });   /* SOMA_774 (cobertura.txt) */
    dc_tarjeta(rx, py, cw, "C\303\263digo", l, 0x38BDF8u);
    LIN(num(l, sizeof l, (int)k[3]); cat(l, " regiones \302\267 ", sizeof l); num(l, sizeof l, (int)k[4]); cat(l, " tiles editables", sizeof l));
    dc_tarjeta(rx + cw + 12, py, cw, "Gr\303\241ficos", l, 0xA78BFAu);
    LIN(num(l, sizeof l, (int)k[7]); cat(l, " sprites \302\267 ", sizeof l); num(l, sizeof l, (int)k[8]); cat(l, " fondos", sizeof l));
    dc_tarjeta(rx, py + 72, cw, "Sprites y fondos", l, 0xF472B6u);
    LIN(num(l, sizeof l, (int)k[9]); cat(l, " paletas \302\267 ", sizeof l); num(l, sizeof l, (int)k[11]); cat(l, " ondas", sizeof l));
    dc_tarjeta(rx + cw + 12, py + 72, cw, "Paletas y ondas", l, 0xFBBF24u);
    LIN(num(l, sizeof l, (int)k[10]); cat(l, k[10] == 1 ? " escena (VGM y WAV)" : " escenas (VGM y WAV)", sizeof l));
    dc_tarjeta(rx, py + 144, cw, "M\303\272sica", l, 0x34D399u);
    LIN(num(l, sizeof l, (int)k[6]); cat(l, k[6] == 1 ? " tile comprimido o generado" : " tiles comprimidos o generados", sizeof l));
    dc_tarjeta(rx + cw + 12, py + 144, cw, "Fuera de la ROM", l, 0x94A3B8u);
    int by = py + 220;
    fb_fill_rrect_aa(rx, by, rw, 34, 8, 0xFF0F2A1Fu);
    icono(I_VISTO, rx + 12, by + 8, 18, 0x0034D399u);
    txc(rx + 40, by + 2, rw - 50, 30, "Ida y vuelta comprobada: la carpeta vuelve a dar la misma ROM", 12, 0x0086EFACu, 0);
    by += 44;
    txc(rx, by, rw, 22, g_dc.carpeta, 12, K_DIM, 0); by += 30;
    int bx = rx;
    bx += ibtn(bx, by, 0, I_CARPETA, "Abrir la carpeta", "Ver la carpeta en Archivos", 0, A_DECO_CARPETA, 0) + 10;
    bx += ibtn(bx, by, 0, I_CHIP, "Reconstruir la ROM", "Montar la ROM con lo que hay en la carpeta (con tus cambios)", 0, A_DECO_REHACE, 0x0086EFACu) + 10;
    bx += ibtn(bx, by, 0, I_REINICIA, "Deconstruir otra vez", "Borrar la carpeta (y tus cambios) y hacerla de nuevo", 0, A_DECO_OTRA, 0) + 10;
    by += 44;
    if (g_dc.consola == JT_NG) { ibtn(rx, by, 0, I_CREA, "Abrir en Crear juegos", "Jugarlo, verlo por dentro y cambiar sus dibujos y su programa, en el estudio de Neo Geo", 0, A_DECO_ESTUDIO, K_ACC2); by += 44; }   /* SOMA_1434 */
    if (g_dc.rehecha) {
        if (g_dc.rehecha_r) { fb_fill_rrect_aa(rx, by, rw, 48, 8, 0xFF3B1111u); txc(rx + 12, by + 4, rw - 24, 40, g_dc.rehecha_err, 12, 0x00FCA5A5u, 0); }
        else {
            char m[200]; m[0] = 0;
            cat(m, g_dc.rehecha_id ? "Reconstruida: id\303\251ntica a la original (" : "Reconstruida con tus cambios (", sizeof m); cat(m, g_dc.rom_nombre, sizeof m); cat(m, ")", sizeof m);
            if (!g_dc.rehecha_id && g_dc.rehecha_cambios) { cat(m, ", ", sizeof m); num(m, sizeof m, (int)g_dc.rehecha_cambios); cat(m, " trozos de sprites y fondos", sizeof m); }
            txc(rx, by, rw, 26, m, 13, g_dc.rehecha_id ? 0x0086EFACu : K_ACC2, 0);
            ibtn(rx, by + 32, 0, I_PLAY, "Jugar la reconstruida", "Abrir la ROM reconstruida", 0, A_DECO_JUEGA, 0x0086EFACu);
        }
    }
#undef LIN
}

/* ---------------------------------------------------------------- en la Terminal */
static int dc_busca_lib(const char *q)
{
    if (!*q) return g_sel >= 0 && g_sel < g_nit ? g_it[g_sel].lib : -1;
    int mejor = -1, mp = 0;
    for (int k = 0; k < g_nlib; k++) {
        if (!dc_vale(g_lib[k].jt)) continue;
        char tmp[96]; char a[160], b[160];
        jt_normaliza(lib_titulo(k, tmp, sizeof tmp), a, sizeof a); jug_normaliza(q, b, sizeof b);
        int p = jug_puntua(b, a);
        if (iguales(g_lib[k].ruta, q)) p = 2000;
        if (p > mp) { mp = p; mejor = k; }
    }
    return mp >= JUG_VALE ? mejor : -1;
}
static int dc_ordenes(const char *args, char *out, uint32_t max, uint32_t *pp)
{
    const char *r;
    if ((r = palabra(args, "deconstruye"))) {
        lib_asegura();   /* SOMA_737: la lista, sin buscar */
        int k = dc_busca_lib(r), ok;
        int ext = r[0] == '/' ? (acaba(r, ".gbc") ? JT_GBC : acaba(r, ".gb") ? JT_GB : acaba(r, ".md") || acaba(r, ".bin") || acaba(r, ".gen") ? JT_MD : acaba(r, ".nes") ? JT_NES : acaba(r, ".sms") ? JT_SMS : acaba(r, ".gg") ? JT_GG : acaba(r, ".sfc") || acaba(r, ".smc") ? JT_SNES : acaba(r, ".pce") ? JT_PCE : acaba(r, ".gba") ? JT_GBA : acaba(r, ".a26") ? JT_A26 : acaba(r, ".sg") || acaba(r, ".sc") ? JT_SG : acaba(r, ".rom") || acaba(r, ".mx1") ? JT_MSX : acaba(r, ".col") || acaba(r, ".cv") ? JT_CV : acaba(r, ".a78") ? JT_A78 : acaba(r, ".neo") ? JT_NG : acaba(r, ".wsc") ? JT_WSC : acaba(r, ".ws") ? JT_WS : acaba(r, ".lnx") || acaba(r, ".lyx") ? JT_LYNX : acaba(r, ".32x") ? JT_32X : acaba(r, ".crt") || acaba(r, ".prg") || acaba(r, ".t64") || acaba(r, ".d64") ? JT_C64 : acaba(r, ".sna") || acaba(r, ".dsk") ? JT_CPC : acaba(r, ".ngp") ? JT_NGP : acaba(r, ".ngc") || acaba(r, ".npc") ? JT_NGPC : -1) : -1;   /* o una ROM por su ruta (SOMA_777: .nes; SOMA_778: .sms, .gg; SOMA_779: .sfc, .smc; SOMA_780: .pce; SOMA_781: .gba; SOMA_782: .a26; SOMA_783: .sg, .sc; SOMA_784: .rom, .mx1; SOMA_785: .col, .cv; SOMA_786: .a78; SOMA_787: .neo; SOMA_788: .ws, .wsc; SOMA_789: .lnx, .lyx; SOMA_790: .32x; SOMA_791: .crt, .prg, .t64, .d64; SOMA_792: .sna, .dsk; SOMA_793: .ngp, .ngc, .npc) */
        if (k < 0 && (ext < 0 || vfs_size(r) <= 0)) { put(out, max, pp, "No encuentro ese juego entre los tuyos de las consolas que se pueden deconstruir.\n"); return 1; }
        g_sel = -1;
        if (k >= 0) ok = dc_abre(k, 0);
        else { const char *b = r; for (const char *t = r; *t; t++) if (*t == '/') b = t + 1; char ti[96]; cpy(ti, b, sizeof ti); for (int i = (int)sl(ti) - 1; i > 0; i--) if (ti[i] == '.') { ti[i] = 0; break; }
               ok = dc_abre_rom(r, ti, ext, -1, -1, 0); }
        if (!ok) { put(out, max, pp, "Ese juego no se puede deconstruir (de momento, Game Boy, Game Boy Color y Mega Drive).\n"); return 1; }
        if (g_dc.hecho) { (void)vfs_unid_borrar_rec(g_dc.carpeta); g_dc.hecho = 0; }
        dc_empieza(1);
        put(out, max, pp, "Deconstruyendo "); put(out, max, pp, g_dc.titulo); put(out, max, pp, " en "); put(out, max, pp, g_dc.carpeta);
        put(out, max, pp, ". Mira c\303\263mo va con: megadrive deconstructor\n");
        return 1;
    }
    if ((r = palabra(args, "reconstruye"))) {
        lib_asegura();   /* SOMA_737: la lista, sin buscar */
        if (*r) { int k = dc_busca_lib(r); if (k >= 0) dc_abre(k, 0); }
        if (!g_dc.hecho) { put(out, max, pp, "Primero hay que deconstruirlo: megadrive deconstruye <juego>\n"); return 1; }
        dc_empieza(2);
        put(out, max, pp, "Reconstruyendo "); put(out, max, pp, g_dc.titulo); put(out, max, pp, ". Mira c\303\263mo va con: megadrive deconstructor\n");
        return 1;
    }
    if (palabra(args, "deconstructor")) {
        if (g_dc.estado == 1) { char m[160]; m[0] = 0; cat(m, "Trabajando: ", sizeof m); cat(m, DC_FASES[g_dc.fase > 0 && g_dc.fase < DECO_F_N ? g_dc.fase : 1], sizeof m); cat(m, " (", sizeof m); num(m, sizeof m, g_dc.pct); cat(m, " %)\n", sizeof m); put(out, max, pp, m); return 1; }
        if (!g_dc.titulo[0] || g_dc.op > 2) { put(out, max, pp, "El Deconstructor no ha hecho nada todav\303\255a. Uso: megadrive deconstruye <juego> | reconstruye [juego]\n"); return 1; }
        char m[400]; m[0] = 0;
        cat(m, g_dc.titulo, sizeof m); cat(m, ": ", sizeof m);
        if (g_dc.op == 1 && g_dc.r) { cat(m, "error: ", sizeof m); cat(m, g_dc.err, sizeof m); }
        else if (g_dc.hecho) {
            cat(m, "deconstruido en ", sizeof m); cat(m, g_dc.carpeta, sizeof m); cat(m, " (", sizeof m);
            num(m, sizeof m, (int)g_dc.cuenta[1]); cat(m, " instrucciones, ", sizeof m); num(m, sizeof m, (int)g_dc.cuenta[4]); cat(m, " tiles, ", sizeof m);
            num(m, sizeof m, (int)g_dc.cuenta[7]); cat(m, " sprites, ", sizeof m); num(m, sizeof m, (int)g_dc.cuenta[8]); cat(m, " fondos, ", sizeof m);
            num(m, sizeof m, (int)g_dc.cuenta[10]); cat(m, " piezas de m\303\272sica); ida y vuelta comprobada", sizeof m);   /* SOMA_887: escenas y la prueba de sonido */
        }
        if (g_dc.rehecha) {
            cat(m, g_dc.rehecha_r ? "; reconstruir: error: " : g_dc.rehecha_id ? "; reconstruida: id\303\251ntica a la original" : "; reconstruida con cambios", sizeof m);
            if (g_dc.rehecha_r) cat(m, g_dc.rehecha_err, sizeof m);
        }
        cat(m, "\n", sizeof m); put(out, max, pp, m);
        return 1;
    }
    return 0;
}
