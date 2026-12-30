/* SOMA_1415_NEOGEO_PARTIDA: lo comun de las pruebas del motor: una carpeta en memoria, montarla y jugarla en el emulador con la BIOS de SOMA */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "neo_proy.h"
#include "neo_dat.h"
#include "neo_ens.h"
#include "ng.h"
static int n_ck, fallos;
static void ck(int ok, int lin, const char *f, ...) { n_ck++; if (ok) return; fallos++; va_list a; va_start(a, f); printf("FALLO %s:%d: ", __FILE__, lin); vprintf(f, a); va_end(a); printf("\n"); }
#define CK(c, ...) ck((c) != 0, __LINE__, __VA_ARGS__)
void *deco_alloc(uint32_t n) { return malloc(n ? n : 1); }
void deco_free(void *p) { free(p); }
/* ---- la carpeta, en memoria */
#define NF_MAX 400
static struct { char nom[96]; uint8_t *d; uint32_t n; } F[NF_MAX]; static int NF;
static int busca(const char *r) { for (int i = 0; i < NF; i++) if (!strcmp(F[i].nom, r)) return i; return -1; }
static int esc(void *c, const char *r, const uint8_t *d, uint32_t n) { (void)c; int i = busca(r); if (i < 0) { if (NF >= NF_MAX) return -1; i = NF++; snprintf(F[i].nom, sizeof F[i].nom, "%s", r); F[i].d = 0; } free(F[i].d); F[i].d = malloc(n + 1); memcpy(F[i].d, d, n); F[i].d[n] = 0; F[i].n = n; return 0; }
static int lee(void *c, const char *r, uint8_t **d) { (void)c; int i = busca(r); if (i < 0) return -1; *d = malloc(F[i].n + 1); memcpy(*d, F[i].d, F[i].n); return (int)F[i].n; }
static const struct deco_es ES = { 0, esc, lee, 0, 0, 0 };
static const char *T(const char *r) { int i = busca(r); return i < 0 ? "" : (const char *)F[i].d; }
static void vacia(void) { for (int i = 0; i < NF; i++) free(F[i].d); NF = 0; }
static void cambia(const char *r, const char *a, const char *b)
{
    int i = busca(r); if (i < 0) { CK(0, "no esta %s", r); return; } char *p = strstr((char *)F[i].d, a); if (!p) { CK(0, "en %s no esta: %s", r, a); return; }
    size_t la = strlen(a), lb = strlen(b), an = (size_t)(p - (char *)F[i].d); uint8_t *q = malloc(F[i].n + lb + 1); memcpy(q, F[i].d, an); memcpy(q + an, b, lb); memcpy(q + an + lb, p + la, F[i].n - an - la + 1); free(F[i].d); F[i].d = q; F[i].n += (uint32_t)(lb - la);
}
/* ---- la consola */
static struct ng *N; static uint8_t bios[NG_BIOS_TAM], sfix[NG_SFIX_TAM]; static uint32_t ruido;
static uint32_t sim(const char *n) { char b[80]; snprintf(b, sizeof b, " %s\n", n); const char *t = T("salida/simbolos.txt"), *p = strstr(t, b); if (!p) { CK(0, "no esta el simbolo %s", n); return 0x100000; } while (p > t && p[-1] != '\n') p--; return (uint32_t)strtoul(p, 0, 16); }
static uint32_t rv(const char *n, int o, int k) { uint32_t a = sim(n) + (uint32_t)o, v = 0; while (k--) v = v << 8 | ng_lee8(N, a++); return v; }
static uint32_t pv(uint32_t a, int k) { uint32_t v = 0; while (k--) v = v << 8 | ng_lee8(N, a++); return v; }
static uint32_t m2_;                                                      /* el mando 2 */
static void anda(uint32_t m, int n) { static int16_t s[8192]; N->mandos[0] = (uint16_t)m; N->mandos[1] = (uint16_t)m2_; while (n--) { ng_cuadro(N); int k = ng_son_saca(&N->son, s, 4096); for (int i = 0; i < k * 2; i++) ruido += (uint32_t)abs(s[i]) > 300; } }
static int arranca(int mvs)
{
    const uint8_t *pz[NGP_N] = { bios, sfix, 0, 0 }; uint32_t pt[NGP_N] = { NG_BIOS_TAM, NG_SFIX_TAM, 0, 0 }; int i = busca(NEO_PROY_NEO); if (i < 0) return 0;
    int x = ng_carga(N, F[i].d, F[i].n, pz, pt, mvs); ng_son_pon_salida(&N->son, 48000); N->destino = N->pantalla; ng_mide(N, 1); ruido = 0; return x == 0;
}
static int colores(void) { static uint8_t v[65536]; memset(v, 0, sizeof v); int n = 0; for (int i = 0; i < NG_ANCHO * NG_ALTO; i++) { uint32_t c = N->pantalla[i]; uint32_t k = (c >> 19 & 31) << 11 | (c >> 10 & 63) << 5 | (c >> 3 & 31); if (!v[k]) { v[k] = 1; n++; } } return n; }
static void foto(const char *n) { const char *d = getenv("FOTO"); if (!d) return; char b[200]; snprintf(b, sizeof b, "%s/%s.ppm", d, n); FILE *f = fopen(b, "wb"); if (!f) return; fprintf(f, "P6 320 224 255\n"); for (int i = 0; i < NG_ANCHO * NG_ALTO; i++) { uint32_t c = N->pantalla[i]; fputc((int)(c >> 16 & 255), f); fputc((int)(c >> 8 & 255), f); fputc((int)(c & 255), f); } fclose(f); }
static struct deco_res R; static char E[400];
static int nuevo(const char *pl) { vacia(); int x = neo_proy_nuevo(&ES, "Prueba", pl, &R, E, sizeof E); CK(!x, "%s: %s", pl, E); if (x) return 0; x = neo_proy_monta(&ES, 0, &R, E, sizeof E); CK(!x, "%s no se monta: %s", pl, E); return !x; }
/* campos del jugador (struct Actor en motor/juego.ns) */
#define JX() ((int)pv(rv("jugador", 0, 4) + 8, 2))
#define JY() ((int)(int16_t)pv(rv("jugador", 0, 4) + 12, 2))
#define PUNTOS() rv("puntos", 0, 4)

