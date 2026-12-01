/* SOMA_437_RED: ver red_proto.h. Todo lo que viene de otro equipo se lee con limites: longitudes, punteros de compresion con
 * un maximo de saltos, nombres recortados y solo con caracteres imprimibles. */
#include "red_proto.h"

static const char *const CLASE[RC_N] = {
    "Desconocido", "Router", "Este equipo (SOMA)", "Ordenador", "M\303\263vil o tableta", "Impresora", "Televisi\303\263n", "Altavoz",
    "C\303\241mara", "NAS (discos en red)", "Dispositivo inteligente", "Consola", "Servidor", "M\303\241quina virtual", "Raspberry Pi",
    "Punto de acceso o repetidor" };
const char *red_clase_nombre(int c) { return c >= 0 && c < RC_N ? CLASE[c] : CLASE[0]; }

const uint16_t RED_PUERTOS[RED_NPUERTOS] = { 22, 80, 443, 445, 139, 631, 9100, 554, 8009, 1400, 5000, 3389, 548, 62078, 1883, 8080, 8000, 53, 7000, 8443 };
static const char *const PNOM[RED_NPUERTOS] = {
    "SSH (terminal remoto)", "web (HTTP)", "web segura (HTTPS)", "carpetas compartidas (SMB)", "NetBIOS", "impresora (IPP)",
    "impresora (RAW 9100)", "v\303\255deo en directo (RTSP)", "Chromecast", "Sonos", "UPnP / panel del NAS", "escritorio remoto (RDP)",
    "carpetas de Mac (AFP)", "sincronizaci\303\263n de iPhone", "dom\303\263tica (MQTT)", "web alternativa (8080)", "web alternativa (8000)",
    "DNS", "AirPlay", "web segura alternativa (8443)" };
int red_puerto_bit(uint16_t p) { for (int i = 0; i < RED_NPUERTOS; i++) if (RED_PUERTOS[i] == p) return i; return -1; }
const char *red_puerto_nombre(uint16_t p) { int b = red_puerto_bit(p); return b < 0 ? "" : PNOM[b]; }

/* ---------------------------------------------------------------- fabricantes (prefijos OUI conocidos; lista corta a proposito) */
struct oui { uint32_t pre; uint8_t fab, pista; };
enum { F_RPI, F_QEMU, F_VBOX, F_VMW, F_HYPERV, F_PARALLELS, F_ESP, F_HUE, F_SONOS, F_SYNO, F_QNAP, F_APPLE, F_GOOGLE, F_AMAZON, F_AVM,
       F_TPLINK, F_UBNT, F_NETGEAR, F_NINTENDO, F_SONY, F_BROTHER, F_EPSON, F_HIK, F_DAHUA, F_ROKU, F_NEST, F_N };
static const char *const FAB[F_N] = { "Raspberry Pi", "QEMU / KVM", "VirtualBox", "VMware", "Hyper-V", "Parallels", "Espressif (ESP32/ESP8266)",
    "Philips Hue", "Sonos", "Synology", "QNAP", "Apple", "Google", "Amazon", "AVM (FRITZ!Box)", "TP-Link", "Ubiquiti", "Netgear", "Nintendo",
    "Sony", "Brother", "Epson", "Hikvision", "Dahua", "Roku", "Google Nest" };
static const struct oui OUI[] = {
    { 0xB827EB, F_RPI, RC_RASPBERRY }, { 0xDCA632, F_RPI, RC_RASPBERRY }, { 0xE45F01, F_RPI, RC_RASPBERRY }, { 0xD83ADD, F_RPI, RC_RASPBERRY },
    { 0x2CCF67, F_RPI, RC_RASPBERRY }, { 0x28CDC1, F_RPI, RC_RASPBERRY },
    { 0x525400, F_QEMU, RC_VIRTUAL }, { 0x080027, F_VBOX, RC_VIRTUAL }, { 0x000C29, F_VMW, RC_VIRTUAL }, { 0x005056, F_VMW, RC_VIRTUAL },
    { 0x000569, F_VMW, RC_VIRTUAL }, { 0x00155D, F_HYPERV, RC_VIRTUAL }, { 0x001C42, F_PARALLELS, RC_VIRTUAL },
    { 0x240AC4, F_ESP, RC_IOT }, { 0x30AEA4, F_ESP, RC_IOT }, { 0xA4CF12, F_ESP, RC_IOT }, { 0x246F28, F_ESP, RC_IOT }, { 0x84CCA8, F_ESP, RC_IOT },
    { 0x5CCF7F, F_ESP, RC_IOT }, { 0x600194, F_ESP, RC_IOT }, { 0x18FE34, F_ESP, RC_IOT }, { 0x807D3A, F_ESP, RC_IOT }, { 0xBCDDC2, F_ESP, RC_IOT },
    { 0x84F3EB, F_ESP, RC_IOT }, { 0x2C3AE8, F_ESP, RC_IOT }, { 0xC44F33, F_ESP, RC_IOT }, { 0x8CAAB5, F_ESP, RC_IOT }, { 0xDC4F22, F_ESP, RC_IOT },
    { 0x7C9EBD, F_ESP, RC_IOT }, { 0x083AF2, F_ESP, RC_IOT }, { 0xE8DB84, F_ESP, RC_IOT }, { 0x483FDA, F_ESP, RC_IOT }, { 0x98F4AB, F_ESP, RC_IOT },
    { 0xA020A6, F_ESP, RC_IOT }, { 0x3C71BF, F_ESP, RC_IOT }, { 0xECFABC, F_ESP, RC_IOT }, { 0xCC50E3, F_ESP, RC_IOT }, { 0x40F520, F_ESP, RC_IOT },
    { 0x001788, F_HUE, RC_IOT }, { 0xECB5FA, F_HUE, RC_IOT },
    { 0x000E58, F_SONOS, RC_ALTAVOZ }, { 0x5CAAFD, F_SONOS, RC_ALTAVOZ }, { 0x949F3E, F_SONOS, RC_ALTAVOZ }, { 0x48A6B8, F_SONOS, RC_ALTAVOZ },
    { 0xB8E937, F_SONOS, RC_ALTAVOZ }, { 0x347E5C, F_SONOS, RC_ALTAVOZ }, { 0x542A1B, F_SONOS, RC_ALTAVOZ },
    { 0x001132, F_SYNO, RC_NAS }, { 0x00089B, F_QNAP, RC_NAS }, { 0x245EBE, F_QNAP, RC_NAS },
    { 0x000393, F_APPLE, 0 }, { 0x000A95, F_APPLE, 0 }, { 0x0017F2, F_APPLE, 0 }, { 0x001B63, F_APPLE, 0 }, { 0x001EC2, F_APPLE, 0 },
    { 0x0021E9, F_APPLE, 0 }, { 0x002500, F_APPLE, 0 }, { 0x0026BB, F_APPLE, 0 }, { 0x28CFDA, F_APPLE, 0 }, { 0x3C0754, F_APPLE, 0 },
    { 0x40A6D9, F_APPLE, 0 }, { 0x60FACD, F_APPLE, 0 }, { 0x7CD1C3, F_APPLE, 0 }, { 0x8C7B9D, F_APPLE, 0 }, { 0x9027E4, F_APPLE, 0 },
    { 0xA45E60, F_APPLE, 0 }, { 0xAC87A3, F_APPLE, 0 }, { 0xB8E856, F_APPLE, 0 }, { 0xD89695, F_APPLE, 0 }, { 0xF0DBF8, F_APPLE, 0 },
    { 0xF4F15A, F_APPLE, 0 }, { 0xF01898, F_APPLE, 0 }, { 0xA483E7, F_APPLE, 0 }, { 0xACBC32, F_APPLE, 0 }, { 0x14109F, F_APPLE, 0 },
    { 0xF4F5D8, F_GOOGLE, RC_TV }, { 0xF4F5E8, F_GOOGLE, RC_TV }, { 0x546009, F_GOOGLE, 0 }, { 0x3C5AB4, F_GOOGLE, 0 }, { 0xF88FCA, F_GOOGLE, 0 },
    { 0xD86C63, F_GOOGLE, 0 }, { 0x1CF29A, F_GOOGLE, 0 }, { 0x20DFB9, F_GOOGLE, 0 }, { 0x18B430, F_NEST, RC_IOT }, { 0x641666, F_NEST, RC_IOT },
    { 0x44650D, F_AMAZON, RC_ALTAVOZ }, { 0xF0272D, F_AMAZON, RC_ALTAVOZ }, { 0x74C246, F_AMAZON, RC_ALTAVOZ }, { 0xFC65DE, F_AMAZON, RC_ALTAVOZ },
    { 0x6854FD, F_AMAZON, RC_ALTAVOZ }, { 0x0C47C9, F_AMAZON, RC_ALTAVOZ }, { 0x84D6D0, F_AMAZON, RC_ALTAVOZ }, { 0x40B4CD, F_AMAZON, RC_ALTAVOZ },
    { 0x3CA62F, F_AVM, RC_AP }, { 0xC02506, F_AVM, RC_AP }, { 0x2C91AB, F_AVM, RC_AP }, { 0x444E6D, F_AVM, RC_AP }, { 0xE0286D, F_AVM, RC_AP },
    { 0x989BCB, F_AVM, RC_AP }, { 0x7CFF4D, F_AVM, RC_AP },
    { 0x50C7BF, F_TPLINK, RC_AP }, { 0x98DAC4, F_TPLINK, RC_AP }, { 0x14CC20, F_TPLINK, RC_AP }, { 0xC04A00, F_TPLINK, RC_AP }, { 0xF4F26D, F_TPLINK, RC_AP },
    { 0xEC086B, F_TPLINK, RC_AP }, { 0x6032B1, F_TPLINK, RC_AP }, { 0xB04E26, F_TPLINK, RC_AP }, { 0xAC84C6, F_TPLINK, RC_AP }, { 0x18A6F7, F_TPLINK, RC_AP },
    { 0x24A43C, F_UBNT, RC_AP }, { 0x788A20, F_UBNT, RC_AP }, { 0xFCECDA, F_UBNT, RC_AP }, { 0x802AA8, F_UBNT, RC_AP }, { 0xF09FC2, F_UBNT, RC_AP },
    { 0x68D79A, F_UBNT, RC_AP }, { 0x18E829, F_UBNT, RC_AP },
    { 0x00146C, F_NETGEAR, RC_AP }, { 0x001B2F, F_NETGEAR, RC_AP }, { 0x001E2A, F_NETGEAR, RC_AP }, { 0x00223F, F_NETGEAR, RC_AP }, { 0x204E7F, F_NETGEAR, RC_AP },
    { 0x2CB05D, F_NETGEAR, RC_AP }, { 0xA021B7, F_NETGEAR, RC_AP }, { 0xC03F0E, F_NETGEAR, RC_AP },
    { 0x98B6E9, F_NINTENDO, RC_CONSOLA }, { 0x7CBB8A, F_NINTENDO, RC_CONSOLA }, { 0x0403D6, F_NINTENDO, RC_CONSOLA }, { 0x0017AB, F_NINTENDO, RC_CONSOLA },
    { 0x0019FD, F_NINTENDO, RC_CONSOLA }, { 0x001F32, F_NINTENDO, RC_CONSOLA }, { 0x0022AA, F_NINTENDO, RC_CONSOLA },
    { 0x00D9D1, F_SONY, RC_CONSOLA }, { 0x0CFE45, F_SONY, RC_CONSOLA }, { 0x709E29, F_SONY, RC_CONSOLA }, { 0xF8461C, F_SONY, RC_CONSOLA }, { 0xBC60A7, F_SONY, RC_CONSOLA },
    { 0x008077, F_BROTHER, RC_IMPRESORA }, { 0x001BA9, F_BROTHER, RC_IMPRESORA }, { 0x3C2AF4, F_BROTHER, RC_IMPRESORA },
    { 0x0026AB, F_EPSON, RC_IMPRESORA }, { 0x64EB8C, F_EPSON, RC_IMPRESORA }, { 0x9CAED3, F_EPSON, RC_IMPRESORA }, { 0xA4EE57, F_EPSON, RC_IMPRESORA },
    { 0x4419B6, F_HIK, RC_CAMARA }, { 0xC056E3, F_HIK, RC_CAMARA }, { 0xBCAD28, F_HIK, RC_CAMARA },
    { 0x3CEF8C, F_DAHUA, RC_CAMARA }, { 0x9002A9, F_DAHUA, RC_CAMARA }, { 0xE0508B, F_DAHUA, RC_CAMARA },
    { 0xB0A737, F_ROKU, RC_TV }, { 0xDC3A5E, F_ROKU, RC_TV }, { 0xCC6DA0, F_ROKU, RC_TV },
};
const char *red_fabricante(const uint8_t mac[6], int *pista)
{
    if (pista) *pista = RC_DESCONOCIDO;
    uint32_t pre = ((uint32_t)mac[0] << 16) | ((uint32_t)mac[1] << 8) | mac[2];
    for (unsigned i = 0; i < sizeof OUI / sizeof OUI[0]; i++)
        if (OUI[i].pre == pre) { if (pista) *pista = OUI[i].pista; return FAB[OUI[i].fab]; }
    return 0;
}
int red_mac_privada(const uint8_t mac[6]) { return (mac[0] & 0x02) && !(mac[0] & 0x01); }

/* ---------------------------------------------------------------- clasificacion */
static int baja(char c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int alnum(char c) { c = (char)baja(c); return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); }
static int contiene(const char *s, const char *p)          /* al principio de una palabra: "jonas-pc" no es un NAS */
{
    if (!s) return 0;
    for (const char *a = s; *a; a++) {
        if (a > s && alnum(a[-1]) && alnum(p[0])) continue;
        int k = 0; while (p[k] && a[k] && baja(a[k]) == p[k]) k++;
        if (!p[k]) return 1;
    }
    return 0;
}
static int alguno(const char *s, const char *const *l) { for (int i = 0; l[i]; i++) if (contiene(s, l[i])) return 1; return 0; }
#define P(n) (d->puertos & (1u << (n)))      /* indice en RED_PUERTOS */
int red_clasifica(const struct red_info *d)
{
    if (d->yo) return RC_SOMA;
    if (d->router) return RC_ROUTER;
    const char *n = d->nombre;
    static const char *const movil[] = { "iphone", "ipad", "android", "galaxy", "pixel", "redmi", "xiaomi", "huawei", "oppo", "oneplus", "motorola", "moto-", "realme", "poco", 0 };
    static const char *const pc[] = { "macbook", "imac", "mac-mini", "macmini", "desktop", "laptop", "portatil", "-pc", "pc-", "thinkpad", "windows", "workstation", 0 };
    static const char *const impr[] = { "printer", "impresora", "officejet", "laserjet", "deskjet", "epson", "brother", "canon", "kyocera", "lexmark", "xerox", 0 };
    static const char *const tv[] = { "tv", "bravia", "chromecast", "roku", "fire-tv", "firetv", "appletv", "apple-tv", "shield", 0 };
    static const char *const alt[] = { "echo", "alexa", "sonos", "homepod", "nest-mini", "google-home", "googlehome", 0 };
    static const char *const cam[] = { "camera", "camara", "ipcam", "-cam", "cam-", "doorbell", "timbre", 0 };
    static const char *const nas[] = { "nas", "diskstation", "synology", "qnap", "truenas", 0 };
    static const char *const con[] = { "playstation", "ps4", "ps5", "xbox", "nintendo", "switch", 0 };
    static const char *const iot[] = { "esp-", "esp32", "esp8266", "shelly", "tasmota", "tuya", "hue", "bombilla", "enchufe", "plug", "bulb", 0 };
    if (n && *n) {
        if (contiene(n, "raspberrypi")) return RC_RASPBERRY;
        if (alguno(n, impr)) return RC_IMPRESORA;
        if (alguno(n, movil)) return RC_MOVIL;
        if (alguno(n, con)) return RC_CONSOLA;
        if (alguno(n, cam)) return RC_CAMARA;
        if (alguno(n, alt)) return RC_ALTAVOZ;
        if (alguno(n, tv)) return RC_TV;
        if (alguno(n, nas)) return RC_NAS;
        if (alguno(n, iot)) return RC_IOT;
        if (alguno(n, pc)) return RC_PC;
    }
    int pista = 0; (void)red_fabricante(d->mac, &pista);
    if (P(5) || P(6)) return RC_IMPRESORA;                               /* 631, 9100 */
    if (P(8)) return RC_TV;                                              /* 8009 Chromecast */
    if (P(9)) return RC_ALTAVOZ;                                         /* 1400 Sonos */
    if (P(13)) return RC_MOVIL;                                          /* 62078 iPhone */
    if (P(7) && pista != RC_TV) return RC_CAMARA;                        /* 554 RTSP */
    if (pista) return pista;
    if (P(11) || P(12)) return RC_PC;                                    /* 3389 RDP, 548 AFP */
    if (P(3) || P(4)) return (P(10) ? RC_NAS : RC_PC);                   /* 445/139: Windows o un NAS (con su panel en 5000) */
    if (P(14)) return RC_IOT;                                            /* 1883 MQTT */
    if (P(17)) return RC_SERVIDOR;                                       /* un DNS que no es el router (Pi-hole...) */
    if (P(0)) return RC_SERVIDOR;                                        /* solo SSH */
    if (red_mac_privada(d->mac)) return RC_MOVIL;                        /* MAC aleatoria: casi siempre un movil o una tableta */
    if ((P(1) || P(2)) && !(d->puertos & ~((1u << 1) | (1u << 2)))) return RC_IOT;   /* solo un panel web */
    return RC_DESCONOCIDO;
}
#undef P

/* ---------------------------------------------------------------- nombres */
void red_limpia_nombre(const char *in, char *out, int cap)
{
    int k = 0; if (cap <= 0) return;
    for (const char *s = in; s && *s && k + 1 < cap; s++) {
        char c = *s;
        if (c == '.') break;                                             /* sin ".local", ".lan", ".fritz.box"... */
        if ((unsigned char)c < 0x20 || (unsigned char)c > 0x7E) c = '?';
        out[k++] = c;
    }
    while (k && out[k - 1] == ' ') k--;
    out[k] = 0;
}
static void wr16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static uint16_t rd16(const uint8_t *p) { return (uint16_t)(((uint16_t)p[0] << 8) | p[1]); }
int red_ptr_consulta(uint16_t id, const uint8_t ip[4], uint8_t *b, int cap)
{
    if (cap < 64) return -1;
    int n = 0;
    wr16(b, id); wr16(b + 2, 0x0100); wr16(b + 4, 1); wr16(b + 6, 0); wr16(b + 8, 0); wr16(b + 10, 0); n = 12;   /* recursion deseada */
    for (int i = 3; i >= 0; i--) {
        char d[4]; int k = 0; uint8_t v = ip[i];
        if (v >= 100) d[k++] = (char)('0' + v / 100);
        if (v >= 10) d[k++] = (char)('0' + (v / 10) % 10);
        d[k++] = (char)('0' + v % 10);
        b[n++] = (uint8_t)k; for (int j = 0; j < k; j++) b[n++] = (uint8_t)d[j];
    }
    static const char *const suf[2] = { "in-addr", "arpa" };
    for (int i = 0; i < 2; i++) { int k = 0; while (suf[i][k]) k++; b[n++] = (uint8_t)k; for (int j = 0; j < k; j++) b[n++] = (uint8_t)suf[i][j]; }
    b[n++] = 0;
    wr16(b + n, 12); wr16(b + n + 2, 1); n += 4;                           /* PTR, IN */
    return n;
}
/* nombre DNS (con compresion, como mucho 16 saltos) a texto con puntos; -1 si es invalido */
static int lee_nombre(const uint8_t *m, int len, int off, char *o, int cap)
{
    int k = 0, saltos = 0;
    if (cap <= 0) return -1;
    o[0] = 0;
    while (off >= 0 && off < len) {
        uint8_t l = m[off];
        if (l == 0) { o[k] = 0; return 0; }
        if ((l & 0xC0) == 0xC0) {
            if (off + 1 >= len || ++saltos > 16) return -1;
            off = ((l & 0x3F) << 8) | m[off + 1];
            continue;
        }
        if (l & 0xC0) return -1;
        if (off + 1 + l > len) return -1;
        if (k && k + 1 < cap) o[k++] = '.';
        for (int i = 0; i < l; i++) if (k + 1 < cap) o[k++] = (char)m[off + 1 + i];
        o[k] = 0;
        off += 1 + l;
    }
    return -1;
}
static int salta_nombre(const uint8_t *m, int len, int off)
{
    while (off >= 0 && off < len) {
        uint8_t l = m[off];
        if (l == 0) return off + 1;
        if ((l & 0xC0) == 0xC0) return off + 1 < len ? off + 2 : -1;
        if (l & 0xC0) return -1;
        off += 1 + l;
    }
    return -1;
}
int red_ptr_respuesta(const uint8_t *m, int len, uint16_t id, char *nombre, int cap)
{
    if (cap > 0) nombre[0] = 0;
    if (!m || len < 12 || rd16(m) != id) return 0;
    uint16_t fl = rd16(m + 2);
    if (!(fl & 0x8000) || (fl & 0x000F)) return 0;
    int qd = rd16(m + 4), an = rd16(m + 6), off = 12;
    for (int i = 0; i < qd && off > 0; i++) { off = salta_nombre(m, len, off); if (off < 0) return 0; off += 4; }
    for (int i = 0; i < an && off > 0 && off < len; i++) {
        off = salta_nombre(m, len, off);
        if (off < 0 || off + 10 > len) return 0;
        uint16_t ty = rd16(m + off), rl = rd16(m + off + 8);
        off += 10;
        if (off + rl > len) return 0;
        if (ty == 12) {
            char t[256];
            if (lee_nombre(m, len, off, t, sizeof t) == 0 && t[0]) { red_limpia_nombre(t, nombre, cap); return nombre[0] != 0; }
            return 0;
        }
        off += rl;
    }
    return 0;
}
int red_nbstat_consulta(uint16_t id, uint8_t *b, int cap)
{
    if (cap < 50) return -1;
    wr16(b, id); wr16(b + 2, 0); wr16(b + 4, 1); wr16(b + 6, 0); wr16(b + 8, 0); wr16(b + 10, 0);
    b[12] = 32;
    b[13] = 'C'; b[14] = 'K';                                            /* '*' en la codificacion de NetBIOS */
    for (int i = 15; i < 45; i++) b[i] = 'A';
    b[45] = 0;
    wr16(b + 46, 0x21); wr16(b + 48, 1);                                 /* NBSTAT, IN */
    return 50;
}
int red_nbstat_respuesta(const uint8_t *m, int len, uint16_t id, char *nombre, int cap)
{
    if (cap > 0) nombre[0] = 0;
    if (!m || len < 12 || rd16(m) != id || !(rd16(m + 2) & 0x8000) || rd16(m + 6) < 1) return 0;
    int off = salta_nombre(m, len, 12);
    if (off < 0 || off + 11 > len) return 0;
    if (rd16(m + off) != 0x21) return 0;
    int rl = rd16(m + off + 8); off += 10;
    if (rl < 1 || off + rl > len) return 0;
    int nn = m[off++];
    for (int i = 0; i < nn && off + 18 <= len; i++, off += 18) {
        uint8_t suf = m[off + 15]; uint16_t fl = rd16(m + off + 16);
        if ((fl & 0x8000) || (suf != 0x00 && suf != 0x20)) continue;    /* nombres de grupo o de otros servicios */
        char t[16]; int k = 0;
        for (int j = 0; j < 15; j++) t[k++] = (char)m[off + j];
        t[k] = 0;
        red_limpia_nombre(t, nombre, cap);
        if (nombre[0]) return 1;
    }
    return 0;
}
void red_rango(const uint8_t ip[4], const uint8_t mascara[4], int *primero, int *ultimo)
{
    uint8_t mk = mascara[3];
    if (mascara[0] != 255 || mascara[1] != 255 || mascara[2] != 255) mk = 0;   /* red mas grande que /24: se barre nuestra /24 */
    int red = ip[3] & mk, dif = 255 - mk;
    *primero = red + 1; *ultimo = red + dif - 1;
    if (dif < 2) { *primero = ip[3]; *ultimo = ip[3]; }
}
