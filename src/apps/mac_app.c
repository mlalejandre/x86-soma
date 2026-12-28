/* SOMA_1224_MAC_VENTANA: la ventana de SOMA MAC (ver mac_app.h). Como en SOMA PC (pc_app.c), un hilo («somamac») marca el ritmo y es el unico que habla con la
 * maquina: le pide cada 16 ms lo que ha pasado de tiempo, le da las teclas y los sectores, y recoge la pantalla y el sonido. La ventana pinta lo ultimo recogido y
 * apunta lo que se quiere (g_quiere). */
#include <stddef.h>
#include "mac_app.h"
#include "maq_ficha.h"
#include "maq_foto.h"
#include "mac_aspecto.h"
#include "mac_comparte.h"
#include "mac_hfs.h"
#include "mac_maq.h"
#include "lisa_maq.h"
#include "pc_suelta.h"
#include "../core/mac_abi.h"
#include "fb.h"
#include "mem.h"
#include "idt.h"
#include "fs.h"
#include "thread.h"
#include "clipboard.h"
#include "selector.h"
#include "unidades.h"
#include "emu_ritmo.h"
#ifndef WEB_HOST_TEST
#include "audio_sys.h"
#include "hora.h"
#include "gui.h"
#endif
#if defined(__x86_64__) && !defined(WEB_HOST_TEST)
#define MAC_REMOTO 1
#include "sandbox.h"
#include "usermode.h"
extern const uint8_t _binary_macsvc_elf_start[], _binary_macsvc_elf_end[];
#else
#include "mac_motor.h"
#endif

#define CONF "/etc/somamac.conf"
#define FPRAM (LISA ? "/etc/somamac7.pram" : LCF >= LC_JR ? "/etc/somamac6.pram" : LCF ? "/etc/somamac5.pram" : MAC_PERFILES[g_mod].mono ? "/etc/somamac3.pram" : MAC_PERFILES[g_mod].ii ? "/etc/somamac2.pram" : MAC_PERFILES[g_mod].viejo ? "/etc/somamac4.pram" : "/etc/somamac.pram")      /* cada familia, la suya: no guardan lo mismo */
#define RUTA 256
#define TINTA 0x00000000u
#define SUAVE 0x005C5A52u
#define ROJO  0x00A3261Bu
#define VERDE 0x001F6B3Bu
#define BAR() __asm__ volatile ("" ::: "memory")
void teclas_f_emula(uint8_t *k);                 /* backlight.c */
int  gui_mac_delante(void);                       /* gui.c: las teclas son para esta ventana */
void gui_despierta(void);
int  keyboard_last_mods(void);                    /* console.c: 1 Control, 2 Mayus, 4 tecla especial */
static void cpy(char *d, const char *s, uint32_t cap) { uint32_t i = 0; for (; s && s[i] && i + 1 < cap; i++) d[i] = s[i]; d[i] = 0; }
static void cat(char *d, const char *s, uint32_t cap) { uint32_t n = 0; while (n < cap && d[n]) n++; for (; *s && n + 1 < cap; s++) d[n++] = *s; if (n < cap) d[n] = 0; }
static void num(char *d, uint32_t v, uint32_t cap) { char b[12]; int i = 11; b[i] = 0; do b[--i] = (char)('0' + v % 10); while (v /= 10); cat(d, b + i, cap); }
static int empieza(const char *s, const char *p) { while (*p) if (*s++ != *p++) return 0; return 1; }
static int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }
static uint32_t g32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

/* ---------------------------------------------------------------- lo que hay elegido */
#define N_MOD ((int)MACP_N)
static const char *const MOD_C[MACP_N] = { "plus", "se", "classic", "iicx", "128k", "512k", "ii", "iix", "se30", "iici", "apple1", "apple2", "lc", "lcii", "classicii", "colorclassic", "lciii", "iivx", "lc475", "centris650", "quadra650", "performa580", "performa630", "lisa" };      /* como en las fichas */
static const char *const MOD_A[MACP_N] = { "1986  68000  4 MB", "1987  68000  4 MB", "1990  68000  4 MB", "1989  68030  color", "1984  68000  128 KB", "1984  68000  512 KB", "1987  68020  color", "1988  68030  color", "1989  68030  8 MB", "1989  68030  color", "1976  6502  32 KB", "1977  6502  64 KB  color", "1990  68020  color", "1992  68030  color", "1991  68030  8 MB", "1993  68030  color", "1993  68030  color", "1992  68030  color", "1993  68LC040  color", "1993  68040  color", "1993  68040  color", "1995  68LC040  color", "1994  68LC040  color", "1983  68000  2 MB" };
static const uint8_t MOD_O[MACP_N] = { MACP_AP1, MACP_AP2, MACP_LISA, MACP_128, MACP_512, MACP_PLUS, MACP_SE, MACP_II, MACP_IIX, MACP_SE30, MACP_IICX, MACP_IICI, MACP_CLASSIC, MACP_LC, MACP_CLASSIC2, MACP_LC2, MACP_IIVX, MACP_COLOR, MACP_LC3, MACP_C650, MACP_LC475, MACP_Q650, MACP_P630, MACP_P580 };      /* SOMA_1241_MAC_MAS: en la ventana, por fecha */
static const uint8_t MOD_D[MACP_N] = { 0, 1, 2, 3, 0, 0, 4, 4, 1, 3, 5, 6, 7, 7, 2, 8, 7, 4, 7, 4, 4, 8, 3, 9 };        /* que dibujo le toca (maa_compacto) */
#define VIEJO (MAC_PERFILES[g_mod].viejo)        /* el 128K y el 512K: solo disquetes, y de 400 KB */
#define g_pant g_pan[AP ? 1 : LCF >= LC_JR ? 3 : LCF ? 2 : 0]       /* el monitor: los de los Mac II, los del Apple II, los de la familia LC y los del 68040, aparte */
#define LCF (MAC_PERFILES[g_mod].lc)             /* SOMA_1244_MAC_LC: que chip lleva, si es de esa familia */
#define N_PANT (LCF && LCF < LC_SONORA ? 2 : 3)
#define LISA (MAC_PERFILES[g_mod].ap == 3)       /* SOMA_1251_LISA: por fuera es como un Mac, con una disquetera de 400 KB y un disco ProFile */
#define AP (MAC_PERFILES[g_mod].ap % 3)          /* SOMA_1243_APPLE_1_Y_II: 1, el Apple 1, sin discos; 2, el Apple II, con sus disquetes de 140 KB */
static const uint8_t VEL[4] = { 1, 2, 4, 8 };
struct disco_mac { char ruta[RUTA]; uint32_t sect; uint64_t off; int solo, po, cola; };      /* po: un disquete del Apple II en orden de ProDOS; cola: lo que hay en el ultimo sector, si la imagen no acaba justa (las del Lisa llevan etiquetas) */
static struct disco_mac g_m[4];                  /* SOMA_1229_MAQ_HILOS: los que el Mac tiene puestos; solo los toca su hilo (ver pc_app.c) */
static struct disco_mac g_u[4];                  /* dos disquetes y dos discos duros. En la maquina, 0 a 3; la carpeta compartida es la 5 */
#define U_COMP 5u
static int g_mod = MACP_PLUS, g_vel, g_pan[4]; static volatile int g_ini; static volatile int g_on; static volatile uint32_t g_mitad;       /* g_mitad: cuantas veces se ha bajado la velocidad porque este equipo no da */
static uint32_t g_ver = 1, g_visto; static uint8_t g_pram[256]; static int g_pram_hay;      /* g_pram_hay: es la del Mac que esta encendido (si no llego a encender, no se guarda nada encima) */
static char g_msg[200]; static uint64_t g_msg_t; static int g_msg_malo;
static struct selector g_sel; static int g_sel_u, g_dlg; static int32_t g_mx, g_my;
static const char *no_duro(void) { return LISA ? "El Lisa lleva una disquetera y un disco ProFile, y nada m\303\241s." : AP == 1 ? "El Apple 1 no lleva discos: los programas se teclean." : AP ? "El Apple II va solo con disquetes." : "El 128K y el 512K no conocen los discos duros: van solo con disquetes."; }
enum { Q_APAGA = 1, Q_REINICIA = 2, Q_VEL = 4, Q_DISCO = 8, Q_PON = 128, Q_QUITA = 256, Q_INFORME = 512 };      /* Q_DISCO << u */
/* SOMA_1256_ADELANTO: despues de darle los sectores que pedia, la maquina suele contestar en unas decimas de milisegundo; dormir uno entero cada vez era casi todo lo que
 * tardaban los discos. Unas vueltas cediendo la CPU y, si no llega, a dormir como siempre */
static int g_cerca;
static volatile uint32_t g_quiere; static volatile int g_hilo, g_comp;                                      /* g_comp: la carpeta esta puesta en el Mac */
static void quiere(uint32_t q) { __atomic_fetch_or(&g_quiere, q, __ATOMIC_ACQ_REL); }
static uint32_t *g_img[2]; static volatile int g_cual, g_iw, g_ih;      /* el hilo escribe en la que no se ve y cambia */
static volatile uint64_t g_luz[5];
static void avisa(const char *s, int malo) { cpy(g_msg, s, sizeof g_msg); g_msg_t = timer_get_uptime_ms(); g_msg_malo = malo; g_ver++; gui_despierta(); }
/* SOMA_1257_PAUSA: 1, pedida; 2, ya callada. El ordenador se queda como esta; si se le pide algo (otro disco, reiniciar), se atiende */
static volatile int g_pausa; static void pausa(int si) { g_pausa = si; g_ver++; gui_despierta(); }
/* las ROM que hay en su carpeta */
static struct { char ruta[RUTA]; int hay, bien; } g_rom[MACP_N]; static char g_aux[4][RUTA]; static char g_otras[220]; static int g_raras; static volatile int g_mirando; static uint32_t g_rom_firma;

/* SOMA_1236_DISCO_DE_CADA_UNO: los dos discos duros de cada Mac; los que se ven son los del elegido */
static char g_hd[N_MOD][2][RUTA]; static int igual(const char *a, const char *b); static int disco_mira(int u); static const char *base(const char *r);
static char g_dq[3][2][RUTA];                    /* los disquetes puestos: los de los Mac, los del Apple II y el del Lisa, que no son los mismos */
#define DQ(a) ((a) == 3 ? 2 : (a) / 2)
static void dq_de(int a, int saca) { for (int k = 0; k < 2; k++) { if (saca) { cpy(g_u[k].ruta, a == 1 ? "" : g_dq[DQ(a)][k], RUTA); g_u[k].sect = 0; } else if (a != 1) cpy(g_dq[DQ(a)][k], g_u[k].ruta, RUTA); } }      /* a: 0, un Mac; 1, el Apple 1; 2, el Apple II; 3, el Lisa */
static void hd_pon(void) { for (int k = 0; k < 2; k++) { cpy(g_u[2 + k].ruta, g_hd[g_mod][k], RUTA); g_u[2 + k].sect = 0; } }
static void conf_lee(void)
{
    uint32_t n = 0; char *b = vfs_read_alloc(CONF, &n);
    if (b) {
        for (char *p = b; *p; ) {
            char *f = p; while (*f && *f != '\n') f++;
            char c = *f; *f = 0;
            if ((p[0] == '1' || p[0] == '2') && p[1] == ' ') cpy(g_dq[0][p[0] - '1'], p + 2, RUTA);
            else if (p[0] == 'A' && (p[1] == '1' || p[1] == '2') && p[2] == ' ') cpy(g_dq[1][p[1] - '1'], p + 3, RUTA);
            else if (p[0] == 'L' && p[1] == '1' && p[2] == ' ') cpy(g_dq[2][0], p + 3, RUTA);
            else if ((p[0] == '3' || p[0] == '4') && p[1] == ' ') { for (int i = 0; i < N_MOD; i++) if (!MAC_PERFILES[i].viejo && !MAC_PERFILES[i].ap) cpy(g_hd[i][p[0] - '3'], p + 2, RUTA); }      /* de antes del 1236: los mismos para todos */
            else if (p[0] == 'H' && p[1] >= '0' && p[1] < '0' + N_MOD && (p[2] == '1' || p[2] == '2') && p[3] == ' ') cpy(g_hd[p[1] - '0'][p[2] - '1'], p + 4, RUTA);
            else if (empieza(p, "MAC ")) { int k = 0; for (const char *s = p + 4; *s >= '0' && *s <= '9' && k < 100; s++) k = k * 10 + *s - '0'; if (k < N_MOD) g_mod = k; }
            else if (empieza(p, "PANT ") && p[5] >= '0' && p[5] < '3') { g_pan[0] = p[5] - '0'; if (p[6] >= '0' && p[6] < '3') { g_pan[1] = p[6] - '0'; if (p[7] >= '0' && p[7] < '3') { g_pan[2] = p[7] - '0'; if (p[8] >= '0' && p[8] < '3') g_pan[3] = p[8] - '0'; } } }
            else if (empieza(p, "VEL ") && p[4] >= '0' && p[4] < '4') g_vel = p[4] - '0';
            if (!c) break;
            p = f + 1;
        }
        kfree(b);
    }
    dq_de(MAC_PERFILES[g_mod].ap, 1); hd_pon();
}
static void conf_escribe(void)
{
    static char b[(8 + 2 * N_MOD) * RUTA + 128]; b[0] = 0; dq_de(MAC_PERFILES[g_mod].ap, 0);
    for (int i = 0; i < 4; i++) if (g_dq[i / 2][i % 2][0]) { char k[4] = { 'A', (char)('1' + i % 2), ' ', 0 }; cat(b, i < 2 ? k + 1 : k, sizeof b); cat(b, g_dq[i / 2][i % 2], sizeof b); cat(b, "\n", sizeof b); }
    if (g_dq[2][0][0]) { cat(b, "L1 ", sizeof b); cat(b, g_dq[2][0], sizeof b); cat(b, "\n", sizeof b); }
    for (int i = 0; i < N_MOD * 2; i++) { char k[5] = { 'H', (char)('0' + i / 2), (char)('1' + i % 2), ' ', 0 }; cat(b, k, sizeof b); cat(b, g_hd[i / 2][i % 2], sizeof b); cat(b, "\n", sizeof b); }
    cat(b, "MAC ", sizeof b); num(b, (uint32_t)g_mod, sizeof b); cat(b, "\nVEL ", sizeof b); num(b, (uint32_t)g_vel, sizeof b); cat(b, "\nPANT ", sizeof b); num(b, (uint32_t)g_pan[0], sizeof b); num(b, (uint32_t)g_pan[1], sizeof b); num(b, (uint32_t)g_pan[2], sizeof b); num(b, (uint32_t)g_pan[3], sizeof b); cat(b, "\n", sizeof b);
    (void)vfs_write(CONF, b, (uint32_t)slen(b));
}
static void conf_guarda(void)                    /* SOMA_1229: escribe un solo hilo cada vez, y siempre queda lo ultimo (ver pc_app.c) */
{
    static volatile int va, otra; otra = 1; if (g_ini != 2 || __atomic_exchange_n(&va, 1, __ATOMIC_ACQ_REL)) return;
    do { while (otra) { otra = 0; conf_escribe(); } __atomic_store_n(&va, 0, __ATOMIC_RELEASE); } while (otra && !__atomic_exchange_n(&va, 1, __ATOMIC_ACQ_REL));
}
static int hay_unidad(void)
{
#ifndef WEB_HOST_TEST
    return unid_activa(UNID_USUARIO);
#else
    return 1;
#endif
}
/* mira la carpeta de las ROM: cada archivo que mida lo que una se lee entero y se reconoce por lo que lleva dentro */
static int esta_en(const char *lista, const char *s)               /* SOMA_1235_MAC_MEMORIA: s, entero, entre los de la lista separados por comas */
{
    uint32_t n = slen(s); for (const char *p = lista; *p; ) { uint32_t k = 0; while (k < n && p[k] == s[k]) k++; if (k == n && (!p[k] || p[k] == ',')) return 1; while (*p && *p != ',') p++; if (*p) p += 2; }
    return 0;
}
static void roms_mira(void)
{
    static struct { char ruta[RUTA]; int hay, bien; } r[MACP_N]; static char otras[sizeof g_otras], aux[4][RUTA]; int raras = 0; memset(r, 0, sizeof r); otras[0] = aux[0][0] = aux[1][0] = aux[2][0] = aux[3][0] = 0;
    struct exfat_dirent *de = (struct exfat_dirent *)kmalloc(64 * sizeof *de); int tot = 0, n = de ? unid_listar(MCO_ROM, de, 64, &tot) : 0;
    for (int i = 0; i < n; i++) {
        if (de[i].is_dir || de[i].name[0] == '.') continue;
        const char *q = 0; int bien = 0; uint32_t m = 0; char f[RUTA]; cpy(f, MCO_ROM "/", RUTA); if (slen(f) + slen(de[i].name) + 1 >= RUTA) continue;
        cat(f, de[i].name, RUTA); if (de[i].size < 256 || de[i].size > MAQ_ROM_MAX) { raras++; continue; }
        uint32_t t = (uint32_t)de[i].size; uint8_t *b = (uint8_t *)kmalloc(t); if (b && unid_leer(f, 0, b, t) == (int)t) m = mac_rom_que(b, t, &q, &bien);
        if (b) kfree(b);
        if (m & (MACR_BASIC | MACR_DISCO)) cpy(aux[m & MACR_DISCO ? 1 : 0], f, RUTA);
        else if (m & (MACR_LISA_A | MACR_LISA_B)) cpy(aux[m & MACR_LISA_B ? 3 : 2], f, RUTA);
        else if (m) { for (int k = 0; k < N_MOD; k++) if (m >> k & 1 && (!r[k].hay || bien > r[k].bien)) { cpy(r[k].ruta, f, RUTA); r[k].hay = 1; r[k].bien = bien; } }      /* una misma ROM puede valer para varios */
        else if (q) { if (empieza(q, "Macintosh ")) q += 10; if (!esta_en(otras, q)) { if (otras[0]) cat(otras, ", ", sizeof otras); cat(otras, q, sizeof otras); } }
        else raras++;
    }
    if (de) kfree(de);
    if (!r[MACP_AP1].hay) r[MACP_AP1].hay = r[MACP_AP1].bien = 1;      /* SOMA_1250_AP1_MONITOR: sin ruta, el monitor de SOMA */
    if (!r[MACP_LISA].hay && aux[2][0] && aux[3][0]) r[MACP_LISA].hay = r[MACP_LISA].bien = 1;      /* en dos mitades */
    memcpy(g_rom, r, sizeof g_rom); memcpy(g_aux, aux, sizeof g_aux); cpy(g_otras, otras, sizeof g_otras); g_raras = raras; g_ver++; gui_despierta();
}
static uint32_t roms_firma(void)
{
    struct exfat_dirent *de = (struct exfat_dirent *)kmalloc(64 * sizeof *de); int tot = 0, n = de ? unid_listar(MCO_ROM, de, 64, &tot) : -1; uint32_t h = 2166136261u ^ (uint32_t)(n + 1);
    for (int i = 0; i < n; i++) { for (const char *s = de[i].name; *s; s++) h = (h ^ (uint8_t)*s) * 16777619u; h = (h ^ (uint32_t)de[i].size ^ de[i].mtime) * 16777619u; }
    if (de) kfree(de);
    return h | 1;
}
/* SOMA_1230: el hilo de los medios lo pide cada segundo; solo se mira el pendrive si la ventana de SOMA MAC se esta usando (antes, siempre, desde la primera vez que se abria) */
static volatile uint64_t g_usada_t; static void roms_vigila(void);
void mac_app_vigila(void) { if (timer_get_uptime_ms() - g_usada_t < 3000) roms_vigila(); }
static void roms_vigila(void)
{
    if (g_ini != 2 || g_mirando || !hay_unidad()) return;
    g_mirando = 1; if (!g_rom_firma) mco_carpetas();
    uint32_t f = roms_firma(); if (f != g_rom_firma) { g_rom_firma = f; roms_mira(); }
    g_mirando = 0;
}

/* ---------------------------------------------------------------- las imagenes de disco */
static int lee_de(const char *r, uint64_t o, void *b, uint32_t n) { return vfs_read_at(r, o, b, n) == (int)n ? 0 : -1; }
static int acaba(const char *s, const char *e) { int n = slen(s), k = slen(e); if (n <= k) return 0; for (int i = 0; i < k; i++) if ((s[n - k + i] | 32) != e[i]) return 0; return 1; }
static int disco_lee(const struct disco_mac *u, uint32_t lba, uint32_t n, uint8_t *b) { uint32_t t = n * 512u; if (u->cola && lba + n == u->sect) { t -= 512u - (uint32_t)u->cola; memset(b + t, 0, 512u - (uint32_t)u->cola); } return lee_de(u->ruta, u->off + (uint64_t)lba * 512u, b, t); }
static int disco_escribe(const struct disco_mac *u, uint32_t lba, uint32_t n, const uint8_t *b) { return !u->solo && unid_pwrite(u->ruta, u->off + (uint64_t)lba * 512u, b, n * 512u - (u->cola && lba + n == u->sect ? 512u - (uint32_t)u->cola : 0u), 0) >= 0 ? 0 : -1; }
/* mira la imagen elegida para u: 0 bien; -1 no vale (y dice por que). Tal cual, de DiskCopy 4.2, o el disco entero con su mapa de particiones */
static int disco_mide(struct disco_mac *d, int u)
{
    d->sect = 0; d->off = 0; d->solo = 1; d->cola = 0; if (!d->ruta[0]) return 0;
    uint64_t t = 0; int dir = 0; const char *m = 0; uint8_t b[512]; if (unid_tam(d->ruta, &t, &dir) == 0) { d->solo = 0; if (dir) t = 0; } else { int v = vfs_size(d->ruta); t = v > 0 ? (uint64_t)v : 0; }
    d->po = 0; if (!t) m = "No se encuentra la imagen del disco.";
    else if (AP) { if (t == 143360 || t == 232960) { d->sect = (uint32_t)(t / 512); int n = slen(d->ruta); d->po = n > 3 && igual(d->ruta + n - 3, ".po"); } else m = "Los disquetes del Apple II son de 140 KB: .dsk, .do, .po o .nib."; }
    else if (LISA) {      /* se le da el archivo entero, que las etiquetas de los bloques van dentro */
        if (t > 512 && lee_de(d->ruta, 0, b, 512)) m = "No se puede leer esa imagen."; else { uint32_t n = t > 512 && b[0x52] == 1 && b[0x53] == 0 && b[0] < 64 ? g32(b + 0x40) : 0;
        if (u < 2 ? t != 409600 && !(n == 409600 && t >= 84 + 409600 && t <= 419840) : !(n >= 4980736 && !(n & 511) && t >= 84 + (uint64_t)n) && (t < 5175296 || t % 532 || t > 0x20000000u)) m = u < 2 ? "El Lisa lee disquetes de 400 KB: im\303\241genes de DiskCopy 4.2 (.dc42, .image) o de 409.600 bytes." : "Un ProFile es una imagen de bloques de 532 bytes, de 5 o 10 MB, o de DiskCopy 4.2. Puedes crear uno.";
        else { d->sect = (uint32_t)((t + 511) / 512); d->cola = (int)(t & 511); } }
    }
    else if (t < 409600) m = "Esa imagen es demasiado peque\303\261a para ser un disco de Mac.";
    else if (lee_de(d->ruta, 0, b, 512)) m = "No se puede leer esa imagen.";
    else {
        uint32_t n = g32(b + 0x40);
        if (b[0x52] == 1 && b[0x53] == 0 && b[0] < 64 && n >= 409600 && !(n & 511) && t >= 84 + (uint64_t)n) { d->off = 84; d->sect = n / 512; d->solo = 1; }      /* DiskCopy: lleva su suma, asi que no se escribe */
        else if (u >= 2 && b[0] == 'E' && b[1] == 'R') {
            uint32_t k = 1, max = 2; for (; k < max && k < 64 && !lee_de(d->ruta, k * 512u, b, 512) && b[0] == 'P' && b[1] == 'M'; k++) {
                if (k == 1) max = g32(b + 4) + 1;
                if (empieza((const char *)b + 48, "Apple_HFS") && !b[57]) { uint64_t p = g32(b + 8); n = g32(b + 12); if (p * 512 + (uint64_t)n * 512 <= t) { d->off = p * 512; d->sect = n; } break; }
            }
            if (!d->sect) m = "En ese disco no hay ninguna partici\303\263n de Mac (HFS).";
        } else if (t & 511) m = "Esa imagen no es de un disco: su tama\303\261o no son sectores de 512 bytes.";
        else if (t >> 9 > 4194303u) m = "Un disco de estos Mac no puede pasar de 2 GB.";
        else d->sect = (uint32_t)(t >> 9);
        if (!m && u < 2 && d->sect > 2880) m = "Esa imagen es demasiado grande para un disquete: ponla como disco duro.";
        if (!m && !lee_de(d->ruta, d->off + 1024, b, 2) && b[0] == 'H' && (b[1] == '+' || b[1] == 'X')) m = "Ese disco es HFS+, de 1998 en adelante: estos Mac no lo entienden.";
        if (acaba(d->ruta, ".iso") || acaba(d->ruta, ".toast") || acaba(d->ruta, ".cdr")) d->solo = 1;
    }
    if (m) { avisa(m, 1); d->ruta[0] = 0; d->sect = 0; return -1; }
    return 0;
}
static int igual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static int disco_mira(int u) { struct disco_mac d = g_u[u]; char r[RUTA]; cpy(r, d.ruta, RUTA); int e = disco_mide(&d, u); if (igual(g_u[u].ruta, r)) g_u[u] = d; return e; }

/* ---------------------------------------------------------------- hablar con la maquina */
static struct maq_ctl *g_c;
#ifdef MAC_REMOTO
static struct sbx_call g_rc; static struct uregion g_sh; static int g_idx = -1;
static int vivo(void) { return g_idx >= 0 && usermode_proc_alive(g_idx); }
static void pasa(uint32_t off, uint8_t *p, uint32_t n, int escribe)
{
    while (n) {
        uint32_t k = off >> 12, o = off & 0xFFFu, c = 4096u - o; if (c > n) c = n;
        if (k >= g_sh.npages || !g_sh.frames[k]) return;
        uint8_t *f = (uint8_t *)(uintptr_t)g_sh.frames[k] + o;
        if (escribe) memcpy(f, p, c); else memcpy(p, f, c);
        off += c; p += c; n -= c;
    }
}
static int orden(uint32_t cmd)                   /* 0 hecha; -1 el proceso murio o no contesta */
{
    if (!vivo()) return -1;
    g_c->cmd = cmd; BAR();
    uint32_t seq = g_c->seq + 1; g_c->seq = seq; usermode_avisa(g_idx);
    uint64_t t0 = timer_get_uptime_ms(); int vueltas = g_cerca ? 400 : 0; g_cerca = 0;
    while (g_c->hecho != seq) { if (!vivo() || timer_get_uptime_ms() - t0 > 5000) return -1; if (vueltas && timer_get_uptime_ms() - t0 < 2) { vueltas--; thread_yield(); } else thread_sleep(1); BAR(); }
    BAR(); return 0;
}
static void maq_apaga(void)
{
    if (g_idx < 0) return;
    if (vivo()) { g_c->cmd = MAQ_C_FIN; BAR(); g_c->seq = g_c->seq + 1; usermode_avisa(g_idx); uint64_t t0 = timer_get_uptime_ms(); while (vivo() && timer_get_uptime_ms() - t0 < 300) thread_sleep(2); }
    sbx_termina(&g_rc, g_idx, &g_sh); g_idx = -1; g_c = 0;
}
static int maq_enciende(const struct mac_req *q, uint32_t ram)
{
    sbx_prepare(&g_rc, 0, (const uint8_t *)q, sizeof *q + q->rom_n, ram + (2u << 20));
    g_idx = sbx_lanza_ex(&g_rc, "somamac", _binary_macsvc_elf_start, (size_t)(_binary_macsvc_elf_end - _binary_macsvc_elf_start), 0x7FFFFFFFu, 1u << SYS_SLEEP, &g_sh, MAQ_SH_VA, MAQ_SH_PAGES, SBX_L_AVISO | SBX_L_NUCLEO);      /* SOMA_1240_MAQ_NUCLEO */
    if (g_idx < 0) { g_idx = -1; return -1; }
    g_c = (struct maq_ctl *)(uintptr_t)g_sh.frames[0]; uint64_t t0 = timer_get_uptime_ms();
    while (g_c->estado == MAQ_E_ARRANCANDO && vivo() && timer_get_uptime_ms() - t0 < 10000) thread_sleep(2);
    BAR(); if (g_c->estado != MAQ_E_LISTO || g_c->magic != MAQ_MAGIC || g_c->version != MAQ_VERSION) { maq_apaga(); return -1; }
    return 0;
}
#else
static struct mac_motor *g_mo; static uint8_t *g_ram, *g_mimg, *g_mbuf, *g_mson, *g_mrom; static struct maq_ctl g_ctl;
static void pasa(uint32_t off, uint8_t *p, uint32_t n, int escribe) { uint8_t *f = off >= MAQ_SON_OFF ? g_mson + (off - MAQ_SON_OFF) : off >= MAQ_BUF_OFF ? g_mbuf + (off - MAQ_BUF_OFF) : g_mimg + (off - MAQ_IMG_OFF); if (escribe) memcpy(f, p, n); else memcpy(p, f, n); }
static int orden(uint32_t cmd) { mamo_orden(g_mo, cmd); return 0; }
static void maq_apaga(void) { if (g_mo) kfree(g_mo); if (g_ram) kfree(g_ram); if (g_mimg) kfree(g_mimg); if (g_mbuf) kfree(g_mbuf); if (g_mson) kfree(g_mson); if (g_mrom) kfree(g_mrom); g_mo = 0; g_ram = g_mimg = g_mbuf = g_mson = g_mrom = 0; g_c = 0; }
static int maq_enciende(const struct mac_req *q, uint32_t ram)
{
    g_mo = (struct mac_motor *)kmalloc(sizeof *g_mo); g_ram = (uint8_t *)kmalloc(ram); g_mimg = (uint8_t *)kmalloc(MAQ_IMG_MAX); g_mbuf = (uint8_t *)kmalloc(MAQ_BUF_MAX); g_mson = (uint8_t *)kmalloc(MAQ_SON_MAX * 2u); g_mrom = (uint8_t *)kmalloc(q->rom_n);
    g_c = &g_ctl; memset(g_c, 0, sizeof *g_c); if (!g_mo || !g_ram || !g_mimg || !g_mbuf || !g_mson || !g_mrom) { maq_apaga(); return -1; }
    memcpy(g_mrom, q + 1, q->rom_n); if (mamo_enciende(g_mo, g_c, g_mimg, g_mbuf, g_mson, g_ram, q, g_mrom)) { maq_apaga(); return -1; }
    return 0;
}
#endif

/* ---------------------------------------------------------------- las teclas */
/* de la posicion de la tecla (juego 1 del PC, con 80h las de prefijo E0) a la del Mac (codigos de ADB). La tecla Alt es Comando, como manda la costumbre: esta donde
 * la suya; Windows y AltGr, Opcion. En el Plus no hay Control: Ctrl es otra Comando */
#define NO 0x7F
static const uint8_t A1[0x59] = {
    NO, 0x35, 0x12, 0x13, 0x14, 0x15, 0x17, 0x16, 0x1A, 0x1C, 0x19, 0x1D, 0x1B, 0x18, 0x33, 0x30,  0x0C, 0x0D, 0x0E, 0x0F, 0x11, 0x10, 0x20, 0x22, 0x1F, 0x23, 0x21, 0x1E, 0x24, 0x36, 0x00, 0x01,
    0x02, 0x03, 0x05, 0x04, 0x26, 0x28, 0x25, 0x29, 0x27, 0x32, 0x38, 0x2A, 0x06, 0x07, 0x08, 0x09,  0x0B, 0x2D, 0x2E, 0x2B, 0x2F, 0x2C, 0x38, 0x43, 0x37, 0x31, 0x39, 0x7A, 0x78, 0x63, 0x76, 0x60,
    0x61, 0x62, 0x64, 0x65, 0x6D, 0x47, 0x6B, 0x59, 0x5B, 0x5C, 0x4E, 0x56, 0x57, 0x58, 0x45, 0x53,  0x54, 0x55, 0x52, 0x41, NO, NO, 0x0A, 0x67, 0x6F };
static uint8_t adb_de(uint32_t c)
{
    if (c < sizeof A1) return c == 0x1D && !MAC_PERFILES[g_mod].adb ? 0x37 : A1[c];
    switch (c) { case 0x9C: return 0x4C; case 0x9D: return !MAC_PERFILES[g_mod].adb ? 0x37 : 0x36; case 0xB5: return 0x4B; case 0xB8: case 0xDB: case 0xDC: return 0x3A; case 0xC7: return 0x73; case 0xC8: return 0x3E; case 0xC9: return 0x74;
        case 0xCB: return 0x3B; case 0xCD: return 0x3C; case 0xCF: return 0x77; case 0xD0: return 0x3D; case 0xD1: return 0x79; case 0xD2: return 0x72; case 0xD3: return 0x75; default: return NO; }
}
/* escribir solo (la orden «teclea»): en un teclado de EE. UU.; ~ es Intro y ^ delante de una letra, con Comando */
static char g_tec[256]; static volatile uint32_t g_tec_i, g_tec_n; static uint32_t g_tec_f; static volatile int32_t g_disco_rom;      /* g_disco_rom: ms que quedan apretando Comando-Opcion-X-O */
static int cod_de(char ch, int *may)
{
    static const char M[] = "\0\0331234567890-=\b\tqwertyuiop[]\r\0asdfghjkl;'`\0\\zxcvbnm,./\0*\0 ", A[] = "\0\033!@#$%^&*()_+\b\tQWERTYUIOP{}\r\0ASDFGHJKL:\"~\0|ZXCVBNM<>?\0*\0 ";
    for (int i = 1; i < 58; i++) { if (M[i] == ch && ch) { *may = 0; return i; } if (A[i] == ch && ch) { *may = 1; return i; } }
    return 0;
}
static volatile int g_dx, g_dy, g_dw, g_dh;      /* donde se pinto la pantalla */
static volatile uint32_t g_rx = 32768, g_ry = 32768, g_rb, g_usa; static volatile uint64_t g_izq; static int g_agarra;
static int en_pantalla(int32_t mx, int32_t my) { return g_on && g_iw && mx >= g_dx && my >= g_dy && mx < g_dx + g_dw && my < g_dy + g_dh; }
static void raton_mira(int32_t mx, int32_t my, int bot)
{
    if (!g_on || g_dw < 1 || g_dh < 1) { g_rb = 0; return; }
    int32_t x = mx - g_dx, y = my - g_dy; x = x < 0 ? 0 : x >= g_dw ? g_dw - 1 : x; y = y < 0 ? 0 : y >= g_dh ? g_dh - 1 : y;
    g_rx = (uint32_t)x * 65536u / (uint32_t)g_dw; g_ry = (uint32_t)y * 65536u / (uint32_t)g_dh; if (!(bot & 1)) g_agarra = 0;
    g_rb = g_agarra ? 1 : 0;
}
static volatile uint64_t g_completa_t;
static void pide_completa(void) { g_pausa = 0; uint64_t t = timer_get_uptime_ms(); g_completa_t = t ? t : 1; gui_despierta(); }
int mac_app_completa_pedida(void) { uint64_t t = g_completa_t; g_completa_t = 0; return t && g_on && timer_get_uptime_ms() - t < 5000; }
/* los toques tan cortos que se aprietan y se sueltan entre dos miradas, como en SOMA PC (SOMA_1210): la letra si llega a la ventana, y si a los 40 ms esa tecla no se
 * ha visto apretada, se le da al Mac un toque */
static struct { uint8_t k; uint64_t t; } g_toque[16]; static volatile uint32_t g_toque_i, g_toque_n; static uint64_t g_vista_t[256]; static int g_toque_f;
static void toque(char c, int mods)
{
    static const struct { char c; uint8_t k; } E[] = { { 16, 0xC8 }, { 14, 0xD0 }, { 2, 0xCB }, { 6, 0xCD }, { 1, 0xC7 }, { 5, 0xCF }, { 28, 0xC9 }, { 29, 0xD1 }, { 4, 0xD3 } }; int may, k = 0;
    if (mods & 4) { for (uint32_t i = 0; i < sizeof E / sizeof E[0]; i++) if (E[i].c == c) k = E[i].k; }
    else if (c == 13 || c == 27 || c == 9 || c == 8 || c == ' ' || (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) k = cod_de(c, &may);
    if (!k || g_toque_n - g_toque_i >= 16) return;
    g_toque[g_toque_n & 15].k = (uint8_t)k; g_toque[g_toque_n & 15].t = timer_get_uptime_ms(); BAR(); g_toque_n++;
}
static void toques(uint8_t *k)
{
    uint64_t t = timer_get_uptime_ms(); for (int c = 1; c < 256; c++) if (k[c >> 3] >> (c & 7) & 1) g_vista_t[c] = t;
    while (g_toque_i != g_toque_n) {
        uint32_t i = g_toque_i & 15; int c = g_toque[i].k; if (!g_toque_f && t < g_toque[i].t + 40) return;
        if (!g_toque_f && g_vista_t[c] + 250 > g_toque[i].t) { g_toque_i++; continue; }
        if (g_toque_f < 3) k[c >> 3] |= (uint8_t)(1 << (c & 7));
        if (++g_toque_f >= 4) { g_toque_f = 0; g_toque_i++; }
        return;
    }
}
/* SOMA_1243_APPLE_1_Y_II: a los de antes del Mac se les dan las letras, no las teclas */
static void ap_da(uint8_t c) { struct maq_ctl *q = g_c; if (!q || q->tec_e - q->tec_l >= 60) return; q->tec[q->tec_e & 63] = c; BAR(); q->tec_e++; }
static void letra_ap(char ch, int mods)
{
    uint8_t c = (uint8_t)ch; if (mods & 4) c = ch == 2 ? 8 : ch == 6 ? 21 : ch == 16 ? 11 : ch == 14 ? 10 : ch == 13 || ch == 10 ? 13 : 0;      /* las flechas */
    else if (c == 10) c = 13; else if (c == 127) c = 8;
    if (c && c < 0x80) ap_da(c);
}
static void ponk(uint8_t *k, uint32_t c) { k[c >> 3] |= (uint8_t)(1 << (c & 7)); }
static void teclas(uint8_t *o, uint32_t ms)          /* o: 128 bits, los del Mac */
{
    uint8_t k[32]; for (int i = 0; i < 32; i++) k[i] = 0; for (int i = 0; i < 16; i++) o[i] = 0;
    if (g_disco_rom > 0) { g_disco_rom -= (int32_t)ms; ponk(o, 0x37); ponk(o, 0x3A); ponk(o, 0x07); ponk(o, 0x1F); return; }
    if (LISA) { static int f12l; int b = gui_mac_delante() && teclado_pulsada(0x58); if (b && !f12l) ap_da(0x80); f12l = b; }      /* F12, el boton de encendido */
    if (AP) { static int f12; int b = gui_mac_delante() && teclado_pulsada(0x58); if (b && !f12) ap_da(0x80);      /* F12 es su tecla RESET */
        f12 = b; if (g_tec_i < g_tec_n && g_c->tec_e == g_c->tec_l) { int k2 = g_tec[g_tec_i] == '^' && g_tec_i + 1 < g_tec_n; ap_da((uint8_t)(k2 ? g_tec[g_tec_i + 1] & 31 : g_tec[g_tec_i])); g_tec_i += 1 + (uint32_t)k2; }
        if (gui_mac_delante() && (teclado_pulsada(0x38) || teclado_pulsada(0xB8))) ponk(o, 0x3A);
        return; }
    if (g_tec_i < g_tec_n) {
        int may = 0, com = g_tec[g_tec_i] == '^' && g_tec_i + 1 < g_tec_n, c = cod_de(g_tec[g_tec_i + (uint32_t)com], &may);
        if (g_tec_f < 3 && c) { ponk(k, (uint32_t)c); if (may) ponk(k, 0x2A); if (com) ponk(k, 0x38); }
        if (++g_tec_f >= 6) { g_tec_f = 0; g_tec_i += 1 + (uint32_t)com; }
    } else if (gui_mac_delante() && !selector_activo(&g_sel) && !g_dlg) {
        for (int c = 1; c < 256; c++) if (teclado_pulsada((uint8_t)c)) ponk(k, (uint32_t)c);
#ifdef __x86_64__
        teclas_f_emula(k);                                            /* SOMA_1276_TECLAS_F */
#endif
        { static int ant; int in = k[0x1C >> 3] >> (0x1C & 7) & 1, alt = k[0x38 >> 3] & 1; if (in && alt && !ant) { ant = 1; pide_completa(); } if (!in) ant = 0; if (ant) { k[0x1C >> 3] &= (uint8_t)~(1 << (0x1C & 7)); g_vista_t[0x1C] = timer_get_uptime_ms(); } }      /* Alt+Intro es de SOMA */
        toques(k);
    }
    { static int fija, ant; int b = k[0x3A >> 3] >> (0x3A & 7) & 1; if (b && !ant) fija = !fija; ant = b; k[0x3A >> 3] &= (uint8_t)~(1 << (0x3A & 7)); if (fija) ponk(o, 0x39); }      /* la de mayusculas del Mac se queda hundida */
    for (uint32_t c = 1; c < 256; c++) if (k[c >> 3] >> (c & 7) & 1) { uint8_t a = adb_de(c); if (a != NO) ponk(o, a); }
}

/* ---------------------------------------------------------------- un paso de la maquina */
static uint8_t *g_sec;
static void atiende_disco(void)
{
    uint32_t u = g_c->d_unidad, lba = g_c->d_lba, n = g_c->d_n, e = g_c->d_escribe; BAR();       /* cada valor, una sola vez */
    int i = u < 4 ? (int)u : u == U_COMP ? 4 : -1, r = -1; uint32_t t = i < 0 ? 0 : i == 4 ? mco_sectores() : g_m[i].sect; if (i >= 0) g_luz[i] = timer_get_uptime_ms();
    if (i >= 0 && n && n <= MAQ_BUF_MAX / 512u && lba < t && n <= t - lba) {
        if (e) { pasa(MAQ_BUF_OFF, g_sec, n * 512u, 0); r = i == 4 ? mco_escribe(lba, n, g_sec) : disco_escribe(&g_m[i], lba, n, g_sec); }
        else if (!(r = i == 4 ? mco_lee(lba, n, g_sec) : disco_lee(&g_m[i], lba, n, g_sec))) pasa(MAQ_BUF_OFF, g_sec, n * 512u, 1);
    }
    g_c->d_res = r ? -1 : 0; BAR(); g_c->d_listo = 1;
}
/* SOMA_1253_DISQUETES: el Apple II y el Lisa escriben en el disquete un rato despues de la ultima orden (una pista o varios sectores de una vez). Antes de apagar, de
 * reiniciar o de cambiar un disquete hay que acabar: si no, lo ultimo que se guardo se perdia */
static void acaba_de_guardar(void) { uint64_t t0 = timer_get_uptime_ms(); if (g_c && (AP || LISA)) while (!orden(MAQ_C_GUARDA) && g_c->r[0] && timer_get_uptime_ms() - t0 < 4000) atiende_disco(); }
static int modo_de(const struct disco_mac *d) { return (d->solo ? 1 : 0) | (d->po ? 2 : 0); }
static int pon_disco(uint32_t u, uint32_t sect, int solo) { g_c->a[0] = u; g_c->a[1] = sect; g_c->a[2] = (uint32_t)solo; return orden(MAQ_C_DISCO); }
static uint32_t mac_hora(void)                   /* segundos desde 1904, en hora local */
{
#ifndef WEB_HOST_TEST
    return (uint32_t)(hora_utc_seg() + (int64_t)hora_desfase() * 60 + 2082844800ll);
#else
    return 3800000000u;
#endif
}
static void comp_guarda(void)                    /* lo que el Mac ha dejado en la carpeta */
{
    if (!mco_sectores()) { g_comp = 0; return; }
    int n = mco_recoge(); mco_suelta(); g_comp = 0; g_ver++;
    if (n < 0) avisa("No se pudo guardar todo lo de Compartida: puede que no quede sitio en Mi unidad.", 1);
    else if (n) { char m[80]; m[0] = 0; num(m, (uint32_t)n, sizeof m); cat(m, n == 1 ? " archivo guardado en Compartida." : " archivos guardados en Compartida.", sizeof m); avisa(m, 0); }
}
static char g_txt[16001]; static volatile int g_txt_ok;
static int informe(void)
{
    if (orden(MAQ_C_INFORME)) return -1;
    int32_t n = g_c->r[0]; if (n < 0 || n > 16000) n = 0;
    pasa(MAQ_BUF_OFF, (uint8_t *)g_txt, (uint32_t)n, 0); g_txt[n] = 0; for (int32_t i = 0; i < n; i++) if (g_txt[i] != '\n' && (g_txt[i] < 32 || g_txt[i] > 126)) g_txt[i] = '.';
    BAR(); g_txt_ok = 1; return 0;
}
/* el sonido, como en SOMA PC: la tarjeta se abre cuando algo suena y se suelta tras cinco segundos callado */
#define SON_FREC 48000u
#define SON_BASE ((int32_t)((int64_t)SON_FREC * 1000000 / MAC_SON_HZ) - 1000000)
static int16_t *g_son; static uint32_t g_son_n; static int g_son_ab; static uint64_t g_son_t, g_son_prueba; static struct er_ritmo g_son_r;
static void sonido_junta(void)                   /* el Mac da un canal; la tarjeta quiere dos */
{
    uint32_t n = g_c->son_n; BAR(); if (!g_son || !n || n > MAQ_SON_MAX || n > MAQ_SON_MAX - g_son_n) return;
    int16_t *d = g_son + g_son_n * 2; pasa(MAQ_SON_OFF, (uint8_t *)d, n * 2u, 0); for (uint32_t i = n; i--; ) d[i * 2] = d[i * 2 + 1] = d[i]; g_son_n += n;
}
#ifndef WEB_HOST_TEST
#define SAL_MAX 8192u
static int16_t g_son_sal[2 * SAL_MAX], g_son_cero[2 * 1024];
static void sonido_silencio(uint32_t ms) { uint32_t n = SON_FREC / 1000u * ms; while (n) { uint32_t k = n > 1024 ? 1024 : n; (void)audio_sys_write(g_son_cero, k * 4u); n -= k; } }
#endif
static void sonido_cierra(void)
{
#ifndef WEB_HOST_TEST
    if (g_son_ab) audio_sys_close(0);
#endif
    g_son_ab = 0;
}
static void sonido_saca(void)
{
    static int16_t ult; uint64_t t = timer_get_uptime_ms(); uint32_t n = g_son_n, suena = 0; for (uint32_t i = 0; i < n; i++) { int d = g_son[i * 2] - ult; if (d > 40 || d < -40) suena = 1; ult = g_son[i * 2]; }      /* callado, el Mac deja un nivel fijo */
    if (suena) g_son_t = t;
#ifndef WEB_HOST_TEST
    if (!g_son_ab && suena && t >= g_son_prueba) { if (audio_sys_available() && audio_sys_open(SON_FREC, 0xFFFEu) == 0) { g_son_ab = 1; er_reinicia(&g_son_r); sonido_silencio(ER_OBJETIVO_MS); } else g_son_prueba = t + 1000; }
    if (g_son_ab && n) {
        uint32_t d = audio_sys_por_delante_ms(); g_son_r.ppm = er_ajusta(&g_son_r, d) + SON_BASE; if (d < ER_HUECO_MS) sonido_silencio(ER_OBJETIVO_MS - d);
        uint32_t s = er_remuestrea(&g_son_r, g_son, n, g_son_sal, SAL_MAX); if (d <= ER_SOBRA_MS && s) (void)audio_sys_write(g_son_sal, s * 4u);
    }
#else
    (void)g_son_prueba; (void)g_son_r;
#endif
    if (g_son_ab && t - g_son_t > 5000) sonido_cierra();
}
static uint32_t mhz_de(uint32_t v) { return MAC_PERFILES[g_mod].mhz * v; }
static uint32_t vel_ef(void) { uint32_t v = VEL[g_vel] >> g_mitad; return v ? v : 1; }
static uint32_t g_trab;                          /* ms que ha estado trabajando el procesador, sin los discos */
static int paso(uint32_t us)
{
    g_trab = 0; g_son_n = 0;
    uint32_t q = __atomic_exchange_n(&g_quiere, 0, __ATOMIC_ACQ_REL); if (q & Q_APAGA) return 1;
    if (q & (Q_DISCO * 15u | Q_REINICIA)) acaba_de_guardar();
    for (uint32_t u = 0; u < 4; u++) if ((q >> u) & Q_DISCO) { g_m[u] = g_u[u]; if (pon_disco(u, g_m[u].sect, modo_de(&g_m[u]))) return -1; }
    if (q & Q_QUITA && g_comp) { if (pon_disco(U_COMP, 0, 0)) return -1; comp_guarda(); }
    if (q & Q_PON && !g_comp && !VIEJO) { int s = mco_monta(mac_hora()); if (s < 0) avisa("No se pudo poner la carpeta compartida.", 1); else { g_comp = 1; g_ver++; if (pon_disco(U_COMP, (uint32_t)s, 0)) return -1; } }
    if (q & Q_VEL) { g_c->a[0] = vel_ef(); if (orden(MAQ_C_VELOCIDAD)) return -1; }
    if (q & Q_REINICIA && orden(MAQ_C_REINICIA)) return -1;
    if (q & Q_INFORME && informe()) return -1;
    uint8_t k[16]; teclas(k, us / 1000u); for (int i = 0; i < 16; i++) g_c->teclas[i] = k[i];
    g_c->raton_x = g_rx; g_c->raton_y = g_ry; g_c->raton_b = selector_activo(&g_sel) || g_dlg ? 0 : (g_rb | (timer_get_uptime_ms() < g_izq ? 1u : 0u));
    uint64_t t0 = timer_get_uptime_ms(); uint32_t fuera = 0, pinta = 0;
    for (;;) {
        g_c->a[0] = us; { uint64_t t = timer_get_uptime_ms(); if (orden(MAQ_C_CORRE)) return -1; g_trab += (uint32_t)(timer_get_uptime_ms() - t); }
        sonido_junta(); fuera |= g_c->fuera; pinta |= g_c->r[2] != 0; if (!g_c->r[0]) break;
        int32_t f = g_c->r[1]; us = f > 0 && f <= 100000 ? (uint32_t)f : 1; atiende_disco(); g_cerca = 1; if (timer_get_uptime_ms() - t0 > 60) break;
    }
    if (g_son) sonido_saca();
    g_usa = g_c->raton_usa != 0; for (int i = 0; i < 256; i++) g_pram[i] = g_c->pram[i];
    for (int u = 0; u < 2; u++) if (fuera >> u & 1 && g_m[u].ruta[0]) { int era = igual(g_m[u].ruta, g_u[u].ruta); g_m[u].ruta[0] = 0; g_m[u].sect = 0; if (era) { g_u[u].ruta[0] = 0; g_u[u].sect = 0; conf_guarda(); g_ver++; } }      /* si ya se ha puesto otro, ese se queda */
    if (fuera >> U_COMP & 1) comp_guarda();
    if (g_c->r[3] == 1) return 1;                                         /* «Apagar», en los Mac II, corta la corriente */
    if (pinta) {
        uint32_t w = g_c->w, h = g_c->h; BAR();
        if (w && h && w <= MAQ_ABI_W && h <= MAQ_ABI_H) { int o = !g_cual; pasa(MAQ_IMG_OFF, (uint8_t *)g_img[o], w * h * 4u, 0); g_iw = (int)w; g_ih = (int)h; BAR(); g_cual = o; g_ver++; gui_despierta(); }
    }
    return 0;
}
#ifdef WEB_HOST_TEST
int mac_app_paso(uint32_t us) { return !g_on ? -1 : g_pausa && !g_quiere ? 0 : paso(us); }
const int16_t *mac_app_son(uint32_t *n) { *n = g_son_n; return g_son; }
#endif
static void apagada(int cayo)
{
    if (g_comp) comp_guarda();
    maq_apaga(); sonido_cierra(); if (g_pram_hay) { g_pram_hay = 0; (void)vfs_write(FPRAM, (const char *)g_pram, 256); }
    g_on = 0; g_usa = g_rb = 0; g_iw = g_ih = 0; g_tec_i = g_tec_n = 0; g_disco_rom = 0; g_ver++;
    { void *v[4] = { g_img[0], g_img[1], g_sec, g_son }; g_img[0] = g_img[1] = 0; g_sec = 0; g_son = 0; for (int i = 0; i < 4; i++) if (v[i]) kfree(v[i]); }      /* SOMA_1229: apagado, no ocupa */
    if (cayo) avisa("SOMA MAC se ha detenido por un fallo del emulador (SOMA sigue bien). Vuelve a encenderlo.", 1);
    gui_despierta();
}
/* si el equipo no da para la velocidad pedida, se baja a la mitad: el tiempo del Mac siempre va bien */
static void mide(uint32_t trab, uint32_t hecho)
{
    static uint32_t T, H, bien; T += trab; H += hecho; if (H < 500) return;
    uint32_t p = T * 100u / H, m = g_mitad; T = H = 0;
    if (p > 92 && VEL[g_vel] >> m > 1) { m++; bien = 0; } else if (p < 35 && m) { if (++bien > 6) { m--; bien = 0; } } else bien = 0;
    if (m != g_mitad) { g_mitad = m; g_ver++; quiere(Q_VEL); }
}
static int arranca(int rom_dentro);
static void hilo(void *a)
{
    int r = arranca(a != 0) ? 1 : 0; uint64_t antes = timer_get_uptime_ms(), debe = 0;
    while (!r) {
        if (g_pausa && !g_quiere) { if (g_pausa == 1) { sonido_cierra(); g_pausa = 2; } antes = timer_get_uptime_ms(); debe = 0; thread_sleep(20); continue; }
        uint64_t t = timer_get_uptime_ms(), d = t - antes; if (!debe && d < 16) { thread_sleep((uint32_t)(16 - d)); continue; }
        antes = t; debe += d; if (debe > 250) debe = 250;
        uint32_t k = debe > 40 ? 40u : (uint32_t)debe; r = paso(k * 1000u); mide(g_trab, k); debe -= k; if (debe < 4) debe = 0;
    }
    if (r >= 0) acaba_de_guardar();
    apagada(r < 0 && !(g_quiere & Q_APAGA)); __atomic_store_n(&g_hilo, 0, __ATOMIC_RELEASE);
}
static int arranca(int rom_dentro)               /* SOMA_1229_MAQ_HILOS: en el hilo del Mac, no en el del escritorio (ver pc_app.c) */
{
    char rr[RUTA]; cpy(rr, g_rom[g_mod].ruta, RUTA);                      /* leerla cede la CPU, y la lista de las ROM se puede rehacer mientras */
    for (int i = 0; i < 2; i++) if (!g_img[i]) g_img[i] = (uint32_t *)kmalloc(MAQ_IMG_MAX);
    if (!g_sec) g_sec = (uint8_t *)kmalloc(MAQ_BUF_MAX);
    if (!g_son) g_son = (int16_t *)kmalloc(MAQ_SON_MAX * 4u);
    char ra[RUTA]; ra[0] = 0; if (AP) cpy(ra, g_aux[AP - 1], RUTA); char mr[2][RUTA]; if (LISA) for (int i = 0; i < 2; i++) cpy(mr[i], g_aux[2 + i], RUTA);
    uint32_t rn = MAC_PERFILES[g_mod].rom_n, rx = !ra[0] ? 0 : AP == 1 ? 4096 : 256;      /* las de propina: el BASIC del Apple 1 y la disquetera del Apple II */ struct mac_req *q = (struct mac_req *)kmalloc(sizeof *q + rn + rx);
    if (!q || !g_sec || !g_img[0] || !g_img[1]) { if (q) kfree(q); avisa("No hay memoria para encender SOMA MAC.", 1); return -1; }
    memset(q, 0, sizeof *q);
    if (LISA && !rr[0]) {      /* SOMA_1251_LISA: los bytes pares en un chip y los impares en otro */
        uint8_t *b = (uint8_t *)(q + 1), *z = (uint8_t *)kmalloc(8192); int mal = !z; for (int i = 0; i < 2 && !mal; i++) { mal = unid_leer(mr[i], 0, z, 8192) != 8192; for (uint32_t k = 0; k < 8192 && !mal; k++) b[k * 2 + (uint32_t)i] = z[k]; }
        if (z) kfree(z);
        if (mal) { kfree(q); g_rom_firma = 0; avisa("No se pudo leer la ROM.", 1); return -1; }
    } else if (rr[0] ? unid_leer(rr, 0, q + 1, rn) != (int)rn : (memcpy(q + 1, AP1_MONITOR, 256), 0)) { kfree(q); g_rom_firma = 0; avisa("No se pudo leer la ROM.", 1); return -1; }
    if (rx && unid_leer(ra, 0, (uint8_t *)(q + 1) + rn, rx) != (int)rx) rx = 0;
    for (int u = 0; u < 4; u++) { (void)disco_mira(u); g_m[u] = g_u[u]; q->d[u].sect = g_m[u].sect; q->d[u].solo = (uint32_t)modo_de(&g_m[u]); }
    memset(g_pram, 0, sizeof g_pram); { uint32_t n = 0; char *b = vfs_read_alloc(FPRAM, &n); if (b) { if (n == 256) memcpy(g_pram, b, 256); kfree(b); } }
    g_mitad = 0; q->pant = (uint32_t)g_pant; q->modelo = (uint32_t)g_mod; q->factor = vel_ef(); q->hora = mac_hora(); q->rom_n = rn + rx; q->ram_kb = MAC_PERFILES[g_mod].ram_kb; memcpy(q->pram, g_pram, 256);
    int e = maq_enciende(q, LISA ? LISA_RAM : AP ? 65536u : MAC_PERFILES[g_mod].ram_kb * 1024u + (MAC_PERFILES[g_mod].ii ? MAI_MAS : 0)); kfree(q);
    if (e) { avisa("No se pudo encender SOMA MAC (falta memoria).", 1); return -1; }
    g_disco_rom = rom_dentro ? 20000 : 0; g_pram_hay = !AP;
    if (!rom_dentro && !AP && !g_u[0].ruta[0] && !g_u[1].ruta[0] && !g_u[2].ruta[0] && !g_u[3].ruta[0]) avisa(g_mod == MACP_CLASSIC ? "No hay ning\303\272n disco. El Classic lleva uno en su ROM: ap\303\241galo y pulsa Arrancar de la ROM." : "No hay ning\303\272n disco: pon abajo un disquete con el sistema.", 0);
    return 0;
}
static int enciende(int rom_dentro)              /* rom_dentro: arrancar del disco que el Classic lleva en la ROM */
{
    if (g_on) return 0;
    if (!g_rom[g_mod].hay) { char m[160]; cpy(m, "Falta la ROM del ", sizeof m); cat(m, MAC_PERFILES[g_mod].largo, sizeof m); cat(m, ". Va en Mi unidad / SOMA MAC / ROM.", sizeof m); avisa(m, 1); return -1; }
    if (__atomic_exchange_n(&g_hilo, 1, __ATOMIC_ACQ_REL)) { avisa("Un momento: SOMA MAC todav\303\255a se est\303\241 apagando.", 1); return -1; }
    g_quiere = 0; g_pausa = 0; g_on = 1; g_ver++;
#ifndef WEB_HOST_TEST
    if (!thread_create("somamac", hilo, rom_dentro ? (void *)1 : 0)) { g_on = 0; g_hilo = 0; avisa("No se pudo encender SOMA MAC (falta memoria).", 1); return -1; }
#else
    (void)hilo; (void)mide; g_hilo = 0; if (arranca(rom_dentro)) { apagada(0); return -1; }
#endif
    return 0;
}
static void apaga(void)
{
    if (!g_on) return;
#ifdef WEB_HOST_TEST
    acaba_de_guardar(); apagada(0);
#else
    quiere(Q_APAGA);
#endif
}
static void pon_vel(int v) { g_vel = v; g_mitad = 0; conf_guarda(); g_ver++; if (g_on) quiere(Q_VEL); }
static void elige(int u, const char *ruta)       /* «» lo saca */
{
    struct disco_mac d; if (((VIEJO && u >= 2) || AP == 1 || (LISA && (u & 1))) && ruta[0]) { avisa(no_duro(), 1); return; }
    if (ruta[0]) for (int k = 0; k < 4; k++) if (k != u && empieza(g_u[k].ruta, ruta) && !g_u[k].ruta[slen(ruta)]) { avisa("Ese disco ya est\303\241 puesto.", 1); return; }
    cpy(d.ruta, ruta, RUTA); if (disco_mide(&d, u)) return;                              /* el que habia sigue puesto */
    g_u[u] = d; if (u == 2 || u == 3) cpy(g_hd[g_mod][u - 2], ruta, RUTA);
    if (VIEJO && !AP && u < 2 && d.sect > 800) avisa("Ese disquete es de m\303\241s de 400 KB: ni el 128K ni el 512K saben leerlo.", 0);
    conf_guarda(); g_ver++; if (g_on) quiere((uint32_t)Q_DISCO << u);
}
static int g_gal, g_gal_ve = 1;                  /* SOMA_1241_MAC_MAS: la primera fila que se ve, y si hay que ir a la del elegido */
/* el nombre de un disco sin su carpeta ni «.img» */
static void disco_nombre(const char *r, char *o, uint32_t cap) { cpy(o, base(r), cap); int n = slen(o); if (n > 4 && igual(o + n - 4, ".img")) o[n - 4] = 0; }
static void cambia_mod(int k)                    /* otro Mac, con sus discos. Solo apagado */
{
    if (g_on || k < 0 || k >= N_MOD || k == g_mod) return;
    char antes[RUTA]; cpy(antes, g_u[2].ruta, RUTA); int ap = MAC_PERFILES[g_mod].ap; dq_de(ap, 0); g_mod = k; if (ap != MAC_PERFILES[k].ap) dq_de(MAC_PERFILES[k].ap, 1);
    g_gal_ve = 1; hd_pon(); g_msg[0] = 0; for (int u = 0; u < 4; u++) (void)disco_mira(u);
    conf_guarda(); g_ver++; if (AP) { avisa(AP == 1 ? "Apple 1: enci\303\251ndelo y teclea. Si est\303\241 su BASIC, se entra con E000R." : "Apple II: con un disquete en la primera unidad arranca de \303\251l; sin ninguno, sale el BASIC.", 0); return; }
    if (LISA && !g_u[2].ruta[0]) { avisa("Apple Lisa: cr\303\251ale abajo un ProFile y arranca del primer disquete del Lisa Office System. F12 es su bot\303\263n de encendido.", 0); return; }
    if (g_msg[0] || igual(antes, g_u[2].ruta)) return;
    char m[200], n[80]; cpy(m, MAC_PERFILES[k].largo, sizeof m); if (VIEJO) { cat(m, ": va solo con disquetes, de 400 KB. Le va el ", sizeof m); cat(m, mfi_sistema(MOD_C[k], n, sizeof n), sizeof m); } else if (g_u[2].ruta[0]) { disco_nombre(g_u[2].ruta, n, sizeof n); cat(m, ": con el disco \302\253", sizeof m); cat(m, n, sizeof m); cat(m, "\302\273", sizeof m); } else { cat(m, ": todav\303\255a sin disco duro. Le va el ", sizeof m); cat(m, mfi_sistema(MOD_C[k], n, sizeof n), sizeof m); }
    avisa(m, 0);
}

/* ---------------------------------------------------------------- un disco duro nuevo, ya con formato */
static const uint32_t TAM[3] = { 20, 80, 250 }; static const char *const TAM_T[3] = { "20 MB", "80 MB", "250 MB" };
static volatile int g_crea; static uint32_t g_crea_mb; static int g_crea_u, g_crea_mod; static char g_crea_r[RUTA];
static int crea_profile(void)                    /* SOMA_1251_LISA: en blanco: el formato se lo da el Lisa. 9.728 bloques de 532 bytes, o el doble */
{
    uint32_t P = 1u << 20, t = (g_crea_mb >= 10 ? 19456u : 9728u) * 532u; uint8_t *b = (uint8_t *)kmalloc(P); int e = !b; if (b) memset(b, 0, P);
    for (uint32_t s = 0; s < t && !e; s += P) { uint32_t n = t - s < P ? t - s : P; e = (s ? unid_anadir(g_crea_r, b, n, 0) : unid_escribir(g_crea_r, b, n, 0)) < 0; }
    if (b) kfree(b);
    if (e) (void)unid_borrar(g_crea_r, 0);
    return e;
}
static int crea_haz(void)
{
    if (MAC_PERFILES[g_crea_mod].ap == 3) return crea_profile();
    struct mhf_vol v; memset(&v, 0, sizeof v); v.sect = g_crea_mb * 2048u; uint32_t m = mhf_meta(v.sect, 0), P = 1u << 20; v.meta = m ? (uint8_t *)kmalloc(m) : 0; uint8_t *b = (uint8_t *)kmalloc(P); int e = !v.meta || !b || mhf_haz(&v, "Disco duro", mac_hora());
    for (uint32_t s = 0; s < v.sect && !e; s += P / 512) {
        memset(b, 0, P); for (uint32_t i = 0; i < P / 512; i++) if ((s + i) * 512 < m || s + i >= v.sect - 2) e |= mhf_lee(&v, s + i, 1, b + i * 512);
        if (!e) e = (s ? unid_anadir(g_crea_r, b, P, 0) : unid_escribir(g_crea_r, b, P, 0)) < 0;
        uint32_t pc = (uint32_t)((uint64_t)(s + P / 512) * 100u / v.sect); if (s / (P / 512) % 8 == 7) { char t[80]; cpy(t, "Preparando el disco duro: ", sizeof t); num(t, pc, sizeof t); cat(t, " %", sizeof t); avisa(t, 0); }
    }
    if (v.meta) kfree(v.meta);
    if (b) kfree(b);
    if (e) (void)unid_borrar(g_crea_r, 0);
    return e;
}
static void crea_hilo(void *a)
{
    (void)a; if (crea_haz()) avisa("No se pudo crear el disco duro: puede que no quepa en Mi unidad.", 1);
    else if (g_crea_mod != g_mod) { cpy(g_hd[g_crea_mod][g_crea_u - 2], g_crea_r, RUTA); conf_guarda(); avisa("Disco duro listo.", 0); }      /* se ha elegido otro mientras se hacia */
    else { elige(g_crea_u, g_crea_r); if (g_u[g_crea_u].ruta[0]) avisa(LISA ? "ProFile listo, en blanco: el instalador del Lisa le da formato." : "Disco duro listo, ya con formato. Para arrancar de \303\251l, instala el sistema desde sus disquetes.", 0); }
    g_crea = 0; g_ver++;
}
static int crea(int u, uint32_t mb)
{
    if (g_crea) return -1;
    if (VIEJO || (LISA && u != 2)) { avisa(no_duro(), 1); return -1; }
    if (!hay_unidad()) { avisa("Para crear un disco duro hace falta Mi unidad (el pendrive de SOMA).", 1); return -1; }
#ifndef WEB_HOST_TEST
    { uint64_t l = 0, t = 0; (void)unid_info(UNID_USUARIO, &l, &t, 0, 0); if (l < ((uint64_t)mb + 8) << 20) { avisa("No queda sitio en Mi unidad para un disco duro de ese tama\303\261o.", 1); return -1; } }
#endif
    mco_carpetas();
    for (uint32_t k = 1; k < 100; k++) { cpy(g_crea_r, LISA ? MCO_RAIZ "/ProFile " : MCO_RAIZ "/Disco ", RUTA); cat(g_crea_r, MAC_PERFILES[g_mod].corto, RUTA); if (k > 1) { cat(g_crea_r, " ", RUTA); num(g_crea_r, k, RUTA); } cat(g_crea_r, ".img", RUTA); uint64_t t; int d; if (unid_tam(g_crea_r, &t, &d)) break; }
    g_crea_mb = mb; g_crea_u = u; g_crea_mod = g_mod; g_crea = 1; avisa("Preparando el disco duro...", 0);
    if (!thread_create("somamac-disco", crea_hilo, 0)) { g_crea = 0; avisa("No hay memoria para crear el disco duro.", 1); return -1; }
    return 0;
}

/* ---------------------------------------------------------------- la ventana */
void mac_app_init(void)                          /* SOMA_1229: 1, leyendo; 2, listo (ver pc_app.c) */
{
    if (g_ini == 2) return;
    int cero = 0; if (!__atomic_compare_exchange_n(&g_ini, &cero, 1, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) { while (g_ini != 2) thread_sleep(1); return; }
    conf_lee(); for (int u = 0; u < 4; u++) (void)disco_mira(u); g_rom[MACP_AP1].hay = g_rom[MACP_AP1].bien = 1; g_ini = 2;
}
static void ficha_cierra(void);
void mac_app_close(void) { ficha_cierra(); apaga(); if (selector_activo(&g_sel)) selector_cierra(&g_sel); }
int  mac_app_encendida(void) { return g_on; }
void mac_app_fin(void) { if (!g_on) return; apaga(); uint64_t t0 = timer_get_uptime_ms(); while (__atomic_load_n(&g_hilo, __ATOMIC_ACQUIRE) && timer_get_uptime_ms() - t0 < 5000) thread_sleep(2); }
static struct mfi g_fic = { .cual = -1 };         /* SOMA_1227_FICHAS: la historia del ordenador elegido */
static int ficha_a(void) { return g_fic.cual >= 0 && !g_on; }
static void ficha_cierra(void) { g_fic.cual = -1; mft_libera(); }
uint32_t mac_app_version(void) { return g_ver + (ficha_a() ? mft_version() : 0u) + (selector_activo(&g_sel) ? selector_gen() * 31u + 1u : 0u); }
enum { Z_ON = 1, Z_RESET, Z_VEL, Z_COMPLETA, Z_MOD, Z_DISCO, Z_SACA, Z_CREA, Z_TAM, Z_DLG_NO, Z_ABRE_ROM, Z_MIRA, Z_COMP, Z_DE_ROM, Z_ABRE_COMP, Z_PANT, Z_FICHA, Z_GAL, Z_PAUSA };
static struct { int x, y, w, h, a, id; } g_z[96]; static int g_nz;
static void zona(int x, int y, int w, int h, int a, int id) { if (g_nz < 96) { g_z[g_nz].x = x; g_z[g_nz].y = y; g_z[g_nz].w = w; g_z[g_nz].h = h; g_z[g_nz].a = a; g_z[g_nz].id = id; g_nz++; } }
static int en(int x, int y, int w, int h) { return g_mx >= x && g_my >= y && g_mx < x + w && g_my < y + h; }
static int boton(int x, int y, const char *s, int e, int principal, int a, int id) { int w = maa_ancho(s, 12, 1) + 28; maa_boton(x, y, w, 28, s, e | (en(x, y, w, 28) ? MAA_ENCIMA : 0), principal); zona(x, y, w, 28, a, id); return w; }
static const char *base(const char *r) { const char *b = r; for (; *r; r++) if (*r == '/') b = r + 1; return b; }
static const char *const PM[4][3] = { { "640 x 480", "832 x 624", "1024 x 768" }, { "Color", "Verde", "\303\201mbar" }, { "640 x 480", "512 x 384", "512 x 384" }, { "640 x 480", "832 x 624", "512 x 384" } };
#define QUE_PM (AP ? 1 : LCF == LC_SONORA || LCF == LC_F108 ? 3 : LCF && LCF < LC_SONORA ? 2 : 0)
#define PANEL_H 52
#define UNID_H  66
static void panel(int x, int y, int w)
{
    maa_caja(x, y, w, PANEL_H, 0); int bx = x + 18, by = y + 12, xe = x + w - 16;
    bx += boton(bx, by, g_on ? "Apagar" : "Encender", !g_on && !g_rom[g_mod].hay ? MAA_NO : 0, !g_on, Z_ON, 0) + 18;
    if (g_on) { bx += boton(bx, by, "Reiniciar", 0, 0, Z_RESET, 0) + 10; bx += boton(bx, by, g_pausa ? "Seguir" : "Pausa", g_pausa ? MAA_PUESTO : 0, 0, Z_PAUSA, 0) + 18; int bw = maa_ancho("Pantalla completa", 12, 1) + 28; if (xe - bw > bx + 200) { xe -= bw; (void)boton(xe, by, "Pantalla completa", 0, 0, Z_COMPLETA, 0); xe -= 16; } }
    if (!g_on) { int bw = maa_ancho("Historia", 12, 1) + 28; if (xe - bw > bx + 200) { xe -= bw; (void)boton(xe, by, "Historia", ficha_a() ? MAA_PUESTO : 0, 0, Z_FICHA, g_mod); xe -= 16; } }
    if (!g_on && g_mod == MACP_CLASSIC && g_rom[g_mod].hay) bx += boton(bx, by, "Arrancar de la ROM", 0, 0, Z_DE_ROM, 0) + 18;
    static const char *const VT[7][4] = { { "8 MHz", "16", "32", "64" }, { "16 MHz", "32", "64", "128" }, { "25 MHz", "50", "100", "200" }, { "1 MHz", "2", "4", "8" }, { "32 MHz", "64", "128", "256" }, { "33 MHz", "66", "132", "264" }, { "5 MHz", "10", "20", "40" } }; const char *const *V = VT[LISA ? 6 : AP ? 3 : MAC_PERFILES[g_mod].mhz > 32 ? 5 : MAC_PERFILES[g_mod].mhz > 25 ? 4 : MAC_PERFILES[g_mod].mhz / 12]; int vw = 4 * 44 + 24;
    if (bx + vw + 70 < xe) {
        maa_texto(bx, by, 28, "Velocidad", 12, SUAVE, 0); bx += maa_ancho("Velocidad", 12, 0) + 8;
        for (int i = 0; i < 4; i++) { int bw = i ? 40 : 64; maa_boton(bx, by + 2, bw, 24, V[i], (i == g_vel ? MAA_PUESTO : 0) | (en(bx, by, bw, 28) ? MAA_ENCIMA : 0), 0); zona(bx, by, bw, 28, Z_VEL, i); bx += bw + 3; }
        bx += 12;
    }
    if (!g_on && (AP || (MAC_PERFILES[g_mod].ii && !MAC_PERFILES[g_mod].mono && LCF != LC_SPICE))) {      /* el monitor de los Mac II; el SE/30, el Classic II y el Color Classic llevan el suyo dentro */
        const char *const *P = PM[QUE_PM]; int a = maa_ancho(P[2], 12, 1) + 24; if (bx + 60 + a < xe) { maa_texto(bx, by, 28, "Monitor", 12, SUAVE, 0); bx += maa_ancho("Monitor", 12, 0) + 8; maa_boton(bx, by + 2, a, 24, P[g_pant], en(bx, by, a, 28) ? MAA_ENCIMA : 0, 0); zona(bx, by, a, 28, Z_PANT, 0); bx += a + 12; } }
    char t[96]; cpy(t, MAC_PERFILES[g_mod].largo, sizeof t); if (g_on && g_mitad) { cat(t, "  (este equipo da ", sizeof t); num(t, mhz_de(vel_ef()), sizeof t); cat(t, " MHz)", sizeof t); }
    if (xe - bx > 90) { int a = maa_ancho(t, 13, 1); maa_texto_en(a < xe - bx ? xe - a : bx, by, xe - bx, 28, t, 13, TINTA, 1, 0); }
}
/* apagada: los ordenadores, y donde van las ROM */
static struct mba g_gb; static struct mba_aviso g_av; static int g_gal_y, g_gal_cols = 1;      /* SOMA_1252_BARRAS: la barra de la galeria, el aviso, donde acaban los ordenadores y cuantos hay en cada fila */
static void galeria(int x, int y, int w, int h)
{
    static const char ROM_L[] = "Para arrancar, cada Mac necesita una copia de su ROM: un archivo de 64 KB a 1 MB (16 KB el Lisa y 12 el Apple II; al 1 no le hace falta). Ponla en esta carpeta:";
    int rh = h > 420 ? 148 : 126, sep = 14, alto = h - rh - 3 * sep, cols = (w - sep) / (180 + sep); if (cols > 5) cols = 5;
    if (cols < 1) cols = 1;
    int filas = (N_MOD + cols - 1) / cols, fv = (alto + sep) / (200 + sep); if (fv > filas) fv = filas;
    if (fv < 1) fv = 1;
    int mas = filas > fv, ch = (alto - (fv - 1) * sep) / fv, cw = (w - (mas ? 40 : 0) - (cols + 1) * sep) / cols; if (cw > 260) cw = 260;
    if (ch > 330) ch = 330;
    int vale = ch > 110 && cw > 90, cuerpo = vale ? fv * (ch + sep) : 0, y0 = y + (h - cuerpo - rh) / 2, x0 = x + (w - (mas ? 40 : 0) - cols * cw - (cols - 1) * sep) / 2, k = 0; if (y0 < y + 6) y0 = y + 6;
    while (k < N_MOD - 1 && MOD_O[k] != g_mod) k++;
    if (g_gal_ve) { g_gal_ve = 0; if (k / cols < g_gal) g_gal = k / cols; if (k / cols >= g_gal + fv) g_gal = k / cols - fv + 1; }
    if (g_gal > filas - fv) g_gal = filas - fv;
    if (g_gal < 0) g_gal = 0;
    if (vale && mas) for (int j = 0; j < 2; j++) { int bx = x0 + cols * (cw + sep) - 2, by = j ? y0 + fv * (ch + sep) - sep - 34 : y0, va = j ? g_gal + fv < filas : g_gal > 0; maa_boton(bx, by, 32, 34, j ? "\342\226\274" : "\342\226\262", (va ? 0 : MAA_NO) | (en(bx, by, 32, 34) ? MAA_ENCIMA : 0), 0); if (va) zona(bx, by, 32, 34, Z_GAL, j); }
    mba_pon(&g_gb, 1, x0 + cols * (cw + sep) + 4, y0 + 40, 26, vale && mas ? fv * (ch + sep) - sep - 80 : 0, g_gal, fv, filas, fv); mba_pinta(&g_gb, g_mx, g_my); g_gal_cols = cols; g_gal_y = vale ? y0 + cuerpo - 6 : y + h - 12;
    if (vale) for (int q = g_gal * cols; q < N_MOD && q < (g_gal + fv) * cols; q++) {
        int i = MOD_O[q], cx = x0 + q % cols * (cw + sep), cy = y0 + (q / cols - g_gal) * (ch + sep), si = i == g_mod, hay = g_rom[i].hay; maa_ventana(cx, cy, cw, ch, MAC_PERFILES[i].largo, si); zona(cx, cy, cw, ch, Z_MOD, i);
        int dis = ch > 230 ? 18 : 0; { int b = ch > 170 ? 58 : 34; maa_compacto(cx + 14, cy + b, cw - 28, ch - b - 62 - dis, MOD_D[i], hay); }
        if (dis) { char dn[100], q[80]; if (g_hd[i][0][0]) { disco_nombre(g_hd[i][0], q, sizeof q); cpy(dn, q, sizeof dn); } else cpy(dn, MAC_PERFILES[i].ap == 1 ? "Sin discos" : MAC_PERFILES[i].viejo ? "Solo disquetes" : "Sin disco duro", sizeof dn); maa_texto_en(cx + 8, cy + ch - 52, cw - 16, 18, dn, 11, SUAVE, 0, 1); }
        if (ch > 170) { int fw = maa_ancho("Ficha", 11, 1) + 18, fx = cx + cw - fw - 9; maa_boton(fx, cy + 30, fw, 22, "Ficha", en(fx - 3, cy + 27, fw + 6, 28) ? MAA_ENCIMA : 0, 0); zona(fx - 3, cy + 27, fw + 6, 28, Z_FICHA, i); }
        maa_texto_en(cx + 8, cy + ch - 52 - dis, cw - 16, 18, MOD_A[i], 12, SUAVE, 0, 1);
        const char *s = i == MACP_AP1 && !g_rom[i].ruta[0] ? "Listo, sin ROM" : hay ? g_rom[i].bien ? "ROM lista" : "ROM con fallos" : "Falta la ROM"; int a = maa_ancho(s, 12, 1), ax = cx + (cw - a - 20) / 2; maa_marca(ax, cy + ch - 27, 13, hay); maa_texto(ax + 20, cy + ch - 30, 19, s, 12, hay ? g_rom[i].bien ? VERDE : ROJO : TINTA, 1);
    }
    int rw = cols * cw + (cols - 1) * sep, ry = y0 + cuerpo; if (rw < 300) { rw = w - 20; x0 = x + 10; }
    maa_ventana(x0, ry, rw, rh, "D\303\263nde van las ROM", 1); int tx = x0 + 16, tw = rw - 32;
    if (!hay_unidad()) { maa_texto_en(tx, ry + 30, tw, 22, "Las ROM se guardan en Mi unidad, el pendrive de SOMA, y ahora no est\303\241.", 13, ROJO, 1, 0); return; }
    maa_texto_en(tx, ry + 28, tw, 20, maa_ancho(ROM_L, 12, 0) <= tw ? ROM_L : "Cada Mac necesita una copia de su ROM. Ponla en esta carpeta:", 12, TINTA, 0, 0);
    maa_texto_en(tx, ry + 48, tw, 24, "Mi unidad / SOMA MAC / ROM", 15, TINTA, 1, 0);
    char t[320]; t[0] = 0; if (g_otras[0]) { cpy(t, "Reconocidas, para m\303\241s adelante: ", sizeof t); cat(t, g_otras, sizeof t); cat(t, ". ", sizeof t); }
    if (g_raras) { num(t, (uint32_t)g_raras, sizeof t); cat(t, g_raras == 1 ? " archivo de la carpeta no es una ROM conocida." : " archivos de la carpeta no son ROM conocidas.", sizeof t); }
    if (!t[0]) cpy(t, "El nombre da igual: se reconoce por lo que lleva dentro. Tambi\303\251n puedes soltarla encima de esta ventana.", sizeof t);
    int by = ry + rh - 38, corte = 0;
    if (maa_ancho(t, 12, 0) > tw && ry + 108 <= by) for (int i = 0, c; t[i]; i++) if (t[i] == ' ') { c = t[i]; t[i] = 0; if (maa_ancho(t, 12, 0) <= tw) corte = i; t[i] = (char)c; }      /* en dos lineas, si no cabe */
    if (corte) { t[corte] = 0; maa_texto_en(tx, ry + 88, tw, 20, t + corte + 1, 12, SUAVE, 0, 0); }
    maa_texto_en(tx, ry + 72, tw, 20, t, 12, SUAVE, 0, 0);
    int bx = tx + 2; bx += boton(bx, by, "Abrir la carpeta", 0, 0, Z_ABRE_ROM, 0) + 12; if (bx + 120 < x0 + rw) (void)boton(bx, by, "Volver a mirar", 0, 0, Z_MIRA, 0);
}
static uint32_t g_luces_v; static int g_ux[5], g_uy, g_uw;
static uint32_t luces(void) { uint32_t v = 0; uint64_t t = timer_get_uptime_ms(); for (int u = 0; u < 5; u++) if (g_luz[u] && t - g_luz[u] < 90) v |= 1u << u; return v; }
static void tam_texto(char *d, const struct disco_mac *u) { uint32_t k = u->sect / 2; if (k == 1440) cat(d, "1,44 MB", 40); else if (k < 1024) { num(d, k, 40); cat(d, " KB", 40); } else { num(d, (k + 512) / 1024, 40); cat(d, " MB", 40); } if (u->solo) cat(d, ", solo leer", 40); }
static void unidades(int x, int y, int w)
{
    static const char *const T[5] = { "Disquete", "Disquete 2", "Disco duro", "Disco duro 2", "Compartida" }; maa_caja(x, y, w, UNID_H, 1); g_uw = (w - 16 - 4 * 8) / 5; g_uy = y + 8; g_luces_v = luces();
    for (int i = 0; i < 5; i++) {
        int cx = x + 8 + i * (g_uw + 8), cy = y + 8, ch = UNID_H - 15, hay = i == 4 ? g_comp : g_u[i].ruta[0] != 0, no = LISA ? (i & 1) || i == 4 : VIEJO && (i == 4 ? g_on || AP : i >= 2 || AP == 1), e = !no && en(cx, cy, g_uw, ch), der = 8, luz = (int)(g_luces_v >> i & 1); g_ux[i] = cx;
        fb_fill_rrect_aa(cx, cy, g_uw, ch, 5, 0xFF000000u); fb_fill_rrect_aa(cx + 1, cy + 1, g_uw - 2, ch - 2, 4, no ? 0xFFDEDCD2u : e ? 0xFFFFFFFFu : 0xFFF1F0EAu); if (!no) zona(cx, cy, g_uw, ch, i == 4 ? g_on && !g_comp ? Z_COMP : Z_ABRE_COMP : Z_DISCO, i);
        maa_unidad(cx + 9, cy + 9, ch - 18, i == 4 ? MAA_CARPETA : i < 2 ? MAA_DISQ : MAA_DURO, hay || (i == 4 && !g_on), luz);
        if (hay) { int sx = cx + g_uw - 18, es = en(sx - 12, cy, 30, ch); maa_expulsar(sx, cy + ch / 2, es ? TINTA : 0x0084827Au); zona(sx - 12, cy, 30, ch, Z_SACA, i); der = 32; }
        int crear = i >= 2 && i < 4 && !hay && !g_crea && !no; char d[40], corto[90]; d[0] = 0; if (no) cat(d, i == 4 ? "no la entiende" : LISA ? "no lo lleva" : i < 2 ? "no los lleva" : "no los conoce", sizeof d); else if (i == 4) cat(d, hay ? "puesta en el Mac" : g_on ? "Pulsa para ponerla" : "Arrastra aqu\303\255 archivos", sizeof d); else if (hay) tam_texto(d, &g_u[i]); else cat(d, crear ? "Crear uno" : "Pulsa para poner uno", sizeof d);
        int lx = cx + ch + 2, lw = g_uw - ch - der - 4; if (maa_ancho(d, 11, 0) > lw) d[0] = 0;
        maa_texto_en(lx, cy + (d[0] ? 5 : 0), lw, d[0] ? 22 : ch, hay && i < 4 ? mba_corta(corto, sizeof corto, base(g_u[i].ruta), 12, 1, lw) : LISA && i == 2 ? "ProFile" : T[i], 12, TINTA, 1, 0); if (d[0]) maa_texto_en(lx, cy + 26, lw, 18, d, 11, crear ? 0x001E4FA3u : SUAVE, 0, 0);
        if (crear) { if (d[0]) zona(lx - 4, cy + 24, maa_ancho(d, 11, 0) + 12, ch - 24, Z_CREA, i); }
    }
}
/* la pantalla, con el punto cuadrado; a ser posible, un numero entero de veces: los dibujos de puntos salen limpios */
static void encaja(int px, int py, int pw, int ph, int todo)
{
    int iw = g_iw ? g_iw : 512, ih = g_ih ? g_ih : 342, k = pw / iw < ph / ih ? pw / iw : ph / ih, dw = pw, dh = dw * ih / iw; if (dh > ph) { dh = ph; dw = dh * iw / ih; }
    if (k >= 1 && (todo || k * iw * 100 >= dw * 62)) { dw = k * iw; dh = k * ih; }
    g_dx = px + (pw - dw) / 2; g_dy = py + (ph - dh) / 2; g_dw = dw; g_dh = dh;
}
static void en_pausa(int x, int y, int w, int h)
{
    static const char T[] = "En pausa. Pulsa aqu\303\255 para seguir."; int a = maa_ancho(T, 13, 1) + 40; fb_fill_rect_alpha(x, y, w, h, 0x70000000u); if (a > w) return;
    maa_ventana(x + (w - a) / 2, y + h / 2 - 34, a, 68, "SOMA MAC", 1); maa_texto_en(x + (w - a) / 2 + 6, y + h / 2 - 12, a - 12, 46, T, 13, TINTA, 1, 1);
}
static void pinta_pantalla(void)
{
    if (!g_iw) { fb_fill_rect((uint32_t)g_dx, (uint32_t)g_dy, (uint32_t)g_dw, (uint32_t)g_dh, 0x00303632u); return; }
    if (g_dw % g_iw == 0 && g_dh % g_ih == 0) fb_blit_scale(g_dx, g_dy, g_dw, g_dh, g_img[g_cual], g_iw, g_ih, g_iw); else fb_blit_scale_nitida(g_dx, g_dy, g_dw, g_dh, g_img[g_cual], g_iw, g_ih, g_iw);
}
void mac_app_render(uint32_t ux, uint32_t uy, uint32_t uw, uint32_t uh, int focused)
{
    (void)focused; mac_app_init(); g_usada_t = timer_get_uptime_ms(); int x = (int)ux, y = (int)uy, w = (int)uw, h = (int)uh, uy0 = y + h - UNID_H; g_nz = 0; g_visto = mac_app_version();
    int px = x, py = y + PANEL_H, pw = w, ph = uy0 - py; panel(x, y, w); unidades(x, uy0, w);
    if (pw > 80 && ph > 80) {
        maa_fondo(px, py, pw, ph);
        if (g_on) {
            encaja(px + 16, py + 16, pw - 32, ph - 32, 0); fb_fill_rrect_aa(g_dx - 13, g_dy - 13, g_dw + 26, g_dh + 26, 12, 0xFF000000u); fb_fill_rrect_aa(g_dx - 12, g_dy - 12, g_dw + 24, g_dh + 24, 11, 0xFFD6D4C8u); fb_fill_rrect_aa(g_dx - 5, g_dy - 5, g_dw + 10, g_dh + 10, 6, 0xFF111110u);
            pinta_pantalla(); if (g_pausa) en_pausa(g_dx, g_dy, g_dw, g_dh);
        } else if (ficha_a()) mfi_pinta(&g_fic, px, py, pw, ph, g_mx, g_my);
        else galeria(px, py, pw, ph);
        if (g_msg[0]) mba_avisa(&g_av, 1, px, pw, g_on ? py + ph - 12 : ficha_a() ? py + ph - 80 : g_gal_y, g_msg, g_msg_malo, g_mx, g_my);      /* SOMA_1252: sin tapar los botones de la carpeta de las ROM */
    }
    if (g_dlg) {
        int cw = w - 40 < 520 ? w - 40 : 520, cx = x + (w - cw) / 2, cy = y + (h - 176) / 2; g_nz = 0; zona(x, y, w, h, Z_DLG_NO, 0); zona(cx, cy, cw, 176, 0, 0);
        fb_fill_rect_alpha(x, y, w, h, 0x60000000u); maa_ventana(cx, cy, cw, 176, LISA ? "Un ProFile nuevo" : "Un disco duro nuevo", 1);
        maa_texto_en(cx + 20, cy + 36, cw - 40, 22, LISA ? "Se guarda en Mi unidad, en la carpeta SOMA MAC, en blanco." : "Se guarda en Mi unidad, en la carpeta SOMA MAC, ya con formato.", 13, TINTA, 0, 0); maa_texto_en(cx + 20, cy + 60, cw - 40, 22, "Luego se instala el sistema desde sus disquetes.", 13, TINTA, 0, 0);
        int qx = cx + 24; for (int i = 0; i < (LISA ? 2 : 3); i++) qx += boton(qx, cy + 122, LISA ? i ? "10 MB" : "5 MB" : TAM_T[i], 0, i == 1, Z_TAM, i) + 14;
        (void)boton(cx + cw - 24 - maa_ancho("Cancelar", 12, 1) - 28, cy + 122, "Cancelar", 0, 0, Z_DLG_NO, 0);
    }
    if (selector_activo(&g_sel)) selector_dibuja(&g_sel, x, y, w, h, g_mx, g_my);
}
void mac_app_pinta_completa(uint32_t W, uint32_t H) { g_nz = 0; g_visto = mac_app_version(); encaja(0, 0, (int)W, (int)H, 1); pinta_pantalla(); }
/* soltar archivos: una ROM, a su carpeta; una imagen de disco encima de una unidad, a esa unidad; lo demas, a la carpeta compartida */
static int es_rom(const char *r) { uint64_t t = 0; int d = 0, b = 0; const char *q = 0; if (unid_tam(r, &t, &d) || d || t < 256 || t > MAQ_ROM_MAX || (t & 0xFF)) return 0; static uint8_t z[65536]; uint32_t n = t < 65536 ? (uint32_t)t : 65536; if (unid_leer(r, 0, z, n) != (int)n) return 0; (void)mac_rom_que(z, n, &q, &b); return q != 0; }
static int es_disco(const char *r) { static const char *const E[] = { ".img", ".dsk", ".image", ".dc42", ".hda", ".hfs", ".ima", ".toast", ".iso", ".cdr", ".do", ".po", ".nib" }; for (uint32_t i = 0; i < sizeof E / sizeof *E; i++) if (acaba(r, E[i])) return 1; return 0; }
static int unidad_en(int32_t mx, int32_t my) { if (my >= g_uy && my < g_uy + UNID_H - 15) for (int u = 0; u < 5; u++) if (mx >= g_ux[u] && mx < g_ux[u] + g_uw) return u; return -1; }
static uint32_t una_ruta(const char *rutas, uint32_t n, char *r) { uint32_t i = 0; while (i < n && rutas[i] != '\n' && i + 1 < RUTA) { r[i] = rutas[i]; i++; } r[i] = 0; return i == n || (i + 1 == n && rutas[i] == '\n'); }
const char *mac_app_encima(const char *rutas, uint32_t n, int32_t mx, int32_t my)
{
    static char r[RUTA]; if (!n || selector_activo(&g_sel) || g_dlg) return 0;
    int una = (int)una_ruta(rutas, n, r), u = unidad_en(mx, my); if (u != 4 && !g_on && es_rom(r)) return "Copiar en ROM";
    if (una && es_disco(r) && u >= 0 && u < 4) return u < 2 ? u ? "Poner como disquete 2" : "Poner como disquete" : g_on ? 0 : u == 3 ? "Poner como disco duro 2" : "Poner como disco duro";
    return u >= 0 && u < 4 ? 0 : "Copiar en Compartida";
}
static void suelto(const char *m, int mal) { avisa(m, mal); g_luz[4] = timer_get_uptime_ms(); }
static void suelto_rom(const char *m, int mal) { avisa(m, mal); }
void mac_app_suelta(const char *rutas, uint32_t n, int32_t mx, int32_t my)
{
    const char *a = mac_app_encima(rutas, n, mx, my); if (!a) return;
    if (a[0] == 'P') { static char r[RUTA]; (void)una_ruta(rutas, n, r); elige(unidad_en(mx, my), r); return; }
    if (!hay_unidad()) { avisa("Para eso hace falta Mi unidad (el pendrive de SOMA).", 1); return; }
    int rom = a[10] == 'R', e = rom ? pcx_recibe_en(rutas, n, MCO_RAIZ, MCO_ROM, " archivo copiado en la carpeta de las ROM.", " archivos copiados en la carpeta de las ROM.", suelto_rom)
        : pcx_recibe_en(rutas, n, MCO_RAIZ, MCO_CARPETA, g_comp ? " archivo copiado. Exp\303\272lsala en el Mac y vuelve a ponerla para verlo." : " archivo copiado en Compartida.", g_comp ? " archivos copiados. Exp\303\272lsala en el Mac y vuelve a ponerla para verlos." : " archivos copiados en Compartida.", suelto);
    if (e) avisa("Espera a que acabe la copia anterior.", 1); else avisa(rom ? "Copiando en la carpeta de las ROM..." : "Copiando en Compartida...", 0);
}
static void abre(const char *c)
{
    if (!hay_unidad()) { avisa("Esa carpeta est\303\241 en Mi unidad (el pendrive de SOMA).", 1); return; }
    mco_carpetas();
#ifndef WEB_HOST_TEST
    gui_open_file_manager(c);
#else
    (void)c;
#endif
}
#ifdef WEB_HOST_TEST
const struct mba *mac_app_barra(void) { return &g_gb; }
int mac_app_donde(int a, int id, int *x, int *y) { for (int i = g_nz - 1; i >= 0; i--) if (g_z[i].a == a && g_z[i].id == id) { *x = g_z[i].x + g_z[i].w / 2; *y = g_z[i].y + g_z[i].h / 2; return 1; } return 0; }
#endif
/* sacar un disco desde la ventana. Lo suyo es hacerlo en el Mac, que asi acaba de escribir: la primera vez se avisa y la segunda se saca */
static void saca(int u)
{
    static uint64_t t; static int cual = -1; uint64_t a = timer_get_uptime_ms(); if (g_on && !AP && !(cual == u && a - t < 7000)) { cual = u; t = a; avisa(u >= 2 && u < 4 ? "Ap\303\241galo antes de quitar un disco duro. Si pulsas otra vez, se quita ahora." : LISA ? "Mejor en el Lisa: elige el disquete y, en su men\303\272, expulsarlo. Si pulsas otra vez, se saca ahora." : "Mejor en el Mac: arrastra el disco a su papelera. Si pulsas otra vez, se saca ahora.", 0); return; }
    cual = -1; if (u == 4) quiere(Q_QUITA); else elige(u, "");
}
/* SOMA_1227_FICHAS: lo que contesta la ficha */
static void ficha_haz(int r)
{
    if (r == MFI_USA) { char c[24]; (void)mfi_clave(g_fic.cual, c, sizeof c); for (int k = 0; k < N_MOD; k++) if (empieza(c, MOD_C[k]) && !c[slen(MOD_C[k])]) cambia_mod(k); g_fic.cual = -1; }
    if (r < 0) avisa("Para guardar las fotos hace falta Mi unidad (el pendrive de SOMA).", 1);
}
#define GALERIA (!g_on && !ficha_a() && !g_dlg)
static void sel_listo(void) { elige(g_sel_u, selector_ruta(&g_sel)); }
int mac_app_click(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
    (void)x; (void)y; (void)w; (void)h; g_mx = mx; g_my = my; g_ver++;
    if (selector_activo(&g_sel)) { if (selector_clic(&g_sel, mx, my) == SEL_LISTO) sel_listo(); return 1; }
    if (g_msg[0] && !g_dlg && mba_aviso_en(&g_av, mx, my)) { g_msg[0] = 0; return 1; }      /* SOMA_1252: el aviso, pulsandolo, se quita */
    if (ficha_a() && !g_dlg) { int r = mfi_clic(&g_fic, mx, my); if (r != MFI_NADA) { ficha_haz(r); return 1; } }
    if (GALERIA && mba_clic(&g_gb, mx, my, &g_gal)) return 1;
    for (int i = g_nz - 1; i >= 0; i--) if (mx >= g_z[i].x && my >= g_z[i].y && mx < g_z[i].x + g_z[i].w && my < g_z[i].y + g_z[i].h) {
        int id = g_z[i].id;
        switch (g_z[i].a) {
        case Z_ON: if (g_on) apaga(); else (void)enciende(0); break;
        case Z_DE_ROM: (void)enciende(1); break;
        case Z_RESET: g_pausa = 0; quiere(Q_REINICIA); break;
        case Z_PAUSA: pausa(!g_pausa); break;
        case Z_COMPLETA: pide_completa(); break;
        case Z_VEL: pon_vel(id); break;
        case Z_PANT: g_pant = (g_pant + 1) % N_PANT; conf_guarda(); break;
        case Z_FICHA: if (ficha_a()) g_fic.cual = -1; else mfi_abre(&g_fic, MFI_MAC, mfi_busca(MOD_C[id])); break;
        case Z_MOD: cambia_mod(id); break;
        case Z_GAL: g_gal += id ? 1 : -1; break;
        case Z_SACA: saca(id); break;
        case Z_CREA: g_dlg = id; break;
        case Z_TAM: { int u = g_dlg; g_dlg = 0; (void)crea(u, LISA ? id ? 10 : 5 : TAM[id]); break; }
        case Z_DLG_NO: g_dlg = 0; break;
        case Z_ABRE_ROM: abre(MCO_ROM); break;
        case Z_MIRA: g_rom_firma = 0; avisa("Mirando la carpeta...", 0); break;
        case Z_COMP: if (hay_unidad()) { quiere(Q_PON); avisa("Compartida est\303\241 puesta. Cuando acabes, arr\303\241strala a la papelera del Mac: as\303\255 se guarda lo nuevo.", 0); } else avisa("La carpeta compartida est\303\241 en Mi unidad (el pendrive de SOMA).", 1); break;
        case Z_ABRE_COMP: abre(MCO_CARPETA); break;
        case Z_DISCO: {
            char c[RUTA]; cpy(c, g_u[id].ruta, sizeof c); { int n = slen(c); while (n && c[n - 1] != '/') n--; c[n > 1 ? n - 1 : 0] = 0; }
            g_sel_u = id; selector_abre(&g_sel, SEL_ABRIR, id < 2 ? AP ? "Elegir un disquete del Apple II (.dsk, .do, .po, .nib)" : LISA ? "Elegir un disquete del Lisa (.dc42, .image, .img, .dsk)" : "Elegir un disquete (.img, .dsk, .image)" : LISA ? "Elegir un ProFile (.img, .dc42, .image)" : "Elegir un disco duro (.img, .hda, .iso)", c[0] ? c : "/usuario", 0, id < 2 ? AP ? "dsk,do,po,nib" : "img,dsk,image,dc42,ima,hfs" : "img,hda,dsk,image,dc42,hfs,iso,toast,cdr"); break; }
        default: break;
        }
        return 1;
    }
    if (g_pausa && en_pantalla(mx, my)) { pausa(0); return 1; }
    if (en_pantalla(mx, my)) { g_agarra = 1; raton_mira(mx, my, 1); g_izq = timer_get_uptime_ms() + 60; }
    return 1;
}
int mac_app_tapa(int32_t mx, int32_t my) { return g_usa && !g_pausa && en_pantalla(mx, my) && !selector_activo(&g_sel) && !g_dlg; }
int mac_app_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel, int held)
{
    (void)x; (void)y; (void)w; (void)h; int a = -1, b = -1;
    for (int i = 0; i < g_nz; i++) { if (en(g_z[i].x, g_z[i].y, g_z[i].w, g_z[i].h)) a = i; if (mx >= g_z[i].x && my >= g_z[i].y && mx < g_z[i].x + g_z[i].w && my < g_z[i].y + g_z[i].h) b = i; }
    g_mx = mx; g_my = my;
    if (selector_activo(&g_sel)) { int r = selector_arrastra(&g_sel, mx, my, held & 1); if (wheel) { (void)selector_rueda(&g_sel, -wheel); r = 1; } g_ver += (uint32_t)r; return 1; }
    if (ficha_a() && !g_dlg) { int r = mfi_mueve(&g_fic, mx, my, held & 1); if (wheel) r |= mfi_rueda(&g_fic, -wheel); if (r) g_ver++; }
    if (GALERIA) { static int en_b; int e = mba_en(&g_gb, mx, my), r = mba_mueve(&g_gb, my, held & 1, &g_gal) | (e != en_b); en_b = e; if (r) { g_ver++; if (!wheel) return 1; } }
    if (wheel && !g_on && !ficha_a() && !g_dlg) { g_gal -= wheel > 0 ? 1 : -1; g_ver++; return 1; }
    raton_mira(mx, my, held); if (a != b) g_ver++;
    return a != b;
}
int mac_app_key(char c)
{
    if (selector_activo(&g_sel)) { if (selector_tecla(&g_sel, c) == SEL_LISTO) sel_listo(); g_ver++; return 1; }
    if (g_dlg) { if (c == 27) { g_dlg = 0; g_ver++; } return 1; }
    if (g_on && g_pausa) { if (c == 13 || c == ' ') pausa(0); return 1; }
    if (g_on) { if (c == 13 && teclado_pulsada(0x38) && !teclado_pulsada(0x1C)) pide_completa(); else if (AP) letra_ap(c, keyboard_last_mods()); else toque(c, keyboard_last_mods()); return 1; }
    if (ficha_a()) { int r = mfi_tecla(&g_fic, c); if (r != MFI_NADA) { g_ver++; return 1; } }
    if (c == 2 || c == 6 || c == 14 || c == 16) {                        /* SOMA_1252: con las flechas se elige el ordenador */
        int k = 0; while (k < N_MOD - 1 && MOD_O[k] != g_mod) k++;
        k += c == 2 ? -1 : c == 6 ? 1 : c == 14 ? g_gal_cols : -g_gal_cols; if (k >= 0 && k < N_MOD) cambia_mod(MOD_O[k]);
        g_ver++; return 1;
    }
    if (mba_tecla(&g_gb, c, 1, &g_gal)) { g_ver++; return 1; }
    if (c == '\n' || c == '\r') { (void)enciende(0); return 1; }
    return 0;
}
int mac_app_tick(void)
{
    g_usada_t = timer_get_uptime_ms();
    { static int habia; int hay = ficha_a(); if (habia && !hay) mft_libera(); habia = hay; }      /* SOMA_1230 */
    if (g_msg[0] && timer_get_uptime_ms() - g_msg_t > 8000) { g_msg[0] = 0; g_ver++; }
    if (g_on && luces() != g_luces_v) g_ver++;
    return mac_app_version() != g_visto;
}

/* ---------------------------------------------------------------- las ordenes */
static void linea(char *o, uint32_t max, const char *a, const char *b) { cat(o, a, max); cat(o, b, max); cat(o, "\n", max); }
int mac_cmd(const char *a, char *o, uint32_t max)
{
    static const char *const U[4] = { "  Disquete 1: ", "  Disquete 2: ", "  Disco duro 1: ", "  Disco duro 2: " };
    mac_app_init(); if (max) o[0] = 0;
    while (*a == ' ') a++;
    if (!*a || empieza(a, "estado") || empieza(a, "roms")) {
        roms_vigila(); linea(o, max, "SOMA MAC: ", g_on ? "encendido" : "apagado"); linea(o, max, "  M\303\241quina: ", MAC_PERFILES[g_mod].largo); cat(o, "  Velocidad: ", max); num(o, mhz_de(vel_ef()), max); cat(o, " MHz\n", max);
        for (int u = 0; u < 4; u++) linea(o, max, U[u], g_u[u].ruta[0] ? g_u[u].ruta : "vac\303\255o");
        linea(o, max, "  Compartida: ", g_comp ? "puesta en el Mac" : "sin poner");
        linea(o, max, "  Las ROM van en ", MCO_ROM);
        for (int j = 0; j < N_MOD; j++) { int m = MOD_O[j]; cat(o, "    ", max); cat(o, MAC_PERFILES[m].largo, max); linea(o, max, ": ", m == MACP_AP1 && !g_rom[m].ruta[0] ? "no le hace falta: lleva un monitor de SOMA" : !g_rom[m].hay ? "falta" : g_rom[m].bien ? "lista" : "est\303\241, pero su suma no cuadra"); }
        if (g_otras[0]) linea(o, max, "    Para m\303\241s adelante: ", g_otras);
        return 1;
    }
    if (empieza(a, "enciende")) { roms_vigila(); linea(o, max, enciende(empieza(a, "enciende rom")) ? g_msg : "SOMA MAC: encendido", ""); return 1; }
    if (empieza(a, "apaga")) { apaga(); linea(o, max, "SOMA MAC: apagado", ""); return 1; }
    if (empieza(a, "reinicia")) { if (g_on) quiere(Q_REINICIA); linea(o, max, g_on ? "SOMA MAC: reiniciado" : "SOMA MAC: est\303\241 apagado", ""); return 1; }
    if (empieza(a, "velocidad ")) { for (int i = 0; i < 4; i++) if (a[10] == '0' + VEL[i] && !a[11]) { pon_vel(i); cat(o, "Velocidad: ", max); num(o, mhz_de(VEL[i]), max); cat(o, " MHz\n", max); return 1; } linea(o, max, "Velocidades: 1, 2, 4 y 8 veces la de verdad", ""); return 1; }
    if (empieza(a, "modelo ")) {
        if (g_on) { linea(o, max, "SOMA MAC: ap\303\241galo antes de cambiar de m\303\241quina", ""); return 1; }
        int k = 0, l; while (k < N_MOD && (!empieza(a + 7, MOD_C[k]) || (l = slen(MOD_C[k]), a[7 + l] && a[7 + l] != ' '))) k++;
        if (k == N_MOD) { linea(o, max, "Modelos: apple1, apple2, lisa, 128k, 512k, plus, se, ii, iix, se30, iicx, iici, classic, lc, classicii, lcii, iivx, colorclassic, lciii, lc475, centris650, quadra650, performa580 y performa630", ""); return 1; }
        cambia_mod(k); linea(o, max, "M\303\241quina: ", MAC_PERFILES[k].largo); linea(o, max, "  Disco duro: ", g_u[2].ruta[0] ? g_u[2].ruta : "ninguno"); return 1;
    }
    if (empieza(a, "monitor")) { if (a[7] == ' ' && a[8] >= '1' && a[8] < '1' + N_PANT) { g_pant = a[8] - '1'; conf_guarda(); g_ver++; } if (AP) { linea(o, max, "Monitor: ", g_pant == 2 ? "\303\241mbar" : g_pant ? "verde" : "color"); return 1; }
        linea(o, max, "Monitor: ", MAC_PERFILES[g_mod].mono || LCF == LC_SPICE ? "el de dentro" : PM[QUE_PM][g_pant]); return 1; }
    { int d = empieza(a, "disquete "), q = empieza(a, "duro "), i = d ? 9 : 5; if ((d || q) && (a[i] == '1' || a[i] == '2') && a[i + 1] == ' ') { const char *r = a + i + 2; int fuera = empieza(r, "fuera") && !r[5]; g_msg[0] = 0; elige((q ? 2 : 0) + a[i] - '1', fuera ? "" : r); linea(o, max, g_msg[0] ? g_msg : fuera ? "Disco fuera" : "Disco puesto: ", g_msg[0] || fuera ? "" : r); return 1; } }
    if (empieza(a, "crea ")) { uint32_t mb = 0; for (const char *s = a + 5; *s >= '0' && *s <= '9' && mb < 10000; s++) mb = mb * 10 + (uint32_t)(*s - '0'); if (LISA ? mb != 5 && mb != 10 : mb < 5 || mb > 2000) { linea(o, max, LISA ? "Un ProFile es de 5 o de 10 MB" : "Un disco duro de SOMA MAC mide entre 5 y 2000 MB", ""); return 1; } (void)crea(g_u[2].ruta[0] ? 3 : 2, mb); linea(o, max, g_msg, ""); return 1; }
    if (empieza(a, "compartida ")) { if (!g_on) { linea(o, max, "SOMA MAC: est\303\241 apagado", ""); return 1; } int p = empieza(a + 11, "pon"); if (p && (VIEJO || LISA)) { linea(o, max, LISA ? "El Lisa no entiende la carpeta compartida" : AP ? "El Apple II no entiende la carpeta compartida" : "El 128K y el 512K no entienden la carpeta compartida: va como un disco duro", ""); return 1; } quiere(p ? Q_PON : Q_QUITA); linea(o, max, p ? "Compartida: puesta" : "Compartida: fuera", ""); return 1; }
    if (empieza(a, "copia ")) { uint32_t n = (uint32_t)slen(a + 6); mac_app_suelta(a + 6, n, -1, -1); linea(o, max, g_msg, ""); return 1; }      /* como soltarlo en la ventana */
    if (empieza(a, "pausa")) { if (g_on) pausa(!g_pausa); linea(o, max, !g_on ? "SOMA MAC: est\303\241 apagado" : g_pausa ? "SOMA MAC: en pausa" : "SOMA MAC: sigue", ""); return 1; }
    if (empieza(a, "completa")) { if (g_on) pide_completa(); linea(o, max, g_on ? "SOMA MAC: pantalla completa (Alt+Intro para salir)" : "SOMA MAC: est\303\241 apagado", ""); return 1; }
    if (empieza(a, "informe")) {
        if (!g_on) { linea(o, max, "SOMA MAC: est\303\241 apagado", ""); return 1; }
        g_txt_ok = 0; quiere(Q_INFORME); for (int i = 0; i < 100 && !g_txt_ok && g_on; i++) thread_sleep(10);
        linea(o, max, "Ventana: ", gui_mac_delante() ? "delante" : "detr\303\241s (las teclas no le llegan)"); if (g_txt_ok && hay_unidad() && unid_escribir(MCO_RAIZ "/informe.txt", g_txt, (uint64_t)slen(g_txt), 0) >= 0) linea(o, max, "Guardado entero en Mi unidad / SOMA MAC / informe.txt", "");
        g_txt[1500] = 0; cat(o, g_txt_ok ? g_txt : "", max); return 1;
    }
    if (empieza(a, "teclea ")) {
        if (!g_on) { linea(o, max, "SOMA MAC: est\303\241 apagado", ""); return 1; }
        if (g_tec_i < g_tec_n) { linea(o, max, "SOMA MAC: a\303\272n est\303\241 tecleando", ""); return 1; }
        uint32_t n = 0; for (const char *s = a + 7; *s && n < sizeof g_tec; s++) g_tec[n++] = *s == '~' ? '\r' : *s;
        g_tec_f = 0; g_tec_i = 0; g_tec_n = n; linea(o, max, "Tecleado", ""); return 1;
    }
    if (empieza(a, "ficha")) {                   /* SOMA_1227_FICHAS */
        const char *q = a + 5; while (*q == ' ') q++;
        if (!*q) q = MOD_C[g_mod];
        if (!mfi_orden(q, o, max)) { linea(o, max, "Fichas: apple1, apple2, lisa, 128k, 512k, plus, se, ii, iix, se30, classic, iicx, iici, lc, classicii, lcii, colorclassic, lciii, iivx, lc475, centris650, quadra650, performa580, performa630, 8086, 286, 386, 486, pentium y mmx", ""); return 1; }
        mfi_abre(&g_fic, MFI_MAC, mfi_busca(q)); g_ver++; return 1;
    }
    if (empieza(a, "fotos")) { linea(o, max, mfi_todas() ? "Hace falta Mi unidad (el pendrive de SOMA) para guardar las fotos" : "Bajando las fotos de las fichas a Mi unidad / SOMA FICHAS", ""); return 1; }
    linea(o, max, "Uso: abrir somamac [enciende | enciende rom (el disco que lleva dentro el Classic) | apaga | reinicia | pausa | modelo apple1|apple2|lisa|128k|512k|plus|se|ii|iix|se30|iicx|iici|classic|lc|classicii|lcii|iivx|colorclassic|lciii|lc475|centris650|quadra650|performa580|performa630 | monitor 1|2|3 | disquete 1|2 RUTA|fuera | duro 1|2 RUTA|fuera | crea MB | compartida pon|quita | copia RUTA | velocidad 1|2|4|8 | completa | teclea TEXTO (~ es Intro; ^, Comando) | informe | roms | ficha [ORDENADOR] | fotos | estado]", "");
    return 1;
}
