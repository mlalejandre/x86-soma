/* SOMA_630_MONTAJE_ACABADO: el acabado del montaje (src/apps/montaje_core.c) en el anfitrion: los cuatro estilos de titulo y su
 * archivo, los creditos sin fundido, la voz en off (baja la musica y ella no se baja), la marca de normalizar y la ganancia de
 * normalizar (con ASan). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../src/apps/montaje_core.h"

static int fallos, comprob;
#define CHECK(c, ...) do { comprob++; if (!(c)) { fallos++; if (fallos < 30) { printf("  FALLO (linea %d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)
static uint32_t rnd = 630; static uint32_t al(void) { rnd = rnd * 1103515245u + 12345u; return rnd >> 8; }

int main(void)
{
    static struct mj_proy p, q; static char t1[65536], t2[65536];
    /* ---- estilos de titulo */
    CHECK(!strcmp(mj_nombre_titulo(MJ_TIT_ABAJO), "abajo") && !strcmp(mj_nombre_titulo(MJ_TIT_CENTRO), "centro"), "nombres de siempre");
    CHECK(!strcmp(mj_nombre_titulo(MJ_TIT_BANDA), "banda") && !strcmp(mj_nombre_titulo(MJ_TIT_CREDITOS), "creditos"), "nombres nuevos");
    CHECK(!strcmp(mj_nombre_titulo(99), "abajo") && !strcmp(mj_nombre_titulo(-1), "abajo"), "fuera de rango: abajo");
    mj_nuevo(&p, "Acabado");
    for (int i = 0; i < 4; i++) CHECK(mj_anade(&p, "/a.mp4", MJ_VIDEO, 10000) == 0, "anadir %d", i);
    for (int k = 0; k < MJ_TIT_N; k++) CHECK(mj_titulo(&p, (uint32_t)k, k == 3 ? "Fin|Gracias por ver" : "Hola", k) == 0, "titulo %d", k);
    for (int k = 0; k < MJ_TIT_N; k++) CHECK(p.c[k].tit_pos == k, "estilo %d guardado en el clip (%d)", k, p.c[k].tit_pos);
    CHECK(mj_titulo(&p, 0, "x", 77) == 0 && p.c[0].tit_pos == MJ_TIT_ABAJO, "estilo invalido: abajo");
    (void)mj_titulo(&p, 0, "Hola", MJ_TIT_ABAJO);
    int n1 = mj_guarda(&p, t1, sizeof t1); CHECK(n1 > 0, "guardar");
    CHECK(strstr(t1, "titulo banda Hola") && strstr(t1, "titulo creditos Fin|Gracias por ver") && strstr(t1, "titulo centro Hola"), "en el archivo:\n%s", t1);
    CHECK(mj_lee(&q, t1, (uint32_t)n1) == 0, "leer");
    for (int k = 0; k < MJ_TIT_N; k++) CHECK(q.c[k].tit_pos == k, "estilo %d leido (%d)", k, q.c[k].tit_pos);
    CHECK(!strcmp(q.c[3].titulo, "Fin|Gracias por ver"), "las lineas se conservan");
    { int n2 = mj_guarda(&q, t2, sizeof t2); CHECK(n2 == n1 && !memcmp(t1, t2, (size_t)n1), "ida y vuelta identica"); }
    { const char *mal = "montaje 1\nnombre x\nformato 1280 720 30\nclip video 10000 0 10000 /a.mp4\ntitulo diagonal Hola\n";
      CHECK(mj_lee(&q, mal, (uint32_t)strlen(mal)) != 0, "un estilo desconocido no se acepta"); }
    /* los creditos: alfa entera durante todo el clip; los demas, con fundido de entrada */
    { uint32_t s3 = mj_inicio(&p, 3), d3 = mj_dur_clip(&p.c[3]); struct mj_mom m;
      for (uint32_t t = s3; t < s3 + d3; t += 97) { mj_momento(&p, t, &m); if (m.tit == 3) CHECK(m.tit_alfa == 1000, "creditos a %u ms: alfa %u", t - s3, m.tit_alfa); }
      uint32_t s1 = mj_inicio(&p, 1); mj_momento(&p, s1 + 30, &m); CHECK(m.tit == 1 && m.tit_alfa < 1000, "centro: entra fundiendo (%u)", m.tit_alfa);
      uint32_t s2 = mj_inicio(&p, 2); mj_momento(&p, s2 + 30, &m); CHECK(m.tit == 2 && m.tit_alfa < 1000, "banda: entra fundiendo (%u)", m.tit_alfa); }
    /* ---- voz en off */
    mj_nuevo(&p, "Voz");
    CHECK(mj_anade(&p, "/mudo.mp4", MJ_VIDEO, 30000) == 0, "un clip"); p.c[0].nosnd = 1;   /* sin sonido propio: solo musica y voz */
    int km = mj_musica_pon(&p, "/m.mp3", 0, 30000), kv = mj_musica_pon(&p, "/voz.wav", 10000, 5000);
    CHECK(km == 0 && kv == 1, "musica y voz (%d %d)", km, kv);
    p.m[0].fin = p.m[0].fout = 0;
    uint32_t g_sin = mj_gan_mus(&p, 0, 12000u * 48u);
    p.m[1].voz = 1;
    uint32_t g_con = mj_gan_mus(&p, 0, 12000u * 48u), g_voz = mj_gan_mus(&p, 1, 12000u * 48u), g_lejos = mj_gan_mus(&p, 0, 25000u * 48u), g_antes = mj_gan_mus(&p, 0, 2000u * 48u);
    CHECK(g_sin > 26000u, "sin marcar voz, la musica no baja (%u)", g_sin);
    CHECK(g_con < g_sin / 2u, "con voz encima, la musica baja (%u -> %u)", g_sin, g_con);
    CHECK(g_voz > 26000u, "la voz no se baja a si misma (%u)", g_voz);
    CHECK(g_lejos > 26000u && g_antes > 26000u, "lejos de la voz, la musica entera (%u %u)", g_lejos, g_antes);
    { uint32_t prev = 0, sube = 1; for (uint32_t t = 15000; t < 15400; t += 10) { uint32_t g = mj_gan_mus(&p, 0, (uint64_t)t * 48u); if (t > 15000 && g + 50u < prev) sube = 0; prev = g; }
      CHECK(sube, "al acabar la voz, la musica vuelve en rampa (sin bajar)"); }
    p.normaliza = 1;
    int n3 = mj_guarda(&p, t1, sizeof t1); CHECK(n3 > 0 && strstr(t1, "\nvoz\n") && strstr(t1, "\nnormaliza\n"), "voz y normaliza en el archivo:\n%s", t1);
    CHECK(mj_lee(&q, t1, (uint32_t)n3) == 0 && q.nm == 2 && q.m[1].voz == 1 && q.m[0].voz == 0 && q.normaliza == 1, "leidos");
    { const char *mal = "montaje 1\nnombre x\nformato 1280 720 30\nvoz\n"; CHECK(mj_lee(&q, mal, (uint32_t)strlen(mal)) != 0, "voz sin musica antes: error"); }
    mj_nuevo(&q, "x"); CHECK(q.normaliza == 0, "un proyecto nuevo no normaliza");
    /* ---- la ganancia de normalizar */
    CHECK(mj_normaliza(0, 0) == 32768u, "silencio: tal cual");
    { uint32_t g = mj_normaliza(5193ull * 5193ull, 8000); CHECK(g >= 32700u && g <= 32840u, "ya a -16 dBFS: x1 (%u)", g); }
    { uint32_t g = mj_normaliza(2596ull * 2596ull, 6000); CHECK(g >= 65400u && g <= 65700u, "6 dB por debajo: x2 (%u)", g); }
    { uint32_t g = mj_normaliza(5193ull * 5193ull * 4ull, 30000); CHECK(g >= 16300u && g <= 16450u, "6 dB por encima: x0,5 (%u)", g); }
    { uint32_t g = mj_normaliza(1000ull * 1000ull, 20000); CHECK((uint64_t)g * 20000u / 32768u <= 29210u, "el pico no pasa de -1 dBFS (%u)", g); }
    { uint32_t g = mj_normaliza(10ull * 10ull, 12); CHECK(g == 8u * 32768u, "como mucho +18 dB (%u)", g); }
    { uint32_t g = mj_normaliza(32000ull * 32000ull, 32767); CHECK(g >= 32768u / 8u, "como poco -18 dB (%u)", g); }
    for (int it = 0; it < 20000; it++) {                              /* al azar: rms y pico coherentes */
        uint32_t pico = 1u + al() % 32767u, rms = 1u + al() % pico; uint32_t g = mj_normaliza((uint64_t)rms * rms, pico);
        CHECK(g >= 4096u && g <= 262144u, "rango %u", g);
        CHECK((uint64_t)g * pico / 32768u <= 29205u || g == 4096u, "pico %u * %u", pico, g);
        double ideal = 5193.0 / rms * 32768.0; double lim = 29204.0 * 32768.0 / pico;
        if (ideal < lim && ideal < 262144.0 && ideal > 4096.0) CHECK(fabs(g - ideal) <= ideal * 0.01 + 2, "rms %u: %u frente a %.0f", rms, g, ideal);
    }
    printf("[montaje_630] %d comprobaciones, %d fallos\n", comprob, fallos);
    return fallos ? 1 : 0;
}
