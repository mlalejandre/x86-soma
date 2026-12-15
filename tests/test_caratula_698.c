/* SOMA_698_CARATULAS: el indice de caratulas, la cache que no bloquea, la reduccion y las descargas de libretro-thumbnails, con
 * un sistema de archivos, un decodificador y una red falsos (el de verdad decodifica en imgdec, ring 3). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "jt_caratula.h"
#include "juegoteca.h"

static int checks, fails;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)

/* ---- archivos en memoria */
struct arch { char ruta[300]; uint8_t *d; uint32_t n; };
static struct arch A[256]; static int NA;
static struct arch *busca(const char *r) { for (int i = 0; i < NA; i++) if (!strcmp(A[i].ruta, r)) return &A[i]; return 0; }
static void pon(const char *r, const uint8_t *d, uint32_t n) { struct arch *a = busca(r); if (!a) { a = &A[NA++]; snprintf(a->ruta, sizeof a->ruta, "%s", r); } else free(a->d); a->d = malloc(n); memcpy(a->d, d, n); a->n = n; }
/* una "imagen": la cabecera PNG, ancho, alto y un color */
static uint32_t img(uint8_t *o, int w, int h, uint32_t col) { static const uint8_t M[8] = { 0x89, 'P', 'N', 'G', 13, 10, 26, 10 }; memcpy(o, M, 8); o[8] = (uint8_t)w; o[9] = (uint8_t)(w >> 8); o[10] = (uint8_t)h; o[11] = (uint8_t)(h >> 8); memcpy(o + 12, &col, 4); return 16; }
static void pon_img(const char *r, int w, int h, uint32_t col) { uint8_t b[16]; pon(r, b, img(b, w, h, col)); }

static int g_tams;                                                       /* SOMA_732: cuantas veces se pregunta al disco */
static int64_t f_tam(const char *r) { g_tams++; struct arch *a = busca(r); return a ? (int64_t)a->n : -1; }
static int f_trozo(const char *r, uint64_t off, uint8_t *b, uint32_t n) { struct arch *a = busca(r); if (!a || off + n > a->n) return -1; memcpy(b, a->d + off, n); return 0; }
static int g_decs, g_maxw;
static int f_dec(const uint8_t *d, uint32_t n, int mw, int mh, uint32_t **px, int *w, int *h)
{
    (void)mh; g_decs++; g_maxw = mw;
    if (n < 16 || d[0] != 0x89 || d[1] != 'P') return -1;
    int W = d[8] | d[9] << 8, H = d[10] | d[11] << 8; uint32_t col; memcpy(&col, d + 12, 4);
    if (W <= 0 || H <= 0) return -1;
    *px = malloc((size_t)W * H * 4); for (int i = 0; i < W * H; i++) (*px)[i] = col;
    *w = W; *h = H; return 0;
}
static void f_lib_img(uint32_t *p) { free(p); }
static char g_urls[40][600]; static int g_nurl;
static struct { const char *url; int w, h; int html; } WEB[8]; static int NWEB; static int g_libretro_caido;   /* SOMA_725 */
static int g_cortes, g_ndesc;                                       /* SOMA_834: las proximas g_cortes peticiones no llegan a ningun servidor */
static int f_desc(const char *url, uint8_t **d, uint32_t *n)
{
    g_ndesc++;
    if (g_nurl < 40) snprintf(g_urls[g_nurl++], 600, "%s", url);
    if (g_cortes > 0) { g_cortes--; return -2; }
    if (g_libretro_caido == 2 || (g_libretro_caido && strstr(url, "thumbnails.libretro.com"))) return -2;   /* SOMA_725: ese servidor no contesta */
    for (int i = 0; i < NWEB; i++) if (!strcmp(WEB[i].url, url)) {
        *d = malloc(64);
        if (WEB[i].html) { memcpy(*d, "<html>no</html>", 15); *n = 15; } else *n = img(*d, WEB[i].w, WEB[i].h, 0xFF336699u);
        return 0;
    }
    return -1;
}
static char g_dirs[10][200]; static int g_ndir;
static int g_escribe_mal;                                          /* SOMA_735: la carpeta no deja escribir */
static int f_escribe(const char *r, const uint8_t *d, uint32_t n) { if (g_escribe_mal == 1 || (g_escribe_mal == 2 && !strncmp(r, "/usuario/roms/", 14))) return -1; pon(r, d, n); return 0; }   /* SOMA_737: 2 = solo la carpeta de ROM */
static int f_carpeta(const char *r) { int i; for (i = 0; i < g_ndir; i++) if (!strcmp(g_dirs[i], r)) return 0; if (g_ndir < 10) snprintf(g_dirs[g_ndir++], 200, "%s", r); return 0; }
static int g_res;
static void *f_res(uint32_t n) { g_res++; return malloc(n ? n : 1); }
static void f_lib(void *p) { if (p) g_res--; free(p); }
static const struct jtc_ops OPS = { f_tam, f_trozo, f_dec, f_lib_img, f_desc, f_escribe, f_carpeta, f_res, f_lib, 0, 0, 0, 0 };
/* SOMA_760_CARATULAS_YA: con album (anadir al final de un archivo) y cuantas veces se pregunta por cada ruta */
static int g_tams_de(const char *pref);
static char g_tam_ruta[64][200]; static int g_ntam;
static int64_t f_tam2(const char *r) { if (g_ntam < 64) snprintf(g_tam_ruta[g_ntam++], 200, "%s", r); return f_tam(r); }
static int g_tams_de(const char *pref) { int n = 0; for (int i = 0; i < g_ntam; i++) n += !strncmp(g_tam_ruta[i], pref, strlen(pref)); return n; }
static int f_anade(const char *r, const uint8_t *d, uint32_t n)
{
    struct arch *a = busca(r); uint32_t v = a ? a->n : 0;
    uint8_t *x = malloc(v + n); if (a) memcpy(x, a->d, v); memcpy(x + v, d, n); pon(r, x, v + n); free(x); return 0;
}
static const struct jtc_ops OPS_ALB = { f_tam2, f_trozo, f_dec, f_lib_img, f_desc, f_escribe, f_carpeta, f_res, f_lib, 0, 0, f_anade, 0 };

static void trabaja_todo(void) { for (int i = 0; i < 20000 && jtc_trabaja(); i++) {} }   /* SOMA_834: tandas de miles */

int main(void)
{
    jtc_pon_ops(&OPS);
    int sonic = jt_busca(JT_MD, "Sonic the Hedgehog"), mslug = jt_busca(JT_NG, "Metal Slug");
    CK(sonic >= 0 && mslug >= 0, "el catalogo");
    /* ---- el indice */
    CK(jtc_es_imagen("/a/b.PNG") && jtc_es_imagen("x.jpeg") && jtc_es_imagen("x.webp") && !jtc_es_imagen("x.md") && !jtc_es_imagen("png"), "imagenes por extension");
    CK(!jtc_anade("/usuario/fotos/Sonic the Hedgehog.png", 0), "una foto cualquiera no es una caratula");
    CK(jt_consola_por_carpeta("/m/roms/caratulas/Sega - Mega Drive - Genesis/x.png") == JT_MD && jt_consola_por_carpeta("/r/Nintendo - Super Nintendo Entertainment System/Named_Boxarts/x.png") == JT_SNES
       && jt_consola_por_carpeta("/r/Nintendo - Nintendo Entertainment System/x.png") == JT_NES && jt_consola_por_carpeta("/r/neogeo/x.png") == JT_NG
       && jt_consola_por_carpeta("/r/Sega - Master System - Mark III/x.png") == JT_SMS && jt_consola_por_carpeta("/r/Atari - 2600/x.png") == JT_A26
       && jt_consola_por_carpeta("/r/fotos/x.png") == -1 && jt_consola_por_carpeta("/megadrive/snes/x.png") == JT_SNES, "la consola por la carpeta (la mas cercana)");
    pon_img("/modelos/roms/caratulas/Sega - Mega Drive - Genesis/Sonic The Hedgehog (USA, Europe).png", 300, 420, 0xFF0000FFu);
    CK(jtc_anade("/modelos/roms/caratulas/Sega - Mega Drive - Genesis/Sonic The Hedgehog (USA, Europe).png", 0), "una de libretro");
    CK(!jtc_anade("/modelos/roms/caratulas/Sega - Mega Drive - Genesis/Sonic The Hedgehog (USA, Europe).png", 0), "una sola vez");
    pon_img("/usuario/roms/covers/mslug.jpg", 200, 300, 0xFFFF0000u);
    CK(jtc_anade("/usuario/roms/covers/mslug.jpg", 0) && jtc_n() == 2, "por su nombre de MAME, sin carpeta de consola");
    CK(jtc_busca(JT_MD, sonic, 0) == 0, "Sonic por el catalogo");
    CK(jtc_busca(JT_NG, mslug, 0) == 1, "Metal Slug, de cualquier consola");
    CK(jtc_busca(JT_SNES, sonic, 0) == -1, "no en otra consola");
    pon_img("/modelos/roms/caratulas/snes/Mi Juego Casero (PD).png", 256, 224, 0xFF00FF00u);
    jtc_anade("/modelos/roms/caratulas/snes/Mi Juego Casero (PD).png", 0);
    CK(jtc_busca(JT_SNES, -1, "/modelos/roms/snes/Mi juego casero.sfc") == 2, "una de fuera del catalogo, por el nombre de la ROM");
    pon_img("/usuario/roms/Otro.png", 100, 140, 0xFF00FFFFu); pon((const char *)"/usuario/roms/Otro.md", (const uint8_t *)"x", 1);
    int otro = jtc_busca(JT_MD, -1, "/usuario/roms/Otro.md");
    CK(otro == 3 && !strcmp(jtc_ruta(otro), "/usuario/roms/Otro.png"), "al lado de la ROM, con su nombre");
    CK(jtc_busca(JT_MD, -1, "/usuario/roms/Otro.md") == 3 && jtc_n() == 4, "y no se repite");
    /* SOMA_732_ARRANQUE: una ROM sin imagen al lado se mira en el disco una sola vez (antes, en cada cambio del indice) */
    { g_tams = 0; jtc_busca(JT_MD, -1, "/usuario/roms/Sin Caja.md"); int t1 = g_tams;
      for (int i = 0; i < 50; i++) jtc_busca(JT_MD, -1, "/usuario/roms/Sin Caja.md");
      CK(t1 > 0 && g_tams == t1, "SOMA_732: sin imagen al lado, se pregunta al disco una sola vez"); }
    /* SOMA_732_CARATULA_MANUAL: la elegida a mano gana a la de libretro, aunque llegue despues */
    pon_img("/usuario/roms/caratulas/mias/md/Sonic the Hedgehog.png", 100, 140, 0xFF123456u);
    CK(jtc_es_mia_ruta("/usuario/roms/caratulas/mias/md/Sonic the Hedgehog.png") && !jtc_es_mia_ruta("/usuario/roms/caratulas/md/x.png") && !jtc_es_mia_ruta("/m/miasx/a.png"), "SOMA_732: las mias, por su carpeta");
    { int k = jtc_anade("/usuario/roms/caratulas/mias/md/Sonic the Hedgehog.png", 0) ? jtc_n() - 1 : -1;
      CK(k >= 0 && jtc_es_mia(k) && jtc_busca(JT_MD, sonic, 0) == k, "SOMA_732: la mia gana a la de libretro");
      CK(jtc_busca(JT_MD, -1, "/usuario/roms/megadrive/Sonic the Hedgehog.md") == k, "SOMA_732: tambien por el nombre de la ROM"); }
    /* ---- encajar y reducir */
    int dw, dh;
    jtc_encaja(300, 420, 156, 200, &dw, &dh); CK(dw == 156 && dh == 200, "una caja casi de la forma de la tarjeta la llena");
    jtc_encaja(512, 360, 156, 200, &dw, &dh); CK(dw == 156 && dh == 109, "una caja apaisada (Super Nintendo americana) cabe entera");
    jtc_encaja(100, 500, 156, 200, &dw, &dh); CK(dh == 200 && dw == 40, "una muy alta");
    { uint32_t s[16], d[4]; for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) s[y * 4 + x] = (x + y) & 1 ? 0xFFFFFFFFu : 0xFF000000u;
      jtc_escala(s, 4, 4, d, 2, 2); CK(d[0] == 0xFF7F7F7Fu && d[3] == 0xFF7F7F7Fu, "media por areas");
      uint32_t t = 0x00FFFFFFu; jtc_escala(&t, 1, 1, d, 1, 1); CK(d[0] == 0xFF0B0F17u, "lo transparente, sobre el fondo de las tarjetas");
      uint32_t u[2] = { 0xFF102030u, 0xFF405060u }; uint32_t v[4]; jtc_escala(u, 2, 1, v, 4, 1); CK(v[0] == u[0] && v[1] == u[0] && v[2] == u[1], "al ampliar, el mas cercano"); }
    /* ---- la cache, sin bloquear */
    int iw = 0, ih = 0;
    jtc_cuadro();
    CK(!jtc_imagen(0, 156, 200, &iw, &ih) && jtc_estado(0, 156, 200) == JTC_PIDE && jtc_pendiente(), "se pide y se sigue pintando");
    CK(g_decs == 0, "sin decodificar en el hilo de la ventana");
    CK(jtc_trabaja() && jtc_estado(0, 156, 200) == JTC_LISTA && jtc_nuevo() && !jtc_nuevo() && g_maxw == 156, "el trabajo la decodifica (en imgdec) y avisa una vez");
    const uint32_t *p = jtc_imagen(0, 156, 200, &iw, &ih);
    CK(p && iw == 156 && ih == 200 && p[0] == 0xFF0000FFu && p[156 * 200 - 1] == 0xFF0000FFu, "ya reducida a la tarjeta");
    CK(!jtc_imagen(0, 280, 364, &iw, &ih) && (trabaja_todo(), jtc_imagen(0, 280, 364, &iw, &ih)) && iw == 280, "la grande de la ficha, aparte");
    pon((const char *)"/modelos/roms/caratulas/snes/rota.png", (const uint8_t *)"\x89PNGrota", 8); jtc_anade("/modelos/roms/caratulas/snes/rota.png", 0);
    int rota = jtc_n() - 1; jtc_imagen(rota, 156, 200, &iw, &ih); trabaja_todo();
    CK(jtc_estado(rota, 156, 200) == JTC_MAL && !jtc_imagen(rota, 156, 200, &iw, &ih) && !jtc_pendiente(), "una que no se puede leer no se vuelve a intentar");
    /* llena la cache en un mismo cuadro: no se saca nada que se este pintando */
    jtc_cuadro();
    int vistas = 0, b0 = jtc_n();                                         /* SOMA_732: desde la primera de estas */
    for (int k = 0; k < JTC_CACHE + 10; k++) { char r[80]; snprintf(r, sizeof r, "/r/caratulas/md/j%d.png", k); pon_img(r, 10, 10, 0xFF000000u + (uint32_t)k); jtc_anade(r, 0); }
    for (int k = 0; k < JTC_CACHE + 10; k++) { jtc_imagen(b0 + k, 156, 200, &iw, &ih); }
    for (int k = 0; k < JTC_CACHE + 10; k++) vistas += jtc_estado(b0 + k, 156, 200) == JTC_PIDE;
    CK(vistas == JTC_CACHE, "en un cuadro, como mucho las que caben");
    trabaja_todo(); jtc_cuadro();
    jtc_imagen(b0 + JTC_CACHE + 5, 156, 200, &iw, &ih);
    CK(jtc_estado(b0 + JTC_CACHE + 5, 156, 200) == JTC_PIDE, "en el cuadro siguiente se saca la menos usada");
    trabaja_todo();
    /* ---- libretro */
    { char o[600];
      CK(jtc_url(JT_MD, "Sonic The Hedgehog (USA, Europe)", o, sizeof o) && !strcmp(o, "https://thumbnails.libretro.com/Sega%20-%20Mega%20Drive%20-%20Genesis/Named_Boxarts/Sonic%20The%20Hedgehog%20%28USA%2C%20Europe%29.png"), o);
      jtc_nombre_libretro("Ys: The Vanished Omens / A&B?", o, sizeof o); CK(!strcmp(o, "Ys_ The Vanished Omens _ A_B_"), o); }
    jtc_vacia();
    CK(jtc_n() == 0 && jtc_estado(0, 156, 200) == JTC_NADA, "vaciar el indice vacia la cache");
    WEB[0].url = "https://thumbnails.libretro.com/Sega%20-%20Mega%20Drive%20-%20Genesis/Named_Boxarts/Sonic%20The%20Hedgehog%20%28USA%2C%20Europe%29.png"; WEB[0].w = 512; WEB[0].h = 700;
    WEB[1].url = "https://thumbnails.libretro.com/SNK%20-%20Neo%20Geo/Named_Boxarts/Metal%20Slug%20-%20Super%20Vehicle-001.png"; WEB[1].html = 1;
    NWEB = 2;
    CK(jtc_descarga_pide(JT_MD, sonic, 0, 0) && !jtc_descarga_pide(JT_MD, sonic, 0, 0), "a la cola, una vez");
    CK(jtc_descarga_pide(JT_NG, mslug, 0, 0), "otra");
    int h, t, b; jtc_descarga_estado(&h, &t, &b); CK(h == 0 && t == 2, "dos en cola");
    g_nurl = 0; trabaja_todo(); jtc_descarga_estado(&h, &t, &b);
    CK(h == 2 && t == 2 && b == 1, "una encontrada, otra no");
    const char *gs = "/usuario/roms/caratulas/md/Sonic The Hedgehog (USA, Europe).png";
    CK(busca(gs) && jtc_n() == 1 && !strcmp(jtc_ruta(0), gs) && jtc_busca(JT_MD, sonic, 0) == 0, "se guarda en /usuario/roms/caratulas/md y entra en el indice");
    CK(g_ndir == 3 && !strcmp(g_dirs[2], "/usuario/roms/caratulas/md"), "con sus carpetas");
    CK(!busca("/usuario/roms/caratulas/ng/Metal Slug - Super Vehicle-001.png"), "lo que no es un PNG no se guarda");
    { int exacta = 0, adivina = 0;                                   /* SOMA_714: el catalogo sabe su nombre: no hay que adivinarlo */
      for (int i = 0; i < g_nurl; i++) { if (strstr(g_urls[i], "Sonic%20The%20Hedgehog%20%28USA%2C%20Europe%29")) exacta++; if (strstr(g_urls[i], "Sonic%20the%20Hedgehog%20%28USA%29")) adivina++; }
      CK(exacta == 1 && !adivina, "su nombre exacto del catalogo, sin probar otros"); }
    /* con la ROM: su nombre es el de No-Intro */
    WEB[2].url = "https://thumbnails.libretro.com/Nintendo%20-%20Super%20Nintendo%20Entertainment%20System/Named_Boxarts/Juego%20Raro%20%28Japan%29%20%28Rev%201%29.png"; WEB[2].w = 300; WEB[2].h = 200; NWEB = 3;
    g_nurl = 0; jtc_descarga_pide(JT_SNES, -1, "/usb/x/Juego Raro (Japan) (Rev 1).sfc", "Juego Raro"); trabaja_todo();
    CK(g_nurl <= 2 && busca("/usuario/roms/caratulas/snes/Juego Raro (Japan) (Rev 1).png"), "por el nombre de la ROM, a la primera (SOMA_735: en los dos servidores)");
    jtc_descarga_estado(&h, &t, &b); CK(h == 1 && t == 1 && b == 1, "una tanda nueva empieza de cero");
    jtc_descarga_pide(JT_SNES, -1, "", "Nada"); jtc_descarga_pide(JT_SNES, -1, "", "Nada 2"); jtc_descarga_cancela();
    jtc_descarga_estado(&h, &t, &b); CK(h == t && !jtc_pendiente(), "cancelar");
    /* SOMA_725_CONSOLAS_REVISION: si thumbnails.libretro.com no contesta, el mismo archivo desde su repositorio de GitHub */
    { char o[600];
      CK(jtc_url_en(JT_MD, "Sonic The Hedgehog (USA, Europe)", 1, o, sizeof o) && !strcmp(o, "https://raw.githubusercontent.com/libretro-thumbnails/Sega_-_Mega_Drive_-_Genesis/master/Named_Boxarts/Sonic%20The%20Hedgehog%20%28USA%2C%20Europe%29.png"), o);
      WEB[3].url = "https://raw.githubusercontent.com/libretro-thumbnails/Nintendo_-_Super_Nintendo_Entertainment_System/master/Named_Boxarts/Otro%20Raro%20%28Japan%29.png"; WEB[3].w = 300; WEB[3].h = 200; NWEB = 4;
      g_libretro_caido = 1; g_nurl = 0; int h2, t2, b2;
      jtc_descarga_pide(JT_SNES, -1, "/usb/x/Otro Raro (Japan).sfc", "Otro Raro"); trabaja_todo(); jtc_descarga_estado(&h2, &t2, &b2);
      CK(b2 == 1 && busca("/usuario/roms/caratulas/snes/Otro Raro (Japan).png") && g_nurl == 2 && strstr(g_urls[1], "raw.githubusercontent.com"), "libretro no contesta: de GitHub");
      g_nurl = 0; jtc_descarga_pide(JT_SNES, -1, "/usb/x/Otro Raro (Japan).sfc", "Otro Raro 2"); trabaja_todo();
      CK(g_nurl >= 1 && strstr(g_urls[0], "raw.githubusercontent.com"), "y en la tanda siguiente se empieza por el que contesta");
      CK(!jtc_descarga_sin_red(), "hay red");
      g_libretro_caido = 2; g_nurl = 0; jtc_descarga_pide(JT_SNES, -1, "", "Sin Red"); trabaja_todo(); jtc_descarga_estado(&h2, &t2, &b2);
      CK(jtc_descarga_sin_red() && b2 == 0 && g_nurl == 6, "sin ningun servidor: se dice tras 3 intentos (SOMA_834), y sin probar los otros nombres");
      g_libretro_caido = 0; }
    /* SOMA_834_CARATULAS_TODAS: un corte de red a mitad no para la tanda (antes, dos fallos seguidos y "no hay conexion" para todas
     * las que quedaban: se paraba sola en 400-500); una consola con 3000 juegos entra entera en la cola; una caida larga si para */
    { int h4, t4, b4;
      jtc_vacia(); jtc_descarga_cancela(); trabaja_todo();
      jtc_descarga_pide(JT_MD, sonic, 0, 0); jtc_descarga_pide(JT_SNES, -1, "/usb/x/Juego Raro (Japan) (Rev 1).sfc", "Juego Raro");
      g_cortes = 4; trabaja_todo(); jtc_descarga_estado(&h4, &t4, &b4);
      CK(b4 == 2 && h4 == 2 && t4 == 2 && !jtc_descarga_sin_red(), "un corte: las dos se encuentran al reintentar, y la cuenta no cambia");
      int pedidas = 0; char rom[64];
      for (int i = 0; i < 3000; i++) { snprintf(rom, sizeof rom, "/usb/x/Prueba %d (Japan).sfc", i); pedidas += jtc_descarga_pide(JT_SNES, -1, rom, ""); }
      jtc_descarga_estado(&h4, &t4, &b4);
      CK(pedidas == 3000 && t4 == 3000, "3000 juegos en la cola (antes, 2048)");
      g_cortes = 2; g_ndesc = 0; trabaja_todo(); jtc_descarga_estado(&h4, &t4, &b4);
      CK(h4 == 3000 && t4 == 3000 && !jtc_descarga_sin_red() && g_ndesc >= 3000, "las 3000 se prueban, aunque al principio falle la red");
      jtc_descarga_cancela(); trabaja_todo();
      for (int i = 0; i < 40; i++) { snprintf(rom, sizeof rom, "/usb/x/Caida %d (Japan).sfc", i); jtc_descarga_pide(JT_SNES, -1, rom, ""); }
      g_libretro_caido = 2; g_ndesc = 0; trabaja_todo(); jtc_descarga_estado(&h4, &t4, &b4);
      CK(jtc_descarga_sin_red() && h4 == t4 && t4 == 40 && g_ndesc <= 2 * 8 + 2, "caida larga: tras 8 juegos seguidos sin red se para, y se dice");
      g_libretro_caido = 0;
      jtc_vacia(); int dentro = 0; char ru[96];                     /* el indice: mas de 16384 caratulas (antes, el tope) */
      for (int i = 0; i < 20000; i++) { snprintf(ru, sizeof ru, "/usuario/roms/caratulas/snes/Juego Numero %d (USA).png", i); dentro += jtc_anade(ru, 1); }
      CK(dentro == 20000 && jtc_n() == 20000, "20000 caratulas en el indice (antes, 16384)");
      jtc_vacia(); }
    /* SOMA_735_CARATULAS: libretro contesta sin la imagen (404, o una pagina con 200): se mira GitHub igual */
    { int h3, t3, b3;
      WEB[4].url = "https://raw.githubusercontent.com/libretro-thumbnails/Sega_-_Mega_Drive_-_Genesis/master/Named_Boxarts/Aaahh%21%21%21%20Real%20Monsters%20%28USA%29.png"; WEB[4].w = 479; WEB[4].h = 680;
      WEB[5].url = "https://thumbnails.libretro.com/Sega%20-%20Mega%20Drive%20-%20Genesis/Named_Boxarts/Aaahh%21%21%21%20Real%20Monsters%20%28USA%29.png"; WEB[5].html = 1; NWEB = 6;
      int mons = -1; for (int i = 0; i < jt_n(); i++) { const struct jt_juego *j = jt_juego(i); if (j->consola == JT_MD && !strcmp(j->titulo, "Aaahh!!! Real Monsters")) mons = i; }
      CK(mons >= 0, "Aaahh!!! Real Monsters esta en el catalogo");
      jtc_vacia(); jtc_descarga_pide(JT_MD, sonic, 0, 0); trabaja_todo();   /* primero una de libretro: se empieza por el */
      CK(strstr(g_urls[g_nurl - 1], "thumbnails.libretro.com") != 0, "libretro contesta: se empieza por el");
      g_nurl = 0; jtc_descarga_pide(JT_MD, mons, 0, 0); trabaja_todo(); jtc_descarga_estado(&h3, &t3, &b3);
      CK(b3 == 1 && busca("/usuario/roms/caratulas/md/Aaahh!!! Real Monsters (USA).png"), "libretro da una pagina: de GitHub");
      /* y un 404 en libretro, con el archivo en GitHub */
      WEB[5].url = "nada"; jtc_vacia(); NWEB = 6;
      g_nurl = 0; jtc_descarga_pide(JT_MD, mons, 0, 0); trabaja_todo(); jtc_descarga_estado(&h3, &t3, &b3);
      CK(b3 == 1 && g_nurl <= 2, "libretro dice 404: de GitHub");
      /* bajada pero sin poder guardarla: se dice */
      jtc_vacia(); g_escribe_mal = 1;
      g_nurl = 0; jtc_descarga_pide(JT_MD, mons, 0, 0); trabaja_todo(); jtc_descarga_estado(&h3, &t3, &b3);
      CK(b3 == 0 && jtc_descarga_no_guardadas() >= 1, "bajada pero sin guardar: se cuenta");
      /* SOMA_737_CARATULAS_GUARDAR: la carpeta de ROM no deja: en /usuario/caratulas/<consola>, y entra en el indice */
      jtc_vacia(); g_escribe_mal = 2;
      g_nurl = 0; jtc_descarga_pide(JT_MD, mons, 0, 0); trabaja_todo(); jtc_descarga_estado(&h3, &t3, &b3);
      CK(b3 == 1 && jtc_descarga_en_alterna() == 1 && !jtc_descarga_no_guardadas() && busca("/usuario/caratulas/md/Aaahh!!! Real Monsters (USA).png") && jtc_busca(JT_MD, mons, 0) >= 0,
         "la carpeta de ROM no deja: en /usuario/caratulas");
      g_escribe_mal = 0; }
    /* ---- SOMA_760_CARATULAS_YA: el album */
    {   jtc_vacia(); jtc_pon_ops(&OPS_ALB); jtc_pon_miniaturas(""); jtc_pon_album("/usuario/.consolas/caratulas");
        pon_img("/r/caratulas/md/Alb Uno.png", 300, 420, 0xFF2060A0u); pon_img("/r/caratulas/md/Alb Dos.png", 512, 360, 0xFFA02060u);
        jtc_anade("/r/caratulas/md/Alb Uno.png", 0); jtc_anade("/r/caratulas/md/Alb Dos.png", 0);
        int d0 = g_decs; jtc_cuadro();
        jtc_imagen(0, 156, 200, &iw, &ih); jtc_imagen(1, 156, 200, &iw, &ih); trabaja_todo();
        struct arch *alb = busca("/usuario/.consolas/caratulas.alb"), *idx = busca("/usuario/.consolas/caratulas.idx");
        CK(g_decs == d0 + 2 && alb && idx && jtc_album_n() == 2 && idx->n == 8 + 2 * 28 && alb->n == 16 + (156 * 200 + 156 * 109) * 2u,
           "SOMA_760: la primera vez se decodifica y queda en el album (un solo archivo y su indice)");
        const uint32_t *p1 = jtc_imagen(0, 156, 200, &iw, &ih); uint32_t c1 = p1 ? p1[100] : 0;
        /* una sesion nueva: memoria vacia y el album sin cargar */
        jtc_vacia(); jtc_pon_album("/usuario/.consolas/caratulas");
        jtc_anade("/r/caratulas/md/Alb Uno.png", 0); jtc_anade("/r/caratulas/md/Alb Dos.png", 0);
        d0 = g_decs; g_ntam = 0; jtc_cuadro();
        jtc_imagen(0, 156, 200, &iw, &ih); jtc_imagen(1, 156, 200, &iw, &ih); trabaja_todo();
        const uint32_t *p2 = jtc_imagen(0, 156, 200, &iw, &ih); int iw2 = iw, ih2 = ih;
        const uint32_t *p3 = jtc_imagen(1, 156, 200, &iw, &ih);
        CK(p2 && p3 && g_decs == d0 && iw2 == 156 && ih2 == 200 && iw == 156 && ih == 109, "SOMA_760: en la sesion siguiente, del album: sin decodificar");
        CK(g_tams_de("/r/") == 0, "SOMA_760: sin preguntar al disco por la caratula original (en el pendrive era lo lento)");
        { int dr = (int)(c1 >> 16 & 255) - (int)(p2[100] >> 16 & 255), dg = (int)(c1 >> 8 & 255) - (int)(p2[100] >> 8 & 255), db = (int)(c1 & 255) - (int)(p2[100] & 255);
          CK(dr * dr + dg * dg + db * db < 3 * 8 * 8, "SOMA_760: el color, como el original (RGB565 con trama)"); }
        /* la de la lista (76 x 98) sale de la de la cuadricula, sin decodificar */
        d0 = g_decs; jtc_imagen(0, 76, 98, &iw, &ih); trabaja_todo();
        CK(jtc_imagen(0, 76, 98, &iw, &ih) && iw == 76 && ih == 98 && g_decs == d0 && jtc_album_n() == 3, "SOMA_760: la pequena, de la grande del album (y se guarda)");
        /* la grande de la ficha no va al album */
        jtc_imagen(0, 280, 364, &iw, &ih); trabaja_todo();
        CK(jtc_imagen(0, 280, 364, &iw, &ih) && jtc_album_n() == 3, "SOMA_760: la de la ficha, del original y fuera del album");
        /* un corte de luz a medias: el ultimo registro del indice cortado, y uno que apunta mas alla del album: se ignoran */
        idx = busca("/usuario/.consolas/caratulas.idx"); alb = busca("/usuario/.consolas/caratulas.alb");
        idx->n -= 10; alb->n -= 76 * 98 * 2 + 100;                        /* la ultima del indice cortada, y la de Dos sin todos sus puntos */
        jtc_vacia(); jtc_pon_album("/usuario/.consolas/caratulas"); jtc_anade("/r/caratulas/md/Alb Uno.png", 0); jtc_anade("/r/caratulas/md/Alb Dos.png", 0);
        d0 = g_decs; jtc_cuadro(); jtc_imagen(0, 156, 200, &iw, &ih); jtc_imagen(1, 156, 200, &iw, &ih); trabaja_todo();
        CK(jtc_imagen(0, 156, 200, &iw, &ih) && jtc_imagen(1, 156, 200, &iw, &ih) && g_decs == d0 + 1, "SOMA_760: lo cortado se ignora y se hace otra vez; lo demas sirve");
        CK((busca("/usuario/.consolas/caratulas.idx")->n - 8) % 28 == 0, "SOMA_760: y lo que se anade despues queda alineado");
        /* una caratula reescrita en el mismo sitio (Elegir imagen, o una descarga encima): no vuelve la vieja */
        pon_img("/r/caratulas/md/Alb Uno.png", 300, 420, 0xFF10F010u);
        jtc_olvida("/r/caratulas/md/Alb Uno.png"); jtc_cuadro();
        CK(!jtc_imagen(0, 156, 200, &iw, &ih), "SOMA_760: olvidada: se pide otra vez");
        trabaja_todo();
        p1 = jtc_imagen(0, 156, 200, &iw, &ih);
        CK(p1 && (p1[100] >> 8 & 255) > 0xD0, "SOMA_760: y sale la nueva");
        jtc_vacia(); jtc_pon_album("/usuario/.consolas/caratulas"); jtc_anade("/r/caratulas/md/Alb Uno.png", 0);
        d0 = g_decs; jtc_cuadro(); jtc_imagen(0, 156, 200, &iw, &ih); trabaja_todo(); p1 = jtc_imagen(0, 156, 200, &iw, &ih);
        CK(p1 && (p1[100] >> 8 & 255) > 0xD0 && g_decs == d0, "SOMA_760: en la sesion siguiente, la nueva (del album) y nunca la vieja");
        /* el album de cero */
        jtc_album_vacia(); trabaja_todo();
        CK(busca("/usuario/.consolas/caratulas.alb")->n == 16 && busca("/usuario/.consolas/caratulas.idx")->n == 8 && jtc_album_n() == 0, "SOMA_760: el album, de cero");
        /* prioridades: lo que se ve, despues lo de cerca, despues lo de reposo; lo de reposo no saca nada de la cache */
        jtc_vacia(); jtc_pon_album("");
        for (int k = 0; k < 6; k++) { char r[80]; snprintf(r, sizeof r, "/r/caratulas/md/p%d.png", k); pon_img(r, 10, 10, 0xFF000000u + (uint32_t)k); jtc_anade(r, 0); }
        jtc_cuadro();
        jtc_precarga(0, 156, 200, 0); jtc_precarga(1, 156, 200, 1); jtc_imagen(2, 156, 200, &iw, &ih);
        jtc_trabaja(); int e2 = jtc_estado(2, 156, 200), e1 = jtc_estado(1, 156, 200), e0 = jtc_estado(0, 156, 200);
        jtc_trabaja(); int e1b = jtc_estado(1, 156, 200), e0b = jtc_estado(0, 156, 200);
        CK(e2 == JTC_LISTA && e1 == JTC_PIDE && e0 == JTC_PIDE && e1b == JTC_LISTA && e0b == JTC_PIDE, "SOMA_760: primero lo que se ve, despues lo de cerca, despues lo de reposo");
        CK(jtc_nuevo() && (trabaja_todo(), !jtc_nuevo()), "SOMA_760: solo lo que se ve pide repintar");
        jtc_imagen(3, 156, 200, &iw, &ih); jtc_precarga(3, 156, 200, 0);
        CK(jtc_estado(3, 156, 200) == JTC_PIDE && (jtc_trabaja(), jtc_estado(3, 156, 200) == JTC_LISTA), "SOMA_760: pedida en reposo y despues vista: sube");
        /* la cache llena: lo de reposo no entra, lo de cerca si (sacando lo que lleva cuadros sin pintarse) */
        jtc_vacia(); trabaja_todo();
        for (int k = 0; k < JTC_CACHE + 3; k++) { char r[80]; snprintf(r, sizeof r, "/r/caratulas/md/q%d.png", k); pon_img(r, 10, 10, 0xFF000000u + (uint32_t)k); jtc_anade(r, 0); }
        jtc_cuadro(); for (int k = 0; k < JTC_CACHE; k++) jtc_imagen(k, 156, 200, &iw, &ih);
        trabaja_todo(); jtc_cuadro();
        jtc_precarga(JTC_CACHE, 156, 200, 0); jtc_precarga(JTC_CACHE + 1, 156, 200, 1);
        CK(jtc_estado(JTC_CACHE, 156, 200) == JTC_NADA && jtc_estado(JTC_CACHE + 1, 156, 200) == JTC_NADA, "SOMA_760: con todo recien pintado no se saca nada por adelantado");
        jtc_cuadro(); jtc_cuadro(); jtc_cuadro();
        jtc_precarga(JTC_CACHE, 156, 200, 0); jtc_precarga(JTC_CACHE + 1, 156, 200, 1);
        CK(jtc_estado(JTC_CACHE, 156, 200) == JTC_NADA && jtc_estado(JTC_CACHE + 1, 156, 200) == JTC_PIDE, "SOMA_760: unos cuadros despues, lo de cerca entra y lo de reposo no");
        /* mas memoria, mas sitio */
        int antes = jtc_cache_cabe(); jtc_pon_memoria(192u << 20);
        CK(antes == JTC_CACHE && jtc_cache_cabe() > 1000 && jtc_cache_cabe() <= JTC_CACHE_MAX, "SOMA_760: la cache crece con la memoria que se le da");
        jtc_precarga(JTC_CACHE + 2, 156, 200, 0);
        CK(jtc_estado(JTC_CACHE + 2, 156, 200) == JTC_PIDE, "SOMA_760: y con sitio libre, lo de reposo entra");
        trabaja_todo();
        /* en reposo solo del album: una que no esta no se decodifica (el original esta en carpetas enormes) ni se vuelve a pedir */
        jtc_vacia(); jtc_pon_album("/usuario/.consolas/caratulas"); pon_img("/r/caratulas/md/Reposo.png", 300, 420, 0xFF406080u); jtc_anade("/r/caratulas/md/Reposo.png", 0);
        int d1 = g_decs; g_ntam = 0;
        jtc_precarga(0, 156, 200, 0); trabaja_todo();
        CK(g_decs == d1 && g_tams_de("/r/") == 0 && jtc_estado(0, 156, 200) == JTC_NADA, "SOMA_760: en reposo, una que no esta en el album se deja (sin tocar el original)");
        jtc_precarga(0, 156, 200, 0);
        CK(jtc_estado(0, 156, 200) == JTC_NADA && !jtc_pendiente(), "SOMA_760: y no se vuelve a pedir en reposo");
        jtc_cuadro(); jtc_imagen(0, 156, 200, &iw, &ih); trabaja_todo();
        CK(g_decs == d1 + 1 && jtc_imagen(0, 156, 200, &iw, &ih), "SOMA_760: cuando se ve, si se hace (y queda en el album)"); }
    jtc_vacia();
    printf("%s  Caratulas (698): %d comprobaciones, %d fallos\n", fails ? "MAL" : "ok", checks, fails);
    return fails ? 1 : 0;
}
