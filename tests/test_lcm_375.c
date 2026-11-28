/* SOMA_375_ORBE_APPS: el orbe abre las aplicaciones nuevas (lcm_soma.inc: lcm_app_nueva). Mismo banco que el 286 (imitaciones de SOMA). */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include "lcm_ordenes.inc"

static char agent_last_response[4096];
static int delegation_depth = 0, modo_agente = 0;
volatile int console_muted = 0;
int shell_agent_mode(void) { return modo_agente; }
static char ejecutadas[16][512]; static int nej = 0;
static char pantalla[32768];
static void kprint(const char *s) { if (!console_muted) strncat(pantalla, s, sizeof pantalla - strlen(pantalla) - 1); }
static void fb_puts(char *out, uint32_t max, uint32_t *pos, const char *s) { while (*s && *pos + 1 < max) out[(*pos)++] = *s++; out[*pos < max ? *pos : max - 1] = 0; }
static void fb_put_dec(char *out, uint32_t max, uint32_t *pos, uint64_t v) { char b[24]; snprintf(b, sizeof b, "%llu", (unsigned long long)v); fb_puts(out, max, pos, b); }
static char mayordomo_lower(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }
static int mayordomo_has(const char *t, const char *n) { return strstr(t, n) != 0; }
static int str_eq_ci(const char *a, const char *b) { while (*a && *b) { if (mayordomo_lower(*a) != mayordomo_lower(*b)) return 0; ++a; ++b; } return *a == *b; }
static void mayordomo_store_reply(const char *r, int pr) { if (r != agent_last_response) snprintf(agent_last_response, sizeof agent_last_response, "%s", r); if (pr) { kprint(r); kprint("\n"); } }
static char archivos[4][4096];   /* /etc/lcm.conf, /etc/lcm_aprendido.txt */
static int fidx(const char *p) { return strstr(p, "aprendido") ? 1 : 0; }
static int vfs_read(const char *p, char *b, uint32_t n) { uint32_t l = (uint32_t)strlen(archivos[fidx(p)]); if (!l) return -1; if (l > n) l = n; memcpy(b, archivos[fidx(p)], l); return (int)l; }
static int vfs_write(const char *p, const char *b, uint32_t n) { if (n >= sizeof archivos[0]) n = sizeof archivos[0] - 1; memcpy(archivos[fidx(p)], b, n); archivos[fidx(p)][n] = 0; return (int)n; }
/* SOMA_271_LCM: paquete de modelo en DATOS (imitacion) */
static char *paq_ptr = 0; static uint32_t paq_len = 0;
static int vfs_size(const char *p) { return (p && !strcmp(p, "/lcm/modelo.lcm") && paq_ptr) ? (int)paq_len : -1; }
static char *vfs_read_alloc(const char *p, uint32_t *l) { if (vfs_size(p) < 0) return 0; char *b = (char *)malloc(paq_len + 1); memcpy(b, paq_ptr, paq_len); b[paq_len] = 0; *l = paq_len; return b; }
static void kfree(void *p) { free(p); }
static const char *fecha = "CEST: 2026-11-22 05:45:10 CEST";
int dispatch_command(const char *c, char *out, uint32_t max)
{
    if (!strcmp(c, "date")) { snprintf(out, max, "%s", fecha); return 1; }
    snprintf(ejecutadas[nej++ & 15], 512, "%s", c);
    if (!strcmp(c, "ram -s")) snprintf(out, max, "RAM: 612.40 MiB / 7894.00 MiB (7.7%%) | libre 7281.60 MiB | heap libre 20480 KiB\n");
    else if (!strcmp(c, "df")) snprintf(out, max, "Disco: SOMADATA (pendrive) | RamFS V2: 12/64 inodos | 48 KiB usados (16 KiB/archivo) | dirty=0");
    else if (!strcmp(c, "uptime")) snprintf(out, max, "Uptime: 7385 segundos");
    else if (!strncmp(c, "ls", 2)) snprintf(out, max, "/mis_archivos/notas.txt   120 B\n/mis_archivos/fotos/\n/workspace/informe.pdf  3 KiB\n/workspace/datos.csv  1 KiB\n/workspace/a.txt\n/workspace/b.txt\n/workspace/c.txt\n");
    else if (!strncmp(c, "find", 4)) snprintf(out, max, "/mis_archivos/presupuesto_2026.xlsx\n/workspace/presupuesto.txt\n2 coincidencia(s)\n");
    else if (!strncmp(c, "wc", 2)) snprintf(out, max, "15 lineas, 120 palabras, 800 bytes");
    else if (!strncmp(c, "ping", 4)) snprintf(out, max, strstr(c, "9.9.9.9") ? "Ping fallido" : "Ping exitoso");
    else if (!strcmp(c, "whoami")) snprintf(out, max, "marcos\n");
    else if (!strcmp(c, "status")) snprintf(out, max, "ARCH: x86_64 | Red: wlan0 192.168.1.37/24 gw 192.168.1.1 | Disco: SOMADATA");
    else if (!strncmp(c, "cat", 3)) snprintf(out, max, "rm: no encontrado");
    else snprintf(out, max, "(salida de %s)", c);
    if (!strncmp(c, "cat no", 6)) return 1;
    return 1;
}
static const char *const existen[] = { "ls", "cat", "rm", "rmdir", "kill", "ram", "df", "ps", "write", "cp", "mv", "reboot", "poweroff", "find", "search", "brillo", "wifi", "mkdir", "habla",
                                       "youtube", "calculadora", "vpn", "ssh", "megadrive", "hoja", "textos", "noticias", "cerrar", "date", "teclado", "head", "uptime", "ping", "wc", "whoami", "status", "navegador", "bateria", "energia", "touch", "audio", "paint", "monitor", 0 };
int shell_command_info(const char *n, uint32_t *f, const char **h) { for (int i = 0; existen[i]; ++i) if (!strcmp(n, existen[i])) { if (f) *f = 2; if (h) *h = "uso de prueba"; return 1; } return 0; }
int lcm_voz_bateria(char *o, uint32_t cap) { snprintf(o, cap, "Te queda un 76 por ciento, unas 3 horas y 10 minutos."); return 1; }
int lcm_voz_energia(char *o, uint32_t cap) { snprintf(o, cap, "El procesador está a 47 grados, en modo equilibrado."); return 1; }

#include "lcm_soma.inc"

static int fallos = 0, n = 0;
#define CK(c, ...) do { ++n; if (!(c)) { ++fallos; printf("FALLO: " __VA_ARGS__); printf("\n   respuesta: %s\n", agent_last_response); } } while (0)
static void limpia(void) { pantalla[0] = 0; nej = 0; memset(ejecutadas, 0, sizeof ejecutadas); agent_last_response[0] = 0; }
static const char *dictamen(void) { const char *d = strstr(agent_last_response, "[Dictamen]:\n"); return d ? d + 12 : agent_last_response; }
static const char *const SI[][2] = {
    { "abre la calculadora", "calculadora" },
    { "Soma, \302\277me abres la calculadora?", "calculadora" },
    { "abreme la calculadora por favor", "calculadora" },
    { "quiero usar la calculadora", "calculadora" },
    { "lanza la app de la calculadora", "calculadora" },
    { "abre la VPN", "vpn ventana" },
    { "conecta la vpn", "vpn conecta" },
    { "\302\277puedes conectar la VPN?", "vpn conecta" },
    { "activa la vpn", "vpn conecta" },
    { "desconecta la VPN", "vpn desconecta" },
    { "apaga la vpn", "vpn desconecta" },
    { "abre el terminal SSH", "ssh ventana" },
    { "abre ssh", "ssh ventana" },
    { "abre la mega drive", "megadrive ventana" },
    { "quiero jugar a la Mega Drive", "megadrive ventana" },
    { "abre el emulador de la sega", "megadrive ventana" },
    { "abre la master system", "megadrive ventana" },
    { "quiero jugar a la game gear", "megadrive ventana" },
    { "abre las consolas", "megadrive ventana" },
    { "abre la nes", "megadrive ventana" },
    { "quiero jugar a la nintendo", "megadrive ventana" },
    { "abre la super nintendo", "megadrive ventana" },
    { "quiero jugar a la snes", "megadrive ventana" },
    { "abre la hoja de c\303\241lculo", "hoja ventana" },
    { "abre excel", "hoja ventana" },
    { "abre el procesador de textos", "textos ventana" },
    { "abre el word", "textos ventana" },
    { "pon las noticias", "noticias" },
    { "abre las noticias", "noticias" },
    { "cierra la calculadora", "cerrar calculadora" },
    { "cierra la mega drive", "cerrar mega drive" },
    { "cierra la hoja de c\303\241lculo", "cerrar hoja" },
    { "cierra el procesador de textos", "cerrar procesador" },
    { "cierra la vpn", "cerrar vpn" } };
static const char *const NO[] = {
    "crea una calculadora en soma lang",
    "programa una calculadora",
    "hazme una calculadora de propinas",
    "calcula 2+2",
    "la calculadora",
    "\302\277qu\303\251 es una VPN?",
    "expl\303\255came c\303\263mo funciona ssh",
    "hazme una hoja de c\303\241lculo con mis gastos",
    "escribe una carta en el procesador de textos",
    "abre el procesador de textos y escribe una carta",
    "abre la terminal",
    "abre el navegador",
    "abre youtube",
    "abre la agenda",
    "abre el correo",
    "pon m\303\272sica relajante",
    "cierra y abre la calculadora",
    "qu\303\251 noticias hay hoy",
    "resume las noticias de deportes",
    "conecta la wifi",
    "apaga el ordenador",
    "abre informe.pdf",
    "ssh servidor1 uptime", 0 };
int main(void)
{
    for (unsigned i = 0; i < sizeof SI / sizeof SI[0]; ++i) {
        char ord[64]; int v = lcm_app_nueva(SI[i][0], ord, sizeof ord);
        CK(v && !strcmp(ord, SI[i][1]), "%s -> %s (esperaba %s)", SI[i][0], v ? ord : "nada", SI[i][1]);
    }
    for (int i = 0; NO[i]; ++i) { char ord[64]; int v = lcm_app_nueva(NO[i], ord, sizeof ord); CK(!v, "no es abrir una app nueva: %s -> %s", NO[i], ord); }
    /* por el camino entero: la orden se ejecuta y la frase es la de abrir */
    limpia(); CK(lcm_soma("abre la calculadora") == LCM_HECHO && nej == 1 && !strcmp(ejecutadas[0], "calculadora") && strstr(dictamen(), "calculadora"), "orbe calculadora: %s", dictamen());
    limpia(); CK(lcm_soma("abre la mega drive") == LCM_HECHO && nej == 1 && !strcmp(ejecutadas[0], "megadrive ventana") && strstr(dictamen(), "Consolas"), "orbe mega drive: %s", dictamen());
    limpia(); CK(lcm_soma("conecta la vpn") == LCM_HECHO && nej == 1 && !strcmp(ejecutadas[0], "vpn conecta"), "orbe vpn: %s", dictamen());
    limpia(); CK(lcm_soma("abre el procesador de textos") == LCM_HECHO && nej == 1 && !strcmp(ejecutadas[0], "textos ventana") && strstr(dictamen(), "procesador"), "orbe textos: %s", dictamen());
    limpia(); CK(!strstr(agent_last_response, "abierto"), "concordancia");
    limpia(); CK(lcm_soma("conecta la vpn") == LCM_HECHO && !strstr(dictamen(), "Hecho") && strstr(dictamen(), "salida de vpn conecta"), "la VPN dice como ha ido: %s", dictamen());
    printf("%s  el orbe abre las aplicaciones nuevas (375): %d comprobaciones, %d fallos\n", fallos ? "FALLO" : "ok", n, fallos);
    return fallos != 0;
}
