/* SOMA_1410_NEOGEO_MOTOR: el motor de los juegos de Neo Geo, sus plantillas y lo que se hace sin programar (neo_dat.c, neo_son.c). Cada plantilla se crea,
 * se monta y se juega en el emulador, con la BIOS de SOMA; los errores de los archivos de personajes, niveles y sonido, con su linea; la conversion de
 * colores y de WAV; y archivos estropeados al azar. */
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
static void anda(uint32_t m, int n) { static int16_t s[8192]; N->mandos[0] = (uint16_t)m; while (n--) { ng_cuadro(N); int k = ng_son_saca(&N->son, s, 4096); for (int i = 0; i < k * 2; i++) ruido += (uint32_t)abs(s[i]) > 300; } }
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

/* ---- una voz: lo que oiria la consola */
static double parecido(const uint8_t *a, int pag, const double *x, int n)
{
    static const int P[49] = { 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552 }, S[8] = { -1, -1, -1, -1, 2, 5, 7, 9 };
    int ac = 0, st = 0; double e = 0, s = 0; for (int i = 0; i < pag * 512 && i < n; i++) { int q = i & 1 ? a[i / 2] & 15 : a[i / 2] >> 4, d = (2 * (q & 7) + 1) * P[st] / 8; ac += q & 8 ? -d : d; if (ac > 2047 || ac < -2048) return 0; st += S[q & 7]; if (st < 0) st = 0; if (st > 48) st = 48; double z = x[i] / 16 - ac; e += z * z; s += x[i] / 16 * x[i] / 16; }
    return s / (e + 1);
}
struct malo { const char *r, *a, *b, *q; };
static const struct malo MAL[] = {
    { "personajes/heroe.txt", "comportamiento: jugador", "comportamiento: jugon", "personajes/heroe.txt, l\303\255nea 3: no conozco el comportamiento jugon" }, { "personajes/heroe.txt", "graficos/heroe.png", "graficos/nadie.png", "no encuentro la imagen graficos/nadie.png" },
    { "personajes/heroe.txt", "cuadro: 32x32", "cuadro: 30x32", "de 16 en 16" }, { "personajes/heroe.txt", "cuadro: 32x32", "cuadro: 48x32", "no se puede partir" }, { "personajes/heroe.txt", "0*120 1*6", "0*120 9*6", "usa el dibujo 9 y en la imagen hay 8" }, { "personajes/heroe.txt", "anim anda", "anim corre", "no conozco la animaci\303\263n corre" },
    { "personajes/heroe.txt", "dispara: bola", "dispara: bala", "no hay ning\303\272n personaje que se llame bala" }, { "personajes/heroe.txt", "suena salta: salto", "suena salta: brinco", "no hay ning\303\272n efecto que se llame brinco" }, { "personajes/heroe.txt", "vida: 3", "vida: 300", "vida va de 1 a 120" }, { "personajes/heroe.txt", "velocidad: 2", "velosidad: 2", "no entiendo esta l\303\255nea" },
    { "proyecto.txt", "niveles: campo", "niveles: campos campo", "niveles/campos.txt: no encuentro" }, { "proyecto.txt", "personajes: heroe", "personajes: h\303\251roe heroe", "ese nombre no vale" }, { "proyecto.txt", "canciones: portada", "canciones: portda portada", "no encuentro la canci\303\263n sonido/portda.txt" },
    { "niveles/campo.txt", "mapa: 112x14", "mapa: 113x14", "esta fila del mapa tiene 112 casillas y tendr\303\255an que ser 113" }, { "niveles/campo.txt", "mapa: 112x14", "mapa: 112x15", "mapa" }, { "niveles/campo.txt", "objeto heroe", "objeto herue", "no hay ning\303\272n personaje que se llame herue" }, { "niveles/campo.txt", "6=tablon", "6=tabla", "no conozco el tipo de casilla tabla" }, { "niveles/campo.txt", "musica: campo", "musica: rock", "ninguna canci\303\263n que se llame rock" }, { "niveles/campo.txt", " 8 ", "88 ", "usa la casilla 88 y el dibujo tiene 32" },
    { "sonido/efectos.txt", "salto: ssg largo", "salto: ssg corto", "sonido/efectos.txt, l\303\255nea 2: no hay ning\303\272n instrumento de esa clase que se llame corto (hay: pulso" }, { "sonido/efectos.txt", "g4*12", "h4*12", "no entiendo esto: h4*12" }, { "sonido/instrumentos.txt", "voz bombo: sonido/bombo.wav", "voz bombo: sonido/efectos.txt", "no es un WAV" }, { "sonido/instrumentos.txt", "  1 0 28 31", "  1 0 28 41", "se sale" },
    { "sonido/campo.txt", "patron A 64", "patron A 65", "el nombre" }, { "sonido/campo.txt", "bombo ", "bonbo ", "no hay ninguna voz que se llame bonbo" }, { "sonido/campo.txt", "orden: A A B", "orden: A C B", "no hay ning\303\272n patr\303\263n C" }, { "sonido/campo.txt", "g-5 ", "g-9 ", "no entiendo esta nota: g-9" },
    { "codigo/principal.ns", "juego_completo()", "juego_completo(1)", "sobran argumentos" } };
static uint32_t azar(uint32_t *s) { *s = *s * 1103515245u + 12345u; return (*s >> 16) & 0x7FFF; }

int main(void)
{
    setvbuf(stdout, 0, _IONBF, 0); N = calloc(1, sizeof *N); ng_bios_soma(bios, sfix);
    {   /* lo empaquetado es lo que hay en src/apps/neo_motor */
        vacia(); CK(!neo_proy_nuevo(&ES, "%NOMBRE%", "plataformas", &R, E, sizeof E), "nuevo: %s", E); int iguales = 0;
        for (int i = 0; i < NF; i++) { char b[200]; for (int k = 0; k < 2; k++) { snprintf(b, sizeof b, "src/apps/neo_motor/%s%s", k ? "" : "plataformas/", F[i].nom); FILE *f = fopen(b, "rb"); if (!f) continue; static uint8_t t[200000]; size_t n = fread(t, 1, sizeof t, f); fclose(f); CK(n == F[i].n && !memcmp(t, F[i].d, n), "%s no esta al dia: python3 tools/neo_plantilla_hace.py", b); iguales++; } }
        CK(iguales == NF && NF > 40, "faltan archivos: %d de %d", iguales, NF);
        CK(neo_proy_nuevo(&ES, "X", "ajedrez", &R, E, sizeof E) && strstr(E, "Hay plataformas, naves"), "plantilla que no hay: %s", E);
    }
    /* ---------------- plataformas */
    if (nuevo("plataformas")) {
        CK(R.cambios == 1 && strstr(T("salida/datos.ns"), "NIVELES: const Nivel[]") && strstr(T("salida/informe.txt"), "Voces (V1)"), "avisos: %u\n%s", R.cambios, T("salida/informe.txt"));
        if (arranca(0)) {
            anda(0, 200); CK(ng_lee8(N, 0x10FD80) & 0x80 && ruido > 1000, "el titulo, con su musica (%u)", ruido); foto("1410_titulo"); anda(NG_START, 6); anda(0, 140);
            int x = JX(), y = JY(); CK(x == 32 && y == 160 && colores() > 25, "el nivel: %d,%d, %d colores", x, y, colores()); foto("1410_campo");
            anda(NG_DCHA, 30); CK(JX() >= x + 55 && JX() <= x + 62, "anda: %d -> %d", x, JX());
            anda(NG_A, 14); int a = JY(); CK(a < y - 40, "salta: %d -> %d", y, a); anda(0, 60); CK(JY() == y, "y cae al suelo: %d", JY());
            anda(NG_B, 2); anda(0, 60); CK(PUNTOS() == 100, "la bola mata al primer baboso: %u puntos", PUNTOS());
            uint32_t v0 = pv(rv("jugador", 0, 4) + 24, 1); anda(NG_DCHA, 130); anda(0, 200); CK(pv(rv("jugador", 0, 4) + 24, 1) < v0 || rv("vidas", 0, 1) < 3, "y los demas hacen dano");
            anda(NG_DCHA, 1500); CK(rv("vidas", 0, 1) < 3, "caerse quita una vida: %u", rv("vidas", 0, 1));
            CK(N->med.cuadros_mal == 0 && N->med.peor_n <= 96 && N->med.perro_max <= 7, "en ninguna linea hay mas de 96 sprites (%u), y el perro, bien (%u)", N->med.peor_n, N->med.perro_max);
            CK(rv("perdidos", 0, 2) < 40, "no pierde cuadros: %u de %u", rv("perdidos", 0, 2), rv("cuadros", 0, 2));
            int fin = 0; for (int i = 0; i < 60 && !fin; i++) { anda(NG_DCHA, 120); fin = rv("vidas", 0, 1) == 0; } anda(0, 330); CK(fin, "se acaban las vidas"); uint32_t p = PUNTOS(); anda(0, 200); CK(rv("guardado", 0, 4) == p && p > 0, "y queda el record: %u, %u", rv("guardado", 0, 4), p);
            anda(0, 2600); CK(ng_lee8(N, 0x10FD80) & 0x80, "sin jugar, la BIOS lo vuelve a empezar"); anda(NG_START, 6); anda(0, 150); CK(JX() == 32 && rv("vidas", 0, 1) == 3 && !PUNTOS(), "y otra partida");
        } else CK(0, "no carga");
        if (arranca(1)) { anda(0, 120); anda(NG_START, 6); anda(0, 60); CK(!rv("jugador", 0, 4), "en la recreativa, sin monedas no se empieza"); anda(NG_SELECT, 8); anda(0, 20); anda(NG_START, 6); anda(0, 150); CK(rv("jugador", 0, 4) && JX() == 32, "y con una moneda, si"); }
        /* cada nivel, jugado aparte, y el jefe, vencido */
        static const char *const NV[] = { "campo", "cueva", "jefe" }; for (int i = 1; i < 3; i++) { char b[40]; snprintf(b, sizeof b, "niveles: %s", NV[i]); cambia("proyecto.txt", i == 1 ? "niveles: campo cueva jefe" : "niveles: cueva", b); CK(!neo_proy_monta(&ES, 0, &R, E, sizeof E) && arranca(0), "%s", E); anda(0, 60); anda(NG_START, 6); anda(0, 200); CK(colores() > 15 && rv("vidas", 0, 1) == 3, "el nivel %s", NV[i]); snprintf(b, sizeof b, "1410_%s", NV[i]); foto(b); }
        cambia("personajes/heroe.txt", "vida: 3", "vida: 120"); cambia("personajes/bola.txt", "dano: 1", "dano: 6"); CK(!neo_proy_monta(&ES, 0, &R, E, sizeof E) && arranca(0), "%s", E); anda(0, 60); anda(NG_START, 6); anda(0, 150); uint32_t p0 = PUNTOS(); for (int i = 0; i < 60 && PUNTOS() < p0 + 5000; i++) { anda(NG_DCHA | (i & 1 ? NG_B : 0), 10); anda(NG_B, 3); anda(0, 17); anda(NG_IZQ, 4); } CK(PUNTOS() >= p0 + 5000, "el jefe cae: %u puntos", PUNTOS()); anda(0, 420); foto("1410_final"); CK(rv("vidas", 0, 1) == 3, "y llega el final");
    }
    /* ---------------- naves */
    if (nuevo("naves") && arranca(0)) {
        anda(0, 120); anda(NG_START, 6); anda(0, 200); int c0 = (int)rv("cam_x", 0, 2); anda(NG_A, 120); int c1 = (int)rv("cam_x", 0, 2); CK(c1 - c0 > 110 && c1 - c0 < 130, "la pantalla avanza sola: %d puntos en dos segundos", c1 - c0); foto("1410_naves");
        int y = JY(); anda(NG_ARRIBA, 20); CK(JY() < y - 30, "sube: %d -> %d", y, JY()); y = JY(); anda(NG_ABAJO, 10); CK(JY() > y + 15, "y baja: %d -> %d", y, JY()); anda(NG_A, 600); CK(PUNTOS() > 0, "y dispara: %u puntos", PUNTOS()); CK(!N->med.cuadros_mal, "sin pasar de 96 (%u)", N->med.peor_n);
        cambia("proyecto.txt", "niveles: rocas nodriza", "niveles: nodriza"); cambia("personajes/nave.txt", "vida: 3", "vida: 120"); cambia("personajes/nodriza.txt", "vida: 60", "vida: 10"); CK(!neo_proy_monta(&ES, 0, &R, E, sizeof E) && arranca(0), "%s", E); anda(0, 60); anda(NG_START, 6); uint32_t p0 = 0; for (int i = 0; i < 40 && p0 < 10000; i++) { anda(NG_A, 60); p0 = PUNTOS(); if (i == 18) foto("1410_nodriza"); } CK(p0 >= 10000, "la nodriza cae: %u", p0);
    }
    /* ---------------- vacio y ensamblador */
    if (nuevo("vacio")) { CK(strstr(T("salida/informe.txt"), "Ninguno") || R.cambios == 1, "avisos"); if (arranca(0)) { anda(0, 60); CK(rv("cuadros", 0, 2) > 30 && colores() > 6, "el vacio se ve"); foto("1410_vacio"); } }
    if (nuevo("ensamblador")) CK(busca("motor/motor.ns") < 0 && arranca(0), "el de ensamblador no lleva motor");
    /* ---------------- los errores */
    for (size_t i = 0; i < sizeof MAL / sizeof *MAL; i++) { vacia(); neo_proy_nuevo(&ES, "Prueba", 0, &R, E, sizeof E); cambia(MAL[i].r, MAL[i].a, MAL[i].b); int x = neo_proy_monta(&ES, 0, &R, E, sizeof E); CK(x && (strstr(E, MAL[i].q) || strstr(T("salida/errores.txt"), MAL[i].q) || !strcmp(MAL[i].q, "el nombre")), "%s: %s -> %s", MAL[i].r, MAL[i].b, E); }
    /* ---------------- los colores */
    {
        static uint32_t px[64 * 32]; struct ndat_casillas c; for (int y = 0; y < 32; y++) for (int x = 0; x < 64; x++) px[y * 64 + x] = x < 16 ? 0 : 0xFF000000u | (uint32_t)((x / 16) * 60) << 16 | (uint32_t)(y & 15) * 16 << 8;
        CK(!ndat_casillas(px, 64, 32, 1, &c) && c.n == 2 && c.w == 4 && c.h == 2 && (c.mapa[0] & 0xFFF) == 0 && c.mapa[1] == c.mapa[5] && c.mapa[1] != c.mapa[2] && c.reducidos == 6 && c.npal == 3, "junta las iguales: %u casillas, %d paletas, %d reducidas", c.n, c.npal, c.reducidos); ndat_suelta(&c);
        CK(!ndat_casillas(px, 64, 32, 0, &c) && c.n == 9, "sin juntar: %u", c.n); ndat_suelta(&c);
        uint32_t s = 7; for (int i = 0; i < 64 * 32; i++) px[i] = 0xFF000000u | azar(&s) << 9 | azar(&s); CK(!ndat_casillas(px, 64, 32, 1, &c) && c.npal <= 16 && c.n == 9, "ruido: %d paletas", c.npal); ndat_suelta(&c);
    }
    /* ---------------- un WAV */
    {
        int hz = 18518, n = 9000; uint8_t *w = calloc(1, 44 + (size_t)n * 2); static double x[9000]; memcpy(w, "RIFF    WAVEfmt ", 16); w[16] = 16; w[20] = 1; w[22] = 1; w[24] = (uint8_t)hz; w[25] = (uint8_t)(hz >> 8); w[32] = 2; w[34] = 16; memcpy(w + 36, "data", 4); w[40] = (uint8_t)(n * 2); w[41] = (uint8_t)(n * 2 >> 8); w[42] = (uint8_t)(n * 2 >> 16);
        double a = 0, b = 0.12; for (int i = 0; i < n; i++) { b -= a * 0.0144; a += b; x[i] = a * 18000; if (x[i] > 32000) x[i] = 32000; if (x[i] < -32000) x[i] = -32000; int v = (int)x[i]; w[44 + i * 2] = (uint8_t)v; w[45 + i * 2] = (uint8_t)(v >> 8); }
        uint8_t *o; const char *e; int p = nson_wav(w, 44 + (uint32_t)n * 2, &o, &e); double q = p > 0 ? parecido(o, p, x, n) : 0; CK(p == 18 && q > 100, "WAV: %d paginas, senal/ruido %.0f", p, q); free(o);
        CK(nson_wav(w, 40, &o, &e) < 0 && nson_wav((const uint8_t *)"hola", 4, &o, &e) < 0, "lo que no es un WAV"); for (uint32_t s = 5, i = 0; i < 3000; i++) { uint8_t z[60]; memcpy(z, w, 60); for (int k = 0; k < 3; k++) z[azar(&s) % 60] = (uint8_t)azar(&s); if (nson_wav(z, 44 + azar(&s) % 16, &o, &e) >= 0) free(o); } free(w);
    }
    /* ---------------- estropeados: se quejan o no, pero no se rompe nada */
    {
        static const char *const Q[] = { "personajes/heroe.txt", "personajes/jefe.txt", "niveles/jefe.txt", "niveles/campo.txt", "sonido/efectos.txt", "sonido/instrumentos.txt", "sonido/jefe.txt", "proyecto.txt" }; uint32_t s = getenv("SEMILLA") ? (uint32_t)atoi(getenv("SEMILLA")) : 1410; int V = getenv("VUELTAS") ? atoi(getenv("VUELTAS")) : 160, bien = 0;
        vacia(); neo_proy_nuevo(&ES, "Prueba", 0, &R, E, sizeof E); int ip = busca("proyecto.txt");
        for (int v = 0; v < V; v++) {
            int i = busca(Q[azar(&s) % 8]); uint8_t *era = F[i].d; uint32_t n0 = F[i].n, n = n0; uint8_t *b = malloc(n + 200); memcpy(b, era, n);
            for (int k = 1 + (int)(azar(&s) % 5); k-- && n > 30; ) { uint32_t p = azar(&s) * 7 % (n - 20), l = 1 + azar(&s) % 15; switch (azar(&s) % 4) { case 0: b[p] = (uint8_t)"0123456789*/.:=@ -()x\n#abc"[azar(&s) % 27]; break; case 1: memmove(b + p, b + p + l, n - p - l); n -= l; break; case 2: { uint32_t q = azar(&s) * 5 % (n - 20); uint8_t c[16]; memcpy(c, b + q, l); if (n + l < n0 + 180) { memmove(b + p + l, b + p, n - p); memcpy(b + p, c, l); n += l; } break; } default: b[p] = (uint8_t)azar(&s); } }
            b[n] = 0; F[i].d = b; F[i].n = n; struct nson_res so; struct ndat_res da; int x = nson_hace(&ES, F[ip].d, F[ip].n, 1, &so); if (!x) { x = ndat_hace(&ES, F[ip].d, F[ip].n, &so, 1, &da); CK((x == 0) == (da.nerr == 0), "errores: %d, %d", x, da.nerr); ndat_libera(&da); } else CK(so.nerr > 0, "errores: %d", so.nerr);
            bien += !x; nson_libera(&so); free(b); F[i].d = era; F[i].n = n0;
        }
        printf("   %d carpetas estropeadas; %d siguen valiendo\n", V, bien);
    }
    vacia(); free(N); printf("%s  Neo Geo, el motor (1410): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok", n_ck, fallos); return fallos != 0;
}
