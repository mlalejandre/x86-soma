/* SOMA_1203_PC_VENTANA: la ventana de SOMA PC (ver pc_app.h).
 * Un hilo («somapc») marca el ritmo: cada 16 ms le pide a la maquina lo que ha pasado de tiempo, le da las teclas, atiende los
 * sectores que pide y recoge la pantalla. La ventana solo pinta lo ultimo recogido y apunta lo que se quiere (g_quiere): quien habla
 * con la maquina es siempre el hilo. */
#include <stddef.h>
#include "pc_app.h"
#include "rueda.h"   /* SOMA_1304_RUEDA */
#include "pc_aspecto.h"
#include "pc_suelta.h"
#include "pc_cdimg.h"
#include "../core/pc_abi.h"
#include "fb.h"
#include "web_font.h"
#include "gui_font.h"
#include "mem.h"
#include "idt.h"
#include "fs.h"
#include "thread.h"
#include "clipboard.h"
#include "selector.h"
#include "pc_unidad.h"
#include "pc_fat.h"
#include "pc_juegos.h"
#include "pc_comparte.h"
#include "pc_red_scom.h"
#include "pc_vudu_com.h"
#include "pc_vudu.h"
#include "maq_ficha.h"
#include "maq_foto.h"
#include "emu_ritmo.h"
#ifndef WEB_HOST_TEST
#include "unidades.h"
#include "audio_sys.h"
#include "hora.h"
#include "gui.h"
#endif
#if defined(__x86_64__) && !defined(WEB_HOST_TEST)
#define PC_REMOTO 1
#include "sandbox.h"
#include "usermode.h"
extern const uint8_t _binary_pcsvc_elf_start[], _binary_pcsvc_elf_end[];
#else
#include "pc_motor.h"
#endif

#define CONF "/etc/somapc.conf"
#define CARPETA "/usuario/SOMA PC"
#define RUTA 256
#define FF(c) (0xFF000000u | (c))
#define C_VEN   0x000B1018u
#define C_CAJA  0x00172033u
#define C_CAJA2 0x00223050u
#define C_TXT   0x00E8EEF8u
#define C_DIM   0x0091A0BAu
#define C_AZUL  0x000284C7u
#define C_VERDE 0x0034D399u
#define C_ROJO  0x00F87171u
#define BAR() __asm__ volatile ("" ::: "memory")

void teclas_f_emula(uint8_t *k);                /* backlight.c */
int  gui_pc_delante(void);                       /* gui.c: las teclas son para esta ventana */
void gui_despierta(void);
int  keyboard_last_mods(void);                    /* console.c: 1 Control, 2 Mayus, 4 tecla especial */
static void cpy(char *d, const char *s, uint32_t cap) { uint32_t i = 0; for (; s && s[i] && i + 1 < cap; i++) d[i] = s[i]; d[i] = 0; }
static void cat(char *d, const char *s, uint32_t cap) { uint32_t n = 0; while (n < cap && d[n]) n++; for (; *s && n + 1 < cap; s++) d[n++] = *s; if (n < cap) d[n] = 0; }
static void num(char *d, uint32_t v, uint32_t cap) { char b[12]; int i = 11; b[i] = 0; do b[--i] = (char)('0' + v % 10); while (v /= 10); cat(d, b + i, cap); }
static int empieza(const char *s, const char *p) { while (*p) if (*s++ != *p++) return 0; return 1; }

/* ---------------------------------------------------------------- lo que hay elegido */
struct unidad_pc { char ruta[RUTA]; uint32_t sect; int solo; };
static struct unidad_pc g_u[3];                  /* A:, B: y C: */
/* SOMA_1229_MAQ_HILOS: los discos que la maquina tiene puestos. Solo los toca su hilo, que los copia de g_u al cambiarlos: leer o escribir un disco cede la CPU, y si
 * mientras tanto se elegia otro en la ventana, el sector del viejo acababa escrito en el nuevo */
static struct unidad_pc g_m[3];
/* SOMA_1209_PC_386: la velocidad, en instrucciones por milisegundo, con el ordenador al que se parece; y la maquina: Classic o 386 (los perfiles
 * de pc_maq.c), cada una con la suya */
#define N_VEL 10
static const uint32_t VEL[N_VEL] = { 330, 750, 1300, 2700, 6000, 20000, 30000, 60000, 110000, 180000 };
static const char *const VEL_T[N_VEL] = { "XT a 4,77 MHz", "XT a 8 MHz", "286 a 12 MHz", "386 a 16 MHz", "386 a 33 MHz", "486 a 50 MHz", "486 a 66 MHz", "Pentium a 75 MHz", "Pentium a 133 MHz", "Pentium a 200 MHz" };
#define N_PER 6               /* SOMA_1213_PC_PENTIUM: las cuatro */
static const char *const PER_T[N_PER] = { "8086, 640 KB", "386, 4 MB", "486, 16 MB", "Pentium, 32 MB", "286, 2 MB", "Pentium MMX, 64 MB" };
static const uint8_t PER_O[N_PER] = { 0, 4, 1, 2, 3, 5 };      /* SOMA_1217_PC_286_MMX: en que orden se ensenan (los numeros se guardan) */
static const char *const PER_C[N_PER] = { "classic", "386", "486", "pentium", "286", "mmx" };
static const uint32_t PER_RAM[N_PER] = { 640u * 1024u, (4096u + 1024u) * 1024u, (16384u + 2048u) * 1024u, (32768u + 4096u) * 1024u + PCZ_MEM, 2048u * 1024u, (65536u + 4096u) * 1024u + PCZ_MEM };      /* con la de video y la de la Voodoo */
static int g_vels[N_PER] = { 0, 4, 6, 8, 2, 9 }, g_per;
static volatile int g_lento;               /* SOMA_1218_PC_ASPECTO: el boton Turbo, sin apretar: como un XT (4,77) o un AT de 8 MHz */
static const uint16_t MHZ[N_VEL] = { 477, 800, 1200, 1600, 3300, 5000, 6600, 7500, 13300, 20000 };      /* por cien */
static volatile uint64_t g_luz[5];         /* la ultima vez que se uso cada unidad: A:, B:, C:, S: y el CD */
static struct { char ruta[RUTA]; volatile int quiere; } g_cd;      /* SOMA_1219_PC_CD: el disco del lector (D:) */
static volatile uint32_t g_da = 100;     /* SOMA_1213_PC_PENTIUM: que parte de esa velocidad da este equipo, en tanto por ciento (ver mide) */
/* SOMA_1211_PC_JUEGOS: la lista de juegos; mientras se juega a uno, la maquina y la velocidad son las suyas */
#define CONF_J "/etc/somapc_juegos.conf"
static struct pcj *g_j; static volatile int g_jug = -1; static int g_jn, g_vista, g_jdes, g_jcab; static int g_jt; static char g_jq[13];      /* SOMA_1294_QUITAR_JUEGOS: g_jt, contando los quitados, que van detras de los g_jn; g_jq: el que se va a quitar */
static int per_a(void) { int k = g_jug; return k >= 0 ? g_j[k].per : g_per; }        /* el hilo la pone a -1 al apagarse: se mira una vez */
static int vel_a(void) { int k = g_jug; return k >= 0 ? g_j[k].vel : g_vels[g_per]; }
/* SOMA_1277_VELOCIDAD_DE_VERDAD: cada ordenador, a las velocidades a las que se vendio; y el boton Turbo, en los que lo llevaban (los Pentium ya no) */
static const uint8_t V_MIN[N_PER] = { 0, 3, 5, 7, 1, 9 }, V_MAX[N_PER] = { 1, 4, 6, 8, 2, 9 }, V_SUYA[N_PER] = { 0, 4, 6, 8, 2, 9 };
static int vel_vale(int per, int v) { return v < V_MIN[per] ? V_MIN[per] : v > V_MAX[per] ? V_MAX[per] : v; }
static const char *vel_t(int per, int v) { return per == 4 && v == 1 ? "286 a 8 MHz" : VEL_T[v]; }
static int turbo_hay(void) { int p = per_a(); return p != 3 && p != 5 && vel_a() > (p ? 1 : 0); }
static int vel_ef(void) { return g_lento && turbo_hay() ? per_a() ? 1 : 0 : vel_a(); }      /* la de ahora: sin turbo, la lenta */
/* SOMA_1236_DISCO_DE_CADA_UNO: el disco duro de cada ordenador (el que se ve en C: es el del elegido), y lo que ya se ha puesto en el: 1, las lineas de S:; 2, y la del sonido */
static char g_c_de[N_PER][RUTA]; static uint8_t g_s_de[N_PER];
#define g_s_hecho g_s_de[g_per]
static int igual(const char *a, const char *b); static const char *base(const char *r);
static void s_marca(int v) { for (int i = 0; i < N_PER; i++) if (i == g_per || igual(g_c_de[i], g_c_de[g_per])) g_s_de[i] = (uint8_t)v; }      /* dos ordenadores pueden llevar el mismo */
static volatile int g_ini; static int g_on;                   /* g_on: 0 apagada, 1 encendida */
static uint32_t g_ver = 1, g_visto;
static char g_msg[160]; static uint64_t g_msg_t; static int g_msg_malo;
static struct selector g_sel; static int g_sel_u, g_dlg; static int32_t g_mx, g_my;
/* lo que la ventana le pide al hilo */
enum { Q_APAGA = 1, Q_REINICIA = 2, Q_VEL = 4, Q_DISCO = 8, Q_TEXTO = 64, Q_CD = 128 };   /* Q_DISCO << u */
/* SOMA_1256_ADELANTO: despues de darle los sectores que pedia, la maquina suele contestar en unas decimas de milisegundo; dormir uno entero cada vez era casi todo lo que
 * tardaban los discos. Unas vueltas cediendo la CPU y, si no llega, a dormir como siempre */
static int g_cerca;
static volatile uint32_t g_quiere, g_letras; static volatile int g_hilo;
static void quiere(uint32_t q) { __atomic_fetch_or(&g_quiere, q, __ATOMIC_ACQ_REL); }
/* la pantalla: el hilo escribe en la que no se ve y cambia */
static uint32_t *g_img[2]; static volatile int g_cual, g_iw, g_ih;
static volatile uint32_t g_mips_k, g_nucleo;
static void avisa(const char *s, int malo) { cpy(g_msg, s, sizeof g_msg); g_msg_t = timer_get_uptime_ms(); g_msg_malo = malo; g_ver++; gui_despierta(); }
/* SOMA_1257_PAUSA: 1, pedida; 2, ya callada. El ordenador se queda como esta; si se le pide algo (otro disco, reiniciar), se atiende */
static volatile int g_pausa; static void pausa(int si) { g_pausa = si; g_ver++; gui_despierta(); }

static void conf_lee(void)
{
    uint32_t n = 0; char *b = vfs_read_alloc(CONF, &n);
    if (!b) return;
    for (char *p = b; *p; ) {
        char *f = p; while (*f && *f != '\n') f++;
        char c = *f; *f = 0;
        if ((p[0] == 'A' || p[0] == 'B') && p[1] == ' ') cpy(g_u[p[0] - 'A'].ruta, p + 2, RUTA);
        else if (p[0] == 'C' && p[1] == ' ') { for (int i = 0; i < N_PER; i++) cpy(g_c_de[i], p + 2, RUTA); }      /* de antes del 1236: uno para todos */
        else if (p[0] == 'C' && p[1] >= '0' && p[1] < '0' + N_PER && p[2] == ' ') cpy(g_c_de[p[1] - '0'], p + 3, RUTA);
        else if (empieza(p, "SC ")) { for (int i = 0; i < N_PER && p[3 + i] >= '0' && p[3 + i] <= '2'; i++) g_s_de[i] = (uint8_t)(p[3 + i] - '0'); }
        else if (p[0] == 'D' && p[1] == ' ') cpy(g_cd.ruta, p + 2, RUTA);
        else if (empieza(p, "S 1") || empieza(p, "S 2")) { for (int i = 0; i < N_PER; i++) g_s_de[i] = (uint8_t)(p[2] - '0'); }
        else if (empieza(p, "VEL ") && 1) { const char *q = p + 3; for (int i = 0; i < N_PER && q[0] == ' ' && q[1] >= '0' && q[1] < '0' + N_VEL; i++, q += 2) g_vels[i] = vel_vale(i, q[1] - '0'); }
        else if (empieza(p, "PC ") && p[3] >= '0' && p[3] < '0' + N_PER) g_per = p[3] - '0';
        if (!c) break;
        p = f + 1;
    }
    kfree(b); cpy(g_u[2].ruta, g_c_de[g_per], RUTA);
}
/* SOMA_1229_MAQ_HILOS: la configuracion se guarda desde tres hilos (la ventana, la Terminal y el de la maquina), y escribir en el disco cede la CPU. Escribe uno solo;
 * si mientras tanto alguien mas quiere, ese mismo la vuelve a escribir al acabar: nunca se mezclan dos, y la ultima que queda es la ultima de verdad */
static void conf_escribe(void)
{
    static char b[(4 + N_PER) * RUTA + 192]; b[0] = 0; if (g_cd.ruta[0]) { cat(b, "D ", sizeof b); cat(b, g_cd.ruta, sizeof b); cat(b, "\n", sizeof b); }
    for (int i = 0; i < 2; i++) if (g_u[i].ruta[0]) { char k[3] = { (char)('A' + i), ' ', 0 }; cat(b, k, sizeof b); cat(b, g_u[i].ruta, sizeof b); cat(b, "\n", sizeof b); }
    for (int i = 0; i < N_PER; i++) { char k[4] = { 'C', (char)('0' + i), ' ', 0 }; cat(b, k, sizeof b); cat(b, g_c_de[i], sizeof b); cat(b, "\n", sizeof b); }
    cat(b, "SC ", sizeof b); for (int i = 0; i < N_PER; i++) num(b, g_s_de[i], sizeof b);
    cat(b, "\n", sizeof b);
    cat(b, "VEL", sizeof b); for (int i = 0; i < N_PER; i++) { cat(b, " ", sizeof b); num(b, (uint32_t)g_vels[i], sizeof b); } cat(b, "\nPC ", sizeof b); num(b, (uint32_t)g_per, sizeof b); cat(b, "\n", sizeof b);
    uint32_t n = 0; while (b[n]) n++;
    (void)vfs_write(CONF, b, n);
}
static void conf_guarda(void)
{
    static volatile int va, otra; otra = 1; if (g_ini != 2 || __atomic_exchange_n(&va, 1, __ATOMIC_ACQ_REL)) return;
    do { while (otra) { otra = 0; conf_escribe(); } __atomic_store_n(&va, 0, __ATOMIC_RELEASE); } while (otra && !__atomic_exchange_n(&va, 1, __ATOMIC_ACQ_REL));
}
/* ---------------------------------------------------------------- las imagenes de disco */
static int64_t tam_de(const char *r, int *solo)
{
    *solo = 1;
#ifndef WEB_HOST_TEST
    uint64_t t = 0; int dir = 0;
    if (unid_tam(r, &t, &dir) == 0) { *solo = 0; return dir ? -1 : (int64_t)t; }
#endif
    return vfs_size(r);
}
static int disco_lee(const struct unidad_pc *u, uint32_t lba, uint32_t n, uint8_t *b) { return vfs_read_at(u->ruta, (uint64_t)lba * 512u, b, n * 512u) == (int)(n * 512u) ? 0 : -1; }
static int disco_escribe(const struct unidad_pc *u, uint32_t lba, uint32_t n, const uint8_t *b)
{
    if (u->solo) return -1;
#ifndef WEB_HOST_TEST
    return unid_pwrite(u->ruta, (uint64_t)lba * 512u, b, n * 512u, 0) >= 0 ? 0 : -1;
#else
    (void)lba; (void)n; (void)b; return -1;
#endif
}
/* mira la imagen elegida para u: 0 bien; -1 no vale (y dice por que) */
static int disco_mide(struct unidad_pc *d, int u)
{
    d->sect = 0;
    if (!d->ruta[0]) return 0;
    int solo; int64_t t = tam_de(d->ruta, &solo);
    const char *m = 0;
    if (t < 0) m = "No se encuentra la imagen del disco.";
    else if (t & 511 || !t) m = "Esa imagen no es de un disco: su tama\303\261o no son sectores de 512 bytes.";
    else if (u < 2 && t > 2880 * 1024) m = "Esa imagen es demasiado grande para un disquete: ponla en C:.";
    else if (u == 2 && t < 1024 * 1024) m = "Esa imagen es demasiado peque\303\261a para un disco duro.";
    else if (t >> 9 > 0x0FFFFFFF) m = "Esa imagen es demasiado grande.";
    if (m) { avisa(m, 1); d->ruta[0] = 0; return -1; }
    d->sect = (uint32_t)(t >> 9); d->solo = solo;
    return 0;
}
static int igual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
/* SOMA_1229: se mide una copia (cede la CPU) y se cambia de golpe, si entre tanto no se ha puesto otro */
static int disco_mira(int u) { struct unidad_pc d = g_u[u]; char r[RUTA]; cpy(r, d.ruta, RUTA); int e = disco_mide(&d, u); if (igual(g_u[u].ruta, r)) g_u[u] = d; return e; }

/* ---------------------------------------------------------------- hablar con la maquina */
static struct pc_ctl *g_c;
#ifdef PC_REMOTO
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
/* SOMA_1205_PC_COMPARTIDA: una peticion de la unidad S:, sobre una copia (el proceso no puede cambiarla mientras se mira) */
static uint8_t *g_fb;                            /* struct pcr_op y sus datos */
static void atiende_archivo(void)
{
    struct pcr_op *o = (struct pcr_op *)(void *)g_fb; uint8_t *d = g_fb + PCR_DATOS;
    pasa(PC_BUF_OFF, g_fb, sizeof *o, 0);
    if (o->op == PCR_ESCRIBE && o->n <= PCR_MAX) pasa(PC_BUF_OFF + PCR_DATOS, d, o->n, 0);
    if (o->op >= PCR_CD_TOC) { pci_atiende(o, d); if (o->op != PCR_CD_TOC) g_luz[4] = timer_get_uptime_ms(); } else { pcs_atiende(o, d); g_luz[3] = timer_get_uptime_ms(); }
    if (o->res > 0 && (o->op == PCR_LEE || o->op >= PCR_CD_TOC)) pasa(PC_BUF_OFF + PCR_DATOS, d, (uint32_t)o->res, 1);
    if (o->res > 0 && o->op == PCR_LISTA) pasa(PC_BUF_OFF + PCR_DATOS, d, (uint32_t)o->res * (uint32_t)sizeof(struct pcr_ent), 1);
    pasa(PC_BUF_OFF, g_fb, sizeof *o, 1);
}
static int orden(uint32_t cmd)                   /* 0 hecha; -1 el proceso murio o no contesta */
{
    if (!vivo()) return -1;
    g_c->cmd = cmd; BAR();
    uint32_t seq = g_c->seq + 1; g_c->seq = seq;
    usermode_avisa(g_idx);
    uint64_t t0 = timer_get_uptime_ms(), t1 = t0; int vueltas = g_cerca ? 400 : 0; g_cerca = 0;
    while (g_c->hecho != seq) {
        uint32_t f = g_c->f_pide;
        if (g_fb && f != g_c->f_hecho) { BAR(); atiende_archivo(); BAR(); g_c->f_hecho = f; usermode_avisa(g_idx); t0 = timer_get_uptime_ms(); if (g_quiere & Q_APAGA && t0 - t1 > 2000) return -1; vueltas = 400; thread_yield(); continue; }      /* SOMA_1229: pedir archivos sin parar no impide apagarlo */
        if (!vivo() || timer_get_uptime_ms() - t0 > 5000) return -1;
        if (vueltas && timer_get_uptime_ms() - t0 < 2) { vueltas--; thread_yield(); } else thread_sleep(1);
        BAR();
    }
    BAR();
    return 0;
}
static void maq_apaga(void)
{
    if (g_idx < 0) return;
    if (vivo()) { g_c->cmd = PC_C_FIN; BAR(); g_c->seq = g_c->seq + 1; usermode_avisa(g_idx); uint64_t t0 = timer_get_uptime_ms(); while (vivo() && timer_get_uptime_ms() - t0 < 300) thread_sleep(2); }
    sbx_termina(&g_rc, g_idx, &g_sh);
    g_idx = -1; g_c = 0;
}
static int maq_enciende(const struct pc_req *q, uint32_t ram)
{
    sbx_prepare(&g_rc, 0, (const uint8_t *)q, sizeof *q, ram + (2u << 20));
    g_idx = sbx_lanza_ex(&g_rc, "somapc", _binary_pcsvc_elf_start, (size_t)(_binary_pcsvc_elf_end - _binary_pcsvc_elf_start), 0x7FFFFFFFu, 1u << SYS_SLEEP, &g_sh, PC_SH_VA, PC_SH_PAGES, SBX_L_AVISO | SBX_L_NUCLEO);      /* SOMA_1240_MAQ_NUCLEO */
    if (g_idx < 0) { g_idx = -1; return -1; }
    g_c = (struct pc_ctl *)(uintptr_t)g_sh.frames[0];
    uint64_t t0 = timer_get_uptime_ms();
    while (g_c->estado == PC_E_ARRANCANDO && vivo() && timer_get_uptime_ms() - t0 < 10000) thread_sleep(2);
    BAR();
    if (g_c->estado != PC_E_LISTO || g_c->magic != PC_MAGIC || g_c->version != PC_VERSION) { maq_apaga(); return -1; }
    return 0;
}
#else
static struct pc_motor *g_mo; static uint8_t *g_ram, *g_mimg, *g_mbuf, *g_mson; static struct pc_ctl g_ctl; static uint8_t *g_fb;
static int archivo(void *x, struct pcr_op *o, uint8_t *d) { (void)x; if (o->op >= PCR_CD_TOC) pci_atiende(o, d); else pcs_atiende(o, d); return 0; }
static void pasa(uint32_t off, uint8_t *p, uint32_t n, int escribe) { uint8_t *f = off >= PC_SON_OFF ? g_mson + (off - PC_SON_OFF) : off >= PC_BUF_OFF ? g_mbuf + (off - PC_BUF_OFF) : g_mimg + (off - PC_IMG_OFF); if (escribe) memcpy(f, p, n); else memcpy(p, f, n); }
static int orden(uint32_t cmd) { pcmo_orden(g_mo, cmd); return 0; }
static void maq_apaga(void) { if (g_mo) kfree(g_mo); if (g_ram) kfree(g_ram); if (g_mimg) kfree(g_mimg); if (g_mbuf) kfree(g_mbuf); if (g_mson) kfree(g_mson); g_mo = 0; g_ram = g_mimg = g_mbuf = g_mson = 0; g_c = 0; }
static int maq_enciende(const struct pc_req *q, uint32_t ram)
{
    g_mo = (struct pc_motor *)kmalloc(sizeof *g_mo); g_ram = (uint8_t *)kmalloc(ram); g_mimg = (uint8_t *)kmalloc(PC_IMG_MAX); g_mbuf = (uint8_t *)kmalloc(PC_BUF_MAX); g_mson = (uint8_t *)kmalloc(PC_SON_MAX * 4u);
    g_c = &g_ctl; memset(g_c, 0, sizeof *g_c);
    if (!g_mo || !g_ram || !g_mimg || !g_mbuf || !g_mson || pcmo_enciende(g_mo, g_c, g_mimg, g_mbuf, g_mson, g_ram, ram, q, archivo)) { maq_apaga(); return -1; }
    return 0;
}
#endif

/* ---------------------------------------------------------------- las teclas */
/* escribir solo (la orden «teclea»): codigo de cada letra en un teclado de EE. UU. */
static char g_tec[512]; static volatile uint32_t g_tec_i, g_tec_n; static uint32_t g_tec_f;
static int cod_de(char ch, int *may)
{
    static const char B[] = "\0\0331234567890-=\b\tqwertyuiop[]\r\0asdfghjkl;'`\0\\zxcvbnm,./\0*\0 ", A[] = "\0\033!@#$%^&*()_+\b\tQWERTYUIOP{}\r\0ASDFGHJKL:\"~\0|ZXCVBNM<>?\0*\0 ";
    for (int i = 1; i < 58; i++) { if (B[i] == ch && ch) { *may = 0; return i; } if (A[i] == ch && ch) { *may = 1; return i; } }
    return 0;
}
/* SOMA_1206_PC_VGA: el raton: la ventana apunta donde esta dentro de la pantalla y el hilo se lo pasa. Un clic corto dura al menos tres pasos */
static volatile int g_dx, g_dy, g_dw, g_dh;      /* donde se pinto la pantalla */
static volatile uint32_t g_rx = 32768, g_ry = 32768, g_rb, g_usa; static volatile uint64_t g_izq, g_der; static int g_agarra;
static int en_pantalla(int32_t mx, int32_t my) { return g_on && g_iw && mx >= g_dx && my >= g_dy && mx < g_dx + g_dw && my < g_dy + g_dh; }
static void raton_mira(int32_t mx, int32_t my, int bot)
{
    if (!g_on || g_dw < 1 || g_dh < 1) { g_rb = 0; return; }
    int32_t x = mx - g_dx, y = my - g_dy; x = x < 0 ? 0 : x >= g_dw ? g_dw - 1 : x; y = y < 0 ? 0 : y >= g_dh ? g_dh - 1 : y;
    g_rx = (uint32_t)x * 65536u / (uint32_t)g_dw; g_ry = (uint32_t)y * 65536u / (uint32_t)g_dh;
    if (!(bot & 1)) g_agarra = 0;
    if ((bot & 4) && en_pantalla(mx, my)) g_der = timer_get_uptime_ms() + 50;
    g_rb = (uint32_t)(g_agarra ? 1 : 0) | ((bot & 2) && en_pantalla(mx, my) ? 2u : 0u);
}
static volatile int32_t g_ex, g_ey;              /* SOMA_1257_RATON_JUEGOS */
void pc_app_empuja(int32_t dx, int32_t dy, uint32_t W, uint32_t H) { static int32_t rx, ry; (void)H; if (!g_on || g_dw < 1 || g_dh < 1 || !W) return; rx += dx * 640; ry += dy * 400; g_ex += rx / g_dw; g_ey += ry / g_dh; rx %= g_dw; ry %= g_dh; }
static volatile uint64_t g_completa_t;
static void pide_completa(void) { g_pausa = 0; uint64_t t = timer_get_uptime_ms(); g_completa_t = t ? t : 1; gui_despierta(); }
int pc_app_completa_pedida(void) { uint64_t t = g_completa_t; g_completa_t = 0; return t && g_on && timer_get_uptime_ms() - t < 5000; }
static uint32_t botones(void) { uint64_t t = timer_get_uptime_ms(); return g_rb | (t < g_izq ? 1u : 0u) | (t < g_der ? 2u : 0u); }
/* SOMA_1210_PC_COMPLETA: los toques tan cortos que se aprietan y se sueltan entre dos miradas (con el equipo cargado, o en un emulador): la letra si
 * llega a la ventana, y si a los 40 ms esa tecla no se ha visto apretada, se le da a DOS un toque. Solo las que estan en el mismo sitio en todos los teclados */
static struct { uint8_t k; uint64_t t; } g_toque[16]; static volatile uint32_t g_toque_i, g_toque_n; static uint64_t g_vista_t[256]; static int g_toque_f;
static void toque(char c, int mods)
{
    static const struct { char c; uint8_t k; } E[] = { { 16, 0xC8 }, { 14, 0xD0 }, { 2, 0xCB }, { 6, 0xCD }, { 1, 0xC7 }, { 5, 0xCF }, { 28, 0xC9 }, { 29, 0xD1 }, { 4, 0xD3 } };
    int may, k = 0;
    if (mods & 4) { for (uint32_t i = 0; i < sizeof E / sizeof E[0]; i++) if (E[i].c == c) k = E[i].k; }
    else if (c == 13 || c == 27 || c == 9 || c == 8 || c == ' ' || (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) k = cod_de(c, &may);
    if (!k || g_toque_n - g_toque_i >= 16) return;
    g_toque[g_toque_n & 15].k = (uint8_t)k; g_toque[g_toque_n & 15].t = timer_get_uptime_ms(); BAR(); g_toque_n++;
}
static void toques(uint8_t *k)                   /* tras leer el estado */
{
    uint64_t t = timer_get_uptime_ms();
    for (int c = 1; c < 256; c++) if (k[c >> 3] >> (c & 7) & 1) g_vista_t[c] = t;
    while (g_toque_i != g_toque_n) {
        uint32_t i = g_toque_i & 15; int c = g_toque[i].k;
        if (!g_toque_f && t < g_toque[i].t + 40) return;
        if (!g_toque_f && g_vista_t[c] + 250 > g_toque[i].t) { g_toque_i++; continue; }        /* ya la vio */
        if (g_toque_f < 3) k[c >> 3] |= (uint8_t)(1 << (c & 7));
        if (++g_toque_f >= 4) { g_toque_f = 0; g_toque_i++; }
        return;
    }
}
static void teclas(uint8_t *k)
{
    for (int i = 0; i < 32; i++) k[i] = 0;
    if (g_tec_i < g_tec_n) {                     /* cada letra, tres pasos apretada y dos suelta */
        int may, c = cod_de(g_tec[g_tec_i], &may);
        if (g_tec_f < 3 && c) { k[c >> 3] |= (uint8_t)(1 << (c & 7)); if (may) k[0x2A >> 3] |= 1 << (0x2A & 7); }
        if (++g_tec_f >= 5) { g_tec_f = 0; g_tec_i++; }
        return;
    }
    if (!gui_pc_delante() || selector_activo(&g_sel) || g_dlg) return;
    for (int c = 1; c < 256; c++) if (teclado_pulsada((uint8_t)c)) k[c >> 3] |= (uint8_t)(1 << (c & 7));
#ifdef __x86_64__
    teclas_f_emula(k);                           /* SOMA_1276_TECLAS_F */
#endif
    /* SOMA_1210_PC_COMPLETA: Alt+Intro es de SOMA; ese Intro no llega a DOS */
    { static int ant; int in = k[0x1C >> 3] >> (0x1C & 7) & 1, alt = k[0x38 >> 3] & 1; if (in && alt && !ant) { ant = 1; pide_completa(); } if (!in) ant = 0; if (ant) { k[0x1C >> 3] &= (uint8_t)~(1 << (0x1C & 7)); g_vista_t[0x1C] = timer_get_uptime_ms(); } }
    toques(k);
}

/* ---------------------------------------------------------------- un paso de la maquina: us microsegundos. 0; -1 se ha caido */
static uint8_t *g_sec;
static int atiende_disco(void)
{
    uint32_t u = g_c->d_unidad, lba = g_c->d_lba, n = g_c->d_n, e = g_c->d_escribe; BAR();       /* cada valor, una sola vez */
    if (u < 3) g_luz[u] = timer_get_uptime_ms();
    int r = -1;
    if (u < 3 && n && n <= PC_BUF_MAX / 512u && g_m[u].sect && lba < g_m[u].sect && n <= g_m[u].sect - lba) {
        if (e) { pasa(PC_BUF_OFF, g_sec, n * 512u, 0); r = disco_escribe(&g_m[u], lba, n, g_sec); }
        else if (!(r = disco_lee(&g_m[u], lba, n, g_sec))) pasa(PC_BUF_OFF, g_sec, n * 512u, 1);
    }
    g_c->d_res = r; BAR(); g_c->d_listo = 1;
    return r;
}
static int pon_disco(int u)
{
    g_m[u] = g_u[u];
    if (u == 2 && g_m[2].sect && !disco_lee(&g_m[2], 0, 1, g_sec)) pasa(PC_BUF_OFF, g_sec, 512, 1);
    g_c->a[0] = (uint32_t)u; g_c->a[1] = g_m[u].sect; g_c->a[2] = (uint32_t)g_m[u].solo;
    return orden(PC_C_DISCO);
}
/* la pantalla en texto, para la orden «texto»: de la pagina 437 a UTF-8 solo las letras del castellano; lo demas, un punto */
static char g_txt[17000]; static volatile int g_txt_ok, g_txt_que;      /* g_txt_que: 1, el informe (SOMA_1216_PC_TECLADO) */
static int texto(void)
{
    g_c->a[0] = (uint32_t)g_txt_que; if (orden(PC_C_TEXTO)) return -1;
    int32_t n = g_c->r[0]; uint32_t j = 0; if (n < 0 || n > 16384) n = 0;
    pasa(PC_BUF_OFF, g_sec, n > 4096 ? 16384 : 4096, 0);
    static const uint8_t L[][2] = { { 0xA0, 0xA1 }, { 0x82, 0xA9 }, { 0xA1, 0xAD }, { 0xA2, 0xB3 }, { 0xA3, 0xBA }, { 0xA4, 0xB1 }, { 0xA5, 0x91 }, { 0x81, 0xBC } };
    for (int32_t i = 0; i < n && j + 3 < sizeof g_txt; i++) {
        uint8_t c = g_sec[i];
        if (c == '\n' || (c >= 32 && c < 127)) { g_txt[j++] = (char)c; continue; }
        uint32_t k = 0; while (k < 8 && L[k][0] != c) k++;
        if (k < 8) { g_txt[j++] = (char)0xC3; g_txt[j++] = (char)L[k][1]; } else g_txt[j++] = '.';
    }
    g_txt[j] = 0; BAR(); g_txt_ok = 1;
    return 0;
}
/* SOMA_1207_PC_SONIDO: lo que suena, a la tarjeta de SOMA. Solo se abre cuando algo suena y se suelta tras cinco segundos callado, para no quitarle el
 * sonido a la musica por tener DOS abierto. El ajuste fino (unas decimas por mil) es el de las demas maquinas (emu_ritmo.h) */
#define SON_FREC 48000u
#define SON_BASE ((int32_t)((int64_t)SON_FREC * 1000000 / PC_SON_HZ) - 1000000)     /* de 49716 a 48000 */
static int16_t *g_son; static uint32_t g_son_n; static int g_son_ab; static uint64_t g_son_t, g_son_prueba; static struct er_ritmo g_son_r;
static void sonido_junta(void)
{
    uint32_t n = g_c->son_n; BAR();
    if (!g_son || !n || n > PC_SON_MAX || n > PC_SON_MAX - g_son_n) return;
    pasa(PC_SON_OFF, (uint8_t *)(g_son + g_son_n * 2), n * 4u, 0); g_son_n += n;
}
#ifndef WEB_HOST_TEST
static int16_t g_son_sal[2 * PC_SON_MAX], g_son_cero[2 * 1024];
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
    uint64_t t = timer_get_uptime_ms(); uint32_t n = g_son_n, k = 0;
    while (k < n * 2 && g_son[k] < 40 && g_son[k] > -40) k++;
    if (k < n * 2) g_son_t = t;
#ifndef WEB_HOST_TEST
    if (!g_son_ab && k < n * 2 && t >= g_son_prueba) {
        if (audio_sys_available() && audio_sys_open(SON_FREC, 0xFFFEu) == 0) { g_son_ab = 1; er_reinicia(&g_son_r); sonido_silencio(ER_OBJETIVO_MS); } else g_son_prueba = t + 1000;
    }
    if (g_son_ab && n) {
        uint32_t d = audio_sys_por_delante_ms();
        g_son_r.ppm = er_ajusta(&g_son_r, d) + SON_BASE;
        if (d < ER_HUECO_MS) sonido_silencio(ER_OBJETIVO_MS - d);
        uint32_t s = er_remuestrea(&g_son_r, g_son, n, g_son_sal, PC_SON_MAX);
        if (d <= ER_SOBRA_MS && s) (void)audio_sys_write(g_son_sal, s * 4u);
    }
#else
    (void)g_son_prueba; (void)g_son_r;
#endif
    if (g_son_ab && t - g_son_t > 5000) sonido_cierra();
}
#if defined(__x86_64__) && !defined(WEB_HOST_TEST)
extern uint64_t tsc_ticks_per_ms;
#define CICLOS_MS tsc_ticks_per_ms
#else
#define CICLOS_MS 0u
#endif
static uint32_t g_trab;                       /* us que ha estado trabajando el procesador, sin los discos ni las esperas */
static int paso(uint32_t us)
{
    g_trab = 0;
    g_son_n = 0;
    uint32_t q = __atomic_exchange_n(&g_quiere, 0, __ATOMIC_ACQ_REL);
    if (q & Q_APAGA) return 1;
    for (int u = 0; u < 3; u++) if ((q >> u) & Q_DISCO && pon_disco(u)) return -1;
    if (q & Q_CD) { const char *e = 0; if (g_cd.ruta[0] && pci_abre(g_cd.ruta, &e)) { avisa(e, 1); g_cd.ruta[0] = 0; } if (!g_cd.ruta[0]) pci_cierra(); g_c->a[0] = PC_U_CD; g_c->a[1] = pci_sectores() != 0; g_c->a[2] = 1; g_ver++; if (orden(PC_C_DISCO)) return -1; }
    if (q & Q_VEL) { g_c->a[0] = VEL[vel_ef()] / 100u * g_da; if (orden(PC_C_VELOCIDAD)) return -1; }
    if (q & Q_REINICIA && orden(PC_C_REINICIA)) return -1;
    if (q & Q_TEXTO && texto()) return -1;
    uint8_t k[32]; teclas(k);
    for (int i = 0; i < 32; i++) g_c->teclas[i] = k[i];
    g_c->raton_x = g_rx; g_c->raton_y = g_ry; g_c->raton_ex = g_ex; g_c->raton_ey = g_ey; g_c->raton_b = selector_activo(&g_sel) || g_dlg ? 0 : botones();
    uint64_t t0 = timer_get_uptime_ms();
    for (;;) {
        g_c->a[0] = us;
        /* SOMA_1262_VELOCIDAD: lo que ha trabajado la maquina, segun ella. Antes se media desde aqui, y contaba tambien lo que se tardaba en leer el CD del pendrive y lo que
         * dormia este hilo hasta mirar: con un CD puesto, un Pentium a 200 MHz bajaba a 28 con el equipo casi parado */
        { uint64_t t = timer_get_uptime_ms(); if (orden(PC_C_CORRE)) return -1; uint64_t w = (uint64_t)g_c->trab[1] << 32 | g_c->trab[0], q = CICLOS_MS; g_trab += w && q ? (uint32_t)(w * 1000u / q) : (uint32_t)(timer_get_uptime_ms() - t) * 1000u; }
        sonido_junta();
        if (!g_c->r[0]) break;
        int32_t f = g_c->r[1]; us = f > 0 && f <= 100000 ? (uint32_t)f : 1;
        (void)atiende_disco(); g_cerca = 1;
        if (timer_get_uptime_ms() - t0 > 60) break;                       /* un disco lento: el tiempo de la maquina espera */
    }
    if (g_c->apaga) return 1;                                              /* SOMA_1270_APAGAR: «Apagar el equipo», desde dentro */
    if (g_son) sonido_saca();
    if (g_letras != g_c->letras) {                /* SOMA_1261_UNIDADES: DOS ya las ve; si no son las de siempre, se dice */
        g_letras = g_c->letras; uint32_t k = g_letras; g_ver++; static char t[96]; t[0] = 0; char L[2] = { (char)(64 + (k & 255)), 0 }, S[2] = { (char)(64 + (k >> 8 & 255)), 0 };
        if (k && (k >> 8 != 19 || ((k & 255) && (k & 255) != 4))) { cat(t, "En DOS: ", sizeof t); if (k & 255) { cat(t, "el CD es ", sizeof t); cat(t, L, sizeof t); cat(t, ":", sizeof t); } if (k >> 8) { cat(t, k & 255 ? " y Compartida es " : "Compartida es ", sizeof t); cat(t, S, sizeof t); cat(t, ":", sizeof t); } avisa(t, 0); }
    }
    g_mips_k = g_c->mips; g_nucleo = g_c->nucleo; g_usa = g_c->raton_usa != 0;
    if (g_c->r[2]) {
        uint32_t w = g_c->w, h = g_c->h; BAR();
        if (w && h && w <= PC_ABI_W && h <= PC_ABI_H) { int o = !g_cual; pasa(PC_IMG_OFF, (uint8_t *)g_img[o], w * h * 4u, 0); g_iw = (int)w; g_ih = (int)h; BAR(); g_cual = o; g_ver++; gui_despierta(); }
    }
    return 0;
}
#ifdef WEB_HOST_TEST
int pc_app_paso(uint32_t us) { return !g_on ? -1 : g_pausa && !g_quiere ? 0 : paso(us); }
const int16_t *pc_app_son(uint32_t *n) { *n = g_son_n; return g_son; }
#endif
static void apagada(int cayo)
{
    if (g_jug >= 0) { g_jug = -1; g_vista = 1; }                          /* de vuelta a la lista */
    maq_apaga(); sonido_cierra();
    pcu_quiere(g_u[2].ruta, 0);                   /* SOMA_1204_PC_DISCO: con la maquina apagada, C: se puede escribir desde SOMA */
    g_on = 0; g_lento = 0; g_usa = g_rb = 0; g_iw = g_ih = 0; g_tec_i = g_tec_n = 0; g_ver++;
    { void *v[5] = { g_img[0], g_img[1], g_sec, g_fb, g_son }; g_img[0] = g_img[1] = 0; g_sec = g_fb = 0; g_son = 0; for (int i = 0; i < 5; i++) if (v[i]) kfree(v[i]); }      /* SOMA_1229: apagada, no ocupa: eran unos 6 MB hasta reiniciar */
    if (cayo) avisa("SOMA PC se ha detenido: ese programa ha roto el emulador (SOMA sigue bien). Vuelve a encenderlo.", 1);
    gui_despierta();
}
/* SOMA_1213_PC_PENTIUM: si el equipo no da para la velocidad pedida, el tiempo de la maquina iria despacio y la musica con el. Mejor un procesador algo mas
 * lento con la hora bien: se mira cuanto se ha tardado (trab) en hacer cuanto (hecho).
 * SOMA_1245_PC_CIRRUS: cuatro veces por segundo y a lo justo. Antes, un momento malo la dejaba en la decima parte, y para volver hacian falta diez segundos con mas de la
 * mitad del equipo libre: en Windows 95 un Pentium a 200 MHz se quedaba en 24. Ahora baja como mucho a la mitad de una vez y sube en cuanto sobra tiempo.
 * SOMA_1279_FRECUENCIA: y solo baja si de verdad falta tiempo: un cuarto de segundo de apuro se recupera despues (el sonido tiene reserva). Se deja un 8 % libre, no un 15 */
static uint32_t ajusta(uint32_t n, uint32_t trab, uint32_t hecho)
{
    uint32_t p = trab * 100u / (hecho ? hecho : 1), q = n;
    if (p > 97) { q = n * 92u / p; if (q < n / 2) q = n / 2; }
    else if (p < 86 && n < 100) { q = p ? n * 92u / p : n * 2; if (q > n + n / 2 + 1) q = n + n / 2 + 1; }
    return q > 100 ? 100 : q < 10 ? 10 : q;
}
static uint32_t g_ocupa;                         /* que parte del tiempo trabaja, en tanto por ciento */
/* debe: ms de la maquina sin hacer. Un apuro de una vez se perdona si aun cabe en la reserva del sonido (80 ms) */
static int perdona(uint32_t p, uint32_t debe, int seguidos) { return p > 97 && p < 180 && debe < 64 && !seguidos; }
static void mide(uint32_t trab, uint32_t hecho, uint32_t debe)
{
    static uint32_t T, H; static int seg; T += trab; H += hecho; if (H < 250000) return;
    uint32_t t = T / 1000u, h = H / 1000u; g_ocupa = t * 100u / h; T = H = 0;
    if (perdona(g_ocupa, debe, seg)) { seg = 1; return; }
    seg = 0; uint32_t n = ajusta(g_da, t, h);
    if (n != g_da) { g_da = n; g_ver++; quiere(Q_VEL); }
}
#ifdef WEB_HOST_TEST
uint32_t pc_app_ajusta(uint32_t n, uint32_t trab, uint32_t hecho) { return ajusta(n, trab, hecho); }
uint32_t pc_app_mide(uint32_t trab, uint32_t hecho, uint32_t debe) { mide(trab, hecho, debe); return g_da; }
#endif
#if defined(__x86_64__) && !defined(WEB_HOST_TEST)      /* SOMA_1279_FRECUENCIA: con un ordenador en marcha, toda la frecuencia del procesador */
void cpupower_empuja(int on);
#define EMPUJA(x) cpupower_empuja(x)
#else
#define EMPUJA(x) ((void)0)
#endif
static int arranca(void);
static void hilo(void *a)
{
    (void)a; EMPUJA(1); int r = arranca() ? 1 : 0;           /* SOMA_1229: encender tambien es cosa de este hilo */
    uint64_t antes = timer_get_uptime_ms(), debe = 0;                     /* debe: tiempo de la maquina por hacer */
    while (!r) {
        if (g_pausa && !g_quiere) { if (g_pausa == 1) { sonido_cierra(); g_pausa = 2; } antes = timer_get_uptime_ms(); debe = 0; thread_sleep(20); continue; }
        uint64_t t = timer_get_uptime_ms(), d = t - antes;
        if (!debe && d < 16) { thread_sleep((uint32_t)(16 - d)); continue; }
        antes = t; debe += d; if (debe > 250) debe = 250;                 /* un paron corto se recupera (si no, el sonido se queda sin reserva y se corta); de uno largo, solo esto */
        uint32_t k = debe > 40 ? 40u : (uint32_t)debe;
        r = paso(k * 1000u); debe -= k; mide(g_trab, k * 1000u, (uint32_t)debe); if (debe < 4) debe = 0;
    }
    apagada(r < 0 && !(g_quiere & Q_APAGA)); EMPUJA(0);
    __atomic_store_n(&g_hilo, 0, __ATOMIC_RELEASE);
}
/* SOMA_1205_PC_COMPARTIDA: la carpeta compartida y, en C:, el programa que la ensena a DOS (C:\SOMA\S.COM). La primera vez que C: tiene un
 * AUTOEXEC.BAT, se le anade la linea que lo carga; si despues se quita, no se vuelve a poner. 1 si hay carpeta */
static int tiene(const char *t, const char *q)
{
    for (; *t; t++) { uint32_t i = 0; while (q[i] && (t[i] >= 'a' && t[i] <= 'z' ? t[i] - 32 : t[i]) == q[i]) i++; if (!q[i]) return 1; }
    return 0;
}
/* la linea, al final de ese archivo de DOS si no tiene ya la marca. 1 si esta */
static int anade(const char *r, const char *marca, const char *linea)
{
    uint32_t n = 0, l = 0; char *b = vfs_read_alloc(r, &n); int esta = b && tiene(b, marca);
    while (linea[l]) l++;
    char *q = esta ? 0 : (char *)kmalloc(n + l + 3);
    if (q) {
        while (n && (b[n - 1] == 26 || b[n - 1] == 0)) n--;                 /* el Ctrl+Z del final */
        if (n) memcpy(q, b, n);
        if (n && q[n - 1] != '\n') { q[n++] = '\r'; q[n++] = '\n'; }
        memcpy(q + n, linea, l);
        esta = vfs_write(r, q, n + l) >= 0;
        kfree(q);
    }
    if (b) kfree(b);
    return esta;
}
/* SOMA_1215_PC_SB16: cada maquina tiene su Sound Blaster (2.0, Pro 2 y 16): la linea que la describe se escribe al encender en C:\SOMA\SONIDO.BAT */
static int slen(const char *s);
#define SONIDO "IF EXIST C:\\SOMA\\SONIDO.BAT CALL C:\\SOMA\\SONIDO.BAT\r\n"
static const char *blaster(void) { static const char *const B[N_PER] = { "SET BLASTER=A220 I5 D1 T3\r\n", "SET BLASTER=A220 I5 D1 P330 T4\r\n", "SET BLASTER=A220 I5 D1 H5 P330 T6\r\n", "SET BLASTER=A220 I5 D1 H5 P330 T6\r\n", "SET BLASTER=A220 I5 D1 T3\r\n", "SET BLASTER=A220 I5 D1 H5 P330 T6\r\n" }; return B[per_a()]; }
/* SOMA_1281_INSTALAR: FreeDOS arranca con los suyos: si estan, los otros no los mira */
static int freedos(void) { return vfs_size(PCU_RUTA "/FDCONFIG.SYS") >= 0 && vfs_size(PCU_RUTA "/FDAUTO.BAT") >= 0; }
#define AUTOEXEC (freedos() ? PCU_RUTA "/FDAUTO.BAT" : PCU_RUTA "/AUTOEXEC.BAT")
#define CONFIG_SYS (freedos() ? PCU_RUTA "/FDCONFIG.SYS" : PCU_RUTA "/CONFIG.SYS")
static int prepara_s(void)
{
#ifndef WEB_HOST_TEST
    if (!unid_activa(UNID_USUARIO)) return 0;
    (void)unid_mkdir(CARPETA, 0); (void)unid_mkdir(PCS_CARPETA, 0);
#endif
    if (!g_u[2].ruta[0] || !pcu_montada()) return 1;
    {   /* SOMA_1211_PC_JUEGOS: AUTOEXEC.BAT llama a este .BAT, que solo existe si se ha pulsado Jugar */
        static char t[400];
        if (g_jug >= 0 && anade(AUTOEXEC, "\\SOMA\\JUEGO", "IF EXIST C:\\SOMA\\JUEGO.BAT CALL C:\\SOMA\\JUEGO.BAT\r\n")) {
            static char u[480]; u[0] = 0; (void)pcj_bat(&g_j[g_jug], t, sizeof t); cat(u, "@", sizeof u); cat(u, blaster(), sizeof u); cat(u, t, sizeof u); uint32_t k = slen(u);
#ifndef WEB_HOST_TEST
            (void)unid_mkdir(PCU_RUTA "/SOMA", 0);
#endif
            (void)vfs_write(PCU_RUTA "/SOMA/JUEGO.BAT", u, k);
            { static const char F[] = "\xB4\x0D\xCD\x21\xB8\xFF\x53\xBB\x4F\x53\xB9\x41\x4D\xCD\x15\xC3"; (void)vfs_write(PCU_RUTA "/SOMA/FIN.COM", F, sizeof F - 1); }      /* escribe lo que quede y apaga (INT 15h, 53FFh) */
        } else if (vfs_size(PCU_RUTA "/SOMA/JUEGO.BAT") >= 0) (void)vfs_write(PCU_RUTA "/SOMA/JUEGO.BAT", "@REM\r\n", 6);
    }
    uint32_t n = 0; char *b = vfs_read_alloc(PCU_RUTA "/SOMA/S.COM", &n);
    int igual = b && n == sizeof PC_SCOM && !memcmp(b, PC_SCOM, n);
    if (b) kfree(b);
#ifndef WEB_HOST_TEST
    if (!igual) { (void)unid_mkdir(PCU_RUTA "/SOMA", 0); (void)unid_escribir(PCU_RUTA "/SOMA/S.COM", PC_SCOM, sizeof PC_SCOM, 0); }
    if (vfs_size(PCU_RUTA "/SOMA/VUDU.COM") != (int)sizeof PC_VUDUCOM) { (void)unid_mkdir(PCU_RUTA "/SOMA", 0); (void)unid_escribir(PCU_RUTA "/SOMA/VUDU.COM", PC_VUDUCOM, sizeof PC_VUDUCOM, 0); }     /* SOMA_1221_PC_VOODOO: la demostracion */
#else
    (void)igual;
#endif
    { static char t[48]; t[0] = 0; cat(t, "@", sizeof t); cat(t, blaster(), sizeof t); (void)vfs_write(PCU_RUTA "/SOMA/SONIDO.BAT", t, slen(t)); }
    if (g_s_hecho == 2 || vfs_size(AUTOEXEC) < 0) return 1;
    if (g_s_hecho == 1) { if (anade(AUTOEXEC, "SOMA\\SONIDO", SONIDO)) { s_marca(2); conf_guarda(); } return 1; }
    if (anade(AUTOEXEC, "\\SOMA\\S\r", "C:\\SOMA\\S\r\n") && anade(CONFIG_SYS, "LASTDRIVE", "LASTDRIVE=Z\r\n")
        && anade(AUTOEXEC, "SOMA\\SONIDO", SONIDO)) { s_marca(2); conf_guarda(); }
    return 1;
}
/* SOMA_1229_MAQ_HILOS: lanzar el proceso, medir los discos y preparar S: tarda (un tercio de segundo en QEMU, y con un pendrive ocupado, segundos). Lo hacia el hilo que
 * pulsaba el boton, el del escritorio, y todo SOMA se quedaba quieto; y como cede la CPU, dos ordenes a la vez lanzaban dos procesos. Ahora el turno se coge de
 * golpe en enciende() y el trabajo es del hilo de la maquina */
static int g_abre_cd;
static int arranca(void)
{
    while (__atomic_load_n(&g_abre_cd, __ATOMIC_ACQUIRE)) thread_sleep(5);
    for (int i = 0; i < 2; i++) if (!g_img[i]) g_img[i] = (uint32_t *)kmalloc(PC_IMG_MAX);
    if (!g_sec) g_sec = (uint8_t *)kmalloc(PC_BUF_MAX);
    if (!g_fb) g_fb = (uint8_t *)kmalloc(PC_BUF_MAX);
    if (!g_son) g_son = (int16_t *)kmalloc(PC_SON_MAX * 4u);          /* sin sitio para el, se juega callado */
    struct pc_req *q = (struct pc_req *)kmalloc(sizeof *q);
    if (!q || !g_sec || !g_img[0] || !g_img[1]) { if (q) kfree(q); avisa("No hay memoria para encender SOMA PC.", 1); return -1; }
    memset(q, 0, sizeof *q);
    for (int u = 0; u < 3; u++) { (void)disco_mira(u); g_m[u] = g_u[u]; q->d[u].total = g_m[u].sect; q->d[u].solo = (uint32_t)g_m[u].solo; }
    if (g_m[2].sect && !disco_lee(&g_m[2], 0, 1, g_sec)) memcpy(q->mbr[0], g_sec, 512);
    { const char *e = 0; if (g_cd.ruta[0] && pci_abre(g_cd.ruta, &e)) { avisa(e, 1); g_cd.ruta[0] = 0; } q->cd = pci_sectores() != 0; }
    q->perfil = (uint32_t)per_a(); q->ipms = VEL[vel_ef()]; q->suya = VEL[vel_a()]; q->arranque = g_jug >= 0; q->compartida = g_fb && prepara_s();
    pcu_quiere(g_u[2].ruta, 1);                   /* desde aqui, C: es de DOS: SOMA solo lo lee */
#ifndef WEB_HOST_TEST
    q->hora = hora_utc_seg() + (int64_t)hora_desfase() * 60;
#endif
    int e = maq_enciende(q, PER_RAM[per_a()]);
    kfree(q);
    if (e) { avisa("No se pudo encender SOMA PC (falta memoria).", 1); return -1; }
    return 0;
}
static volatile int g_jcopia;                    /* SOMA_1281_INSTALAR: se esta anadiendo un juego a C: */
static int enciende(void)
{
    if (g_jcopia) { avisa("Espera un momento: se est\303\241 cambiando la lista de juegos de C:.", 0); return -1; }
    if (g_on) return 0;
    if (__atomic_exchange_n(&g_hilo, 1, __ATOMIC_ACQ_REL)) { avisa("Un momento: SOMA PC todav\303\255a se est\303\241 apagando.", 1); return -1; }
    g_toque_i = g_toque_n; g_toque_f = 0; g_tec_i = g_tec_n = 0;      /* SOMA_1281_INSTALAR: la tecla con que se volvio del juego no es para el siguiente */
    g_quiere = 0; g_letras = 0; g_da = 100; g_pausa = 0; g_on = 1; g_ver++;
#ifndef WEB_HOST_TEST
    if (!thread_create("somapc", hilo, 0)) { apagada(0); g_hilo = 0; avisa("No se pudo encender SOMA PC (falta memoria).", 1); return -1; }
#else
    (void)hilo; g_hilo = 0; if (arranca()) { apagada(0); return -1; }
#endif
    return 0;
}
static void juegos_guarda(void) { static char b[PCJ_MAX * 40]; if (g_j) { uint32_t n = pcj_guarda(g_j, g_jt, b, sizeof b); (void)vfs_write(CONF_J, b, n); } }
static void pon_vel(int v)                       /* SOMA_1277: solo apagado, como cambiar de procesador */
{
    if (g_on) return;
    g_vels[g_per] = vel_vale(g_per, v); conf_guarda(); g_ver++;
}
/* vuelve a leer la carpeta. SOMA_1230: recorrer C: tarda y cede la CPU: se lee en otra lista y se cambia de golpe, si no se ha empezado a jugar */
static volatile int g_jva;
static void juegos_mira(void)
{
    while (__atomic_exchange_n(&g_jva, 1, __ATOMIC_ACQ_REL)) thread_sleep(2);
    if (!g_j) g_j = (struct pcj *)kmalloc(PCJ_MAX * sizeof *g_j);
    struct pcj *l = g_j && g_jug < 0 ? (struct pcj *)kmalloc(PCJ_MAX * sizeof *l) : 0;
    if (l) {
        memset(l, 0, PCJ_MAX * sizeof *l); int k = pcu_juegos(l, PCJ_MAX); if (k < 0) k = 0;
        for (int i = 0; i < k; i++) { l[i].per = 1; l[i].vel = 4; }              /* de primeras, un 386 a 33: lo que les va bien a casi todos los de 1990 a 1993 */
        uint32_t n = 0; char *b = vfs_read_alloc(CONF_J, &n); if (b) { pcj_lee(l, k, b, N_PER, N_VEL); kfree(b); }
        for (int i = 0; i < k; i++) l[i].vel = (uint8_t)vel_vale(l[i].per, l[i].vel);
        if (g_jug < 0) { int v = pcj_aparta(l, k); memcpy(g_j, l, PCJ_MAX * sizeof *l); g_jn = v; g_jt = k; }
        kfree(l);
    }
    __atomic_store_n(&g_jva, 0, __ATOMIC_RELEASE); g_ver++; gui_despierta();
}
static void juegos_hilo(void *a) { (void)a; juegos_mira(); }
static void juegos_pide(void)                     /* desde la ventana: el escritorio no espera al disco */
{
#ifndef WEB_HOST_TEST
    if (g_jva || thread_create("somapc-juegos", juegos_hilo, 0)) return;
#endif
    juegos_hilo(0);
}
static int enciende(void);
static int juega(int i)
{
    if (g_on || i < 0 || i >= g_jn) return -1;
    if (!pcu_montada() || vfs_size(PCU_RUTA "/COMMAND.COM") <= 0) { avisa("Para jugar hace falta DOS en C:. Arranca con el disquete 1 de MS-DOS e inst\303\241lalo.", 1); return -1; }
    g_jug = i; if (enciende()) { g_jug = -1; return -1; }
    g_vista = 0; return 0;
}
static void apaga(void)
{
    if (!g_on) return;
#ifdef WEB_HOST_TEST
    apagada(0);
#else
    quiere(Q_APAGA);
#endif
}
static char g_carp[RUTA];                        /* el ultimo disquete o CD que se puso: el selector se abre en su carpeta */
static char g_sig[2][RUTA];                      /* SOMA_1281_INSTALAR: el que sigue al de A: y al de B: */
static int esta(const char *r) { int s; return tam_de(r, &s) > 0; }
static void elige(int u, const char *ruta)       /* «» la saca */
{
    if (u < 2 && ruta[0]) cpy(g_carp, ruta, RUTA);
    if (u == 2 && g_jcopia) return;
    struct unidad_pc d; cpy(d.ruta, ruta, RUTA); d.solo = 0; if (disco_mide(&d, u)) return;      /* el que habia sigue puesto */
    g_u[u] = d; if (u < 2 && ruta[0]) (void)mba_siguiente(g_sig[u], RUTA, ruta, esta);
    conf_guarda(); g_ver++;
    if (u == 2) {                                /* el de este ordenador; si otro ya lo lleva, lo que se le puso sigue puesto */
        int s = 0; for (int i = 0; i < N_PER; i++) if (ruta[0] && igual(g_c_de[i], ruta) && g_s_de[i] > s) s = g_s_de[i];
        cpy(g_c_de[g_per], ruta, RUTA); g_s_hecho = (uint8_t)s; conf_guarda(); pcu_quiere(g_u[2].ruta, g_on);
    }
    if (g_on) quiere((uint32_t)Q_DISCO << u);
}
/* el nombre de un disco sin su carpeta ni «.img» */
static void disco_nombre(const char *r, char *o, uint32_t cap) { cpy(o, base(r), cap); uint32_t n = 0; while (o[n]) n++; if (n > 4 && igual(o + n - 4, ".img")) o[n - 4] = 0; }
static const char *const PER_FICHA[N_PER] = { "8086", "386", "486", "pentium", "286", "mmx" };
static const char *const PER_N[N_PER] = { "8086", "386", "486", "Pentium", "286", "Pentium MMX" };
static void cambia_per(int k)                    /* otro ordenador, con su disco. Solo apagado */
{
    if (g_jcopia) return;
    if (g_on || k < 0 || k >= N_PER || k == g_per) return;
    char antes[RUTA]; cpy(antes, g_u[2].ruta, RUTA); g_per = k; g_u[2].sect = 0; g_u[2].solo = 0; cpy(g_u[2].ruta, g_c_de[k], RUTA); g_msg[0] = 0; (void)disco_mira(2);
    pcu_quiere(g_u[2].ruta, 0); conf_guarda(); g_ver++;
    if (g_msg[0] || igual(antes, g_u[2].ruta)) return;
    char m[200], n[80]; cpy(m, PER_N[k], sizeof m); if (g_u[2].ruta[0]) { disco_nombre(g_u[2].ruta, n, sizeof n); cat(m, ": en C:, \302\253", sizeof m); cat(m, n, sizeof m); cat(m, "\302\273", sizeof m); } else { cat(m, ": todav\303\255a sin disco duro. Le va ", sizeof m); cat(m, mfi_sistema(PER_FICHA[k], n, sizeof n), sizeof m); }
    avisa(m, 0);
}

/* ---------------------------------------------------------------- SOMA_1204_PC_DISCO: un disco duro nuevo */
static const uint32_t TAM_CIL[5] = { 203, 508, 1015, 2048, 4096 };       /* 100, 250 y 500 MB; SOMA_1283_MAS_A_MANO: en los Pentium, de 500 MB a 2 GB, como los que traian */
static const char *const TAM_T[5] = { "100 MB", "250 MB", "500 MB", "1 GB", "2 GB" };
#define TAM_1 (g_per == 3 || g_per == 5 ? 2 : 0)
static volatile int g_crea; static uint32_t g_crea_cil; static char g_crea_r[RUTA]; static int g_crea_per;      /* para que ordenador: se puede cambiar mientras se hace */
static int crea_avance(int pc)
{
    static int antes; if (pc / 5 == antes / 5 && pc != 100) return 0;
    antes = pc;
    char m[80]; m[0] = 0; cat(m, "Preparando el disco duro: ", sizeof m); num(m, (uint32_t)pc, sizeof m); cat(m, " %", sizeof m); avisa(m, 0);
    return 0;
}
static void crea_hilo(void *a)
{
    (void)a;
    int e = pcu_crea(g_crea_r, g_crea_cil, crea_avance);
    if (e) avisa("No se pudo crear el disco duro: puede que no quepa en Mi unidad.", 1);
    else if (g_crea_per != g_per) { cpy(g_c_de[g_crea_per], g_crea_r, RUTA); g_s_de[g_crea_per] = 0; conf_guarda(); avisa("Disco duro listo.", 0); }
    else { elige(2, g_crea_r); if (g_u[2].ruta[0]) avisa("Disco duro listo. Est\303\241 en Archivos como SOMA PC (C:).", 0); }
    g_crea = 0; g_ver++;
}
static int crea(uint32_t cil)                     /* 0 en marcha; -1 no se puede (y dice por que) */
{
    if (g_crea) return -1;
#ifndef WEB_HOST_TEST
    if (!unid_activa(UNID_USUARIO)) { avisa("Para crear un disco duro hace falta Mi unidad (el pendrive de SOMA).", 1); return -1; }
    { uint64_t l = 0, t = 0; (void)unid_info(UNID_USUARIO, &l, &t, 0, 0); if (l < (uint64_t)cil * PCF_CIL_SECT * 512u + (8u << 20)) { avisa("No queda sitio en Mi unidad para un disco duro de ese tama\303\261o.", 1); return -1; } }
    (void)unid_mkdir(CARPETA, 0);
#endif
    for (uint32_t k = 1; k < 100; k++) {
        g_crea_r[0] = 0; cat(g_crea_r, CARPETA "/Disco ", RUTA); cat(g_crea_r, PER_N[g_per], RUTA); if (k > 1) { cat(g_crea_r, " ", RUTA); num(g_crea_r, k, RUTA); } cat(g_crea_r, ".img", RUTA);
        int solo; if (tam_de(g_crea_r, &solo) < 0) break;
    }
    g_crea_cil = cil; g_crea_per = g_per; g_crea = 1; avisa("Preparando el disco duro...", 0);
    if (!thread_create("somapc-disco", crea_hilo, 0)) { g_crea = 0; avisa("No hay memoria para crear el disco duro.", 1); return -1; }
    return 0;
}

/* ---------------------------------------------------------------- la ventana */
/* SOMA_1229: 1, leyendo; 2, listo. Quien llega mientras tanto espera: antes seguia con lo de fabrica, y al tocar algo se guardaba encima de lo que habia */
void pc_app_init(void)
{
    if (g_ini == 2) return;
    int cero = 0; if (!__atomic_compare_exchange_n(&g_ini, &cero, 1, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) { while (g_ini != 2) thread_sleep(1); return; }
    conf_lee(); for (int u = 0; u < 3; u++) (void)disco_mira(u); g_ini = 2; pcu_quiere(g_u[2].ruta, 0);
}
void pc_app_vigila(void) { if (g_ini != 2) { if (vfs_size(CONF) > 0) pc_app_init(); } else pcu_mira(); }
static void ficha_cierra(void);
void pc_app_close(void) { ficha_cierra(); apaga(); if (selector_activo(&g_sel)) selector_cierra(&g_sel); }
int  pc_app_encendida(void) { return g_on; }
void pc_app_fin(void) { if (!g_on) return; apaga(); uint64_t t0 = timer_get_uptime_ms(); while (__atomic_load_n(&g_hilo, __ATOMIC_ACQUIRE) && timer_get_uptime_ms() - t0 < 5000) thread_sleep(2); }
static struct mfi g_fic = { .cual = -1 };         /* SOMA_1227_FICHAS: la historia del ordenador elegido */
static int ficha_a(void) { return g_fic.cual >= 0 && !g_on; }
static void ficha_cierra(void) { g_fic.cual = -1; mft_libera(); }
uint32_t pc_app_version(void) { return g_ver + (ficha_a() ? mft_version() : 0u) + (selector_activo(&g_sel) ? selector_gen() * 31u + 1u : 0u); }
int  pc_app_clip_op(int op) { (void)op; return 0; }

enum { Z_ON = 1, Z_RESET, Z_VEL, Z_CREA, Z_TAM, Z_DLG_NO, Z_PER, Z_COMPLETA, Z_DISCO, Z_SACA, Z_VISTA, Z_J, Z_JPROG, Z_JPER, Z_JVEL, Z_JMAS, Z_TURBO, Z_CHIP, Z_S, Z_FICHA, Z_PAUSA, Z_SIG, Z_JNUEVO, Z_JQUITA, Z_JBORRA, Z_JESCONDE, Z_JTODOS };
static struct { int x, y, w, h, a, id; } g_z[96]; static int g_nz;
static void zona(int x, int y, int w, int h, int a, int id) { if (g_nz < 96) { g_z[g_nz].x = x; g_z[g_nz].y = y; g_z[g_nz].w = w; g_z[g_nz].h = h; g_z[g_nz].a = a; g_z[g_nz].id = id; g_nz++; } }
static int en(int x, int y, int w, int h) { return g_mx >= x && g_my >= y && g_mx < x + w && g_my < y + h; }
static int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }
static int tw(const char *s, int px, int neg) { return wf_width(s, (uint32_t)slen(s), wf_ui_px(px), neg ? WF_BOLD : 0); }
static void tx(int x, int y, int h, const char *s, int px, uint32_t col, int neg) { int p = wf_ui_px(px); wf_draw(x, y + (h + p * 72 / 100) / 2, s, (uint32_t)slen(s), p, col, neg ? WF_BOLD : 0, 255); }
static void txc(int x, int y, int w, int h, const char *s, int px, uint32_t col, int neg) { if (w <= 0) return; fb_set_clip(x, y, w, h); tx(x, y, h, s, px, col, neg); fb_reset_clip(); }
static int boton(int x, int y, const char *s, int modo, int a, int id)    /* modo: 0 normal, 1 principal, 2 elegido */
{
    int w = tw(s, 12, 1) + 26, e = en(x, y, w, 30);
    uint32_t c = modo ? (e && modo == 1 ? 0x000EA5E9u : C_AZUL) : e ? 0x002C3E66u : C_CAJA2;
    fb_fill_rrect_aa(x, y, w, 30, 9, FF(c)); tx(x + 13, y, 30, s, 12, 0x00FFFFFFu, 1); zona(x, y, w, 30, a, id);
    return w;
}
static struct mba g_jb; static struct mba_aviso g_av;      /* su barra, y el aviso de abajo */
/* SOMA_1211_PC_JUEGOS: la lista, encima de la pantalla apagada: por fila, el juego, su programa, su maquina, su velocidad y Jugar */
static void juegos_pinta(int x, int y, int w, int h)
{
    fb_fill_rect((uint32_t)x, (uint32_t)y, (uint32_t)w, (uint32_t)h, C_VEN);
    if (pcu_montada() && h > 160) {              /* SOMA_1281_INSTALAR: como se pone uno, siempre a la vista */
        const char *a = "Arrastra aqu\303\255 la carpeta o el .zip de un juego.", *b = "A\303\261adir un juego"; int bw = tw(b, 12, 1) + 26; h -= 44;
        if (!g_jcopia) (void)boton(x + w - bw - 10, y + h + 8, b, g_jn ? 0 : 1, Z_JNUEVO, 0);
        int nq = g_jt - g_jn; if (nq > 0 && !g_jcopia && w > 420) { char t[60]; cpy(t, nq == 1 ? "Mostrar el quitado" : "Mostrar los ", sizeof t); if (nq > 1) { num(t, (uint32_t)nq, sizeof t); cat(t, " quitados", sizeof t); } int tw1 = tw(t, 12, 1) + 26; (void)boton(x + w - bw - 18 - tw1, y + h + 8, t, 0, Z_JTODOS, 0); bw += tw1 + 8; }
        if (g_jn || g_jcopia) txc(x + 16, y + h + 8, w - bw - 40, 30, g_jcopia == 2 ? "Borrando el juego de C:..." : g_jcopia ? "A\303\261adiendo el juego a C:..." : a, 13, g_jcopia ? C_TXT : C_DIM, 0);
    }
    if (!g_jn && g_jva) { const char *a = "Mirando los juegos de C:..."; tx(x + (w - tw(a, 16, 1)) / 2, y + h / 2 - 34, 26, a, 16, C_DIM, 1); return; }
    if (!g_jn) {
        const char *a = pcu_montada() ? "No hay juegos todav\303\255a." : "Primero, un disco duro en C: con DOS instalado.";
        const char *b = pcu_montada() ? "Arrastra aqu\303\255 la carpeta del juego, su .zip o su .exe, o pulsa A\303\261adir un juego." : "Se crea abajo, en C:, y se instala DOS con sus disquetes.";
        tx(x + (w - tw(a, 16, 1)) / 2, y + h / 2 - 34, 26, a, 16, C_TXT, 1); txc(x + (w - tw(b, 13, 0)) / 2 > x ? x + (w - tw(b, 13, 0)) / 2 : x, y + h / 2, w, 26, b, 13, C_DIM, 0);
        return;
    }
    int fh = 46, n = h / fh, w0 = w; if (n < 1) n = 1;
    if (g_jn > n) w -= 16;
    g_jcab = n; if (g_jdes > g_jn - n) g_jdes = g_jn - n;
    if (g_jdes < 0) g_jdes = 0;
    int lw = 0; for (int i = 0; i < N_VEL; i++) if (tw(VEL_T[i], 12, 0) > lw) lw = tw(VEL_T[i], 12, 0);
    for (int k = 0; k < n && g_jdes + k < g_jn; k++) {
        int i = g_jdes + k, fy = y + k * fh; const struct pcj *j = &g_j[i];
        fb_fill_rrect_aa(x, fy + 2, w - 10, fh - 6, 10, FF(en(x, fy + 2, w - 10, fh - 6) ? C_CAJA2 : C_CAJA));
        int bj = tw("Jugar", 12, 1) + 26, bw = tw("+", 12, 1) + 26, pw = tw(PER_T[5], 12, 1) + 26 + 40, gw = tw("WWWWWWWW.EXE", 12, 1), cx = x + w - 20 - bj, cy = fy + 6, nx = x + 16;
        if (w > 380) { cx -= 38; int bx = cx + bj + 8, e = en(bx, cy, 30, 30); uint32_t c = e ? 0x00FFFFFFu : 0x008FA0BBu; fb_fill_rrect_aa(bx, cy, 30, 30, 9, FF(e ? 0x00B91C1Cu : C_CAJA2)); fb_fill_rect(bx + 8, cy + 9, 14, 2, c); fb_fill_rect(bx + 12, cy + 7, 6, 2, c); fb_fill_rect(bx + 10, cy + 12, 10, 11, c); for (int q = 0; q < 3; q++) fb_fill_rect(bx + 12 + q * 3 - (q == 2), cy + 14, 1, 7, e ? 0x00B91C1Cu : C_CAJA2); zona(bx, cy, 30, 30, Z_JQUITA, i); }      /* la papelera */
        (void)boton(cx, cy, "Jugar", 1, Z_J, i);
        if (w > 620) { cx -= 14 + 2 * bw + lw + 12; const char *t = vel_t(j->per, j->vel); if (j->vel > V_MIN[j->per]) (void)boton(cx, cy, "-", 0, Z_JVEL, i); tx(cx + bw + 6 + (lw - tw(t, 12, 0)) / 2, cy, 30, t, 12, C_TXT, 0); if (j->vel < V_MAX[j->per]) (void)boton(cx + bw + lw + 12, cy, "+", 0, Z_JMAS, i); }
        if (w > 760) { cx -= 8 + pw; fb_fill_rrect_aa(cx, cy, pw, 30, 9, FF(en(cx, cy, pw, 30) ? 0x002C3E66u : C_CAJA2)); pca_chip(cx + 6, cy + 1, 38, 28, j->per); tx(cx + 52, cy, 30, PER_T[j->per], 12, 0x00FFFFFFu, 1); zona(cx, cy, pw, 30, Z_JPER, i); }
        if (w > 900) { cx -= 8 + gw; if (j->n > 1) (void)boton(cx, cy, j->prog[j->cual], 0, Z_JPROG, i); else tx(cx + 13, cy, 30, j->prog[0], 12, C_DIM, 0); }
        { char corto[90]; txc(nx, cy, cx - 10 - nx, 30, mba_corta(corto, sizeof corto, j->nombre, 14, 1, cx - 12 - nx), 14, C_TXT, 1); }
    }
    mba_pon(&g_jb, 0, x + w0 - MBA_W + 10, y, MBA_W, h, g_jdes, n, g_jn, n > 1 ? n - 1 : 1); mba_pinta(&g_jb, g_mx, g_my);      /* SOMA_1252_BARRAS */
}
static const char *base(const char *r) { const char *b = r; for (; *r; r++) if (*r == '/') b = r + 1; return b; }
/* ---------------------------------------------------------------- SOMA_1218_PC_ASPECTO: la caja (el dibujo de cada pieza, en pc_aspecto.c) */
#define PANEL_H 76
#define UNID_H  64
static const char *const CPU_T[N_VEL] = { "8086 a 4,77 MHz", "8086 a 8 MHz", "286 a 12 MHz", "386 DX a 16 MHz", "386 DX a 33 MHz", "486 DX a 50 MHz", "486 DX2 a 66 MHz", "Pentium a 75 MHz", "Pentium a 133 MHz", "Pentium MMX a 200 MHz" };      /* SOMA_1277 */
static const char *cpu_v(int p, int v) { return p == 4 && v == 1 ? "286 a 8 MHz" : CPU_T[v]; }
static const char *cpu_t(void) { return cpu_v(per_a(), vel_a()); }
static const char *const PER_LLEVA[N_PER] = { "640 KB, VGA, Sound Blaster", "4 MB, SVGA, Sound Blaster Pro", "16 MB, SVGA, Sound Blaster 16", "32 MB, Voodoo, Sound Blaster 16", "2 MB, VGA, Sound Blaster", "64 MB, Voodoo, Sound Blaster 16" };
static int estado_de(int x, int y, int w, int h, int puesto) { return (en(x, y, w, h) ? PCA_ENCIMA : 0) | (puesto ? PCA_PUESTO : 0); }
static void rotulo(int cx, int y, const char *s) { tx(cx - tw(s, 10, 0) / 2, y, 14, s, 10, C_DIM, 0); }
static void mhz_texto(char *o) { uint32_t v = MHZ[vel_ef()]; if (g_on && g_da < 100) v = v * g_da / 100u; o[0] = 0; num(o, v / 100u, 12); if (v < 1000 && v % 100) { char k[4] = { '.', (char)('0' + v / 10 % 10), (char)('0' + v % 10), 0 }; cat(o, k, 12); } }
static void panel(int x, int y, int w)
{
    pca_caja(x, y, w, PANEL_H); int cy = y + 29, ly = y + 55, xe = x + w - 14;
    pca_encender(x + 38, cy, 20, estado_de(x + 16, y + 7, 44, 44, g_on)); zona(x + 14, y + 4, 48, 66, Z_ON, 0); rotulo(x + 38, ly, g_on ? "Apagar" : "Encender");
    pca_reset(x + 90, cy, 13, g_on ? estado_de(x + 74, y + 12, 32, 34, 0) : 0); if (g_on) zona(x + 72, y + 8, 36, 60, Z_RESET, 0); else fb_fill_rrect_aa(x + 74, cy - 16, 32, 32, 16, 0xA0141C2Cu); rotulo(x + 90, ly, "Reset");
    int bx = x + 122; if (turbo_hay()) { pca_turbo(bx, y + 16, 74, 26, estado_de(bx, y + 16, 74, 26, !g_lento)); zona(bx, y + 12, 74, 34, Z_TURBO, 0); rotulo(bx + 37, ly, g_lento ? (per_a() ? "a 8 MHz" : "a 4,77 MHz") : "puesto"); bx += 92; }
    { char m[12]; mhz_texto(m); int W = pca_lcd_ancho(36); pca_lcd(bx, y + 11, 36, m, g_on); rotulo(bx + W / 2, ly, vel_t(per_a(), vel_a())); bx += W + 8; }
    if (!g_on && V_MIN[g_per] < V_MAX[g_per]) { for (int i = 0; i < 2; i++) {                 /* mas y menos velocidad: SOMA_1277, solo apagado */
        if (i ? g_vels[g_per] <= V_MIN[g_per] : g_vels[g_per] >= V_MAX[g_per]) continue;
        int by = y + 10 + i * 20, e = en(bx, by, 24, 18); fb_fill_rrect_aa(bx, by, 24, 18, 5, FF(e ? 0x002C3E66u : C_CAJA2));
        for (int k = 0; k < 5; k++) fb_fill_rect((uint32_t)(bx + 12 - k), (uint32_t)(by + (i ? 11 - k : 6 + k)), (uint32_t)(2 * k + 1), 1, e ? 0x00FFFFFFu : C_TXT);
        zona(bx, by, 24, 18, Z_VEL, i ? -1 : 1);
    } bx += 24; }
    bx += 16;
    if (g_on) { int bw = tw("Pantalla completa", 12, 1) + 26; if (xe - bw > bx) { xe -= bw; (void)boton(xe, y + 22, "Pantalla completa", 0, Z_COMPLETA, 0); xe -= 8; }
        bw = tw("Seguir", 12, 1) + 26; if (xe - bw > bx) { xe -= bw; (void)boton(xe, y + 22, g_pausa ? "Seguir" : "Pausa", g_pausa ? 1 : 0, Z_PAUSA, 0); xe -= 14; } }
    else { int bw = tw("Juegos", 12, 1) + 26; if (xe - bw > bx) { xe -= bw; (void)boton(xe, y + 22, "Juegos", g_vista && !ficha_a() ? 2 : 0, Z_VISTA, 0); xe -= 8; }
        bw = tw("Historia", 12, 1) + 26; if (xe - bw > bx) { xe -= bw; (void)boton(xe, y + 22, "Historia", ficha_a() ? 2 : 0, Z_FICHA, g_per); xe -= 14; } }
    if (xe - bx > 80) {
        fb_fill_rect_alpha(bx - 10, y + 12, 1, PANEL_H - 24, 0x28FFFFFFu); pca_chip(bx, y + 9, 76, PANEL_H - 18, per_a()); if (!g_on) zona(bx, y + 6, xe - bx, PANEL_H - 12, Z_CHIP, 0);
        int k = g_jug; if (xe - bx > 210) txc(bx + 88, y + 16, xe - bx - 88, 22, k >= 0 ? g_j[k].nombre : cpu_t(), 14, C_TXT, 1);
        if (xe - bx > 210) txc(bx + 88, y + 38, xe - bx - 88, 20, PER_LLEVA[per_a()], 12, C_DIM, 0);
    }
}
/* apagada: los ordenadores, para elegir */
static void galeria(int x, int y, int w, int h)
{
    const char *s = g_u[0].ruta[0] || g_u[2].ruta[0] ? "Elige el ordenador y pulsa su bot\303\263n de encendido." : "Elige el ordenador, pon en A: un disquete de MS-DOS (una imagen .img) y enci\303\251ndelo.";
    int sep = 12, cw = (w - 4 * sep) / 3, ch = (h - 46 - 3 * sep) / 2; if (cw > 300) cw = 300; if (ch > 230) ch = 230;
    if (ch < 60 || cw < 70) { txc(x + 10, y + h / 2 - 14, w - 20, 28, s, 13, C_DIM, 0); return; }
    int x0 = x + (w - 3 * cw - 2 * sep) / 2, y0 = y + 40 + (h - 46 - 2 * ch - sep) / 2; txc(x + (w - tw(s, 13, 0)) / 2 > x ? x + (w - tw(s, 13, 0)) / 2 : x + 6, y0 - 36, w - 12, 28, s, 13, C_DIM, 0);
    for (int i = 0; i < N_PER; i++) {
        int p = PER_O[i], cx = x0 + i % 3 * (cw + sep), cy = y0 + i / 3 * (ch + sep), e = en(cx, cy, cw, ch), si = p == g_per, dis = ch >= 160 && cw >= 150 ? 16 : 0, letra = ch >= 120 && cw >= 150 ? 46 + dis : ch >= 90 ? 24 : 0;
        if (si) fb_fill_rrect_aa(cx - 3, cy - 3, cw + 6, ch + 6, 15, 0x5038BDF8u);
        fb_fill_rrect_aa(cx, cy, cw, ch, 12, FF(si ? 0x00182A45u : e ? 0x001A2536u : 0x00121A28u)); fb_stroke_rrect_aa(cx, cy, cw, ch, 12, FF(si ? 0x0038BDF8u : e ? 0x00425573u : 0x00253044u));
        pca_chip(cx + 12, cy + 10, cw - 24, ch - 18 - letra, p);
        if (letra) { const char *n = letra > 40 ? cpu_v(p, g_vels[p]) : PER_T[p]; int a = tw(n, 13, 1); txc(a < cw - 12 ? cx + (cw - a) / 2 : cx + 6, cy + ch - letra - 2, cw - 12, 22, n, 13, si ? 0x00FFFFFFu : C_TXT, 1);
            if (letra > 40) { a = tw(PER_LLEVA[p], 11, 0); txc(a < cw - 12 ? cx + (cw - a) / 2 : cx + 6, cy + ch - 27 - dis, cw - 12, 18, PER_LLEVA[p], 11, C_DIM, 0); }
            if (dis) { char dn[96]; cpy(dn, "C: ", sizeof dn); if (g_c_de[p][0]) { char q[80]; disco_nombre(g_c_de[p], q, sizeof q); cat(dn, q, sizeof dn); } else cat(dn, "sin disco", sizeof dn); a = tw(dn, 11, 0); txc(a < cw - 12 ? cx + (cw - a) / 2 : cx + 6, cy + ch - 24, cw - 12, 18, dn, 11, g_c_de[p][0] ? C_VERDE : C_DIM, 0); } }
        zona(cx, cy, cw, ch, Z_PER, p);
        if (letra > 40) { int fw = tw("Ficha", 11, 1) + 18, fx = cx + cw - fw - 8, fy = cy + 8, s2 = en(fx, fy, fw, 22); fb_fill_rrect_aa(fx, fy, fw, 22, 11, s2 ? 0xFF38BDF8u : 0xE0223050u); tx(fx + 9, fy, 22, "Ficha", 11, s2 ? 0x00061018u : 0x00BAE6FDu, 1); zona(fx - 4, fy - 4, fw + 8, 30, Z_FICHA, p); }
    }
}
static void en_pausa(int x, int y, int w, int h)
{
    static const char T[] = "En pausa. Pulsa aqu\303\255 para seguir."; int a = tw(T, 15, 1) + 44; fb_fill_rect_alpha(x, y, w, h, 0x90000000u); if (a > w) return;
    fb_fill_rrect_aa(x + (w - a) / 2, y + h / 2 - 22, a, 44, 12, FF(C_CAJA)); fb_stroke_rrect_aa(x + (w - a) / 2, y + h / 2 - 22, a, 44, 12, FF(0x0038BDF8u)); tx(x + (w - a) / 2 + 22, y + h / 2 - 22, 44, T, 15, 0x00FFFFFFu, 1);
}
static uint32_t g_luces_v;                        /* las luces que se pintaron */
static uint32_t luces(void) { uint32_t v = 0; uint64_t t = timer_get_uptime_ms(); for (int u = 0; u < 5; u++) if (g_luz[u] && t - g_luz[u] < 90) v |= 1u << u; return v; }
static int g_ux[5], g_uy, g_uw;                   /* donde estan, para soltar: A:, B:, C:, S: y el CD */
static void unidades(int x, int y, int w)
{
    static const uint8_t O[5] = { 0, 1, 2, 4, 3 }; const char *N[5] = { "A:", "B:", "C:", "S:", "D:" }; char cd_s[2][3] = { "D:", "S:" }; for (int k = 0; k < 2; k++) if (g_on && (g_letras >> (8 * k) & 255)) cd_s[k][0] = (char)(64 + (g_letras >> (8 * k) & 255)); N[4] = cd_s[0]; N[3] = cd_s[1];      /* SOMA_1261: como las ve DOS */
    pca_caja(x, y, w, UNID_H); g_uw = (w - 16 - 4 * 8) / 5; g_uy = y + 7; g_luces_v = luces();
    for (int i = 0; i < 5; i++) {
        int u = O[i], cx = x + 8 + i * (g_uw + 8), cy = y + 7, ch = UNID_H - 14, hay = u == 3 || (u == 4 ? g_cd.ruta[0] != 0 : g_u[u].ruta[0] != 0), e = en(cx, cy, g_uw, ch), der = 8, tw0; char d[40], corto[90]; d[0] = 0; g_ux[u] = cx;
        fb_fill_rrect_aa(cx, cy, g_uw, ch, 10, FF(e ? 0x00223048u : 0x00182233u)); fb_stroke_rrect_aa(cx, cy, g_uw, ch, 10, 0x30FFFFFFu); zona(cx, cy, g_uw, ch, u == 3 ? Z_S : Z_DISCO, u);
        pca_unidad(cx + 7, cy + 6, ch - 12, u == 4 ? PCA_CD : u == 3 ? PCA_CARPETA : u == 2 ? PCA_DURO : per_a() == 0 || per_a() == 4 ? PCA_DISQ5 : PCA_DISQ3, hay, (int)(g_luces_v >> u & 1));
        if (hay && u != 3 && !(g_on && u == 2)) { int sx = cx + g_uw - 20, es = en(sx - 12, cy, 32, ch); pca_expulsar(sx, cy + ch / 2, es ? 0xFFFFFFFFu : 0xFF8FA0BBu); zona(sx - 12, cy, 32, ch, Z_SACA, u); der = 34; }
        int crear = u == 2 && !hay && !g_crea && !g_on;
        if (u == 3) cat(d, "Arrastra aqu\303\255 archivos", sizeof d); else if (crear) cat(d, "Crear uno", sizeof d); else if (!hay) cat(d, u != 2 ? "Pulsa para poner uno" : "", sizeof d);
        else if (u == 4) { int m = pci_audio(); num(d, (pci_sectores() + 256) / 512, sizeof d); cat(d, " MB", sizeof d); if (m) { cat(d, ", ", sizeof d); num(d, (uint32_t)m, sizeof d); cat(d, " de m\303\272sica", sizeof d); } if (!pci_sectores()) d[0] = 0; }
        else { uint32_t k = g_u[u].sect / 2; if (u == 2) { num(d, (k + 512) / 1024, sizeof d); cat(d, " MB", sizeof d); } else if (k == 1440) cat(d, "1,44 MB", sizeof d); else if (k == 1200) cat(d, "1,2 MB", sizeof d); else { num(d, k, sizeof d); cat(d, " KB", sizeof d); } if (g_u[u].solo) cat(d, ", solo leer", sizeof d); }
        int lx = cx + ch + 2, lw = g_uw - ch - der - 2, sig = 0;
        if (u < 2 && g_on && g_sig[u][0]) {          /* SOMA_1281_INSTALAR: un clic por disquete, y no abrir, buscar y elegir */
            sig = 1; cpy(d, "Poner ", sizeof d); cat(d, base(g_sig[u]), sizeof d); if (tw(d, 11, 1) > lw) cpy(d, "Poner el siguiente", sizeof d); if (tw(d, 11, 1) > lw) cpy(d, "El siguiente", sizeof d); }
        if (d[0] && tw(d, sig ? 11 : 10, sig) > lw) { d[0] = 0; sig = 0; }
        tx(lx, cy + (d[0] ? 4 : 0), d[0] ? 22 : ch, N[u], 14, hay ? C_VERDE : C_DIM, 1); tw0 = tw(N[u], 14, 1) + 7;
        txc(lx + tw0, cy + (d[0] ? 4 : 0), lw - tw0, d[0] ? 22 : ch, u == 3 ? "Compartida" : hay ? mba_corta(corto, sizeof corto, base(u == 4 ? g_cd.ruta : g_u[u].ruta), 12, 0, lw - tw0) : u == 4 ? "sin CD" : u < 2 ? (tw("sin disquete", 12, 0) <= lw - tw0 ? "sin disquete" : "vac\303\255a") : "sin disco", 12, hay ? C_TXT : C_DIM, 0);
        if (d[0]) tx(lx, cy + 25, 18, d, crear || sig ? 11 : 10, crear || sig ? 0x0038BDF8u : C_DIM, crear || sig);
        if (sig) zona(lx - 4, cy + 22, tw(d, 11, 1) + 8, ch - 22, Z_SIG, u);
        if (crear) zona(cx, cy, g_uw, ch, Z_CREA, 0);      /* SOMA_1280_COMO_USUARIO: toda la caja; el que ya tenga un disco lo elige en el recuadro */
    }
}
#define LISTA (g_vista && !g_on && !ficha_a() && !g_dlg)
/* soltar archivos: una imagen de disquete en A: o B: (o en cualquier sitio, si A: esta vacia), a su unidad; lo demas, a la carpeta compartida */
static int es_imagen(const char *r, uint32_t n)
{
    static const char *const E[] = { ".img", ".ima", ".vfd", ".dsk", ".flp" }; if (n < 5) return 0;
    for (uint32_t i = 0; i < 5; i++) { uint32_t k = 0; while (k < 4 && (r[n - 4 + k] | 32) == E[i][k]) k++; if (k == 4) return 1; }
    return 0;
}
static void elige_cd(const char *r);
static int es_cd(const char *r, uint32_t n) { return n > 4 && r[n - 4] == '.' && (((r[n - 3] | 32) == 'i' && (r[n - 2] | 32) == 's' && (r[n - 1] | 32) == 'o') || ((r[n - 3] | 32) == 'c' && (r[n - 2] | 32) == 'u' && (r[n - 1] | 32) == 'e') || ((r[n - 3] | 32) == 'b' && (r[n - 2] | 32) == 'i' && (r[n - 1] | 32) == 'n')); }
static int unidad_en(int32_t mx, int32_t my) { if (my >= g_uy && my < g_uy + UNID_H - 14) for (int u = 0; u < 5; u++) if (mx >= g_ux[u] && mx < g_ux[u] + g_uw) return u; return -1; }
const char *pc_app_encima(const char *rutas, uint32_t n, int32_t mx, int32_t my)
{
    uint32_t l = 0; while (l < n && rutas[l] != '\n') l++;
    int u = unidad_en(mx, my), una = l == n || l + 1 == n; if (!n || selector_activo(&g_sel) || g_dlg) return 0;
    if (LISTA && my >= 0 && my < g_uy && pcu_montada() && !(una && (es_imagen(rutas, l) || es_cd(rutas, l)))) return g_jcopia ? 0 : "A\303\261adir a los juegos";      /* SOMA_1281_INSTALAR */
    if (una && es_imagen(rutas, l) && (u == 0 || u == 1 || u == 2)) return u == 2 ? (g_on ? 0 : "Poner en C:") : u ? "Poner en B:" : "Poner en A:";
    if (una && es_cd(rutas, l) && u == 4) return "Poner en D:";
    return u == 4 ? 0 : "Copiar en S:";
}
static void juego_nuevo(const char *m, int mal) { g_jcopia = 0; avisa(m, mal); g_luz[2] = timer_get_uptime_ms(); juegos_pide(); }
static void juego_pon(const char *r, uint32_t n) { g_jcopia = 1; g_msg[0] = 0; g_ver++; if (pcx_juego(r, n, juego_nuevo)) { g_jcopia = 0; avisa("Espera a que acabe la copia anterior.", 1); } }
/* SOMA_1294_QUITAR_JUEGOS */
static int juego_de(const char *corto) { for (int i = 0; g_j && corto[0] && i < g_jt; i++) if (igual(g_j[i].corto, corto)) return i; return -1; }
static void juego_quita(int k, int borra)
{
    if (k < 0 || g_on || g_jcopia || g_jva) { if (k >= 0) avisa("Espera un momento y prueba otra vez.", 1); return; }
    if (borra) { char c[13]; int v = g_j[k].visto; cpy(c, g_j[k].corto, sizeof c); g_j[k].visto = 0; juegos_guarda(); g_jcopia = 2; g_msg[0] = 0; g_ver++; if (pcx_borra(c, juego_nuevo)) { g_jcopia = 0; g_j[k].visto = (uint8_t)v; juegos_guarda(); avisa("Espera a que acabe la copia anterior.", 1); } return; }
    g_j[k].oculto = g_j[k].visto = 1; g_jn = pcj_aparta(g_j, g_jt); juegos_guarda(); g_ver++; avisa("Quitado de la lista. Su carpeta sigue en C:.", 0);
}
static void juegos_todos(void) { if (!g_j || g_jva) return; for (int i = 0; i < g_jt; i++) g_j[i].oculto = 0; juegos_guarda(); juegos_pide(); }
static void suelto(const char *m, int mal) { avisa(m, mal); g_luz[3] = timer_get_uptime_ms(); }
void pc_app_suelta(const char *rutas, uint32_t n, int32_t mx, int32_t my)
{
    const char *a = pc_app_encima(rutas, n, mx, my); if (!a) return;
    if (a[0] == 'A') { juego_pon(rutas, n); return; }
    if (a[0] == 'P') { static char r[RUTA]; uint32_t i = 0; while (i < n && rutas[i] != '\n' && i + 1 < RUTA) { r[i] = rutas[i]; i++; } r[i] = 0; if (a[9] == 'D') elige_cd(r); else elige(a[9] - 'A', r); return; }
#ifndef WEB_HOST_TEST
    if (!unid_activa(UNID_USUARIO)) { avisa("Para copiar en S: hace falta Mi unidad (el pendrive de SOMA).", 1); return; }
#endif
    if (pcx_recibe(rutas, n, suelto)) avisa("Espera a que acabe la copia anterior.", 1); else avisa("Copiando en la carpeta compartida (S:)...", 0);
}
void pc_app_render(uint32_t ux, uint32_t uy, uint32_t uw, uint32_t uh, int focused)
{
    (void)focused; pc_app_init();
    int x = (int)ux, y = (int)uy, w = (int)uw, h = (int)uh;
    g_nz = 0; g_visto = pc_app_version();
    fb_fill_rect(ux, uy, uw, uh, C_VEN);
    int uy0 = y + h - UNID_H; panel(x, y, w); unidades(x, uy0, w);
    /* la pantalla: 4:3, como un monitor de entonces */
    int px = x + 10, py = y + PANEL_H + 8, pw = w - 20, ph = uy0 - 8 - py;
    if (pw > 40 && ph > 40) {
        int dw = pw - 16, dh = dw * 3 / 4; if (dh > ph - 16) { dh = ph - 16; dw = dh * 4 / 3; }      /* con un poco de borde, como el cristal */
        int dx = px + (pw - dw) / 2, dy = py + (ph - dh) / 2;
        g_dx = dx; g_dy = dy; g_dw = dw; g_dh = dh;
        fb_fill_rect((uint32_t)px, (uint32_t)py, (uint32_t)pw, (uint32_t)ph, 0x00000000u);
        if (g_on && g_iw) { fb_blit_scale_nitida(dx, dy, dw, dh, g_img[g_cual], g_iw, g_ih, g_iw); if (g_pausa) en_pausa(dx, dy, dw, dh); }
        else if (ficha_a()) mfi_pinta(&g_fic, x, y + PANEL_H, w, uy0 - y - PANEL_H, g_mx, g_my);
        else if (!g_on && g_vista) juegos_pinta(px, py, pw, ph);
        else if (!g_on) galeria(px, py, pw, ph);
        if (g_msg[0]) mba_avisa(&g_av, 0, px, pw, py + ph - (ficha_a() ? 72 : 10), g_msg, g_msg_malo, g_mx, g_my);      /* SOMA_1252 */
    }
    if (g_dlg == 2) {                             /* SOMA_1294_QUITAR_JUEGOS: borrarlo o solo quitarlo de la lista */
        int k = juego_de(g_jq), cw = w - 40 < 560 ? w - 40 : 560, est = cw < 460, ch = est ? 250 : 196, cx = x + (w - cw) / 2, cy = y + (h - ch) / 2; char t[120], u[120]; if (k < 0) g_dlg = 0;
        else {
            g_nz = 0; zona(x, y, w, h, Z_DLG_NO, 0); zona(cx, cy, cw, ch, 0, 0); fb_fill_rect_alpha(x, y, w, h, 0xA0000000u); fb_fill_rrect_aa(cx, cy, cw, ch, 14, FF(C_CAJA));
            cpy(t, "\302\277Quitar \302\253", sizeof t); cat(t, g_j[k].nombre, sizeof t); cat(t, "\302\273 de la lista?", sizeof t); txc(cx + 20, cy + 14, cw - 40, 28, mba_corta(u, sizeof u, t, 15, 1, cw - 40), 15, C_TXT, 1);
            tx(cx + 20, cy + 48, 22, "Borrarlo", 12, C_TXT, 1); txc(cx + 96, cy + 48, cw - 116, 22, "Se borra su carpeta de C:, con las partidas guardadas.", 12, C_DIM, 0); txc(cx + 96, cy + 66, cw - 116, 22, "No se puede deshacer.", 12, C_DIM, 0);
            tx(cx + 20, cy + 94, 22, "Quitarlo", 12, C_TXT, 1); txc(cx + 96, cy + 94, cw - 116, 22, "Deja de salir aqu\303\255, pero sigue en C:.", 12, C_DIM, 0);
            int bx = cx + 20, by = cy + 144, bw = tw("Borrarlo de C:", 12, 1) + 26, e = en(bx, by, bw, 30); fb_fill_rrect_aa(bx, by, bw, 30, 9, FF(e ? 0x00DC2626u : 0x00B91C1Cu)); tx(bx + 13, by, 30, "Borrarlo de C:", 12, 0x00FFFFFFu, 1); zona(bx, by, bw, 30, Z_JBORRA, 0);
            if (est) { by += 40; bx = cx + 20; } else bx += bw + 8;
            (void)boton(bx, by, "Solo quitarlo", 1, Z_JESCONDE, 0); (void)boton(cx + cw - 20 - tw("Cancelar", 12, 1) - 26, by, "Cancelar", 0, Z_DLG_NO, 0);
        }
    }
    if (g_dlg == 1) {                             /* SOMA_1204_PC_DISCO: de que tamano */
        int cw = w - 40 < 540 ? w - 40 : 540, cx = x + (w - cw) / 2, cy = y + (h - 170) / 2;
        g_nz = 0; zona(x, y, w, h, Z_DLG_NO, 0); zona(cx, cy, cw, 170, 0, 0);
        fb_fill_rect_alpha(x, y, w, h, 0xA0000000u); fb_fill_rrect_aa(cx, cy, cw, 170, 14, FF(C_CAJA));
        tx(cx + 20, cy + 14, 28, "Un disco duro nuevo para C:", 15, C_TXT, 1);
        txc(cx + 20, cy + 46, cw - 40, 22, "Se guarda en Mi unidad, en la carpeta SOMA PC, ya con formato.", 12, C_DIM, 0);
        txc(cx + 20, cy + 68, cw - 40, 22, "Lo ver\303\241s tambi\303\251n en Archivos, como SOMA PC (C:).", 12, C_DIM, 0);
        int qx = cx + 20; for (int i = TAM_1; i < TAM_1 + 3; i++) qx += boton(qx, cy + 116, TAM_T[i], 1, Z_TAM, i) + 8;
        if (qx + tw("Ya tengo uno", 12, 1) + 26 + 8 + tw("Cancelar", 12, 1) + 26 + 20 <= cx + cw) (void)boton(qx, cy + 116, "Ya tengo uno", 0, Z_DISCO, 2);
        (void)boton(cx + cw - 20 - tw("Cancelar", 12, 1) - 26, cy + 116, "Cancelar", 0, Z_DLG_NO, 0);
    }
    if (selector_activo(&g_sel)) selector_dibuja(&g_sel, x, y, w, h, g_mx, g_my);
}
void pc_app_pinta_completa(uint32_t W, uint32_t H)
{
    int w = (int)W, h = (int)H, dw = w, dh = dw * 3 / 4; if (dh > h) { dh = h; dw = dh * 4 / 3; }
    g_nz = 0; g_visto = pc_app_version(); g_dx = (w - dw) / 2; g_dy = (h - dh) / 2; g_dw = dw; g_dh = dh;
    if (g_on && g_iw) fb_blit_scale_nitida(g_dx, g_dy, dw, dh, g_img[g_cual], g_iw, g_ih, g_iw);
}
static void pon_turbo(int si) { if (!turbo_hay()) return; g_lento = !si; g_da = 100; g_ver++; if (g_on) quiere(Q_VEL); }
static void abre_s(void)
{
#ifndef WEB_HOST_TEST
    if (!unid_activa(UNID_USUARIO)) { avisa("La carpeta compartida est\303\241 en Mi unidad (el pendrive de SOMA).", 1); return; }
    (void)unid_mkdir(CARPETA, 0); (void)unid_mkdir(PCS_CARPETA, 0); gui_open_file_manager(PCS_CARPETA);
#endif
}
#ifdef WEB_HOST_TEST
/* el centro de una zona de la ultima vez que se pinto, para las pruebas */
uint32_t pc_app_mips(void) { return g_c ? g_c->mips : 0; }
const struct mba *pc_app_barra(void) { return &g_jb; }
int pc_app_donde(int a, int id, int *x, int *y) { for (int i = g_nz - 1; i >= 0; i--) if (g_z[i].a == a && g_z[i].id == id) { *x = g_z[i].x + g_z[i].w / 2; *y = g_z[i].y + g_z[i].h / 2; return 1; } return 0; }
#endif
static void elige_cd(const char *r)
{
    if (g_on) { cpy(g_cd.ruta, r, RUTA); conf_guarda(); quiere(Q_CD); g_ver++; return; }
    if (__atomic_exchange_n(&g_abre_cd, 1, __ATOMIC_ACQ_REL)) { avisa("Un momento: a\303\272n se est\303\241 abriendo el CD anterior.", 1); return; }
    const char *e = 0; cpy(g_cd.ruta, r, RUTA); if (r[0] && pci_abre(r, &e)) { avisa(e, 1); g_cd.ruta[0] = 0; }
    if (!r[0]) pci_cierra();
    __atomic_store_n(&g_abre_cd, 0, __ATOMIC_RELEASE);
    if (g_cd.ruta[0]) avisa("CD puesto.", 0);
    conf_guarda(); g_ver++;
}
/* SOMA_1227_FICHAS: lo que contesta la ficha */
static void ficha_abre(int per) { if (per >= 0 && per < N_PER) mfi_abre(&g_fic, MFI_PC, mfi_busca(PER_FICHA[per])); }
static void ficha_haz(int r)
{
    if (r == MFI_USA) { char c[24]; (void)mfi_clave(g_fic.cual, c, sizeof c); for (int k = 0; k < N_PER; k++) if (empieza(c, PER_FICHA[k]) && !c[slen(PER_FICHA[k])]) cambia_per(k); g_fic.cual = -1; g_vista = 0; }
    if (r < 0) avisa("Para guardar las fotos hace falta Mi unidad (el pendrive de SOMA).", 1);
}
static int aviso_clic(int mx, int my) { if (!g_msg[0] || g_dlg || !mba_aviso_en(&g_av, mx, my)) return 0; g_msg[0] = 0; return 1; }      /* SOMA_1252: el aviso, pulsandolo, se quita */
static void sel_listo(void) { if (g_sel_u == 9) { const char *r = selector_ruta(&g_sel); juego_pon(r, (uint32_t)slen(r)); } else if (g_sel_u == 4) elige_cd(selector_ruta(&g_sel)); else elige(g_sel_u, selector_ruta(&g_sel)); }
int pc_app_click(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
    (void)x; (void)y; (void)w; (void)h;
    g_mx = mx; g_my = my; g_ver++;
    if (selector_activo(&g_sel)) { if (selector_clic(&g_sel, mx, my) == SEL_LISTO) sel_listo(); return 1; }
    if (aviso_clic(mx, my)) return 1;
    if (ficha_a() && !g_dlg) { int r = mfi_clic(&g_fic, mx, my); if (r != MFI_NADA) { ficha_haz(r); return 1; } }
    if (LISTA && mba_clic(&g_jb, mx, my, &g_jdes)) return 1;
    for (int i = g_nz - 1; i >= 0; i--) if (mx >= g_z[i].x && my >= g_z[i].y && mx < g_z[i].x + g_z[i].w && my < g_z[i].y + g_z[i].h) {
        int id = g_z[i].id;
        switch (g_z[i].a) {
        case Z_ON: if (g_on) apaga(); else (void)enciende(); break;
        case Z_RESET: g_pausa = 0; quiere(Q_REINICIA); break;
        case Z_PAUSA: pausa(!g_pausa); break;
        case Z_COMPLETA: pide_completa(); break;
        case Z_FICHA: if (ficha_a() && id == g_per) g_fic.cual = -1; else ficha_abre(id); break;
        case Z_VISTA: g_vista = ficha_a() || !g_vista; g_fic.cual = -1; g_jdes = 0; if (g_vista) juegos_pide(); break;
        case Z_J: (void)juega(id); break;
        case Z_JPROG: case Z_JPER: case Z_JVEL: case Z_JMAS: if (id < g_jn) {
            struct pcj *j = &g_j[id]; int q = g_z[i].a; j->visto = 1;
            if (q == Z_JPROG) j->cual = (j->cual + 1) % j->n; else if (q == Z_JPER) { int k = 0; while (k < N_PER && PER_O[k] != j->per) k++; j->per = PER_O[(k + 1) % N_PER]; j->vel = V_SUYA[j->per]; } else j->vel = (uint8_t)vel_vale(j->per, j->vel + (q == Z_JMAS ? 1 : -1));
            juegos_guarda(); } break;
        case Z_VEL: pon_vel(vel_a() + id); break;
        case Z_PER: { static uint64_t ult; static int cual; uint64_t t = timer_get_uptime_ms(); int dos = cual == id && t - ult < 450; ult = t; cual = id; cambia_per(id); if (dos && g_per == id) (void)enciende(); break; }      /* SOMA_1283_MAS_A_MANO: dos clics lo encienden */
        case Z_CHIP: g_vista = 0; g_fic.cual = -1; break;
        case Z_TURBO: pon_turbo(g_lento); break;
        case Z_S: abre_s(); break;
        case Z_SACA: if (id == 4) elige_cd(""); else elige(id, ""); break;
        case Z_SIG: { char r[RUTA]; cpy(r, g_sig[id], RUTA); if (r[0]) elige(id, r); break; }
        case Z_JQUITA: if (id < g_jn && !g_jcopia) { cpy(g_jq, g_j[id].corto, sizeof g_jq); g_dlg = 2; } break;      /* SOMA_1294_QUITAR_JUEGOS */
        case Z_JBORRA: case Z_JESCONDE: g_dlg = 0; juego_quita(juego_de(g_jq), g_z[i].a == Z_JBORRA); break;
        case Z_JTODOS: juegos_todos(); break;
        case Z_JNUEVO: g_sel_u = 9; selector_abre(&g_sel, SEL_ABRIR, "Elegir un juego (.zip o su programa)", "/usuario/Descargas", 0, "zip,7z,rar,exe,com"); break;
        case Z_CREA: g_dlg = 1; break;
        case Z_TAM: g_dlg = 0; (void)crea(TAM_CIL[id]); break;
        case Z_DLG_NO: g_dlg = 0; break;
        case Z_DISCO: {
            g_dlg = 0; if (id == 2 && g_on) { avisa("El disco duro se cambia con el PC apagado, como en uno de verdad.", 0); break; }
            char c[RUTA]; cpy(c, id == 4 ? g_cd.ruta : g_u[id].ruta, sizeof c); if (!c[0] && id != 2) cpy(c, id != 4 && g_u[0].ruta[0] ? g_u[0].ruta : id != 4 && g_u[1].ruta[0] ? g_u[1].ruta : g_cd.ruta[0] ? g_cd.ruta : g_u[0].ruta[0] ? g_u[0].ruta : g_carp, sizeof c);      /* donde esten los demas */
            { int n = slen(c); while (n && c[n - 1] != '/') n--; c[n > 1 ? n - 1 : 0] = 0; }
            g_sel_u = id; selector_abre(&g_sel, SEL_ABRIR, id == 4 ? "Elegir un CD (.iso, .cue o .bin)" : id < 2 ? "Elegir un disquete (.img)" : "Elegir un disco duro (.img)", c[0] ? c : "/usuario", 0, id == 4 ? "iso,cue,bin" : "img,ima,vfd,dsk,flp"); break; }
        default: break;
        }
        return 1;
    }
    if (g_pausa && en_pantalla(mx, my)) { pausa(0); return 1; }
    if (en_pantalla(mx, my)) { g_agarra = 1; raton_mira(mx, my, 1); g_izq = timer_get_uptime_ms() + 50; }
    return 1;
}
int pc_app_tapa(int32_t mx, int32_t my) { return g_usa && !g_pausa && en_pantalla(mx, my) && !selector_activo(&g_sel) && !g_dlg; }
int pc_app_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel, int held)
{
    (void)x; (void)y; (void)w; (void)h;
    int a = -1, b = -1;
    for (int i = 0; i < g_nz; i++) { if (en(g_z[i].x, g_z[i].y, g_z[i].w, g_z[i].h)) a = i; if (mx >= g_z[i].x && my >= g_z[i].y && mx < g_z[i].x + g_z[i].w && my < g_z[i].y + g_z[i].h) b = i; }
    g_mx = mx; g_my = my;
    if (selector_activo(&g_sel)) { int r = selector_arrastra(&g_sel, mx, my, held & 1); if (wheel) { (void)selector_rueda(&g_sel, -wheel); r = 1; } g_ver += (uint32_t)r; return 1; }
    if (ficha_a() && !g_dlg) { int r = mfi_mueve(&g_fic, mx, my, held & 1); if (wheel) r |= mfi_desliza(&g_fic, -rueda_px(wheel, 64)); if (r) g_ver++; }
    raton_mira(mx, my, held);
    if (wheel && g_vista && ficha_a()) wheel = 0;
    if (LISTA) { static int en_b; int e = mba_en(&g_jb, mx, my), r = mba_mueve(&g_jb, my, held & 1, &g_jdes) | (e != en_b); en_b = e; if (r) { g_ver++; if (!wheel) return 1; } }
    if (wheel && g_vista && !g_on) { g_jdes -= rueda_filas(wheel, 2); g_ver++; return 1; }
    if (a != b) g_ver++;
    return a != b;
}
int pc_app_key(char c)
{
    if (selector_activo(&g_sel)) { if (selector_tecla(&g_sel, c) == SEL_LISTO) sel_listo(); g_ver++; return 1; }
    if (g_dlg) { if (c == 27) { g_dlg = 0; g_ver++; } return 1; }
    if (g_on) {
        if (g_pausa) { if (c == 13 || c == ' ') pausa(0); return 1; }
        if (c == 13 && teclado_pulsada(0x38) && !teclado_pulsada(0x1C)) pide_completa(); else toque(c, keyboard_last_mods());
        return 1;                                /* con la maquina encendida, todas las teclas son suyas (Esc tambien) */
    }
    if (ficha_a()) { int r = mfi_tecla(&g_fic, c); if (r != MFI_NADA) { g_ver++; return 1; } }
    if (LISTA && mba_tecla(&g_jb, c, 1, &g_jdes)) { g_ver++; return 1; }
    if (!g_vista && (c == 2 || c == 6 || c == 14 || c == 16)) {          /* SOMA_1252: con las flechas se elige el ordenador */
        int k = 0; while (k < N_PER - 1 && PER_O[k] != g_per) k++;
        k += c == 2 ? -1 : c == 6 ? 1 : c == 14 ? 3 : -3; if (k >= 0 && k < N_PER) cambia_per(PER_O[k]);
        g_ver++; return 1;
    }
    if (c == '\n' || c == '\r') { (void)enciende(); return 1; }
    return 0;
}
int pc_app_tick(void)
{
    { static int habia; int hay = ficha_a(); if (habia && !hay) mft_libera(); habia = hay; }      /* SOMA_1230 */
    if (g_msg[0] && timer_get_uptime_ms() - g_msg_t > 7000) { g_msg[0] = 0; g_ver++; }
    if (g_on && luces() != g_luces_v) g_ver++;
    return pc_app_version() != g_visto;
}

/* ---------------------------------------------------------------- las ordenes */
static void linea(char *o, uint32_t max, const char *a, const char *b) { cat(o, a, max); cat(o, b, max); cat(o, "\n", max); }
/* SOMA_1282_WINDOWS_APM: el informe entero, en Mi unidad / SOMA PC informe: por donde va la maquina, con que aparatos ha hablado, y lo que Windows 95 apunta en C: al arrancar y al buscar equipos */
#define INF "/usuario/SOMA PC informe"
static void pide_texto(int cual) { g_txt_que = cual; g_txt_ok = 0; quiere(Q_TEXTO); for (int i = 0; i < 100 && !g_txt_ok && g_on; i++) thread_sleep(10); }
static void guarda_informe(char *o, uint32_t max)
{
    static const char *const L[] = { "BOOTLOG.TXT", "DETLOG.TXT", "DETCRASH.LOG", "SETUPLOG.TXT", "NDISLOG.TXT", "WINDOWS/IOS.LOG" }; char r[96], d[96]; int bien = 0;
#ifndef WEB_HOST_TEST
    if (!unid_activa(UNID_USUARIO)) { cat(o, "Con Mi unidad (el pendrive de SOMA) se guardar\303\255a como archivo\n", max); return; }
#endif
    const uint32_t N = 4 * sizeof g_txt + 64; char *b = (char *)kmalloc(N); if (!b) return;
    b[0] = 0; cat(b, PER_N[per_a()], N); cat(b, "\n", N); cat(b, g_txt, N); for (int k = 2; k < 5; k++) { pide_texto(k == 2 ? 2 : k == 3 ? 4 : 3); if (g_txt_ok) cat(b, g_txt, N); }
#ifndef WEB_HOST_TEST
    (void)unid_mkdir(INF, 0);
#endif
    if (vfs_write(INF "/INFORME.TXT", b, slen(b)) >= 0) bien = 1;
    kfree(b);
    for (uint32_t i = 0; i < sizeof L / sizeof *L; i++) {
        cpy(r, PCU_RUTA "/", sizeof r); cat(r, L[i], sizeof r); const char *nom = L[i]; for (const char *z = nom; *z; z++) if (*z == '/') nom = z + 1;
        cpy(d, INF "/", sizeof d); cat(d, nom, sizeof d); long t = (long)vfs_size(r); if (t <= 0 || t > (4 << 20)) continue;
        uint32_t n = 0; char *q = vfs_read_alloc(r, &n); if (q) { (void)vfs_write(d, q, n); kfree(q); }
    }
    cat(o, bien ? "Guardado en Mi unidad, en la carpeta \"SOMA PC informe\"\n" : "No se pudo guardar en Mi unidad\n", max);
}
/* lo ultimo que apunto Windows al arrancar con "Logged" (F8): la ultima linea sin su Success es lo que lo para */
static void bootlog(char *o, uint32_t max)
{
    uint32_t n = 0; char *b = vfs_size(PCU_RUTA "/BOOTLOG.TXT") > 0 ? vfs_read_alloc(PCU_RUTA "/BOOTLOG.TXT", &n) : 0; o[0] = 0;
    if (!b) { linea(o, max, "En C: no hay BOOTLOG.TXT: al salir \"Starting Windows 95\", pulsa F8 y elige 2 (Logged)", ""); return; }
    while (n && (b[n - 1] == 0 || b[n - 1] == 26 || b[n - 1] == '\n' || b[n - 1] == '\r')) n--;
    uint32_t i = n, l = 0; while (i && n - i < 1500) { if (b[i - 1] == '\n' && ++l == 25) break; i--; }
    char u[2] = { 0, 0 }; for (; i < n; i++) if (b[i] == '\n' || (b[i] >= 32 && b[i] < 127)) { u[0] = b[i]; cat(o, u, max); }
    cat(o, "\n", max); kfree(b);
}
int pc_cmd(const char *a, char *o, uint32_t max)
{
    pc_app_init(); if (max) o[0] = 0;
    while (*a == ' ') a++;
    if (!*a || empieza(a, "estado")) {
        linea(o, max, "SOMA PC: ", g_on ? "encendido" : "apagado");
        for (int u = 0; u < 3; u++) { const char k[] = { ' ', ' ', (char)('A' + u), ':', ' ', 0 }; linea(o, max, k, g_u[u].ruta[0] ? g_u[u].ruta : "vac\303\255o"); }
        linea(o, max, "  D: (CD) ", g_cd.ruta[0] ? g_cd.ruta : "vac\303\255o");
        linea(o, max, "  M\303\241quina: ", PER_T[per_a()]); linea(o, max, "  Velocidad: ", vel_t(per_a(), vel_a()));
        if (g_on && g_da < 100) { cat(o, "  Este equipo no da para tanto: va al ", max); num(o, g_da, max); cat(o, " %\n", max); }
        if (g_on && g_nucleo) { cat(o, "  El procesador de verdad: a ", max); num(o, (uint32_t)((uint64_t)CICLOS_MS * g_nucleo / 1000000u), max); cat(o, " MHz, ocupado al ", max); num(o, g_ocupa, max); cat(o, " %\n", max); }      /* SOMA_1279 */
        { int k = g_jug; if (k >= 0) linea(o, max, "  Juego: ", g_j[k].nombre); }
        return 1;
    }
    if (empieza(a, "enciende")) { linea(o, max, enciende() ? g_msg : "SOMA PC: encendido", ""); return 1; }
    if (empieza(a, "apaga")) { apaga(); linea(o, max, "SOMA PC: apagado", ""); return 1; }
    if (empieza(a, "reinicia")) { if (g_on) quiere(Q_REINICIA); linea(o, max, g_on ? "SOMA PC: reiniciado" : "SOMA PC: est\303\241 apagado", ""); return 1; }
    if (empieza(a, "velocidad ")) {              /* SOMA_1277: en MHz, las de este ordenador */
        int q = 0; for (const char *p = a + 10; *p >= '0' && *p <= '9'; p++) q = q * 10 + (*p - '0');
        if (g_on) { linea(o, max, "SOMA PC: ap\303\241galo antes de cambiar de velocidad (encendido, solo el bot\303\263n Turbo)", ""); return 1; }
        for (int v = V_MIN[g_per]; v <= V_MAX[g_per]; v++) if (MHZ[v] / 100 == q) { pon_vel(v); linea(o, max, "Velocidad: ", vel_t(g_per, v)); return 1; }
        cat(o, "Velocidades de este ordenador:", max); for (int v = V_MIN[g_per]; v <= V_MAX[g_per]; v++) { cat(o, " ", max); num(o, MHZ[v] / 100u, max); } cat(o, " MHz\n", max); return 1;
    }
    if (empieza(a, "comparte ")) { uint32_t n = 0; while (a[9 + n]) n++; pc_app_suelta(a + 9, n, -1, -1); linea(o, max, g_msg, ""); return 1; }      /* SOMA_1218_PC_ASPECTO: como soltarlo en S: */
    if (empieza(a, "turbo ")) { if (!turbo_hay()) { linea(o, max, "Este ordenador no tiene bot\303\263n Turbo", ""); return 1; } pon_turbo(a[6] == 's'); linea(o, max, "Turbo: ", g_lento ? "no" : "s\303\255"); return 1; }
    if (empieza(a, "juegos")) {                  /* SOMA_1211_PC_JUEGOS */
        if (!g_on) { juegos_mira(); g_vista = 1; }
        if (!g_jn) linea(o, max, "No hay juegos: copia cada uno en su carpeta, dentro de JUEGOS, en " PCU_RUTA, "");
        for (int i = 0; i < g_jn; i++) { cat(o, g_j[i].nombre, max); cat(o, "  (", max); cat(o, g_j[i].prog[g_j[i].cual], max); cat(o, ", ", max); cat(o, PER_T[g_j[i].per], max); cat(o, ", ", max); cat(o, vel_t(g_j[i].per, g_j[i].vel), max); cat(o, ")\n", max); }
        if (g_jt > g_jn) { num(o, (uint32_t)(g_jt - g_jn), max); cat(o, " m\303\241s, quitados de la lista: se vuelven a ver con \302\253abrir somapc muestra\302\273\n", max); }
        return 1;
    }
    if (empieza(a, "quita ") || empieza(a, "borra ") || empieza(a, "muestra")) {      /* SOMA_1294_QUITAR_JUEGOS */
        if (g_on) { linea(o, max, "SOMA PC: ap\303\241galo antes", ""); return 1; }
        juegos_mira(); if (a[0] == 'm') { for (int i = 0; i < g_jt; i++) g_j[i].oculto = 0; juegos_guarda(); juegos_mira(); linea(o, max, "Todos los juegos, a la vista", ""); return 1; }
        int i = 0; while (i < g_jn && !(empieza(g_j[i].nombre, a + 6) && !g_j[i].nombre[slen(a + 6)])) i++;
        if (i == g_jn) linea(o, max, "No est\303\241 ese juego: ", a + 6); else { int b = a[0] == 'b'; juego_quita(i, b); linea(o, max, g_msg[0] ? g_msg : "Borrando de C: ", g_msg[0] ? "" : a + 6); }
        return 1;
    }
    if (empieza(a, "juega ")) {
        if (g_on) { linea(o, max, "SOMA PC: ya est\303\241 encendido", ""); return 1; }
        juegos_mira(); int i = 0; g_msg[0] = 0; while (i < g_jn && !(empieza(g_j[i].nombre, a + 6) && !g_j[i].nombre[slen(a + 6)])) i++;
        if (i == g_jn) linea(o, max, "No est\303\241 ese juego: ", a + 6); else { int mal = juega(i); linea(o, max, mal ? g_msg : "Jugando a ", mal ? "" : a + 6); }
        return 1;
    }
    if (empieza(a, "pausa")) { if (g_on) pausa(!g_pausa); linea(o, max, !g_on ? "SOMA PC: est\303\241 apagado" : g_pausa ? "SOMA PC: en pausa" : "SOMA PC: sigue", ""); return 1; }
    if (empieza(a, "completa")) { if (g_on) pide_completa(); linea(o, max, g_on ? "SOMA PC: pantalla completa (Alt+Intro para salir)" : "SOMA PC: est\303\241 apagado", ""); return 1; }
    if (empieza(a, "modelo ")) {                 /* SOMA_1209_PC_386 */
        if (g_on) { linea(o, max, "SOMA PC: ap\303\241galo antes de cambiar de m\303\241quina", ""); return 1; }
        int k = 0; while (k < N_PER && !empieza(a + 7, PER_C[k])) k++;
        if (k == N_PER) { linea(o, max, "Modelos: classic (8086, 640 KB), 286 (2 MB), 386 (4 MB), 486 (16 MB), pentium (32 MB) y mmx (64 MB)", ""); return 1; }
        cambia_per(k); linea(o, max, "M\303\241quina: ", PER_T[g_per]); linea(o, max, "  C: ", g_u[2].ruta[0] ? g_u[2].ruta : "sin disco"); return 1;
    }
    if (empieza(a, "disco ") && ((a[6] >= 'a' && a[6] <= 'c') || (a[6] >= 'A' && a[6] <= 'C')) && a[7] == ' ') {
        int u = (a[6] | 32) - 'a'; const char *r = a + 8; int fuera = empieza(r, "fuera") && !r[5];
        g_msg[0] = 0; elige(u, fuera ? "" : r);
        linea(o, max, g_msg[0] ? g_msg : fuera ? "Disco fuera" : "Disco puesto: ", g_msg[0] || fuera ? "" : r); return 1;
    }
    if (empieza(a, "disco d ")) {                /* SOMA_1219_PC_CD */
        const char *q = a + 8; int fuera = empieza(q, "fuera") && !q[5]; g_msg[0] = 0; elige_cd(fuera ? "" : q); linea(o, max, g_msg[0] ? g_msg : "Hecho", ""); return 1;
    }
    if (empieza(a, "crea ")) {                   /* SOMA_1204_PC_DISCO: un disco duro nuevo, en MB */
        uint32_t mb = 0; for (const char *s = a + 5; *s >= '0' && *s <= '9' && mb < 10000; s++) mb = mb * 10 + (uint32_t)(*s - '0');
        if (mb < 10 || mb > 2016) { linea(o, max, "Un disco duro de SOMA PC mide entre 10 y 2016 MB", ""); return 1; }
        { uint32_t c = (mb * 2048u + PCF_CIL_SECT - 1) / PCF_CIL_SECT; if (c > 1024) c = (c + 7) & ~7u; (void)crea(c > 4096 ? 4096 : c); } linea(o, max, g_msg, ""); return 1;
    }
    if (empieza(a, "texto") || empieza(a, "informe") || empieza(a, "caja") || empieza(a, "vuelta") || empieza(a, "hilos")) {      /* lo que pone la pantalla (el hilo lo deja en g_txt), por donde va la maquina, o con quien ha hablado */
        if (!g_on) { linea(o, max, "SOMA PC: est\303\241 apagado", ""); return 1; }
        pide_texto(a[0] == 'i' ? 1 : a[0] == 'c' ? 2 : a[0] == 'v' ? 3 : a[0] == 'h' ? 4 : 0);
        if (a[0] == 'i') { linea(o, max, "Ventana: ", gui_pc_delante() ? "delante" : "detr\303\241s (las teclas no le llegan)"); cat(o, "Teclas apretadas:", max); for (int k = 1; k < 256; k++) if (teclado_pulsada((uint8_t)k)) { cat(o, " ", max); num(o, (uint32_t)k, max); } cat(o, "\n", max); }
        cat(o, g_txt_ok ? g_txt : "", max);
        if (a[0] == 'i' && g_txt_ok) guarda_informe(o, max);
        return 1;
    }
    if (empieza(a, "arranque")) { bootlog(o, max); return 1; }      /* SOMA_1282_WINDOWS_APM */
    if (empieza(a, "teclea ")) {                 /* ~ es Intro */
        if (!g_on) { linea(o, max, "SOMA PC: est\303\241 apagado", ""); return 1; }
        if (g_tec_i < g_tec_n) { linea(o, max, "SOMA PC: a\303\272n est\303\241 tecleando", ""); return 1; }
        uint32_t n = 0; for (const char *s = a + 7; *s && n < sizeof g_tec; s++) g_tec[n++] = *s == '~' ? '\r' : *s;
        g_tec_f = 0; g_tec_i = 0; g_tec_n = n; linea(o, max, "Tecleado", ""); return 1;
    }
    if (empieza(a, "ficha")) {                   /* SOMA_1227_FICHAS */
        const char *q = a + 5; while (*q == ' ') q++;
        if (!*q) q = PER_FICHA[per_a()];
        if (!mfi_orden(q, o, max)) { linea(o, max, "Fichas: 8086, 286, 386, 486, pentium, mmx, plus, se, classic, iicx, lc, lcii, colorclassic, lciii, iivx, lc475, centris650, quadra650, performa580 y performa630", ""); return 1; }
        mfi_abre(&g_fic, MFI_PC, mfi_busca(q)); g_ver++; return 1;
    }
    if (empieza(a, "fotos")) { linea(o, max, mfi_todas() ? "Hace falta Mi unidad (el pendrive de SOMA) para guardar las fotos" : "Bajando las fotos de las fichas a Mi unidad / SOMA FICHAS", ""); return 1; }
    linea(o, max, "Uso: abrir somapc [enciende | apaga | reinicia | pausa | disco a|b|c|d RUTA | disco a|b|c|d fuera | crea MB | modelo classic|286|386|486|pentium|mmx | velocidad MHZ (apagado) | turbo si|no | comparte RUTA | completa | juegos | juega NOMBRE | quita NOMBRE | borra NOMBRE | muestra | teclea TEXTO (~ es Intro) | texto | informe | ficha [ORDENADOR] | fotos | estado]", "");
    return 1;
}
