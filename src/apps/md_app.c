/* SOMA_372_MEGADRIVE: ver md_app.h */
#include <stdint.h>
#include <stddef.h>
#include "md_app.h"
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
#ifndef WEB_HOST_TEST
#include "unidades.h"       /* SOMA_384_ROMS_USB: Mi unidad (exFAT) y los pendrives */
#include "medios.h"
#include "smp.h"            /* SOMA_449_CONSOLAS: el cuadro en otro nucleo */
#endif
#if defined(__x86_64__) && !defined(WEB_HOST_TEST)
#define EMU_REMOTO 1        /* SOMA_577_EMULADORES_FUERA: las consolas emulan en un proceso de ring 3 (src/user/emusvc.c) */
#include "sandbox.h"
#include "usermode.h"
#include "emu_abi.h"
extern const uint8_t _binary_emusvc_elf_start[], _binary_emusvc_elf_end[];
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

/* ---------------------------------------------------------------- el estado compartido con el hilo de la consola */
enum { O_NADA, O_CARGA, O_REINICIO, O_GUARDA, O_CARGA_EST, O_PARA };
static struct md *M;                 /* la Mega Drive si es lo que se juega (las pruebas lo miran) */
static const struct emu_sis *S;      /* SOMA_378: la consola que se juega y su estado */
static void *E; static uint32_t g_e_tam;
static uint8_t *g_rom;
static volatile int g_hilo_vivo, g_jugando, g_pausa, g_orden, g_orden_arg, g_ocupado;
static char g_ruta_pedida[220], g_ruta[220], g_base[40], g_titulo[52];
static char g_msg[200]; static volatile uint64_t g_msg_t; static volatile int g_msg_err;
static uint32_t *g_frente; static volatile uint32_t g_seq; static volatile int g_fw = 320, g_fh = 224, g_ftv = 320;
static volatile uint16_t g_botones;
static volatile uint32_t g_pad[2];   /* SOMA_382_MANDOS: lo que pulsan los mandos USB de los jugadores 1 y 2 (bits EB_*) */
static volatile uint64_t g_ult_tick;
static volatile int g_sonido = 1, g_seis, g_ranura, g_region = -1;
static volatile int g_fps; static volatile int g_pal;
static int16_t g_audio_buf[4096];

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
    while (g_rctl->hecho != seq) {
        if (!r_vivo() || timer_get_uptime_ms() - t0 > 5000) { r_cae(!r_vivo()); return -1; }
        thread_sleep(1);
        RBAR();
    }
    RBAR();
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
    sbx_prepare(&g_rc, 0, buf, len, EMU_HEAP);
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
    g_r_est_tam = g_rctl->estado_tam > EMU_BUF_MAX ? EMU_BUF_MAX : g_rctl->estado_tam;
    g_r_pal = g_rctl->r[4] != 0; g_r_tv = 320; g_r_nucleo = 0;
    return 0;
}
static void r_texto(char *d, uint32_t cap, const char *s, uint32_t scap)
{
    uint32_t k = 0; for (; k + 1 < cap && k + 1 < scap && s[k]; k++) d[k] = s[k];
    d[k] = 0;
}
#endif

static void nombre_guardado(char *o, int cap, const char *ext) { o[0] = 0; cat(o, S ? S->carpeta : "/md", cap); cat(o, "/", cap); cat(o, g_base, cap); cat(o, ext, cap); }
static void guarda_sram(void)
{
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
}

/* ---------------------------------------------------------------- el hilo de la consola */
static void carga_rom(void)
{
    char ruta[220]; cpy(ruta, g_ruta_pedida, sizeof ruta);
    if (g_jugando) { guarda_sram(); g_jugando = 0; }
    if (!g_rom) g_rom = (uint8_t *)kmalloc(MD_ROM_MAX);
    if (!g_frente) g_frente = (uint32_t *)kmalloc(sizeof(uint32_t) * FW * FH);
    if (!g_rom || !g_frente) { error("No hay memoria para la consola."); return; }
    uint32_t n = 0;
    if (!lee_archivo(ruta, &n, MD_ROM_MAX, g_rom)) {
        if (n > MD_ROM_MAX) error("Esa ROM es demasiado grande (m\303\241s de 8 MB).");
        else error("No puedo leer ese archivo.");
        return;
    }
    const struct emu_sis *s = emu_detecta(ruta, g_rom, n < 0x200 ? n : 0x200, n);
    if (!s || n > s->rom_max) {
        char m[160]; m[0] = 0; cat(m, "Ese archivo no es una ROM que sepa jugar (", sizeof m); cat(m, emu_extensiones(), sizeof m); cat(m, ").", sizeof m);
        error(m); return;
    }
#ifdef EMU_REMOTO
    {                                                                  /* SOMA_577_EMULADORES_FUERA: la ROM, a su proceso */
        char pq[160];
        S = 0; M = 0;
        int e = r_lanza(s, g_rom, n, s->region ? g_region : -1, ruta, pq, sizeof pq);
        if (e) {
            char m[240]; m[0] = 0;
            if (e > 0) { cat(m, "Esa ROM no se puede jugar en la ", sizeof m); cat(m, s->nombre, sizeof m); cat(m, ".", sizeof m); if (pq[0]) { cat(m, " ", sizeof m); cat(m, pq, sizeof m); } }
            else cat(m, "No se pudo arrancar la consola (sin memoria o sin procesos libres).", sizeof m);
            error(m); return;
        }
        S = s;
        cpy(g_ruta, ruta, sizeof g_ruta);
        md_base(ruta, g_base, sizeof g_base);
        char t[64]; r_texto(t, sizeof t, g_rctl->titulo, sizeof g_rctl->titulo);
        cpy(g_titulo, t[0] ? t : g_base, sizeof g_titulo);
        carga_sram();
        if (g_ridx < 0) return;
        g_pal = g_r_pal;
        g_pausa = 0; g_jugando = 1;
        rec_pon(ruta);
        char rg[48]; r_texto(rg, sizeof rg, g_rctl->region, sizeof g_rctl->region);
        char m[160]; m[0] = 0; cat(m, S->nombre, sizeof m); cat(m, ": ", sizeof m); cat(m, g_titulo, sizeof m); cat(m, "  (", sizeof m); cat(m, rg, sizeof m); cat(m, ")", sizeof m);
        avisa(m);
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
    if (S->carga(E, g_rom, n, S->region ? g_region : -1, ruta)) {
        char m[200]; m[0] = 0; cat(m, "Esa ROM no se puede jugar en la ", sizeof m); cat(m, S->nombre, sizeof m); cat(m, ".", sizeof m);
        const char *pq = S->no_juega ? S->no_juega(g_rom, n) : 0;   /* SOMA_380_SNES: y por que */
        if (pq) { cat(m, " ", sizeof m); cat(m, pq, sizeof m); }
        error(m); S = 0; M = 0; return;
    }
    cpy(g_ruta, ruta, sizeof g_ruta);
    md_base(ruta, g_base, sizeof g_base);
    const char *t = S->titulo(E);
    cpy(g_titulo, t && t[0] ? t : g_base, sizeof g_titulo);
    carga_sram();
    S->salida(E, 0);
    g_pal = S->pal(E);
    g_pausa = 0; g_jugando = 1;
    rec_pon(ruta);
    char m[160]; m[0] = 0; cat(m, S->nombre, sizeof m); cat(m, ": ", sizeof m); cat(m, g_titulo, sizeof m); cat(m, "  (", sizeof m); cat(m, S->region_txt(E), sizeof m); cat(m, ")", sizeof m);
    avisa(m);
}
static void orden(void)
{
    int o = g_orden; g_orden = O_NADA;
    switch (o) {
    case O_CARGA: carga_rom(); break;
    case O_REINICIO: if (g_jugando) {
        guarda_sram();
#ifdef EMU_REMOTO
        if (r_orden(EMU_C_REINICIA, 0, 0, 0, 0, 0) || r_orden(EMU_C_SALIDA, 0, 0, 0, 0, 0)) break;
#else
        S->reinicia(E); S->salida(E, 0);
#endif
        avisa("Reiniciada."); } break;
    case O_GUARDA: if (g_jugando) {
#ifdef EMU_REMOTO
        uint32_t t = g_r_est_tam ? g_r_est_tam : 1; uint8_t *b = (uint8_t *)kmalloc(t);
        if (!b) { error("Sin memoria para guardar."); break; }
        uint32_t k = 0;
        if (r_orden(EMU_C_GUARDA, 0, 0, 0, 0, 0) == 0) { k = (uint32_t)g_rctl->r[0]; if (k > t) k = 0; if (k) r_cp(EMU_BUF_OFF, b, k, 0); }
        else { kfree(b); break; }
#else
        uint32_t t = S->estado_tam(); uint8_t *b = (uint8_t *)kmalloc(t);
        if (!b) { error("Sin memoria para guardar."); break; }
        uint32_t k = S->estado_guarda(E, b, t);
#endif
        char n[64], e[6] = ".e0"; e[2] = (char)('0' + g_orden_arg); nombre_guardado(n, sizeof n, e);
        if (k && vfs_write(n, (const char *)b, k) >= 0) { char m[60]; m[0] = 0; cat(m, "Partida guardada en la ranura ", sizeof m); num(m, sizeof m, g_orden_arg); avisa(m); }
        else error("No se pudo guardar la partida.");
        kfree(b); } break;
    case O_CARGA_EST: if (g_jugando) {
        char n[64], e[6] = ".e0"; e[2] = (char)('0' + g_orden_arg); nombre_guardado(n, sizeof n, e);
        uint32_t k = 0; char *b = vfs_read_alloc(n, &k);
        if (!b) { char m[60]; m[0] = 0; cat(m, "No hay nada en la ranura ", sizeof m); num(m, sizeof m, g_orden_arg); error(m); break; }
#ifdef EMU_REMOTO
        int mal = 1;
        if (k <= EMU_BUF_MAX) { r_cp(EMU_BUF_OFF, (uint8_t *)b, k, 1); if (r_orden(EMU_C_CARGA_EST, k, 0, 0, 0, 0)) { kfree(b); break; } mal = g_rctl->r[0] != 0; }
        if (mal) error("Esa partida no es de esta versi\303\263n o est\303\241 da\303\261ada.");
#else
        if (S->estado_carga(E, (const uint8_t *)b, k)) error("Esa partida no es de esta versi\303\263n o est\303\241 da\303\261ada.");
#endif
        else { char m[60]; m[0] = 0; cat(m, "Partida cargada de la ranura ", sizeof m); num(m, sizeof m, g_orden_arg); avisa(m); }
        kfree(b); } break;
    case O_PARA: if (g_jugando) { guarda_sram(); g_jugando = 0; }
#ifdef EMU_REMOTO
        r_termina();                                                   /* SOMA_577: el proceso y su memoria se van con el juego */
#endif
        break;
    default: break;
    }
}
static void copia_frente(void)
{
#ifdef EMU_REMOTO
    if (g_ridx >= 0) {                                                 /* SOMA_577: lo dejo el proceso en la region compartida */
        int w0 = g_rctl->r[0], h = g_rctl->r[1], tv = g_rctl->r[2], w = w0;   /* una sola lectura de cada uno */
        if (w < 0 || h < 0 || w > (int)EMU_IMG_W || h > (int)EMU_IMG_H) return;
        if (w > FW) w = FW;
        if (h > FH) h = FH;
        for (int y = 0; y < h; y++) r_cp(EMU_IMG_OFF + (uint32_t)y * (uint32_t)w0 * 4u, (uint8_t *)&g_frente[y * FW], (uint32_t)w * 4u, 0);
        if (tv < 1 || tv > 2 * FW) tv = w;
        g_fw = w; g_fh = h; g_ftv = tv; g_seq++;
        return;
    }
#endif
    int w = 0, h = 0, st = 0; const uint32_t *p = S->imagen(E, &w, &h, &st);
    if (w > FW) w = FW;
    if (h > FH) h = FH;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) g_frente[y * FW + x] = p[y * st + x];
    g_fw = w; g_fh = h; g_ftv = S->ancho_tv(E, w); g_seq++;
}
/* SOMA_449_CONSOLAS: cada cuadro se emula en un nucleo secundario reservado mientras dura la partida (el escritorio, la red y lo
 * demas siguen en el 0 y ya no le quitan tiempo al juego). Las consolas solo calculan sobre su estado: se puede. Sin nucleos libres
 * (o con "megadrive nucleo off"), en este hilo, como antes. */
static int g_nucleo = -1, g_multinucleo = 1;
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
/* mandos, un cuadro (dibujado o no) y su sonido: devuelve los pares de muestras en g_audio_buf (<0 si la consola se paro) */
static int x_cuadro(int dibuja)
{
#ifdef EMU_REMOTO
    if (r_orden(EMU_C_CUADRO, g_botones | g_pad[0], g_pad[1], (uint32_t)g_seis, (uint32_t)dibuja, g_multinucleo ? 0 : EMU_F_SIN_HILOS)) return -1;
    int n = g_rctl->r[3], pal = g_rctl->r[4], nu = g_rctl->r[5] ? g_rctl->r[6] : 0;
    g_r_pal = pal != 0; g_r_nucleo = nu > 0 && nu < 256 ? nu : 0;
    if (dibuja) copia_frente();
    if (n < 0 || n > (int)EMU_AUD_PARES) n = 0;
    if (n) r_cp(EMU_AUD_OFF, (uint8_t *)g_audio_buf, (uint32_t)n * 4u, 0);
    return n;
#else
    S->mandos(E, g_botones | g_pad[0], g_pad[1], g_seis);
    emu_cuadro(dibuja);                                                  /* SOMA_449_CONSOLAS */
    if (dibuja) copia_frente();
    return S->saca(E, g_audio_buf, 2048);
#endif
}
static void emu_hilo(void *arg)
{
    (void)arg;
    int audio = 0, saltar = 0, saltos = 0, cuadros = 0;
    uint64_t siguiente = 0, t_fps = timer_get_uptime_ms(), t_sram = 0;
    while (g_hilo_vivo) {
        if (g_orden) { g_ocupado = 1; orden(); g_ocupado = 0; }
        uint64_t ahora = timer_get_uptime_ms();
        int activo = g_jugando && !g_pausa && ahora - g_ult_tick < 500;
        if (!activo) {
            emu_suelta_nucleo();                                         /* SOMA_449: el nucleo vuelve al escritorio */
            if (audio) { audio_sys_close(0); audio = 0; x_salida(0); }
            if (g_jugando && ahora - t_sram > 2000) { guarda_sram(); t_sram = ahora; }
            g_fps = 0;
            thread_sleep(20); siguiente = 0;
            continue;
        }
        if (g_sonido && !audio && audio_sys_available() && audio_sys_open(FREC, 0xFFFEu) == 0) { audio = 1; x_salida(FREC); }
        if (!g_sonido && audio) { audio_sys_close(0); audio = 0; x_salida(0); }
        uint32_t us_cuadro = x_pal() ? 20000u : 16683u;
        if (audio) {
            uint64_t st[3];
            if (audio_sys_status(st) == 0) {
                uint32_t fifo = audio_sys_fifo_bytes();
                uint64_t cola = fifo > st[0] ? fifo - st[0] : 0;
                if (cola > (uint64_t)FREC * 4u * 60u / 1000u) { thread_sleep(2); continue; }    /* con 60 ms en cola, a esperar */
            }
        } else {
            uint64_t t = ahora * 1000u;
            if (!siguiente) siguiente = t;
            if (t + 1000 < siguiente) { thread_sleep(1); continue; }
            siguiente += us_cuadro;
            if (t > siguiente + 100000) siguiente = t;
        }
        uint64_t t0 = timer_get_uptime_ms();
        int n = x_cuadro(!saltar);                                       /* SOMA_577: en su proceso */
        if (n < 0) continue;
        if (audio && n) (void)audio_sys_write(g_audio_buf, (uint32_t)n * 4u);
        uint64_t dt = timer_get_uptime_ms() - t0;
        if (dt * 1000u > us_cuadro && saltos < 3) { saltar = 1; saltos++; } else { saltar = 0; saltos = 0; }
        cuadros++;
        if (ahora - t_fps >= 1000) { g_fps = cuadros; cuadros = 0; t_fps = ahora; }
        if (ahora - t_sram > 3000) { guarda_sram(); t_sram = ahora; }
        thread_yield();
    }
    emu_suelta_nucleo();
    if (audio) audio_sys_close(0);
}
static void arranca_hilo(void)
{
    if (g_hilo_vivo) return;
    g_hilo_vivo = 1;
    if (!thread_create("consolas", emu_hilo, 0)) { g_hilo_vivo = 0; error("No se pudo arrancar la consola."); }
}

/* ---------------------------------------------------------------- la biblioteca: busca ROM en tus carpetas */
#define LIB_MAX 64
struct juego { char ruta[220], nombre[80]; uint32_t tam; };
static struct juego g_lib[LIB_MAX]; static int g_nlib, g_lib_hecha;
static uint32_t g_lib_medios;                                                      /* SOMA_384_ROMS_USB: los medios cuando se busco */
#ifndef WEB_HOST_TEST
/* SOMA_384_ROMS_USB: una ROM encontrada (una sola vez aunque se llegue por dos carpetas) */
static void lib_anade(const char *r, uint64_t tam, int bigfs_ok)
{
    if (g_nlib >= LIB_MAX || !emu_es_rom(r) || tam < 0x200 || tam > MD_ROM_MAX) return;
    for (int i = 0; i < g_nlib; i++) { const char *a = g_lib[i].ruta, *b = r; while (*a && *a == *b) { a++; b++; } if (!*a && !*b) return; }
    uint8_t cab[0x200];                                                          /* .md tambien es Markdown: se mira la cabecera */
    if (!bigfs_ok && vfs_read_at(r, 0, cab, sizeof cab) != (int)sizeof cab) return;
    if (bigfs_ok) { int e = 0; struct bigfs *fs = bigfs_sys(&e); uint32_t ino;
        if (!fs || bigfs_lookup(fs, r, &ino) != (int)BIGFS_T_FILE || bigfs_read(fs, ino, 0, cab, sizeof cab) != (int64_t)sizeof cab) return; }
    if (!emu_detecta(r, cab, sizeof cab, (uint32_t)tam)) return;
    struct juego *j = &g_lib[g_nlib++];
    cpy(j->ruta, r, sizeof j->ruta); md_base(r, j->nombre, sizeof j->nombre); j->tam = (uint32_t)tam;
}
static int lib_ruta(char *r, uint32_t cap, const char *dir, const char *nom)
{
    if (sl(dir) + sl(nom) + 2 >= cap) return 0;
    r[0] = 0; cat(r, dir, cap); if (r[sl(r) - 1] != '/') cat(r, "/", cap); cat(r, nom, cap);
    return 1;
}
/* SOMA_384_ROMS_USB: Mi unidad en exFAT y los pendrives (exFAT o FAT) no estan en BIGFS: se leen por sus unidades */
static void lib_dir_unid(const char *dir, int prof)
{
    if (g_nlib >= LIB_MAX) return;
    if (medios_es_raiz(dir)) {                                                   /* /usb: cada medio, desde su raiz */
        for (int i = 0; i < medios_n() && g_nlib < LIB_MAX; i++) {
            struct medio_info mi; if (medios_info(i, &mi) || mi.tipo == MEDIO_OTRO) continue;
            lib_dir_unid(mi.ruta, 0);
        }
        return;
    }
    char r[220];
    if (unid_ruta(dir, 0) >= 0) {
        int cap = 96, tot = 0;
        struct exfat_dirent *d = (struct exfat_dirent *)kmalloc((size_t)cap * sizeof *d);
        if (!d) return;
        int n = unid_listar(dir, d, cap, &tot);
        for (int i = 0; i < n && g_nlib < LIB_MAX; i++) {
            if (d[i].name[0] == '.' || !lib_ruta(r, sizeof r, dir, d[i].name)) continue;
            if (d[i].is_dir) { if (prof < 2) lib_dir_unid(r, prof + 1); }
            else lib_anade(r, d[i].size, 0);
        }
        kfree(d);
    } else if (medios_fat_es(dir)) {
        int cap = 128, tot = 0;
        struct fat_dirent *d = (struct fat_dirent *)kmalloc((size_t)cap * sizeof *d);
        if (!d) return;
        int n = medios_fat_listar(dir, d, cap, &tot);
        for (int i = 0; i < n && g_nlib < LIB_MAX; i++) {
            if (d[i].name[0] == '.' || !lib_ruta(r, sizeof r, dir, d[i].name)) continue;
            if (d[i].is_dir) { if (prof < 2) lib_dir_unid(r, prof + 1); }
            else lib_anade(r, d[i].size, 0);
        }
        kfree(d);
    }
}
static void lib_dir(struct bigfs *fs, const char *dir, int prof)
{
    uint32_t ino;
    if (bigfs_lookup(fs, dir, &ino) != (int)BIGFS_T_DIR) return;
    uint32_t cur = 0; struct bigfs_stat st;
    while (g_nlib < LIB_MAX && bigfs_readdir(fs, ino, &cur, &st) > 0) {
        if (st.name[0] == '.') continue;
        char r[220]; r[0] = 0; cat(r, dir, sizeof r); if (r[sl(r) - 1] != '/') cat(r, "/", sizeof r); cat(r, st.name, sizeof r);
        if (st.type == BIGFS_T_DIR) { if (prof < 2) lib_dir(fs, r, prof + 1); continue; }
        lib_anade(r, st.size, 1);
    }
}
#endif
static void lib_busca(void)
{
    g_lib_hecha = 1; g_nlib = 0;
#ifndef WEB_HOST_TEST
    g_lib_medios = medios_version();
    /* SOMA_385_ROMS_MODELOS: lo primero, MODELOS/roms del pendrive de SOMA (se llenan desde el ordenador; en SOMA es de solo lectura) */
    static const char *const D[] = { "/modelos/roms", "/usuario/roms", "/usuario/megadrive", "/usuario/juegos", "/usuario/consolas", "/usuario/Descargas", "/usuario", "/usb", "/tmp" };
    int e = 0; struct bigfs *fs = bigfs_sys(&e);
    for (unsigned i = 0; i < sizeof D / sizeof D[0]; i++) {
        int prof = i < 6 ? 0 : 1;
        if (unid_ruta(D[i], 0) >= 0 || vfs_es_usb(D[i])) lib_dir_unid(D[i], prof);
        else if (fs) lib_dir(fs, D[i], prof);
    }
#endif
}

/* ---------------------------------------------------------------- la ventana */
enum { MO_BIBLIO, MO_JUEGO, MO_AYUDA, MO_MANDOS };
enum { H_BOTON = 1, H_CAMPO };
enum { A_ABRIR = 1, A_PAUSA, A_REINICIO, A_GUARDA, A_CARGA, A_RMENOS, A_RMAS, A_ESCALA, A_SONIDO, A_SEIS, A_AYUDA, A_BIBLIO, A_BUSCAR, A_VOLVER, A_REGION, A_MANDOS, A_MINTER, A_MRESET,
       A_JUEGO0 = 100, A_REC0 = 200, A_MANDO0 = 300, A_ASIG0 = 320 };
struct hit { int x, y, w, h, tipo, val; };
#define MAXH 160
static struct hit g_hit[MAXH]; static int g_nh;
static void hit(int x, int y, int w, int h, int tipo, int val) { if (g_nh < MAXH) { struct hit *t = &g_hit[g_nh++]; t->x = x; t->y = y; t->w = w; t->h = h; t->tipo = tipo; t->val = val; } }
static int g_init, g_modo = MO_BIBLIO, g_exacta, g_scroll;
static uint32_t g_ver = 1, g_seq_visto;
static struct tfield g_tf; static char g_bf[220]; static int g_foco;
static uint8_t g_ant[256];

static int g_wf = -1;
static int has_wf(void) { if (g_wf < 0) g_wf = wf_init() ? 1 : 0; return g_wf; }
static int tw(const char *s, int px, int fl) { int n = (int)sl(s); return has_wf() ? wf_width(s, (uint32_t)n, px, fl) : n * 8; }
static void tx(int x, int top, int h, const char *s, int px, uint32_t col, int fl)
{
    int n = (int)sl(s); if (!n) return;
    if (has_wf()) { int p = wf_ui_px(px); wf_draw(x, top + (h + (p * 72) / 100) / 2, s, (uint32_t)n, px, col, fl, 255); return; }
    font_draw_string((uint32_t)(x < 0 ? 0 : x), (uint32_t)(top + (h - 10) / 2 < 0 ? 0 : top + (h - 10) / 2), s, col, 1);
}
static void txc(int x, int y, int w, int h, const char *s, int px, uint32_t col, int fl) { if (w <= 0 || h <= 0) return; fb_set_clip(x, y, w, h); tx(x, y, h, s, px, col, fl); fb_reset_clip(); }
static void rect(int x, int y, int w, int h, uint32_t c) { if (w > 0 && h > 0) { if (x < 0) { w += x; x = 0; } if (y < 0) { h += y; y = 0; } if (w > 0 && h > 0) fb_fill_rect((uint32_t)x, (uint32_t)y, (uint32_t)w, (uint32_t)h, c); } }
static int boton(int x, int y, int w, const char *t, int on, int val, uint32_t col)
{
    if (!w) w = tw(t, 13, 0) + 22;
    fb_fill_rrect_aa(x, y, w, 30, 7, on ? 0xFF1A3558u : 0xFF151E2Eu);
    tx(x + (w - tw(t, 13, 0)) / 2, y, 30, t, 13, col ? col : on ? K_ACC2 : K_TXT, 0);
    hit(x, y, w, 30, H_BOTON, val);
    return w;
}

void md_app_init(void)
{
    if (g_init) return;
    g_init = 1;
    tf_init(&g_tf, g_bf, sizeof g_bf, 0);
    tf_set(&g_tf, "/modelos/roms/");
    rec_carga();
}
uint32_t md_app_version(void) { return g_ver; }
void md_app_abre(const char *ruta)
{
    md_app_init();
    if (!ruta || !*ruta) { g_modo = g_jugando ? MO_JUEGO : MO_BIBLIO; ++g_ver; return; }
    cpy(g_ruta_pedida, ruta, sizeof g_ruta_pedida);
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
}
static void accion(int a);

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
    if (!S) return 0;
    const char *const *T = S == &EMU_MD ? MDS : S == &EMU_SMS ? SMS_ : S == &EMU_GG ? GG_ : S == &EMU_NES ? NES_ : SNES_;
    return T[f];
}
/* lee los mandos (cada vez que la ventana da un paso): 1 si hay que repintar */
static int mandos_tick(void)
{
    mandos_carga();
    int r = 0;
    uint32_t f[2] = { mandos_funciones_jugador(0), mandos_funciones_jugador(1) };
    int juego = g_modo == MO_JUEGO && g_jugando;
    for (int j = 0; j < 2; j++) {
        if ((f[j] & (1u << MF_PAUSA)) && !(g_mfun_ant[j] & (1u << MF_PAUSA)) && juego) { g_pausa = !g_pausa; r = 1; }   /* boton Xbox / PS */
        g_mfun_ant[j] = f[j];
        g_pad[j] = juego && !g_pausa && g_capt < 0 ? mf_a_eb(f[j]) : 0;
    }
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
        boton(cx + cw - 110, yy + 160, 110, "Volver", 1, A_VOLVER, 0);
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
    boton(cx, ry, 260, "Volver", 1, A_VOLVER, 0);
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
int md_app_tick(void)
{
    md_app_init();
    int r = 0;
    uint64_t ahora = timer_get_uptime_ms();
    g_ult_tick = ahora;
    if (g_msg[0] && ahora - g_msg_t > (g_msg_err ? 6000u : 2500u)) { g_msg[0] = 0; r = 1; }
    if (mandos_tick()) r = 1;                                       /* SOMA_382_MANDOS */
    if (g_modo == MO_JUEGO && g_jugando) {
        lee_mando();
        if (recien(0x3F)) accion(A_GUARDA);                  /* F5 */
        if (recien(0x42)) accion(A_CARGA);                   /* F8 */
        if (recien(0x40)) accion(A_RMENOS);                  /* F6 */
        if (recien(0x41)) accion(A_RMAS);                    /* F7 */
        if (recien(0x0F)) accion(A_REINICIO);                /* Tab */
    } else g_botones = 0;
    for (int i = 0; i < 256; i++) g_ant[i] = (uint8_t)pulsada((uint8_t)i);
    if (g_seq != g_seq_visto) { g_seq_visto = g_seq; r = 1; }
    if (g_ocupado || g_orden) r = 1;
    if (r) ++g_ver;
    return r;
}

/* ---------------------------------------------------------------- pintar */
static void pinta_juego(int x, int y, int w, int h)
{
    rect(x, y, w, h, 0x00000000u);
    if (!g_jugando || !g_frente) {
        txc(x + 20, y + h / 2 - 15, w - 40, 30, g_orden == O_CARGA || g_ocupado ? "Cargando\342\200\246" : "No hay ning\303\272n juego en marcha.", 15, K_DIM, 0);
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
    fb_blit_scale(dx, dy, dw, dh, g_frente, fw, fh, FW);
    if (g_pausa) {
        fb_fill_rect_alpha(dx, dy, dw, dh, 0x90000000u);
        char t[90]; t[0] = 0; cat(t, "Esc para seguir  \302\267  F5 guardar  \302\267  F8 cargar (ranura ", sizeof t); num(t, sizeof t, g_ranura); cat(t, ")", sizeof t);
        int t1 = tw("En pausa", 24, WF_BOLD), t2 = tw(t, 13, 0), bw = (t1 > t2 ? t1 : t2) + 60;
        int bx = dx + (dw - bw) / 2, by = dy + dh / 2 - 50;
        fb_fill_rrect_aa(bx, by, bw, 100, 14, 0xE00B1220u);
        tx(dx + (dw - t1) / 2, by + 12, 40, "En pausa", 24, K_TXT, WF_BOLD);
        tx(dx + (dw - t2) / 2, by + 58, 28, t, 13, K_DIM, 0);
    }
}
static void pinta_biblio(int x, int y, int w, int h)
{
    int cx = x + 24, cw = w - 48; if (cw > 860) { cx = x + (w - 860) / 2; cw = 860; }
    int yy = y + 16;
#ifndef WEB_HOST_TEST
    if (g_lib_hecha && g_lib_medios != medios_version()) lib_busca();            /* SOMA_384_ROMS_USB: se ha enchufado o quitado un pendrive */
#endif
    if (!g_lib_hecha) lib_busca();
    /* abrir por ruta */
    fb_fill_rrect_aa(cx, yy, cw, 74, 12, 0xFF151E2Eu);
    tx(cx + 16, yy + 6, 22, "Abrir una ROM de Mega Drive, Master System, Game Gear, NES o Super Nintendo (.md .sms .gg .nes .sfc .smc...):", 12, K_DIM, 0);
    tf_render(&g_tf, cx + 16, yy + 30, cw - 150, 30, g_foco, "/modelos/roms/juego.sfc", K_TXT);
    hit(cx + 16, yy + 30, cw - 150, 30, H_CAMPO, 0);
    boton(cx + cw - 124, yy + 30, 110, "Jugar", 1, A_ABRIR, 0);
    yy += 90;
    if (g_nrec) {
        tx(cx, yy, 26, "Recientes", 15, K_TXT, WF_BOLD); yy += 30;
        for (int i = 0; i < g_nrec && yy + 40 < y + h; i++) {
            fb_fill_rrect_aa(cx, yy, cw, 36, 9, 0xFF121A28u);
            char b[80]; md_base(g_rec[i], b, sizeof b);
            txc(cx + 14, yy, cw / 2, 36, b, 13, K_TXT, WF_BOLD);
            txc(cx + cw / 2, yy, cw / 2 - 14, 36, g_rec[i], 11, K_DIM, 0);
            hit(cx, yy, cw, 36, H_BOTON, A_REC0 + i);
            yy += 40;
        }
        yy += 8;
    }
    tx(cx, yy, 26, "En tus carpetas", 15, K_TXT, WF_BOLD);
    boton(cx + cw - 104, yy - 2, 104, "Buscar otra vez", 0, A_BUSCAR, 0);
    yy += 32;
    if (!g_nlib) {
        txc(cx, yy, cw, 22, "No he encontrado juegos. Copia tus ROM en la carpeta roms de la partici\303\263n MODELOS del pendrive (o en /usuario/roms) y pulsa \302\253Buscar otra vez\302\273.", 12, K_DIM, 0);
        yy += 24;
        txc(cx, yy, cw, 22, "Tambi\303\251n puedes abrirlas desde el gestor de archivos.", 12, K_DIM, 0);
        return;
    }
    int col = cw >= 640 ? 2 : 1, ancho = (cw - (col - 1) * 10) / col;
    int filas = (g_nlib + col - 1) / col;
    int visibles = (y + h - yy) / 44; if (visibles < 1) visibles = 1;
    if (g_scroll > filas - visibles) g_scroll = filas - visibles;
    if (g_scroll < 0) g_scroll = 0;
    for (int f = g_scroll; f < filas && yy + 40 <= y + h; f++) {
        for (int c = 0; c < col; c++) {
            int i = f * col + c; if (i >= g_nlib) break;
            int bx = cx + c * (ancho + 10);
            fb_fill_rrect_aa(bx, yy, ancho, 38, 9, 0xFF151E2Eu);
            fb_fill_rrect_aa(bx + 10, yy + 9, 20, 20, 5, 0xFF000000u | K_ACC);
            txc(bx + 40, yy, ancho - 120, 38, g_lib[i].nombre, 13, K_TXT, 0);
            char t[24]; t[0] = 0; num(t, sizeof t, (g_lib[i].tam + 1023) / 1024); cat(t, " KB", sizeof t);
            txc(bx + ancho - 78, yy, 70, 38, t, 11, K_DIM, 0);
            hit(bx, yy, ancho, 38, H_BOTON, A_JUEGO0 + i);
        }
        yy += 44;
    }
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
    boton(cx + cw - 110, yy, 110, "Volver", 1, A_VOLVER, 0);
}
static void pinta_barra(int x, int y, int w)
{
    rect(x, y, w, TB_H, K_BAR); rect(x, y + TB_H - 1, w, 1, K_LINE);
    int bx = x + 10, by = y + 8;
    bx += boton(bx, by, 0, "Juegos", g_modo == MO_BIBLIO, A_BIBLIO, 0) + 6;
    if (g_jugando) {
        bx += boton(bx, by, 0, g_pausa ? "Seguir" : "Pausa", g_pausa, A_PAUSA, 0) + 6;
        bx += boton(bx, by, 0, "Reiniciar", 0, A_REINICIO, 0) + 6;
        bx += boton(bx, by, 0, "Guardar", 0, A_GUARDA, 0) + 4;
        bx += boton(bx, by, 0, "Cargar", 0, A_CARGA, 0) + 4;
        bx += boton(bx, by, 28, "\342\210\222", 0, A_RMENOS, 0) + 2;
        { char t[16]; t[0] = 0; cat(t, "Ranura ", sizeof t); num(t, sizeof t, g_ranura); bx += boton(bx, by, 0, t, 0, A_RMAS, K_DIM) + 2; }
        bx += boton(bx, by, 28, "+", 0, A_RMAS, 0) + 10;
    }
    int rx = x + w - 10;
    rx -= 92; boton(rx, by, 88, "Controles", g_modo == MO_AYUDA, A_AYUDA, 0);
    { char t[24]; t[0] = 0; cat(t, "Mandos", sizeof t); int nm = mandos_cuantos(); if (nm) { cat(t, " (", sizeof t); num(t, sizeof t, nm); cat(t, ")", sizeof t); }
      rx -= 96; boton(rx, by, 92, t, g_modo == MO_MANDOS, A_MANDOS, nm ? 0 : K_DIM); }   /* SOMA_382_MANDOS */
    if (!S || S->seis) { rx -= 92; boton(rx, by, 88, g_seis ? "6 botones" : "3 botones", 0, A_SEIS, 0); }
    rx -= 82; boton(rx, by, 78, g_sonido ? "Sonido" : "Sin sonido", g_sonido, A_SONIDO, 0);
    rx -= 92; boton(rx, by, 88, g_exacta ? "P\303\255xel" : "Ajustar", 0, A_ESCALA, 0);
    static const char *const R[] = { "Regi\303\263n auto", "Jap\303\263n", "Am\303\251rica", "Europa" };
    rx -= 112; boton(rx, by, 108, R[g_region + 1], 0, A_REGION, 0);
    if (g_jugando && g_modo == MO_JUEGO && rx - bx > 120) {
        char t[90]; t[0] = 0; cat(t, g_titulo, sizeof t);
        if (g_fps) { cat(t, "  \302\267  ", sizeof t); num(t, sizeof t, g_fps); cat(t, " fps", sizeof t); }
        txc(bx, by, rx - bx - 10, 30, t, 12, K_DIM, 0);
    }
}
void md_app_render(uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, int focused)
{
    (void)focused;
    md_app_init(); g_nh = 0;
    int x = (int)wx, y = (int)wy, w = (int)ww, h = (int)wh;
    fb_fill_rect(wx, wy, ww, wh, K_WIN);
    pinta_barra(x, y, w);
    int pie = g_msg[0] ? 26 : 0;
    int ay = y + TB_H, ah = h - TB_H - pie;
    fb_set_clip(x, ay, w, ah);
    if (g_modo == MO_JUEGO) pinta_juego(x, ay, w, ah);
    else if (g_modo == MO_AYUDA) pinta_ayuda(x, ay, w, ah);
    else if (g_modo == MO_MANDOS) pinta_mandos(x, ay, w, ah);
    else pinta_biblio(x, ay, w, ah);
    fb_reset_clip();
    if (pie) { rect(x, y + h - pie, w, pie, g_msg_err ? 0x003B1111u : K_BAR); txc(x + 16, y + h - pie, w - 32, pie, g_msg, 12, g_msg_err ? 0x00FCA5A5u : K_ACC2, 0); }
}

/* ---------------------------------------------------------------- acciones */
static void accion(int a)
{
    if (a >= A_JUEGO0 && a < A_JUEGO0 + LIB_MAX) { if (a - A_JUEGO0 < g_nlib) md_app_abre(g_lib[a - A_JUEGO0].ruta); return; }
    if (a >= A_REC0 && a < A_REC0 + REC_MAX) { if (a - A_REC0 < g_nrec) { char r[220]; cpy(r, g_rec[a - A_REC0], sizeof r); md_app_abre(r); } return; }
    if (a >= A_MANDO0 && a < A_MANDO0 + MANDOS_MAX) { g_msel = a - A_MANDO0; g_capt = -1; ++g_ver; return; }   /* SOMA_382_MANDOS */
    if (a >= A_ASIG0 && a < A_ASIG0 + MF_N * 2) { const struct mando *m = mandos_get(g_msel); if (m) { g_capt = a - A_ASIG0; mandos_base(m, g_cbase); } ++g_ver; return; }
    switch (a) {
    case A_MANDOS: g_capt = -1; g_modo = g_modo == MO_MANDOS ? (g_jugando ? MO_JUEGO : MO_BIBLIO) : MO_MANDOS; if (g_jugando && g_modo == MO_MANDOS) g_pausa = 1; break;
    case A_MINTER: mandos_intercambia(); avisa("Jugadores 1 y 2 intercambiados."); break;
    case A_MRESET: mandos_perfil_restablece(g_msel); g_capt = -1; avisa("Botones de f\303\241brica para este mando."); break;
    case A_ABRIR: if (!emu_es_rom(g_bf)) { char m[120]; m[0] = 0; cat(m, "Escribe la ruta de una ROM (", sizeof m); cat(m, emu_extensiones(), sizeof m); cat(m, ").", sizeof m); error(m); break; } md_app_abre(g_bf); break;
    case A_PAUSA: if (g_jugando) { g_pausa = !g_pausa; g_modo = MO_JUEGO; } break;
    case A_REINICIO: if (g_jugando) g_orden = O_REINICIO; break;
    case A_GUARDA: if (g_jugando) { g_orden_arg = g_ranura; g_orden = O_GUARDA; } break;
    case A_CARGA: if (g_jugando) { g_orden_arg = g_ranura; g_orden = O_CARGA_EST; } break;
    case A_RMENOS: g_ranura = (g_ranura + 9) % 10; { char m[40]; m[0] = 0; cat(m, "Ranura ", sizeof m); num(m, sizeof m, g_ranura); avisa(m); } break;
    case A_RMAS: g_ranura = (g_ranura + 1) % 10; { char m[40]; m[0] = 0; cat(m, "Ranura ", sizeof m); num(m, sizeof m, g_ranura); avisa(m); } break;
    case A_ESCALA: g_exacta = !g_exacta; break;
    case A_SONIDO: g_sonido = !g_sonido; avisa(g_sonido ? "Sonido activado." : "Sin sonido."); break;
    case A_SEIS: g_seis = !g_seis; avisa(g_seis ? "Mando de 6 botones (X Y Z con Q W E)." : "Mando de 3 botones (el de siempre)."); break;
    case A_REGION: g_region = g_region >= 2 ? -1 : g_region + 1; avisa(g_jugando ? "La regi\303\263n cuenta al abrir el juego otra vez." : "Regi\303\263n elegida."); break;
    case A_AYUDA: g_modo = g_modo == MO_AYUDA ? (g_jugando ? MO_JUEGO : MO_BIBLIO) : MO_AYUDA; if (g_jugando && g_modo == MO_AYUDA) g_pausa = 1; break;
    case A_BIBLIO: g_modo = MO_BIBLIO; if (g_jugando) g_pausa = 1; break;
    case A_BUSCAR: lib_busca(); { char m[60]; m[0] = 0; num(m, sizeof m, g_nlib); cat(m, g_nlib == 1 ? " juego encontrado." : " juegos encontrados.", sizeof m); avisa(m); } break;
    case A_VOLVER: g_capt = -1; g_modo = g_jugando ? MO_JUEGO : MO_BIBLIO; break;
    default: break;
    }
    ++g_ver;
}
int md_app_clip_op(int op)
{
    md_app_init();
    if (g_modo == MO_BIBLIO) { tf_clip(&g_tf, op); ++g_ver; }
    return 1;
}
int md_app_click(int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh)
{
    (void)wx; (void)wy; (void)ww; (void)wh;
    md_app_init(); ++g_ver;
    for (int i = g_nh - 1; i >= 0; i--) {
        struct hit *t = &g_hit[i]; if (mx < t->x || mx >= t->x + t->w || my < t->y || my >= t->y + t->h) continue;
        if (t->tipo == H_BOTON) { g_foco = 0; accion(t->val); return 0; }
        if (t->tipo == H_CAMPO) { g_foco = 1; tf_press(&g_tf, mx, my, keyboard_shift_held()); return 0; }
    }
    g_foco = 0;
    if (g_modo == MO_JUEGO && g_jugando) g_pausa = !g_pausa;       /* un clic en el juego: pausa */
    return 0;
}
static int g_held_ant;
int md_app_mouse(int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, int wheel, int held, int rclick)
{
    (void)wx; (void)wy; (void)ww; (void)wh; (void)rclick;
    int r = 0;
    if (g_foco && held && g_tf.dragging && tf_drag(&g_tf, mx, my, held)) r = 1;
    if (!held && g_held_ant) tf_drag(&g_tf, mx, my, 0);
    g_held_ant = held;
    if (wheel && g_modo == MO_BIBLIO) { g_scroll -= wheel; r = 1; }
    if (r) ++g_ver;
    return r;
}
int md_app_key(char ch)
{
    int c = (uint8_t)ch;
    md_app_init(); ++g_ver;
    if (g_modo == MO_JUEGO) {
        if (c == 27) { if (g_jugando) g_pausa = !g_pausa; else { g_modo = MO_BIBLIO; } return 1; }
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
    if (c == 27) { if (g_foco) { g_foco = 0; return 1; } if (g_jugando) { g_modo = MO_JUEGO; return 1; } return 0; }
    if (g_foco) { int r = tf_key(&g_tf, ch, keyboard_ctrl_held(), keyboard_shift_held()); if (r == TF_ENTER) accion(A_ABRIR); return 1; }
    if (c == 13 && g_nlib) { md_app_abre(g_lib[0].ruta); return 1; }
    return 1;
}

/* ---------------------------------------------------------------- la orden `megadrive` */
static void put(char *o, uint32_t cap, uint32_t *p, const char *s) { if (!cap) return; uint32_t q = *p; if (q >= cap) { o[cap - 1] = 0; return; } while (s && *s && q + 1 < cap) o[q++] = *s++; o[q] = 0; *p = q; }   /* SOMA_642_GCC15 */
static const char *salta(const char *s) { while (*s == ' ') s++; return s; }
static const char *palabra(const char *s, const char *w) { s = salta(s); uint32_t n = sl(w); for (uint32_t i = 0; i < n; i++) if (baja(s[i]) != w[i]) return 0; if (s[n] && s[n] != ' ') return 0; return salta(s + n); }
int md_cmd(const char *args, char *out, uint32_t max)
{
    uint32_t p = 0; out[0] = 0; const char *r;
    md_app_init();
    args = salta(args ? args : "");
    extern void gui_open_megadrive(const char *rom);
    if (!*args || palabra(args, "juegos") || palabra(args, "lista")) {
        lib_busca();
        if (g_jugando) {
            put(out, max, &p, "Jugando: "); put(out, max, &p, g_titulo); put(out, max, &p, g_pausa ? " (en pausa)" : "");
            char t[96]; t[0] = 0;                                        /* SOMA_449_CONSOLAS: a cuantos cuadros y en que nucleo */
            cat(t, "  |  ", sizeof t); num(t, sizeof t, g_fps); cat(t, " fps, ", sizeof t);
#ifdef EMU_REMOTO
            if (g_r_nucleo > 0) { cat(t, "emulando en el n\303\272cleo ", sizeof t); num(t, sizeof t, g_r_nucleo); }
#else
            if (g_nucleo > 0) { cat(t, "emulando en el n\303\272cleo ", sizeof t); num(t, sizeof t, g_nucleo); }
#endif
            else cat(t, g_multinucleo ? "emulando en el n\303\272cleo 0 (no hay otro libre)" : "emulando en el n\303\272cleo 0 (megadrive nucleo off)", sizeof t);
            put(out, max, &p, t); put(out, max, &p, "\n");
        }
        if (!g_nlib) put(out, max, &p, "No he encontrado juegos en /modelos/roms, /usuario/roms, /usuario, /usb ni /tmp.\n");
        for (int i = 0; i < g_nlib; i++) { put(out, max, &p, "  "); put(out, max, &p, g_lib[i].ruta); put(out, max, &p, "\n"); }
        put(out, max, &p, "Consolas: Mega Drive, Master System, Game Gear, NES y Super Nintendo.\nUso: megadrive <rom> | megadrive ventana | megadrive pausa | megadrive guarda [n] | megadrive carga [n] | megadrive para | megadrive nucleo on|off\n");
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
    if ((r = palabra(args, "nucleo"))) {                     /* SOMA_449_CONSOLAS: megadrive nucleo on|off */
        if (r[0] == 'o' && r[1] == 'f') g_multinucleo = 0; else if (r[0] == 'o' && r[1] == 'n') g_multinucleo = 1;
        put(out, max, &p, g_multinucleo ? "Las consolas emulan en un n\303\272cleo propio cuando lo hay (megadrive nucleo off: en el 0, como antes).\n"
                                        : "Las consolas emulan en el n\303\272cleo 0, como antes (megadrive nucleo on: en uno propio).\n");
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
        const char *q = palabra(args, "qemu"); char dst[40]; cpy(dst, "/tmp/qemu.", sizeof dst); cat(dst, (*q == 's' || *q == 'g' || *q == 'n') ? q : "md", sizeof dst);   /* SOMA_378: megadrive qemu sms|gg (SOMA_379: |nes) */
        if (!k || vfs_write(dst, b, k) < 0) { kfree(b); put(out, max, &p, "QEMU no trae opt/soma/rom.\n"); return 1; }
        kfree(b); gui_open_megadrive(dst); put(out, max, &p, "ROM de QEMU en "); put(out, max, &p, dst); put(out, max, &p, ": jugando.\n"); return 1;
    }
#endif
    /* una ruta */
    char ruta[220]; uint32_t k = 0; while (args[k] && k + 1 < sizeof ruta) { ruta[k] = args[k]; k++; } ruta[k] = 0;
    while (k && ruta[k - 1] == ' ') ruta[--k] = 0;
    if (!emu_es_rom(ruta)) {
        /* un nombre de la biblioteca */
        lib_busca();
        for (int i = 0; i < g_nlib; i++) { char a[80]; cpy(a, g_lib[i].nombre, sizeof a); int ok = 1; for (uint32_t j = 0; ruta[j] && ok; j++) if (baja(a[j]) != baja(ruta[j])) ok = 0; if (ok) { cpy(ruta, g_lib[i].ruta, sizeof ruta); break; } }
    }
    if (!emu_es_rom(ruta)) { put(out, max, &p, "No encuentro esa ROM. Uso: megadrive /usuario/roms/juego.md (o .sms, .gg, .nes, .sfc)\n"); return 1; }
    gui_open_megadrive(ruta);
    put(out, max, &p, "Abriendo "); put(out, max, &p, ruta); put(out, max, &p, " en Consolas.\n");
    return 1;
}
