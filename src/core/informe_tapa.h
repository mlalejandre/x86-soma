#ifndef SOMA_INFORME_TAPA_H
#define SOMA_INFORME_TAPA_H
/* SOMA_1631_INFORME: lo que no debe salir de casa en un informe pensado para colgarlo en GitHub. Logica pura (sin nucleo), con prueba del
 * anfitrion. Todo se tapa en el sitio, sin cambiar de tamano: el texto de alrededor no se mueve. */
#include <stdint.h>

static inline int it_hex(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }
static inline char it_baja(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static inline int it_letra(char c) { return (c >= '0' && c <= '9') || (it_baja(c) >= 'a' && it_baja(c) <= 'z') || (unsigned char)c >= 0x80; }

/* direcciones MAC (aa:bb:cc:dd:ee:ff, tambien con guiones): se quedan las tres primeras parejas, que son el fabricante. Las que no son
 * de nadie (todo ceros o todo unos) se dejan. Devuelve cuantas ha tapado. */
static inline uint32_t it_mac(char *s, uint32_t n)
{
    uint32_t k = 0;
    for (uint32_t i = 0; i + 17 <= n; i++) {
        char sep = s[i + 2];
        if (sep != ':' && sep != '-') continue;
        if (i && (it_hex(s[i - 1]) || s[i - 1] == sep)) continue;
        if (i + 17 < n && (it_hex(s[i + 17]) || s[i + 17] == sep)) continue;
        int ok = 1, ceros = 1, unos = 1;
        for (int j = 0; j < 17 && ok; j++) {
            char c = s[i + (uint32_t)j];
            if (j % 3 == 2) { if (c != sep) ok = 0; }
            else if (!it_hex(c)) ok = 0;
            else { if (c != '0') ceros = 0; if (it_baja(c) != 'f') unos = 0; }
        }
        if (!ok) continue;
        if (!ceros && !unos) { for (int j = 9; j < 17; j++) if (j % 3 != 2) s[i + (uint32_t)j] = '*'; k++; }
        i += 16;
    }
    return k;
}

/* un nombre (una red WiFi, un aparato Bluetooth): todas las veces que salga como palabra suelta. Los de menos de 3 letras se tapan solo
 * entre comillas o parentesis: si no, "A1" taparia medio informe */
static inline uint32_t it_nombre(char *s, uint32_t n, const char *nombre)
{
    uint32_t l = 0, k = 0; while (nombre[l]) l++;
    if (!l) return 0;
    for (uint32_t i = 0; i + l <= n; i++) {
        uint32_t j = 0; while (j < l && s[i + j] == nombre[j]) j++;
        if (j < l) continue;
        char a = i ? s[i - 1] : ' ', b = i + l < n ? s[i + l] : ' ';
        if (it_letra(a) || it_letra(b)) continue;
        if (l < 3 && !((a == '\'' || a == '"' || a == '(') && (b == '\'' || b == '"' || b == ')'))) continue;
        for (j = 0; j < l; j++) s[i + j] = '*';
        k++; i += l - 1;
    }
    return k;
}

/* numeros de serie: "serie: XXXX", "Serial Number=XXXX", "UUID XXXX"... La palabra, hasta tres separadores y lo que siga sin espacios,
 * si lleva alguna cifra ("puerto serie" o "consola serie lista" no se tocan) */
static inline uint32_t it_serie(char *s, uint32_t n)
{
    static const char *const pal[] = { "serial number", "serialnumber", "numero de serie", "n\303\272mero de serie", "asset tag", "serial", "serie", "uuid" };
    uint32_t k = 0;
    for (uint32_t i = 0; i < n; i++) {
        if (i && it_letra(s[i - 1])) continue;
        for (unsigned p = 0; p < sizeof pal / sizeof pal[0]; p++) {
            uint32_t j = 0; while (pal[p][j] && i + j < n && it_baja(s[i + j]) == pal[p][j]) j++;
            if (pal[p][j]) continue;
            uint32_t q = i + j, sep = 0, dos = 0;
            if (q < n && it_letra(s[q])) continue;                              /* "serializa" */
            while (q < n && sep < 3 && (s[q] == ' ' || s[q] == ':' || s[q] == '=' || s[q] == '\'' || s[q] == '"')) { if (s[q] == ':' || s[q] == '=') dos = 1; q++; sep++; }
            uint32_t e = q, cif = 0; while (e < n && s[e] > ' ' && s[e] != '\'' && s[e] != '"' && s[e] != ',' && s[e] != ')' && s[e] != '|') { if (s[e] >= '0' && s[e] <= '9') cif++; e++; }
            if (sep && e - q >= 4 && cif && (dos || cif >= 3)) { for (uint32_t t = q; t < e; t++) s[t] = '*'; k++; }
            i = e > q ? e - 1 : q - 1;
            break;
        }
    }
    return k;
}

/* el registro entero o, si no cabe, su principio (la deteccion del hardware) y su final (lo ultimo que paso), por lineas enteras.
 * Devuelve los octetos escritos en out (siempre menos de cap). */
static inline uint32_t it_registro(char *out, uint32_t cap, const char *log, uint32_t n)
{
    if (cap < 128) return 0;
    uint32_t o = 0;
    if (n < cap) { for (uint32_t i = 0; i < n; i++) out[i] = log[i]; return n; }
    uint32_t ini = (cap - 96) * 2 / 5, fin = cap - 96 - ini, desde = n - fin;
    while (ini && log[ini - 1] != '\n') ini--;
    while (desde < n && log[desde - 1] != '\n') desde++;
    for (uint32_t i = 0; i < ini; i++) out[o++] = log[i];
    const char *t = "\n[... aqui faltan "; while (*t) out[o++] = *t++;
    uint32_t v = (desde - ini + 1023) / 1024; char d[12]; int k = 0; do { d[k++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (k) out[o++] = d[--k];
    t = " KiB del registro: no cabian ...]\n\n"; while (*t) out[o++] = *t++;
    for (uint32_t i = desde; i < n; i++) out[o++] = log[i];
    return o;
}
#endif
