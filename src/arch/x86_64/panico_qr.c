/* SOMA_1634_QR_PANICO: ver panico_qr.h. Todo estatico y sin cerrojos: se ejecuta con el sistema roto. */
#include <stdint.h>
#include "panico_qr.h"
#include "qr.h"
#include "panic.h"
#include "console.h"
#include "bootfb.h"
#include "bootdiag.h"
#include "informe_tapa.h"

#define QR_TEXTO 850u                        /* version 20: 858 */
static uint64_t g_marca;
static char g_url[QR_TEXTO + 4]; static uint32_t g_n;
static char g_cola[8192];

void panico_qr_marca(void) { g_marca = klog_written(); }

/* un caracter para la URL; 0 = ya no cabe */
static int pon(char c)
{
    static const char hx[] = "0123456789ABCDEF";
    unsigned char u = (unsigned char)c;
    int tal = (u >= '0' && u <= '9') || (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || u == '-' || u == '.' || u == '_' || u == '*' || u == ':' || u == '/' || u == '(' || u == ')' || u == ',';
    if (tal || u == ' ') { if (g_n + 1 > QR_TEXTO) return 0; g_url[g_n++] = u == ' ' ? '+' : c; return 1; }
    if (g_n + 3 > QR_TEXTO) return 0;
    g_url[g_n++] = '%'; g_url[g_n++] = hx[u >> 4]; g_url[g_n++] = hx[u & 15];
    return 1;
}
static void tal_cual(const char *s) { while (*s && g_n < QR_TEXTO) g_url[g_n++] = *s++; }
static void txt(const char *s) { while (*s && pon(*s)) s++; }
static void hex(uint64_t v)
{
    char d[17]; int k = 0; do { d[k++] = "0123456789ABCDEF"[v & 15]; v >>= 4; } while (v);
    txt("0x"); while (k) pon(d[--k]);
}
static uint32_t coste(char c) { unsigned char u = (unsigned char)c; return (u >= '0' && u <= '9') || (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || u == ' ' || u == '-' || u == '.' || u == '_' || u == '*' || u == ':' || u == '/' || u == '(' || u == ')' || u == ',' ? 1 : 3; }

void panico_qr(const char *que, uint64_t rip, uint64_t cr2, uint64_t err, uint64_t rbp, uint64_t rsp)
{
    if (!bootfb_use_firmware()) return;
    g_n = 0;
    tal_cual("https://github.com/mlalejandre/x86-soma/issues/new?title=");
    txt("Panico: "); txt(que); txt(" en "); hex(rip);
    tal_cual("&body="); txt("RIP "); hex(rip); txt(" CR2 "); hex(cr2); txt(" error "); hex(err);
    txt("\n"); txt(bootdiag_etapa_texto()); txt("\nCompilado " __DATE__ "\nPila:");
    uint64_t r[6]; int n = panic_pila(rbp, rsp, r, 6);
    for (int i = 0; i < n; i++) { txt(" "); hex(r[i]); }
    txt("\n\n");
    /* lo ultimo del registro antes del panico: todas las lineas enteras que quepan */
    uint32_t l = klog_snapshot(g_cola, sizeof g_cola); uint64_t sobra = klog_written() - g_marca;
    l = sobra < l ? l - (uint32_t)sobra : 0;
    it_serie(g_cola, l); it_mac(g_cola, l);
    uint32_t k = l, c = 0, ini = l, sitio = QR_TEXTO - g_n;
    while (k) {
        char x = g_cola[k - 1];
        if (x == '\n') ini = k;
        uint32_t q = x == 27 ? 0 : coste(x);
        if (c + q > sitio) break;
        c += q; k--; if (!k) ini = 0;
    }
    for (uint32_t i = ini; i < l; i++) {
        if (g_cola[i] == 27 && i + 1 < l && g_cola[i + 1] == '[') { i += 2; while (i < l && !((g_cola[i] >= 'A' && g_cola[i] <= 'Z') || (g_cola[i] >= 'a' && g_cola[i] <= 'z'))) i++; continue; }
        if ((unsigned char)g_cola[i] >= 32 || g_cola[i] == '\n') pon(g_cola[i]);
    }
    int lado = qr_codifica((const uint8_t *)g_url, g_n);
    if (!lado) return;
    kprint("Con la camara del movil, el codigo QR abre un aviso en GitHub con estos datos.\n");
    bootfb_qr(lado, qr_modulo);
}
