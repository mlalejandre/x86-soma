/* SOMA_589_BLUETOOTH: el Bluetooth en el nucleo (ver bt.h). Aqui no se analiza nada que llegue por radio: un hilo ("bt") mueve
 * paquetes HCI entre el adaptador USB (bt_usb.h) y el proceso aislado btsvc, que lleva la pila; lo que devuelve el proceso (la lista
 * de dispositivos) se comprueba y se limpia antes de ensenarlo. */
#include <stdint.h>
#include "bt.h"
#include "bt_abi.h"
#include "bt_usb.h"
#include "mem.h"
#include "fs.h"
#include "thread.h"
#include "idt.h"
#include "console.h"
#include "sandbox.h"
#include "usermode.h"
#include "bootfb.h"
#include "fwcfg.h"
#include "rng.h"
#include "hid_proto.h"
#include "mouse.h"
#include "clipboard.h"
#include "audio.h"         /* SOMA_608_BLUETOOTH_AUDIO: los auriculares son otra salida de sonido */
#include "audio_sys.h"

extern const uint8_t _binary_btsvc_elf_start[], _binary_btsvc_elf_end[];
#define BBAR() __asm__ volatile ("" ::: "memory")

static struct sbx_call g_c; static struct uregion g_sh; static int g_idx = -1;
static struct bt_ctl *g_ctl;
static volatile int g_hilo, g_parar, g_ocupado;
static uint32_t g_gen;
static char g_err[128];
static struct bt_disp g_lista[BT_MAX_DISP]; static uint32_t g_nlista;
/* SOMA_590_BLUETOOTH_LE: los vinculados (con su clave) se guardan aqui; /etc/secreto/ no lo leen los agentes ni lo exportan */
#define BT_CLAVES "/etc/secreto/bluetooth.conf"
static struct bt_vinc g_vinc[BT_MAX_VINC]; static uint32_t g_nvinc, g_vinc_seq;
static uint32_t g_ev_teclas, g_ev_raton;
static uint8_t g_prev[BT_MAX_VINC][8];
static uint32_t g_clave_seq;
static uint8_t g_rep_u; static uint8_t g_rep_d; static uint64_t g_rep_t0, g_rep_t;

/* ---------------------------------------------------------------- cadenas */
static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void put(char *o, uint32_t cap, uint32_t *p, const char *s) { if (!cap) return; uint32_t q = *p; if (q >= cap) { o[cap - 1] = 0; return; } while (s && *s && q + 1 < cap) o[q++] = *s++; o[q] = 0; *p = q; }   /* SOMA_642_GCC15 */
static void putn(char *o, uint32_t cap, uint32_t *p, int64_t v)
{
    char b[24]; int n = 0; if (v < 0) { put(o, cap, p, "-"); v = -v; }
    do { b[n++] = (char)('0' + v % 10); v /= 10; } while (v && n < 23);
    while (n) { char c[2] = { b[--n], 0 }; put(o, cap, p, c); }
}
static void hex2(char *o, uint32_t cap, uint32_t *p, uint8_t v) { static const char H[] = "0123456789ABCDEF"; char c[3] = { H[v >> 4], H[v & 15], 0 }; put(o, cap, p, c); }
static void cpy(char *d, const char *s, uint32_t cap) { uint32_t p = 0; if (cap) d[0] = 0; put(d, cap, &p, s); }
static int empieza(const char *s, const char *w) { while (*w && *s == *w) { s++; w++; } return !*w && (*s == 0 || *s == ' '); }

/* un nombre que llega por radio: UTF-8 valido, sin caracteres de control y terminado; lo demas se cambia por '?' */
void bt_limpia_nombre(char *s, uint32_t cap)
{
    if (!cap) return;
    s[cap - 1] = 0;
    uint32_t n = sl(s), i = 0;
    while (i < n) {
        uint8_t c = (uint8_t)s[i];
        uint32_t k = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 0;
        int ok = k && i + k <= n && !(k == 2 && c < 0xC2) && !(k == 4 && c > 0xF4);
        for (uint32_t j = 1; ok && j < k; j++) if (((uint8_t)s[i + j] & 0xC0) != 0x80) ok = 0;
        if (ok && k == 1 && (c < 0x20 || c == 0x7F)) ok = 0;
        if (!ok) { s[i] = '?'; i++; continue; }
        i += k;
    }
    while (n && s[n - 1] == ' ') s[--n] = 0;
}

/* ---------------------------------------------------------------- el firmware (Intel 8265) */
static const uint8_t *modulo(const char *nombre, uint32_t *n)
{
    uint64_t a = 0, l = 0;
    if (bootinfo_module(nombre, &a, &l) && l && l <= BT_FW_MAX) { *n = (uint32_t)l; return (const uint8_t *)(uintptr_t)a; }
    return 0;
}

/* ---------------------------------------------------------------- Intel 8265: el firmware, aqui mismo
 * Cargar el firmware es hablar con el propio adaptador (no con nada que llegue por radio) y son unas 2.300 ordenes seguidas, cada
 * una esperando su respuesta: hecho desde el proceso, cada vuelta pasaria por el planificador. Se hace aqui, con un hilo que espera
 * la respuesta mirando el USB, y de lo que contesta el adaptador solo se mira el codigo de evento, la orden y el estado. Como
 * btintel de Linux: Read Version; en el cargador (variante 0x06), Read Boot Params, Secure Send de la cabecera, la clave publica,
 * la firma y el resto en trozos de 4 bytes; espera el resultado (evento 0xFF/0x06), Intel Reset con el parametro de arranque
 * (orden 0xFC0E del firmware), espera el arranque (0xFF/0x02) y manda la configuracion DDC. */
static uint8_t g_ev[260]; static uint32_t g_evn;
static int g_v06 = -1, g_v02;                                      /* eventos de Intel que llegaron mientras se esperaba otra cosa */
static int fw_evento(uint32_t ms)                                  /* el siguiente evento del adaptador en g_ev (1) o 0 */
{
    static uint8_t b[BT_PKT_MAX + 8];
    uint64_t t0 = timer_get_uptime_ms(); uint32_t vueltas = 0;
    while (timer_get_uptime_ms() - t0 < ms) {
        uint8_t t; int n = bt_usb_recibe(&t, b, sizeof b);
        if (n < 0) return 0;
        if (n > 0 && t == BT_T_EVT && n >= 2 && (uint32_t)n == 2u + b[1] && (uint32_t)n <= sizeof g_ev) {
            for (int i = 0; i < n; i++) g_ev[i] = b[i];
            g_evn = (uint32_t)n; return 1;
        }
        if (++vueltas > 2000) { thread_yield(); vueltas = 0; }       /* la respuesta suele llegar en menos de 1 ms */
    }
    return 0;
}
/* una orden y su Command Complete: estado (o -1); rsp: los parametros de vuelta tras el estado */
static int fw_orden(uint8_t tipo, uint16_t op, const uint8_t *par, uint32_t pl, uint8_t *rsp, uint32_t cap)
{
    uint8_t b[260];
    if (pl > 255) return -1;
    b[0] = (uint8_t)op; b[1] = (uint8_t)(op >> 8); b[2] = (uint8_t)pl;
    for (uint32_t i = 0; i < pl; i++) b[3 + i] = par[i];
    if (bt_usb_envia(tipo, b, 3 + pl)) return -1;
    for (int k = 0; k < 8; k++) {
        if (!fw_evento(3000)) return -1;
        if (g_ev[0] == 0x0E && g_evn >= 6 && (uint16_t)(g_ev[3] | g_ev[4] << 8) == op) {
            for (uint32_t i = 0; rsp && i < cap && 6 + i < g_evn; i++) rsp[i] = g_ev[6 + i];
            return g_ev[5];
        }
        if (g_ev[0] == 0x0F && g_evn >= 6 && (uint16_t)(g_ev[4] | g_ev[5] << 8) == op) return g_ev[2];
        if (g_ev[0] == 0xFF && g_evn >= 3) { if (g_ev[2] == 0x06) g_v06 = g_evn >= 4 ? g_ev[3] : 0; else if (g_ev[2] == 0x02) g_v02 = 1; }
    }
    return -1;
}
static char g_diag[640];                                           /* SOMA_593: lo que paso al cargar el firmware */
static void diag(const char *t) { uint32_t p = sl(g_diag); put(g_diag, sizeof g_diag, &p, t); }
static void diag_hex(const uint8_t *b, uint32_t n) { char t[4]; for (uint32_t i = 0; i < n; i++) { uint32_t q = 0; t[0] = 0; put(t, sizeof t, &q, " "); hex2(t, sizeof t, &q, b[i]); diag(t); } }
static int g_ss_r;                                                 /* SOMA_592: lo que contesto el ultimo Secure Send (-1 = nada) */
static int fw_ss(uint8_t tipo, const uint8_t *p, uint32_t n)
{
    while (n) {
        uint8_t b[253]; uint32_t k = n > 252 ? 252 : n;
        b[0] = tipo; for (uint32_t i = 0; i < k; i++) b[1 + i] = p[i];
        g_ss_r = fw_orden(BT_T_CMD_BULK, 0xFC09, b, k + 1, 0, 0);
        if (g_ss_r < 0 && g_evn) { diag("ultimo evento visto:"); diag_hex(g_ev, g_evn > 12 ? 12 : g_evn); diag("\n"); }
        if (g_ss_r != 0) return -1;
        p += k; n -= k;
    }
    return 0;
}
static void err_ss(char *err, uint32_t cap, const char *que)          /* el porque, con lo que se sabe */
{
    diag(que); diag(g_ss_r < 0 ? ": Secure Send sin respuesta\n" : ": Secure Send con estado\n");
    uint32_t p = 0; if (cap) err[0] = 0;
    put(err, cap, &p, que);
    if (g_ss_r < 0) put(err, cap, &p, " (no contesto)");
    else { put(err, cap, &p, " (estado 0x"); hex2(err, cap, &p, (uint8_t)g_ss_r); put(err, cap, &p, ")"); }
}
static int fw_vendor(uint8_t sub, uint32_t ms, uint8_t *res)
{
    if (sub == 0x06 && g_v06 >= 0) { if (res) *res = (uint8_t)g_v06; return 1; }
    if (sub == 0x02 && g_v02) return 1;
    uint64_t t0 = timer_get_uptime_ms();
    while (timer_get_uptime_ms() - t0 < ms) {
        if (!fw_evento(ms)) return 0;
        if (g_ev[0] == 0xFF && g_evn >= 3 && g_ev[2] == sub) { if (res) *res = g_evn >= 4 ? g_ev[3] : 0; return 1; }
    }
    return 0;
}
static int intel_firmware(const uint8_t *fw, uint32_t fl, const uint8_t *dd, uint32_t dl, char *err, uint32_t cap)
{
    uint8_t v[16];
    for (int i = 0; i < 16; i++) v[i] = 0;
    g_diag[0] = 0;
    if (fw_orden(BT_T_CMD, 0xFC05, 0, 0, v, sizeof v) != 0) { diag("Read Version: sin respuesta\n"); cpy(err, "el adaptador Intel no responde a Read Version", cap); return -1; }
    diag("Read Version:"); diag_hex(v, 10); diag("\n");
    /* v: hw_platform, hw_variant, hw_revision, fw_variant, ... (tras el estado) */
    if (v[3] == 0x23) return 0;                                    /* ya estaba en marcha (un reinicio en caliente) */
    if (v[3] != 0x06) { cpy(err, "el adaptador Intel esta en un modo desconocido", cap); return -1; }
    uint8_t bp[32]; for (int i = 0; i < 32; i++) bp[i] = 0;
    if (fw_orden(BT_T_CMD, 0xFC0D, 0, 0, bp, sizeof bp) != 0) { diag("Read Boot Params: sin respuesta\n"); cpy(err, "Read Boot Params fallo", cap); return -1; }
    diag("Boot Params:"); diag_hex(bp, 24); diag("\n");
    uint16_t revid = (uint16_t)(bp[3] | bp[4] << 8);
    if (v[1] != 12 || revid != 16) { cpy(err, "este adaptador Intel necesita otro firmware (no es el ibt-12-16 del 8265)", cap); return -1; }
    if (!fw || fl < 644) { cpy(err, "falta el firmware ibt-12-16.sfi (firmware/ al compilar)", cap); return -1; }
    kprint("BT: cargando el firmware del Intel 8265\n");
    bt_usb_cargador(1);
    g_v06 = -1; g_v02 = 0;
    uint64_t t0 = timer_get_uptime_ms();
    if (fw_ss(0x00, fw, 128) || fw_ss(0x03, fw + 128, 256) || fw_ss(0x02, fw + 388, 256)) { bt_usb_cargador(0); err_ss(err, cap, "el adaptador rechazo la cabecera del firmware"); return -1; }
    uint32_t o = 644, frag = 0, bootp = 0;
    while (o + frag < fl) {
        if (o + frag + 3 > fl) { cpy(err, "firmware cortado", cap); return -1; }
        uint16_t op = (uint16_t)(fw[o + frag] | fw[o + frag + 1] << 8); uint32_t pl = fw[o + frag + 2];
        if (o + frag + 3 + pl > fl) { cpy(err, "firmware cortado", cap); return -1; }
        if (op == 0xFC0E && pl >= 4) bootp = (uint32_t)fw[o + frag + 3] | (uint32_t)fw[o + frag + 4] << 8 | (uint32_t)fw[o + frag + 5] << 16 | (uint32_t)fw[o + frag + 6] << 24;
        frag += 3 + pl;
        if (frag % 4 == 0) {
            if (fw_ss(0x01, fw + o, frag)) { bt_usb_cargador(0); err_ss(err, cap, "el adaptador rechazo un trozo del firmware"); return -1; }
            o += frag; frag = 0;
        }
    }
    if (frag) { cpy(err, "el firmware no acaba en un trozo de 4 bytes", cap); return -1; }
    /* SOMA_594: el modo cargador (eventos tambien por bulk) sigue hasta que el firmware ha arrancado, como btintel de Linux
     * (INTEL_BOOTLOADER se quita despues de esperar el arranque): el aviso de arranque puede llegar por bulk */
    uint8_t res = 1;
    if (!fw_vendor(0x06, 5000, &res)) { bt_usb_cargador(0); cpy(err, "el adaptador no confirmo el firmware", cap); return -1; }
    if (res) { bt_usb_cargador(0); cpy(err, "el adaptador no acepto el firmware (firma)", cap); return -1; }
    diag("firmware enviado y aceptado; arrancando\n");
    uint8_t rs[11] = { 0x01, 0xFC, 8, 0x00, 0x01, 0x00, 0x01, (uint8_t)bootp, (uint8_t)(bootp >> 8), (uint8_t)(bootp >> 16), (uint8_t)(bootp >> 24) };
    g_evn = 0;
    {   char t[48]; uint32_t q = 0; t[0] = 0; put(t, sizeof t, &q, "Intel Reset a los "); putn(t, sizeof t, &q, (int64_t)timer_get_uptime_ms()); put(t, sizeof t, &q, " ms"); diag(t); }
    /* SOMA_596_BLUETOOTH_REARRANQUE: mientras rearranca (unos 13 ms sin contestar al USB) no se le manda nada; antes, al primer
     * fallo se le mandaba una orden de control que dejaba parado EP0 para siempre. Despues se reaniman los extremos (o se reexplora
     * el USB si el puerto se desactivo) y se le pregunta la version: el aviso de arranque puede haberse perdido. */
    bt_usb_silencio();
    if (bt_usb_envia(BT_T_CMD, rs, sizeof rs)) diag(": el envio no se confirmo (puede haber rearrancado ya)");
    int aviso = fw_vendor(0x02, 400, 0);
    diag(aviso ? ": aviso de arranque recibido\n" : ": sin aviso en 400 ms\n");
    bt_usb_cargador(0);
    int listo = 0;
    for (int intento = 0; intento < 4 && !listo; intento++) {
        if (bt_usb_reanima()) {
            diag("el puerto USB se desactivo: reexplorando\n");
            extern int xhci_rescan(void);
            for (int k = 0; k < 5 && xhci_rescan() != 0; k++) thread_sleep(300);
            thread_sleep(300);
            if (!bt_usb_presente(0, 0)) { diag("tras reexplorar, el adaptador no aparece\n"); thread_sleep(700); continue; }
        }
        for (int i = 0; i < 16; i++) v[i] = 0;
        int rv = fw_orden(BT_T_CMD, 0xFC05, 0, 0, v, sizeof v);
        if (rv == 0) { diag("Read Version tras el arranque:"); diag_hex(v, 10); diag("\n"); listo = v[3] == 0x23; if (!listo) break; }
        else { diag("Read Version tras el arranque: sin respuesta\n"); thread_sleep(500); }
    }
    if (!listo) { cpy(err, "el firmware no arranco", cap); return -1; }
    bt_usb_cargador(0);                                             /* ya en marcha: por bulk, datos ACL */
    diag("arrancado\n");
    for (int i = 0; i < 16; i++) v[i] = 0;
    if (fw_orden(BT_T_CMD, 0xFC05, 0, 0, v, sizeof v) != 0 || v[3] != 0x23) { cpy(err, "tras arrancar, el adaptador no esta en modo operativo", cap); return -1; }
    for (uint32_t i = 0; i < dl; ) {                               /* DDC: [longitud][id y datos]... */
        uint32_t l = dd[i];
        if (!l || i + 1 + l > dl) break;
        if (fw_orden(BT_T_CMD, 0xFC8B, dd + i, l + 1, 0, 0) != 0) { cpy(err, "el adaptador rechazo la configuracion DDC", cap); return -1; }
        i += 1 + l;
    }
    kprint("BT: firmware en marcha ("); kprint_dec((uint32_t)(timer_get_uptime_ms() - t0)); kprint(" ms)\n");
    return 0;
}

/* ---------------------------------------------------------------- SOMA_590: los vinculados en disco */
static int hexv(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
static int hex_lee(const char *s, uint8_t *o, uint32_t n) { for (uint32_t i = 0; i < n; i++) { int a = hexv(s[2 * i]), b = hexv(s[2 * i + 1]); if (a < 0 || b < 0) return -1; o[i] = (uint8_t)(a << 4 | b); } return 0; }
static void hex_pon(char *o, uint32_t cap, uint32_t *p, const uint8_t *b, uint32_t n) { for (uint32_t i = 0; i < n; i++) hex2(o, cap, p, b[i]); }
static void vinc_carga(void)
{
    g_nvinc = 0;
    uint32_t n = 0; char *b = vfs_read_alloc(BT_CLAVES, &n);
    if (!b) return;
    for (uint32_t i = 0; i < n && g_nvinc < BT_MAX_VINC; ) {
        uint32_t e = i; while (e < n && b[e] != '\n') e++;
        /* addr(12) tipo(1) hid(1) ltk(32) rand(16) ediv(4) nombre */
        if (e - i >= 12 + 1 + 1 + 1 + 1 + 1 + 32 + 1 + 16 + 1 + 4) {
            const char *l = b + i; struct bt_vinc v; for (uint32_t k = 0; k < sizeof v; k++) ((uint8_t *)&v)[k] = 0;
            uint8_t ed[2];
            if (!hex_lee(l, v.addr, 6) && l[12] == ' ' && l[13] >= '0' && l[13] <= '2' && l[14] == ' ' && l[15] >= '0' && l[15] <= '4' && l[16] == ' '
                && !hex_lee(l + 17, v.ltk, 16) && l[49] == ' ' && !hex_lee(l + 50, v.rand, 8) && l[66] == ' ' && !hex_lee(l + 67, ed, 2)) {
                v.tipo_dir = (uint8_t)(l[13] - '0'); v.hid = (uint8_t)(l[15] - '0'); v.ediv = (uint16_t)(ed[0] << 8 | ed[1]); v.tam_clave = 16;
                uint32_t q = 71, k = 0; if (q < e - i && l[q] == ' ') q++;
                while (q < e - i && k + 1 < sizeof v.nombre) v.nombre[k++] = l[q++];
                bt_limpia_nombre(v.nombre, sizeof v.nombre);
                g_vinc[g_nvinc++] = v;
            }
        }
        i = e + 1;
    }
    for (uint32_t k = 0; k < n; k++) ((volatile char *)b)[k] = 0;
    kfree(b);
}
static void vinc_guarda(void)
{
    static char b[BT_MAX_VINC * 160 + 16]; uint32_t p = 0; b[0] = 0;
    for (uint32_t i = 0; i < g_nvinc; i++) {
        const struct bt_vinc *v = &g_vinc[i];
        hex_pon(b, sizeof b, &p, v->addr, 6); put(b, sizeof b, &p, v->tipo_dir == BT_DIR_CLASICO ? " 2 " : v->tipo_dir ? " 1 " : " 0 ");   /* SOMA_608: 2 clasico */
        char h[3] = { (char)('0' + (v->hid <= BT_HID_AUDIO ? v->hid : 0)), ' ', 0 }; put(b, sizeof b, &p, h);
        hex_pon(b, sizeof b, &p, v->ltk, 16); put(b, sizeof b, &p, " "); hex_pon(b, sizeof b, &p, v->rand, 8); put(b, sizeof b, &p, " ");
        uint8_t ed[2] = { (uint8_t)(v->ediv >> 8), (uint8_t)v->ediv }; hex_pon(b, sizeof b, &p, ed, 2);
        put(b, sizeof b, &p, " "); put(b, sizeof b, &p, v->nombre); put(b, sizeof b, &p, "\n");
    }
    (void)vfs_write(BT_CLAVES, b, p);
    for (uint32_t k = 0; k < sizeof b; k++) ((volatile char *)b)[k] = 0;
}
/* la lista que manda el proceso: se comprueba entera antes de quedarsela */
static void vinc_toma(void)
{
    struct bt_ctl *C = g_ctl;
    uint32_t n = C->nvinc;
    if (n > BT_MAX_VINC) return;
    for (uint32_t i = 0; i < n; i++) {
        struct bt_vinc v = C->vinc[i];
        if (v.tipo_dir > BT_DIR_CLASICO || v.hid > BT_HID_AUDIO) return;   /* SOMA_608: y los clasicos de audio */
        bt_limpia_nombre(v.nombre, sizeof v.nombre);
        for (char *q = v.nombre; *q; q++) if (*q == '\n' || *q == '\r') *q = ' ';
        g_vinc[i] = v;
    }
    g_nvinc = n;
    vinc_guarda();
}
/* una pulsacion o un movimiento del proceso: se acota y se mete en el sistema */
static void entrada(const struct bt_in_ev *e)
{
    if (e->tipo == 2) {
        int32_t dx = e->dx, dy = e->dy;
        dx = dx > 2000 ? 2000 : dx < -2000 ? -2000 : dx;
        dy = dy > 2000 ? 2000 : dy < -2000 ? -2000 : dy;
        int w = e->rueda > 15 ? 15 : e->rueda < -15 ? -15 : e->rueda;
        mouse_inject(dx, -dy, (uint8_t)(e->botones & 3u), w);
        g_ev_raton++;
    } else if (e->tipo == 1 && e->disp < BT_MAX_VINC) {
        uint8_t out[64], *prev = g_prev[e->disp];
        int n = hid_kbd_diff(prev, e->kb, out, 64);
        for (int k = 0; k < n; k++) keyboard_inject_scancode(out[k]);
        g_ev_teclas += (uint32_t)n;
        int sigue = 0; for (int k = 2; k < 8; k++) if (g_rep_u && e->kb[k] == g_rep_u) sigue = 1;   /* repeticion, como el teclado USB */
        if (!sigue) g_rep_u = 0;
        for (int k = 2; k < 8; k++) {
            uint8_t u = e->kb[k]; int nueva = u > 3;
            for (int j = 2; j < 8; j++) if (prev[j] == u) nueva = 0;
            if (nueva) { g_rep_u = u; g_rep_d = e->disp; g_rep_t0 = g_rep_t = timer_get_uptime_ms(); }
        }
        for (int k = 0; k < 8; k++) prev[k] = e->kb[k];
    }
}
static void repite(void)
{
    if (!g_rep_u) return;
    uint64_t t = timer_get_uptime_ms();
    if (t - g_rep_t0 < 500 || t - g_rep_t < 33) return;
    g_rep_t = t;
    uint8_t sc[2]; int n = hid_usage_to_set1(g_rep_u, sc);
    for (int k = 0; k < n; k++) keyboard_inject_scancode(sc[k]);
}

/* ---------------------------------------------------------------- el hilo que mueve los paquetes */
static void pon_rx(uint8_t tipo, const uint8_t *p, uint32_t n)
{
    struct bt_ctl *C = g_ctl;
    uint32_t h = C->rx_head, q = C->rx_tail;
    if (h - q > BT_RING || BT_RING - (h - q) < n + 3) return;              /* el proceso no da abasto: se pierde */
    uint8_t cab[3] = { tipo, (uint8_t)n, (uint8_t)(n >> 8) };
    uint8_t *rx = (uint8_t *)(uintptr_t)g_sh.frames[0];
    for (uint32_t i = 0; i < 3 + n; i++) {
        uint32_t off = BT_RX_OFF + (h + i) % BT_RING, pgi = off >> 12;
        rx = (uint8_t *)(uintptr_t)g_sh.frames[pgi];
        rx[off & 0xFFF] = i < 3 ? cab[i] : p[i - 3];
    }
    BBAR(); C->rx_head = h + 3 + n;
}
static int toma_tx(uint8_t *tipo, uint8_t *p, uint32_t cap)
{
    struct bt_ctl *C = g_ctl;
    uint32_t h = C->tx_head, q = C->tx_tail;
    if (h - q < 3) return 0;
    if (h - q > BT_RING) { C->tx_tail = h; return -1; }
    uint8_t cab[3];
    for (uint32_t i = 0; i < 3; i++) { uint32_t off = BT_TX_OFF + (q + i) % BT_RING; cab[i] = ((uint8_t *)(uintptr_t)g_sh.frames[off >> 12])[off & 0xFFF]; }
    uint32_t n = (uint32_t)cab[1] | (uint32_t)cab[2] << 8;
    if (n > cap || n > BT_PKT_MAX || h - q < 3 + n || (cab[0] != BT_T_CMD && cab[0] != BT_T_ACL && cab[0] != BT_T_CMD_BULK)) { C->tx_tail = h; return -1; }
    for (uint32_t i = 0; i < n; i++) { uint32_t off = BT_TX_OFF + (q + 3 + i) % BT_RING; p[i] = ((uint8_t *)(uintptr_t)g_sh.frames[off >> 12])[off & 0xFFF]; }
    BBAR(); C->tx_tail = q + 3 + n;
    *tipo = cab[0];
    return (int)n;
}
/* ================================================================ SOMA_608_BLUETOOTH_AUDIO: la salida de sonido "auriculares"
 * Para el nucleo de audio (audio.c) es un hardware mas: un anillo que "lee un DMA" al ritmo del reloj (au_pos). Lo que ese DMA
 * imaginario acaba de leer se copia al anillo de sonido del proceso (BT_AU_OFF), que lo codifica en SBC y lo manda. Si el proceso
 * no da abasto, se pierde (y se cuenta). */
#define AU_RING (64u * 1024u)
static uint8_t *g_au_ring; static uint32_t g_au_frec; static uint64_t g_au_t0, g_au_copiado, g_au_perdidos;
static int g_au_salida; static char g_au_nombre[64];
static uint32_t au_pon(const uint8_t *p, uint32_t n)                /* al anillo de sonido del proceso; devuelve lo que cupo */
{
    struct bt_ctl *C = g_ctl;
    if (!C || g_idx < 0) return 0;
    uint32_t h = C->au_cab, q = C->au_cola;
    if (h - q > BT_AU_RING) { C->au_cab = q; h = q; }
    uint32_t libre = BT_AU_RING - (h - q);
    if (n > libre) n = libre;
    for (uint32_t i = 0; i < n;) {
        uint32_t off = BT_AU_OFF + (h + i) % BT_AU_RING, k = 4096u - (off & 0xFFF);
        if (k > n - i) k = n - i;
        if ((h + i) % BT_AU_RING + k > BT_AU_RING) k = BT_AU_RING - (h + i) % BT_AU_RING;
        uint8_t *d = (uint8_t *)(uintptr_t)g_sh.frames[off >> 12] + (off & 0xFFF);
        for (uint32_t j = 0; j < k; j++) d[j] = p[i + j];
        i += k;
    }
    BBAR(); C->au_cab = h + n;
    return n;
}
static int au_start(void *ctx, uint32_t frec)
{
    (void)ctx;
    g_au_frec = frec; g_au_t0 = timer_get_uptime_ms(); g_au_copiado = 0;
    if (g_ctl) { g_ctl->au_frec = frec; BBAR(); g_ctl->au_on = 1; usermode_avisa(g_idx); }
    return 0;
}
static void au_stop(void *ctx) { (void)ctx; if (g_ctl) g_ctl->au_on = 0; }
static uint32_t au_pos(void *ctx)
{
    (void)ctx;
    uint64_t bytes = (timer_get_uptime_ms() - g_au_t0) * g_au_frec / 1000u * 4u;
    if (bytes - g_au_copiado > AU_RING) { g_au_perdidos += bytes - AU_RING - g_au_copiado; g_au_copiado = bytes - AU_RING; }
    int aviso = 0;
    while (g_au_copiado < bytes) {
        uint32_t off = (uint32_t)(g_au_copiado % AU_RING), n = (uint32_t)(bytes - g_au_copiado);
        if (n > AU_RING - off) n = AU_RING - off;
        uint32_t k = au_pon(g_au_ring + off, n);
        g_au_perdidos += n - k; g_au_copiado += n; aviso = 1;
    }
    if (aviso && g_idx >= 0) usermode_avisa(g_idx);
    return (uint32_t)(bytes % AU_RING);
}
static struct audio_hw g_au_hw;
static void au_salida(int si)                                        /* cambia la salida de sonido (fuera del hilo de audio) */
{
    if (si == g_au_salida) return;
    if (si) {
        if (!g_au_ring && !(g_au_ring = (uint8_t *)kmalloc(AU_RING))) return;
        g_au_hw.ctx = 0; g_au_hw.ring = g_au_ring; g_au_hw.ring_bytes = AU_RING;
        g_au_hw.start = au_start; g_au_hw.stop = au_stop; g_au_hw.pos = au_pos;
        audio_sys_salida(&g_au_hw, g_au_nombre);
        char m[128]; uint32_t q = 0; m[0] = 0; put(m, sizeof m, &q, "Sonido por Bluetooth: "); put(m, sizeof m, &q, g_au_nombre);
        kprint("BT: "); kprint(m); kprint("\n"); clip_toast_ms(m, 4000);
    } else {
        audio_sys_salida(0, 0);
        kprint("BT: el sonido vuelve a los altavoces\n"); clip_toast_ms("Sonido por los altavoces", 3000);
    }
    g_au_salida = si;
}
static void au_mira(void)                                            /* en el hilo "bt": el proceso dice si hay auriculares listos */
{
    struct bt_ctl *C = g_ctl;
    int32_t vi = C->a2dp_vinc;
    int listo = C->a2dp >= BT_A_LISTO && vi >= 0 && vi < (int32_t)g_nvinc && vi < BT_MAX_VINC;
    if (listo && !g_au_salida) { cpy(g_au_nombre, g_vinc[vi].nombre[0] ? g_vinc[vi].nombre : "auriculares", sizeof g_au_nombre); bt_limpia_nombre(g_au_nombre, sizeof g_au_nombre); }
    au_salida(listo);
}

/* ---------------------------------------------------------------- SOMA_1064_OBS_BLUETOOTH: los anuncios para el Observatorio
 * El hilo del Bluetooth pasa los registros del proceso a un anillo del nucleo, comprobados y con la hora: asi quien los lee nunca
 * toca la region del proceso, que puede desaparecer. */
#define OB_RN 256u
static struct obs_bt_ev g_ob_r[OB_RN]; static volatile uint32_t g_ob_cab, g_ob_cola; static uint32_t g_ob_perd;
static volatile int g_ob_quiere;
static int ob_toma(struct bt_ctl *C)
{
    uint32_t h = C->ob_cab, t = C->ob_cola; int algo = 0;
    BBAR();
    if (h - t > BT_OB_N) t = h;
    for (; t != h; t++, algo = 1) {
        if (g_ob_cab - g_ob_cola >= OB_RN) { g_ob_perd++; continue; }
        struct bt_obs_ev e; uint32_t off = BT_OB_OFF + (t % BT_OB_N) * 64u;
        const uint8_t *src = (const uint8_t *)(uintptr_t)g_sh.frames[off >> 12] + (off & 0xFFF);
        for (uint32_t k = 0; k < sizeof e; k++) ((uint8_t *)&e)[k] = src[k];
        struct obs_bt_ev *d = &g_ob_r[g_ob_cab % OB_RN];
        if (e.marcas & BT_OB_META) {                                     /* SOMA_1068_OBS_METADATOS: viene de un proceso: todo se comprueba */
            struct bt_obs_meta r; for (uint32_t k = 0; k < sizeof r; k++) ((uint8_t *)&r)[k] = ((const uint8_t *)&e)[k];
            for (uint32_t k = 0; k < sizeof *d; k++) ((uint8_t *)d)[k] = 0;
            d->t_ms = timer_get_uptime_ms(); d->con_meta = 1; d->aleatoria = r.aleatoria != 0;
            for (int k = 0; k < 6; k++) d->addr[k] = r.addr[5 - k];
            struct obs_bmeta *m = &d->m; obs_bmeta_inicia(m);
            m->banderas = r.banderas; m->cat = r.cat < OBS_K_N ? r.cat : 0; m->s_hay = r.s_hay; m->s_de = r.s_de <= OBS_SF_BATERIA ? r.s_de : 0;
            m->temp_c = r.temp_c; m->hum_c = r.hum_c; m->pres_dpa = r.pres_dpa; m->mv = r.mv; m->luz = r.luz; m->bat = r.bat; m->estados = r.estados & (OBS_S_PUERTA | OBS_S_MOV);
            if (m->temp_c < -9000 || m->temp_c > 20000) m->s_hay &= (uint8_t)~OBS_S_TEMP;
            if (m->hum_c > 10000) m->s_hay &= (uint8_t)~OBS_S_HUM;
            if (m->bat > 100) m->s_hay &= (uint8_t)~OBS_S_BAT;
            if (m->mv < 500 || m->mv > 30000) m->s_hay &= (uint8_t)~OBS_S_MV;
            if (m->pres_dpa < 3000 || m->pres_dpa > 12000) m->s_hay &= (uint8_t)~OBS_S_PRES;
            m->n_serv = r.n_serv <= OBS_META_SERV ? r.n_serv : OBS_META_SERV; for (int k = 0; k < OBS_META_SERV; k++) m->serv[k] = r.serv[k];
            m->fastpair = r.fastpair & 0xFFFFFFu; m->ritmo_ms = r.ritmo_ms; m->baliza = r.baliza <= OBS_B_UID ? r.baliza : 0;
            if (m->baliza == OBS_B_IBEACON) { for (int k = 0; k < 16; k++) m->ib_uuid[k] = r.u.ib.uuid[k]; m->ib_mayor = r.u.ib.mayor; m->ib_menor = r.u.ib.menor; }
            else if (m->baliza == OBS_B_URL) { uint32_t k = 0; for (; k < sizeof r.u.url && k + 1 < sizeof m->url && r.u.url[k] > 0x20 && r.u.url[k] < 0x7F; k++) m->url[k] = r.u.url[k]; m->url[k] = 0; if (!k) m->baliza = 0; }
            BBAR(); g_ob_cab++;
            continue;
        }
        if (e.rssi > 20 || e.rssi < -120) continue;
        d->con_meta = 0;
        d->t_ms = timer_get_uptime_ms();
        for (int k = 0; k < 6; k++) d->addr[k] = e.addr[5 - k];
        d->aleatoria = e.aleatoria != 0; d->marcas = e.marcas & 7; d->rssi = e.rssi; d->tx = e.tx; d->apar = e.apar; d->fab = e.fab;
        for (uint32_t k = 0; k < sizeof d->nombre; k++) d->nombre[k] = e.nombre[k];
        bt_limpia_nombre(d->nombre, sizeof d->nombre);
        BBAR(); g_ob_cab++;
    }
    C->ob_cola = t;
    return algo;
}
int bt_obs_lee(struct obs_bt_ev *e)
{
    if (g_ob_cola == g_ob_cab) return 0;
    BBAR(); *e = g_ob_r[g_ob_cola % OB_RN]; BBAR();
    g_ob_cola++;
    return 1;
}
void bt_obs_pon(int on) { if (on && !g_ob_quiere) g_ob_cola = g_ob_cab; g_ob_quiere = on; }
void bt_obs_estado(struct obs_bt_estado *o)
{
    struct bt_ctl *C = g_ctl;
    o->presente = bt_usb_presente(0, 0); o->encendido = bt_encendido();
    o->escucha = o->encendido && C ? (int)(C->ob_on > 2 ? 1 : C->ob_on) : 0; o->anuncios = o->encendido && C ? C->ob_anuncios : 0; o->perdidas = g_ob_perd + (o->encendido && C ? C->ob_perdidas : 0);
}

static void hilo(void *arg)
{
    (void)arg;
    static uint8_t b[BT_PKT_MAX + 8];
    uint64_t ultimo = timer_get_uptime_ms();
    while (!g_parar) {
        int algo = 0;
        if (g_idx < 0 || !usermode_proc_alive(g_idx)) break;
        if (bt_usb_generacion() != g_gen || !bt_usb_presente(0, 0)) { cpy(g_err, "el adaptador se ha desconectado", sizeof g_err); break; }
        for (int k = 0; k < 16; k++) {
            uint8_t t; int n = bt_usb_recibe(&t, b, sizeof b);
            if (n <= 0) break;
            pon_rx(t, b, (uint32_t)n); algo = 1;
        }
        if (algo) usermode_avisa(g_idx);
        {   struct bt_ctl *C = g_ctl;                                 /* SOMA_590: pulsaciones y movimientos */
            uint32_t h = C->in_head, t = C->in_tail;
            if (h - t > BT_IN_N) t = h;
            while (t != h) {
                struct bt_in_ev e; uint32_t off = BT_IN_OFF + (t % BT_IN_N) * 16u;
                const uint8_t *src = (const uint8_t *)(uintptr_t)g_sh.frames[off >> 12] + (off & 0xFFF);
                for (uint32_t k = 0; k < 16; k++) ((uint8_t *)&e)[k] = src[k];
                entrada(&e); t++; algo = 1;
            }
            BBAR(); C->in_tail = t;
            if (ob_toma(C)) algo = 1;                                   /* SOMA_1064_OBS_BLUETOOTH */
            repite();
            if (C->vinc_seq != g_vinc_seq) { g_vinc_seq = C->vinc_seq; vinc_toma(); }
            au_mira();                                                  /* SOMA_608_BLUETOOTH_AUDIO */
            if (C->clave_seq != g_clave_seq) {                          /* SOMA_591: el codigo que hay que teclear en el dispositivo */
                g_clave_seq = C->clave_seq;
                uint32_t k = C->clave;
                if (k && k < 1000000u) {
                    char m[96]; uint32_t q = 0; m[0] = 0;
                    put(m, sizeof m, &q, "Bluetooth: escribe ");
                    char d[7]; for (int i = 5; i >= 0; i--) { d[i] = (char)('0' + k % 10); k /= 10; } d[6] = 0;
                    put(m, sizeof m, &q, d); put(m, sizeof m, &q, " en el teclado y pulsa Intro");
                    kprint(m); kprint("\n"); clip_toast_ms(m, 30000);
                }
            }
        }
        for (int k = 0; k < 16; k++) {
            uint8_t t; int n = toma_tx(&t, b, sizeof b);
            if (n == 0) break;
            if (n > 0) (void)bt_usb_envia(t, b, (uint32_t)n);
            algo = 1;
        }
        uint64_t ms = timer_get_uptime_ms();
        if (algo) ultimo = ms;
        /* SOMA_597_BLUETOOTH_AJUSTES: con trafico se duerme 1 ms (antes thread_yield sin parar: buscando, con anuncios llegando
         * todo el rato, este hilo no soltaba el procesador y el escritorio iba a saltos); en reposo, 50 veces por segundo */
        thread_sleep(ms - ultimo < 1000 ? 1 : 20);
    }
    g_hilo = 0;
    thread_exit();
}

/* ---------------------------------------------------------------- encender, apagar, buscar */
static void termina(void)
{
    au_salida(0);                                                   /* SOMA_608: el sonido vuelve a los altavoces antes de soltar la region */
    g_parar = 1;
    while (g_hilo) thread_sleep(5);
    if (g_idx >= 0) sbx_termina(&g_c, g_idx, &g_sh);
    g_idx = -1; g_ctl = 0;
}
static int orden(uint32_t cmd, uint32_t arg, uint32_t ms)
{
    struct bt_ctl *C = g_ctl;
    if (!C || g_idx < 0) return -1;
    C->arg = arg; C->cmd = cmd; BBAR();
    uint32_t s = C->seq + 1; C->seq = s;
    usermode_avisa(g_idx);
    uint64_t t0 = timer_get_uptime_ms();
    while (C->hecho != s) {
        if (!usermode_proc_alive(g_idx) || timer_get_uptime_ms() - t0 > ms) return -1;
        thread_sleep(20);
        BBAR();
    }
    return 0;
}
static int g_ob_puesto = -1; static uint32_t g_ob_gen;               /* SOMA_1064_OBS_BLUETOOTH: lo que ya sabe este proceso */
static uint32_t g_arranques;
void bt_obs_mantiene(void)
{
    int q = g_ob_quiere;
    if (!bt_encendido() || (g_ob_gen == g_arranques && g_ob_puesto == q) || (g_ob_gen != g_arranques && !q)) return;
    if (__atomic_exchange_n(&g_ocupado, 1, __ATOMIC_ACQUIRE)) return;    /* buscando o emparejando: otra vez sera */
    if (bt_encendido() && orden(BT_C_OBSERVA, (uint32_t)q, 6000) == 0) { g_ob_puesto = q; g_ob_gen = g_arranques; }
    __atomic_store_n(&g_ocupado, 0, __ATOMIC_RELEASE);
}
int bt_obs_pregunta(const uint8_t addr[6], int aleatoria, struct obs_bt_resp *r)
{
    uint8_t *z = (uint8_t *)r; for (uint32_t i = 0; i < sizeof *r; i++) z[i] = 0;
    r->porque = "";
    if (!bt_encendido()) { r->porque = "el Bluetooth est\303\241 apagado"; return -1; }
    if (__atomic_exchange_n(&g_ocupado, 1, __ATOMIC_ACQUIRE)) { r->porque = "el Bluetooth est\303\241 ocupado"; return -1; }
    struct bt_ctl *C = g_ctl; int res = -1;
    for (int k = 0; k < 6; k++) C->ob_q_addr[k] = addr[5 - k];
    C->ob_q_tipo = aleatoria != 0; C->ob_q_res = -1;
    if (orden(BT_C_PREGUNTA, 0, 25000) == 0) {
        res = C->ob_q_res;
        for (uint32_t i = 0; i < sizeof r->nombre; i++) r->nombre[i] = C->ob_q_nombre[i];
        for (uint32_t i = 0; i < sizeof r->fab; i++) { r->fab[i] = C->ob_q_fab[i]; r->modelo[i] = C->ob_q_modelo[i]; }
        bt_limpia_nombre(r->nombre, sizeof r->nombre); bt_limpia_nombre(r->fab, sizeof r->fab); bt_limpia_nombre(r->modelo, sizeof r->modelo);
    }
    r->porque = res == 0 ? "" : res == -3 ? "no contesta o no admite conexiones" : res == -4 ? "ya es uno de tus vinculados" : res == -5 ? "no dice nada de s\303\255 mismo" : "no se pudo conectar";
    g_ob_puesto = -1;                                                   /* la exploracion se paro: que bt_obs_mantiene la reponga */
    __atomic_store_n(&g_ocupado, 0, __ATOMIC_RELEASE);
    return res;
}
int bt_encendido(void) { return g_idx >= 0 && g_hilo && g_ctl && g_ctl->estado >= BT_E_LISTO && usermode_proc_alive(g_idx); }

int bt_enciende(char *err, uint32_t cap)
{
    if (__atomic_exchange_n(&g_ocupado, 1, __ATOMIC_ACQUIRE)) { cpy(err, "ya se esta encendiendo o buscando", cap); return -1; }
    int r = -1;
    uint16_t vid = 0, pid = 0;
    if (bt_encendido()) { r = 0; goto fin; }
    termina();
    if (!bt_usb_presente(&vid, &pid)) { cpy(err, bt_usb_porque(), cap); goto fin; }
    uint32_t fl = 0, dl = 0; const uint8_t *fw = 0, *dd = 0;
    uint8_t *fwc = 0;
    if (vid == 0x8087) {
        fw = modulo("ibt-12-16.sfi", &fl); dd = modulo("ibt-12-16.ddc", &dl);
#ifdef __x86_64__
        if (!fw) {                                                  /* pruebas en QEMU: el firmware por fw_cfg */
            uint32_t n = fwcfg_open("opt/soma/ibt-12-16.sfi");
            if (n && n <= BT_FW_MAX && (fwc = (uint8_t *)kmalloc(n + 64))) {
                fwcfg_read_seq(fwc, n); fw = fwc; fl = n;
                uint32_t m = fwcfg_open("opt/soma/ibt-12-16.ddc");
                if (m && m <= 64) { fwcfg_read_seq(fwc + n, m); dd = fwc + n; dl = m; }
            }
        }
#endif
    }
    if (vid == 0x8087) {
        int fr = intel_firmware(fw, fl, dd, dl, err, cap);
        if (fwc) kfree(fwc);
        fwc = 0;
        if (fr) { kprint("BT: "); kprint(err); kprint("\n"); goto fin; }
    }
    fl = dl = 0;                                                    /* el proceso ya no lo necesita */
    uint32_t len = (uint32_t)sizeof(struct bt_req) + fl + dl;
    uint8_t *buf = (uint8_t *)kmalloc(len);
    if (!buf) { if (fwc) kfree(fwc); cpy(err, "sin memoria", cap); goto fin; }
    struct bt_req *q = (struct bt_req *)buf;
    for (uint32_t i = 0; i < sizeof *q; i++) buf[i] = 0;
    q->fw_len = fl; q->ddc_len = dl; q->vid = vid; q->pid = pid; q->flags = 0;
    rng_bytes(q->semilla, sizeof q->semilla);                       /* SOMA_590 */
    vinc_carga();
    q->nvinc = g_nvinc;
    for (uint32_t i = 0; i < g_nvinc; i++) q->vinc[i] = g_vinc[i];
    for (uint32_t i = 0; i < fl; i++) buf[sizeof *q + i] = fw[i];
    for (uint32_t i = 0; i < dl; i++) buf[sizeof *q + fl + i] = dd[i];
    if (fwc) kfree(fwc);
    sbx_prepare(&g_c, 0, buf, len, BT_HEAP);
    g_gen = bt_usb_generacion();
    g_idx = sbx_lanza_ex(&g_c, "bluetooth", _binary_btsvc_elf_start, (size_t)(_binary_btsvc_elf_end - _binary_btsvc_elf_start),
                         0x7FFFFFFFu, (1u << SYS_SLEEP) | (1u << SYS_UPTIME_MS), &g_sh, BT_SH_VA, BT_SH_PAGES, SBX_L_AVISO);
    for (uint32_t i = 0; i < len; i++) ((volatile uint8_t *)buf)[i] = 0;   /* llevaba las claves */
    kfree(buf);
    if (g_idx < 0) { g_idx = -1; cpy(err, "no se pudo arrancar el proceso del Bluetooth", cap); goto fin; }
    g_ctl = (struct bt_ctl *)(uintptr_t)g_sh.frames[0];
    g_vinc_seq = 0; g_rep_u = 0; g_clave_seq = 0; g_arranques++;
    for (uint32_t i = 0; i < BT_MAX_VINC; i++) for (int k = 0; k < 8; k++) g_prev[i][k] = 0;
    g_parar = 0; g_hilo = 1; g_err[0] = 0;
    if (!thread_create("bt", hilo, 0)) { g_hilo = 0; termina(); cpy(err, "sin hilo", cap); goto fin; }
    uint64_t t0 = timer_get_uptime_ms();
    while (timer_get_uptime_ms() - t0 < 60000) {                     /* firmware y puesta en marcha: unos segundos */
        BBAR();
        int e = g_ctl->estado;
        if (e >= BT_E_LISTO || e < 0 || !g_hilo) break;
        thread_sleep(50);
    }
    if (g_ctl && g_ctl->magic == BT_MAGIC && g_ctl->estado >= BT_E_LISTO) { r = 0; kprint("BT: encendido\n"); }
    else {
        char t[sizeof g_ctl->err]; t[0] = 0;
        if (g_ctl) { for (uint32_t i = 0; i < sizeof t; i++) t[i] = g_ctl->err[i]; t[sizeof t - 1] = 0; bt_limpia_nombre(t, sizeof t); }
        cpy(err, t[0] ? t : g_err[0] ? g_err : "el adaptador no se puso en marcha", cap);
        kprint("BT: no se pudo encender: "); kprint(err); kprint("\n");
        termina();
    }
fin:
    __atomic_store_n(&g_ocupado, 0, __ATOMIC_RELEASE);
    return r;
}
void bt_apaga(void)
{
    while (__atomic_exchange_n(&g_ocupado, 1, __ATOMIC_ACQUIRE)) thread_sleep(10);
    if (g_ctl && g_idx >= 0 && usermode_proc_alive(g_idx)) (void)orden(BT_C_FIN, 0, 3000);
    termina();
    __atomic_store_n(&g_ocupado, 0, __ATOMIC_RELEASE);
}
int bt_busca(uint32_t seg, char *err, uint32_t cap)
{
    if (!bt_encendido()) { cpy(err, "el Bluetooth esta apagado (bluetooth enciende)", cap); return -1; }
    if (__atomic_exchange_n(&g_ocupado, 1, __ATOMIC_ACQUIRE)) { cpy(err, "ya se esta buscando", cap); return -1; }
    int r = orden(BT_C_BUSCA, seg, (seg + 5u * BT_MAX_DISP + 30u) * 1000u);
    if (r == 0) {
        uint32_t n = g_ctl->ndisp; if (n > BT_MAX_DISP) n = BT_MAX_DISP;
        g_nlista = 0;
        for (uint32_t i = 0; i < n; i++) {
            struct bt_disp d = g_ctl->disp[i];
            if (d.le > 2) d.le = 1;                                     /* el indice sigue siendo el del proceso (para emparejar) */
            bt_limpia_nombre(d.nombre, sizeof d.nombre);
            g_lista[g_nlista++] = d;
        }
    } else cpy(err, "la busqueda no termino", cap);
    __atomic_store_n(&g_ocupado, 0, __ATOMIC_RELEASE);
    return r;
}
uint32_t bt_lista(const struct bt_disp **l) { *l = g_lista; return g_nlista; }
/* SOMA_1631_INFORME: los nombres de aparatos que SOMA conoce (vinculados y de la ultima busqueda), para taparlos en el informe */
int bt_nombre(int i, char *out, uint32_t cap)
{
    if (i < 0 || !cap) return 0;
    const char *n = 0; uint32_t k = (uint32_t)i;
    if (k < g_nvinc) n = g_vinc[k].nombre; else if (k - g_nvinc < g_nlista) n = g_lista[k - g_nvinc].nombre; else return 0;
    uint32_t j = 0; while (j + 1 < cap && j < 63 && n[j]) { out[j] = n[j]; j++; }
    out[j] = 0;
    return 1;
}
/* SOMA_590: emparejar uno de la ultima busqueda (su indice en la lista del proceso, que es la misma) y olvidar un vinculado */
static int orden_res(uint32_t cmd, uint32_t arg, uint32_t ms, char *err, uint32_t cap)
{
    if (!bt_encendido()) { cpy(err, "el Bluetooth esta apagado (bluetooth enciende)", cap); return -1; }
    if (__atomic_exchange_n(&g_ocupado, 1, __ATOMIC_ACQUIRE)) { cpy(err, "el Bluetooth esta ocupado", cap); return -1; }
    int r = orden(cmd, arg, ms);
    if (r == 0) r = g_ctl->resultado;
    if (r) {
        char t[sizeof g_ctl->err]; for (uint32_t i = 0; i < sizeof t; i++) t[i] = g_ctl->err[i]; t[sizeof t - 1] = 0; bt_limpia_nombre(t, sizeof t);
        cpy(err, t[0] ? t : "no termino", cap);
    }
    if (g_ctl->vinc_seq != g_vinc_seq) { g_vinc_seq = g_ctl->vinc_seq; vinc_toma(); }
    __atomic_store_n(&g_ocupado, 0, __ATOMIC_RELEASE);
    return r ? -1 : 0;
}
int bt_empareja(uint32_t i, char *err, uint32_t cap) { if (i >= g_nlista) { cpy(err, "no esta en la ultima busqueda", cap); return -1; } return orden_res(BT_C_EMPAREJA, i, 60000, err, cap); }
int bt_conecta(uint32_t i, char *err, uint32_t cap)                 /* SOMA_608: unos auriculares ya vinculados */
{
    if (!bt_encendido()) { cpy(err, "el Bluetooth esta apagado", cap); return -1; }
    if (i >= g_nvinc) { cpy(err, "no esta vinculado", cap); return -1; }
    return orden_res(BT_C_CONECTA, i, 40000, err, cap);
}
int bt_olvida(uint32_t i, char *err, uint32_t cap)
{
    if (bt_encendido()) return orden_res(BT_C_OLVIDA, i, 10000, err, cap);
    vinc_carga();                                                   /* apagado: se quita del archivo */
    if (i >= g_nvinc) { cpy(err, "no esta vinculado", cap); return -1; }
    for (uint32_t k = i; k + 1 < g_nvinc; k++) g_vinc[k] = g_vinc[k + 1];
    g_nvinc--; vinc_guarda();
    return 0;
}

/* ---------------------------------------------------------------- que es cada cosa */
const char *bt_tipo_de(const struct bt_disp *d)
{
    uint32_t c = d->clase;
    if (!d->le) {
        if (!c) return "";
        switch ((c >> 8) & 0x1F) {
        case 1: return "ordenador";
        case 2: return "telefono";
        case 3: return "punto de red";
        case 4: { uint32_t m = (c >> 2) & 0x3F; return m == 1 || m == 2 || m == 6 ? "auriculares" : m == 5 ? "altavoz" : "audio"; }
        case 5: return (c & 0xC0) == 0x40 ? "teclado" : (c & 0xC0) == 0x80 ? "raton" : (c & 0xC0) == 0xC0 ? "teclado y raton" : ((c >> 2) & 0xF) == 2 ? "mando" : "periferico";
        case 6: return "impresora o camara";
        case 7: return "reloj o pulsera";
        case 8: return "juguete";
        case 9: return "salud";
        default: return "";
        }
    }
    switch (c >> 6) {
    case 1: return "telefono";
    case 2: return "ordenador";
    case 3: return "reloj";
    case 15: return (c & 0x3F) == 1 ? "teclado" : (c & 0x3F) == 2 ? "raton" : (c & 0x3F) == 3 || (c & 0x3F) == 4 ? "mando" : "periferico";
    case 33: case 37: return "auriculares";
    default: return "";
    }
}

/* ---------------------------------------------------------------- orden "bluetooth" */
static void dir(char *o, uint32_t cap, uint32_t *p, const uint8_t a[6]) { for (int i = 5; i >= 0; i--) { hex2(o, cap, p, a[i]); if (i) put(o, cap, p, ":"); } }
static void guarda(int si) { (void)vfs_write("/etc/bluetooth.conf", si ? "encendido=si\n" : "encendido=no\n", 13); }
int bt_cmd(const char *a, char *o, uint32_t cap)
{
    uint32_t p = 0; if (cap) o[0] = 0;
    while (a && *a == ' ') a++;
    if (!a) a = "";
    char err[128]; err[0] = 0;
    if (empieza(a, "enciende")) {
        if (bt_enciende(err, sizeof err) != 0) { put(o, cap, &p, "bluetooth: no se pudo encender: "); put(o, cap, &p, err); put(o, cap, &p, "\n  (bluetooth diag: el detalle de lo que paso en el USB)\n"); return 1; }
        guarda(1); a = "";
    } else if (empieza(a, "apaga")) {
        bt_apaga(); guarda(0);
        put(o, cap, &p, "bluetooth: apagado\n"); return 1;
    } else if (empieza(a, "buscar") || empieza(a, "busca")) {
        a += empieza(a, "buscar") ? 6 : 5; while (*a == ' ') a++;
        uint32_t seg = 0; while (*a >= '0' && *a <= '9') seg = seg * 10 + (uint32_t)(*a++ - '0');
        if (!seg) seg = 8;
        if (bt_busca(seg, err, sizeof err) != 0) { put(o, cap, &p, "bluetooth: "); put(o, cap, &p, err); put(o, cap, &p, "\n"); return 1; }
        const struct bt_disp *l; uint32_t n = bt_lista(&l);
        put(o, cap, &p, n ? "dispositivos cerca: " : "no se ha encontrado ningun dispositivo\n");
        if (n) { putn(o, cap, &p, n); put(o, cap, &p, "\n"); }
        for (uint32_t i = 0; i < n; i++) {
            put(o, cap, &p, "  "); dir(o, cap, &p, l[i].addr); put(o, cap, &p, l[i].le ? "  LE      " : "  clasico ");
            put(o, cap, &p, l[i].nombre[0] ? l[i].nombre : "(sin nombre)");
            const char *t = bt_tipo_de(&l[i]); if (t[0]) { put(o, cap, &p, "  ["); put(o, cap, &p, t); put(o, cap, &p, "]"); }
            if (l[i].rssi != 127) { put(o, cap, &p, "  "); putn(o, cap, &p, l[i].rssi); put(o, cap, &p, " dBm"); }
            put(o, cap, &p, "\n");
        }
        return 1;
    } else if (empieza(a, "pregunta")) {                              /* SOMA_1067_OBS_PREGUNTA: bluetooth pregunta AA:BB:CC:DD:EE:FF [aleatoria] */
        a += 8; while (*a == ' ') a++;
        uint8_t ad[6]; int ok = 1;
        for (int k = 0; k < 6 && ok; k++) {
            int v = 0; for (int j = 0; j < 2; j++) { char c = *a; int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; if (d < 0) { ok = 0; break; } v = v * 16 + d; a++; }
            ad[k] = (uint8_t)v; if (ok && k < 5) { if (*a == ':') a++; else ok = 0; }
        }
        if (!ok) { put(o, cap, &p, "uso: bluetooth pregunta AA:BB:CC:DD:EE:FF [aleatoria]   (conecta un momento con ese aparato: solo con los tuyos)\n"); return 1; }
        while (*a == ' ') a++;
        struct obs_bt_resp r; int res = bt_obs_pregunta(ad, empieza(a, "aleatoria"), &r);
        if (res) { put(o, cap, &p, "bluetooth: "); put(o, cap, &p, r.porque); put(o, cap, &p, "\n"); return 1; }
        put(o, cap, &p, "nombre: "); put(o, cap, &p, r.nombre[0] ? r.nombre : "(no lo dice)"); put(o, cap, &p, "\nfabricante: "); put(o, cap, &p, r.fab[0] ? r.fab : "(no lo dice)");
        put(o, cap, &p, "\nmodelo: "); put(o, cap, &p, r.modelo[0] ? r.modelo : "(no lo dice)"); put(o, cap, &p, "\n");
        return 1;
    } else if (empieza(a, "observa")) {                               /* SOMA_1064_OBS_BLUETOOTH: probar la fuente del Observatorio */
        a += 7; while (*a == ' ') a++;
        uint32_t seg = 0; while (*a >= '0' && *a <= '9' && seg < 1000) seg = seg * 10 + (uint32_t)(*a++ - '0');
        if (seg < 3) seg = 10;
        if (seg > 120) seg = 120;
        while (*a == ' ') a++;
        int nombres = empieza(a, "nombres");                          /* SOMA_1066_OBS_NOMBRES: "bluetooth observa 10 nombres" */
        if (!bt_encendido()) { put(o, cap, &p, "bluetooth: apagado (bluetooth enciende)\n"); return 1; }
        if (g_ob_quiere) { put(o, cap, &p, "bluetooth: el Observatorio ya esta escuchando\n"); return 1; }
        static struct { struct obs_bt_ev e; uint32_t n; uint8_t hay_m; struct obs_bmeta m; } v[40]; uint32_t nv = 0;
        bt_obs_pon(nombres ? 2 : 1); bt_obs_mantiene();
        uint64_t t0 = timer_get_uptime_ms(); struct obs_bt_ev e;
        while (timer_get_uptime_ms() - t0 < seg * 1000u) {
            while (bt_obs_lee(&e)) {
                uint32_t k = 0; for (; k < nv; k++) { int ig = 1; for (int i = 0; i < 6; i++) if (v[k].e.addr[i] != e.addr[i]) ig = 0; if (ig) break; }
                if (k == nv) { if (nv >= 40 || e.con_meta) continue; nv++; v[k].n = 0; v[k].hay_m = 0; }
                if (e.con_meta) { v[k].m = e.m; v[k].hay_m = 1; continue; }   /* SOMA_1068_OBS_METADATOS */
                v[k].e = e; v[k].n++;
            }
            thread_sleep(50); bt_obs_mantiene();
        }
        struct obs_bt_estado es; bt_obs_estado(&es); bt_obs_pon(0); bt_obs_mantiene();
        put(o, cap, &p, nombres ? "escucha preguntando nombres: " : "escucha pasiva: "); putn(o, cap, &p, nv); put(o, cap, &p, " emisores, "); putn(o, cap, &p, es.anuncios); put(o, cap, &p, es.escucha ? " anuncios\n" : " anuncios (la exploracion no llego a empezar)\n");
        for (uint32_t k = 0; k < nv; k++) {
            put(o, cap, &p, "  "); for (int i = 0; i < 6; i++) { hex2(o, cap, &p, v[k].e.addr[i]); if (i < 5) put(o, cap, &p, ":"); }
            put(o, cap, &p, v[k].e.aleatoria ? " aleatoria " : " fija      "); putn(o, cap, &p, v[k].e.rssi); put(o, cap, &p, " dBm  medidas "); putn(o, cap, &p, v[k].n);
            put(o, cap, &p, "  "); put(o, cap, &p, v[k].e.nombre[0] ? v[k].e.nombre : "(sin nombre)"); if (v[k].e.marcas & BT_OB_BALIZA) put(o, cap, &p, " [baliza]"); put(o, cap, &p, "\n");
            if (v[k].hay_m) {                                           /* SOMA_1068_OBS_METADATOS: lo que dice de si mismo */
                const struct obs_bmeta *m = &v[k].m; char t[120]; int algo = 0;
                put(o, cap, &p, "      ");
                if (m->cat) { put(o, cap, &p, obs_cat_nombre(m->cat)); algo = 1; }
                if (obs_bmeta_sensores(m, t, sizeof t)) { put(o, cap, &p, algo ? "; " : ""); put(o, cap, &p, t); algo = 1; }
                obs_bmeta_servicios(m, t, sizeof t); if (t[0]) { put(o, cap, &p, algo ? "; " : ""); put(o, cap, &p, t); algo = 1; }
                for (uint32_t j = 0; j < m->n_serv; j++) if (!obs_serv_nombre(m->serv[j])[0]) { put(o, cap, &p, algo ? "; servicio " : "servicio "); hex2(o, cap, &p, (uint8_t)(m->serv[j] >> 8)); hex2(o, cap, &p, (uint8_t)m->serv[j]); algo = 1; }
                if (m->fastpair) { put(o, cap, &p, algo ? "; modelo Fast Pair " : "modelo Fast Pair "); hex2(o, cap, &p, (uint8_t)(m->fastpair >> 16)); hex2(o, cap, &p, (uint8_t)(m->fastpair >> 8)); hex2(o, cap, &p, (uint8_t)m->fastpair); algo = 1; }
                if (m->baliza == OBS_B_URL) { put(o, cap, &p, algo ? "; " : ""); put(o, cap, &p, m->url); algo = 1; }
                if (m->baliza == OBS_B_IBEACON) { put(o, cap, &p, algo ? "; iBeacon " : "iBeacon "); putn(o, cap, &p, m->ib_mayor); put(o, cap, &p, "/"); putn(o, cap, &p, m->ib_menor); algo = 1; }
                if (m->banderas != 0xFF) { put(o, cap, &p, algo ? "; " : ""); put(o, cap, &p, m->banderas & 4 ? "solo LE" : "LE y clasico"); algo = 1; }
                if (m->ritmo_ms) { put(o, cap, &p, algo ? "; cada " : "cada "); putn(o, cap, &p, m->ritmo_ms); put(o, cap, &p, " ms"); }
                put(o, cap, &p, "\n");
            }
        }
        return 1;
    } else if (empieza(a, "audio")) {                                 /* SOMA_608_BLUETOOTH_AUDIO */
        struct bt_ctl *C = g_ctl;
        if (!bt_encendido() || !C) { put(o, cap, &p, "bluetooth: apagado\n"); return 1; }
        int32_t e = C->a2dp;
        put(o, cap, &p, "audio: "); put(o, cap, &p, e == BT_A_SONANDO ? "sonando" : e == BT_A_LISTO ? "listo (en pausa)" : e == BT_A_CONECTANDO ? "conectando" : "sin auriculares");
        if (e >= BT_A_LISTO) {
            put(o, cap, &p, "\nauriculares: "); put(o, cap, &p, g_au_nombre);
            put(o, cap, &p, "\nSBC: "); putn(o, cap, &p, C->a2dp_frec); put(o, cap, &p, " Hz, estereo conjunto, bitpool "); putn(o, cap, &p, C->a2dp_bitpool);
            put(o, cap, &p, ", MTU "); putn(o, cap, &p, C->a2dp_mtu);
        }
        put(o, cap, &p, "\nsalida del sistema: "); put(o, cap, &p, audio_sys_salida_nombre()[0] ? "Bluetooth" : "altavoces");
        put(o, cap, &p, "\npaquetes "); putn(o, cap, &p, C->a2dp_paquetes); put(o, cap, &p, ", tramas SBC "); putn(o, cap, &p, C->a2dp_tramas);
        put(o, cap, &p, ", perdido (bytes) "); putn(o, cap, &p, (int64_t)(g_au_perdidos + C->a2dp_perdidas)); put(o, cap, &p, "\n");
        return 1;
    } else if (empieza(a, "conecta")) {                               /* SOMA_608: auriculares vinculados */
        a += 7; while (*a == ' ') a++;
        uint32_t num = 0; while (*a >= '0' && *a <= '9') num = num * 10 + (uint32_t)(*a++ - '0');
        if (!num) { put(o, cap, &p, "uso: bluetooth conecta <numero de vinculado>\n"); return 1; }
        if (bt_conecta(num - 1, err, sizeof err)) { put(o, cap, &p, "bluetooth: no se pudo conectar: "); put(o, cap, &p, err); put(o, cap, &p, "\n"); return 1; }
        put(o, cap, &p, "bluetooth: conectado\n"); a = "";
    } else if (empieza(a, "empareja") || empieza(a, "olvida")) {     /* SOMA_590: por numero de la lista o por direccion */
        int emp = empieza(a, "empareja"); a += emp ? 8 : 6; while (*a == ' ') a++;
        uint8_t ad[6]; int por_dir = 0; uint32_t num = 0;
        if (sl(a) >= 17 && a[2] == ':') { por_dir = 1; for (int i = 0; i < 6; i++) { int x = hexv(a[3 * i]), y = hexv(a[3 * i + 1]); if (x < 0 || y < 0) por_dir = -1; ad[5 - i] = (uint8_t)(x << 4 | y); } }
        else while (*a >= '0' && *a <= '9') num = num * 10 + (uint32_t)(*a++ - '0');
        if (por_dir < 0 || (!por_dir && !num)) { put(o, cap, &p, emp ? "uso: bluetooth empareja <numero de la busqueda o direccion AA:BB:CC:DD:EE:FF>\n" : "uso: bluetooth olvida <numero o direccion>\n"); return 1; }
        if (!emp && !bt_encendido()) vinc_carga();
        int idx = -1;
        if (emp) { if (por_dir) { for (uint32_t i = 0; i < g_nlista; i++) { int ig = 1; for (int k = 0; k < 6; k++) if (g_lista[i].addr[k] != ad[k]) ig = 0; if (ig) idx = (int)i; } } else idx = (int)num - 1; }
        else { if (por_dir) { for (uint32_t i = 0; i < g_nvinc; i++) { int ig = 1; for (int k = 0; k < 6; k++) if (g_vinc[i].addr[k] != ad[k]) ig = 0; if (ig) idx = (int)i; } } else idx = (int)num - 1; }
        if (idx < 0) { put(o, cap, &p, emp ? "bluetooth: no esta en la ultima busqueda (bluetooth buscar)\n" : "bluetooth: no esta vinculado\n"); return 1; }
        int r = emp ? bt_empareja((uint32_t)idx, err, sizeof err) : bt_olvida((uint32_t)idx, err, sizeof err);
        if (r) { put(o, cap, &p, emp ? "bluetooth: no se pudo emparejar: " : "bluetooth: no se pudo olvidar: "); put(o, cap, &p, err); put(o, cap, &p, "\n"); return 1; }
        put(o, cap, &p, emp ? "bluetooth: emparejado y conectado\n" : "bluetooth: olvidado\n");
        a = "";
    } else if (empieza(a, "diag")) {                                  /* SOMA_593: para cuando algo falla */
        static char t[1600];
        put(o, cap, &p, g_diag[0] ? g_diag : "(aun no se ha intentado cargar el firmware)\n");
        bt_usb_diag(t, sizeof t); put(o, cap, &p, t); put(o, cap, &p, "\n");
        return 1;
    } else if (*a && !empieza(a, "estado")) {
        put(o, cap, &p, "uso: bluetooth [estado] | enciende | apaga | buscar [segundos] | empareja <n o direccion> | olvida <n o direccion> | conecta <n> | audio | diag\n");
        return 1;
    }
    uint16_t vid, pid;
    if (!bt_usb_presente(&vid, &pid)) { put(o, cap, &p, "bluetooth: "); put(o, cap, &p, bt_usb_porque()); put(o, cap, &p, "\n"); return 1; }
    put(o, cap, &p, "adaptador USB "); hex2(o, cap, &p, (uint8_t)(vid >> 8)); hex2(o, cap, &p, (uint8_t)vid); put(o, cap, &p, ":");
    hex2(o, cap, &p, (uint8_t)(pid >> 8)); hex2(o, cap, &p, (uint8_t)pid); put(o, cap, &p, vid == 0x8087 ? " (Intel)\n" : "\n");
    if (!bt_encendido()) {
        put(o, cap, &p, "estado: apagado");
        if (g_ctl && g_ctl->paso[0]) { char t[sizeof g_ctl->paso]; for (uint32_t i = 0; i < sizeof t; i++) t[i] = g_ctl->paso[i]; bt_limpia_nombre(t, sizeof t); put(o, cap, &p, " (ultimo paso: "); put(o, cap, &p, t); put(o, cap, &p, ")"); }
        put(o, cap, &p, "\n"); return 1;
    }
    struct bt_ctl *C = g_ctl;
    put(o, cap, &p, "estado: encendido\ndireccion: "); dir(o, cap, &p, C->bdaddr);
    put(o, cap, &p, "\nversion HCI "); putn(o, cap, &p, C->hci_ver); put(o, cap, &p, ", LMP "); putn(o, cap, &p, C->lmp_ver); put(o, cap, &p, ", fabricante "); putn(o, cap, &p, C->fabricante);
    if (vid == 0x8087) { put(o, cap, &p, "\nfirmware Intel: variante "); hex2(o, cap, &p, C->fw_variant); put(o, cap, &p, C->fw_variant == 0x23 ? " (operativo)" : ""); }
    uint32_t tx, rx, er, st; bt_usb_cuentas(&tx, &rx, &er, &st);
    if (g_nvinc) {                                                  /* SOMA_590 */
        put(o, cap, &p, "\nvinculados: "); putn(o, cap, &p, g_nvinc);
        for (uint32_t i = 0; i < g_nvinc && i < BT_MAX_VINC; i++) {
            put(o, cap, &p, "\n  "); putn(o, cap, &p, i + 1); put(o, cap, &p, ". "); dir(o, cap, &p, g_vinc[i].addr); put(o, cap, &p, "  ");
            put(o, cap, &p, g_vinc[i].nombre[0] ? g_vinc[i].nombre : "(sin nombre)");
            put(o, cap, &p, g_vinc[i].hid == 1 ? "  [teclado]" : g_vinc[i].hid == 2 ? "  [raton]" : g_vinc[i].hid == 3 ? "  [teclado y raton]" : g_vinc[i].hid == BT_HID_AUDIO ? "  [auriculares]" : "");
            uint8_t cn = C->conectado[i]; put(o, cap, &p, cn == 2 ? "  conectado" : cn == 1 ? "  conectando" : "  no conectado");
            put(o, cap, &p, ", informes "); putn(o, cap, &p, C->informes[i]);
        }
        put(o, cap, &p, "\nentrada: "); putn(o, cap, &p, g_ev_raton); put(o, cap, &p, " movimientos de raton, "); putn(o, cap, &p, g_ev_teclas); put(o, cap, &p, " codigos de teclado");
    }
    put(o, cap, &p, "\npaquetes: enviados "); putn(o, cap, &p, tx); put(o, cap, &p, ", recibidos "); putn(o, cap, &p, rx); put(o, cap, &p, ", errores "); putn(o, cap, &p, er);
    put(o, cap, &p, "\n");
    return 1;
}

/* al arrancar: si se dejo encendido, se enciende (en su hilo, cuando el USB ya esta) */
static void arranque(void *arg)
{
    (void)arg;
    thread_sleep(8000);
    char b[32]; int n = vfs_read("/etc/bluetooth.conf", b, sizeof b - 1);
    if (n > 0) { b[n] = 0; if (empieza(b, "encendido=si") || (n >= 12 && b[10] == 's' && b[11] == 'i' && b[0] == 'e')) { char e[128]; (void)bt_enciende(e, sizeof e); } }
    thread_exit();
}
void bt_inicia(void) { thread_create("btini", arranque, 0); }

/* ================================================================ SOMA_597_BLUETOOTH_AJUSTES: para la pagina Bluetooth de Ajustes
 * Las operaciones largas (encender: firmware; buscar: segundos; emparejar: hasta un minuto) van en un hilo propio ("btjob"): ni el
 * escritorio ni el terminal se quedan esperando. La pagina lee el estado con bt_ui (una copia, con los nombres ya limpios). */
static volatile int g_job, g_job_op; static volatile uint32_t g_job_arg, g_firma;
static char g_job_msg[160]; static int g_job_ok;
static void job_fin(int ok, const char *m) { cpy(g_job_msg, m, sizeof g_job_msg); g_job_ok = ok; g_firma++; }
static void job(void *a)
{
    (void)a;
    char err[128]; err[0] = 0; int r;
    switch (g_job_op) {
    case BT_UI_ENCIENDE: r = bt_enciende(err, sizeof err); if (!r) guarda(1); job_fin(!r, r ? err : "Bluetooth encendido"); break;
    case BT_UI_APAGA:    bt_apaga(); guarda(0); job_fin(1, "Bluetooth apagado"); break;
    case BT_UI_BUSCA:    r = bt_busca(g_job_arg ? g_job_arg : 10, err, sizeof err); job_fin(!r, r ? err : ""); break;
    case BT_UI_EMPAREJA: r = bt_empareja(g_job_arg, err, sizeof err); job_fin(!r, r ? err : "Emparejado y conectado"); break;
    case BT_UI_OLVIDA:   r = bt_olvida(g_job_arg, err, sizeof err); job_fin(!r, r ? err : "Dispositivo olvidado"); break;
    case BT_UI_CONECTA:  r = bt_conecta(g_job_arg, err, sizeof err); job_fin(!r, r ? err : "Auriculares conectados"); break;   /* SOMA_608 */
    default: break;
    }
    g_firma++;
    __atomic_store_n(&g_job, 0, __ATOMIC_RELEASE);
    thread_exit();
}
int bt_ui_pide(int op, uint32_t arg)
{
    if (__atomic_exchange_n(&g_job, 1, __ATOMIC_ACQUIRE)) return -1;
    g_job_op = op; g_job_arg = arg; g_job_msg[0] = 0; g_firma++;
    if (!thread_create("btjob", job, 0)) { __atomic_store_n(&g_job, 0, __ATOMIC_RELEASE); return -1; }
    return 0;
}
void bt_ui(struct bt_ui_estado *u)
{
    uint8_t *z = (uint8_t *)u; for (uint32_t i = 0; i < sizeof *u; i++) z[i] = 0;
    uint16_t vid = 0, pid = 0;
    u->presente = bt_usb_presente(&vid, &pid); u->vid = vid; u->pid = pid;
    if (!u->presente) cpy(u->porque, bt_usb_porque(), sizeof u->porque);
    u->encendido = bt_encendido();
    u->ocupado = g_job ? g_job_op : 0;
    if (!u->ocupado && g_ocupado)                                     /* algo pedido desde el terminal: que se vea igual */
        u->ocupado = !u->encendido ? BT_UI_ENCIENDE : (g_ctl && g_ctl->estado == BT_E_BUSCANDO) ? BT_UI_BUSCA : BT_UI_EMPAREJA;
    cpy(u->msg, g_job_msg, sizeof u->msg); u->msg_ok = g_job_ok;
    struct bt_ctl *C = g_ctl;
    if (u->encendido && C) {
        for (int i = 0; i < 6; i++) u->bdaddr[i] = C->bdaddr[i];
        u->buscando = C->estado == BT_E_BUSCANDO;
        u->clave = C->clave < 1000000u ? C->clave : 0;
        char t[sizeof C->paso]; for (uint32_t i = 0; i < sizeof t; i++) t[i] = C->paso[i];
        t[sizeof t - 1] = 0; bt_limpia_nombre(t, sizeof t); cpy(u->paso, t, sizeof u->paso);
    }
    if (!u->encendido && !g_nvinc) vinc_carga();                     /* apagado: lo que hay guardado */
    u->nvinc = g_nvinc > BT_MAX_VINC ? BT_MAX_VINC : g_nvinc;
    for (uint32_t i = 0; i < u->nvinc; i++) {
        cpy(u->vinc[i].nombre, g_vinc[i].nombre, sizeof u->vinc[i].nombre);
        for (int k = 0; k < 6; k++) u->vinc[i].addr[k] = g_vinc[i].addr[k];
        u->vinc[i].hid = g_vinc[i].hid;
        u->vinc[i].estado = (u->encendido && C) ? C->conectado[i] : 0;
        u->vinc[i].informes = (u->encendido && C) ? C->informes[i] : 0;
    }
    /* cercanos: durante la busqueda, lo que lleva el proceso (en vivo); si no, la ultima lista */
    if (u->buscando && C) {
        uint32_t n = C->ndisp; if (n > BT_MAX_DISP) n = BT_MAX_DISP;
        for (uint32_t i = 0; i < n; i++) { struct bt_disp d = C->disp[i]; if (d.le > 2) d.le = 1; bt_limpia_nombre(d.nombre, sizeof d.nombre); u->cerca[i] = d; }
        u->ncerca = n;
    } else {
        u->ncerca = g_nlista;
        for (uint32_t i = 0; i < g_nlista; i++) u->cerca[i] = g_lista[i];
    }
}
uint32_t bt_ui_firma(void)
{
    struct bt_ctl *C = g_ctl; uint32_t h = g_firma * 2654435761u + (uint32_t)g_ocupado * 3u + (uint32_t)g_job * 7u + (uint32_t)bt_encendido() * 13u + bt_usb_generacion() * 17u;
    if (C && bt_encendido()) {
        h = h * 31u + (uint32_t)C->estado + C->ndisp * 5u + C->vinc_seq * 11u + C->clave * 3u;
        for (uint32_t i = 0; i < BT_MAX_VINC; i++) h = h * 31u + C->conectado[i];
    }
    return h;
}
