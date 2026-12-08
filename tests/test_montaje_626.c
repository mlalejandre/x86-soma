/* SOMA_626_MONTAJE_SONIDO: el sonido del montaje (src/apps/montaje_core.c) en el anfitrion: volumen y silencio por clip, fundidos de
 * las transiciones (encadenado, a negro, antichasquidos en los cortes), fundidos propios, musica con sus fundidos, en bucle y bajando
 * bajo el sonido de los clips, el limitador, que la mezcla no dependa de como se pida, el archivo, y una tanda al azar (con ASan). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/apps/montaje_core.h"

static int fallos, comprob;
#define CHECK(c, ...) do { comprob++; if (!(c)) { fallos++; if (fallos < 30) { printf("  FALLO (linea %d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)
static uint32_t rnd = 777; static uint32_t al(void) { rnd = rnd * 1103515245u + 12345u; return rnd >> 8; }

/* fuentes de mentira: cada archivo es una constante (o una rampa) durante su duracion */
static int16_t buf[2 * 65536];
static const int16_t *fuente(void *u, const char *ruta, uint64_t m, uint32_t *n)
{
    (void)u; int16_t v; uint64_t largo;
    if (strstr(ruta, "mudo")) { *n = 0; return 0; }
    if (strstr(ruta, "a.mp4")) { v = 10000; largo = 20u * MJ_HZ; }
    else if (strstr(ruta, "b.mp4")) { v = 8000; largo = 20u * MJ_HZ; }
    else if (strstr(ruta, "fuerte")) { v = 30000; largo = 20u * MJ_HZ; }
    else if (strstr(ruta, "m.mp3")) { v = 6000; largo = 5u * MJ_HZ; }
    else { v = 1000; largo = 3u * MJ_HZ; }
    if (m >= largo) { *n = 4096; return 0; }                    /* despues del final: silencio */
    uint32_t k = (uint32_t)(largo - m < 4096 ? largo - m : 4096);
    for (uint32_t i = 0; i < k; i++) { buf[2 * i] = v; buf[2 * i + 1] = (int16_t)-v; }
    *n = k; return buf;
}
static int16_t mezcla_en(const struct mj_proy *p, uint32_t ms) { int16_t o[2]; mj_mezcla(p, (uint64_t)ms * 48u, 1, o, fuente, 0); return o[0]; }
static int cerca(int a, int b, int tol) { return a - b <= tol && b - a <= tol; }

int main(void)
{
    static struct mj_proy p, q; static char t1[65536], t2[65536];
    mj_nuevo(&p, "Sonido");
    CHECK(mj_anade(&p, "/a.mp4", MJ_VIDEO, 10000) == 0, "anadir a");
    CHECK(mezcla_en(&p, 5000) == 10000, "un clip al 100 %%: %d", mezcla_en(&p, 5000));
    { int16_t o[2]; mj_mezcla(&p, 0, 1, o, fuente, 0); CHECK(o[0] == 0 && o[1] == 0, "la primera muestra, en silencio (antichasquido)"); }
    CHECK(mezcla_en(&p, 9) == 10000, "a los 9 ms ya suena entero: %d", mezcla_en(&p, 9));
    { int16_t o[2]; mj_mezcla(&p, 5000u * 48u, 1, o, fuente, 0); CHECK(o[1] == -10000, "estereo: el canal derecho va aparte (%d)", o[1]); }
    CHECK(mj_volumen(&p, 0, 50) == 0 && mezcla_en(&p, 5000) == 5000, "al 50 %%: %d", mezcla_en(&p, 5000));
    CHECK(mj_volumen(&p, 0, 200) == 0 && mezcla_en(&p, 5000) == 20000, "al 200 %%: %d", mezcla_en(&p, 5000));
    CHECK(mj_volumen(&p, 0, 0) == 0 && p.c[0].mudo && mezcla_en(&p, 5000) == 0, "silenciado: %d", mezcla_en(&p, 5000));
    CHECK(mj_volumen(&p, 0, 100) == 0 && !p.c[0].mudo && p.c[0].vol == 0 && mezcla_en(&p, 5000) == 10000, "de vuelta al 100 %%");
    CHECK(mj_volumen(&p, 0, 201) < 0 && mj_volumen(&p, 5, 50) < 0, "fuera de rango");
    CHECK(mj_fundidos(&p, 0, 1000, 2000) == 0 && cerca(mezcla_en(&p, 500), 5000, 30) && cerca(mezcla_en(&p, 9000), 5000, 30), "fundidos propios: %d %d", mezcla_en(&p, 500), mezcla_en(&p, 9000));
    mj_fundidos(&p, 0, 0, 0);
    /* encadenado de 1 s con b */
    CHECK(mj_anade(&p, "/b.mp4", MJ_VIDEO, 10000) == 0 && mj_transicion(&p, 1, MJ_T_FUNDIDO, 1000) == 0, "b con fundido");
    CHECK(cerca(mezcla_en(&p, 9500), 9000, 40), "en mitad del fundido, mitad y mitad: %d", mezcla_en(&p, 9500));
    CHECK(cerca(mezcla_en(&p, 9250), 9500, 40), "a un cuarto: %d", mezcla_en(&p, 9250));
    CHECK(mezcla_en(&p, 12000) == 8000, "despues, solo b: %d", mezcla_en(&p, 12000));
    /* a negro */
    mj_transicion(&p, 1, MJ_T_NEGRO, 1000);
    CHECK(mj_total(&p) == 20000, "con negro no se solapan");
    CHECK(cerca(mezcla_en(&p, 9750), 5000, 40) && cerca(mezcla_en(&p, 10250), 4000, 40) && cerca(mezcla_en(&p, 9999), 0, 60), "a negro: %d %d %d", mezcla_en(&p, 9750), mezcla_en(&p, 10250), mezcla_en(&p, 9999));
    /* corte: antichasquido de 8 ms a cada lado */
    mj_transicion(&p, 1, MJ_T_CORTE, 0);
    CHECK(cerca(mezcla_en(&p, 9996), 5000, 200) && mezcla_en(&p, 9980) == 10000 && mezcla_en(&p, 10020) == 8000, "corte sin chasquido: %d %d %d", mezcla_en(&p, 9996), mezcla_en(&p, 9980), mezcla_en(&p, 10020));
    /* un video sin sonido y una foto no suenan */
    CHECK(mj_anade(&p, "/f.jpg", MJ_FOTO, 0) == 0 && mezcla_en(&p, 22000) == 0, "la foto no suena");
    CHECK(mj_anade(&p, "/mudo.mp4", MJ_VIDEO, 3000) == 0 && mezcla_en(&p, 25000) == 0, "el video sin sonido tampoco");
    /* musica: 80 %, 1,5 s de entrada, en bucle, bajando al 35 % bajo los clips */
    uint32_t tot = mj_total(&p);
    int k = mj_musica_pon(&p, "/m.mp3", 0, 5000);
    CHECK(k == 0 && p.nm == 1 && p.m[0].fin == 1500 && p.m[0].fout == 2500, "musica puesta");
    CHECK(mj_musica_fin(&p, 0) == 5000, "sin bucle dura lo que el archivo: %u", mj_musica_fin(&p, 0));
    CHECK(cerca(mezcla_en(&p, 2000), 10000 + 6000 * 80 / 100 * 35 / 100, 30), "bajo el clip la musica va al 35 %% del 80 %%: %d", mezcla_en(&p, 2000));
    p.m[0].bucle = 1;
    CHECK(mj_musica_fin(&p, 0) == tot, "en bucle llega al final del montaje: %u de %u", mj_musica_fin(&p, 0), tot);
    CHECK(cerca(mezcla_en(&p, 21800), 6000 * 80 / 100, 30), "sobre la foto, entera (80 %%), ya en otra vuelta: %d", mezcla_en(&p, 21800));
    CHECK(mezcla_en(&p, tot - 1) < 300, "al final del montaje se ha ido (fundido de salida): %d", mezcla_en(&p, tot - 1));
    CHECK(cerca(mezcla_en(&p, 20150), 6000 * 80 / 100 * 35 / 100 + (6000 * 80 / 100 - 6000 * 80 / 100 * 35 / 100) / 2, 60), "la musica sube en 300 ms al acabar la voz: %d", mezcla_en(&p, 20150));
    p.atenua = 100;
    CHECK(cerca(mezcla_en(&p, 3000), 10000 + 4800, 30), "sin bajar la musica: %d", mezcla_en(&p, 3000));
    p.atenua = 0;
    /* limitador */
    struct mj_proy *f = &q; mj_nuevo(f, "f");
    mj_anade(f, "/fuerte.mp4", MJ_VIDEO, 10000); mj_volumen(f, 0, 200); mj_musica_pon(f, "/fuerte.mp4", 0, 10000); f->atenua = 100;
    { int16_t o[2 * 4800]; mj_mezcla(f, 48000, 4800, o, fuente, 0); int ok = 1; for (int i = 0; i < 9600; i++) if (o[i] == -32768 || (i && (o[i] > 0) != (o[0] > 0) && i % 2 == 0)) ok = 0;
      CHECK(ok && o[0] > 30000, "el limitador no se pasa ni da la vuelta: %d", o[0]); }
    /* la mezcla no depende de como se pida */
    { static int16_t a1[2 * 100000], a2[2 * 100000]; uint64_t base = 8000u * 48u + 37u;
      mj_mezcla(&p, base, 100000, a1, fuente, 0);
      uint32_t hecho = 0; while (hecho < 100000) { uint32_t n = 1 + al() % 3000; if (n > 100000 - hecho) n = 100000 - hecho; mj_mezcla(&p, base + hecho, n, a2 + 2 * hecho, fuente, 0); hecho += n; }
      CHECK(!memcmp(a1, a2, sizeof a1), "igual pidiendo de una vez o a trozos"); }
    /* archivo */
    mj_volumen(&p, 1, 60); mj_fundidos(&p, 1, 300, 700); p.atenua = 20; p.m[0].vol = 120;
    int n1 = mj_guarda(&p, t1, sizeof t1);
    CHECK(n1 > 0 && strstr(t1, "sonido 60 0 300 700") && strstr(t1, "musica 0 0 0 5000 120 1500 2500 1 /m.mp3") && strstr(t1, "atenua 20"), "se guarda el sonido:\n%s", t1);
    CHECK(mj_lee(&q, t1, (uint32_t)n1) == 0 && mj_guarda(&q, t2, sizeof t2) == n1 && !memcmp(t1, t2, (size_t)n1), "ida y vuelta");
    CHECK(q.c[1].vol == 60 && q.nm == 1 && q.m[0].bucle == 1 && q.atenua == 20, "lo leido");
    const char *viejo = "SOMA-MONTAJE 1\nnombre v\nformato 1280 720 30\nclip v 0 5000 5000 corte 0 0 /a.mp4\n";
    CHECK(mj_lee(&q, viejo, (uint32_t)strlen(viejo)) == 0 && q.c[0].vol == 0 && mj_vol_clip(&q.c[0]) == 100 && q.nm == 0, "un proyecto del 623 suena al 100 %%");
    const char *malos[] = { "SOMA-MONTAJE 1\nsonido 100 0 0 0\n", "SOMA-MONTAJE 1\nclip v 0 5000 5000 corte 0 0 /a.mp4\nsonido 300 0 0 0\n",
        "SOMA-MONTAJE 1\nclip v 0 5000 5000 corte 0 0 /a.mp4\nsonido 100 2 0 0\n", "SOMA-MONTAJE 1\nmusica 0 0 0 0 100 0 0 0\n",
        "SOMA-MONTAJE 1\nmusica 0 0 0 0 100 0 0 2 /m.mp3\n", "SOMA-MONTAJE 1\natenua 101\n", "SOMA-MONTAJE 1\nmusica 1 2 3\n" };
    for (unsigned i = 0; i < sizeof malos / sizeof *malos; i++) CHECK(mj_lee(&q, malos[i], (uint32_t)strlen(malos[i])) < 0, "rechaza el malo %u", i);
    /* nueve musicas no caben */
    for (int i = p.nm; i < MJ_MUS_MAX; i++) mj_musica_pon(&p, "/m.mp3", (uint32_t)i * 1000u, 5000);
    CHECK(p.nm == MJ_MUS_MAX && mj_musica_pon(&p, "/m.mp3", 0, 5000) < 0, "como mucho %d musicas", MJ_MUS_MAX);
    CHECK(mj_musica_quita(&p, 3) == 0 && p.nm == MJ_MUS_MAX - 1 && mj_musica_quita(&p, 50) < 0, "quitar musica");
    CHECK(mj_musica_ajusta(&p, 0, 1000, 500, 2000) == 0 && p.m[0].ini == 1000 && p.m[0].ent == 500 && p.m[0].dur == 2000, "ajustar musica");
    CHECK(mj_musica_ajusta(&p, 0, 0, 4900, 0) < 0, "no empezar casi al final del archivo");
    /* cortar un clip reparte sus fundidos */
    mj_fundidos(&p, 0, 400, 600); CHECK(mj_corta(&p, 0, 3000) == 0 && p.c[0].fin == 400 && p.c[0].fout == 0 && p.c[1].fin == 0 && p.c[1].fout == 600, "cortar reparte los fundidos");
    /* al azar */
    static int16_t o[2 * 3000];
    for (int it = 0; it < 3000; it++) {
        uint32_t op = al() % 9, i = p.n ? al() % p.n : 0;
        switch (op) {
        case 0: mj_anade(&p, al() & 1 ? "/a.mp4" : al() & 1 ? "/mudo.mp4" : "/f.jpg", al() % 3 ? MJ_VIDEO : MJ_FOTO, 500 + al() % 20000); break;
        case 1: mj_borra(&p, i); break;
        case 2: mj_volumen(&p, i, al() % 230); break;
        case 3: mj_fundidos(&p, i, al() % 70000, al() % 70000); break;
        case 4: mj_transicion(&p, i, (int)(al() % 4), al() % 4000); break;
        case 5: if (al() & 1) mj_musica_pon(&p, al() & 1 ? "/m.mp3" : "/a.mp4", al() % 30000, al() % 20000); else mj_musica_quita(&p, al() % 9); break;
        case 6: if (p.nm) { uint32_t k2 = al() % p.nm; p.m[k2].bucle = al() & 1; mj_musica_ajusta(&p, k2, al() % 30000, al() % 6000, al() % 9000); } break;
        case 7: p.atenua = (uint16_t)(al() % 101); break;
        default: { uint32_t tt = mj_total(&p) + 2000, n = 1 + al() % 3000; mj_mezcla(&p, (uint64_t)(al() % tt) * 48u, n, o, fuente, 0); }
        }
        for (uint32_t c = 0; c < p.n; c++) CHECK(mj_gan_clip(&p, c, (uint64_t)(al() % (mj_total(&p) + 1)) * 48u) <= 65536u, "ganancia de clip acotada");
        for (uint32_t c = 0; c < p.nm; c++) CHECK(mj_gan_mus(&p, c, (uint64_t)(al() % (mj_total(&p) + 1)) * 48u) <= 65536u && (mj_musica_fin(&p, c) <= mj_total(&p) || p.m[c].ini > mj_total(&p)), "ganancia de musica acotada");
        if (it % 100 == 0) { int a = mj_guarda(&p, t1, sizeof t1); if (a > 0) { CHECK(mj_lee(&q, t1, (uint32_t)a) == 0, "se lee lo guardado (%d)", it); int b = mj_guarda(&q, t2, sizeof t2); CHECK(a == b && !memcmp(t1, t2, (size_t)a), "igual tras guardar y leer"); } }
    }
    printf("[montaje_626] %d comprobaciones, %d fallos\n", comprob, fallos);
    return fallos ? 1 : 0;
}
