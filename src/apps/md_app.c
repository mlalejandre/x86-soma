/* SOMA_372_MEGADRIVE: ver md_app.h */
#include <stdint.h>
#include <stddef.h>
#include "md_app.h"
#include "rueda.h"   /* SOMA_1304_RUEDA */
#include "md_core.h"
#include "emu_sis.h"        /* SOMA_378_MASTER_SYSTEM: varias consolas */
#include "sms.h"
#include "fb.h"
#include "web_font.h"
#include "gui_font.h"
#include "textfield.h"
#include "clipboard.h"
#include "mem.h"
#include "idt.h"
#include "fs.h"
#include "bigfs.h"
#include "bigfs_glue.h"
#include "thread.h"
#include "audio_sys.h"
#include "mandos.h"         /* SOMA_382_MANDOS: mandos USB */
#include "emu_filtro.h"     /* SOMA_695_FILTROS: los modos de imagen */
#include "juegoteca.h"      /* SOMA_696_JUEGOTECA: la enciclopedia y tu coleccion */
#include "papelera.h"       /* SOMA_853_DUPLICADOS: las ROM repetidas de Mi unidad, a la Papelera */
#include "arc.h"            /* SOMA_854_JUEGOTECA_EXPORTA: tu Juegoteca en un .zip */
#include "jt_caratula.h"    /* SOMA_698_CARATULAS */
#include "jt_consolas_img.h"   /* SOMA_739_RAPIDO */
#include "emu_bios_libres.h"   /* SOMA_741_CBIOS */
#include "disco.h"          /* SOMA_715_NEOGEO_CD: los discos (.cue y .iso) */
#include "web_img.h"        /* SOMA_698: las caratulas se decodifican en imgdec (ring 3) */
#include "web_net.h"        /* SOMA_698: y se descargan por netsvc (ring 3) */
#include "mutex.h"
#include "tlscrypto.h"      /* SOMA_721_DESCARGAS: el SHA-256 de los juegos libres */
#include "mdpy.h"           /* SOMA_723_CREADOR_MD: los juegos en Python */
#ifndef WEB_HOST_TEST
#include "unidades.h"       /* SOMA_384_ROMS_USB: Mi unidad (exFAT) y los pendrives */
#include "medios.h"
#include "hora.h"           /* SOMA_696_JUEGOTECA: la fecha de la ultima partida */
#include "smp.h"            /* SOMA_449_CONSOLAS: el cuadro en otro nucleo */
#endif
#if defined(__x86_64__) && !defined(WEB_HOST_TEST)
#define EMU_REMOTO 1        /* SOMA_577_EMULADORES_FUERA: las consolas emulan en un proceso de ring 3 (src/user/emusvc.c) */
#include "sandbox.h"
#include "usermode.h"
#include "emu_abi.h"
extern const uint8_t _binary_emusvc_elf_start[], _binary_emusvc_elf_end[];
#endif
#include "ng_depura.h"      /* SOMA_1419_NEOGEO_DEPURADOR */
#include "ng.h"             /* SOMA_1401_NEOGEO_INSPECTOR: sin el proceso (AArch64), se mide aqui; SOMA_1411: y para saber que hay en una partida (md_atras.inc) */
#include "emu_medida.h"     /* SOMA_759_BANCO_SNES: megadrive medir */
#include "emu_ritmo.h"      /* SOMA_795_RITMO: el ritmo con sonido */
#ifndef WEB_HOST_TEST
#include "sysinfo.h"
#include "arch.h"
#define MED_CICLOS() arch_cycle_counter()                    /* el contador del procesador y cuantos da por milisegundo */
#define MED_POR_MS tsc_ticks_per_ms
#else
#define MED_CICLOS() ((uint64_t)timer_get_uptime_ms() * 1000u)
#define MED_POR_MS 1000u
#endif

extern int keyboard_ctrl_held(void);
extern int keyboard_shift_held(void);

#define K_WIN   0x00090C12u
#define K_BAR   0x00131A27u
#define K_LINE  0x00212B3Bu
#define K_TXT   0x00E5EAF2u
#define K_DIM   0x008592A8u
#define K_ACC   0x00E11D48u          /* el color del icono */
#define K_ACC2  0x0038BDF8u
#define K_RED   0x00EF4444u
#define TB_H 46
#define CONF "/etc/megadrive.conf"
#define FW 512                      /* SOMA_378: el cuadro mas grande que se copia (ancho y alto) */
#define FH 480
#define FREC 48000
#define EMU_PIEZA_MAX_K (8u << 20)   /* SOMA_692: una pieza de la BIOS, como mucho (= EMU_PIEZA_MAX; SOMA_694: neogeo.zip) */
#define EMU_PIEZAS_K 5               /* (= EMU_PIEZAS: en AArch64 y en las pruebas no se incluye emu_abi.h) */

/* ---------------------------------------------------------------- cadenas */
static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cat(char *d, const char *s, int max) { int i = (int)sl(d), j = 0; while (s && s[j] && i + 1 < max) d[i++] = s[j++]; if (max > 0) d[i] = 0; }
static void cpy(char *d, const char *s, int max) { if (max <= 0) return; d[0] = 0; cat(d, s, max); }
static void num(char *d, int max, int64_t v) { char t[24]; int n = 0; uint64_t u = v < 0 ? (uint64_t)(-v) : (uint64_t)v; if (v < 0) cat(d, "-", max); do { t[n++] = (char)('0' + u % 10); u /= 10; } while (u && n < 22); char r[24]; for (int i = 0; i < n; i++) r[i] = t[n - 1 - i]; r[n] = 0; cat(d, r, max); }
static char baja(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static int acaba(const char *s, const char *suf) { uint32_t a = sl(s), b = sl(suf); if (a < b) return 0; for (uint32_t i = 0; i < b; i++) if (baja(s[a - b + i]) != suf[i]) return 0; return 1; }
static int iguales(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }

int md_es_rom(const char *n) { return acaba(n, ".md") || acaba(n, ".gen") || acaba(n, ".smd") || acaba(n, ".bin") || acaba(n, ".68k") || acaba(n, ".sgd"); }
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam)
{
    if (n >= 0x105 && ((c[0x100] == 'S' && c[0x101] == 'E' && c[0x102] == 'G' && c[0x103] == 'A') || (c[0x101] == 'S' && c[0x102] == 'E' && c[0x103] == 'G' && c[0x104] == 'A'))) return 1;
    /* SOMA_734_MD_EXTENSIONES: "SEGA" mas adelante en el campo de sistema ("   SEGA GENESIS"), en minusculas... */
    if (n >= 0x110) for (uint32_t i = 0x100; i + 4 <= 0x110; i++) if ((c[i] | 32) == 's' && (c[i + 1] | 32) == 'e' && (c[i + 2] | 32) == 'g' && (c[i + 3] | 32) == 'a') return 1;
    /* ...o sin cabecera (homebrew): los vectores del 68000 tienen sentido. La pila en la RAM ($FF0000-$FFFFFF, o 0) y el arranque,
     * par, dentro de la ROM y detras de la cabecera. Un texto (un .md de Markdown) no puede tener los bytes $00 y $FF ahi */
    if (n >= 8 && tam >= 0x400) {
        uint32_t ssp = (uint32_t)c[0] << 24 | (uint32_t)c[1] << 16 | (uint32_t)c[2] << 8 | c[3], pc = (uint32_t)c[4] << 24 | (uint32_t)c[5] << 16 | (uint32_t)c[6] << 8 | c[7];
        int pila = ssp == 0 || ((ssp >> 24 == 0 || ssp >> 24 == 0xFF) && (ssp >> 16 & 0xFF) == 0xFF && !(ssp & 1));
        if (pila && !(pc & 1) && pc >= 0x200 && pc < tam && pc >> 24 == 0) return 1;
    }
    if (n >= 10 && c[8] == 0xAA && c[9] == 0xBB && tam > 512 && (tam - 512) % 16384 == 0) return 1;      /* SMD */
    if (n >= 0x105 && c[0x100] == 'E' && c[0x101] == 'S' && c[0x102] == 'A' && c[0x103] == 'G') return 1; /* bytes cambiados */
    return 0;
}
void md_base(const char *ruta, char *o, uint32_t cap)
{
    const char *b = ruta; for (const char *z = ruta; *z; z++) if (*z == '/') b = z + 1;
    uint32_t n = sl(b); for (uint32_t i = n; i > 0; i--) if (b[i - 1] == '.') { n = i - 1; break; }
    uint32_t k = 0;
    for (uint32_t i = 0; i < n && k + 1 < cap; i++) { char c = b[i]; if ((uint8_t)c < 32 || c == '/' || c == '\\') c = '_'; o[k++] = c; }
    if (!k && cap > 1) o[k++] = 'x';
    if (cap) o[k] = 0;
}

/* ---------------------------------------------------------------- archivos (memoria o disco) */
static uint8_t *lee_archivo(const char *ruta, uint32_t *n, uint32_t max, uint8_t *dest)
{
    *n = 0;
    int t = vfs_size(ruta);
    if (t >= 0) {
        if ((uint32_t)t > max) { *n = (uint32_t)t; return 0; }
        uint32_t k = 0; char *b = vfs_read_alloc(ruta, &k);
        if (!b) return 0;
        for (uint32_t i = 0; i < k; i++) dest[i] = (uint8_t)b[i];
        kfree(b); *n = k; return dest;
    }
#ifndef WEB_HOST_TEST
    int e = 0; struct bigfs *fs = bigfs_sys(&e); uint32_t ino; struct bigfs_stat st;
    if (!fs || bigfs_lookup(fs, ruta, &ino) != (int)BIGFS_T_FILE || bigfs_stat(fs, ino, &st) < 0 || !st.size) return 0;
    if (st.size > max) { *n = (uint32_t)(st.size > 0xFFFFFFFFu ? 0xFFFFFFFFu : st.size); return 0; }
    if (bigfs_read(fs, ino, 0, dest, st.size) != (int64_t)st.size) return 0;
    *n = (uint32_t)st.size;
    return dest;
#else
    return 0;
#endif
}

/* SOMA_692_NEOGEO: tamano y un trozo de un archivo, sin leerlo entero (las ROM de Neo Geo pasan de 8 MB) */
static int64_t tam_arch(const char *ruta)
{
    int t = vfs_size(ruta);
    if (t >= 0) return t;
#ifndef WEB_HOST_TEST
    int e = 0; struct bigfs *fs = bigfs_sys(&e); uint32_t ino; struct bigfs_stat st;
    if (fs && bigfs_lookup(fs, ruta, &ino) == (int)BIGFS_T_FILE && bigfs_stat(fs, ino, &st) >= 0) return (int64_t)st.size;
#endif
    return -1;
}
static int64_t tam_archivo(const char *ruta) { return tam_arch(ruta); }
static int lee_arch(const char *ruta, uint64_t off, uint8_t *b, uint32_t n)
{
    if (vfs_size(ruta) >= 0) return vfs_read_at(ruta, off, b, n) == (int)n ? 0 : -1;
#ifndef WEB_HOST_TEST
    int e = 0; struct bigfs *fs = bigfs_sys(&e); uint32_t ino;
    if (fs && bigfs_lookup(fs, ruta, &ino) == (int)BIGFS_T_FILE) return bigfs_read(fs, ino, off, b, n) == (int64_t)n ? 0 : -1;
#endif
    return -1;
}
/* SOMA_715_NEOGEO_CD: un disco (un .cue con sus .bin, o un .iso) se lee como un solo archivo, el contenedor de disco.h: su cabecera
 * (hecha aqui) y detras los archivos seguidos. El proceso de la consola no abre archivos: le llega asi, como una ROM grande */
struct dv { int activo; char ruta[220]; uint8_t cab[DISCO_CAB]; int n; char arch[DISCO_ARCH][220]; uint64_t tam[DISCO_ARCH], total; };
static struct dv g_dv;                       /* el del juego que se carga (lo lee el hilo de la consola) */
static int dv_lee(const struct dv *d, uint64_t off, uint8_t *b, uint32_t n)
{
    if (off + n > d->total) return -1;
    while (n) {
        if (off < DISCO_CAB) { uint32_t k = DISCO_CAB - (uint32_t)off; if (k > n) k = n; for (uint32_t i = 0; i < k; i++) b[i] = d->cab[off + i]; off += k; b += k; n -= k; continue; }
        uint64_t o = off - DISCO_CAB; int f = 0;
        while (f < d->n && o >= d->tam[f]) { o -= d->tam[f]; f++; }
        if (f >= d->n) return -1;
        uint32_t k = d->tam[f] - o < n ? (uint32_t)(d->tam[f] - o) : n;
        if (lee_arch(d->arch[f], o, b, k)) return -1;
        off += k; b += k; n -= k;
    }
    return 0;
}
static int dv_lee_cb(void *ctx, uint64_t off, uint8_t *b, uint32_t n) { return dv_lee((const struct dv *)ctx, off, b, n); }
static int dv_prepara(struct dv *d, const char *ruta)                /* 0 bien */
{
    d->activo = 0; d->n = 0; d->total = 0;
    if (!disco_es_ext(ruta)) return -1;
    char dir[220]; uint32_t k = 0; for (; ruta[k] && k + 1 < sizeof dir; k++) dir[k] = ruta[k];
    dir[k] = 0; while (k && dir[k - 1] != '/') dir[--k] = 0;
    int64_t t = tam_arch(ruta);
    if (t <= 0) return -1;
    char e = (char)(ruta[sl(ruta) - 3] | 0x20);                        /* 'c' de .cue, 'i' de .iso */
    if (e == 'i') {
        cpy(d->arch[0], ruta, sizeof d->arch[0]); d->tam[0] = (uint64_t)t; d->n = 1;
        d->total = disco_arma(0, d->tam, d->cab);
    } else {
        if (t > 65536) return -1;
        char *txt = (char *)kmalloc((size_t)t + 1);
        struct disco_cue *c = (struct disco_cue *)kmalloc(sizeof *c);
        int mal = !txt || !c || lee_arch(ruta, 0, (uint8_t *)txt, (uint32_t)t) || disco_cue(txt, (uint32_t)t, c);
        for (int f = 0; !mal && f < c->narch; f++) {
            d->arch[f][0] = 0;
            if (c->arch[f][0] != '/') cat(d->arch[f], dir, sizeof d->arch[f]);   /* junto al .cue */
            cat(d->arch[f], c->arch[f], sizeof d->arch[f]);
            int64_t ta = tam_arch(d->arch[f]);
            if (ta <= 0) mal = 1; else d->tam[f] = (uint64_t)ta;
        }
        if (!mal) { d->n = c->narch; d->total = disco_arma(c, d->tam, d->cab); }
        if (txt) kfree(txt);
        if (c) kfree(c);
        if (mal) return -1;
    }
    if (!d->total || d->total > 0xFFFFFFFFull) return -1;
    cpy(d->ruta, ruta, sizeof d->ruta);
    d->activo = 1;
    if (disco_completa(d->cab, dv_lee_cb, d)) { d->activo = 0; return -1; }
    return 0;
}
static int lee_trozo(const char *ruta, uint64_t off, uint8_t *b, uint32_t n)
{
    if (g_dv.activo && iguales(ruta, g_dv.ruta)) return dv_lee(&g_dv, off, b, n);
    return lee_arch(ruta, off, b, n);
}
static volatile int g_ng_cart2;     /* SOMA_1406_NEOGEO_CHIPS: el otro cartucho de Garou o Metal Slug 3 (megadrive neogeo cartucho 2) */
static volatile int g_ng_soma;      /* SOMA_1402_NEOGEO_BIOS: la BIOS de SOMA aunque haya otra (megadrive neogeo bios soma) */
static volatile int g_ng_modo;      /* SOMA_724_BARRAS_NEOGEO: la Neo Geo: 0 auto (segun la BIOS), 1 AES (consola), 2 MVS (recreativa) */
/* la pieza de la BIOS: el primero de sus nombres ("a|b|*c") que exista junto al juego o en las carpetas de las ROM.
 * *variante = 1 si el encontrado lleva * (en la Neo Geo: BIOS de recreativa) */
static int busca_pieza(const char *nombres, const char *ruta_juego, char *o, uint32_t cap, int *variante)
{
    char dir[220]; cpy(dir, ruta_juego, sizeof dir);
    { int k = (int)sl(dir); while (k > 0 && dir[k - 1] != '/') k--; dir[k > 1 ? k - 1 : k] = 0; }
    const char *D[] = { dir, "/modelos/roms/neogeo", "/modelos/roms/bios", "/modelos/roms", "/usuario/roms/neogeo", "/usuario/roms/bios", "/usuario/roms", "/usuario/neogeo", "/usuario/Descargas", "/tmp" };
    for (unsigned d = 0; d < sizeof D / sizeof D[0]; d++) {
        if (!D[d][0]) continue;
        for (const char *p = nombres; *p; ) {
            int var = *p == '*'; if (var) p++;
            char nom[64]; uint32_t k = 0; while (*p && *p != '|' && k + 1 < sizeof nom) nom[k++] = *p++;
            nom[k] = 0; if (*p == '|') p++;
            o[0] = 0; cat(o, D[d], (int)cap); cat(o, "/", (int)cap); cat(o, nom, (int)cap);
            int64_t t = tam_archivo(o);
            if (t > 0 && t <= (int64_t)EMU_PIEZA_MAX_K) { *variante = var; return (int)t; }
        }
    }
    o[0] = 0; *variante = 0;
    return 0;
}
/* SOMA_724: la BIOS de la Neo Geo segun el modo elegido. AES: las de consola; MVS: las de recreativa y, si no hay, la Universe BIOS
 * (que hace de las dos: lo mira en el registro de la placa). Si no hay ninguna de ese tipo, la que haya (y el modo, el de su BIOS). */
static int busca_bios(const struct emu_sis *s, uint32_t id, const char *ruta, char *o, uint32_t cap, int *variante);
static int filtra_nombres(const char *nombres, int quiere, char *o, uint32_t cap)   /* quiere: 1 las de consola, 2 las de recreativa, 3 uni-bios */
{
    uint32_t k = 0; o[0] = 0;
    for (const char *p = nombres; *p; ) {
        const char *a = p; while (*p && *p != '|') p++;
        int var = *a == '*', uni = a[0] == 'u' && a[1] == 'n' && a[2] == 'i' && a[3] == '-';
        int ok = quiere == 1 ? !var : quiere == 2 ? var : uni;
        if (ok && k + (uint32_t)(p - a) + 2 < cap) { if (k) o[k++] = '|'; while (a < p) o[k++] = *a++; o[k] = 0; }
        if (*p == '|') p++;
    }
    return (int)k;
}
static int busca_bios(const struct emu_sis *s, uint32_t id, const char *ruta, char *o, uint32_t cap, int *variante)
{
    if (!s->piezas || !id || !s->piezas[id - 1]) { o[0] = 0; *variante = 0; return 0; }
    const char *nombres = s->piezas[id - 1];
    if (s == &EMU_NG && id == 1 && g_ng_modo) {
        static char f[1024];
        if (g_ng_modo == 1 && filtra_nombres(nombres, 1, f, sizeof f)) { int t = busca_pieza(f, ruta, o, cap, variante); if (t > 0) { *variante = 0; return t; } }
        if (g_ng_modo == 2) {
            if (filtra_nombres(nombres, 2, f, sizeof f)) { int t = busca_pieza(f, ruta, o, cap, variante); if (t > 0) { *variante = 1; return t; } }
            if (filtra_nombres(nombres, 3, f, sizeof f)) { int t = busca_pieza(f, ruta, o, cap, variante); if (t > 0) { *variante = 1; return t; } }
        }
    }
    int t = busca_pieza(nombres, ruta, o, cap, variante);
    if (t > 0) return t;
    /* SOMA_741_CBIOS: si no hay ninguna, la libre que trae SOMA (C-BIOS en el MSX); las otras piezas, solo si la primera tampoco
     * esta en el disco (con la BIOS de tu MSX no se mezcla el logo de C-BIOS). Se deja en /tmp con otro nombre y se lee de alli */
    if (id > 1) { char o2[220]; int v2 = 0; if (busca_pieza(s->piezas[0], ruta, o2, sizeof o2, &v2) > 0) return 0; }
    for (const char *p = nombres; *p; ) {
        if (*p == '*') p++;
        char nom[64]; uint32_t k = 0; while (*p && *p != '|' && k + 1 < sizeof nom) nom[k++] = *p++;
        nom[k] = 0; if (*p == '|') p++;
        uint32_t n = 0; const uint8_t *b = emu_bios_libre(nom, &n);
        if (!b) continue;
        o[0] = 0; cat(o, "/tmp/soma_bios_", (int)cap); cat(o, nom, (int)cap);
        if (tam_archivo(o) != (int64_t)n && vfs_write(o, (const char *)b, n) != (int)n) { o[0] = 0; return 0; }
        *variante = 0;
        return (int)n;
    }
    o[0] = 0;
    return 0;
}
/* lo que se le dice al nucleo de la Neo Geo (para neogeo.zip, que trae varias BIOS: elige alli) */
static int ng_pref(const struct emu_sis *s) { return s != &EMU_NG ? 0 : (g_ng_modo == 1 ? EMU_NG_AES : g_ng_modo == 2 ? EMU_NG_MVS : 0) | (g_ng_soma ? EMU_NG_SOMA : 0) | (g_ng_cart2 ? EMU_NG_CART2 : 0); }

/* ---------------------------------------------------------------- el estado compartido con el hilo de la consola */
enum { O_NADA, O_CARGA, O_REINICIO, O_GUARDA, O_CARGA_EST, O_PARA, O_NJ_IR, O_NJ_PASO, O_NJ_PON, O_NJ_VIVO, O_NJ_DPASO };   /* SOMA_1411: las O_NJ_*, del estudio (md_estudio.inc) */
static struct { volatile int pide, on, hay, foto; uint32_t nc, np, *cor, para[NGD_PARA]; uint32_t *cic, *vec, cua; struct ngd_foto f; uint8_t *ram; uint32_t cont; uint32_t modo, v_dir, v_n; volatile int vig, pasando; } g_nd;   /* SOMA_1419_NEOGEO_DEPURADOR: md_atras.inc; SOMA_1426_NEOGEO_PASOS: modo, el paso pedido; v_*, la variable vigilada */
static volatile int g_nj_on;                                              /* SOMA_1411_NEOGEO_ESTUDIO: lo que se juega lo ha abierto el estudio */
static struct md *M;                 /* la Mega Drive si es lo que se juega (las pruebas lo miran) */
static const struct emu_sis *S;      /* SOMA_378: la consola que se juega y su estado */
static void *E; static uint32_t g_e_tam;
#include "ng_zip.h"                                                     /* SOMA_738_ZIP */
static uint8_t *g_rom;
/* SOMA_738_ZIP: una ROM de cualquier consola dentro de un .zip. Aqui solo se mira su directorio central (los nombres, al final del
 * archivo); se descomprime en el proceso de las consolas (ring 3), que recibe el .zip tal cual. g_zip_extra: lo que ocupara dentro */
static uint32_t g_zip_extra; static uint8_t *g_rom_zip;
static int zip_mira(const char *ruta, int64_t tt, char *nom, uint32_t cap, uint32_t *tam, const struct emu_sis **s)
{
    if (tt < 22 || tt > 0xFFFFFFFFll) return -1;
    uint32_t cn = tt > (256 << 10) ? (256u << 10) : (uint32_t)tt;
    uint8_t *c = (uint8_t *)kmalloc(cn);
    if (!c) return -1;
    int r = lee_trozo(ruta, (uint64_t)tt - cn, c, cn) ? -1 : emu_zip_rom(c, cn, (uint64_t)tt, nom, cap, tam, s, 0);
    kfree(c);
    return r;
}
static volatile int g_hilo_vivo, g_jugando, g_pausa, g_orden, g_orden_arg, g_ocupado;
static char g_ruta_pedida[220], g_ruta[220], g_base[40], g_titulo[52];
static int g_rec_k_leido;                                               /* SOMA_907_DECO_RECORRIDO: ya se leyo .rix de este juego */
static char g_msg[200]; static volatile uint64_t g_msg_t; static volatile int g_msg_err;
static uint32_t *g_frente; static volatile uint32_t g_seq; static volatile int g_fw = 320, g_fh = 224, g_ftv = 320;
/* SOMA_695_FILTROS: el modo de imagen, el tamano con el que se ve el juego (lo apunta la ventana al pintar) y la imagen ya filtrada que
 * hay en g_frente (0 = g_frente tiene el cuadro tal cual, con FW de ancho de fila) */
static int g_plano;                                                    /* SOMA_1617_INTEL_PLANO (mas abajo) */
static volatile int g_filtro, g_dest_w, g_dest_h, g_filw, g_filh;
#define CONF_IMG "/etc/consolas.conf"
static void avisa(const char *m);
/* SOMA_913_CONF_GUARDA: tambien «megadrive atar» y «megadrive recorrido» (antes se perdian al reiniciar). Se lee antes de escribir,
 * para que una orden de la consola con la ventana sin abrir no borre el modo de imagen guardado */
static int g_atar, g_rec_on;                                            /* (se definen mas abajo, con su valor de fabrica) */
static int g_conf_listo;
static void conf_carga(void)
{
    if (g_conf_listo) return;
    g_conf_listo = 1;
    uint32_t n = 0; char *b = vfs_read_alloc(CONF_IMG, &n);             /* SOMA_695_FILTROS: el modo de imagen de la otra vez */
    if (!b) return;
    if (n >= 8 && b[0] == 'I' && b[6] == ' ' && b[7] >= '0' && b[7] < '0' + EF_N) g_filtro = b[7] - '0';
    for (uint32_t i = 0; i + 8 < n; i++) if ((i == 0 || b[i - 1] == '\n') && b[i] == 'N' && b[i + 1] == 'E' && b[i + 6] == ' ' && b[i + 7] >= '0' && b[i + 7] <= '2') { g_ng_modo = b[i + 7] - '0'; g_ng_soma = b[i + 8] == 'S'; g_ng_cart2 = b[i + 8] == '2' || (g_ng_soma && i + 9 < n && b[i + 9] == '2'); }   /* SOMA_724: NEOGEO n; SOMA_1402: y S, con la BIOS de SOMA */
    for (uint32_t i = 0; i < n; i++) {                                  /* SOMA_913: «ATAR 0|1», «RECORRIDO 0|1» */
        if (i && b[i - 1] != '\n') continue;
        if (i + 6 < n && b[i] == 'A' && b[i + 1] == 'T' && b[i + 2] == 'A' && b[i + 3] == 'R' && b[i + 4] == ' ' && (b[i + 5] == '0' || b[i + 5] == '1')) g_atar = b[i + 5] - '0';
        if (i + 11 < n && b[i] == 'R' && b[i + 1] == 'E' && b[i + 2] == 'C' && b[i + 3] == 'O' && b[i + 9] == ' ' && (b[i + 10] == '0' || b[i + 10] == '1')) g_rec_on = b[i + 10] - '0';
    }
    kfree(b);
}
static void conf_guarda(void)                                           /* SOMA_724: el modo de imagen y el de la Neo Geo */
{                                                                       /* (quien cambie algo sin la ventana abierta llama antes a conf_carga) */
    char t[80]; t[0] = 0; cat(t, "IMAGEN ", sizeof t); num(t, sizeof t, g_filtro); cat(t, "\nNEOGEO ", sizeof t); num(t, sizeof t, g_ng_modo); if (g_ng_soma) cat(t, "S", sizeof t);
    if (g_ng_cart2) cat(t, "2", sizeof t);                              /* SOMA_1406 */
    cat(t, "\nATAR ", sizeof t); num(t, sizeof t, g_atar ? 1 : 0); cat(t, "\nRECORRIDO ", sizeof t); num(t, sizeof t, g_rec_on ? 1 : 0); cat(t, "\n", sizeof t);   /* SOMA_913 */
    (void)vfs_write(CONF_IMG, t, sl(t));
}
static void ng_modo_pon(int m)
{
    g_ng_modo = m < 0 || m > 2 ? 0 : m; conf_guarda();
    static const char *const T[3] = { "Neo Geo: autom\303\241tico (AES o MVS, seg\303\272n la BIOS que tengas).", "Neo Geo: AES, la consola (tarjeta de memoria; Select es Select).",
                                      "Neo Geo: MVS, la recreativa (monedas con Select, partidas guardadas en la placa y su reloj)." };
    char a[200]; a[0] = 0; cat(a, T[g_ng_modo], sizeof a); if (g_jugando && S == &EMU_NG) cat(a, " Cuenta al abrir el juego otra vez.", sizeof a);
    avisa(a);
}

static volatile uint16_t g_botones;
static volatile uint32_t g_pad[2];   /* SOMA_382_MANDOS: lo que pulsan los mandos USB de los jugadores 1 y 2 (bits EB_*) */
static volatile uint64_t g_ult_tick;
static volatile int g_sonido = 1, g_seis, g_ranura, g_region = -1;
static volatile int g_fps; static volatile int g_pal;
/* SOMA_748_FLUIDEZ: lo que se pierde cada segundo, para saber de donde vienen los tirones: cuadros que la consola emula sin pintar
 * por ir atrasada (g_saltados, hilo de la consola) y cuadros pintados que la ventana no llego a mostrar (g_perdidos, interfaz) */
static volatile int g_saltados, g_perdidos; static int g_saltos_pintado;
static int16_t g_audio_buf[4096];
/* SOMA_691_ATARI_MANDOS: los interruptores de la consola (lo que dice el emulador tras cada cuadro, EI_*), los botones que la
 * ventana "pulsa" unos cuadros (Reset y Select del 2600) o uno solo (los que alternan: dificultades y color), y los paddles */
static volatile uint32_t g_interr, g_pulso_tog;
static volatile int g_pulso_reset, g_pulso_select, g_paddles, g_paddle_pos = 128, g_raton_fuego;
static int g_img_x, g_img_w;
static uint32_t botones_ventana(void)
{
    uint32_t b = 0;
    if (g_pulso_reset > 0) { b |= EB_START; g_pulso_reset--; }
    if (g_pulso_select > 0) { b |= EB_MODO; g_pulso_select--; }
    if (g_pulso_tog) { b |= g_pulso_tog; g_pulso_tog = 0; }
    if (g_paddles && g_raton_fuego) b |= EB_B;
    return b;
}
static volatile int g_teclado_juego;                                  /* SOMA_705: la ventana esta en el juego (las teclas son del juego) */
static volatile uint32_t g_tecla_num = 15;                             /* SOMA_704: la tecla del teclado numerico (0-9, 10 *, 11 #, 15 ninguna) */
/* SOMA_705_MSX: las teclas del PC pulsadas (256 bits) para las consolas con teclado; solo con la ventana jugando */
void teclas_f_emula(uint8_t *k);                /* backlight.c */
static void teclas_pc(uint8_t *k)
{
    for (int i = 0; i < 32; i++) k[i] = 0;
    if (!g_teclado_juego) return;
    for (int c = 0; c < 256; c++) if (teclado_pulsada((uint8_t)c)) k[c >> 3] |= (uint8_t)(1 << (c & 7));
#ifdef __x86_64__
    teclas_f_emula(k);                           /* SOMA_1276_TECLAS_F */
#endif
}
static uint32_t extra_ventana(void) { return (g_paddles ? EX_PADDLES | ((uint32_t)g_paddle_pos & 255u) : 0) | EX_TECLA | (g_tecla_num & 15u) << 16; }

/* SOMA_747_GUIA: al empezar a jugar a una consola por primera vez (en cada arranque de SOMA), sus controles en un recuadro abajo
 * durante 6 s o hasta la primera tecla. Mientras se ve, la imagen se pinta por el camino normal (el rapido no lo pintaria) */
static uint64_t g_guia_t; static uint32_t g_guia_visto;
static void guia_pon(void);
static int guia_activa(void) { return g_guia_t != 0; }
static void pinta_guia(int dx, int dy, int dw, int dh);
static void avisa_t(const char *m, int err) { cpy(g_msg, m, sizeof g_msg); g_msg_t = timer_get_uptime_ms(); g_msg_err = err; }
static void avisa(const char *m) { avisa_t(m, 0); }
static void error(const char *m) { avisa_t(m, 1); }

#ifdef EMU_REMOTO
/* ---------------------------------------------------------------- SOMA_577_EMULADORES_FUERA: la consola en su proceso
 * Aqui solo queda hablar con el proceso: ordenes por la region compartida y lo que devuelve, comprobado. Si el proceso muere (una ROM
 * que rompe el emulador) o deja de responder, se avisa y el juego se para; el nucleo sigue. */
static struct sbx_call g_rc; static struct uregion g_rsh; static int g_ridx = -1;
static struct emu_ctl *g_rctl;
static uint32_t g_r_est_tam; static int g_r_tv = 320, g_r_pal, g_r_nucleo;
#define RBAR() __asm__ volatile ("" ::: "memory")
static int r_vivo(void) { return g_ridx >= 0 && usermode_proc_alive(g_ridx); }
static void r_cp(uint32_t off, uint8_t *p, uint32_t n, int escribe)
{
    while (n) {
        uint32_t k = off >> 12, o = off & 0xFFFu, c = 4096u - o; if (c > n) c = n;
        if (k >= g_rsh.npages || !g_rsh.frames[k]) return;
        uint8_t *f = (uint8_t *)(uintptr_t)g_rsh.frames[k] + o;
        if (escribe) memcpy(f, p, c); else memcpy(p, f, c);
        off += c; p += c; n -= c;
    }
}
static void r_termina(void)
{
    if (g_ridx < 0) return;
    if (r_vivo()) {                                        /* se le pide que acabe; si no, se para */
        g_rctl->cmd = EMU_C_FIN; RBAR(); g_rctl->seq = g_rctl->seq + 1; usermode_avisa(g_ridx);
        uint64_t t0 = timer_get_uptime_ms();
        while (r_vivo() && timer_get_uptime_ms() - t0 < 300) thread_sleep(2);
    }
    sbx_termina(&g_rc, g_ridx, &g_rsh);
    g_ridx = -1; g_rctl = 0; g_r_nucleo = 0;
}
/* una orden: 0 hecha; -1 el proceso murio o no respondio (y queda parado) */
static void r_cae(int murio)
{
    r_termina();
    g_jugando = 0;
    error(murio ? "La consola se ha detenido: esa ROM ha roto el emulador (el resto del sistema sigue bien)."
                : "La consola ha dejado de responder y se ha parado.");
}
static int r_orden(uint32_t cmd, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4)
{
    if (g_ridx < 0) return -1;
    if (!r_vivo()) { r_cae(1); return -1; }
    g_rctl->a[0] = a0; g_rctl->a[1] = a1; g_rctl->a[2] = a2; g_rctl->a[3] = a3; g_rctl->a[4] = a4;
    g_rctl->cmd = cmd; RBAR();
    uint32_t seq = g_rctl->seq + 1; g_rctl->seq = seq;
    usermode_avisa(g_ridx);
    uint64_t t0 = timer_get_uptime_ms();
    /* SOMA_796_CAMINO: un cuadro tarda casi lo mismo que el anterior. Hasta poco antes de eso se duerme a trozos de 1 ms; desde
     * ahi, y como mucho 2 ms de mas, se mira cediendo el turno (sin dormir): antes se veia hasta 1-2 ms despues de estar hecho */
    static uint64_t dura;                                               /* ciclos que tardo el ultimo cuadro */
    uint64_t c0 = MED_CICLOS(), ms = MED_POR_MS, ojo = cmd == EMU_C_CUADRO && ms ? dura : 0;
    while (g_rctl->hecho != seq) {
        if (!r_vivo() || timer_get_uptime_ms() - t0 > 5000) { r_cae(!r_vivo()); return -1; }
        uint64_t p = MED_CICLOS() - c0;
        if (ojo && p + ms * 3u / 2u >= ojo && p < ojo + ms * 2u) thread_yield();
        else thread_sleep(1);
        RBAR();
    }
    RBAR();
    if (cmd == EMU_C_CUADRO) dura = MED_CICLOS() - c0;
    return 0;
}
/* lanza el proceso con la ROM: 0 bien; 1 la consola no la acepta (motivo en por); -1 no se pudo */
static int r_lanza(const struct emu_sis *s, const uint8_t *rom, uint32_t n, int region, const char *ruta, char *por, uint32_t pcap)
{
    r_termina();
    por[0] = 0;
    uint32_t sis = 0; while (EMU_SISTEMAS[sis] && EMU_SISTEMAS[sis] != s) sis++;
    if (!EMU_SISTEMAS[sis]) return -1;
    uint32_t len = (uint32_t)sizeof(struct emu_req) + n;
    uint8_t *buf = (uint8_t *)kmalloc(len);
    if (!buf) return -1;
    struct emu_req *q = (struct emu_req *)buf;
    memset(q, 0, sizeof *q);
    q->sis = sis; q->n = n; q->region = region;
    cpy(q->ruta, ruta, sizeof q->ruta);
    memcpy(buf + sizeof *q, rom, n);
    sbx_prepare(&g_rc, 0, buf, len, EMU_HEAP + g_zip_extra);            /* SOMA_738_ZIP: y la ROM descomprimida */
    const uint32_t caps = (1u << SYS_SLEEP);
    g_ridx = sbx_lanza_ex(&g_rc, "consolas", _binary_emusvc_elf_start, (size_t)(_binary_emusvc_elf_end - _binary_emusvc_elf_start),
                          0x7FFFFFFFu, caps, &g_rsh, EMU_SH_VA, EMU_SH_PAGES, SBX_L_HILOS | SBX_L_AVISO);
    kfree(buf);
    if (g_ridx < 0) { g_ridx = -1; return -1; }
    g_rctl = (struct emu_ctl *)(uintptr_t)g_rsh.frames[0];
    uint64_t t0 = timer_get_uptime_ms();
    while (g_rctl->estado == EMU_E_ARRANCANDO && r_vivo() && timer_get_uptime_ms() - t0 < 10000) thread_sleep(2);
    RBAR();
    int e = g_rctl->estado;
    if (g_rctl->magic != EMU_MAGIC || g_rctl->version != EMU_VERSION) e = EMU_E_ERROR;
    if (e != EMU_E_LISTO) {
        int rechaza = e == EMU_E_ERROR && g_rctl->r[7] == 1;
        if (rechaza) { uint32_t k = 0; for (; k + 1 < pcap && k + 1 < sizeof g_rctl->err && g_rctl->err[k]; k++) por[k] = g_rctl->err[k]; por[k] = 0; }
        r_termina();
        return rechaza ? 1 : -1;
    }
    { uint32_t et = g_rctl->estado_tam; g_r_est_tam = et > EMU_EST_MAX ? EMU_EST_MAX : et; }   /* SOMA_715: a trozos; SOMA_877_LECTURA_UNICA */
    g_r_pal = g_rctl->r[4] != 0; g_r_tv = 320; g_r_nucleo = 0;
    return 0;
}
/* SOMA_723_CREADOR_MD: comprobar un juego en Python sin tocar la partida en marcha: otro proceso de la consola (ring 3) intenta
 * cargarlo (es cuando se compila) y se acaba. 0 bien; 1 no compila (el motivo en por); -1 no se pudo comprobar */
static int r_comprueba_py(const char *src, uint32_t n, char *por, uint32_t pcap)
{
    static struct sbx_call rc; static struct uregion sh;
    por[0] = 0;
    uint32_t sis = 0; while (EMU_SISTEMAS[sis] && EMU_SISTEMAS[sis] != &EMU_MD) sis++;
    uint32_t len = (uint32_t)sizeof(struct emu_req) + n;
    uint8_t *buf = (uint8_t *)kmalloc(len);
    if (!buf) return -1;
    struct emu_req *q = (struct emu_req *)buf;
    memset(q, 0, sizeof *q);
    q->sis = sis; q->n = n; q->region = 0xFF;
    cpy(q->ruta, "/tmp/juego.py", sizeof q->ruta);
    memcpy(buf + sizeof *q, src, n);
    sbx_prepare(&rc, 0, buf, len, EMU_HEAP);
    int idx = sbx_lanza_ex(&rc, "consolas-py", _binary_emusvc_elf_start, (size_t)(_binary_emusvc_elf_end - _binary_emusvc_elf_start),
                           0x7FFFFFFFu, (1u << SYS_SLEEP), &sh, EMU_SH_VA, EMU_SH_PAGES, SBX_L_HILOS | SBX_L_AVISO);
    kfree(buf);
    if (idx < 0) return -1;
    struct emu_ctl *c = (struct emu_ctl *)(uintptr_t)sh.frames[0];
    uint64_t t0 = timer_get_uptime_ms();
    while (c->estado == EMU_E_ARRANCANDO && usermode_proc_alive(idx) && timer_get_uptime_ms() - t0 < 10000) thread_sleep(2);
    RBAR();
    int e = c->estado, r = -1;
    if (c->magic == EMU_MAGIC && c->version == EMU_VERSION) {
        if (e == EMU_E_LISTO) r = 0;
        else if (e == EMU_E_ERROR && c->r[7] == 1) { r = 1; uint32_t k = 0; for (; k + 1 < pcap && k + 1 < sizeof c->err && c->err[k]; k++) por[k] = c->err[k]; por[k] = 0; }
    }
    if (usermode_proc_alive(idx)) { c->cmd = EMU_C_FIN; RBAR(); c->seq = c->seq + 1; usermode_avisa(idx);
        uint64_t t1 = timer_get_uptime_ms(); while (usermode_proc_alive(idx) && timer_get_uptime_ms() - t1 < 300) thread_sleep(2); }
    sbx_termina(&rc, idx, &sh);
    return r;
}
static void r_texto(char *d, uint32_t cap, const char *s, uint32_t scap)
{
    uint32_t k = 0; for (; k + 1 < cap && k + 1 < scap && s[k]; k++) d[k] = s[k];
    d[k] = 0;
}
#endif

static void nombre_guardado(char *o, int cap, const char *ext) { o[0] = 0; cat(o, S ? S->carpeta : "/md", cap); cat(o, "/", cap); cat(o, g_base, cap); cat(o, ext, cap); }
static void guarda_al_salir(void);                                     /* SOMA_726_JUGADOR */
/* SOMA_796_CAMINO: escribir la memoria del cartucho en el disco (en el T480s, el pendrive) puede tardar decenas de ms, y se hacia en
 * el hilo de la partida, entre dos cuadros: un cuadro tarde. Mientras se juega, el hilo de la partida solo la copia y la marca
 * limpia; la escribe el hilo "consolas-sram". Si falla, se reintenta la misma copia. Las demas (al parar, al reiniciar...) siguen
 * en el momento, despues de la que este en curso (nunca una vieja encima de una nueva). */
static uint8_t *volatile g_sram_buf; static uint32_t g_sram_n; static char g_sram_ruta[64]; static volatile int g_sram_ocupado;
static void sram_escribe(void *a)
{
    (void)a;
    if (g_sram_buf && vfs_write(g_sram_ruta, (const char *)g_sram_buf, g_sram_n) >= 0) { kfree(g_sram_buf); g_sram_buf = 0; }
    __atomic_store_n(&g_sram_ocupado, 0, __ATOMIC_RELEASE);
}
static void sram_espera(void) { while (__atomic_load_n(&g_sram_ocupado, __ATOMIC_ACQUIRE)) thread_sleep(2); }
static void guarda_sram(void);
static void guarda_sram_fondo(void)
{
#if defined(WEB_HOST_TEST)
    guarda_sram();
#else
    if (__atomic_load_n(&g_sram_ocupado, __ATOMIC_ACQUIRE)) return;    /* la anterior aun se esta escribiendo */
    if (!g_sram_buf) {                                                    /* (si no, la que fallo: se reintenta) */
        uint8_t *m = 0; uint32_t t = 0; int su = 0;
#ifdef EMU_REMOTO
        if (!S || g_ridx < 0 || r_orden(EMU_C_SRAM_LEE, 0, 0, 0, 0, 0)) return;
        t = (uint32_t)g_rctl->r[0]; su = g_rctl->r[1];
        if (!t || !su || t > EMU_BUF_MAX) return;
#else
        if (!S || !E || !(m = S->sram(E, &t, &su)) || !t || !su) return;
#endif
        uint8_t *b = (uint8_t *)kmalloc(t);
        if (!b) return;
#ifdef EMU_REMOTO
        r_cp(EMU_BUF_OFF, b, t, 0);
        (void)m; (void)r_orden(EMU_C_SRAM_LIMPIA, 0, 0, 0, 0, 0);
#else
        for (uint32_t i = 0; i < t; i++) b[i] = m[i];
        S->sram_limpia(E);
#endif
        nombre_guardado(g_sram_ruta, sizeof g_sram_ruta, ".srm"); g_sram_n = t; g_sram_buf = b;
    }
    __atomic_store_n(&g_sram_ocupado, 1, __ATOMIC_RELEASE);
    if (!thread_create("consolas-sram", sram_escribe, 0)) sram_escribe(0);
#endif
}
static void guarda_sram(void)
{
    sram_espera();                                                        /* SOMA_796: primero la que se este escribiendo */
    if (g_sram_buf) sram_escribe(0);                                      /* y una que fallo, antes que la de ahora */
#ifdef EMU_REMOTO
    if (!S || g_ridx < 0) return;
    if (r_orden(EMU_C_SRAM_LEE, 0, 0, 0, 0, 0)) return;
    uint32_t t = (uint32_t)g_rctl->r[0]; int su = g_rctl->r[1];
    if (!t || !su || t > EMU_BUF_MAX) return;
    uint8_t *b = (uint8_t *)kmalloc(t);
    if (!b) return;
    r_cp(EMU_BUF_OFF, b, t, 0);
    char nr[64]; nombre_guardado(nr, sizeof nr, ".srm");
    if (vfs_write(nr, (const char *)b, t) >= 0) (void)r_orden(EMU_C_SRAM_LIMPIA, 0, 0, 0, 0, 0);
    kfree(b);
    return;
#endif
    if (!S || !E) return;
    uint32_t tam = 0; int sucia = 0; uint8_t *m = S->sram(E, &tam, &sucia);
    if (!m || !tam || !sucia) return;
    char n[64]; nombre_guardado(n, sizeof n, ".srm");
    if (vfs_write(n, (const char *)m, tam) >= 0) S->sram_limpia(E);
}
static void carga_sram(void)
{
#ifdef EMU_REMOTO
    {
        char nr[64]; nombre_guardado(nr, sizeof nr, ".srm");
        uint32_t k = 0; char *b = vfs_read_alloc(nr, &k);
        if (k > EMU_BUF_MAX) k = EMU_BUF_MAX;
        if (b) { r_cp(EMU_BUF_OFF, (uint8_t *)b, k, 1); kfree(b); } else k = 0;
        (void)r_orden(EMU_C_SRAM_PON, k, S == &EMU_MD, 0, 0, 0);       /* la Mega Drive empieza con la SRAM a FF */
        return;
    }
#endif
    uint32_t tam = 0; int sucia = 0; uint8_t *m = S->sram(E, &tam, &sucia);
    if (!m || !tam) return;
    char n[64]; nombre_guardado(n, sizeof n, ".srm");
    uint32_t k = 0; char *b = vfs_read_alloc(n, &k);
    if (S == &EMU_MD) for (uint32_t i = 0; i < tam; i++) m[i] = 0xFF;      /* la Mega Drive empieza con la SRAM a FF */
    if (b) { for (uint32_t i = 0; i < k && i < tam; i++) m[i] = (uint8_t)b[i]; kfree(b); }
    S->sram_limpia(E);
}

/* recientes: /etc/megadrive.conf (una ruta por linea) */
#define REC_MAX 8
static char g_rec[REC_MAX][220]; static int g_nrec, g_rec_listo;
static void rec_carga(void)
{
    if (g_rec_listo) return;
    g_rec_listo = 1; g_nrec = 0;
    uint32_t n = 0; char *b = vfs_read_alloc(CONF, &n); if (!b) return;
    for (char *l = b; *l && g_nrec < REC_MAX; ) {
        char *f = l; while (*f && *f != '\n') f++;
        char c = *f; *f = 0;
        if (l[0] == '/' && emu_es_rom(l)) cpy(g_rec[g_nrec++], l, 220);
        *f = c; l = *f ? f + 1 : f;
    }
    kfree(b);
}
static int lib_lista_pon(const char *r);                                /* SOMA_737_LISTA_ROMS (md_roms.inc) */
static void rec_pon(const char *r)
{
    rec_carga();
    int i = 0; while (i < g_nrec && !iguales(g_rec[i], r)) i++;
    if (i == g_nrec) { if (g_nrec < REC_MAX) g_nrec++; i = g_nrec - 1; }
    for (; i > 0; i--) cpy(g_rec[i], g_rec[i - 1], 220);
    cpy(g_rec[0], r, 220);
    static char b[REC_MAX * 222]; b[0] = 0;
    for (int k = 0; k < g_nrec; k++) { cat(b, g_rec[k], sizeof b); cat(b, "\n", sizeof b); }
    (void)vfs_write(CONF, b, sl(b));
    (void)lib_lista_pon(r);                                              /* SOMA_737_LISTA_ROMS: la que abres, a tu lista (sin buscar) */
}
/* SOMA_732_ROMS_UNA: las recientes que estaban en una carpeta que se ha movido */
static void rec_cambia_raiz(const char *de, const char *a)
{
    rec_carga();
    int cambio = 0; uint32_t n = sl(de);
    for (int k = 0; k < g_nrec; k++) {
        const char *x = g_rec[k]; uint32_t i = 0; while (i < n && x[i] == de[i]) i++;
        if (i < n) continue;
        char t[220]; cpy(t, a, sizeof t); cat(t, x + n, sizeof t); cpy(g_rec[k], t, 220); cambio = 1;
    }
    if (!cambio) return;
    static char b[REC_MAX * 222]; b[0] = 0;
    for (int k = 0; k < g_nrec; k++) { cat(b, g_rec[k], sizeof b); cat(b, "\n", sizeof b); }
    (void)vfs_write(CONF, b, sl(b));
}

/* ---------------------------------------------------------------- SOMA_696_JUEGOTECA: tu coleccion
 * /etc/juegoteca.txt (lo escribe SOMA; al leerlo se comprueba todo). Al empezar una partida se reconoce el juego en la enciclopedia
 * y se apunta la fecha; mientras se juega, el hilo de la consola cuenta los minutos y lo guarda como mucho una vez por minuto. */
#define CONF_JT "/etc/juegoteca.txt"
#define CONF_JT_FIS "/etc/juegoteca_fisico.txt"                       /* SOMA_835_FISICO: lo que tienes en fisico (fecha y precio) */
static int g_jt_cargada, g_jt_juego = -1;
static char g_jt_clave[JT_CLAVE_MAX];
static uint64_t g_jt_ms;
static void jt_carga(void)
{
    if (g_jt_cargada) return;
    g_jt_cargada = 1;
    uint32_t n = 0; char *b = vfs_read_alloc(CONF_JT, &n);
    if (b) { (void)jt_col_lee(b, n); kfree(b); }
    n = 0; b = vfs_read_alloc(CONF_JT_FIS, &n);                        /* SOMA_835_FISICO: despues, sobre lo leido */
    if (b) { (void)jt_fis_lee(b, n); kfree(b); }
}
static void jt_guarda(void)
{
    if (!jt_col_sucia()) return;
    uint32_t cap = 640u * 1024u; char *b = (char *)kmalloc(cap);
    if (!b) return;
    uint32_t n = jt_col_escribe(b, cap);
    int bien = n && vfs_write(CONF_JT, b, n) >= 0;
    n = jt_fis_escribe(b, cap);                                        /* SOMA_835_FISICO */
    if (!n || vfs_write(CONF_JT_FIS, b, n) < 0) bien = 0;
    if (bien) jt_col_limpia();
    kfree(b);
}
static int64_t hora_local_s(void)                                     /* SOMA_724: para los relojes de las consolas (el MVS) */
{
#ifndef WEB_HOST_TEST
    return hora_utc_seg() + (int64_t)hora_desfase() * 60;
#else
    return 1765454400;                                               /* 11/12/2025 12:00 */
#endif
}
static int64_t jt_ahora(void)
{
#ifndef WEB_HOST_TEST
    return hora_utc_min();
#else
    return 29400000;                                                 /* SOMA_697: en las pruebas, una fecha fija (diciembre de 2025) */
#endif
}
/* la partida que empieza: que juego es de la enciclopedia (por el archivo o por el titulo de su cabecera) y su entrada */
static void jt_empieza(const struct emu_sis *s, const char *ruta, const char *titulo)
{
    jt_carga();
    int c = jt_consola_por_nombre(s ? s->nombre : 0);
    int i = jt_busca(c, ruta);
    if (i < 0 && titulo && titulo[0]) i = jt_busca(c, titulo);
    g_jt_juego = i;
    char base[80]; md_base(ruta, base, sizeof base);
    jt_clave(c, i >= 0 ? jt_juego(i)->titulo : base, g_jt_clave, sizeof g_jt_clave);
    struct jt_mio *m = jt_mio(g_jt_clave, 1);
    if (m) { m->ultima = jt_ahora(); if (m->estado == JE_NADA || m->estado == JE_PENDIENTE) m->estado = JE_JUGANDO; jt_col_marca(); jt_guarda(); }
    g_jt_ms = 0;
}
static void jt_cuenta(uint64_t ms)                                       /* en el hilo de la consola, mientras se juega */
{
    if (!g_jt_clave[0]) return;
    g_jt_ms += ms;
    if (g_jt_ms < 60000) return;
    g_jt_ms -= 60000;
    struct jt_mio *m = jt_mio(g_jt_clave, 1);
    if (m) { m->minutos++; m->ultima = jt_ahora(); jt_col_marca(); jt_guarda(); }
}

/* ---------------------------------------------------------------- el hilo de la consola */
#ifdef EMU_REMOTO
/* el proceso ya tiene la ROM cargada: a jugar */
static void r_arrancado(const struct emu_sis *s, const char *ruta)
{
    S = s;
    cpy(g_ruta, ruta, sizeof g_ruta);
    md_base(ruta, g_base, sizeof g_base); g_rec_k_leido = 0;              /* SOMA_907 */
    char t[64]; r_texto(t, sizeof t, g_rctl->titulo, sizeof g_rctl->titulo);
    cpy(g_titulo, t[0] ? t : g_base, sizeof g_titulo);
    carga_sram();
    if (g_ridx < 0) return;
    g_pal = g_r_pal;
    g_pausa = 0; g_jugando = 1;
    if (!g_nj_on) rec_pon(ruta);
    char rg[48]; r_texto(rg, sizeof rg, g_rctl->region, sizeof g_rctl->region);
    char m[160]; m[0] = 0; cat(m, S->nombre, sizeof m); cat(m, ": ", sizeof m); cat(m, g_titulo, sizeof m); cat(m, "  (", sizeof m); cat(m, rg, sizeof m); cat(m, ")  \302\267  Esc: men\303\272", sizeof m);   /* SOMA_745: como salir al menu */
    avisa(m);
    guia_pon();                                                          /* SOMA_747_GUIA */
    jt_empieza(S, ruta, g_titulo);                                     /* SOMA_696_JUEGOTECA */
}
/* SOMA_692_NEOGEO: una pieza (0 la ROM, 1.. las de la BIOS) al proceso, de EMU_BUF_MAX en EMU_BUF_MAX, leida del archivo a trozos */
static int r_manda_pieza(uint32_t id, const char *ruta, uint32_t tam, uint8_t *buf, uint32_t base_pct, uint32_t pct)
{
    for (uint32_t off = 0; off < tam; ) {
        uint32_t k = tam - off > EMU_BUF_MAX ? EMU_BUF_MAX : tam - off;
        if (lee_trozo(ruta, off, buf, k)) return -1;
        r_cp(EMU_BUF_OFF, buf, k, 1);
        if (r_orden(EMU_C_PIEZA, id, off, k, tam, 0) || g_rctl->r[0] != 0) return -1;
        off += k;
        if (pct && (off / EMU_BUF_MAX) % 8 == 0) {
            char m[60]; m[0] = 0; cat(m, "Cargando\342\200\246 ", sizeof m); num(m, sizeof m, base_pct + (uint64_t)off * pct / tam); cat(m, " %", sizeof m); avisa(m);
        }
    }
    return 0;
}
static int r_lanza_trozos(const struct emu_sis *s, const char *ruta, uint32_t tam, int region, char *por, uint32_t pcap)
{
    r_termina();
    por[0] = 0;
    uint32_t sis = 0; while (EMU_SISTEMAS[sis] && EMU_SISTEMAS[sis] != s) sis++;
    if (!EMU_SISTEMAS[sis]) return -1;
    struct emu_req q; memset(&q, 0, sizeof q);
    q.sis = sis; q.n = tam; q.region = region; q.res = EMU_R_TROZOS;
    cpy(q.ruta, ruta, sizeof q.ruta);
    uint64_t piezas = 0;                                                 /* SOMA_704: el monton justo para las piezas que hay */
    for (uint32_t id = 1; s->piezas && id < EMU_PIEZAS && s->piezas[id - 1]; id++) { char rp[220]; int var = 0; int pt = busca_bios(s, id, ruta, rp, sizeof rp, &var); if (pt > 0) piezas += (uint64_t)pt + 4096; }
    uint64_t monton = (uint64_t)EMU_HEAP + tam + g_zip_extra + (uint32_t)(2 * piezas) + (8u << 20)
                + (s->tam > (4u << 20) ? 2u * s->tam : 0u);              /* SOMA_715: la consola y su estado, si son grandes */
    if (s == &EMU_NG) monton = SBX_HEAP_TOPE;                            /* SOMA_1403_NEOGEO_MONTON: es bajo demanda (solo gasta lo que usa). Cabe el
                                                                         * cartucho de 174 MiB y, si viene en .zip, el .zip a la vez */
    if (monton > SBX_HEAP_TOPE) return -1;
    sbx_prepare(&g_rc, 0, &q, sizeof q, (uint32_t)monton);
    const uint32_t caps = (1u << SYS_SLEEP);
    g_ridx = sbx_lanza_ex(&g_rc, "consolas", _binary_emusvc_elf_start, (size_t)(_binary_emusvc_elf_end - _binary_emusvc_elf_start),
                          0x7FFFFFFFu, caps, &g_rsh, EMU_SH_VA, EMU_SH_PAGES, SBX_L_HILOS | SBX_L_AVISO);
    if (g_ridx < 0) { g_ridx = -1; return -1; }
    g_rctl = (struct emu_ctl *)(uintptr_t)g_rsh.frames[0];
    uint64_t t0 = timer_get_uptime_ms();
    while (g_rctl->estado == EMU_E_ARRANCANDO && r_vivo() && timer_get_uptime_ms() - t0 < 10000) thread_sleep(2);
    RBAR();
    if (g_rctl->estado != EMU_E_PIDE || g_rctl->magic != EMU_MAGIC || g_rctl->version != EMU_VERSION) { r_termina(); return -1; }
    uint8_t *buf = (uint8_t *)kmalloc(EMU_BUF_MAX);
    if (!buf) { r_termina(); return -1; }
    int mal = r_manda_pieza(0, ruta, tam, buf, 0, 90), variante = 0;
    for (uint32_t id = 1; !mal && s->piezas && id < EMU_PIEZAS && s->piezas[id - 1]; id++) {   /* la BIOS: la que encuentre */
        char rp[220]; int var = 0;
        int t = busca_bios(s, id, ruta, rp, sizeof rp, &var);
        if (t > 0 && r_manda_pieza(id, rp, (uint32_t)t, buf, 0, 0)) mal = 1;
        if (id == 1) variante = var;
    }
    kfree(buf);
    if (mal || g_ridx < 0) { if (g_ridx >= 0) r_termina(); return -1; }
    { int64_t hs = hora_local_s(); g_rctl->a[4] = (uint32_t)hs; g_rctl->a[5] = (uint32_t)((uint64_t)hs >> 32); }   /* SOMA_724: la hora, para el reloj del MVS */
    g_rctl->a[0] = (uint32_t)(variante || ng_pref(s) ? (region & 0xFF) | (variante ? EMU_VARIANTE : 0) | ng_pref(s) : region == 0xFF ? -1 : region); g_rctl->cmd = EMU_C_ARRANCA;   /* SOMA_724: y AES/MVS */ RBAR();
    g_rctl->seq = g_rctl->seq + 1; usermode_avisa(g_ridx);
    t0 = timer_get_uptime_ms();
    while (g_rctl->estado == EMU_E_PIDE && r_vivo() && timer_get_uptime_ms() - t0 < 20000) thread_sleep(2);
    RBAR();
    int e = g_rctl->estado;
    if (e != EMU_E_LISTO) {
        int rechaza = e == EMU_E_ERROR && g_rctl->r[7] == 1;
        if (rechaza) { uint32_t k = 0; for (; k + 1 < pcap && k + 1 < sizeof g_rctl->err && g_rctl->err[k]; k++) por[k] = g_rctl->err[k]; por[k] = 0; }
        r_termina();
        return rechaza ? 1 : -1;
    }
    { uint32_t et = g_rctl->estado_tam; g_r_est_tam = et > EMU_EST_MAX ? EMU_EST_MAX : et; }   /* SOMA_715: a trozos; SOMA_877_LECTURA_UNICA */
    g_r_pal = g_rctl->r[4] != 0; g_r_tv = 320; g_r_nucleo = 0;
    return 0;
}
#endif
/* SOMA_692_NEOGEO: las consolas con la ROM a trozos y la BIOS aparte */
#ifndef EMU_REMOTO
static uint8_t *g_rom_grande, *g_pieza[EMU_PIEZAS_K];
#endif
static void carga_trozos(const struct emu_sis *s, const char *ruta, int64_t tam)
{
    if (tam <= 0 || tam > (int64_t)s->rom_max) { error("Esa ROM es demasiado grande."); return; }
    S = 0; M = 0;
#ifdef EMU_REMOTO
    char pq[160];
    avisa("Cargando\342\200\246");
    int e = r_lanza_trozos(s, ruta, (uint32_t)tam, s->region && g_region >= 0 && g_region < 3 ? g_region : 0xFF, pq, sizeof pq);
    if (e) {
        char m[240]; m[0] = 0;
        if (e > 0) { cat(m, "Esa ROM no se puede jugar en la ", sizeof m); cat(m, s->nombre, sizeof m); cat(m, ".", sizeof m); if (pq[0]) { cat(m, " ", sizeof m); cat(m, pq, sizeof m); } }
        else cat(m, "No se pudo arrancar la consola (sin memoria, sin procesos libres o el archivo no se lee).", sizeof m);
        error(m); return;
    }
    r_arrancado(s, ruta);
#else
    if (g_rom_grande) kfree(g_rom_grande);
    g_rom_grande = (uint8_t *)kmalloc((size_t)tam);
    if (!g_rom_grande || lee_trozo(ruta, 0, g_rom_grande, (uint32_t)tam)) { error("No puedo leer ese archivo (o no hay memoria)."); return; }
    const uint8_t *pz[EMU_PIEZAS_K] = { 0 }; uint32_t pt[EMU_PIEZAS_K] = { 0 }; int variante = 0;
    for (uint32_t id = 1; s->piezas && id < EMU_PIEZAS_K && s->piezas[id - 1]; id++) {
        char rp[220]; int var = 0;
        int t = busca_bios(s, id, ruta, rp, sizeof rp, &var);
        if (g_pieza[id]) { kfree(g_pieza[id]); g_pieza[id] = 0; }
        if (t > 0 && (g_pieza[id] = (uint8_t *)kmalloc((size_t)t)) && !lee_trozo(rp, 0, g_pieza[id], (uint32_t)t)) { pz[id] = g_pieza[id]; pt[id] = (uint32_t)t; }
        if (id == 1) variante = var;
    }
    if (!E || g_e_tam != s->tam) { if (E) kfree(E); E = kmalloc(s->tam); g_e_tam = E ? s->tam : 0; }
    if (!E) { error("No hay memoria para la consola."); return; }
    { uint8_t *z = (uint8_t *)E; for (uint32_t i = 0; i < s->tam; i++) z[i] = 0; }
    int reg = s->region && g_region >= 0 && g_region < 3 ? g_region : 0xFF;
    emu_hora_s = hora_local_s();                                        /* SOMA_724 */
    if (g_zip_extra && ngz_es_zip(g_rom_grande, (uint32_t)tam)) {        /* SOMA_738_ZIP */
        uint32_t t = 0; uint8_t *z = emu_zip_saca(g_rom_grande, (uint32_t)tam, &t);
        if (!z) { error("No se pudo descomprimir la ROM de ese .zip."); return; }
        kfree(g_rom_grande); g_rom_grande = z; tam = t;
    }
    if (s->carga_piezas ? s->carga_piezas(E, g_rom_grande, (uint32_t)tam, pz + 1, pt + 1, variante || ng_pref(s) ? (reg & 0xFF) | (variante ? EMU_VARIANTE : 0) | ng_pref(s) : reg == 0xFF ? -1 : reg, ruta)
                        : s->carga(E, g_rom_grande, (uint32_t)tam, reg == 0xFF ? -1 : reg, ruta)) {   /* SOMA_715: sin BIOS aparte */
        char m[240]; m[0] = 0; cat(m, "Esa ROM no se puede jugar en la ", sizeof m); cat(m, s->nombre, sizeof m); cat(m, ".", sizeof m);
        const char *pq = s->no_juega ? s->no_juega(g_rom_grande, (uint32_t)tam) : 0;
        if (pq) { cat(m, " ", sizeof m); cat(m, pq, sizeof m); }
        error(m); return;
    }
    S = s;
    cpy(g_ruta, ruta, sizeof g_ruta);
    md_base(ruta, g_base, sizeof g_base); g_rec_k_leido = 0;              /* SOMA_907 */
    const char *t = S->titulo(E);
    cpy(g_titulo, t && t[0] ? t : g_base, sizeof g_titulo);
    carga_sram();
    S->salida(E, 0);
    g_pal = S->pal(E);
    g_pausa = 0; g_jugando = 1;
    if (!g_nj_on) rec_pon(ruta);
    char m[160]; m[0] = 0; cat(m, S->nombre, sizeof m); cat(m, ": ", sizeof m); cat(m, g_titulo, sizeof m); cat(m, "  (", sizeof m); cat(m, S->region_txt(E), sizeof m); cat(m, ")  \302\267  Esc: men\303\272", sizeof m);   /* SOMA_745: como salir al menu */
    avisa(m);
    guia_pon();                                                          /* SOMA_747_GUIA */
    jt_empieza(S, ruta, g_titulo);                                     /* SOMA_696_JUEGOTECA */
#endif
}
static void carga_rom(void)
{
    char ruta[220]; cpy(ruta, g_ruta_pedida, sizeof ruta);
    if (g_jugando) { if (!g_nj_on) guarda_al_salir(); guarda_sram(); g_jugando = 0; }   /* SOMA_726: y donde ibas, en la ranura 9 (SOMA_1411: lo del estudio, no) */
    if (!g_rom) g_rom = (uint8_t *)kmalloc(MD_ROM_MAX);
    if (!g_frente) g_frente = (uint32_t *)kmalloc(sizeof(uint32_t) * EF_MAX_W * EF_MAX_H);   /* SOMA_695: cabe la imagen filtrada */
    if (!g_rom || !g_frente) { error("No hay memoria para la consola."); return; }
    if (disco_es_ext(ruta)) {                                          /* SOMA_715_NEOGEO_CD: un disco, a trozos, como contenedor */
        g_dv.activo = 0;
        if (dv_prepara(&g_dv, ruta)) { error("No puedo leer ese disco: abre el .cue (con sus .bin al lado) o el .iso."); return; }
        const struct emu_sis *s0 = emu_detecta(ruta, g_dv.cab, DISCO_CAB, (uint32_t)g_dv.total);
        if (!s0 || !s0->trozos) { error("Ese disco no es de ninguna consola que sepa jugar (los de Neo Geo CD llevan IPL.TXT)."); return; }
        carga_trozos(s0, ruta, (int64_t)g_dv.total);
        return;
    }
    const struct emu_sis *zs = 0; g_zip_extra = 0;
    {                                                                  /* SOMA_692_NEOGEO: las que van a trozos no se leen enteras aqui */
        int64_t tt = tam_archivo(ruta); uint8_t cab[0x200];
        uint32_t nc = tt <= 0 ? 0 : tt < 0x200 ? (uint32_t)tt : 0x200u;
        const struct emu_sis *s0 = nc && !lee_trozo(ruta, 0, cab, nc) ? emu_detecta(ruta, cab, nc, (uint32_t)(tt > 0xFFFFFFFFll ? 0xFFFFFFFFll : tt)) : 0;
        if (!s0 && nc >= 4 && acaba(ruta, ".zip")) {                     /* SOMA_738_ZIP: una ROM de cualquier consola dentro de un .zip */
            uint32_t t = 0; char nom[200];
            if (zip_mira(ruta, tt, nom, sizeof nom, &t, &zs) || !zs) { error("Ese .zip no tiene dentro ninguna ROM que sepa jugar (o est\303\241 cifrado)."); return; }
            if (t > zs->rom_max) { error("La ROM de ese .zip es demasiado grande."); return; }
            if (zs->trozos) { carga_trozos(zs, ruta, tt); return; }      /* SOMA_884_NEOGEO_ZIP: un juego de Neo Geo, entero */
            g_zip_extra = t; s0 = zs;
        }
        if (s0 && s0->trozos) { carga_trozos(s0, ruta, tt); return; }
    }
    uint32_t n = 0;
    if (!lee_archivo(ruta, &n, MD_ROM_MAX, g_rom)) {
        if (n > MD_ROM_MAX) error("Esa ROM es demasiado grande (m\303\241s de 8 MB).");
        else error("No puedo leer ese archivo.");
        return;
    }
    const struct emu_sis *s = zs ? zs : emu_detecta(ruta, g_rom, n < 0x200 ? n : 0x200, n);   /* SOMA_738_ZIP: la de dentro del .zip */
    if (!s || n > s->rom_max) {
        char m[160]; m[0] = 0; cat(m, "Ese archivo no es una ROM que sepa jugar (", sizeof m); cat(m, emu_extensiones(), sizeof m); cat(m, ").", sizeof m);
        error(m); return;
    }
#ifdef EMU_REMOTO
    {                                                                  /* SOMA_577_EMULADORES_FUERA: la ROM, a su proceso */
        char pq[160];
        S = 0; M = 0;
        int e = r_lanza(s, g_rom, n, s->region && (g_region < 3 || s == &EMU_A26) ? g_region : -1, ruta, pq, sizeof pq);   /* SOMA_691: 3 = SECAM, solo el 2600 */
        if (e) {
            char m[240]; m[0] = 0;
            if (e > 0) { cat(m, "Esa ROM no se puede jugar en la ", sizeof m); cat(m, s->nombre, sizeof m); cat(m, ".", sizeof m); if (pq[0]) { cat(m, " ", sizeof m); cat(m, pq, sizeof m); } }
            else cat(m, "No se pudo arrancar la consola (sin memoria o sin procesos libres).", sizeof m);
            error(m); return;
        }
        r_arrancado(s, ruta);
        return;
    }
#endif
    if (!E || g_e_tam != s->tam) {
        if (E) kfree(E);
        E = kmalloc(s->tam); g_e_tam = E ? s->tam : 0;
        if (!E) { S = 0; M = 0; error("No hay memoria para la consola."); return; }
    }
    { uint8_t *z = (uint8_t *)E; for (uint32_t i = 0; i < s->tam; i++) z[i] = 0; }
    S = s; M = s == &EMU_MD ? (struct md *)E : 0;
    uint8_t *rom_j = g_rom;
    if (zs) {                                                            /* SOMA_738_ZIP: aqui (AArch64 no tiene ring 3) */
        if (g_rom_zip) { kfree(g_rom_zip); g_rom_zip = 0; }
        uint32_t t = 0; g_rom_zip = emu_zip_saca(g_rom, n, &t);
        if (!g_rom_zip) { error("No se pudo descomprimir la ROM de ese .zip."); S = 0; M = 0; return; }
        rom_j = g_rom_zip; n = t;
    }
    if (S->carga(E, rom_j, n, S->region && (g_region < 3 || S == &EMU_A26) ? g_region : -1, ruta)) {
        char m[200]; m[0] = 0; cat(m, "Esa ROM no se puede jugar en la ", sizeof m); cat(m, S->nombre, sizeof m); cat(m, ".", sizeof m);
        const char *pq = S->no_juega ? S->no_juega(rom_j, n) : 0;   /* SOMA_380_SNES: y por que */
        if (pq) { cat(m, " ", sizeof m); cat(m, pq, sizeof m); }
        error(m); S = 0; M = 0; return;
    }
    cpy(g_ruta, ruta, sizeof g_ruta);
    md_base(ruta, g_base, sizeof g_base); g_rec_k_leido = 0;              /* SOMA_907 */
    const char *t = S->titulo(E);
    cpy(g_titulo, t && t[0] ? t : g_base, sizeof g_titulo);
    carga_sram();
    S->salida(E, 0);
    g_pal = S->pal(E);
    g_pausa = 0; g_jugando = 1;
    if (!g_nj_on) rec_pon(ruta);
    char m[160]; m[0] = 0; cat(m, S->nombre, sizeof m); cat(m, ": ", sizeof m); cat(m, g_titulo, sizeof m); cat(m, "  (", sizeof m); cat(m, S->region_txt(E), sizeof m); cat(m, ")  \302\267  Esc: men\303\272", sizeof m);   /* SOMA_745: como salir al menu */
    avisa(m);
    guia_pon();                                                          /* SOMA_747_GUIA */
    jt_empieza(S, ruta, g_titulo);                                     /* SOMA_696_JUEGOTECA */
}
/* SOMA_726_JUGADOR: guardar la partida en una ranura (0-9; la 9 es "donde lo dejaste": se guarda sola al cambiar de juego o pararlo) */
/* el estado de la partida, entero (kmalloc; *k bytes), o 0 */
static uint8_t *estado_saca(uint32_t *k)
{
    *k = 0;
#ifdef EMU_REMOTO
    uint32_t t = g_r_est_tam ? g_r_est_tam : 1; uint8_t *b = (uint8_t *)kmalloc(t);
    if (!b) return 0;
    uint32_t tot = 0;
    for (uint32_t off = 0;;) {                                     /* SOMA_715_NEOGEO_CD: a trozos de EMU_BUF_MAX */
        if (r_orden(EMU_C_GUARDA, off, 0, 0, 0, 0)) { kfree(b); return 0; }
        uint32_t t0 = (uint32_t)g_rctl->r[0], n = (uint32_t)g_rctl->r[1];   /* una sola lectura de cada uno */
        if (!off) tot = t0;
        if (t0 != tot || tot > t || off > tot || n > EMU_BUF_MAX || n > tot - off) break;
        if (n) r_cp(EMU_BUF_OFF, b + off, n, 0);
        off += n;
        if (off == tot) { *k = tot; break; }
        if (!n) break;
    }
#else
    uint32_t t = S->estado_tam(); uint8_t *b = (uint8_t *)kmalloc(t);
    if (!b) return 0;
    *k = S->estado_guarda(E, b, t);
#endif
    if (!*k) { kfree(b); return 0; }
    return b;
}
static int estado_guarda_en(int ranura)
{
    uint32_t k = 0; uint8_t *b = estado_saca(&k);
    if (!b) return 0;
    char n[64], e[6] = ".e0"; e[2] = (char)('0' + ranura); nombre_guardado(n, sizeof n, e);
    int ok = vfs_write(n, (const char *)b, k) >= 0;
    kfree(b);
    return ok;
}
/* SOMA_907_DECO_RECORRIDO: mientras juegas a la Mega Drive, una partida guardada cada REC_MS de juego (".r00" a ".r31", en el
 * mismo sitio que las tuyas, dando la vuelta; ".rix" dice cual toca). El Deconstructor las usa (con las ranuras .e0 a .e9) para
 * ver las fases a las que llegaste tu: el solo, jugando a ciegas, no pasa de la primera pantalla. La escribe otro hilo, como la
 * memoria del cartucho (SOMA_796): el hilo de la partida solo copia el estado. megadrive recorrido on|off. */
#define REC_MS  45000u
#define REC_N   32u
static int g_rec_on = 1; static uint32_t g_rec_k;
static uint8_t *volatile g_rec_buf; static uint32_t g_rec_n; static char g_rec_ruta[64], g_rec_rix[64]; static uint8_t g_rec_sig; static volatile int g_rec_ocupado;
static uint32_t g_rec_hechas;                                            /* en esta sesion (para megadrive recorrido) */
/* SOMA_915_RECORRIDO_TOPE: las partidas del recorrido no crecen sin fin. Eran hasta 32 por juego y nadie las borraba; la memoria de
 * archivos de SOMA (RamFS/SOMAFS) tiene 256 entradas, asi que con siete u ocho juegos se llenaba. Ahora:
 *   - /etc/recorrido.lst apunta los juegos con recorrido, el ultimo jugado primero; solo se guardan los de los REC_JUEGOS ultimos:
 *     al empezar con otro, se borran las partidas (.r00-.r31 y .rix) del que lleva mas tiempo sin jugarse;
 *   - si aun asi la memoria de archivos esta muy llena (REC_LLENO de cada 4 entradas usadas), se borran las de los demas juegos y,
 *     si no basta, esa partida no se guarda (g_rec_omitidas, lo dice megadrive recorrido).
 * Las tuyas (.e0-.e9, la SRAM) nunca se tocan. Lo hace el hilo que escribe (rec_escribe), no el de la partida. */
#define REC_JUEGOS 3
#ifndef FS_MAX_FILES
#define FS_MAX_FILES 256                                               /* (las pruebas del anfitrion no traen fs.h) */
#endif
#define REC_LISTA  "/etc/recorrido.lst"
static char g_rec_juego[64];                                           /* "/md/Sonic": la partida que se escribe (sin la extension) */
static uint32_t g_rec_omitidas, g_rec_borradas;
static void rec_borra_juego(const char *j)
{
    for (uint32_t k = 0; k < REC_N; k++) {
        char r[72]; r[0] = 0; cat(r, j, sizeof r); char e[5] = ".r00"; e[2] = (char)('0' + k / 10u); e[3] = (char)('0' + k % 10u); cat(r, e, sizeof r);
        if (vfs_delete(r) == 0) g_rec_borradas++;
    }
    char r[72]; r[0] = 0; cat(r, j, sizeof r); cat(r, ".rix", sizeof r); (void)vfs_delete(r);
}
/* pone j delante en la lista y borra las partidas de los que sobran (con solo = 1, de todos menos j). 1 si la lista cambio */
static int rec_lista_usa(const char *j, int solo)
{
    static char l[REC_JUEGOS + 8][64]; int n = 0;
    uint32_t tn = 0; char *b = vfs_read_alloc(REC_LISTA, &tn);
    cpy(l[n++], j, 64);
    if (b) {
        for (char *x = b; *x; ) {
            char *f = x; while (*f && *f != '\n') f++;
            char c = *f; *f = 0;
            if (x[0] == '/' && !iguales(x, j) && n < REC_JUEGOS + 8) cpy(l[n++], x, 64);
            *f = c; x = *f ? f + 1 : f;
        }
    }
    int quedan = solo ? 1 : REC_JUEGOS;
    for (int i = quedan; i < n; i++) rec_borra_juego(l[i]);
    if (n > quedan) n = quedan;
    static char t[(REC_JUEGOS + 8) * 66]; t[0] = 0;
    for (int i = 0; i < n; i++) { cat(t, l[i], sizeof t); cat(t, "\n", sizeof t); }
    int cambio = !b || !iguales(b, t);
    if (b) kfree(b);
    if (cambio) (void)vfs_write(REC_LISTA, t, sl(t));
    return cambio;
}
static int rec_lleno(void)
{
    uint32_t f = 0, by = 0, d = 0; vfs_get_stats(&f, &by, &d);
    return f + 2u > (uint32_t)FS_MAX_FILES * 3u / 4u;
}
static void rec_escribe(void *a)
{
    (void)a;
    if (g_rec_buf && g_rec_juego[0]) {                                   /* SOMA_915_RECORRIDO_TOPE */
        (void)rec_lista_usa(g_rec_juego, 0);
        if (rec_lleno()) { (void)rec_lista_usa(g_rec_juego, 1); if (rec_lleno() && vfs_size(g_rec_ruta) < 0) { g_rec_omitidas++; kfree(g_rec_buf); g_rec_buf = 0; } }
    }
    if (g_rec_buf) {
        if (vfs_write(g_rec_ruta, (const char *)g_rec_buf, g_rec_n) >= 0) { (void)vfs_write(g_rec_rix, (const char *)&g_rec_sig, 1); g_rec_hechas++; }
        kfree(g_rec_buf); g_rec_buf = 0;
    }
    __atomic_store_n(&g_rec_ocupado, 0, __ATOMIC_RELEASE);
}
static int rec_vale(void) { return g_rec_on && S == &EMU_MD; }          /* de momento, la Mega Drive (la que usa el Deconstructor) */
static void rec_guarda(void)
{
    if (!rec_vale() || __atomic_load_n(&g_rec_ocupado, __ATOMIC_ACQUIRE) || g_rec_buf) return;
    if (!g_rec_k_leido) {                                                 /* por donde iba (de otras veces) */
        char rx[64]; nombre_guardado(rx, sizeof rx, ".rix"); uint32_t n = 0; char *d = vfs_read_alloc(rx, &n);
        g_rec_k = d && n >= 1 ? (uint8_t)d[0] % REC_N : 0; if (d) kfree(d); g_rec_k_leido = 1;
    }
    uint32_t k = 0; uint8_t *b = estado_saca(&k);
    if (!b) return;
    char e[6] = ".r00"; e[2] = (char)('0' + g_rec_k / 10u); e[3] = (char)('0' + g_rec_k % 10u);
    nombre_guardado(g_rec_ruta, sizeof g_rec_ruta, e); nombre_guardado(g_rec_rix, sizeof g_rec_rix, ".rix");
    nombre_guardado(g_rec_juego, sizeof g_rec_juego, "");                /* SOMA_915_RECORRIDO_TOPE */
    g_rec_k = (g_rec_k + 1u) % REC_N; g_rec_sig = (uint8_t)g_rec_k;
    g_rec_n = k; g_rec_buf = b;
    __atomic_store_n(&g_rec_ocupado, 1, __ATOMIC_RELEASE);
#ifdef WEB_HOST_TEST
    rec_escribe(0);
#else
    if (!thread_create("consolas-recorrido", rec_escribe, 0)) rec_escribe(0);
#endif
}
static volatile int g_seguir;                                         /* SOMA_726: al cargar, volver a donde se dejo (ranura 9) */
static void guarda_al_salir(void) { if (g_jugando && S) (void)estado_guarda_en(9); }
static void nj_ordena(int o);                                         /* SOMA_1411: md_atras.inc */
static void orden(void)
{
    int o = g_orden; g_orden = O_NADA;
    switch (o) {
    case O_CARGA: carga_rom(); g_nd.pide = g_nd.nc || g_nd.np;       /* SOMA_1419 */
        if (g_jugando && g_seguir) {                                   /* SOMA_726: donde lo dejaste */
            char n[64]; nombre_guardado(n, sizeof n, ".e9");
            if (tam_archivo(n) > 0) { g_orden_arg = 9; g_orden = O_CARGA_EST; }
        }
        g_seguir = 0; break;
    case O_REINICIO: if (g_jugando) {
        guarda_sram();
#ifdef EMU_REMOTO
        if (r_orden(EMU_C_REINICIA, 0, 0, 0, 0, 0) || r_orden(EMU_C_SALIDA, 0, 0, 0, 0, 0)) break;
#else
        S->reinicia(E); S->salida(E, 0);
#endif
        avisa("Reiniciada."); } break;
    case O_GUARDA: if (g_jugando) {
        if (estado_guarda_en(g_orden_arg)) { char m[60]; m[0] = 0; cat(m, "Partida guardada en la ranura ", sizeof m); num(m, sizeof m, g_orden_arg); avisa(m); }
        else error("No se pudo guardar la partida."); } break;
    case O_CARGA_EST: if (g_jugando) {
        char n[64], e[6] = ".e0"; e[2] = (char)('0' + g_orden_arg); nombre_guardado(n, sizeof n, e);
        uint32_t k = 0; char *b = vfs_read_alloc(n, &k);
        if (!b) { char m[60]; m[0] = 0; cat(m, "No hay nada en la ranura ", sizeof m); num(m, sizeof m, g_orden_arg); error(m); break; }
#ifdef EMU_REMOTO
        int mal = 1;
        int caido = 0;
        for (uint32_t off = 0; k && k <= EMU_EST_MAX && off < k; ) {     /* SOMA_715_NEOGEO_CD: a trozos de EMU_BUF_MAX */
            uint32_t n = k - off > EMU_BUF_MAX ? EMU_BUF_MAX : k - off;
            r_cp(EMU_BUF_OFF, (uint8_t *)b + off, n, 1);
            if (r_orden(EMU_C_CARGA_EST, n, off, k, 0, 0)) { caido = 1; break; }
            off += n;
            if (g_rctl->r[0] != 0) break;
            if (off == k) mal = 0;
        }
        if (caido) { kfree(b); break; }
        if (mal) error("Esa partida no es de esta versi\303\263n o est\303\241 da\303\261ada.");
#else
        if (S->estado_carga(E, (const uint8_t *)b, k)) error("Esa partida no es de esta versi\303\263n o est\303\241 da\303\261ada.");
#endif
        else { char m[60]; m[0] = 0; cat(m, "Partida cargada de la ranura ", sizeof m); num(m, sizeof m, g_orden_arg); avisa(m); }
        kfree(b); } break;
    case O_PARA: if (g_jugando) { guarda_al_salir(); guarda_sram(); g_jugando = 0; }   /* SOMA_726 */
        jt_guarda();                                                   /* SOMA_696_JUEGOTECA */
#ifdef EMU_REMOTO
        r_termina();                                                   /* SOMA_577: el proceso y su memoria se van con el juego */
#endif
        break;
    default: nj_ordena(o); break;                                    /* SOMA_1411_NEOGEO_ESTUDIO */
    }
}
/* SOMA_718_MD_FLUIDEZ: el hilo de la consola escribia la imagen mientras la ventana la pintaba: a veces salia media imagen de un cuadro
 * y media del siguiente (un corte que se ve como un tiron). Ahora escribe en una segunda imagen (g_atras) y, ya entera, la cambia por
 * la de delante con el cerrojo cogido; la ventana pinta con el cerrojo cogido. Ninguno espera mas que un cambio de punteros o un pintado. */
static struct kmutex g_frente_lk; static volatile int g_frente_lk_ok;
static uint32_t *g_atras;
static void frente_cierra(void) { if (!g_frente_lk_ok) { kmutex_init(&g_frente_lk, "consolas imagen"); g_frente_lk_ok = 1; } kmutex_lock(&g_frente_lk); }
static void frente_abre(void) { kmutex_unlock(&g_frente_lk); }
void gui_despierta(void);                                             /* SOMA_743 (gui.c) */
static void frente_pon(uint32_t *d, int filw, int filh, int w, int h, int tv)   /* d ya tiene el cuadro entero */
{
    frente_cierra();
    if (d == g_atras) { g_atras = g_frente; g_frente = d; }
    g_filw = filw; g_filh = filh; g_fw = w; g_fh = h; g_ftv = tv; g_seq++;
    frente_abre();
#ifndef WEB_HOST_TEST
    gui_despierta();                                                     /* SOMA_743: que el escritorio lo ensene ya (no al siguiente latido) */
#endif
}
static void copia_frente(void)
{
    if (!g_atras) g_atras = (uint32_t *)kmalloc(sizeof(uint32_t) * EF_MAX_W * EF_MAX_H);
    uint32_t *d = g_atras ? g_atras : g_frente;                        /* sin memoria para la segunda, como antes */
#ifdef EMU_REMOTO
    if (g_ridx >= 0) {                                                 /* SOMA_577: lo dejo el proceso en la region compartida */
        int w0 = g_rctl->r[0], h = g_rctl->r[1], tv = g_rctl->r[2], w = w0;   /* una sola lectura de cada uno */
        if (w < 0 || h < 0 || w > (int)EMU_IMG_W || h > (int)EMU_IMG_H) return;
        if (w > FW) w = FW;
        if (h > FH) h = FH;
        int fw = g_rctl->fil_w, fh = g_rctl->fil_h;                     /* SOMA_695_FILTROS: si la hay, la imagen filtrada */
        if (tv < 1 || tv > 2 * FW) tv = w;
        if (fw > 0 && fh > 0 && fw <= (int)EMU_FIL_W && fh <= (int)EMU_FIL_H) {
            r_cp(EMU_FIL_OFF, (uint8_t *)d, (uint32_t)fw * (uint32_t)fh * 4u, 0);
            frente_pon(d, fw, fh, w, h, tv);
        } else {
            for (int y = 0; y < h; y++) r_cp(EMU_IMG_OFF + (uint32_t)y * (uint32_t)w0 * 4u, (uint8_t *)&d[y * FW], (uint32_t)w * 4u, 0);
            frente_pon(d, 0, 0, w, h, tv);
        }
        return;
    }
#endif
    int w = 0, h = 0, st = 0; const uint32_t *p = S->imagen(E, &w, &h, &st);
    if (w > FW) w = FW;
    if (h > FH) h = FH;
    int ow = g_dest_w, oh = g_dest_h;
    if (g_filtro && ow > 0 && oh > 0 && ow <= EF_MAX_W && oh <= EF_MAX_H) {   /* SOMA_695_FILTROS: aqui (AArch64), en este hilo */
        static struct ef_estado *ef;
        if (!ef) { ef = (struct ef_estado *)kmalloc(sizeof *ef); if (ef) { uint8_t *z = (uint8_t *)ef; for (uint32_t i = 0; i < sizeof *ef; i++) z[i] = 0; } }
        if (ef) { ef_aplica(ef, g_filtro, p, w, h, st, d, ow, oh); frente_pon(d, ow, oh, w, h, S->ancho_tv(E, w)); return; }
    }
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) d[y * FW + x] = p[y * st + x];
    frente_pon(d, 0, 0, w, h, S->ancho_tv(E, w));
}
/* SOMA_449_CONSOLAS: cada cuadro se emula en un nucleo secundario reservado mientras dura la partida (el escritorio, la red y lo
 * demas siguen en el 0 y ya no le quitan tiempo al juego). Las consolas solo calculan sobre su estado: se puede. Sin nucleos libres
 * (o con "megadrive nucleo off"), en este hilo, como antes. */
static int g_nucleo = -1, g_multinucleo = 1;
static int g_atar = 1; static volatile int g_atado, g_img_y;   /* g_img_y: la fila de arriba de la imagen del juego (la pone pinta_juego) */              /* SOMA_905_ATAR_RETRAZADO: megadrive atar on|off; si el ultimo cuadro fue atado */
static void emu_suelta_nucleo(void) { if (g_nucleo > 0) { smp_kjob_release(g_nucleo); g_nucleo = -1; } }
#ifndef EMU_REMOTO                                                     /* SOMA_577: con el proceso, el cuadro secundario lo pide el */
static uint64_t g_nucleo_t, g_cuadros_nucleo;
struct cuadro_tr { const struct emu_sis *s; void *e; int dibuja; };
static void cuadro_en_nucleo(int idx, int n, void *arg) { (void)idx; (void)n; struct cuadro_tr *t = (struct cuadro_tr *)arg; t->s->cuadro(t->e, t->dibuja); }
static void emu_cuadro(int dibuja)
{
    if (!g_multinucleo) emu_suelta_nucleo();
    else if (g_nucleo < 0 && timer_get_uptime_ms() - g_nucleo_t >= 1000) { g_nucleo_t = timer_get_uptime_ms(); g_nucleo = smp_kjob_reserve(); }
    if (g_nucleo > 0) {
        struct cuadro_tr t = { S, E, dibuja };
        smp_kjob_start(g_nucleo, cuadro_en_nucleo, &t);
        while (!smp_kjob_done(g_nucleo)) thread_sleep(1);                /* mientras, el nucleo 0 hace lo demas */
        g_cuadros_nucleo++;
        return;
    }
    S->cuadro(E, dibuja);
}
#endif
/* SOMA_577_EMULADORES_FUERA: lo que el hilo pide a la consola, en el nucleo (pruebas, aarch64) o en su proceso */
static void x_salida(int frec)
{
#ifdef EMU_REMOTO
    if (g_ridx >= 0) (void)r_orden(EMU_C_SALIDA, (uint32_t)frec, 0, 0, 0, 0);
#else
    if (S && E) S->salida(E, frec);
#endif
}
static int x_pal(void)
{
#ifdef EMU_REMOTO
    return g_r_pal;
#else
    return S->pal(E);
#endif
}
/* SOMA_759_BANCO_SNES: megadrive medir. g_med lo escribe el hilo de la partida (y em_visto, el de la ventana); la orden pide
 * empezar con g_med_pide y el hilo la pone a cero, asi no se cruzan. */
static struct emu_med g_med;
static volatile int g_med_pide;                                          /* 1 = empezar de cero */
static uint32_t g_med_emu, g_med_fil;                                    /* lo que dijo el ultimo cuadro (us) */
static int g_insp; static struct ng_medida g_insp_m;                     /* SOMA_1401_NEOGEO_INSPECTOR: megadrive inspector (lo ultimo que midio el proceso) */
static int g_fil_partes;                                                 /* SOMA_797_CRT: en cuantos nucleos se aplico el ultimo modo de imagen */
static uint32_t us_de(uint64_t ciclos) { uint64_t t = MED_POR_MS ? ciclos * 1000u / MED_POR_MS : 0; return t > 0xFFFFFFFFu ? 0xFFFFFFFFu : (uint32_t)t; }
static uint64_t ahora_us(void) { return MED_POR_MS ? MED_CICLOS() * 1000u / MED_POR_MS : timer_get_uptime_ms() * 1000u; }
#include "md_atras.inc"                                               /* SOMA_1411_NEOGEO_ESTUDIO: volver atras y repetir */
/* mandos, un cuadro (dibujado o no) y su sonido: devuelve los pares de muestras en g_audio_buf (<0 si la consola se paro) */
static int x_cuadro(int dibuja)
{
#ifdef EMU_REMOTO
    g_rctl->a[5] = extra_ventana();                                       /* SOMA_691_ATARI_MANDOS */
    if (S->teclado) { uint8_t k[32]; teclas_pc(k); for (int i = 0; i < 32; i++) g_rctl->teclas[i] = k[i]; }   /* SOMA_705_MSX */
    uint32_t fl = g_multinucleo ? 0 : EMU_F_SIN_HILOS;                 /* SOMA_695_FILTROS: el modo y el tamano */
    if (g_filtro && !g_plano && g_dest_w > 0 && g_dest_h > 0 && g_dest_w <= (int)EMU_FIL_W && g_dest_h <= (int)EMU_FIL_H) fl |= EMU_F_PON(g_filtro, g_dest_w, g_dest_h);
    int insp = g_insp && S == &EMU_NG; if (insp) fl |= EMU_F_MIDE;        /* SOMA_1401 */
    uint32_t b0 = g_botones | g_pad[0] | botones_ventana(), b1 = g_pad[1]; nj_antes(&b0, &b1);   /* SOMA_1411_NEOGEO_ESTUDIO: se apuntan, para volver atras */
    if (r_orden(EMU_C_CUADRO, b0, b1, (uint32_t)g_seis, (uint32_t)dibuja, fl)) return -1;
    if (insp) r_cp(EMU_MED_OFF, (uint8_t *)&g_insp_m, sizeof g_insp_m, 0);
    int n = g_rctl->r[3], pal = g_rctl->r[4], nu = g_rctl->r[5] ? g_rctl->r[6] : 0;
    g_interr = (uint32_t)g_rctl->r[7];
    g_r_pal = pal != 0; g_r_nucleo = nu > 0 && nu < 256 ? nu : 0;
    g_med_emu = us_de(g_rctl->t_emu); g_med_fil = us_de(g_rctl->t_fil);   /* SOMA_759_BANCO_SNES */
    if (dibuja) { g_fil_partes = (int)g_rctl->fil_partes; if (g_med.activa && g_fil_partes == 2) g_med.fil_dos++; }   /* SOMA_797_CRT */
    if (dibuja) copia_frente();
    if (n < 0 || n > (int)EMU_AUD_PARES) n = 0;
    if (n) r_cp(EMU_AUD_OFF, (uint8_t *)g_audio_buf, (uint32_t)n * 4u, 0);
    return n;
#else
    uint32_t b0 = g_botones | g_pad[0] | botones_ventana(), b1 = g_pad[1]; nj_antes(&b0, &b1);   /* SOMA_1411 */
    S->mandos(E, b0, b1, g_seis);
    if (S->extra) S->extra(E, extra_ventana());                          /* SOMA_691_ATARI_MANDOS */
    if (S->teclado) { uint8_t k[32]; teclas_pc(k); S->teclado(E, k); }   /* SOMA_705_MSX */
    if (S == &EMU_NG && ((struct ng *)E)->med_on != g_insp) ng_mide((struct ng *)E, g_insp);   /* SOMA_1401 */
    uint64_t c0 = MED_CICLOS();                                  /* SOMA_759_BANCO_SNES */
    emu_cuadro(dibuja);
    if (S == &EMU_NG && g_insp) g_insp_m = ((struct ng *)E)->med;
    uint64_t c1 = MED_CICLOS();
    g_interr = S->interruptores ? S->interruptores(E) : 0;                                                  /* SOMA_449_CONSOLAS */
    if (dibuja) copia_frente();
    g_med_emu = us_de(c1 - c0); g_med_fil = g_filtro && dibuja ? us_de(MED_CICLOS() - c1) : 0;
    return S->saca(E, g_audio_buf, 2048);
#endif
}
/* SOMA_795_RITMO: la duracion de los cuadros de esta consola y el ajuste fino del sonido (emu_ritmo.h) */
static struct er_ritmo g_ritmo;
static int16_t g_audio_rs[2 * (2048u + 2048u / 128u + 2u)];          /* lo que da un cuadro (como mucho 2048 pares) remuestreado */
static int16_t g_silencio[2 * 1024];
static void sonido_silencio(uint32_t ms)                                 /* rellena la tarjeta (al abrir y si se iba a quedar sin nada) */
{
    uint32_t pares = FREC / 1000u * ms;
    while (pares) { uint32_t k = pares > 1024u ? 1024u : pares; (void)audio_sys_write(g_silencio, k * 4u); pares -= k; }
}
static void emu_hilo(void *arg)
{
    (void)arg;
    int audio = 0, salida = 0, saltar = 0, saltos = 0, cuadros = 0, saltados = 0;
    int sincro = 0;                                                      /* SOMA_885_SIN_DESGARRO: volcado sin desgarro mientras se juega */
    uint64_t siguiente = 0, t_fps = timer_get_uptime_ms(), t_sram = 0, t_jt = 0, t_med = 0;
    er_reinicia(&g_ritmo);
    while (g_hilo_vivo) {
        if (g_orden) { g_ocupado = 1; orden(); g_ocupado = 0; salida = 0; er_reinicia(&g_ritmo); if (audio) er_sonido_empieza(&g_ritmo); }   /* SOMA_795: otra partida o reiniciada: su sonido otra vez */
        uint64_t ahora = timer_get_uptime_ms();
        int activo = g_jugando && !g_pausa && ahora - g_ult_tick < 500;
        if (g_med_pide) { g_med_pide = 0; em_reinicia(&g_med); g_med.activa = 1; t_med = 0; fb_medida_cero(); }   /* SOMA_903_MEDIR_VOLCADO */   /* SOMA_759_BANCO_SNES */
        if (g_med.activa) {
            if (activo && t_med && ahora > t_med && ahora - t_med < 1000) g_med.jugado_ms += ahora - t_med;
            if (!activo && t_med) em_pausa(&g_med);
            t_med = activo ? ahora : 0;
        }
        if (activo && t_jt && ahora > t_jt) jt_cuenta(ahora - t_jt);    /* SOMA_696_JUEGOTECA: el tiempo jugado */
        t_jt = activo ? ahora : 0;
#ifndef WEB_HOST_TEST
        if (activo != sincro) { fb_sincro(activo); sincro = activo; }   /* SOMA_885_SIN_DESGARRO */
#endif
        if (!activo) {
            emu_suelta_nucleo();                                         /* SOMA_449: el nucleo vuelve al escritorio */
            if (audio) { audio_sys_close(0); audio = 0; }
            if (g_jugando && ahora - t_sram > 2000) { guarda_sram(); t_sram = ahora; }
            g_fps = 0; g_saltados = 0;
            thread_sleep(20); siguiente = 0;
            continue;
        }
        /* SOMA_795_RITMO: la consola da siempre su sonido, tambien sin el (el 759 midio que emularlo cuesta lo mismo: solo se tiraban
         * las muestras), porque de el sale lo que dura un cuadro de esa consola. Con el sonido quitado, simplemente no se escribe */
        if (!salida) { x_salida(FREC); salida = 1; }
        if (g_sonido && !audio && audio_sys_available() && audio_sys_open(FREC, 0xFFFEu) == 0) { audio = 1; er_sonido_empieza(&g_ritmo); sonido_silencio(ER_OBJETIVO_MS); }
        if (!g_sonido && audio) { audio_sys_close(0); audio = 0; }
        uint32_t us_cuadro = er_periodo_us(&g_ritmo, FREC, x_pal() ? 20000u : 16683u);
        /* SOMA_718_MD_FLUIDEZ: un cuadro se deja sin pintar solo si de verdad vamos atrasados (el reloj mas de un cuadro por delante
         * del que toca). SOMA_795_RITMO: con sonido tambien manda el reloj (antes, la cola de sonido: cuadros a 16, 18 o 20 ms y
         * esperas de 2 ms a la tarjeta), y en microsegundos (antes, milisegundos enteros) */
        /* SOMA_905_ATAR_RETRAZADO: si se lee el barrido y la consola va a menos de un 0,4 % del panel, un cuadro por retrazado: cada
         * cuadro empieza cuando el barrido pasa por la linea de arriba de la imagen y llega al volcado con casi un cuadro de margen,
         * siempre en la misma fase. El 904 midio en el T480s, por reloj, un 69 % de cuadros a un retrazado cada uno y el resto
         * repetidos o perdidos (el scroll a trompicones). La diferencia de ritmo la absorbe el ajuste fino del sonido (795) */
        int atado = 0; uint32_t esp_cruce = 0;
#ifndef WEB_HOST_TEST
        if (g_atar && fb_barrido_med && fb_barrido_med->panel_us && g_ritmo.cuantos >= 16 && er_atable(us_cuadro, fb_barrido_med->panel_us())) {
            atado = 1;
            esp_cruce = fb_barrido_med->cruce(fb_linea_fisica(g_img_y > 0 ? g_img_y : 0));
        }
#endif
        g_atado = atado;
        uint64_t t = ahora_us();
        int atras = 0;
        if (atado) { siguiente = 0; saltar = 0; }
        else {
        if (!siguiente) siguiente = t;
        if (t + 1000 < siguiente) { thread_sleep(1); continue; }
        atras = t > siguiente + us_cuadro;                                                      /* mas de un cuadro tarde */
        siguiente += us_cuadro;
        if (t > siguiente + 100000) siguiente = t;
        }
        if (g_med.activa && atado) em_atado(&g_med, esp_cruce);
        int pinta = !saltar;
        uint64_t c0 = MED_CICLOS();                              /* SOMA_759_BANCO_SNES */
        int n = x_cuadro(pinta); nd_tras_cuadro();                                         /* SOMA_577: en su proceso */
        if (n < 0) continue;
        uint64_t c1 = MED_CICLOS();
        er_apunta(&g_ritmo, n);
        uint32_t delante = 0;
        if (audio && n) {                                                /* SOMA_795: el ajuste fino; la partida no espera nunca al sonido */
            delante = audio_sys_por_delante_ms();
            (void)er_ajusta(&g_ritmo, delante);
            if (delante < ER_HUECO_MS) sonido_silencio(ER_OBJETIVO_MS - delante);   /* tras una parada larga: mejor un silencio que cortes seguidos */
            uint32_t m = er_remuestrea(&g_ritmo, g_audio_buf, (uint32_t)n, g_audio_rs, (uint32_t)(sizeof g_audio_rs / 4u));
            if (delante <= ER_SOBRA_MS && m) (void)audio_sys_write(g_audio_rs, m * 4u);
        }
        if (g_med.activa) {
            if (atras) g_med.atras++;
            em_cuadro(&g_med, pinta, ahora_us(), g_med_emu, pinta ? g_med_fil : 0, us_de(c1 - c0));
            if (audio) { uint64_t st[3]; uint32_t h = audio_sys_status(st) == 0 ? (uint32_t)st[2] : 0;
                         em_sonido(&g_med, 1, delante, us_de(MED_CICLOS() - c1), h); em_ajuste(&g_med, g_ritmo.ppm); }
        }
        if (atras && saltos < 3) { saltar = 1; saltos++; } else { saltar = 0; saltos = 0; }
        if (pinta) cuadros++; else saltados++;                           /* SOMA_718: el contador dice los que se ven, no los que se emulan */
        if (ahora - t_fps >= 1000) { g_fps = cuadros; cuadros = 0; g_saltados = saltados; saltados = 0; t_fps = ahora; }
        if (ahora - t_sram > 3000) { guarda_sram_fondo(); t_sram = ahora; }   /* SOMA_796_CAMINO: la escribe otro hilo */
        {   static uint64_t t_rec, rec_acum;                                 /* SOMA_907_DECO_RECORRIDO: cada REC_MS de juego */
            if (t_rec && ahora > t_rec && ahora - t_rec < 1000) rec_acum += ahora - t_rec;
            t_rec = ahora;
            if (rec_acum >= REC_MS) { rec_acum = 0; rec_guarda(); } }
        thread_yield();
    }
    emu_suelta_nucleo();
    if (audio) audio_sys_close(0);
#ifndef WEB_HOST_TEST
    if (sincro) fb_sincro(0);                                            /* SOMA_885_SIN_DESGARRO */
#endif
}
static void arranca_hilo(void)
{
    if (g_hilo_vivo) return;
    g_hilo_vivo = 1;
    if (!thread_create("consolas", emu_hilo, 0)) { g_hilo_vivo = 0; error("No se pudo arrancar la consola."); }
}

/* ---------------------------------------------------------------- la biblioteca: busca ROM en tus carpetas */
/* SOMA_740_TODAS_LAS_ROM: antes se miraban solo las 96 primeras entradas de cada carpeta (128 en FAT): con la caratula al
 * lado de cada ROM eran unas 48 por consola. Ahora la carpeta entera, hasta LIB_DIR_MAX entradas (unos 15 MB en exFAT) */
#define LIB_DIR_MAX 20000
static struct exfat_dirent *lib_lista_unid(const char *dir, int *n)    /* todas las entradas (kfree), o 0 */
{
    int tot = 0; *n = 0;
    if (unid_listar(dir, 0, 0, &tot) < 0 || tot <= 0) return 0;
    int cap = tot + 16 < LIB_DIR_MAX ? tot + 16 : LIB_DIR_MAX;            /* +16: por si se anade alguna entre medias */
    struct exfat_dirent *d = (struct exfat_dirent *)kmalloc((size_t)cap * sizeof *d);
    if (!d) return 0;
    int k = unid_listar(dir, d, cap, &tot);
    if (k <= 0) { kfree(d); return 0; }
    *n = k; return d;
}
#if defined(__aarch64__)
#define LIB_MAX 16384                                                   /* SOMA_895_LISTA_32000: en aarch64 la imagen del nucleo no tiene sitio para mas (platform.h) */
#else
#define LIB_MAX 32000   /* SOMA_895_LISTA_32000: 32.000 (los indices de 16 bits llegan a 32.767; antes 16384) */                                                   /* SOMA_697: una coleccion de verdad (antes 64); SOMA_739: miles (antes 512); SOMA_834: 16384 (con varias consolas de miles se llenaba y las carpetas que quedaban, con sus caratulas, no se miraban) */
#endif
struct juego { char ruta[220], nombre[80]; uint32_t tam; int8_t jt; int16_t cat, cov; uint32_t cov_ver, h; };   /* SOMA_739: h, el hash de la ruta (para no compararlas todas) */   /* SOMA_698: y su caratula (cov, valida mientras jtc_version() == cov_ver) */   /* SOMA_697: su consola y su ficha (o -1) */
static struct juego g_lib[LIB_MAX]; static int g_nlib, g_lib_hecha;
static uint32_t g_lib_medios;                                                      /* SOMA_384_ROMS_USB: los medios cuando se busco */
static int g_lib_aviso;                                                  /* SOMA_732: al acabar de buscar, decir cuantos (boton Buscar) */
/* SOMA_732_ARRANQUE: la busqueda de ROM se hace en un hilo aparte, sobre una lista propia que la ventana toma al acabar (lib_publica):
 * nunca se para la ventana ni el sistema leyendo cientos de ROM del pendrive. L = 0: directamente en la biblioteca */
#define LIB_IMG_MAX 32768                                               /* SOMA_834_CARATULAS_TODAS: antes 16384 */
static uint32_t lib_hash(const char *r) { uint32_t h = 2166136261u; while (*r) { h ^= (uint8_t)*r++; h *= 16777619u; } return h; }
struct libscan { struct juego *j; int n; char (*img)[220]; int nimg;
                 /* SOMA_742_BUSCA_POCO_A_POCO: lo que ya se conocia (copia de la biblioteca al empezar: sus ROM no se vuelven a leer) y
                  * lo que la ventana ya ha incorporado (pub, ipub) */
                 struct juego *prev; int nprev; int16_t *pidx; int pub, ipub;
                 int16_t *jidx; int llena; };                          /* SOMA_895: el indice de las ya encontradas; y las que no cupieron */
#define LIB_PIDX 65536                                                  /* el indice de las conocidas (hash abierto; LIB_MAX * 2; SOMA_895: antes 32768) */
/* SOMA_895_LISTA_32000: en el indice de las encontradas (jidx), la de ruta r y hash hr; o -1 */
static int lib_jidx_busca(const struct juego *J, const int16_t *ix, uint32_t hr, const char *r)
{
    for (uint32_t k = hr & (LIB_PIDX - 1), v = 0; v < LIB_PIDX && ix[k] >= 0; k = (k + 1) & (LIB_PIDX - 1), v++) {
        const struct juego *p = &J[ix[k]];
        if (p->h != hr) continue;
        const char *a = p->ruta, *b = r; while (*a && *a == *b) { a++; b++; }
        if (!*a && !*b) return ix[k];
    }
    return -1;
}
static void lib_jidx_pon(const struct juego *J, int16_t *ix, int i) { uint32_t k = J[i].h & (LIB_PIDX - 1); while (ix[k] >= 0) k = (k + 1) & (LIB_PIDX - 1); ix[k] = (int16_t)i; }
/* SOMA_742: la que ya estaba en la biblioteca con esa ruta y ese tamano (o 0) */
static const struct juego *lib_conocida(const struct libscan *L, uint32_t hr, const char *r, uint64_t tam)
{
    if (!L || !L->pidx) return 0;
    for (uint32_t k = hr & (LIB_PIDX - 1), v = 0; v < LIB_PIDX && L->pidx[k] >= 0; k = (k + 1) & (LIB_PIDX - 1), v++) {
        const struct juego *p = &L->prev[L->pidx[k]];
        if (p->h != hr || p->tam != (uint32_t)tam) continue;
        const char *a = p->ruta, *b = r; while (*a && *a == *b) { a++; b++; }
        if (!*a && !*b) return p;
    }
    return 0;
}
/* SOMA_742: una entrada mas en la lista de la busqueda: primero se llena y luego se cuenta (la ventana la lee mientras) */
static void lib_cuenta(int *n) { __atomic_store_n(n, *n + 1, __ATOMIC_RELEASE); }
/* SOMA_384_ROMS_USB: una ROM encontrada (una sola vez aunque se llegue por dos carpetas) */
static void lib_anade_en(struct libscan *L, const char *r, uint64_t tam, int bigfs_ok)
{
    struct juego *LJ = L ? L->j : g_lib; int *LN = L ? &L->n : &g_nlib;
    if (jtc_es_imagen(r)) {                                              /* SOMA_698_CARATULAS: las de las carpetas de caratulas */
        if (!L) (void)jtc_anade(r, 0);
        else if (L->nimg < LIB_IMG_MAX && jtc_en_carpeta(r) && sl(r) < 220) { cpy(L->img[L->nimg], r, 220); lib_cuenta(&L->nimg); }   /* se anaden al publicar */
        return;
    }
    if (!emu_es_rom(r)) return;
    if (*LN >= LIB_MAX) { if (L) L->llena++; return; }                  /* SOMA_895: se cuentan las que no caben (se dice al acabar) */
    uint32_t hr = lib_hash(r);                                           /* SOMA_739_RAPIDO: primero el hash (miles de ROM) */
    if (L && L->jidx) { if (lib_jidx_busca(LJ, L->jidx, hr, r) >= 0) return; }   /* SOMA_895: por el indice (antes, todas las encontradas por cada ROM) */
    else for (int i = 0; i < *LN; i++) { if (LJ[i].h != hr) continue; const char *a = LJ[i].ruta, *b = r; while (*a && *a == *b) { a++; b++; } if (!*a && !*b) return; }
    const struct emu_sis *s = 0;
    {   const struct juego *p = lib_conocida(L, hr, r, tam);           /* SOMA_742: ya estaba: sin leer su cabecera otra vez */
        if (p) {
            char lado[220];
            if (jtc_lado_de(r, lado, sizeof lado) && L->nimg < LIB_IMG_MAX) { cpy(L->img[L->nimg], lado, 220); lib_cuenta(&L->nimg); }
            struct juego *j = &LJ[*LN]; *j = *p; j->cat = (int16_t)jt_busca(j->jt, r); j->cov = -1; j->cov_ver = 0;
            if (L->jidx) lib_jidx_pon(LJ, L->jidx, *LN);                  /* SOMA_895 */
            lib_cuenta(LN);
#ifndef WEB_HOST_TEST
            if (!(*LN & 63)) thread_sleep(1); else thread_preempt_point();   /* (y cada 64, un respiro; SOMA_893: antes cada 8) */
#endif
            return;
        }
    }
    if (disco_es_ext(r)) {                                               /* SOMA_715_NEOGEO_CD: un disco, por su contenedor */
        struct dv *dl = (struct dv *)kmalloc(sizeof *dl);                /* SOMA_732: de cada uno (ahora se busca en un hilo) */
        if (!dl) return;
        if (dv_prepara(dl, r)) { kfree(dl); return; }
        s = emu_detecta(r, dl->cab, DISCO_CAB, (uint32_t)dl->total);
        tam = dl->total; kfree(dl);
        if (!s || tam > s->rom_max) return;
        goto anade;
    }
    if (tam < 0x200 || tam > 0xFFFFFFFFull) return;                    /* SOMA_692: el limite lo pone cada consola */
    uint8_t cab[0x200];                                                          /* .md tambien es Markdown: se mira la cabecera */
    if (!bigfs_ok && vfs_read_at(r, 0, cab, sizeof cab) != (int)sizeof cab) return;
#ifndef WEB_HOST_TEST                                                    /* SOMA_697: lib_anade tambien en las pruebas */
    if (bigfs_ok) { int e = 0; struct bigfs *fs = bigfs_sys(&e); uint32_t ino;
        if (!fs || bigfs_lookup(fs, r, &ino) != (int)BIGFS_T_FILE || bigfs_read(fs, ino, 0, cab, sizeof cab) != (int64_t)sizeof cab) return; }
#else
    if (bigfs_ok) return;
#endif
    s = emu_detecta(r, cab, sizeof cab, (uint32_t)tam);
    if (!s && acaba(r, ".zip") && cab[0] == 'P' && cab[1] == 'K') {     /* SOMA_738_ZIP: la consola de la ROM de dentro */
        char nom[200]; uint32_t t = 0;
        if (zip_mira(r, (int64_t)tam, nom, sizeof nom, &t, &s) || !s || t > s->rom_max) return;
        goto anade;
    }
    if (!s || tam > s->rom_max || (!s->trozos && tam > MD_ROM_MAX)) return;
anade:;
    {   char lado[220];                                                  /* SOMA_737_LISTA_ROMS: su imagen al lado, ahora (luego no se mira) */
        if (jtc_lado_de(r, lado, sizeof lado)) { if (!L) (void)jtc_anade(lado, 1); else if (L->nimg < LIB_IMG_MAX) { cpy(L->img[L->nimg], lado, 220); lib_cuenta(&L->nimg); } } }
    struct juego *j = &LJ[*LN];
    j->h = hr;
    cpy(j->ruta, r, sizeof j->ruta); md_base(r, j->nombre, sizeof j->nombre); j->tam = (uint32_t)tam;
    j->jt = (int8_t)jt_consola_por_nombre(s->nombre); j->cat = (int16_t)jt_busca(j->jt, r);   /* SOMA_697_JUEGOTECA */
    j->cov = -1; j->cov_ver = 0;
    if (L && L->jidx) lib_jidx_pon(LJ, L->jidx, *LN);                    /* SOMA_895 */
    if (L) lib_cuenta(LN); else (*LN)++;
#ifndef WEB_HOST_TEST
    /* SOMA_893_EXFAT_INDICE: antes, 2 ms de respiro tras cada ROM nueva (15.000 ROM: mas de medio minuto solo durmiendo). Con el
     * cerrojo que pasa el turno (891) y el hilo de la busqueda en PRIO_FONDO, basta ceder cuando vence la rodaja y un respiro corto
     * cada 32 */
    if (L) { if (!(*LN & 31)) thread_sleep(1); else thread_preempt_point(); }
#endif
}
#define lib_anade(r, t, b) lib_anade_en(0, r, t, b)
#ifndef WEB_HOST_TEST
static int lib_ruta(char *r, uint32_t cap, const char *dir, const char *nom)
{
    if (sl(dir) + sl(nom) + 2 >= cap) return 0;
    r[0] = 0; cat(r, dir, cap); if (r[sl(r) - 1] != '/') cat(r, "/", cap); cat(r, nom, cap);
    return 1;
}
/* SOMA_698: dos niveles de carpetas para las ROM; cuatro dentro de las de caratulas (las de libretro: <sistema>/Named_Boxarts) */
static int lib_hondo(const char *dir, int prof)
{
    if (prof < 2) return 1;
    if (prof >= 4) return 0;
    char r[230]; cpy(r, dir, sizeof r); cat(r, "/x.png", sizeof r);
    return jtc_en_carpeta(r);
}
/* SOMA_384_ROMS_USB: Mi unidad en exFAT y los pendrives (exFAT o FAT) no estan en BIGFS: se leen por sus unidades */
static void lib_dir_unid(struct libscan *L, const char *dir, int prof)
{
    if ((L ? L->n : g_nlib) >= LIB_MAX) return;
    if (medios_es_raiz(dir)) {                                                   /* /usb: cada medio, desde su raiz */
        for (int i = 0; i < medios_n() && (L ? L->n : g_nlib) < LIB_MAX; i++) {
            struct medio_info mi; if (medios_info(i, &mi) || mi.tipo == MEDIO_OTRO) continue;
            lib_dir_unid(L, mi.ruta, 0);
        }
        return;
    }
    char r[220];
    if (unid_ruta(dir, 0) >= 0) {
        int n = 0;
        struct exfat_dirent *d = lib_lista_unid(dir, &n);               /* SOMA_740_TODAS_LAS_ROM: la carpeta entera, no sus 96 primeras */
        if (!d) return;
        for (int i = 0; i < n && (L ? L->n : g_nlib) < LIB_MAX; i++) {
            thread_preempt_point();                                      /* SOMA_739: el nucleo cambia de hilo solo si se cede */
            if (d[i].name[0] == '.' || !lib_ruta(r, sizeof r, dir, d[i].name)) continue;
            if (d[i].is_dir) { if (lib_hondo(r, prof)) lib_dir_unid(L, r, prof + 1); }
            else lib_anade_en(L, r, d[i].size, 0);
        }
        kfree(d);
    } else if (medios_fat_es(dir)) {
        int cap = 128, tot = 0;
        struct fat_dirent *d = (struct fat_dirent *)kmalloc((size_t)cap * sizeof *d);
        if (!d) return;
        int n = medios_fat_listar(dir, d, cap, &tot);
        if (n > 0 && tot > n) {                                          /* SOMA_740_TODAS_LAS_ROM: igual en los pendrives FAT */
            int c2 = tot + 16 < LIB_DIR_MAX ? tot + 16 : LIB_DIR_MAX;
            struct fat_dirent *d2 = (struct fat_dirent *)kmalloc((size_t)c2 * sizeof *d2);
            if (d2) { int n2 = medios_fat_listar(dir, d2, c2, &tot); if (n2 > n) { kfree(d); d = d2; n = n2; } else kfree(d2); }
        }
        for (int i = 0; i < n && (L ? L->n : g_nlib) < LIB_MAX; i++) {
            thread_preempt_point();                                      /* SOMA_739: el nucleo cambia de hilo solo si se cede */
            if (d[i].name[0] == '.' || !lib_ruta(r, sizeof r, dir, d[i].name)) continue;
            if (d[i].is_dir) { if (lib_hondo(r, prof)) lib_dir_unid(L, r, prof + 1); }
            else lib_anade_en(L, r, d[i].size, 0);
        }
        kfree(d);
    }
}
static void lib_dir(struct libscan *L, struct bigfs *fs, const char *dir, int prof)
{
    uint32_t ino;
    if (bigfs_lookup(fs, dir, &ino) != (int)BIGFS_T_DIR) return;
    uint32_t cur = 0; struct bigfs_stat st;
    while ((L ? L->n : g_nlib) < LIB_MAX && bigfs_readdir(fs, ino, &cur, &st) > 0) {
        thread_preempt_point();                                          /* SOMA_739 */
        if (st.name[0] == '.') continue;
        char r[220]; r[0] = 0; cat(r, dir, sizeof r); if (r[sl(r) - 1] != '/') cat(r, "/", sizeof r); cat(r, st.name, sizeof r);
        if (st.type == BIGFS_T_DIR) { if (lib_hondo(r, prof)) lib_dir(L, fs, r, prof + 1); continue; }
        lib_anade_en(L, r, st.size, 1);
    }
}
#endif
/* SOMA_720_CARPETA_ROMS: la carpeta roms de la particion de SOMA (/usuario/roms), con una subcarpeta por consola
 * (/usuario/roms/megadrive, /usuario/roms/gameboy...) y la de las BIOS. Se crean al buscar las ROM (si ya estan, no pasa nada);
 * desde la Juegoteca se abren en Archivos y "Ordenar descargas" lleva las ROM que bajaste a /usuario/Descargas a la de su consola. */
static const char *roms_dir(void);                                       /* SOMA_732_ROMS_UNA: /modelos/roms (o /usuario/roms sin MODELOS) */
static int g_roms_hechas;
static void crea_carpeta(const char *r)
{
#ifndef WEB_HOST_TEST
    if (unid_ruta(r, 0) >= 0) { (void)vfs_unid_mkdir(r); return; }
    int e = 0; struct bigfs *fs = bigfs_sys(&e);
    if (fs) (void)bigfs_mkdir(fs, r);
#else
    (void)vfs_unid_mkdir(r);
#endif
}
static void roms_carpeta(int consola, char *o, uint32_t cap)          /* <roms> o la de la consola */
{
    cpy(o, roms_dir(), cap);
    const char *c = jt_carpeta_rom(consola);
    if (c) { cat(o, "/", cap); cat(o, c, cap); }
}
static void roms_prepara(void)
{
    if (g_roms_hechas) return;
    g_roms_hechas = 1;
    { char b[80]; cpy(b, roms_dir(), sizeof b); crea_carpeta(b); cat(b, "/bios", sizeof b); crea_carpeta(b); }
    for (int c = 0; c < JT_N; c++) { char r[80]; roms_carpeta(c, r, sizeof r); crea_carpeta(r); }
}
static int mueve(const char *de, const char *a)                        /* 0 = bien */
{
#ifndef WEB_HOST_TEST
    int u1 = unid_ruta(de, 0), u2 = unid_ruta(a, 0);
    if (u1 >= 0 && u2 >= 0) return vfs_unid_rename(de, a);
    if (u1 < 0 && u2 < 0) { int e = 0; struct bigfs *fs = bigfs_sys(&e); return fs && bigfs_rename(fs, de, a) == 0 ? 0 : -1; }
    return -1;                                                           /* de un disco a otro: eso lo hace Archivos */
#else
    return vfs_unid_rename(de, a);
#endif
}
static int empieza_por(const char *s, const char *p) { while (*p) if (*s++ != *p++) return 0; return 1; }
static void lib_busca(void);
static void lib_lista_guarda(void);                                    /* SOMA_737_LISTA_ROMS (md_roms.inc) */
static int g_it_hecho; static uint32_t g_ver;
/* las ROM que estan en /usuario/Descargas, a la carpeta de su consola. Los discos (.cue con sus .bin) se
 * quedan: van en varios archivos. Devuelve cuantas se movieron; *mal, las que no se pudieron */
static int roms_ordena(int *mal)
{
    roms_prepara();
    int n = 0; *mal = 0;
    for (int i = 0; i < g_nlib; i++) {
        const char *r = g_lib[i].ruta;
        if (!empieza_por(r, "/usuario/Descargas/") || g_lib[i].jt < 0 || disco_es_ext(r)) continue;
        const char *b = r; for (const char *q = r; *q; q++) if (*q == '/') b = q + 1;
        char d[220]; roms_carpeta(g_lib[i].jt, d, sizeof d); cat(d, "/", sizeof d); cat(d, b, sizeof d);
        if (mueve(r, d) == 0) { n++; cpy(g_lib[i].ruta, d, sizeof g_lib[i].ruta); } else (*mal)++;   /* SOMA_737: su ruta nueva, sin buscar */
    }
    if (n) { g_it_hecho = 0; ++g_ver; lib_lista_guarda(); }
    return n;
}
#ifdef WEB_HOST_TEST
char g_fm_abierta[200];                                                  /* las pruebas miran que carpeta se abrio */
static void abre_archivos(const char *d) { cpy(g_fm_abierta, d, sizeof g_fm_abierta); }
static char g_est_abierto[96];
static void abre_estudio(const char *p) { cpy(g_est_abierto, p && p[0] ? p : "-", sizeof g_est_abierto); }   /* SOMA_1411_NEOGEO_ESTUDIO */
static const char *est_depura(const char *o) { (void)o; return 0; }
#else
void gui_open_file_manager(const char *folder);
static void abre_archivos(const char *d) { gui_open_file_manager(d); }
extern void gui_open_neoest(const char *proyecto);
static void abre_estudio(const char *p) { gui_open_neoest(p); }              /* SOMA_1411_NEOGEO_ESTUDIO */
extern void neo_est_depura(const char *orden);
extern const char *neo_est_depura_dice(void);
static const char *est_depura(const char *o)                             /* SOMA_1429_NEOGEO_ORDENES: la contesta la ventana, en su turno */
{
    neo_est_depura(o); const char *s = 0; for (int i = 0; i < 150 && !(s = neo_est_depura_dice()); i++) thread_sleep(20);
    return s;
}
#endif

/* ---------------------------------------------------------------- la ventana */
enum { MO_BIBLIO, MO_JUEGO, MO_AYUDA, MO_MANDOS, MO_FICHA, MO_CONSOLA, MO_DECO, MO_ELIGE, MO_COLECCION };   /* SOMA_853: tu coleccion (duplicados) */   /* SOMA_732: elegir caratula */   /* SOMA_731: el Deconstructor */   /* SOMA_697: la ficha de un juego y la de una consola */
enum { H_BOTON = 1, H_CAMPO, H_BARRA };                                 /* SOMA_724: H_BARRA, las barras de desplazamiento */
enum { A_ABRIR = 1, A_PAUSA, A_REINICIO, A_GUARDA, A_CARGA, A_RMENOS, A_RMAS, A_ESCALA, A_SONIDO, A_SEIS, A_AYUDA, A_BIBLIO, A_BUSCAR, A_VOLVER, A_REGION, A_MANDOS, A_MINTER, A_MRESET,
       A_IRESET, A_ISELECT, A_IDIF1, A_IDIF2, A_IBN, A_IPADDLES,          /* SOMA_691_ATARI_MANDOS */
       A_IMAGEN,                                                          /* SOMA_695_FILTROS */
       A_JT_TENGO, A_JT_GENERO, A_JT_ORDEN, A_JT_ABRIR, A_JT_CONSOLA, A_JT_VOLVER, A_JT_FAV, A_JT_ESTADO, A_JT_JUGAR,   /* SOMA_697 */
       A_JT_DESCARGA, A_JT_DESC_PARA, A_JT_DESC_UNA,                      /* SOMA_698_CARATULAS */
       A_JT_FISICO, A_JT_FIS_MARCA, A_JT_ANT, A_JT_SIG,                    /* SOMA_702; SOMA_835_FISICO: el filtro y la marca de la ficha */
       A_ROMS, A_ROMS_ORDENA,                                             /* SOMA_720_CARPETA_ROMS */
       A_JT_BAJA, A_JT_BAJA_URL, A_JT_BAJA_IR,                            /* SOMA_721_DESCARGAS */
       A_CREA, A_EDITA,                                                   /* SOMA_723_CREADOR_MD */
       A_PM0, A_PM_FIN = A_PM0 + 7,                                       /* SOMA_727_MANDO_SOFA: el menu de pausa */
       A_JT_SEGUIR,                                                       /* SOMA_727: Continuar donde lo dejaste */
       A_DECO, A_DECO_VOLVER, A_DECO_PARA, A_DECO_CARPETA, A_DECO_REHACE, A_DECO_OTRA, A_DECO_ESTUDIO, A_DECO_JUEGA,   /* SOMA_731_DECONSTRUCTOR; ESTUDIO, SOMA_1434_NEOGEO_DESMONTADO */
       A_JT_DESC_EDITA, A_JT_DESC_GUARDA, A_JT_DESC_CANCELA, A_JT_DESC_RESTAURA,   /* SOMA_732_DESCRIPCION */
       A_PK_ABRE, A_PK_CANCELA, A_PK_USA, A_PK_QUITA, A_PK_ARRIBA, A_PK_LUGAR0, A_PK_LUGAR_FIN = A_PK_LUGAR0 + 5,   /* SOMA_732_CARATULA_MANUAL */
       A_PK_ROM,                                                          /* SOMA_738_ROM_DISCO */
       A_COMPLETA,                                                        /* SOMA_931_CONSOLAS_COMPLETA */
       A_JUEGO0 = 100, A_REC0 = 200, A_MANDO0 = 300, A_ASIG0 = 320,
       A_COL_ABRE = 3200, A_COL_QUITA, A_COL_SI, A_COL_NO, A_EX_OP0 = 3210, A_EX_EXP0 = 3216, A_EX_IMP0 = 3224, A_EX_CANCELA = 3240, A_EX_MIRA, A_COL_CANCELA = 3245, A_COL_FIN = 3250,   /* SOMA_854: exportar e importar */
         /* SOMA_853_DUPLICADOS: la pagina de tu coleccion */
       A_COL_DUP0 = 20000,                                                /* + el indice de la ROM: que se quede esa */
       A_JT_VISTA0 = 3010, A_JT_NOTA0 = 3100, A_JT_ITEM0 = 100000, A_JT_PLAY0 = 200000, A_PK_ITEM0 = 400000 };   /* SOMA_714: el catalogo entero cabe en las fichas */   /* SOMA_702: y jugar desde la tarjeta */      /* SOMA_697: caratulas, vistas (-3..6) y nota (0..10) */
/* SOMA_746_SIN_SOLAPES: en las pruebas se apunta lo que se pinta (textos, botones, imagenes), recortado a lo que se ve, para
 * comprobar que nada se pisa en ningun tamano de ventana. En SOMA no hace nada */
enum { Z_TEXTO = 1, Z_BOTON, Z_IMAGEN };
#ifdef WEB_HOST_TEST
struct zona { int x0, y0, x1, y1, tipo, corte; char q[160]; };   /* corte: un boton al que el recorte le quita un lado */
#define ZONAS_MAX 6000
static struct zona g_zona[ZONAS_MAX]; static int g_nzona, g_zona_on;
static void zona(int x, int y, int w, int h, int tipo, const char *q)
{
    if (!g_zona_on || w <= 0 || h <= 0 || g_nzona >= ZONAS_MAX) return;
    int32_t a, b, c, d; fb_get_clip_logico(&a, &b, &c, &d);
    int x0 = x > a ? x : a, y0 = y > b ? y : b, x1 = x + w < c ? x + w : c, y1 = y + h < d ? y + h : d;
    if (x1 - x0 < 2 || y1 - y0 < 2) return;
    struct zona *z = &g_zona[g_nzona++]; z->x0 = x0; z->y0 = y0; z->x1 = x1; z->y1 = y1; z->tipo = tipo; z->corte = x0 != x || x1 != x + w;
    int k = 0; if (q) for (; q[k] && k < 159; k++) z->q[k] = q[k]; z->q[k] = 0;
}
#else
static inline void zona(int x, int y, int w, int h, int tipo, const char *q) { (void)x; (void)y; (void)w; (void)h; (void)tipo; (void)q; }
#endif
struct hit { int x, y, w, h, tipo, val; };
#define MAXH 800                                                        /* SOMA_697: las caratulas de la Juegoteca */
static struct hit g_hit[MAXH]; static int g_nh;
static const char *g_tip[MAXH]; static int g_mx = -1, g_my = -1;        /* SOMA_722_ICONOS: el nombre de cada boton de icono, y el raton */
/* SOMA_746_SIN_SOLAPES: la zona de un boton es solo lo que se ve de el (un boton tapado por el recorte no se pulsa sin verse) */
static int hit(int x, int y, int w, int h, int tipo, int val)        /* 1 si se apunto (se ve algo de el) */
{
    if (tipo != H_BARRA) zona(x, y, w, h, Z_BOTON, 0);
    { int32_t a, b, c, d; fb_get_clip_logico(&a, &b, &c, &d);   /* SOMA_802: el recorte pedido, aunque se pinte solo un trozo */
      int x0 = x > a ? x : a, y0 = y > b ? y : b, x1 = x + w < c ? x + w : c, y1 = y + h < d ? y + h : d;
      if (x1 <= x0 || y1 <= y0) return 0;
      x = x0; y = y0; w = x1 - x0; h = y1 - y0; }
    if (g_nh >= MAXH) return 0;
    g_tip[g_nh] = 0; struct hit *t = &g_hit[g_nh++]; t->x = x; t->y = y; t->w = w; t->h = h; t->tipo = tipo; t->val = val;
    return 1;
}
/* SOMA_802_JUEGOTECA_PARCIAL: lo que se pinta distinto segun donde este el raton (un boton que se ilumina, una barra que se
 * ensancha, la tarjeta que se levanta): donde mira el raton (q) y lo que se pinta (p). Con el raton, solo se repintan las que
 * cambian. rej: va dentro de la rejilla de la Juegoteca (se mueve con ella) */
struct zsens { int qx, qy, qw, qh, px, py, pw, ph, rej; };
static int g_pp_dentro;                                                 /* pintando un trozo (md_app_render_parcial) */
/* pintando un trozo, lo que cae entero fuera de el no se prepara (saldria recortado igual): el texto y los iconos */
static int pp_fuera(int x, int y, int w, int h)
{
    if (!g_pp_dentro) return 0;
    int32_t a, b, c, d; fb_get_clip(&a, &b, &c, &d);
    return x >= c || y >= d || x + w <= a || y + h <= b;
}
#define ZS_MAX 320
static struct zsens g_zs[ZS_MAX]; static int g_nzs, g_zs_lleno;
static void zs_pon(int qx, int qy, int qw, int qh, int px, int py, int pw, int ph, int rej)
{
    if (qw <= 0 || qh <= 0) return;
    if (g_nzs >= ZS_MAX) { g_zs_lleno = 1; return; }
    struct zsens *z = &g_zs[g_nzs++];
    z->qx = qx; z->qy = qy; z->qw = qw; z->qh = qh; z->px = px; z->py = py; z->pw = pw; z->ph = ph; z->rej = rej;
}
static int g_init, g_modo = MO_BIBLIO, g_exacta, g_scroll;
static int g_alto_fijo = 700;                                           /* SOMA_747_GUIA: para decidir la disposicion sin que salte al salir un mensaje */
static uint32_t g_ver = 1, g_seq_visto;
static uint32_t g_ver_seg;                                              /* SOMA_802: los ++g_ver que solo movieron la rejilla o el raton */
static struct tfield g_tf; static char g_bf[220]; static int g_foco;
static uint8_t g_ant[256];

static int g_wf = -1;
static int has_wf(void) { if (g_wf < 0) g_wf = wf_init() ? 1 : 0; return g_wf; }
static int tw(const char *s, int px, int fl) { int n = (int)sl(s); return has_wf() ? wf_width(s, (uint32_t)n, px, fl) : n * 8; }
static void tx(int x, int top, int h, const char *s, int px, uint32_t col, int fl)
{
    int n = (int)sl(s); if (!n) return;
    if (pp_fuera(x - 4, top - 2 * px - 8, 1 << 20, h + 4 * px + 16)) return;   /* SOMA_802 (hacia la derecha, hasta donde llegue) */
    if (has_wf()) { int p = wf_ui_px(px);
#ifdef WEB_HOST_TEST
        if (g_zona_on) { int base = top + (h + (p * 72) / 100) / 2; zona(x, base - (p * 72) / 100, tw(s, px, fl), (p * 92) / 100, Z_TEXTO, s); }
#endif
        wf_draw(x, top + (h + (p * 72) / 100) / 2, s, (uint32_t)n, px, col, fl, 255); return; }
    font_draw_string((uint32_t)(x < 0 ? 0 : x), (uint32_t)(top + (h - 10) / 2 < 0 ? 0 : top + (h - 10) / 2), s, col, 1);
}
/* SOMA_698: recortes que se anidan (el de dentro nunca sale del de fuera, y al acabar se deja el de fuera) */
struct recorte { int32_t x0, y0, x1, y1; };
static struct recorte clip_mete(int x, int y, int w, int h)
{
    struct recorte s; fb_get_clip_logico(&s.x0, &s.y0, &s.x1, &s.y1);   /* SOMA_802: el pedido (con el limite lo pone fb_set_clip) */
    int x0 = x > s.x0 ? x : s.x0, y0 = y > s.y0 ? y : s.y0, x1 = x + w < s.x1 ? x + w : s.x1, y1 = y + h < s.y1 ? y + h : s.y1;
    if (x1 > x0 && y1 > y0) fb_set_clip(x0, y0, x1 - x0, y1 - y0); else fb_set_clip(0, 0, 0, 0);
    return s;
}
static void clip_saca(struct recorte s) { fb_set_clip(s.x0, s.y0, s.x1 - s.x0, s.y1 - s.y0); }
static void txc(int x, int y, int w, int h, const char *s, int px, uint32_t col, int fl) { if (w <= 0 || h <= 0 || pp_fuera(x, y, w, h)) return; struct recorte r = clip_mete(x, y, w, h); tx(x, y, h, s, px, col, fl); clip_saca(r); }
static void txcen(int x, int y, int w, int h, const char *s, int px, uint32_t col, int fl) { int t = tw(s, px, fl); txc(t < w ? x + (w - t) / 2 : x, y, t < w ? t + 2 : w, h, s, px, col, fl); }   /* SOMA_727: centrado */
static void rect(int x, int y, int w, int h, uint32_t c) { if (w > 0 && h > 0) { if (x < 0) { w += x; x = 0; } if (y < 0) { h += y; y = 0; } if (w > 0 && h > 0) fb_fill_rect((uint32_t)x, (uint32_t)y, (uint32_t)w, (uint32_t)h, c); } }
static int boton(int x, int y, int w, const char *t, int on, int val, uint32_t col)
{
    if (!w) w = tw(t, 13, 0) + 22;
    int encima = g_mx >= x && g_mx < x + w && g_my >= y && g_my < y + 30;   /* SOMA_722: se ilumina bajo el raton */
    zs_pon(x, y, w, 30, x, y, w, 30, 0);                                 /* SOMA_802 */
    fb_fill_rrect_aa(x, y, w, 30, 7, on ? 0xFF1A3558u : encima ? 0xFF1E2A3Fu : 0xFF151E2Eu);
    tx(x + (w - tw(t, 13, 0)) / 2, y, 30, t, 13, col ? col : on ? K_ACC2 : K_TXT, 0);
    hit(x, y, w, 30, H_BOTON, val);
    return w;
}

#include "md_iconos.inc"                                              /* SOMA_722_ICONOS */

#ifndef EMU_REMOTO
static void *reserva_k(uint32_t n) { return kmalloc(n); }           /* SOMA_694_NEOGEO_ZIP: AArch64 monta los .zip en el nucleo */
#endif
static const char *salta(const char *s);                                /* SOMA_701: las ordenes de la Juegoteca, en md_juegoteca.inc */
static const char *palabra(const char *s, const char *w);
static int  lib_buscando(void);                                         /* SOMA_732 (md_roms.inc) */
static int  lib_encontradas(void);                                      /* SOMA_742: las ROM que lleva la busqueda */
static void lib_asegura(void);                                          /* SOMA_737_LISTA_ROMS (md_roms.inc) */
static int lib_lista_vincula(const char *r, int ficha, int consola, char *err, uint32_t cap);   /* SOMA_738_ROM_DISCO (md_roms.inc) */
static int g_lista_hay;                                                 /* SOMA_737_LISTA_ROMS: hay lista guardada (md_roms.inc) */
#define LISTA_ROMS_TXT "/etc/juegoteca_roms.txt"
static void lib_reindexa_caratulas(void);
static void pk_abre(int it);                                             /* SOMA_732_CARATULA_MANUAL (md_elige.inc) */
static void pk_abre_rom(int it);                                         /* SOMA_738_ROM_DISCO (md_elige.inc) */
static int  lib_tick(void);
static void lib_busca_ya(void);
static void lib_aviso(void);
int dc_vale(int consola);                                                /* SOMA_731_DECONSTRUCTOR (md_deco.inc) */
static void pinta_deco(int x, int y, int w, int h);
static void dc_accion(int a);
static int  dc_tick(void);
static int  dc_ordenes(const char *args, char *out, uint32_t max, uint32_t *pp);
#include "md_desc.inc"                                                 /* SOMA_732_DESCRIPCION */
/* SOMA_802_JUEGOTECA_PARCIAL: el campo de texto devuelve el recorte que leyo, que con un limite puesto ya viene recortado: se le
 * devuelve el pedido (si no, las zonas de clic de lo que se pinta despues saldrian recortadas al trozo) */
static void tfr(struct tfield *t, int x, int y, int w, int h, int focused, const char *ph, uint32_t col)
{
    struct recorte s; fb_get_clip_logico(&s.x0, &s.y0, &s.x1, &s.y1);
    tf_render(t, x, y, w, h, focused, ph, col);
    clip_saca(s);
}
#include "md_juegoteca.inc"                                            /* SOMA_697_JUEGOTECA_VENTANA */
#include "md_roms.inc"                                                 /* SOMA_732: una sola carpeta de ROM y la busqueda en un hilo */
#include "md_exporta.inc"                                              /* SOMA_854_JUEGOTECA_EXPORTA */
#include "md_elige.inc"                                                /* SOMA_732_CARATULA_MANUAL */

void md_app_init(void)
{
    if (!g_frente_lk_ok) { kmutex_init(&g_frente_lk, "consolas imagen"); g_frente_lk_ok = 1; }   /* SOMA_718: antes de que haya hilos */
    if (g_init) return;
    g_init = 1;
#ifndef EMU_REMOTO
    emu_reserva = reserva_k; emu_libera = kfree;
#endif
    tf_init(&g_tf, g_bf, sizeof g_bf, 0);
    tf_set(&g_tf, "/modelos/roms/");
    jtc_pon_ops(&JC_OPS);                                              /* SOMA_698_CARATULAS */
    jtc_lado_en_disco(0);                                              /* SOMA_737_LISTA_ROMS: al pintar, sin preguntar al disco */
    (void)vfs_unid_mkdir("/usuario/.consolas"); jtc_pon_miniaturas("/usuario/.consolas/miniaturas");   /* SOMA_739_RAPIDO */
    jtc_pon_album("/usuario/.consolas/caratulas");                      /* SOMA_760_CARATULAS_YA: un archivo, no miles */
#ifndef WEB_HOST_TEST
    { uint64_t m = (uint64_t)kheap_max_bytes() / 16u; if (m > (192ull << 20)) m = 192ull << 20; jtc_pon_memoria(m); }   /* T480s: 192 MB, ~1500 tarjetas */
#endif
    tf_init(&g_tfbus, g_bus, sizeof g_bus, 0);                         /* SOMA_697: el buscador y tus notas */
    g_tfbus.prop = 1;                                                    /* SOMA_745: con la letra de la interfaz */
    tf_init(&g_tfnot, g_notas, sizeof g_notas, 1);
    tf_init(&g_tfdesc, g_desc_buf, sizeof g_desc_buf, 1);                 /* SOMA_732_DESCRIPCION */
    tf_init(&g_tffecha, g_fecha_txt, sizeof g_fecha_txt, 0); tf_init(&g_tfprecio, g_precio_txt, sizeof g_precio_txt, 0);   /* SOMA_835_FISICO */
    tf_init(&g_tfurl, g_url_txt, sizeof g_url_txt, 0);                  /* SOMA_721_DESCARGAS */
    g_tf.prop = 1; g_tfurl.prop = 1;
    g_tfnot.prop = 1; g_tfdesc.prop = 1;                                 /* SOMA_749_NOTAS: tus notas y tu descripcion, tambien */
    rec_carga();
    conf_carga();                                                       /* SOMA_695_FILTROS, SOMA_724, SOMA_913: lo de la otra vez */
}
uint32_t md_app_version(void) { return g_ver; }
int md_app_sincro(void) { return g_modo == MO_JUEGO && g_jugando && !g_pausa; }   /* SOMA_725 */
int md_app_teclado(void) { return S && S->teclado && g_teclado_juego; }   /* SOMA_1276_TECLAS_F: se juega en un ordenador con teclado (MSX, C64...) */
void md_app_retrazo(uint64_t ciclos) { if (g_med.activa) em_retrazo(&g_med, us_de(ciclos)); }   /* SOMA_796_CAMINO */
void md_app_abre(const char *ruta)
{
    md_app_init();
    if (!ruta || !*ruta) { g_modo = g_jugando ? MO_JUEGO : MO_BIBLIO; ++g_ver; return; }
    cpy(g_ruta_pedida, ruta, sizeof g_ruta_pedida); g_nj_on = 0;
    g_ficha_pend = -1;                                                  /* SOMA_726: una ficha pedida antes ya no hace falta */
    g_orden = O_CARGA;
    g_modo = MO_JUEGO;
    g_ult_tick = timer_get_uptime_ms();
    arranca_hilo();
    ++g_ver;
}

/* ---------------------------------------------------------------- teclado de juego (teclas mantenidas, como Gens) */
#define T_ARRIBA 0xC8
#define T_ABAJO  0xD0
#define T_IZQ    0xCB
#define T_DCHA   0xCD
static int pulsada(uint8_t c) { return teclado_pulsada(c); }
static int recien(uint8_t c) { return pulsada(c) && !g_ant[c]; }
static void lee_mando(void)
{
    uint16_t b = 0;
    if (pulsada(T_ARRIBA)) b |= MD_ARRIBA;
    if (pulsada(T_ABAJO)) b |= MD_ABAJO;
    if (pulsada(T_IZQ)) b |= MD_IZQ;
    if (pulsada(T_DCHA)) b |= MD_DCHA;
    if (pulsada(0x1E)) b |= MD_A;           /* A */
    if (pulsada(0x1F)) b |= MD_B;           /* S */
    if (pulsada(0x20)) b |= MD_C;           /* D */
    if (pulsada(0x10)) b |= MD_X;           /* Q */
    if (pulsada(0x11)) b |= MD_Y;           /* W */
    if (pulsada(0x12)) b |= MD_Z;           /* E */
    if (pulsada(0x1C) || pulsada(0x9C)) b |= MD_START;   /* Intro */
    if (pulsada(0x36)) b |= MD_MODO;        /* Mayus derecha */
    if ((b & (MD_ARRIBA | MD_ABAJO)) == (MD_ARRIBA | MD_ABAJO)) b &= (uint16_t)~(MD_ARRIBA | MD_ABAJO);   /* la cruceta no deja las dos */
    if ((b & (MD_IZQ | MD_DCHA)) == (MD_IZQ | MD_DCHA)) b &= (uint16_t)~(MD_IZQ | MD_DCHA);
    g_botones = b;
    {   /* SOMA_704_COLECOVISION: el teclado numerico de los mandos (ColecoVision...): la fila de las cifras, y * y # a su derecha */
        static const uint8_t SC[12] = { 0x0B, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0C, 0x0D };
        uint32_t k = 15; for (uint32_t i = 0; i < 12; i++) if (pulsada(SC[i])) { k = i; break; }
        g_tecla_num = k;
    }
}
static void accion(int a);
static int juego_nuevo(const char *nombre, char *o, uint32_t cap);   /* SOMA_723_CREADOR_MD */
static void abre_programador(const char *ruta);
static void abre_creador(void);                                        /* SOMA_725 */

/* ---------------------------------------------------------------- SOMA_382_MANDOS: mandos USB y su menu */
#define CONF_MANDOS "/etc/mandos.conf"
static int g_msel = -1, g_capt = -1, g_mandos_leidos;
static uint32_t g_cbase[2], g_mc_guardados, g_mc_vistos, g_mfun_ant[2], g_minformes;
static uint32_t mf_a_eb(uint32_t f)
{
    static const uint16_t T[MF_N] = { EB_ARRIBA, EB_ABAJO, EB_IZQ, EB_DCHA, EB_B, EB_C, EB_A, EB_Y, EB_X, EB_Z, EB_START, EB_MODO, 0 };
    uint32_t b = 0;
    for (int k = 0; k < MF_N; k++) if (f >> k & 1u) b |= T[k];
    if ((b & (EB_ARRIBA | EB_ABAJO)) == (EB_ARRIBA | EB_ABAJO)) b &= ~(uint32_t)(EB_ARRIBA | EB_ABAJO);
    if ((b & (EB_IZQ | EB_DCHA)) == (EB_IZQ | EB_DCHA)) b &= ~(uint32_t)(EB_IZQ | EB_DCHA);
    return b;
}
static void mandos_carga(void)
{
    if (g_mandos_leidos) return;
    g_mandos_leidos = 1;
    uint32_t n = 0; char *b = vfs_read_alloc(CONF_MANDOS, &n);
    if (b) { mandos_perfiles_lee(b, (int)n); kfree(b); }
    g_mc_guardados = mandos_cambios();
}
static void mandos_guarda(void) { static char t[4096]; int n = mandos_perfiles_texto(t, sizeof t); if (n > 0) vfs_write(CONF_MANDOS, t, (uint32_t)n); }
static const char *const MF_NOMBRE[MF_N] = { "Arriba", "Abajo", "Izquierda", "Derecha", "Bot\303\263n inferior", "Bot\303\263n derecho", "Bot\303\263n izquierdo",
    "Bot\303\263n superior", "Gatillo izquierdo", "Gatillo derecho", "Start", "Select", "Pausa (Consolas)" };
static const char *significado(int f)
{
    static const char *const MDS[MF_N] = { 0, 0, 0, 0, "B", "C", "A", "Y (6 botones)", "X (6 botones)", "Z (6 botones)", "Start", "Modo", 0 };
    static const char *const SMS_[MF_N] = { 0, 0, 0, 0, "Bot\303\263n 1", "Bot\303\263n 2", "Bot\303\263n 1", 0, 0, 0, "Pausa", "Reset", 0 };
    static const char *const GG_[MF_N] = { 0, 0, 0, 0, "Bot\303\263n 1", "Bot\303\263n 2", "Bot\303\263n 1", 0, 0, 0, "Start", 0, 0 };
    static const char *const NES_[MF_N] = { 0, 0, 0, 0, "B", "A", "B", 0, 0, 0, "Start", "Select", 0 };
    static const char *const SNES_[MF_N] = { 0, 0, 0, 0, "B", "A", "Y", "X", "L", "R", "Start", "Select", 0 };
    if (f < 4) return "Cruceta";
    if (f == MF_PAUSA) return "Pausa / seguir";
    static const char *const NG_[MF_N] = { 0, 0, 0, 0, "B", "C", "A", "D", "D", "D", "Start", "Select / moneda", 0 };   /* SOMA_692_NEOGEO */
    static const char *const A26_[MF_N] = { 0, 0, 0, 0, "Bot\303\263n", "Bot\303\263n", "Bot\303\263n", "Dificultad 2 (A/B)", "Dificultad 1 (A/B)", "Color / B-N", "Reset", "Select", 0 };   /* SOMA_690_ATARI2600 */
    if (!S) return 0;
    if (S->mando_txt) return S->mando_txt[f];                            /* SOMA_703: las consolas nuevas traen su tabla */
    const char *const *T = S == &EMU_MD ? MDS : S == &EMU_SMS ? SMS_ : S == &EMU_GG ? GG_ : S == &EMU_NES ? NES_ : S == &EMU_A26 ? A26_ : S == &EMU_NG ? NG_ : SNES_;
    return T[f];
}
/* SOMA_727_MANDO_SOFA: fuera del juego (o en su menu de pausa), el mando maneja Consolas como el teclado: la cruceta mueve (y repite
 * si se deja pulsada), A entra o juega, B vuelve, Start juega, Y favorito, L y R cambian de consola en la barra lateral. Jugando, el
 * mando es de la consola (solo el boton de pausa es de Consolas). */
static uint32_t g_nav_ant; static uint64_t g_nav_t; static int g_nav_rep;
static int g_pm_sel;                                                  /* SOMA_727: el menu de pausa (lo elegido) */
int md_app_key(char ch);
static void lado_paso(int d);
static int mando_navega(uint32_t f, int jugando)
{
    uint32_t nuevo = f & ~g_nav_ant; uint64_t ahora = timer_get_uptime_ms();
    uint32_t dir = f & ((1u << MF_ARRIBA) | (1u << MF_ABAJO) | (1u << MF_IZQ) | (1u << MF_DCHA));
    g_nav_ant = f;
    if (jugando) { g_nav_rep = 0; return 0; }
    int r = 0;
    if (dir && !(nuevo & dir)) {                                         /* dejada pulsada: repite */
        if (ahora - g_nav_t < (g_nav_rep ? 110u : 380u)) dir = 0; else { g_nav_rep = 1; }
    } else if (dir) { g_nav_rep = 0; }
    if (dir) {
        g_nav_t = ahora;
        if (g_foco == 2 || g_foco == 1) g_foco = 0;                       /* del buscador a las tarjetas */
        if (dir & (1u << MF_ARRIBA)) r |= md_app_key(16);
        else if (dir & (1u << MF_ABAJO)) r |= md_app_key(14);
        else if (dir & (1u << MF_IZQ)) r |= md_app_key(2);
        else if (dir & (1u << MF_DCHA)) r |= md_app_key(6);
    }
    if (nuevo & ((1u << MF_SUR) | (1u << MF_START))) {
        if (g_modo == MO_BIBLIO && !g_cur_vis && g_nit) { g_cur_vis = 1; r = 1; }   /* la primera vez, se ve donde esta */
        else r |= md_app_key(g_modo == MO_BIBLIO && (nuevo & (1u << MF_START)) ? ' ' : 13);
    }
    if (nuevo & (1u << MF_ESTE)) { if (g_foco) g_foco = 0; r |= md_app_key(27); }
    if ((nuevo & (1u << MF_NORTE)) && g_modo == MO_FICHA) r |= md_app_key('f');
    if ((nuevo & (1u << MF_L)) && g_modo == MO_BIBLIO) { lado_paso(-1); r = 1; }
    if ((nuevo & (1u << MF_R)) && g_modo == MO_BIBLIO) { lado_paso(1); r = 1; }
    if ((nuevo & (1u << MF_PAUSA)) && g_modo != MO_JUEGO && g_jugando) { g_modo = MO_JUEGO; r = 1; }   /* volver al juego */
    if (r) ++g_ver;
    return r;
}
/* lee los mandos (cada vez que la ventana da un paso): 1 si hay que repintar */
static int mandos_tick(void)
{
    mandos_carga();
    int r = 0;
    uint32_t f[2] = { mandos_funciones_jugador(0), mandos_funciones_jugador(1) };
    int juego = g_modo == MO_JUEGO && g_jugando;
    for (int j = 0; j < 2; j++) {
        if ((f[j] & (1u << MF_PAUSA)) && !(g_mfun_ant[j] & (1u << MF_PAUSA)) && juego) { g_pausa = !g_pausa; g_pm_sel = 0; r = 1; }   /* boton Xbox / PS */
        g_mfun_ant[j] = f[j];
        g_pad[j] = juego && !g_pausa && g_capt < 0 ? mf_a_eb(f[j]) : 0;
    }
    if (g_capt < 0 && mando_navega(f[0] | f[1], juego && !g_pausa)) r = 1;   /* SOMA_727_MANDO_SOFA: la Juegoteca y los menus con el mando */
    if (g_capt >= 0) {
        const struct mando *m = mandos_get(g_msel);
        if (!m) g_capt = -1;
        else {
            uint16_t c = mandos_captura(m, g_cbase);
            if (c) {
                mandos_perfil_pon(g_msel, g_capt / 2, g_capt & 1, c);
                char t[120], nb[48]; t[0] = 0; cat(t, MF_NOMBRE[g_capt / 2], sizeof t); cat(t, ": ", sizeof t); cat(t, mandos_nombre_control(c, m->tipo, m->vid, nb, sizeof nb), sizeof t);
                avisa(t); g_capt = -1; r = 1;
            }
        }
    }
    uint32_t ch = mandos_cambios();
    if (ch != g_mc_vistos) { g_mc_vistos = ch; r = 1; if (g_msel >= 0 && !mandos_get(g_msel)) g_msel = -1; }
    if (ch != g_mc_guardados && g_capt < 0) { g_mc_guardados = ch; mandos_guarda(); }
    if (g_modo == MO_MANDOS) {                                      /* la vista en vivo */
        uint32_t inf = 0; for (int k = 0; k < MANDOS_MAX; k++) { const struct mando *m = mandos_get(k); if (m) inf += m->informes; }
        if (inf != g_minformes) { g_minformes = inf; r = 1; }
    }
    return r;
}
static void pinta_mando_vivo(int x, int y, const struct mando *m, uint32_t f)
{
    uint32_t off = 0xFF1C2638u, on = 0xFF38BDF8u;
    fb_fill_rrect_aa(x, y, 260, 170, 14, 0xFF101826u);
    int cx = x + 62, cy = y + 92;                                   /* cruceta */
    fb_fill_rrect_aa(cx - 12, cy - 36, 24, 24, 4, f & (1u << MF_ARRIBA) ? on : off);
    fb_fill_rrect_aa(cx - 12, cy + 12, 24, 24, 4, f & (1u << MF_ABAJO) ? on : off);
    fb_fill_rrect_aa(cx - 36, cy - 12, 24, 24, 4, f & (1u << MF_IZQ) ? on : off);
    fb_fill_rrect_aa(cx + 12, cy - 12, 24, 24, 4, f & (1u << MF_DCHA) ? on : off);
    fb_fill_rrect_aa(cx - 12, cy - 12, 24, 24, 4, off);
    int bx = x + 198, by = y + 92;                                  /* botones de la cara */
    fb_fill_rrect_aa(bx - 12, by - 40, 24, 24, 12, f & (1u << MF_NORTE) ? on : off);
    fb_fill_rrect_aa(bx - 12, by + 16, 24, 24, 12, f & (1u << MF_SUR) ? on : off);
    fb_fill_rrect_aa(bx - 40, by - 12, 24, 24, 12, f & (1u << MF_OESTE) ? on : off);
    fb_fill_rrect_aa(bx + 16, by - 12, 24, 24, 12, f & (1u << MF_ESTE) ? on : off);
    fb_fill_rrect_aa(x + 24, y + 14, 70, 14, 6, f & (1u << MF_L) ? on : off);
    fb_fill_rrect_aa(x + 166, y + 14, 70, 14, 6, f & (1u << MF_R) ? on : off);
    fb_fill_rrect_aa(x + 100, y + 70, 26, 12, 5, f & (1u << MF_SELECT) ? on : off);
    fb_fill_rrect_aa(x + 134, y + 70, 26, 12, 5, f & (1u << MF_START) ? on : off);
    fb_fill_rrect_aa(x + 117, y + 40, 26, 22, 11, f & (1u << MF_PAUSA) ? on : off);
    if (m) {                                                        /* lo que llega sin traducir */
        char t[80]; t[0] = 0; cat(t, "Botones: ", sizeof t); int hay = 0;
        for (int b = 0; b < 32; b++) if (m->e.botones >> b & 1u) { if (hay) cat(t, " ", sizeof t); num(t, sizeof t, b + 1); hay = 1; }
        if (!hay) cat(t, "ninguno", sizeof t);
        txc(x + 14, y + 132, 236, 18, t, 11, K_DIM, 0);
        t[0] = 0; cat(t, "Stick: ", sizeof t); num(t, sizeof t, m->e.ejes[0] / 328); cat(t, ", ", sizeof t); num(t, sizeof t, m->e.ejes[1] / 328);
        txc(x + 14, y + 148, 236, 18, t, 11, K_DIM, 0);
    }
}
static void pinta_mandos(int x, int y, int w, int h)
{
    (void)h;
    int cw = 920, cx = x + (w - cw) / 2, yy = y + 18;
    if (cx < x + 12) { cx = x + 12; cw = w - 24; }
    tx(cx, yy, 30, "Mandos", 20, K_TXT, WF_BOLD);
    txc(cx + 110, yy, cw - 110, 30, "Conecta un mando por USB y elige qu\303\251 hace cada bot\303\263n. Se guarda solo.", 13, K_DIM, 0);
    yy += 44;
    if (!mandos_cuantos()) {
        fb_fill_rrect_aa(cx, yy, cw, 150, 12, 0xFF151E2Eu);
        tx(cx + 20, yy + 14, 28, "No hay ning\303\272n mando conectado.", 16, K_TXT, WF_BOLD);
        txc(cx + 20, yy + 50, cw - 40, 22, "Sirven los mandos USB HID (los gen\303\251ricos, DualShock 4, DualSense, 8BitDo en modo DInput...) y los Xbox 360", 13, K_DIM, 0);
        txc(cx + 20, yy + 74, cw - 40, 22, "y Xbox One / Series por cable. Se reconocen al enchufarlos, tambi\303\251n con un juego en marcha.", 13, K_DIM, 0);
        txc(cx + 20, yy + 104, cw - 40, 22, "El teclado sigue funcionando siempre como jugador 1.", 13, K_DIM, 0);
        ibtn(cx + cw - 110, yy + 160, 110, I_ATRAS, "Volver", "Volver (Esc)", 1, A_VOLVER, 0);
        return;
    }
    if (g_msel < 0 || !mandos_get(g_msel)) { g_msel = -1; for (int k = 0; k < MANDOS_MAX && g_msel < 0; k++) if (mandos_get(k)) g_msel = k; }
    /* los conectados */
    int bx = cx;
    for (int k = 0; k < MANDOS_MAX; k++) {
        const struct mando *m = mandos_get(k); if (!m) continue;
        int j = mandos_jugador(0) == k ? 1 : mandos_jugador(1) == k ? 2 : 0;
        fb_fill_rrect_aa(bx, yy, 222, 62, 10, k == g_msel ? 0xFF1A3558u : 0xFF151E2Eu);
        char t[48]; t[0] = 0; if (j) { cat(t, "Jugador ", sizeof t); num(t, sizeof t, j); } else cat(t, "Sin jugador", sizeof t);
        tx(bx + 12, yy + 4, 22, t, 12, j ? K_ACC2 : K_DIM, WF_BOLD);
        txc(bx + 12, yy + 22, 200, 20, m->nombre, 13, K_TXT, 0);
        { static const char H[] = "0123456789ABCDEF"; char v[12]; for (int i = 0; i < 4; i++) { v[i] = H[(m->vid >> (12 - 4 * i)) & 15]; v[5 + i] = H[(m->pid >> (12 - 4 * i)) & 15]; } v[4] = ':'; v[9] = 0;
          char l2[48]; l2[0] = 0; cat(l2, v, sizeof l2);
          if (m->vid == 0x054C) cat(l2, j == 1 ? "  \302\267  luz azul" : j == 2 ? "  \302\267  luz roja" : "", sizeof l2);   /* PlayStation: la barra de luz dice el jugador */
          txc(bx + 12, yy + 40, 200, 18, l2, 11, K_DIM, 0); }
        hit(bx, yy, 222, 62, H_BOTON, A_MANDO0 + k);
        bx += 230;
    }
    yy += 74;
    const struct mando *m = mandos_get(g_msel);
    struct mando_perfil *p = mandos_perfil(g_msel);
    if (!m || !p) return;
    pinta_mando_vivo(cx, yy, m, mandos_funciones(m, p));
    int ry = yy + 184;
    if (mandos_cuantos() > 1) { boton(cx, ry, 260, "Intercambiar jugadores 1 y 2", 0, A_MINTER, 0); ry += 38; }
    boton(cx, ry, 260, "Botones de f\303\241brica", 0, A_MRESET, 0); ry += 38;
    ibtn(cx, ry, 260, I_ATRAS, "Volver", "Volver (Esc)", 1, A_VOLVER, 0);
    /* la tabla */
    int tx0 = cx + 280, tw0 = cw - 280, c1 = tx0 + 170, c2 = tx0 + 300, c3 = tx0 + 300 + (tw0 - 300) / 2, cwid = (tw0 - 300) / 2 - 8;
    tx(tx0, yy - 4, 22, "Funci\303\263n", 12, K_DIM, WF_BOLD);
    { char t[60]; t[0] = 0; cat(t, S ? "En " : "En la consola", sizeof t); if (S) cat(t, S->nombre, sizeof t); txc(c1, yy - 4, 126, 22, t, 12, K_DIM, WF_BOLD); }
    tx(c2, yy - 4, 22, "Control", 12, K_DIM, WF_BOLD);
    tx(c3, yy - 4, 22, "Alternativo", 12, K_DIM, WF_BOLD);
    uint32_t fun = mandos_funciones(m, p);
    int fy = yy + 20;
    for (int fn = 0; fn < MF_N; fn++) {
        if (fun >> fn & 1u) fb_fill_rrect_aa(tx0 - 6, fy, tw0 + 6, 28, 6, 0xFF13243Au);
        tx(tx0, fy, 28, MF_NOMBRE[fn], 13, K_TXT, 0);
        const char *sg = significado(fn); if (sg) txc(c1, fy, 126, 28, sg, 13, K_ACC2, 0);
        for (int a = 0; a < 2; a++) {
            int xx = a ? c3 : c2, cap = g_capt == fn * 2 + a;
            fb_fill_rrect_aa(xx, fy + 2, cwid, 24, 6, cap ? 0xFF7C2D12u : 0xFF151E2Eu);
            char nb[48];
            txc(xx + 8, fy + 2, cwid - 16, 24, cap ? "Pulsa en el mando\342\200\246" : mandos_nombre_control(p->c[fn][a], m->tipo, m->vid, nb, sizeof nb), 12, cap ? 0x00FED7AAu : (p->c[fn][a] ? K_TXT : K_DIM), 0);
            hit(xx, fy + 2, cwid, 24, H_BOTON, A_ASIG0 + fn * 2 + a);
        }
        fy += 30;
    }
    if (g_capt >= 0) {
        char t[120]; t[0] = 0; cat(t, "Pulsa en el mando el control para \302\253", sizeof t); cat(t, MF_NOMBRE[g_capt / 2], sizeof t); cat(t, "\302\273  \302\267  Esc cancela  \302\267  Supr lo deja vac\303\255o", sizeof t);
        fb_fill_rrect_aa(tx0 - 6, fy + 6, tw0 + 6, 30, 8, 0xFF3B1D0Bu);
        txc(tx0 + 6, fy + 6, tw0 - 12, 30, t, 12, 0x00FED7AAu, 0);
    }
}
/* SOMA_743_CUADRO_RAPIDO: mientras se juega, un cuadro nuevo solo cambia la imagen del juego. La ventana entera (fondo, barra,
 * textos) se pintaba en cada cuadro: a pantalla completa, varios millones de puntos de mas en el hilo del escritorio, que es
 * cooperativo y retrasaba al hilo de la consola. Esos retrasos acababan en cuadros saltados: tirones en NES y Super Nintendo,
 * sobre todo sin sonido (donde marca el ritmo el reloj). Ahora, si solo cambio la imagen, se pinta solo la imagen */
static int g_todo = 1; static uint32_t g_ver_tick; static int g_fps_pintado = -1;
static int g_solo_barra, g_nh_barra;                                    /* SOMA_796_CAMINO: cambiaron los fps (solo la barra) y sus botones */
static int g_rap_x = -1, g_rap_y, g_rap_w, g_rap_h, g_rap_dx, g_rap_dy, g_rap_dw, g_rap_dh;
int md_app_tick(void)
{
    md_app_init();
    int r = 0;
    uint64_t ahora = timer_get_uptime_ms();
    g_ult_tick = ahora;
    {   static uint64_t t_vuelta;                                        /* SOMA_905_ATAR_RETRAZADO: cada vuelta del escritorio, jugando */
        uint64_t u = ahora_us();
        if (g_med.activa && g_jugando && !g_pausa && t_vuelta && u > t_vuelta && u - t_vuelta < 2000000u) em_vuelta(&g_med, (uint32_t)(u - t_vuelta));
        t_vuelta = g_jugando && !g_pausa ? u : 0; }
    if (g_msg[0] && ahora - g_msg_t > (g_msg_err ? 6000u : 2500u)) { g_msg[0] = 0; r = 1; }
    if (g_guia_t && (ahora - g_guia_t > 6000u || g_modo != MO_JUEGO || !g_jugando)) { g_guia_t = 0; r = 1; }   /* SOMA_747_GUIA */
    if (mandos_tick()) r = 1;                                       /* SOMA_382_MANDOS */
    if (lib_tick()) r = 1;                                           /* SOMA_732_ARRANQUE: la busqueda de ROM acabo */
    if (dc_tick()) r = 1;                                            /* SOMA_731_DECONSTRUCTOR */
    if (g_modo == MO_JUEGO && g_jugando) {
        lee_mando(); g_teclado_juego = 1;
        if (recien(0x3F)) accion(A_GUARDA);                  /* F5 */
        if (recien(0x42)) accion(A_CARGA);                   /* F8 */
        if (recien(0x40)) accion(A_RMENOS);                  /* F6 */
        if (recien(0x41)) accion(A_RMAS);                    /* F7 */
        if (recien(0x0F)) accion(A_REINICIO);                /* Tab */
        if (recien(0x57)) md_app_pide_completa();            /* F11: SOMA_931_CONSOLAS_COMPLETA (dentro, la sale el escritorio) */
    } else { g_botones = 0; g_teclado_juego = 0; }
    for (int i = 0; i < 256; i++) g_ant[i] = (uint8_t)pulsada((uint8_t)i);
    int rs = 0;                                                          /* SOMA_743: un cuadro nuevo del juego, y nada mas */
    {   static uint32_t perd; static uint64_t t_perd;                    /* SOMA_748: cuadros que llegaron y no se mostraron */
        if (g_seq != g_seq_visto) { uint32_t d = g_seq - g_seq_visto; if (d > 1 && d < 100 && g_jugando && !g_pausa) perd += d - 1; g_seq_visto = g_seq; rs = 1;
                                    if (g_med.activa && g_jugando && !g_pausa) em_visto(&g_med, ahora_us()); }   /* SOMA_759_BANCO_SNES */
        if (ahora - t_perd >= 1000) { g_perdidos = g_jugando && !g_pausa ? (int)perd : 0; perd = 0; t_perd = ahora; } }
    if (g_ocupado || g_orden) r = 1;
    if (jc_tick()) r = 1;                                                /* SOMA_698_CARATULAS: llego una caratula o acabo una descarga */
    if (rd_tick()) r = 1;                                                /* SOMA_721_DESCARGAS: acabo la de una ROM */
    if (ex_tick()) r = 1;                                                /* SOMA_854_JUEGOTECA_EXPORTA: va o acabo el .zip */
    if (col_tick()) r = 1;                                               /* SOMA_855_DUPLICADOS_FLUIDOS: quitando repetidas */
    int ra = jt_anima();                                                 /* SOMA_702: el desplazamiento suave */
    if (r || ra || g_ver != g_ver_tick) g_todo = 1;                      /* SOMA_743: algo mas que la imagen: la ventana entera */
    else if (g_fps != g_fps_pintado || g_saltados + g_perdidos != g_saltos_pintado) { g_solo_barra = 1; rs = 1; }   /* SOMA_796_CAMINO: solo la cifra de la barra */
    if (ra && !r && !rs) g_ver_seg++;                                    /* SOMA_802: solo se movio la rejilla (abajo, ++g_ver) */
    r |= ra | rs;
    if (r) ++g_ver;
    g_ver_tick = g_ver;
    return r;
}

/* ---------------------------------------------------------------- pintar */
/* SOMA_691_ATARI_MANDOS: los interruptores de la consola, encima del juego (el Atari 2600 los tiene en la caja) */
static int pinta_interruptores(int x, int y, int w)
{
    uint32_t i = g_interr;
    if (!(i & EI_HAY)) return 0;
    rect(x, y, w, 40, K_BAR); rect(x, y + 39, w, 1, K_LINE);
    int bx = x + 10, by = y + 5;
    tx(bx, by, 30, "Consola:", 12, K_DIM, 0); bx += tw("Consola:", 12, 0) + 10;
    bx += boton(bx, by, 0, "Reset", g_pulso_reset > 0, A_IRESET, 0) + 6;
    bx += boton(bx, by, 0, "Select", g_pulso_select > 0, A_ISELECT, 0) + 12;
    bx += boton(bx, by, 0, i & EI_DIF1 ? "Dificultad 1: A" : "Dificultad 1: B", (i & EI_DIF1) != 0, A_IDIF1, 0) + 6;
    bx += boton(bx, by, 0, i & EI_DIF2 ? "Dificultad 2: A" : "Dificultad 2: B", (i & EI_DIF2) != 0, A_IDIF2, 0) + 6;
    bx += boton(bx, by, 0, i & EI_BN ? "Blanco y negro" : "Color", 0, A_IBN, 0) + 12;
    boton(bx, by, 0, g_paddles ? "Paddles (rat\303\263n)" : "Palanca", g_paddles, A_IPADDLES, 0);
    return 40;
}
static void pinta_menu_pausa(int dx, int dy, int dw, int dh);        /* SOMA_727 */
/* SOMA_931_CONSOLAS_COMPLETA: pantalla completa de verdad (solo el juego, sin barras). La pide F11, el boton de la barra, el doble
 * clic en la imagen, `megadrive completa` o el jugador ("en pantalla completa"); la atiende el escritorio (gui_md_completa.c),
 * que dibuja con md_app_pinta_completa. g_completa: 1 mientras se pinta asi (sin la fila de interruptores). La peticion espera
 * hasta 15 s a que el juego este en marcha (el jugador la hace antes de cargarlo). */
static int g_completa; static volatile uint64_t g_completa_pide;
int g_completa_dentro;                                                   /* 1 mientras dura (el doble clic sale, no la pide) */
static uint64_t g_clic_juego_t;                                          /* el ultimo clic que puso o quito la pausa */
void md_app_pide_completa(void) { uint64_t t = timer_get_uptime_ms(); g_completa_pide = t ? t : 1; }
int  md_app_en_juego(void) { return g_modo == MO_JUEGO && g_jugando; }
int  md_app_completa_pedida(void)
{
    uint64_t t = g_completa_pide;
    if (!t) return 0;
    if (timer_get_uptime_ms() - t > 15000u) { g_completa_pide = 0; return 0; }
    if (!md_app_en_juego() || !g_frente) return 0;
    g_completa_pide = 0; return 1;
}
/* SOMA_903_MEDIR_VOLCADO: la imagen del juego en la ventana (fb_blit_scale), midiendo lo que cuesta, y avisando al volcado de que
 * este cuadro es nuevo (para contar si cae en un retrazado propio) */
static uint32_t g_seq_pintado;
/* SOMA_1617_INTEL_PLANO: a pantalla completa y en el modo Suave, el juego sale de su proceso sin estirar y lo estira la grafica. g_plano:
 * 0 no; 1 se ha pedido sin estirar y aun llegan cuadros ya estirados (se pintan como siempre); 2 lo ensena la grafica. g_plano_puede: lo
 * dice el escritorio en cada vuelta (sin avisos ni puntero encima) */
static int g_plano_puede;
static int plano_juego(int dx, int dy, int dw, int dh)
{
    const int solo_estira = g_filtro == EF_SUAVE;                         /* SOMA_1624_FILTRO_GRAFICA: los demas, menos Pixel art, los hace un programa de la grafica */
    const int quiere = g_completa && g_plano_puede && (solo_estira || (g_filtro != EF_PIXEL && fb_filtro_orden(-1))) && !g_pausa && !guia_activa() && fb_plano_orden(-1) == 1;
    if (!quiere) { g_plano = 0; return 0; }
    if (!g_plano) g_plano = 1;
    if (g_filw > 0 && g_filh > 0) return 0;
    if (g_seq != g_seq_pintado) fb_juego_cuadro();                     /* antes: lo cuenta al pedirlo */
    uint64_t c0 = MED_CICLOS();
    if (!(solo_estira ? fb_plano_imagen(g_frente, g_fw, g_fh, FW, dx, dy, dw, dh) : fb_plano_filtro(g_filtro, g_frente, g_fw, g_fh, FW, dx, dy, dw, dh))) { g_plano_puede = 0; g_plano = 0; return 0; }
    if (g_med.activa) em_pinta(&g_med, us_de(MED_CICLOS() - c0), dw, dh, g_fw, g_fh);
    g_seq_pintado = g_seq; g_plano = 2;
    return 1;
}
static void blit_juego(int dx, int dy, int dw, int dh)
{
    if (plano_juego(dx, dy, dw, dh)) return;
    uint64_t c0 = MED_CICLOS();
    int fiw = g_filw, fih = g_filh;
    if (fiw > 0 && fih > 0) fb_blit_scale(dx, dy, dw, dh, g_frente, fiw, fih, fiw);   /* ya filtrada: casi siempre, 1:1 */
    else { fiw = g_fw; fih = g_fh; fb_blit_scale(dx, dy, dw, dh, g_frente, fiw, fih, FW); }
    if (g_med.activa) em_pinta(&g_med, us_de(MED_CICLOS() - c0), dw, dh, fiw, fih);
    if (g_seq != g_seq_pintado) { g_seq_pintado = g_seq; fb_juego_cuadro(); }
}
static void pinta_juego(int x, int y, int w, int h)
{
    if (!g_completa) rect(x, y, w, h, 0x00000000u);                    /* SOMA_931: a pantalla completa, el fondo lo pone el escritorio */
    if (g_jugando && !g_completa) { int k = pinta_interruptores(x, y, w); y += k; h -= k; }
    if (!g_jugando || !g_frente) {
        if (g_orden == O_CARGA || g_ocupado) {                            /* SOMA_727_MANDO_SOFA: que se vea que juego llega */
            char b[96], t[96]; md_base(g_ruta_pedida, b, sizeof b); limpia_nombre(b, t, sizeof t);
            int cy = y + h / 2 - 50;
            txcen(x + 20, cy, w - 40, 36, t[0] ? t : "Cargando", 24, K_TXT, WF_BOLD);
            int f = (int)(g_ult_tick / 180) % 3;
            for (int i = 0; i < 3; i++) fb_fill_circle(x + w / 2 - 24 + i * 24, cy + 64, 6, i == f ? 0x0038BDF8u : 0x00334155u);
            txcen(x + 20, cy + 84, w - 40, 24, "Cargando\342\200\246", 13, K_DIM, 0);
        } else txc(x + 20, y + h / 2 - 15, w - 40, 30, "No hay ning\303\272n juego en marcha.", 15, K_DIM, 0);
        return;
    }
    int fw = g_fw, fh = g_fh, tv = g_ftv > 0 ? g_ftv : fw;
    int dw, dh;
    int aw = S && S->aspecto_w ? S->aspecto_w : tv, ah = S && S->aspecto_h ? S->aspecto_h : fh;
    if (g_exacta) {
        int k = w / tv; if (h / fh < k) k = h / fh;
        if (k < 1) k = 1;
        dw = tv * k; dh = fh * k;                                   /* la Mega Drive en H32 se estira a 320 (como en la tele) */
    } else {
        dh = h; dw = dh * aw / ah;
        if (dw > w) { dw = w; dh = dw * ah / aw; }
    }
    int dx = x + (w - dw) / 2, dy = y + (h - dh) / 2;
    g_img_x = dx; g_img_w = dw;                                     /* SOMA_691: para los paddles */
    g_rap_dx = dx; g_rap_dy = dy; g_rap_dw = dw; g_rap_dh = dh;      /* SOMA_743: donde va la imagen */
    g_img_y = dy;                                                   /* SOMA_905_ATAR_RETRAZADO */
    if (dw > EF_MAX_W || dh > EF_MAX_H) {                           /* SOMA_695: mas grande que lo que se filtra: a escala */
        int k1 = dw * 1024 / EF_MAX_W, k2 = dh * 1024 / EF_MAX_H, k = k1 > k2 ? k1 : k2;
        g_dest_w = dw * 1024 / k; g_dest_h = dh * 1024 / k;
    } else { g_dest_w = dw; g_dest_h = dh; }
    frente_cierra();                                                /* SOMA_718: un cuadro entero, no medio */
    blit_juego(dx, dy, dw, dh);
    frente_abre();
    if (g_pausa) pinta_menu_pausa(dx, dy, dw, dh);                    /* SOMA_727_MANDO_SOFA: un menu, no un cartel */
    else if (guia_activa()) pinta_guia(dx, dy, dw, dh);                 /* SOMA_747_GUIA */
}
/* SOMA_931_CONSOLAS_COMPLETA: lo que usa el escritorio a pantalla completa */
void md_app_pinta_completa(uint32_t W, uint32_t H)
{
    md_app_init(); g_nh = 0;
    g_completa = 1; pinta_juego(0, 0, (int)W, (int)H); g_completa = 0;
}
uint32_t md_app_cuadro(void) { return g_seq; }
int md_app_pausada(void) { return g_pausa; }
int md_app_en_plano(void) { return g_plano == 2; }                        /* SOMA_1617: 1 = lo ultimo pintado lo ensena la grafica: no hay nada que volcar */
void md_app_plano_puede(int si) { g_plano_puede = si; if (!si) g_plano = 0; }
void md_app_completa_raton(int32_t mx, int held)                         /* los paddles siguen al raton tambien asi */
{
    if (g_paddles && g_img_w > 0) { int p = (mx - g_img_x) * 255 / g_img_w; g_paddle_pos = p < 0 ? 0 : p > 255 ? 255 : p; g_raton_fuego = held != 0; }
    else g_raton_fuego = 0;
}
/* SOMA_747_GUIA: el recuadro de los controles al empezar */
static void guia_pon(void)
{
    if (!S || !S->controles) return;
    int k = 0; for (; EMU_SISTEMAS[k] && EMU_SISTEMAS[k] != S; k++) {}
    if (k < 32 && (g_guia_visto >> k & 1)) return;
    if (k < 32) g_guia_visto |= 1u << k;
    g_guia_t = timer_get_uptime_ms(); if (!g_guia_t) g_guia_t = 1;
}
static void pinta_guia(int dx, int dy, int dw, int dh)
{
    if (!S || !S->controles) return;
    const char *A[8], *B[8]; int n = 0;
    for (int k = 0; S->controles[k][0] && n < 6; k++) {
        const char *ac = S->controles[k][0];
        if (empieza_por(ac, "Pausa") || empieza_por(ac, "Reiniciar") || empieza_por(ac, "Guardar") || empieza_por(ac, "Cargar") || empieza_por(ac, "Ranura")) continue;
        A[n] = ac; B[n] = S->controles[k][1]; n++;
    }
    A[n] = "Men\303\272: guardar, cargar, salir"; B[n] = "Esc"; n++;
    int cols = dw >= 640 ? 2 : 1, filas = (n + cols - 1) / cols, bw = cols == 2 ? 600 : dw - 40, bh = 46 + filas * 26 + 30;
    if (bw > dw - 20) bw = dw - 20;
    int bx = dx + (dw - bw) / 2, by = dy + dh - bh - 18; if (by < dy + 8) by = dy + 8;
    fb_fill_rrect_aa(bx, by, bw, bh, 14, 0xE00B1220u);
    fb_stroke_rrect_aa(bx, by, bw, bh, 14, 0x30FFFFFFu);
    char t[80]; t[0] = 0; cat(t, "C\303\263mo se juega a la ", sizeof t); cat(t, S->nombre, sizeof t);
    tx(bx + 20, by + 10, 28, t, 14, K_TXT, WF_BOLD);
    int cw = (bw - 40) / cols;
    for (int i = 0; i < n; i++) {
        int x = bx + 20 + (i % cols) * cw, y = by + 44 + (i / cols) * 26;
        int kw = tw(B[i], 12, WF_BOLD) + 14; if (kw > cw / 2) kw = cw / 2;
        fb_fill_rrect_aa(x, y + 1, kw, 22, 5, 0xFF1F2A3Du);
        tx_corto(x + 7, y, kw - 10, 24, B[i], 12, K_TXT, WF_BOLD);
        tx_corto(x + kw + 10, y, cw - kw - 18, 24, A[i], 12, 0x00C7D2E0u, 0);
    }
    txcen(bx, by + bh - 26, bw, 20, "Pulsa una tecla para seguir  \302\267  Controles, en el bot\303\263n del teclado de arriba", 10, K_DIM, 0);
}
/* ---------------------------------------------------------------- SOMA_727_MANDO_SOFA: el menu de pausa
 * Con el raton, el teclado (flechas, Intro, Esc) o el mando (cruceta, A, B / Start): continuar, guardar, cargar, reiniciar, los
 * controles, volver a la Juegoteca (el juego espera) o cerrarlo (se guarda donde ibas). */
enum { PM_SIGUE, PM_GUARDA, PM_CARGA, PM_REINICIA, PM_CONTROLES, PM_JUEGOTECA, PM_CIERRA, PM_N };
static void pm_texto(int i, char *t, uint32_t cap)
{
    static const char *const N[PM_N] = { "Continuar", "Guardar partida", "Cargar partida", "Reiniciar", "Controles", "Volver a la Juegoteca", "Cerrar el juego" };
    t[0] = 0; cat(t, N[i], cap);
    if (i == PM_GUARDA || i == PM_CARGA) { cat(t, " (ranura ", cap); num(t, cap, g_ranura); cat(t, ")", cap); }
}
static void pm_hace(int i)
{
    switch (i) {
    case PM_SIGUE: g_pausa = 0; break;
    case PM_GUARDA: accion(A_GUARDA); break;                            /* se queda en pausa: se ve el aviso */
    case PM_CARGA: accion(A_CARGA); g_pausa = 0; break;
    case PM_REINICIA: accion(A_REINICIO); g_pausa = 0; break;
    case PM_CONTROLES: accion(A_AYUDA); break;
    case PM_JUEGOTECA: accion(A_BIBLIO); break;
    case PM_CIERRA: g_orden = O_PARA; g_pausa = 0; g_modo = MO_BIBLIO; g_it_hecho = 0; avisa("Juego cerrado: se guard\303\263 donde ibas (\302\253Seguir jugando\302\273 vuelve ah\303\255)."); break;
    default: break;
    }
    g_pm_sel = 0; ++g_ver;
}
static void pinta_menu_pausa(int dx, int dy, int dw, int dh)
{
    static const int ICO[PM_N] = { I_PLAY, I_GUARDA, I_CARGA, I_REINICIA, I_TECLADO, I_BIBLIO, I_CERRAR };
    fb_fill_rect_alpha(dx, dy, dw, dh, 0xA0000000u);
    /* SOMA_747_GUIA: debajo de las que no se deshacen, lo que pasa con la partida */
    static const char *const SUB[PM_N] = { 0, "Puedes tener varias: cambia la ranura con F6 / F7", "Vuelves a donde guardaste", "Se pierde lo que no hayas guardado", 0,
                                           "El juego te espera en pausa", "Se guarda donde ibas y se cierra" };
    int bw = 380, ih = 50, bh = 92 + PM_N * (ih + 6) + 30;
    if (bh > dh - 20) { ih = (dh - 150) / PM_N - 6; if (ih < 28) ih = 28; bh = 92 + PM_N * (ih + 6) + 30; }
    int bx = dx + (dw - bw) / 2, by = dy + (dh - bh) / 2; if (by < dy + 8) by = dy + 8;
    fb_fill_rrect_aa(bx, by, bw, bh, 16, 0xF00B1220u);
    fb_stroke_rrect_aa(bx, by, bw, bh, 16, 0x30FFFFFFu);
    tx_corto(bx + 24, by + 18, bw - 48, 30, g_titulo[0] ? g_titulo : "En pausa", 20, K_TXT, WF_BOLD);
    { char t[80]; t[0] = 0; cat(t, "En pausa", sizeof t); if (S) { cat(t, "  \302\267  ", sizeof t); cat(t, S->nombre, sizeof t); }
      tx(bx + 24, by + 50, 22, t, 12, K_DIM, 0); }
    int yy = by + 82;
    if (g_pm_sel < 0 || g_pm_sel >= PM_N) g_pm_sel = 0;
    for (int i = 0; i < PM_N; i++) {
        int sel = i == g_pm_sel;
        uint32_t fondo = sel ? (i == PM_CIERRA ? 0xFF7F1D1Du : 0xFF2563EBu) : 0xFF151E2Eu;
        fb_fill_rrect_aa(bx + 18, yy, bw - 36, ih, 10, fondo);
        icono(ICO[i], bx + 34, yy + (ih - 20) / 2, 20, sel ? 0x00FFFFFFu : (i == PM_CIERRA ? 0x00FCA5A5u : 0x00BFD3EAu));
        char t[64]; pm_texto(i, t, sizeof t);
        if (SUB[i] && ih >= 44) {
            tx(bx + 66, yy + 4, ih / 2, t, 15, sel ? 0x00FFFFFFu : K_TXT, sel ? WF_BOLD : 0);
            tx(bx + 66, yy + ih / 2, ih / 2 - 4, SUB[i], 11, sel ? 0x00DBEAFEu : K_DIM, 0);
        } else tx(bx + 66, yy, ih, t, 15, sel ? 0x00FFFFFFu : K_TXT, sel ? WF_BOLD : 0);
        hit(bx + 18, yy, bw - 36, ih, H_BOTON, A_PM0 + i);
        yy += ih + 6;
    }
    txcen(bx, yy + 2, bw, 22, "Flechas o cruceta  \302\267  Intro o A  \302\267  Esc o B: seguir", 11, K_DIM, 0);
}
/* las teclas del menu (2/6/16/14 = flechas): 1 si las ha usado */
static int pm_tecla(int c)
{
    if (c == 16) { g_pm_sel = (g_pm_sel + PM_N - 1) % PM_N; return 1; }
    if (c == 14) { g_pm_sel = (g_pm_sel + 1) % PM_N; return 1; }
    if (c == 13 || c == ' ') { pm_hace(g_pm_sel); return 1; }
    return 0;
}
static void pinta_ayuda(int x, int y, int w, int h)
{
    (void)h;
    int cw = 640, cx = x + (w - cw) / 2, yy = y + 24;
    if (cx < x + 10) { cx = x + 10; cw = w - 20; }
    fb_fill_rrect_aa(cx - 20, yy - 12, cw + 40, 500, 12, 0xFF151E2Eu);
    const struct emu_sis *cs = S ? S : &EMU_MD;
    { char t[60]; t[0] = 0; cat(t, "Controles: ", sizeof t); cat(t, cs->nombre, sizeof t); tx(cx, yy, 30, t, 18, K_TXT, WF_BOLD); yy += 42; }
    const char *const (*T)[2] = cs->controles;
    for (unsigned i = 0; T[i][0]; i++) {
        tx(cx, yy, 28, T[i][0], 14, K_DIM, 0);
        fb_fill_rrect_aa(cx + 330, yy + 2, tw(T[i][1], 14, WF_BOLD) + 20, 26, 6, 0xFF0B1220u);
        tx(cx + 340, yy, 28, T[i][1], 14, K_TXT, WF_BOLD);
        yy += 34;
    }
    yy += 8;
    { char t[120]; t[0] = 0; cat(t, "La memoria del cartucho (partidas del propio juego) se guarda sola en ", sizeof t); cat(t, cs->carpeta, sizeof t); cat(t, ".", sizeof t); txc(cx, yy, cw, 22, t, 12, K_DIM, 0); }
    txc(cx, yy + 20, cw, 22, "Mandos USB: el bot\303\263n \302\253Mandos\302\273 muestra los conectados y deja cambiar sus botones.", 12, K_DIM, 0);   /* SOMA_382_MANDOS */
    yy += 50;
    ibtn(cx + cw - 110, yy, 110, I_ATRAS, "Volver", "Volver (Esc)", 1, A_VOLVER, 0);
}
static void pinta_barra(int x, int y, int w)
{
    /* SOMA_722_ICONOS: iconos con su nombre en un globo; texto solo donde dice un valor (la ranura, el filtro, la region) */
    rect(x, y, w, TB_H, K_BAR); rect(x, y + TB_H - 1, w, 1, K_LINE);
    int bx = x + 10, by = y + 8;
    /* SOMA_747_GUIA: si no cabe todo (ventana estrecha jugando), la imagen y la region se quedan en su icono y, si aun no, la Juegoteca */
    char rn[20]; rn[0] = 0; cat(rn, "Ranura ", sizeof rn); num(rn, sizeof rn, g_ranura);
    int izq = ib_ancho("Juegoteca") + 12 + (g_jugando ? 34 + 4 + 34 + 12 + 34 + 4 + 34 + 4 + 30 + 2 + tw(rn, 13, WF_BOLD) + 16 + 2 + 30 + 12 : 0);
    int der = 34 + 38 + 38 + 38 + 38 + (S && !S->seis ? 0 : 38) + ib_ancho(ef_nombre(g_filtro)) + 4 + ib_ancho("Am\303\251rica") + 4;
    int corto = izq + der > w - 20, muy_corto = corto && izq + der - (ib_ancho(ef_nombre(g_filtro)) + ib_ancho("Am\303\251rica") - 68) > w - 20;
    bx += ibtn(bx, by, 0, I_BIBLIO, muy_corto ? 0 : "Juegoteca", "La Juegoteca: tus juegos y la enciclopedia", g_modo == MO_BIBLIO || g_modo == MO_FICHA || g_modo == MO_CONSOLA || g_modo == MO_COLECCION, A_BIBLIO, 0) + 12;   /* SOMA_697 */
    if (g_jugando) {
        bx += ibtn(bx, by, 0, g_pausa ? I_PLAY : I_PAUSA, 0, g_pausa ? "Seguir (Esc)" : "Pausa (Esc)", g_pausa, A_PAUSA, 0) + 4;
        bx += ibtn(bx, by, 0, I_REINICIA, 0, "Reiniciar (Tab)", 0, A_REINICIO, 0) + 12;
        bx += ibtn(bx, by, 0, I_GUARDA, 0, "Guardar partida (F5)", 0, A_GUARDA, 0) + 4;
        bx += ibtn(bx, by, 0, I_CARGA, 0, "Cargar partida (F8)", 0, A_CARGA, 0) + 4;
        bx += ibtn(bx, by, 30, I_MENOS, 0, "Ranura anterior (F6)", 0, A_RMENOS, 0) + 2;
        { char t[20]; t[0] = 0; cat(t, "Ranura ", sizeof t); num(t, sizeof t, g_ranura); int cw = tw(t, 13, WF_BOLD) + 16;   /* SOMA_747_GUIA: que se entienda que es */
          fb_fill_rrect_aa(bx, by, cw, 30, 7, 0xFF0F1726u); txm(bx, by, cw, 30, t, 13, K_ACC2, WF_BOLD); if (hit(bx, by, cw, 30, H_BOTON, A_RMAS)) g_tip[g_nh - 1] = "Ranura de la partida";
          bx += cw + 2; }
        bx += ibtn(bx, by, 30, I_MAS, 0, "Ranura siguiente (F7)", 0, A_RMAS, 0) + 12;
    }
    int rx = x + w - 10;
    rx -= 34; ibtn(rx, by, 34, I_TECLADO, 0, "Controles y teclas", g_modo == MO_AYUDA, A_AYUDA, 0);
    {   int nm = mandos_cuantos();                                       /* SOMA_382_MANDOS */
        rx -= 38; ibtn(rx, by, 34, I_MANDO, 0, nm ? "Mandos USB conectados" : "Mandos USB (no hay ninguno)", g_modo == MO_MANDOS, A_MANDOS, nm ? 0 : K_DIM);
        if (nm) { char t[4]; t[0] = 0; num(t, sizeof t, nm); fb_fill_circle(rx + 30, by + 4, 7, 0x0016A34Au); txm(rx + 23, by - 3, 14, 14, t, 9, 0x00FFFFFFu, WF_BOLD); } }
    if (!S || S->seis) { rx -= 38; ibtn(rx, by, 34, g_seis ? I_BOT6 : I_BOT3, 0, g_seis ? "Mando de 6 botones (pulsa: 3)" : "Mando de 3 botones (pulsa: 6)", 0, A_SEIS, 0); }
    rx -= 38; ibtn(rx, by, 34, g_sonido ? I_SONIDO : I_MUDO, 0, g_sonido ? "Sonido (pulsa para quitarlo)" : "Sin sonido (pulsa para ponerlo)", g_sonido, A_SONIDO, 0);
    if (g_jugando && g_modo == MO_JUEGO) { rx -= 38; ibtn(rx, by, 34, I_COMPLETA, 0, "Pantalla completa (F11)", 0, A_COMPLETA, 0); }   /* SOMA_931 */
    rx -= 38; ibtn(rx, by, 34, g_exacta ? I_PIXEL : I_AJUSTA, 0, g_exacta ? "Tama\303\261o: p\303\255xeles exactos (pulsa: ajustar)" : "Tama\303\261o: ajustar a la ventana (pulsa: p\303\255xeles exactos)", 0, A_ESCALA, 0);
    {   const char *fn = ef_nombre(g_filtro); int bw = corto ? 34 : 18 + 8 + tw(fn, 13, 0) + 24;   /* SOMA_695_FILTROS */
        rx -= bw + 4; ibtn(rx, by, bw, I_IMAGEN, corto ? 0 : fn, "Imagen: N\303\255tida, Suave, L\303\255neas, CRT, LCD o P\303\255xel art", g_filtro != 0, A_IMAGEN, 0); }
    static const char *const R[] = { "Auto", "Jap\303\263n", "Am\303\251rica", "Europa" };
    static const char *const RA[] = { "Auto", "NTSC", "NTSC", "PAL", "SECAM" };   /* SOMA_691: el 2600 */
    int ri = g_region < -1 || g_region > 3 ? 0 : g_region + 1;
    static const char *const RN[] = { "Auto", "AES", "MVS" };              /* SOMA_724: la Neo Geo: consola o recreativa */
    if (S == &EMU_NG) { const char *rt = RN[g_ng_modo % 3]; int bw = corto ? 34 : 18 + 8 + tw(rt, 13, 0) + 24;
        rx -= bw + 4; ibtn(rx, by, bw, I_CHIP, corto ? 0 : rt, "Neo Geo: AES (consola, tarjeta de memoria) o MVS (recreativa, monedas); Auto, seg\303\272n la BIOS", g_ng_modo != 0, A_REGION, 0); }
    else {   const char *rt = S == &EMU_A26 ? RA[ri] : R[ri > 3 ? 0 : ri]; int bw = corto ? 34 : 18 + 8 + tw(rt, 13, 0) + 24;
        rx -= bw + 4; ibtn(rx, by, bw, I_GLOBO, corto ? 0 : rt, S == &EMU_A26 ? "Norma de la tele (auto, NTSC, PAL, SECAM)" : "Regi\303\263n de la consola (auto, Jap\303\263n, Am\303\251rica, Europa)", 0, A_REGION, 0); }
    if (g_jugando && g_modo == MO_JUEGO && rx - bx > 120) {
        char t[90]; t[0] = 0; cat(t, g_titulo, sizeof t);
        if (g_fps) { cat(t, "  \302\267  ", sizeof t); num(t, sizeof t, g_fps); cat(t, " fps", sizeof t); }
        if (g_fps && (g_saltados || g_perdidos)) { cat(t, "  \302\267  ", sizeof t); num(t, sizeof t, g_saltados + g_perdidos); cat(t, " saltos", sizeof t); }   /* SOMA_748 */
        txc(bx, by, rx - bx - 10, 30, t, 12, K_DIM, 0);
    }
}
/* SOMA_802_JUEGOTECA_PARCIAL: como quedo la ventana la ultima vez que se pinto (entera o por trozos) */
static struct { int ok, x, y, w, h, scroll, mx, my, cur, cur_vis, barra_arr, msg, rx, ry, rw, rh; uint32_t ver, seg, jtc, gen; } g_pp;
static uint32_t g_pp_ent, g_pp_n, g_pp_mov, g_pp_nada, g_pp_vuelve, g_pp_cmp, g_pp_dif, g_pp_cmp_mal;
static uint64_t g_pp_px, g_pp_px_ent, g_pp_us, g_pp_us_ent; static uint32_t g_pp_pasadas;
static int g_pp_on = 1, g_pp_comprueba, g_pp_dmal[4];               /* dmal: donde cayo la primera diferencia */
static void pp_fija(int x, int y, int w, int h)
{
    const char *tp = tip_bajo();
    g_pp.ok = g_modo == MO_BIBLIO && !g_zs_lleno && g_rej_w > 0 && g_rej_h > 0 && !(tp && tp[0]);
    g_pp.x = x; g_pp.y = y; g_pp.w = w; g_pp.h = h; g_pp.scroll = g_scroll_v; g_pp.mx = g_mx; g_pp.my = g_my;
    g_pp.cur = g_cur; g_pp.cur_vis = g_cur_vis; g_pp.barra_arr = g_barra_arr; g_pp.msg = g_msg[0] != 0;
    g_pp.rx = g_rej_x; g_pp.ry = g_rej_y; g_pp.rw = g_rej_w; g_pp.rh = g_rej_h;
    g_pp.ver = g_ver; g_pp.seg = g_ver_seg; g_pp.jtc = jtc_version(); g_pp.gen = g_it_gen;
}
void md_app_render(uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, int focused)
{
    (void)focused;
    md_app_init(); g_nh = 0;
    g_nzs = 0; g_zs_lleno = 0; g_rej_w = 0;                              /* SOMA_802 */
    uint64_t pp_t0 = ahora_us();                                         /* SOMA_802: cuanto cuesta entera */
    if (!g_pp_dentro) { g_pp_ent++; g_pp_px_ent += (uint64_t)ww * wh; }
    if (!g_pp_dentro) jtc_cuadro();                                      /* SOMA_698: lo que se pinte ahora no sale de la cache (SOMA_802: un trozo es del mismo cuadro) */
    if (g_modo == MO_JUEGO && !g_jugando && g_orden != O_CARGA && !g_ocupado) g_modo = MO_BIBLIO;   /* SOMA_697: sin juego, la Juegoteca */
    int x = (int)wx, y = (int)wy, w = (int)ww, h = (int)wh;
    fb_fill_rect(wx, wy, ww, wh, K_WIN);
    pinta_barra(x, y, w);
    g_nh_barra = g_nh;                                                   /* SOMA_796_CAMINO */
    int pie = g_msg[0] ? 26 : 0;
    int ay = y + TB_H, ah = h - TB_H - pie;
    g_alto_fijo = h - TB_H;                                              /* SOMA_747: el alto sin la barra de mensajes (que va y viene) */
    fb_set_clip(x, ay, w, ah);
    if (g_modo == MO_JUEGO) pinta_juego(x, ay, w, ah);
    else if (g_modo == MO_AYUDA) pinta_ayuda(x, ay, w, ah);
    else if (g_modo == MO_MANDOS) pinta_mandos(x, ay, w, ah);
    else if (g_modo == MO_FICHA) pinta_ficha(x, ay, w, ah);             /* SOMA_697_JUEGOTECA */
    else if (g_modo == MO_CONSOLA) pinta_consola(x, ay, w, ah);
    else if (g_modo == MO_COLECCION) pinta_coleccion(x, ay, w, ah);   /* SOMA_853_DUPLICADOS */
    else if (g_modo == MO_DECO) pinta_deco(x, ay, w, ah);               /* SOMA_731_DECONSTRUCTOR */
    else if (g_modo == MO_ELIGE) pinta_elige(x, ay, w, ah);             /* SOMA_732_CARATULA_MANUAL */
    else pinta_juegoteca(x, ay, w, ah);
    fb_reset_clip();
    if (pie) { rect(x, y + h - pie, w, pie, g_msg_err ? 0x003B1111u : K_BAR); tx_corto(x + 16, y + h - pie, w - 32, pie, g_msg, 12, g_msg_err ? 0x00FCA5A5u : K_ACC2, 0); }   /* SOMA_745: con "..." si no cabe */
    pinta_tip(x, y, w, h);                                               /* SOMA_722_ICONOS: el nombre del boton bajo el raton */
    g_todo = 0; g_fps_pintado = g_fps; g_saltos_pintado = g_saltados + g_perdidos;   /* SOMA_743 (SOMA_748: y los saltos) */
    g_solo_barra = 0;                                                         /* SOMA_796_CAMINO */
    g_rap_x = x; g_rap_y = y; g_rap_w = w; g_rap_h = h;
    if (g_modo != MO_JUEGO) g_rap_x = -1;
    pp_fija(x, y, w, h);                                                 /* SOMA_802 */
    if (!g_pp_dentro) g_pp_us_ent += ahora_us() - pp_t0;
}
struct pp_r { int x, y, w, h; };
#define PP_MAX 12
/* SOMA_808_MEZCLA_JUSTA: lo que pinto el ultimo repintado por trozos o el ultimo cuadro (para que el escritorio lo mezcle bien si la
 * ventana es translucida) */
static struct pp_r g_pinto[PP_MAX + 1]; static int g_npinto;
int md_app_pintado(int32_t *xywh, int max)
{
    int n = 0;
    for (int i = 0; i < g_npinto && n < max; ++i, ++n) { xywh[4 * n] = g_pinto[i].x; xywh[4 * n + 1] = g_pinto[i].y; xywh[4 * n + 2] = g_pinto[i].w; xywh[4 * n + 3] = g_pinto[i].h; }
    return g_npinto > max ? -1 : n;
}
/* SOMA_743_CUADRO_RAPIDO: solo la imagen del juego, si es lo unico que cambio desde el ultimo pintado entero (misma ventana, mismo
 * sitio y tamano de la imagen, sin mensaje, pausa ni globo de ayuda). 0 si hay que pintar la ventana entera */
int md_app_render_rapido(uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh)
{
    if (g_todo || g_rap_x < 0 || g_modo != MO_JUEGO || !g_jugando || g_pausa || g_msg[0] || guia_activa()) return 0;
    if ((int)wx != g_rap_x || (int)wy != g_rap_y || (int)ww != g_rap_w || (int)wh != g_rap_h) return 0;
    { const char *t = tip_bajo(); if (t && t[0]) return 0; }
    int fw = g_fw, fh = g_fh, tv = g_ftv > 0 ? g_ftv : fw, x = (int)wx, w = (int)ww, ay = (int)wy + TB_H, ah = (int)wh - TB_H;
    int dw, dh, aw = S && S->aspecto_w ? S->aspecto_w : tv, ah2 = S && S->aspecto_h ? S->aspecto_h : fh;
    if (g_exacta) { int k = w / tv; if (ah / fh < k) k = ah / fh; if (k < 1) k = 1; dw = tv * k; dh = fh * k; }
    else { dh = ah; dw = dh * aw / ah2; if (dw > w) { dw = w; dh = dw * ah2 / aw; } }
    if (x + (w - dw) / 2 != g_rap_dx || ay + (ah - dh) / 2 != g_rap_dy || dw != g_rap_dw || dh != g_rap_dh) return 0;   /* cambio el tamano de la imagen */
    g_npinto = 0;                                                        /* SOMA_808: la imagen (y la barra, si se pinta) */
    g_pinto[g_npinto++] = (struct pp_r){ g_rap_dx, g_rap_dy, dw, dh };
    if (g_solo_barra) g_pinto[g_npinto++] = (struct pp_r){ x, (int)wy, w, TB_H };
    if (g_solo_barra) {                                                       /* SOMA_796_CAMINO: los fps cambian cada segundo: la barra, no */
        int nh = g_nh; g_nh = 0;                                         /* la ventana entera (sus botones son los primeros) */
        fb_set_clip(x, (int)wy, w, TB_H); pinta_barra(x, (int)wy, w); fb_reset_clip();
        int igual = g_nh == g_nh_barra; g_nh = nh;
        g_solo_barra = 0; g_fps_pintado = g_fps; g_saltos_pintado = g_saltados + g_perdidos;
        if (!igual) g_todo = 1;                                          /* (no deberia: la proxima vez, entera) */
    }
    fb_set_clip(x, ay, w, ah);
    frente_cierra();
    blit_juego(g_rap_dx, g_rap_dy, dw, dh);
    frente_abre();
    fb_reset_clip();
    return 1;
}

/* SOMA_802_JUEGOTECA_PARCIAL: la Juegoteca, repintando solo lo que cambio desde el ultimo pintado, si lo unico que cambio fue el
 * raton (la tarjeta que se levanta, el boton que se ilumina) o por donde va la rejilla (la rueda, el deslizamiento, arrastrar su
 * barra). Lo que ya esta pintado de la rejilla se sube o se baja (fb_mueve_v) y se pinta la franja que aparece; del raton, las
 * zonas que cambian (g_zs). Cada trozo se pinta con la ventana entera debajo de un limite (fb_clip_limite): sale lo mismo que
 * pintandola entera, por construccion. 0 si hay que pintarla entera. Solo para la ventana de arriba, sin nada encima (gui.c) */
#define PP_FRANJA 40                                                    /* lo que pinta una fila que entra (su sombra, arriba) */
/* SOMA_808: el rectangulo toca una de las dos esquinas de abajo (12x12) de la ventana [x0,x1)x[y0,y1) */
static int pp_esq(int x, int y, int w, int h, int x0, int y0, int x1, int y1)
{
    (void)y0;
    return y + h > y1 - 12 && (x < x0 + 12 || x + w > x1 - 12);
}
static void pp_mete(struct pp_r *d, int *n, int x, int y, int w, int h, int x0, int y0, int x1, int y1)
{
    if (x < x0) { w -= x0 - x; x = x0; }
    if (y < y0) { h -= y0 - y; y = y0; }
    if (x + w > x1) w = x1 - x;
    if (y + h > y1) h = y1 - y;
    if (w <= 0 || h <= 0) return;
    for (int i = 0; i < *n; i++) {                                       /* se junta con otro si la union no sobra mucho */
        struct pp_r *o = &d[i];
        int ux = x < o->x ? x : o->x, uy = y < o->y ? y : o->y;
        int ux1 = x + w > o->x + o->w ? x + w : o->x + o->w, uy1 = y + h > o->y + o->h ? y + h : o->y + o->h;
        int64_t u = (int64_t)(ux1 - ux) * (uy1 - uy), s = (int64_t)w * h + (int64_t)o->w * o->h;
        /* SOMA_808: sin llegar a una esquina de abajo que ninguno de los dos tocaba (si no, la ventana se pinta entera, SOMA_804) */
        if (pp_esq(ux, uy, ux1 - ux, uy1 - uy, x0, y0, x1, y1) && !pp_esq(x, y, w, h, x0, y0, x1, y1) && !pp_esq(o->x, o->y, o->w, o->h, x0, y0, x1, y1)) continue;
        if (u <= s + s / 4 + 4096) { o->x = ux; o->y = uy; o->w = ux1 - ux; o->h = uy1 - uy; return; }
    }
    if (*n < PP_MAX) { d[(*n)++] = (struct pp_r){ x, y, w, h }; return; }
    struct pp_r *o = &d[*n - 1];                                         /* no caben: con el ultimo */
    int ux = x < o->x ? x : o->x, uy = y < o->y ? y : o->y, ux1 = x + w > o->x + o->w ? x + w : o->x + o->w, uy1 = y + h > o->y + o->h ? y + h : o->y + o->h;
    o->x = ux; o->y = uy; o->w = ux1 - ux; o->h = uy1 - uy;
}
#ifdef WEB_HOST_TEST
static struct pp_r g_ppd[PP_MAX]; static int g_ppd_n, g_ppd_dy;
#endif
static int pp_esquina(int px, int py, int w, int h) { return (px < 16 || px >= w - 16) && (py < 16 || py >= h - 16); }   /* SOMA_802 */
static int pp_dentro(int px, int py, int x, int y, int w, int h) { return px >= x && px < x + w && py >= y && py < y + h; }
int md_app_render_parcial(uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh)
{
    md_app_init();
    int x = (int)wx, y = (int)wy, w = (int)ww, h = (int)wh;
    if (!g_pp_on || !g_pp.ok || g_modo != MO_BIBLIO || x != g_pp.x || y != g_pp.y || w != g_pp.w || h != g_pp.h) return 0;
    if (g_ver - g_pp.ver != g_ver_seg - g_pp.seg) return 0;            /* cambio algo mas que el raton o la rejilla */
    if (g_cur != g_pp.cur || g_cur_vis != g_pp.cur_vis || g_barra_arr != g_pp.barra_arr || (g_msg[0] != 0) != g_pp.msg) return 0;
    if (jtc_version() != g_pp.jtc || jtc_hay_nuevo() || !g_it_hecho || g_it_gen != g_pp.gen) return 0;   /* caratulas o lista nuevas */
    { const char *t = tip_bajo(); if (t && t[0]) return 0; }            /* el globo va encima de todo */
    struct pp_r d[PP_MAX]; int nd = 0;
    int gx = g_pp.rx, gy = g_pp.ry, gw = g_pp.rw, gh = g_pp.rh, dy = g_scroll_v - g_pp.scroll, sv = g_scroll_v, mov = 0;
    if (dy) {
        int ady = dy < 0 ? -dy : dy;
        if (ady + PP_FRANJA >= gh || fb_tr_activa()) pp_mete(d, &nd, gx, gy, gw, gh, x, y, x + w, y + h);
        else {
            fb_mueve_v(gx, gy, gw, gh, -dy); mov = 1;
            if (dy > 0) pp_mete(d, &nd, gx, gy + gh - ady - PP_FRANJA, gw, ady + PP_FRANJA, x, y, x + w, y + h);
            else {
                pp_mete(d, &nd, gx, gy, gw, ady + PP_FRANJA, x, y, x + w, y + h);
                pp_mete(d, &nd, gx, gy + gh - PP_FRANJA, gw, PP_FRANJA, x, y, x + w, y + h);   /* la fila que sale por abajo ya no se pinta, ni su sombra */
            }
        }
        const struct barra *b = &g_barra[BARRA_REJILLA];                 /* el tirador de su barra: donde estaba y donde esta */
        { int y0 = barra_by(b, g_pp.scroll), y1 = barra_by(b, g_scroll_v);
          pp_mete(d, &nd, b->x - 6, y0 < y1 ? y0 : y1, 16, (y0 < y1 ? y1 - y0 : y0 - y1) + b->bh, x, y, x + w, y + h); }
    }
    for (int i = 0; i < g_nzs; i++) {                                    /* lo que cambia con el raton */
        const struct zsens *z = &g_zs[i];
        int s = z->rej ? dy : 0;
        int antes = pp_dentro(g_pp.mx, g_pp.my, z->qx, z->qy, z->qw, z->qh), ahora = pp_dentro(g_mx, g_my, z->qx, z->qy - s, z->qw, z->qh);
        if (z->rej) { antes = antes && pp_dentro(g_pp.mx, g_pp.my, gx, gy, gw, gh); ahora = ahora && pp_dentro(g_mx, g_my, gx, gy, gw, gh); }   /* la tarjeta se levanta solo con el raton en la rejilla */
        if (antes == ahora) continue;
        if (z->rej) {                                                    /* dentro de la rejilla, y donde esta ahora */
            int py = z->py - s, ph = z->ph, px = z->px, pw = z->pw;
            if (px < gx) { pw -= gx - px; px = gx; }
            if (px + pw > gx + gw) pw = gx + gw - px;
            if (py < gy) { ph -= gy - py; py = gy; }
            if (py + ph > gy + gh) ph = gy + gh - py;
            pp_mete(d, &nd, px, py, pw, ph, x, y, x + w, y + h);
        } else pp_mete(d, &nd, z->px, z->py, z->pw, z->ph, x, y, x + w, y + h);
    }
#ifdef WEB_HOST_TEST
    g_ppd_n = nd; g_ppd_dy = dy; for (int i = 0; i < nd; i++) g_ppd[i] = d[i];
#endif
    for (int i = 0; i < nd; i++)                                         /* SOMA_804: las esquinas de abajo, nunca (el escritorio las guarda) */
        if (d[i].y + d[i].h > y + h - 12 && (d[i].x < x + 12 || d[i].x + d[i].w > x + w - 12)) { g_pp_vuelve++; return 0; }   /* entera, desde el escritorio */
    g_pp_n++; if (mov) g_pp_mov++; if (!nd) g_pp_nada++;
    if (!nd) { g_npinto = 0; pp_fija(x, y, w, h); return 1; }          /* nada se ve distinto */
    g_npinto = nd; for (int i = 0; i < nd; ++i) g_pinto[i] = d[i];     /* SOMA_808 */
    g_pp_dentro = 1; uint64_t t0 = ahora_us(); g_pp_pasadas += (uint32_t)nd;
    for (int i = 0; i < nd; i++) { fb_clip_limite(d[i].x, d[i].y, d[i].w, d[i].h); md_app_render(wx, wy, ww, wh, 1); g_pp_px += (uint64_t)d[i].w * d[i].h; }
    fb_clip_sin_limite();
    g_pp_dentro = 0; g_pp_us += ahora_us() - t0;
    if (g_it_gen != g_pp.gen || g_scroll_v != sv || g_rej_x != gx || g_rej_y != gy || g_rej_w != gw || g_rej_h != gh) {
        g_pp_vuelve++; md_app_render(wx, wy, ww, wh, 1); return 1;       /* cambio la disposicion al pintar: entera */
    }
#ifndef WEB_HOST_TEST
    if (g_pp_comprueba) {                                                /* 'megadrive parcial comprueba': lo mismo que entera? */
        uint32_t *a = fb_rect_save(x, y, w, h);
        md_app_render(wx, wy, ww, wh, 1); g_pp_ent--; g_pp_px_ent -= (uint64_t)ww * wh;
        uint32_t *b = fb_rect_save(x, y, w, h);
        if (a && b) {
            uint32_t dif = 0; int x0 = w, y0 = h, x1 = -1, y1 = -1;
            /* las esquinas: el escritorio las redondea al volcar (fb_cguard); entera, en el bufer quedan en cuadrado hasta entonces */
            for (int64_t k = 0; k < (int64_t)w * h; k++) if (a[k] != b[k] && !pp_esquina((int)(k % w), (int)(k / w), w, h)) { dif++; int kx = (int)(k % w), ky = (int)(k / w); if (kx < x0) x0 = kx; if (kx > x1) x1 = kx; if (ky < y0) y0 = ky; if (ky > y1) y1 = ky; }
            g_pp_cmp++; g_pp_dif += dif;
            if (dif) { g_pp_cmp_mal++; if (!g_pp_dmal[2]) { g_pp_dmal[0] = x + x0; g_pp_dmal[1] = y + y0; g_pp_dmal[2] = x1 - x0 + 1; g_pp_dmal[3] = y1 - y0 + 1; } }
        }
        if (a) kfree(a);
        if (b) kfree(b);
    }
#endif
    return 1;
}
/* SOMA_802: 'megadrive parcial' */
static void put(char *o, uint32_t cap, uint32_t *p, const char *s);
static void pp_informe(char *out, uint32_t max, uint32_t *p)
{
    char t[200]; t[0] = 0;
    cat(t, "Juegoteca por trozos (802): ", sizeof t); cat(t, g_pp_on ? "s\303\255" : "no (megadrive parcial on)", sizeof t); cat(t, "\n", sizeof t); put(out, max, p, t);
    t[0] = 0; cat(t, "  pintada entera ", sizeof t); num(t, sizeof t, (int)g_pp_ent); cat(t, " veces (", sizeof t); num(t, sizeof t, (int)(g_pp_px_ent / 1000000u)); cat(t, " millones de puntos)\n", sizeof t); put(out, max, p, t);
    t[0] = 0; cat(t, "  por trozos ", sizeof t); num(t, sizeof t, (int)g_pp_n); cat(t, " veces (", sizeof t); num(t, sizeof t, (int)(g_pp_px / 1000000u)); cat(t, " millones de puntos): ", sizeof t);
    num(t, sizeof t, (int)g_pp_mov); cat(t, " moviendo la rejilla, ", sizeof t); num(t, sizeof t, (int)g_pp_nada); cat(t, " sin nada que pintar, ", sizeof t);
    num(t, sizeof t, (int)g_pp_vuelve); cat(t, " que acabaron enteras\n", sizeof t); put(out, max, p, t);
    {   uint32_t np = g_pp_n - g_pp_nada; t[0] = 0;
        cat(t, "  tiempo: entera ", sizeof t); num(t, sizeof t, (int)(g_pp_ent ? g_pp_us_ent / g_pp_ent : 0)); cat(t, " us de media; por trozos ", sizeof t);
        num(t, sizeof t, (int)(np ? g_pp_us / np : 0)); cat(t, " us (", sizeof t); num(t, sizeof t, (int)(np ? g_pp_pasadas * 10u / np : 0)); cat(t, " decimas de trozo por vez)\n", sizeof t); put(out, max, p, t); }
    if (g_pp_comprueba || g_pp_cmp) {
        t[0] = 0; cat(t, "  comprobadas contra la ventana entera: ", sizeof t); num(t, sizeof t, (int)g_pp_cmp); cat(t, ", distintas ", sizeof t); num(t, sizeof t, (int)g_pp_cmp_mal);
        cat(t, " (", sizeof t); num(t, sizeof t, (int)g_pp_dif); cat(t, " puntos)", sizeof t);
        if (g_pp_dmal[2]) { cat(t, "; la primera en x=", sizeof t); num(t, sizeof t, g_pp_dmal[0]); cat(t, " y=", sizeof t); num(t, sizeof t, g_pp_dmal[1]); cat(t, " ", sizeof t);
                            num(t, sizeof t, g_pp_dmal[2]); cat(t, "x", sizeof t); num(t, sizeof t, g_pp_dmal[3]); }
        cat(t, "\n", sizeof t); put(out, max, p, t);
    }
}

/* ---------------------------------------------------------------- acciones */
static void accion(int a)
{
    if (a >= A_PM0 && a < A_PM0 + PM_N) { pm_hace(a - A_PM0); return; }   /* SOMA_727_MANDO_SOFA */
    if (a >= A_DECO && a <= A_DECO_JUEGA) { dc_accion(a); ++g_ver; return; }   /* SOMA_731_DECONSTRUCTOR */
    if (a >= A_JT_DESC_EDITA && a <= A_JT_DESC_RESTAURA) { desc_accion(a); ++g_ver; return; }   /* SOMA_732_DESCRIPCION */
    if (a == A_PK_ABRE) { pk_abre(g_sel); ++g_ver; return; }           /* SOMA_732_CARATULA_MANUAL */
    if (a == A_PK_ROM) { pk_abre_rom(g_sel); ++g_ver; return; }        /* SOMA_738_ROM_DISCO */
    if ((a >= A_PK_CANCELA && a <= A_PK_LUGAR_FIN) || (a >= A_PK_ITEM0 && a < A_PK_ITEM0 + PK_MAX)) { pk_accion(a); ++g_ver; return; }
    if ((a >= A_COL_ABRE && a <= A_COL_FIN) || (a >= A_COL_DUP0 && a < A_COL_DUP0 + LIB_MAX)) { col_accion(a); ++g_ver; return; }   /* SOMA_853_DUPLICADOS */
    if (a >= A_JT_VISTA0 - 5 || (a >= A_JT_TENGO && a <= A_JT_SIG) || (a >= A_JT_BAJA && a <= A_JT_BAJA_IR) || a == A_JT_SEGUIR) { jt_accion(a); ++g_ver; return; }   /* SOMA_697_JUEGOTECA (SOMA_698: y las caratulas) */
    if (a >= A_JUEGO0 && a < A_REC0) { if (a - A_JUEGO0 < g_nlib) md_app_abre(g_lib[a - A_JUEGO0].ruta); return; }
    if (a >= A_REC0 && a < A_REC0 + REC_MAX) { if (a - A_REC0 < g_nrec) { char r[220]; cpy(r, g_rec[a - A_REC0], sizeof r); md_app_abre(r); } return; }
    if (a >= A_MANDO0 && a < A_MANDO0 + MANDOS_MAX) { g_msel = a - A_MANDO0; g_capt = -1; ++g_ver; return; }   /* SOMA_382_MANDOS */
    if (a >= A_ASIG0 && a < A_ASIG0 + MF_N * 2) { const struct mando *m = mandos_get(g_msel); if (m) { g_capt = a - A_ASIG0; mandos_base(m, g_cbase); } ++g_ver; return; }
    switch (a) {
    case A_MANDOS: g_capt = -1; g_modo = g_modo == MO_MANDOS ? (g_jugando ? MO_JUEGO : MO_BIBLIO) : MO_MANDOS; if (g_jugando && g_modo == MO_MANDOS) g_pausa = 1; break;
    case A_MINTER: mandos_intercambia(); avisa("Jugadores 1 y 2 intercambiados."); break;
    case A_MRESET: mandos_perfil_restablece(g_msel); g_capt = -1; avisa("Botones de f\303\241brica para este mando."); break;
    case A_ABRIR: if (!emu_es_rom(g_bf)) { char m[120]; m[0] = 0; cat(m, "Escribe la ruta de una ROM (", sizeof m); cat(m, emu_extensiones(), sizeof m); cat(m, ").", sizeof m); error(m); break; } md_app_abre(g_bf); break;
    case A_PAUSA: if (g_jugando) { g_pausa = !g_pausa; g_modo = MO_JUEGO; g_pm_sel = 0; } break;
    case A_REINICIO: if (g_jugando) g_orden = O_REINICIO; break;
    case A_GUARDA: if (g_jugando) { g_orden_arg = g_ranura; g_orden = O_GUARDA; } break;
    case A_CARGA: if (g_jugando) { g_orden_arg = g_ranura; g_orden = O_CARGA_EST; } break;
    case A_RMENOS: g_ranura = (g_ranura + 9) % 10; { char m[40]; m[0] = 0; cat(m, "Ranura ", sizeof m); num(m, sizeof m, g_ranura); avisa(m); } break;
    case A_RMAS: g_ranura = (g_ranura + 1) % 10; { char m[40]; m[0] = 0; cat(m, "Ranura ", sizeof m); num(m, sizeof m, g_ranura); avisa(m); } break;
    case A_ESCALA: g_exacta = !g_exacta; break;
    case A_COMPLETA: md_app_pide_completa(); break;                     /* SOMA_931_CONSOLAS_COMPLETA */
    case A_SONIDO: g_sonido = !g_sonido; avisa(g_sonido ? "Sonido activado." : "Sin sonido."); break;
    case A_SEIS: g_seis = !g_seis; avisa(g_seis ? "Mando de 6 botones (X Y Z con Q W E)." : "Mando de 3 botones (el de siempre)."); break;
    case A_REGION: if (S == &EMU_NG) { ng_modo_pon((g_ng_modo + 1) % 3); break; }   /* SOMA_724 */
                   g_region = S == &EMU_A26 ? (g_region < 1 ? 1 : g_region >= 3 ? -1 : g_region + 1) : g_region >= 2 ? -1 : g_region + 1; avisa(g_jugando ? "La regi\303\263n cuenta al abrir el juego otra vez." : "Regi\303\263n elegida."); break;
    case A_IMAGEN: {                                                    /* SOMA_695_FILTROS: el siguiente modo de imagen, y se guarda */
        g_filtro = (g_filtro + 1) % EF_N;
        conf_guarda();
        char m[60]; m[0] = 0; cat(m, "Imagen: ", sizeof m); cat(m, ef_nombre(g_filtro), sizeof m); avisa(m); break; }
    case A_IRESET: g_pulso_reset = 6; avisa("Reset de la consola."); break;          /* SOMA_691_ATARI_MANDOS */
    case A_ISELECT: g_pulso_select = 6; avisa("Select de la consola."); break;
    case A_IDIF1: g_pulso_tog |= EB_X; avisa("Dificultad del jugador 1 cambiada."); break;
    case A_IDIF2: g_pulso_tog |= EB_Y; avisa("Dificultad del jugador 2 cambiada."); break;
    case A_IBN: g_pulso_tog |= EB_Z; avisa("Color / blanco y negro cambiado."); break;
    case A_IPADDLES: g_paddles = !g_paddles; g_raton_fuego = 0;
        avisa(g_paddles ? "Paddles: mueve el rat\303\263n sobre el juego y haz clic para disparar." : "Palanca (flechas y S)."); break;
    case A_AYUDA: g_modo = g_modo == MO_AYUDA ? (g_jugando ? MO_JUEGO : MO_BIBLIO) : MO_AYUDA; if (g_jugando && g_modo == MO_AYUDA) g_pausa = 1; break;
    case A_BIBLIO: g_modo = MO_BIBLIO; if (g_jugando) g_pausa = 1; break;
    case A_ROMS: { char d[120]; roms_prepara(); roms_carpeta(g_modo == MO_BIBLIO && g_jv >= 0 ? g_jv : -1, d, sizeof d); abre_archivos(d);   /* SOMA_720 */
                   char m[160]; m[0] = 0; cat(m, "Abierta ", sizeof m); cat(m, d, sizeof m); cat(m, " en Archivos: deja ah\303\255 tus ROM.", sizeof m); avisa(m); } break;
    case A_CREA: if (g_modo == MO_BIBLIO && g_jv == JT_NG) { abre_estudio(0); break; }   /* SOMA_1411_NEOGEO_ESTUDIO */
                 abre_creador();                                       /* SOMA_723 (SOMA_725: en Crear con IA, con Mega Drive) */
                 avisa("Programador: describe el juego de Mega Drive que quieres y pulsa Generar con IA. Luego lo juegas aqu\303\255 o lo cambias en el editor."); break;
    case A_EDITA: if (g_sel >= 0 && g_sel < g_nit && g_it[g_sel].lib >= 0) abre_programador(g_lib[g_it[g_sel].lib].ruta); break;
    case A_ROMS_ORDENA: { int mal = 0, n = roms_ordena(&mal); char m[160]; m[0] = 0;
                   if (!n && !mal) cat(m, "No hay ROM sueltas en Descargas ni en la carpeta roms.", sizeof m);
                   else { num(m, sizeof m, n); cat(m, n == 1 ? " ROM llevada a la carpeta de su consola" : " ROM llevadas a la carpeta de su consola", sizeof m);
                          if (mal) { cat(m, " (", sizeof m); num(m, sizeof m, mal); cat(m, " no se pudieron mover)", sizeof m); } cat(m, ".", sizeof m); }
                   avisa(m); } break;
    case A_BUSCAR: g_lib_aviso = 1; lib_busca();                           /* SOMA_732_ARRANQUE: en un hilo; al acabar dice cuantos y (SOMA_737) guarda la lista */
        if (lib_buscando()) avisa("Buscando ROM nuevas en tus carpetas y pendrives\342\200\246");
        break;
    case A_VOLVER: g_capt = -1; g_modo = g_jugando ? MO_JUEGO : MO_BIBLIO; break;
    default: break;
    }
    ++g_ver;
}
static struct tfield *campo(void) { return g_foco == 2 ? &g_tfbus : g_foco == 3 ? &g_tfnot : g_foco == 4 ? &g_tfurl : g_foco == 5 ? &g_tfdesc : g_foco == 6 ? &g_tffecha : g_foco == 7 ? &g_tfprecio : &g_tf; }   /* SOMA_835: 6 y 7, fecha y precio de compra */   /* SOMA_732: 5 la descripcion */   /* SOMA_721 */
int md_app_clip_op(int op)
{
    md_app_init();
    if (g_foco) { tf_clip(campo(), op); if (g_foco == 2) g_it_hecho = 0; ++g_ver; }   /* SOMA_697 */
    return 1;
}
int md_app_click(int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh)
{
    (void)wx; (void)wy; (void)ww; (void)wh;
    md_app_init(); ++g_ver;
    {   /* SOMA_931_CONSOLAS_COMPLETA: doble clic en el juego. El primero puso la pausa y su menu, asi que el segundo se mira antes
         * que los botones (si no, caeria en una opcion del menu): deshace la pausa y devuelve 2 (en la ventana, pantalla completa;
         * dentro, el escritorio sale) */
        uint64_t t = timer_get_uptime_ms(), t0 = g_clic_juego_t;
        g_clic_juego_t = 0;
        if (t0 && t - t0 < 500u && g_modo == MO_JUEGO && g_jugando && !g_paddles) {
            g_pausa = !g_pausa; g_pm_sel = 0;
            if (!g_completa_dentro) md_app_pide_completa();
            return 2;
        }
    }
    for (int i = g_nh - 1; i >= 0; i--) {
        struct hit *t = &g_hit[i]; if (mx < t->x || mx >= t->x + t->w || my < t->y || my >= t->y + t->h) continue;
        if (t->tipo == H_BOTON) { if (g_foco == 6 || g_foco == 7) fis_guarda(); g_foco = 0; accion(t->val); return 0; }   /* SOMA_835: lo escrito en la fecha o el precio, antes */
        if (t->tipo == H_BARRA) { barra_pulsa(t->val, my); return 0; }     /* SOMA_724_BARRAS_NEOGEO */
        if (t->tipo == H_CAMPO) {                                       /* SOMA_697: 1 la ruta, 2 el buscador, 3 tus notas */
            if ((g_foco == 6 || g_foco == 7) && t->val != g_foco) fis_guarda();   /* SOMA_835 */
            g_foco = t->val ? t->val : 1;
            tf_press(campo(), mx, my, keyboard_shift_held()); return 0; }
    }
    if (g_foco == 3) notas_guarda();                                    /* SOMA_697 */
    if (g_foco == 6 || g_foco == 7) fis_guarda();                       /* SOMA_835_FISICO */
    g_foco = 0;
    if (g_modo == MO_JUEGO && g_jugando && !g_paddles) {               /* un clic en el juego: pausa (con paddles, dispara) */
        g_pausa = !g_pausa;
        g_clic_juego_t = timer_get_uptime_ms(); if (!g_clic_juego_t) g_clic_juego_t = 1;   /* SOMA_931: por si llega el segundo */
    }
    return 0;
}
static int g_held_ant;
int md_app_mouse(int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, int wheel, int held, int rclick)
{
    (void)wx; (void)wy; (void)ww; (void)wh; (void)rclick;
    int r = 0, inseguro = 0;                                             /* SOMA_802: inseguro, algo mas que el raton y la rejilla */
    struct tfield *tf = campo();                                         /* SOMA_697 (SOMA_721: y la direccion) */
    if (g_foco && held && tf->dragging && tf_drag(tf, mx, my, held)) r = inseguro = 1;
    if (!held && g_held_ant) { tf_drag(tf, mx, my, 0); inseguro = 1; }
    g_held_ant = held;
    if (g_barra_arr) { if (held) { if (barra_arrastra(my)) { r = 1; if (g_barra_arr != BARRA_REJILLA) inseguro = 1; } } else g_barra_arr = 0; }   /* SOMA_724: arrastrar la barra (SOMA_802: la de la rejilla solo la mueve) */
    if (wheel && g_modo == MO_BIBLIO && mx < g_lado_x1 && my >= g_lado_y0 && my < g_lado_y1) { g_lado_scroll -= rueda_px(wheel, 30); r = inseguro = 1; }   /* SOMA_703: la lista de consolas */
    else if (wheel && g_modo == MO_BIBLIO) { g_scroll -= rueda_px(wheel, g_fila_h / 2); g_cur_vis = 0; r = 1; }   /* SOMA_702: media fila, y se llega deslizando */
    else if (wheel && g_modo == MO_CONSOLA) { g_cons_scroll -= rueda_px(wheel, 40); r = 1; }
    else if (wheel && g_modo == MO_COLECCION) { g_col_scroll -= rueda_px(wheel, 40); r = 1; }   /* SOMA_853 */   /* SOMA_724: la ficha de la consola */
    else if (wheel && g_modo == MO_FICHA) { g_ficha_scroll -= rueda_px(wheel, 40); r = 1; }   /* SOMA_746: y la de un juego */
    else if (wheel && g_modo == MO_ELIGE) { g_pk.scroll -= rueda_filas(wheel, 3); r = 1; }   /* SOMA_732: la lista de imagenes */
    if (g_modo == MO_BIBLIO && jt_raton(mx, my)) r = 1;                  /* SOMA_702: la tarjeta bajo el raton */
    if (g_modo != MO_BIBLIO) inseguro = 1;                               /* SOMA_802: el repintado por trozos es de la Juegoteca */
    if (g_paddles && g_modo == MO_JUEGO && g_jugando && g_img_w > 0) {  /* SOMA_691_ATARI_MANDOS: el raton es el paddle */
        int p = (mx - g_img_x) * 255 / g_img_w;
        g_paddle_pos = p < 0 ? 0 : p > 255 ? 255 : p;
        g_raton_fuego = held != 0;
    } else g_raton_fuego = 0;
    {   /* SOMA_722_ICONOS: el raton sobre otro boton: se repinta (el resalte y el globo con su nombre) */
        static const char *tip_ant; static int sobre_ant = -1;
        g_mx = mx; g_my = my;
        int sobre = -1; for (int i = g_nh - 1; i >= 0; i--) { const struct hit *t = &g_hit[i]; if (t->tipo == H_BOTON && mx >= t->x && mx < t->x + t->w && my >= t->y && my < t->y + t->h) { sobre = i; break; } }
        { static int bar_ant; int q = barra_bajo(mx, my); if (q != bar_ant) { bar_ant = q; r = 1; } }   /* SOMA_1252: y la barra, que se ilumina al pasar */
        const char *tp = tip_bajo();
        if (tp != tip_ant || sobre != sobre_ant) { tip_ant = tp; sobre_ant = sobre; if (g_modo != MO_JUEGO || g_pausa) r = 1; }
    }
    if (r) { ++g_ver; if (!inseguro) g_ver_seg++; }                      /* SOMA_802 */
    return r;
}
int md_app_key(char ch)
{
    int c = (uint8_t)ch;
    md_app_init(); ++g_ver;
    if (g_modo == MO_JUEGO) {
        if (g_guia_t) g_guia_t = 0;                                      /* SOMA_747_GUIA: la primera tecla la quita */
        if (g_jugando && g_pausa && pm_tecla(c)) return 1;              /* SOMA_727: el menu de pausa con las flechas */
        if (c == 27) { if (g_jugando) { g_pausa = !g_pausa; g_pm_sel = 0; } else { g_modo = MO_BIBLIO; } return 1; }
        return 1;                                                   /* el resto lo lee el mando */
    }
    if (g_modo == MO_AYUDA) { if (c == 27 || c == 13) accion(A_VOLVER); return 1; }
    if (g_modo == MO_MANDOS) {                                      /* SOMA_382_MANDOS */
        if (g_capt >= 0) {
            if (c == 27) g_capt = -1;
            else if (c == 127 || c == 8) { mandos_perfil_pon(g_msel, g_capt / 2, g_capt & 1, 0); g_capt = -1; avisa("Control quitado."); }
            return 1;
        }
        if (c == 27 || c == 13) accion(A_VOLVER);
        return 1;
    }
    if (c == 27 && g_modo == MO_FICHA && g_desc_edita >= 0) { desc_accion(A_JT_DESC_CANCELA); return 1; }   /* SOMA_732: Esc deja la descripcion como estaba */
    if (c == 27 && (g_modo == MO_FICHA || g_modo == MO_CONSOLA) && !g_foco) { jt_accion(A_JT_VOLVER); return 1; }
    if (c == 27 && g_modo == MO_COLECCION) { col_accion(A_JT_VOLVER); return 1; }   /* SOMA_853 */
    if (g_modo == MO_COLECCION && col_tecla(c)) return 1;               /* SOMA_855_DUPLICADOS_FLUIDOS */   /* SOMA_697 */
    if (c == 27 && g_modo == MO_DECO) { accion(A_DECO_VOLVER); return 1; }   /* SOMA_731 */
    if (g_modo == MO_ELIGE && pk_tecla(c)) return 1;                    /* SOMA_732 */
    if (c == 27) { if (g_foco == 3) notas_guarda(); if (g_foco == 6 || g_foco == 7) fis_guarda(); if (g_foco) { g_foco = 0; return 1; } if (g_jugando) { g_modo = MO_JUEGO; return 1; } return 0; }
    if (g_foco == 6 || g_foco == 7) { int r = tf_key(g_foco == 6 ? &g_tffecha : &g_tfprecio, ch, keyboard_ctrl_held(), keyboard_shift_held()); if (r == TF_ENTER || ch == '\t') { fis_guarda(); g_foco = g_foco == 6 && ch == '\t' ? 7 : 0; } return 1; }   /* SOMA_835_FISICO */
    if (g_foco == 2) { int r = tf_key(&g_tfbus, ch, keyboard_ctrl_held(), keyboard_shift_held()); if (r == TF_EDIT) { g_it_hecho = 0; g_scroll = g_scroll_v = 0; g_cur = 0; } return 1; }
    if (g_foco == 3) { (void)tf_key(&g_tfnot, ch, keyboard_ctrl_held(), keyboard_shift_held()); return 1; }
    if (g_foco == 5) { (void)tf_key(&g_tfdesc, ch, keyboard_ctrl_held(), keyboard_shift_held()); return 1; }   /* SOMA_732_DESCRIPCION */
    if (g_foco == 4) { if (tf_key(&g_tfurl, ch, keyboard_ctrl_held(), keyboard_shift_held()) == TF_ENTER) jt_accion(A_JT_BAJA_IR); return 1; }   /* SOMA_721 */
    if (g_foco) { int r = tf_key(&g_tf, ch, keyboard_ctrl_held(), keyboard_shift_held()); if (r == TF_ENTER) accion(A_ABRIR); return 1; }
    if (g_modo == MO_BIBLIO && jt_tecla(c)) return 1;                    /* SOMA_702: la Juegoteca con el teclado */
    if (g_modo == MO_FICHA && jt_tecla_ficha(c)) return 1;
    if (g_modo == MO_CONSOLA && barra_tecla(BARRA_CONSOLA, c == ' ' ? 29 : c, 60)) return 1;   /* SOMA_1252_BARRAS */
    return 1;
}

/* ---------------------------------------------------------------- SOMA_723_CREADOR_MD: los juegos en Python */
/* para el Programador: compila el juego (en x86_64, en el proceso de la consola, ring 3). 0 bien; 1 no compila: en out, como Python
 * ("  File \"juego.py\", line N" y el motivo), para que el Programador sepa la linea; -1 no se pudo comprobar */
int md_py_comprueba(const char *src, uint32_t n, char *out, uint32_t max)
{
    if (!out || !max) return -1;
    out[0] = 0;
    char por[240]; int r;
#ifdef EMU_REMOTO
    r = r_comprueba_py(src, n, por, sizeof por);
#else
    { static uint8_t rom[MDPY_ROM_MAX]; struct mdpy_error er; uint32_t t = 0;
      r = mdpy_compila(src, n, "juego.py", rom, sizeof rom, &t, &er) ? 1 : 0; cpy(por, mdpy_ultimo_error(), sizeof por); }
#endif
    if (r == 0) { cat(out, "bien: el juego compila para la Mega Drive\n", max); return 0; }
    if (r < 0) { cat(out, "no se pudo comprobar el juego (sin memoria o sin procesos)\n", max); return -1; }
    /* "Tu juego en Python tiene un fallo, en la linea N: motivo" -> como un error de Python */
    const char *l = por; int ln = 0;
    for (const char *q = por; *q; q++) if (q[0] == 'l' && q[1] == 'i' && q[2] == 'n' && q[3] == 'e' && q[4] == 'a' && q[5] == ' ') { l = q + 6; break; }
    while (*l >= '0' && *l <= '9') { ln = ln * 10 + (*l - '0'); l++; }
    if (*l == ':') l++;
    while (*l == ' ') l++;
    cat(out, "  File \"juego.py\", line ", max); { char z[12]; z[0] = 0; num(z, sizeof z, ln ? ln : 1); cat(out, z, max); }
    cat(out, "\nSyntaxError: ", max); cat(out, ln ? l : por, max); cat(out, "\n", max);
    return 1;
}
/* un juego nuevo: /usuario/roms/megadrive/<nombre>.py con el ejemplo (si no existe ya); su ruta en o. 0 bien */
static int juego_nuevo(const char *nombre, char *o, uint32_t cap)
{
    roms_prepara();
    char b[48]; uint32_t k = 0;
    for (const char *p = nombre && *nombre ? nombre : "mi_juego"; *p && k + 1 < sizeof b; p++) {
        char c = *p; if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) c = '_';
        b[k++] = c;
    }
    b[k] = 0;
    { uint32_t l = sl(b); if (l > 3 && b[l - 3] == '_' && b[l - 2] == 'p' && b[l - 1] == 'y') b[l - 3] = 0; }
    char r[200]; cpy(r, roms_dir(), sizeof r); cat(r, "/megadrive/", sizeof r); cat(r, b, sizeof r); cat(r, ".py", sizeof r);
    for (int i = 2; tam_archivo(r) >= 0 && nombre == 0 && i < 100; i++) { cpy(r, roms_dir(), sizeof r); cat(r, "/megadrive/", sizeof r); cat(r, b, sizeof r); cat(r, "_", sizeof r); num(r, sizeof r, i); cat(r, ".py", sizeof r); }
    if (tam_archivo(r) < 0 && vfs_write(r, MDPY_EJEMPLO, (uint32_t)sl(MDPY_EJEMPLO)) < 0) return -1;
    cpy(o, r, cap);
    return 0;
}
#ifdef WEB_HOST_TEST
char g_coder_abierto[200]; int g_creador_abierto; char g_creador_mision[300];
static void abre_programador(const char *r) { cpy(g_coder_abierto, r, sizeof g_coder_abierto); }
static void abre_creador(void) { g_creador_abierto++; }
static void abre_creador_con(const char *m) { g_creador_abierto++; cpy(g_creador_mision, m, sizeof g_creador_mision); }
static int jg_turno(void) { return 0; }
int g_maximizada; static void maximiza_ventana(void) { g_maximizada++; }   /* SOMA_729 */
static void jg_turno_fin(int t) { (void)t; }
#else
void coder_app_crear_md_pide(const char *mision, int genera);
void gui_open_coder_app(void);
static void abre_creador_con(const char *m) { coder_app_crear_md_pide(m, 1); gui_open_coder_app(); }   /* SOMA_726: y la IA empieza sola */
int gui_turn_begin(void); void gui_turn_end(int tok);
static int jg_turno(void) { return gui_turn_begin(); }               /* SOMA_726: lo que toca la ventana, en su turno */
void gui_maximiza_megadrive(void);
static void maximiza_ventana(void) { gui_maximiza_megadrive(); md_app_pide_completa(); }   /* SOMA_729_PANTALLA_COMPLETA (SOMA_931: y la de verdad) */
static void jg_turno_fin(int t) { gui_turn_end(t); }
void gui_open_coder_file(const char *path);
void gui_open_coder_app(void);
void coder_app_crear_md(void);
static void abre_programador(const char *r) { gui_open_coder_file(r); }
static void abre_creador(void) { coder_app_crear_md(); gui_open_coder_app(); }   /* SOMA_725 */
#endif

/* ---------------------------------------------------------------- la orden `megadrive` */
static void put(char *o, uint32_t cap, uint32_t *p, const char *s) { if (!cap) return; uint32_t q = *p; if (q >= cap) { o[cap - 1] = 0; return; } while (s && *s && q + 1 < cap) o[q++] = *s++; o[q] = 0; *p = q; }   /* SOMA_642_GCC15 */
static const char *salta(const char *s) { while (*s == ' ') s++; return s; }
static const char *palabra(const char *s, const char *w) { s = salta(s); uint32_t n = sl(w); for (uint32_t i = 0; i < n; i++) if (baja(s[i]) != w[i]) return 0; if (s[n] && s[n] != ' ') return 0; return salta(s + n); }
#include "md_jugador.inc"                                              /* SOMA_726_JUGADOR */
#include "md_deco.inc"                                                 /* SOMA_731_DECONSTRUCTOR */
#include "md_proyecto.inc"   /* SOMA_1408_NEOGEO_PROYECTO: los proyectos de Neo Geo */
#include "md_estudio.inc"    /* SOMA_1411_NEOGEO_ESTUDIO */
/* el jugador desde el agente (orquesta.c): en el turno de la ventana (toca la biblioteca y la Juegoteca) */
int md_app_jugador_agente(const char *frase, char *out, uint32_t max)
{
    int t = jg_turno();
    int r = md_app_jugador(frase, out, max);
    if (r && out[0]) { avisa(out); ++g_ver; }                           /* y en la barra de Consolas */
    jg_turno_fin(t);
    return r;
}
/* "hazme un juego de Mega Drive de naves": el agente lo mandaria al Programador de siempre antes de llegar al jugador (agent.c), asi
 * que el hilo del orbe y la orden soma lo miran antes (gui_agente.c, shell_agente.c). Solo eso: 1 si lo era */
int md_app_jugador_crea(const char *frase, char *out, uint32_t max)
{
    struct jug_pet q;
    if (jug_entiende(frase, &q) != JUG_CREA) return 0;
    return md_app_jugador_agente(frase, out, max);
}
int md_cmd(const char *args, char *out, uint32_t max)
{
    uint32_t p = 0; out[0] = 0; const char *r;
    md_app_init();
    args = salta(args ? args : "");
    extern void gui_open_megadrive(const char *rom);
    if (!*args || palabra(args, "juegos") || palabra(args, "lista")) {
        lib_asegura();                                                   /* SOMA_737_LISTA_ROMS: la lista; buscar, con "megadrive roms busca" */
        if (g_jugando) {
            put(out, max, &p, "Jugando: "); put(out, max, &p, g_titulo); put(out, max, &p, g_pausa ? " (en pausa)" : "");
            char t[96]; t[0] = 0;                                        /* SOMA_449_CONSOLAS: a cuantos cuadros y en que nucleo */
            cat(t, "  |  ", sizeof t); num(t, sizeof t, g_fps); cat(t, " fps, ", sizeof t);
            if (g_saltados || g_perdidos) { num(t, sizeof t, g_saltados); cat(t, " sin pintar y ", sizeof t); num(t, sizeof t, g_perdidos); cat(t, " sin mostrar por segundo, ", sizeof t); }   /* SOMA_748 */
#ifdef EMU_REMOTO
            if (g_r_nucleo > 0) { cat(t, "emulando en el n\303\272cleo ", sizeof t); num(t, sizeof t, g_r_nucleo); }
#else
            if (g_nucleo > 0) { cat(t, "emulando en el n\303\272cleo ", sizeof t); num(t, sizeof t, g_nucleo); }
#endif
            else cat(t, g_multinucleo ? "emulando en el n\303\272cleo 0 (no hay otro libre)" : "emulando en el n\303\272cleo 0 (megadrive nucleo off)", sizeof t);
            put(out, max, &p, t); put(out, max, &p, "\n");
            if (g_interr & EI_HAY) {                                     /* SOMA_691_ATARI_MANDOS */
                t[0] = 0; cat(t, "Consola: dificultad 1 ", sizeof t); cat(t, g_interr & EI_DIF1 ? "A" : "B", sizeof t);
                cat(t, ", dificultad 2 ", sizeof t); cat(t, g_interr & EI_DIF2 ? "A" : "B", sizeof t);
                cat(t, g_interr & EI_BN ? ", blanco y negro" : ", color", sizeof t); cat(t, g_interr & EI_PADDLES ? ", paddles\n" : ", palanca\n", sizeof t);
                put(out, max, &p, t);
            }
        }
        if (!g_nlib) { put(out, max, &p, "No he encontrado juegos en "); put(out, max, &p, roms_dir()); put(out, max, &p, ", /usuario, /usb ni /tmp.\n"); }
        for (int i = 0; i < g_nlib; i++) { put(out, max, &p, "  "); put(out, max, &p, g_lib[i].ruta); put(out, max, &p, "\n"); }
        put(out, max, &p, "Consolas: Mega Drive, Master System, Game Gear, NES, Super Nintendo, Atari 2600 y Neo Geo.\nUso: megadrive <rom> | megadrive ventana | megadrive pausa | megadrive medir | megadrive inspector | megadrive guarda [n] | megadrive carga [n] | megadrive para | megadrive nucleo on|off | megadrive consola reset|select|dif1|dif2|color|paddles | megadrive ficha [juego] | megadrive caratulas [descarga]\nJuegoteca: megadrive juegoteca [consola|favoritos|recientes|tengo] | megadrive busca <texto> | megadrive nota <juego> <1-10> | megadrive favorito <juego> | megadrive estado <juego> <estado> | megadrive apunta <juego>: <texto>\nDeconstructor (Game Boy, Color, GBA, Mega Drive, NES, Master System, Game Gear, Super Nintendo, PC Engine, Atari 2600, Atari 7800, SG-1000, MSX, ColecoVision, Neo Geo, WonderSwan, Lynx, 32X, Commodore 64, Amstrad CPC y Neo Geo Pocket): megadrive deconstruye <juego> | megadrive reconstruye [juego] | megadrive deconstructor\n");   /* SOMA_731 */
        return 1;
    }
    if (palabra(args, "completa")) {                                    /* SOMA_931_CONSOLAS_COMPLETA */
        if (!md_app_en_juego()) { put(out, max, &p, "No hay ning\303\272n juego en marcha."); return (int)p; }
        md_app_pide_completa(); put(out, max, &p, "megadrive: pantalla completa (Esc o F11 para salir)"); return (int)p;
    }
    if (palabra(args, "medir")) {                                       /* SOMA_759_BANCO_SNES: la primera vez empieza, la segunda informa */
        if (!g_med.activa) {
            g_med_pide = 1;
            put(out, max, &p, "Midiendo. Juega al menos 30 segundos con la ventana de Consolas delante (sin pausa) y vuelve a escribir "
                              "megadrive medir: dir\303\251 cada cu\303\241nto llega un cuadro a la pantalla, lo que tarda cada parte y "
                              "c\303\263mo va el sonido. Para comparar, mide una vez con sonido y otra sin \303\251l, y con y sin modo de imagen.");
            return 1;
        }
        static struct emu_med m;                                         /* una copia: el hilo de la partida sigue escribiendo */
        m = g_med; g_med.activa = 0;
        m.titulo[0] = m.sistema[0] = m.filtro_txt[0] = 0;
        cat(m.titulo, g_titulo, sizeof m.titulo); cat(m.sistema, S ? S->nombre : "", sizeof m.sistema); cat(m.filtro_txt, ef_nombre(g_filtro), sizeof m.filtro_txt);
        m.filtro = g_filtro; m.dest_w = g_filtro ? g_dest_w : 0; m.dest_h = g_filtro ? g_dest_h : 0;
        m.sis_w = g_jugando ? g_fw : 0; m.sis_h = g_jugando ? g_fh : 0;   /* SOMA_795_RITMO: antes r[0] y r[1], que la memoria del cartucho pisa ("2048x0") */
        { struct fb_info fi;   /* SOMA_903_MEDIR_VOLCADO */ fb_get_info(&fi); em_pantalla(&m, (int)fb_hw_width(), (int)fb_hw_height(), (int)fi.w, (int)fi.h); }
        { struct barrido_medida bm; (void)fb_medida_lee(&bm); em_barrido(&m, &bm); }
        uint32_t n = em_informe(&m, out, max);
        if (n && vfs_write("/usuario/medida_consolas.txt", out, n) == (int)n)
            { p = n; put(out, max, &p, "(Guardado tambi\303\251n en /usuario/medida_consolas.txt)\n"); }
        return 1;
    }
    if (palabra(args, "inspector")) {                                   /* SOMA_1401_NEOGEO_INSPECTOR: como medir: la primera vez empieza, la segunda informa */
        if (!g_jugando || S != &EMU_NG) { g_insp = 0; put(out, max, &p, "El inspector mide juegos de Neo Geo (.neo o .zip): abre uno y vuelve a escribir megadrive inspector.\n"); return 1; }
        if (!g_insp) {
            memset(&g_insp_m, 0, sizeof g_insp_m); g_insp = 1;
            put(out, max, &p, "Midiendo. Juega la parte que quieras comprobar y vuelve a escribir megadrive inspector: dir\303\251 cu\303\241ntos sprites "
                              "pide cada l\303\255nea, cu\303\241nto trabaja el procesador y si algo no ir\303\255a igual en la consola.\n");
            return 1;
        }
        static struct ng_medida m; m = g_insp_m; g_insp = !m.cuadros;   /* una copia: el hilo de la partida sigue; sin nada medido (en pausa), se sigue midiendo */
        p = ng_informe(&m, out, max);
        if (m.cuadros && vfs_write("/usuario/inspector_neogeo.txt", out, p) == (int)p) put(out, max, &p, "(Guardado tambi\303\251n en /usuario/inspector_neogeo.txt)\n");
        return 1;
    }
    if ((r = palabra(args, "pide"))) {                                   /* SOMA_726_JUGADOR: megadrive pide quiero jugar al sonic */
        if (!md_app_jugador_agente(r, out, max)) put(out, max, &p, "Eso no es de juegos (prueba: megadrive pide quiero jugar al Sonic de Mega Drive).");
        p = sl(out); put(out, max, &p, "\n");
        return 1;
    }
    if ((r = palabra(args, "crea"))) {                                   /* SOMA_723_CREADOR_MD */
        if (palabra(r, "ayuda")) { put(out, max, &p, MDPY_REFERENCIA); return 1; }
        char ruta[200];
        if (*r && (r[0] == '/' )) cpy(ruta, r, sizeof ruta);
        else if (juego_nuevo(*r ? r : 0, ruta, sizeof ruta)) { { put(out, max, &p, "No se pudo crear el juego en "); put(out, max, &p, roms_dir()); put(out, max, &p, "/megadrive.\n"); } return 1; }
        abre_programador(ruta);
        put(out, max, &p, "Juego en "); put(out, max, &p, ruta);
        put(out, max, &p, " (abierto en el Programador): pide a la IA el juego que quieras o editalo a mano; para probarlo, Ejecutar (o megadrive ");
        put(out, max, &p, ruta); put(out, max, &p, ").\nEl lenguaje: megadrive crea ayuda\n");
        return 1;
    }
    if ((r = palabra(args, "comprueba"))) {                              /* SOMA_723: compila sin jugar */
        uint32_t n = 0; char *src = vfs_read_alloc(r, &n);
        if (!src) { put(out, max, &p, "No puedo leer ese archivo.\n"); return 1; }
        char o[400]; int k2 = md_py_comprueba(src, n, o, sizeof o); kfree(src);
        put(out, max, &p, k2 == 0 ? "El juego compila: listo para jugar.\n" : o);
        return 1;
    }
    if ((r = palabra(args, "libres"))) {                                 /* SOMA_721_DESCARGAS: los juegos libres, y bajar uno */
        const char *b = palabra(r, "baja");
        if (b && *b) {
            char nb[100], nt[100]; jt_normaliza(b, nb, sizeof nb);
            for (int i = 0; i < jt_n(); i++) { const struct jt_juego *j = jt_juego(i); if (j->libre < 0) continue;
                jt_normaliza(j->titulo, nt, sizeof nt);
                if (!iguales(nt, nb)) continue;
                if (rd_pide(j->consola, i, j->libre, jt_libre(j->libre)->url, j->titulo)) {
                    put(out, max, &p, "Descargando "); put(out, max, &p, j->titulo); put(out, max, &p, " (se guarda en "); char d[120]; roms_carpeta(j->consola, d, sizeof d); put(out, max, &p, d); put(out, max, &p, ").\n");
                } else put(out, max, &p, "Ya hay una descarga en marcha.\n");
                return 1; }
            put(out, max, &p, "No hay ning\303\272n juego libre con ese t\303\255tulo. Mira la lista con: megadrive libres\n"); return 1;
        }
        put(out, max, &p, "Juegos libres (homebrew con licencia que permite compartirlos, de Homebrew Hub; se comprueban con SHA-256):\n");
        for (int i = 0; i < jt_n(); i++) { const struct jt_juego *j = jt_juego(i); if (j->libre < 0) continue;
            char m[220]; m[0] = 0; cat(m, "  ", sizeof m); cat(m, j->titulo, sizeof m); cat(m, "  (", sizeof m); cat(m, jt_consola(j->consola)->nombre, sizeof m);
            cat(m, ", ", sizeof m); cat(m, jt_libre(j->libre)->licencia, sizeof m); cat(m, ")\n", sizeof m); put(out, max, &p, m); }
        put(out, max, &p, "Uso: megadrive libres baja <t\303\255tulo>\n");
        return 1;
    }
    if ((r = palabra(args, "roms"))) {                                   /* SOMA_720_CARPETA_ROMS */
        lib_asegura();   /* SOMA_737: la lista, sin buscar */
        roms_prepara();
        if (palabra(r, "ordena") || palabra(r, "ordenar")) {
            int mal = 0, n = roms_ordena(&mal); char m[120]; m[0] = 0;
            num(m, sizeof m, n); cat(m, " ROM llevadas a la carpeta de su consola", sizeof m);
            if (mal) { cat(m, "; ", sizeof m); num(m, sizeof m, mal); cat(m, " no se pudieron mover", sizeof m); }
            cat(m, ".\n", sizeof m); put(out, max, &p, m); return 1;
        }
        if (palabra(r, "busca") || palabra(r, "buscar") || palabra(r, "nuevas")) {   /* SOMA_737_LISTA_ROMS: la unica forma de buscar, a peticion */
            int antes = g_nlib; lib_busca_ya();
            char m[160]; m[0] = 0; num(m, sizeof m, g_nlib); cat(m, g_nlib == 1 ? " juego en tu lista" : " juegos en tu lista", sizeof m);
            if (g_nlib != antes) { cat(m, " (antes ", sizeof m); num(m, sizeof m, antes); cat(m, ")", sizeof m); }
            cat(m, ". Guardada en " LISTA_ROMS_TXT ": al abrir Consolas ya no se busca.\n", sizeof m); put(out, max, &p, m); return 1;
        }
        if (palabra(r, "abre") || palabra(r, "abrir")) { abre_archivos(roms_dir()); put(out, max, &p, "Abierta "); put(out, max, &p, roms_dir()); put(out, max, &p, " en Archivos.\n"); return 1; }
        put(out, max, &p, "Tus ROM van en "); put(out, max, &p, roms_dir()); put(out, max, &p, ", una carpeta por consola:\n");
        for (int c = 0; c < JT_N; c++) {
            char d[120]; roms_carpeta(c, d, sizeof d);
            int n = 0; for (int i = 0; i < g_nlib; i++) if (g_lib[i].jt == c && empieza_por(g_lib[i].ruta, d) && g_lib[i].ruta[sl(d)] == '/') n++;
            char m[200]; m[0] = 0; cat(m, "  ", sizeof m); cat(m, d, sizeof m); cat(m, "  (", sizeof m); cat(m, jt_consola(c)->nombre, sizeof m);
            if (n) { cat(m, ", ", sizeof m); num(m, sizeof m, n); cat(m, n == 1 ? " juego" : " juegos", sizeof m); }
            cat(m, ")\n", sizeof m); put(out, max, &p, m);
        }
        put(out, max, &p, "  "); put(out, max, &p, roms_dir()); put(out, max, &p, "/bios  (las BIOS)\nUso: megadrive roms [abre | ordena | busca]   (ordena: lleva las de /usuario/Descargas a la de su consola; busca: busca ROM nuevas en tus carpetas y pendrives y guarda la lista)\n");
        return 1;
    }
    if (jt_ordenes(args, out + p, max - p)) return 1;                    /* SOMA_701_JUEGOTECA_ORDENES */
    if (dc_ordenes(args, out, max, &p)) return 1;                        /* SOMA_731_DECONSTRUCTOR */
    if ((r = palabra(args, "caratulas")) || (r = palabra(args, "car\303\241tulas"))) {   /* SOMA_698_CARATULAS */
        char m[200];
        if (palabra(r, "para")) { jtc_descarga_cancela(); g_jc_aviso = 0; put(out, max, &p, "Descarga de car\303\241tulas parada.\n"); return 1; }
        if (palabra(r, "rehace")) {                                     /* SOMA_760_CARATULAS_YA */
            jtc_album_vacia(); jc_despierta(); ++g_ver;
            put(out, max, &p, "El \303\241lbum de car\303\241tulas empieza de cero: se vuelven a preparar desde las im\303\241genes (\303\272til si cambiaste car\303\241tulas por fuera de SOMA con el mismo nombre).\n");
            return 1;
        }
        const char *d = palabra(r, "descarga");
        if (d) {
            lib_asegura();   /* SOMA_737: la lista, sin buscar */
            int c = -1, todo = 0;
            { const char *t2 = palabra(d, "todo"); if (t2) { todo = 1; d = t2; } }   /* SOMA_714: sin "todo", solo las de tus juegos y las fichas escritas */
            if (*d) { char k[80]; k[0] = 0; cat(k, "/", sizeof k); cat(k, d, sizeof k); cat(k, "/x", sizeof k); c = jt_consola_por_carpeta(k);
                      if (c < 0) { put(out, max, &p, "No conozco esa consola (md, sms, gg, nes, snes, a26, ng).\n"); return 1; } }
            int n = 0;
            for (int i = 0; i < jt_n(); i++) {                          /* las de la enciclopedia */
                const struct jt_juego *j = jt_juego(i); if (c >= 0 && j->consola != c) continue;
                const char *rom = ""; for (int k = 0; k < g_nlib; k++) if (g_lib[k].cat == i) { rom = g_lib[k].ruta; break; }
                if (!todo && !j->sinopsis[0] && !rom[0]) continue;
                if (jtc_busca(j->consola, i, rom) < 0) n += jtc_descarga_pide(j->consola, i, rom, j->titulo);
            }
            for (int k = 0; k < g_nlib; k++) {                          /* y tus ROM de fuera de ella */
                if (g_lib[k].cat >= 0 || g_lib[k].jt < 0 || (c >= 0 && g_lib[k].jt != c)) continue;
                if (jtc_busca(g_lib[k].jt, -1, g_lib[k].ruta) < 0) n += jtc_descarga_pide(g_lib[k].jt, -1, g_lib[k].ruta, g_lib[k].nombre);
            }
            if (n) g_jc_aviso = 1;
            jc_despierta();
            m[0] = 0; cat(m, "Buscando ", sizeof m); num(m, sizeof m, n); cat(m, n == 1 ? " car\303\241tula" : " car\303\241tulas", sizeof m);
            cat(m, " en libretro-thumbnails (se guardan en ", sizeof m); cat(m, roms_dir(), sizeof m); cat(m, "/caratulas). Mira el avance con: megadrive caratulas\n", sizeof m);
            put(out, max, &p, m); return 1;
        }
        lib_asegura();   /* SOMA_737: la lista, sin buscar */
        int h, tt, b; jtc_descarga_estado(&h, &tt, &b);
        m[0] = 0; cat(m, "Car\303\241tulas encontradas en tus carpetas: ", sizeof m); num(m, sizeof m, jtc_n()); cat(m, ".\n", sizeof m); put(out, max, &p, m);
        if (jtc_album_n()) { m[0] = 0; cat(m, "Preparadas en el \303\241lbum (se pintan al momento): ", sizeof m); num(m, sizeof m, jtc_album_n()); cat(m, ".\n", sizeof m); put(out, max, &p, m); }   /* SOMA_760 */
        if (tt) { m[0] = 0; cat(m, h < tt ? "Descargando: " : "\303\232ltima descarga: ", sizeof m); num(m, sizeof m, h); cat(m, " de ", sizeof m); num(m, sizeof m, tt); cat(m, " (", sizeof m); num(m, sizeof m, b); cat(m, " encontradas).\n", sizeof m); put(out, max, &p, m); }
        put(out, max, &p, "Ponlas en una carpeta caratulas junto a tus ROM (o al lado de cada ROM con su mismo nombre).\nUso: megadrive caratulas [descarga [todo] [consola] | para | rehace]  (todo: tambi\303\251n las de los juegos que no tienes)\n");
        return 1;
    }
    if ((r = palabra(args, "ficha"))) {                      /* SOMA_696_JUEGOTECA: la ficha del juego (el que se juega o el que se diga) */
        jt_carga();
        int c = S ? jt_consola_por_nombre(S->nombre) : -1, i = *r ? jt_busca(-1, r) : g_jt_juego;
        const char *clave = g_jt_clave; char k[JT_CLAVE_MAX];
        if (*r && i >= 0) { jt_clave(jt_juego(i)->consola, jt_juego(i)->titulo, k, sizeof k); clave = k; c = jt_juego(i)->consola; }
        if (i < 0 && !(!*r && g_jugando)) { put(out, max, &p, "Ese juego no est\303\241 en la enciclopedia de la Juegoteca.\n"); return 1; }
        char t[200];
        if (i >= 0) {
            const struct jt_juego *j = jt_juego(i);
            t[0] = 0; cat(t, j->titulo, sizeof t); cat(t, " (", sizeof t); cat(t, jt_consola(j->consola)->nombre, sizeof t); cat(t, ", ", sizeof t); num(t, sizeof t, j->anio); cat(t, ")\n", sizeof t); put(out, max, &p, t);
            t[0] = 0; cat(t, j->desarrolla, sizeof t); cat(t, " / ", sizeof t); cat(t, j->edita, sizeof t); cat(t, "  \302\267  ", sizeof t); cat(t, j->genero, sizeof t); cat(t, "  \302\267  ", sizeof t); cat(t, j->jugadores, sizeof t); cat(t, " jugador(es)\n", sizeof t); put(out, max, &p, t);
            if (j->sinopsis[0]) put(out, max, &p, j->sinopsis);          /* SOMA_730_SINOPSIS: o el resumen del catalogo */
            else { char rs[600]; jt_resumen(j, rs, sizeof rs); put(out, max, &p, rs); put(out, max, &p, " (resumen del cat\303\241logo)"); }
            put(out, max, &p, "\n");
        } else { put(out, max, &p, g_titulo); put(out, max, &p, ": no est\303\241 en la enciclopedia (se guarda igual en tu colecci\303\263n).\n"); }
        const struct jt_mio *m = jt_mio(clave, 0);
        t[0] = 0; cat(t, "Tu colecci\303\263n: ", sizeof t);
        if (!m) cat(t, "sin jugar", sizeof t);
        else { cat(t, jt_estado_nombre(m->estado), sizeof t); cat(t, ", ", sizeof t); num(t, sizeof t, m->minutos); cat(t, " min", sizeof t);
               if (m->nota != JT_SIN_NOTA) { cat(t, ", nota ", sizeof t); num(t, sizeof t, m->nota); }
               if (m->fav) cat(t, ", favorito", sizeof t); }
        cat(t, "\n", sizeof t); put(out, max, &p, t);
        (void)c;
        return 1;
    }
    if ((r = palabra(args, "neogeo"))) {                                 /* SOMA_724_BARRAS_NEOGEO: megadrive neogeo [auto|aes|mvs] */
        conf_carga();                                                   /* SOMA_913_CONF_GUARDA: sin la ventana abierta, no pisar lo guardado */
        if (py_ordenes(r, out, max, &p)) return 1;                      /* SOMA_1408_NEOGEO_PROYECTO */
        if (palabra(r, "auto")) ng_modo_pon(0); else if (palabra(r, "aes")) ng_modo_pon(1); else if (palabra(r, "mvs")) ng_modo_pon(2);
        else if (palabra(r, "bios")) {                                  /* SOMA_1402_NEOGEO_BIOS */
            const char *q = palabra(r, "bios");
            if (palabra(q, "soma")) g_ng_soma = 1; else if (palabra(q, "mia") || palabra(q, "m\303\255a")) g_ng_soma = 0;
            else { put(out, max, &p, "Uso: megadrive neogeo bios soma|mia   (soma: la que trae SOMA, siempre; mia: la tuya y, si no tienes, la de SOMA)\n"); return 1; }
            conf_guarda();
        }
        else if (palabra(r, "cartucho")) {                              /* SOMA_1406_NEOGEO_CHIPS */
            const char *q = palabra(r, "cartucho");
            if (palabra(q, "1")) g_ng_cart2 = 0; else if (palabra(q, "2")) g_ng_cart2 = 1;
            else { put(out, max, &p, "Uso: megadrive neogeo cartucho 1|2   (Garou y Metal Slug 3 salieron con dos chips distintos: si uno no arranca, prueba el otro)\n"); return 1; }
            conf_guarda();
        }
        else if (*r) { put(out, max, &p, "Uso: megadrive neogeo auto|aes|mvs | megadrive neogeo bios soma|mia | megadrive neogeo cartucho 1|2\nPara crear juegos: megadrive neogeo nuevo <nombre> [plantilla] | juega | monta | exporta | informe | proyectos\n"); return 1; }
        static const char *const T[3] = { "autom\303\241tico (seg\303\272n la BIOS)", "AES (consola)", "MVS (recreativa)" };
        put(out, max, &p, "Neo Geo: "); put(out, max, &p, T[g_ng_modo % 3]);
        put(out, max, &p, g_ng_soma ? ", con la BIOS de SOMA. Cuenta al abrir el juego.\n" : ", con tu BIOS (si no tienes, la de SOMA).\n");
        if (g_ng_cart2) put(out, max, &p, "Garou y Metal Slug 3: el cartucho 2.\n");
        ++g_ver; return 1;
    }
    if ((r = palabra(args, "imagen"))) {                     /* SOMA_695_FILTROS: megadrive imagen [nitida|suave|lineas|crt|lcd|pixel] */
        conf_carga();                                                   /* SOMA_913_CONF_GUARDA */
        static const char *const M[EF_N] = { "nitida", "suave", "lineas", "crt", "lcd", "pixel" };
        int m = -1; for (int i = 0; i < EF_N; i++) if (palabra(r, M[i])) m = i;
        if (m >= 0) { g_filtro = m; conf_guarda(); ++g_ver; }
        else if (*r) { put(out, max, &p, "Uso: megadrive imagen nitida|suave|lineas|crt|lcd|pixel\n"); return 1; }
        put(out, max, &p, "Imagen: "); put(out, max, &p, ef_nombre(g_filtro));
        if (g_filw > 0) { char t[96]; t[0] = 0; cat(t, " (", sizeof t); num(t, sizeof t, g_filw); cat(t, "x", sizeof t); num(t, sizeof t, g_filh); cat(t, g_fil_partes == 2 ? ", filtrada en el proceso de la consola, en dos n\303\272cleos)" : ", filtrada en el proceso de la consola)", sizeof t); put(out, max, &p, t); }   /* SOMA_797_CRT */
        put(out, max, &p, "\n");
        return 1;
    }
    if ((r = palabra(args, "consola"))) {                    /* SOMA_691_ATARI_MANDOS: los interruptores de la consola */
        if (!g_jugando || !(g_interr & EI_HAY)) { put(out, max, &p, "Esta consola no tiene interruptores (los tiene el Atari 2600).\n"); return 1; }
        int a = palabra(r, "reset") ? A_IRESET : palabra(r, "select") ? A_ISELECT : palabra(r, "dif1") ? A_IDIF1 : palabra(r, "dif2") ? A_IDIF2
              : palabra(r, "color") ? A_IBN : palabra(r, "paddles") ? A_IPADDLES : 0;
        if (!a) { put(out, max, &p, "Uso: megadrive consola reset|select|dif1|dif2|color|paddles\n"); return 1; }
        accion(a);
        for (int i = 0; i < 50 && (g_pulso_tog || g_pulso_reset > 0 || g_pulso_select > 0); i++) thread_sleep(10);
        thread_sleep(60);
        put(out, max, &p, g_msg[0] ? g_msg : "Hecho."); put(out, max, &p, "\n");
        return 1;
    }
    if (palabra(args, "mandos")) {                           /* SOMA_382_MANDOS: los mandos USB y lo que pulsan */
        mandos_carga();
        if (!mandos_cuantos()) { put(out, max, &p, "No hay ning\303\272n mando USB conectado.\n"); return 1; }
        for (int k = 0; k < MANDOS_MAX; k++) {
            const struct mando *m = mandos_get(k); if (!m) continue;
            struct mando_perfil *pf = mandos_perfil(k);
            char t[160]; t[0] = 0;
            cat(t, mandos_jugador(0) == k ? "Jugador 1: " : mandos_jugador(1) == k ? "Jugador 2: " : "Sin jugador: ", sizeof t); cat(t, m->nombre, sizeof t);
            cat(t, " | ", sizeof t); cat(t, mandos_nombre_tipo(m->tipo), sizeof t); cat(t, " | informes ", sizeof t); num(t, sizeof t, m->informes);
            cat(t, " | botones ", sizeof t); num(t, sizeof t, m->d.botones); cat(t, m->d.hat ? ", con cruceta" : ", sin cruceta", sizeof t); cat(t, "\n", sizeof t); put(out, max, &p, t);
            t[0] = 0; cat(t, "  pulsado ahora:", sizeof t); int hay = 0;
            for (int f = 0; f < MF_N; f++) if (mandos_funciones(m, pf) >> f & 1u) { cat(t, " ", sizeof t); cat(t, MF_NOMBRE[f], sizeof t); hay = 1; }
            if (!hay) cat(t, " nada", sizeof t);
            cat(t, "\n", sizeof t); put(out, max, &p, t);
        }
        return 1;
    }
    if ((r = palabra(args, "recorrido"))) {                  /* SOMA_907_DECO_RECORRIDO: megadrive recorrido on|off */
        conf_carga();                                                   /* SOMA_913_CONF_GUARDA */
        if (r[0] == 'o' && r[1] == 'f') g_rec_on = 0; else if (r[0] == 'o' && r[1] == 'n') g_rec_on = 1;
        if (r[0] == 'o' && (r[1] == 'f' || r[1] == 'n')) conf_guarda();
        put(out, max, &p, g_rec_on ? "Mientras juegas a la Mega Drive, Consolas guarda una partida cada 45 segundos de juego (las 32 \303\272ltimas, junto a las tuyas). El Deconstructor las usa para ver las fases a las que llegaste (megadrive recorrido off: no se guardan).\n"
                                   : "No se guardan partidas por el camino (megadrive recorrido on: una cada 45 segundos de juego, para el Deconstructor).\n");
        put(out, max, &p, "Se guardan las de los 3 \303\272ltimos juegos (las de los dem\303\241s se borran solas; las tuyas, nunca).\n");   /* SOMA_915_RECORRIDO_TOPE */
        if (g_rec_borradas || g_rec_omitidas) { char nb[160]; nb[0] = 0; cat(nb, "En esta sesi\303\263n: ", sizeof nb); num(nb, sizeof nb, (int)g_rec_borradas); cat(nb, " borradas de otros juegos", sizeof nb);
            if (g_rec_omitidas) { cat(nb, ", ", sizeof nb); num(nb, sizeof nb, (int)g_rec_omitidas); cat(nb, " sin guardar (memoria de archivos llena)", sizeof nb); }
            cat(nb, ".\n", sizeof nb); put(out, max, &p, nb); }
        if (g_rec_hechas) { put(out, max, &p, "Guardadas en esta sesi\303\263n: "); char nb[12]; nb[0] = 0; num(nb, sizeof nb, (int)g_rec_hechas); put(out, max, &p, nb); put(out, max, &p, ".\n"); }
        return 1;
    }
    if ((r = palabra(args, "atar"))) {                       /* SOMA_905_ATAR_RETRAZADO: megadrive atar on|off */
        conf_carga();                                                   /* SOMA_913_CONF_GUARDA */
        if (r[0] == 'o' && r[1] == 'f') g_atar = 0; else if (r[0] == 'o' && r[1] == 'n') g_atar = 1;
        if (r[0] == 'o' && (r[1] == 'f' || r[1] == 'n')) conf_guarda();
        put(out, max, &p, g_atar ? "Un cuadro de la consola por cada retrazado de la pantalla, cuando se puede leer el barrido y la consola va casi a la misma frecuencia (megadrive atar off: por su reloj, como antes).\n"
                                 : "Las consolas van por su reloj, como antes (megadrive atar on: un cuadro por retrazado de la pantalla).\n");
        put(out, max, &p, g_atado ? "Ahora: atada al retrazado.\n" : "Ahora: por su reloj.\n");
        return 1;
    }
    if ((r = palabra(args, "nucleo"))) {                     /* SOMA_449_CONSOLAS: megadrive nucleo on|off */
        if (r[0] == 'o' && r[1] == 'f') g_multinucleo = 0; else if (r[0] == 'o' && r[1] == 'n') g_multinucleo = 1;
        put(out, max, &p, g_multinucleo ? "Las consolas emulan en un n\303\272cleo propio cuando lo hay (megadrive nucleo off: en el 0, como antes).\n"
                                        : "Las consolas emulan en el n\303\272cleo 0, como antes (megadrive nucleo on: en uno propio).\n");
        return 1;
    }
    if ((r = palabra(args, "parcial"))) {                    /* SOMA_802_JUEGOTECA_PARCIAL: megadrive parcial [on|off|comprueba|reinicia] */
        if (r[0] == 'o' && r[1] == 'n') g_pp_on = 1;
        else if (r[0] == 'o' && r[1] == 'f') g_pp_on = 0;
        else if (palabra(r, "comprueba")) g_pp_comprueba = 1;
        else if (palabra(r, "reinicia")) { g_pp_ent = g_pp_n = g_pp_mov = g_pp_nada = g_pp_vuelve = g_pp_cmp = g_pp_dif = g_pp_cmp_mal = 0; g_pp_px = g_pp_px_ent = g_pp_us = g_pp_us_ent = 0; g_pp_pasadas = 0; }
        pp_informe(out, max, &p);
        return 1;
    }
#ifdef EMU_REMOTO
    if (palabra(args, "mata")) {                             /* SOMA_577: pruebas: como si una ROM rompiera el emulador (para su proceso) */
        if (g_ridx < 0) { put(out, max, &p, "No hay ninguna consola en marcha.\n"); return 1; }
        usermode_stop(g_ridx);
        for (int i = 0; i < 100 && g_ridx >= 0; i++) thread_sleep(10);
        put(out, max, &p, g_msg[0] ? g_msg : "Parada."); put(out, max, &p, "\n");
        return 1;
    }
#endif
    if (palabra(args, "ventana") || palabra(args, "abre") || palabra(args, "abrir")) { gui_open_megadrive(0); put(out, max, &p, "Consolas abierta.\n"); return 1; }
    if (palabra(args, "pausa")) { if (!g_jugando) { put(out, max, &p, "No hay ning\303\272n juego en marcha.\n"); return 1; } g_pausa = !g_pausa; ++g_ver; put(out, max, &p, g_pausa ? "En pausa.\n" : "Sigue.\n"); return 1; }
    if (palabra(args, "para")) { g_orden = O_PARA; ++g_ver; put(out, max, &p, "Juego parado (la memoria del cartucho queda guardada).\n"); return 1; }
    if ((r = palabra(args, "guarda")) || (r = palabra(args, "carga"))) {
        if (!g_jugando) { put(out, max, &p, "No hay ning\303\272n juego en marcha.\n"); return 1; }
        int n = (*r >= '0' && *r <= '9') ? *r - '0' : g_ranura;
        g_orden_arg = n; g_orden = palabra(args, "guarda") ? O_GUARDA : O_CARGA_EST;
        for (int i = 0; i < 200 && (g_orden || g_ocupado); i++) thread_sleep(10);   /* SOMA_577: hasta que acabe (no solo empiece) */
        put(out, max, &p, g_msg[0] ? g_msg : "Hecho."); put(out, max, &p, "\n");
        return 1;
    }
#if defined(__x86_64__) && !defined(WEB_HOST_TEST)
    if (palabra(args, "qemu")) {                             /* pruebas: la ROM que da QEMU con -fw_cfg name=opt/soma/rom,file=... */
        extern uint32_t fwcfg_read_file(const char *name, char *out, uint32_t max);
        char *b = (char *)kmalloc(MD_ROM_MAX); if (!b) { put(out, max, &p, "Sin memoria.\n"); return 1; }
        uint32_t k = fwcfg_read_file("opt/soma/rom", b, MD_ROM_MAX);
        const char *q = palabra(args, "qemu"); char dst[40]; cpy(dst, "/tmp/qemu.", sizeof dst); { char ex[12]; uint32_t k = 0; while (k + 1 < sizeof ex && ((q[k] >= 'a' && q[k] <= 'z') || (q[k] >= '0' && q[k] <= '9'))) { ex[k] = q[k]; k++; } ex[k] = 0; cat(dst, k ? ex : "md", sizeof dst); }   /* SOMA_703: cualquier extension */   /* SOMA_378: megadrive qemu sms|gg (SOMA_379: |nes; SOMA_690: |a26; SOMA_694: |zip) */
        if (!k || vfs_write(dst, b, k) < 0) { kfree(b); put(out, max, &p, "QEMU no trae opt/soma/rom.\n"); return 1; }
        k = fwcfg_read_file("opt/soma/bios", b, EMU_PIEZA_MAX_K);       /* SOMA_692_NEOGEO: la BIOS de prueba, junto a la ROM */
        if (k) (void)vfs_write("/tmp/bios.rom", b, k);
        k = fwcfg_read_file("opt/soma/caratula", b, EMU_PIEZA_MAX_K);   /* SOMA_698_CARATULAS: una caratula de prueba, al lado de la ROM */
        if (k) (void)vfs_write("/tmp/qemu.png", b, k);
        kfree(b); gui_open_megadrive(dst); put(out, max, &p, "ROM de QEMU en "); put(out, max, &p, dst); put(out, max, &p, ": jugando.\n"); return 1;
    }
#endif
    /* una ruta */
    char ruta[220]; uint32_t k = 0; while (args[k] && k + 1 < sizeof ruta) { ruta[k] = args[k]; k++; } ruta[k] = 0;
    while (k && ruta[k - 1] == ' ') ruta[--k] = 0;
    if (!emu_es_rom(ruta)) {
        /* un nombre de la biblioteca */
        lib_asegura();   /* SOMA_737: la lista, sin buscar */
        for (int i = 0; i < g_nlib; i++) { char a[80]; cpy(a, g_lib[i].nombre, sizeof a); int ok = 1; for (uint32_t j = 0; ruta[j] && ok; j++) if (baja(a[j]) != baja(ruta[j])) ok = 0; if (ok) { cpy(ruta, g_lib[i].ruta, sizeof ruta); break; } }
    }
    if (!emu_es_rom(ruta)) {                                             /* SOMA_701: o su titulo en la enciclopedia ("megadrive super metroid") */
        int c, ci, li; char clave[JT_CLAVE_MAX], ti[96];
        if (jto_resuelve(ruta, &c, &ci, &li, clave, ti, sizeof ti)) {
            if (li >= 0) cpy(ruta, g_lib[li].ruta, sizeof ruta);
            else { put(out, max, &p, ti); put(out, max, &p, ": est\303\241 en la Juegoteca, pero no tienes su ROM. Mira su ficha con: megadrive ficha "); put(out, max, &p, ti); put(out, max, &p, "\n"); return 1; }
        }
    }
    if (!emu_es_rom(ruta)) { put(out, max, &p, "No encuentro esa ROM. Uso: megadrive /modelos/roms/juego.md (o cualquier ROM de las consolas)\n"); return 1; }
    gui_open_megadrive(ruta);
    put(out, max, &p, "Abriendo "); put(out, max, &p, ruta); put(out, max, &p, " en Consolas.\n");
    return 1;
}

/* SOMA_910_TACTIL_DESLIZA: arrastrar un dedo desplaza la biblioteca, las fichas y las listas, nunca el juego. 0 = aqui no; si no,
 * los pixeles que mueve una muesca de rueda en (mx, my), para que el contenido vaya pegado al dedo */
int md_app_tactil_px(int32_t mx, int32_t my)
{
    if (g_modo == MO_JUEGO || g_modo == MO_DECO) return 0;
    if (g_modo == MO_BIBLIO && mx < g_lado_x1 && my >= g_lado_y0 && my < g_lado_y1) return 30;
    if (g_modo == MO_BIBLIO) return g_fila_h / 2 > 8 ? g_fila_h / 2 : 40;
    return 40;
}
