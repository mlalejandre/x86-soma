/* SOMA_733_GESTOR_DESCARGAS: el motor del Gestor de descargas (src/apps/gestor_desc.c) con un servidor y unos archivos de mentira.
 *   - Un archivo de 10 MB a trozos (Range): avanza, se pausa a medias, el estado se guarda y se lee "despues de apagar", sigue desde
 *     el ultimo byte guardado y acaba identico, con el nombre de Content-Disposition.
 *   - Un servidor sin trozos (200): se baja de una vez; si se corta, empieza de nuevo.
 *   - Errores: se reintenta solo, 404 queda en error, Reintentar sigue donde iba. Cancelar borra el .part. Nombres sin pisar nada. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "soma_test.h"
#include "gestor_desc.h"

/* ---- los archivos */
struct arch { char ruta[300]; uint8_t *d; uint64_t n; };
static struct arch A[64]; static int nA;
static struct arch *busca(const char *r) { for (int i = 0; i < nA; i++) if (!strcmp(A[i].ruta, r)) return &A[i]; return 0; }
static int f_escribe(const char *r, uint64_t off, const uint8_t *d, uint32_t n)
{
    struct arch *a = busca(r);
    if (!a) { if (off) return -1; a = &A[nA++]; snprintf(a->ruta, sizeof a->ruta, "%s", r); a->d = 0; a->n = 0; }
    if (off == 0) a->n = 0;
    if (off != a->n) return -1;                                          /* siempre a continuacion */
    a->d = realloc(a->d, a->n + n + 1); memcpy(a->d + a->n, d, n); a->n += n; return 0;
}
static int64_t f_tam(const char *r) { struct arch *a = busca(r); return a ? (int64_t)a->n : -1; }
static int f_renombra(const char *de, const char *a) { struct arch *x = busca(de); if (!x || busca(a)) return -1; snprintf(x->ruta, sizeof x->ruta, "%s", a); return 0; }
static int f_borra(const char *r) { struct arch *a = busca(r); if (!a) return -1; free(a->d); *a = A[--nA]; return 0; }
static char *g_estado; static uint32_t g_estado_n; static int g_guardados;
static int f_guarda(const char *t, uint32_t n) { free(g_estado); g_estado = malloc(n + 1); memcpy(g_estado, t, n); g_estado[n] = 0; g_estado_n = n; g_guardados++; return 0; }
static char *f_lee(uint32_t *n) { if (!g_estado) return 0; char *c = malloc(g_estado_n + 1); memcpy(c, g_estado, g_estado_n + 1); *n = g_estado_n; return c; }
static uint64_t g_ms = 1000;
static uint64_t f_ms(void) { return g_ms; }
static int64_t f_seg(void) { return 1765000000; }
static const char *f_carpeta(void) { return "/usuario/Descargas"; }

/* ---- el servidor */
#define GRANDE (10u << 20)
static uint8_t *g_grande;
static int g_rangos = 1, g_cae = 0, g_404 = 0, g_pausa_en = -1, g_peticiones, g_corta_en = -1;
static const volatile int *g_parar_ult;
static uint8_t g_pequeno[300000];
static int f_pide(const char *url, uint64_t desde, uint32_t cuanto, const volatile int *parar, struct gd_resp *r, void (*vivo)(void *, uint64_t, uint64_t), void *a)
{
    g_peticiones++; g_parar_ult = parar;
    if (g_cae > 0) { g_cae--; snprintf(r->err, sizeof r->err, "tiempo agotado"); return -4; }
    if (g_404 || strstr(url, "no-existe")) { r->status = 404; return 0; }
    const uint8_t *datos = strstr(url, "pequeno") ? g_pequeno : g_grande; uint64_t tam = strstr(url, "pequeno") ? sizeof g_pequeno : GRANDE;
    if (strstr(url, "grande")) snprintf(r->nombre, sizeof r->nombre, "Juego libre (version 2).zip");
    if (!g_rangos || !cuanto) {                                          /* de una vez */
        r->status = 200; r->total = tam; r->body = datos; r->len = (uint32_t)tam;
        if (g_corta_en >= 0) { r->len = (uint32_t)g_corta_en; r->cortada = 1; g_corta_en = -1; }
        return 0;
    }
    if (desde >= tam) { r->status = 416; return 0; }
    uint64_t n = tam - desde < cuanto ? tam - desde : cuanto;
    r->status = 206; r->con_rango = 1; r->inicio = desde; r->total = tam; r->body = datos + desde; r->len = (uint32_t)n;
    if (vivo) vivo(a, n / 2, tam);
    if (g_pausa_en >= 0 && g_peticiones == g_pausa_en) { r->len = (uint32_t)(n / 2); r->cortada = 1; r->status = 206; while (!*parar) { /* espera a que la pausen */ return 0; } }
    return 0;
}
static void f_suelta(struct gd_resp *r) { (void)r; }
static void f_libera(void *p) { free(p); }
static const struct gd_ops OPS = { f_pide, f_suelta, f_escribe, f_tam, f_renombra, f_borra, f_guarda, f_lee, f_libera, f_ms, f_seg, 0, 0, f_carpeta };

static int trabaja_todo(int max) { int n = 0; while (n < max && gd_trabaja()) { n++; g_ms += 100; } return n; }
static int estado(uint32_t id) { struct gd_info i; return gd_info_id(id, &i) == 0 ? i.estado : -1; }
static struct gd_info info(uint32_t id) { struct gd_info i; memset(&i, 0, sizeof i); gd_info_id(id, &i); return i; }

int main(void)
{
    g_grande = malloc(GRANDE); for (uint32_t i = 0; i < GRANDE; i++) g_grande[i] = (uint8_t)(i * 2654435761u >> 13);
    for (uint32_t i = 0; i < sizeof g_pequeno; i++) g_pequeno[i] = (uint8_t)(i * 7);
    gd_pon_ops(&OPS);
    /* ---- piezas */
    { char o[160];
      gd_nombre_de_url("https://ej.com/d/Juego%20Libre.zip?x=1#a", o, sizeof o); CHECK(!strcmp(o, "Juego Libre.zip"));
      gd_nombre_de_url("https://ej.com/", o, sizeof o); CHECK(!strcmp(o, "ej.com"));
      gd_nombre_limpio("../a/b:c*?.iso", o, sizeof o); CHECK(!strcmp(o, "_a_b_c__.iso"));
      gd_nombre_limpio("   ", o, sizeof o); CHECK(!strcmp(o, "descarga"));
      struct gd_resp r; memset(&r, 0, sizeof r);
      const char *H = "HTTP/1.1 206 Partial Content\r\nContent-Range: bytes 100-199/5000\r\nContent-Disposition: attachment; filename=\"mi juego.gb\"\r\n\r\nxx";
      CHECK(gd_cabeceras(H, (uint32_t)strlen(H), &r) == (int)strlen(H) - 2 && r.con_rango && r.inicio == 100 && r.total == 5000 && !strcmp(r.nombre, "mi juego.gb"));
      memset(&r, 0, sizeof r);
      const char *H2 = "HTTP/1.1 200 OK\r\ncontent-length: 1234\r\ncontent-disposition: attachment; filename*=UTF-8''Canci%C3%B3n%20nueva.mp3\r\n\r\n";
      CHECK(gd_cabeceras(H2, (uint32_t)strlen(H2), &r) > 0 && !r.con_rango && r.total == 1234 && !strcmp(r.nombre, "Canci\303\263n nueva.mp3"));
      gd_tam_txt(3567000, o, sizeof o); CHECK(!strcmp(o, "3,4 MB"));
      gd_tam_txt(512, o, sizeof o); CHECK(!strcmp(o, "512 B"));
      gd_tiempo_txt(125, o, sizeof o); CHECK(!strcmp(o, "2 min 5 s")); }
    /* ---- a trozos, con pausa y "apagado" en medio */
    CHECK(gd_carga() == 0);
    CHECK(gd_anade("ftp://x/y") == 0 && gd_anade("javascript:alert(1)") == 0);
    uint32_t id = gd_anade("https://ej.com/descargas/grande.zip");
    CHECK(id && estado(id) == GD_ESPERA && !strcmp(info(id).ruta, "/usuario/Descargas/grande.zip"));
    CHECK(gd_anade("https://ej.com/descargas/grande.zip") == id);          /* la misma URL: la misma descarga */
    CHECK(gd_trabaja() == 1);
    struct gd_info i = info(id);
    CHECK(i.hecho == GD_TROZO && i.total == GRANDE && i.reanudable == GD_REANUDA_SI && !strcmp(i.nombre, "Juego libre (version 2).zip")
          && !strcmp(i.ruta, "/usuario/Descargas/Juego libre (version 2).zip") && f_tam("/usuario/Descargas/Juego libre (version 2).zip.part") == GD_TROZO);
    CHECK(gd_trabaja() == 1 && info(id).hecho == 2 * GD_TROZO);
    CHECK(gd_pausa(id) == 0 && estado(id) == GD_PAUSA && gd_trabaja() == 0);
    /* apagar: el estado guardado y el .part; otro "arranque" lee la lista */
    CHECK(g_estado && strstr(g_estado, "gd1\n") && strstr(g_estado, "grande.zip"));
    { char *e = malloc(g_estado_n + 1); memcpy(e, g_estado, g_estado_n + 1);
      /* se olvida todo lo de memoria (como al apagar) */
      extern void gd_prueba_olvida(void); gd_prueba_olvida();
      free(g_estado); g_estado = e; }
    CHECK(gd_carga() == 1 && estado(id) == GD_PAUSA && info(id).hecho == 2 * GD_TROZO);
    CHECK(gd_reanuda(id) == 0 && trabaja_todo(10) == (int)((GRANDE - 2 * GD_TROZO + GD_TROZO - 1) / GD_TROZO) && estado(id) == GD_HECHA);   /* lo que faltaba, y nada mas */
    { struct arch *a = busca("/usuario/Descargas/Juego libre (version 2).zip");
      CHECK(a && a->n == GRANDE && !memcmp(a->d, g_grande, GRANDE) && !busca("/usuario/Descargas/Juego libre (version 2).zip.part")); }
    CHECK(info(id).total == GRANDE && info(id).acabada > 0);
    /* otra vez el mismo: no pisa */
    uint32_t id2 = gd_anade("https://ej.com/descargas/grande.zip");
    CHECK(id2 && id2 != id); trabaja_todo(10);
    CHECK(estado(id2) == GD_HECHA && !strcmp(info(id2).ruta, "/usuario/Descargas/Juego libre (version 2) (2).zip"));
    /* ---- la pausa en medio de un trozo: lo que llego entero no se pierde, lo que no, se vuelve a pedir */
    { uint32_t k = gd_anade("https://ej.com/pequeno.bin"); g_peticiones = 0;
      CHECK(gd_pausa(k) == 0 && gd_trabaja() == 0 && gd_reanuda(k) == 0);
      trabaja_todo(5);
      CHECK(estado(k) == GD_HECHA && busca("/usuario/Descargas/pequeno.bin") && !memcmp(busca("/usuario/Descargas/pequeno.bin")->d, g_pequeno, sizeof g_pequeno)); }
    /* ---- sin trozos (200) */
    g_rangos = 0;
    { uint32_t k = gd_anade("https://ej.com/otro/pequeno.bin"); trabaja_todo(5);
      CHECK(estado(k) == GD_HECHA && info(k).reanudable == GD_REANUDA_NO && !strcmp(info(k).ruta, "/usuario/Descargas/pequeno (2).bin"));
      /* se corta: empieza de nuevo (no se puede seguir) */
      uint32_t k2 = gd_anade("https://ej.com/otra/pequeno.bin"); g_corta_en = 1000;
      CHECK(gd_trabaja() == 1 && estado(k2) == GD_ESPERA && info(k2).hecho == 0 && info(k2).reanudable == GD_REANUDA_NO && strstr(info(k2).err, "empieza de nuevo"));
      g_ms += 100000; trabaja_todo(5);
      CHECK(estado(k2) == GD_HECHA && busca(info(k2).ruta)->n == sizeof g_pequeno); }
    g_rangos = 1;
    /* ---- errores */
    { uint32_t k = gd_anade("https://ej.com/no-existe.iso"); trabaja_todo(3);
      CHECK(estado(k) == GD_ERROR && strstr(info(k).err, "404") && !busca("/usuario/Descargas/no-existe.iso"));
      uint32_t k2 = gd_anade("https://ej.com/mas/grande.zip"); g_cae = 2;
      CHECK(gd_trabaja() == 1 && estado(k2) == GD_ESPERA && strstr(info(k2).err, "tiempo agotado") && gd_trabaja() == 0);   /* espera antes de reintentar */
      g_ms += 3000; CHECK(gd_trabaja() == 1 && estado(k2) == GD_ESPERA);
      g_ms += 10000; trabaja_todo(10);
      CHECK(estado(k2) == GD_HECHA && busca(info(k2).ruta)->n == GRANDE);
      uint32_t k3 = gd_anade("https://ej.com/caida/grande.zip"); g_cae = 99;
      for (int v = 0; v < 6; v++) { gd_trabaja(); g_ms += 60000; }
      CHECK(estado(k3) == GD_ERROR && strstr(info(k3).err, "Sin conexi"));
      g_cae = 0; CHECK(gd_reanuda(k3) == 0 && trabaja_todo(10) >= 3 && estado(k3) == GD_HECHA);   /* Reintentar */
      /* cancelar a medias */
      uint32_t k4 = gd_anade("https://ej.com/cancela/grande.zip"); gd_trabaja();
      char pp[300]; snprintf(pp, sizeof pp, "%s.part", info(k4).ruta);
      CHECK(busca(pp) && gd_cancela(k4) == 0 && !busca(pp) && estado(k4) == GD_CANCELADA && gd_trabaja() == 0);
      int antes = gd_n(); int q = gd_limpia();
      CHECK(q >= 1 && gd_n() == antes - q);
      struct gd_info x; CHECK(gd_info_i(0, &x) == 0 && gd_info_i(gd_n(), &x) != 0); }
    printf("   %d estados guardados\n", g_guardados);
    TEST_MAIN_END("gestor_733");
}
