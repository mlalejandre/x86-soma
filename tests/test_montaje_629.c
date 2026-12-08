/* SOMA_629_MONTAJE_IA: el montaje automatico (src/apps/montaje_ia_core.c) en el anfitrion: entender peticiones en castellano, la nota
 * de un fotograma, el pulso de una musica, la eleccion de los mejores trozos y el proyecto que sale. Con ASan. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../src/apps/montaje_ia_core.h"

static int fallos, comprob;
#define CHECK(c, ...) do { comprob++; if (!(c)) { fallos++; if (fallos < 40) { printf("  FALLO (linea %d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)
static uint32_t rnd = 629; static uint32_t al(void) { rnd = rnd * 1103515245u + 12345u; return rnd >> 8; }

int main(void)
{
    struct mj_ia_pide p;
    /* ---- entender */
    CHECK(mj_ia_entiende("SOMA, haz un montaje con los vídeos de ayer", &p) && p.cuando == MJ_IA_AYER && p.musica == -1 && !p.dur_ms, "la frase de siempre");
    CHECK(mj_ia_entiende("hazme un vídeo resumen de hoy de 30 segundos con música", &p) && p.cuando == MJ_IA_HOY && p.dur_ms == 30000 && p.musica == 1, "hoy, 30 s, con musica (%u)", p.dur_ms);
    CHECK(mj_ia_entiende("monta mis vídeos de esta semana en un minuto y medio, estilo cine", &p) && p.cuando == MJ_IA_SEMANA && p.dur_ms == 90000 && p.estilo == MJ_IA_CINE, "semana, 1,5 min, cine (%u %d)", p.dur_ms, p.estilo);
    CHECK(mj_ia_entiende("crea un short vertical dinámico con los clips de anteayer y expórtalo", &p) && p.cuando == MJ_IA_DIAS && p.dias == 2 && p.formato == 1 && p.estilo == MJ_IA_DINAMICO && p.exporta, "anteayer, vertical, dinamico, exportar");
    CHECK(mj_ia_entiende("Haz un montaje tranquilo de las fotos del 5 de diciembre sin música", &p) && p.cuando == MJ_IA_FECHA && p.dia == 5 && p.mes == 12 && p.estilo == MJ_IA_TRANQUILO && p.musica == 0, "fecha, tranquilo, sin musica (%d %u %u)", p.cuando, p.dia, p.mes);
    CHECK(mj_ia_entiende("prepárame un recopilatorio en blanco y negro de las vacaciones titulado \"Verano en Cádiz\"", &p) && p.estilo == MJ_IA_BN && !strcmp(p.titulo, "Verano en C\xc3\xa1" "diz"), "blanco y negro y titulo con tilde: '%s'", p.titulo);
    CHECK(mj_ia_entiende("haz un montaje cuadrado para instagram con la canción verano azul de medio minuto", &p) && p.formato == 2 && p.musica == 1 && !strcmp(p.cancion, "verano azul") && p.dur_ms == 30000, "cuadrado, cancion '%s', %u", p.cancion, p.dur_ms);
    CHECK(mj_ia_entiende("junta mis vídeos del mes pasado en un vídeo de 2 minutos, solo vídeos", &p) && p.cuando == MJ_IA_MES && p.dur_ms == 120000 && p.solo == 1, "mes, 2 min, solo videos");
    CHECK(mj_ia_entiende("haz un montaje antiguo con mis fotos de las vacaciones del 12 de agosto de 2025", &p) && p.estilo == MJ_IA_ANTIGUO && p.anio == 2025 && p.mes == 8 && p.dia == 12, "con anio");
    CHECK(mj_ia_entiende("montaje automático corto y alegre", &p) && p.dur_ms == 30000 && p.estilo == MJ_IA_VIVO, "corto y alegre");
    CHECK(mj_ia_entiende("hazme un vídeo con las fotos de ayer", &p) && p.cuando == MJ_IA_AYER, "un video con las fotos de ayer");
    CHECK(mj_ia_entiende("haz un vídeo de hoy con música", &p) && p.cuando == MJ_IA_HOY, "un video de hoy");
    static const char *const no[] = { "qué es un montaje de vídeo", "explícame cómo se hace un montaje", "busca en internet un tutorial de montaje",
        "reproduce el vídeo de ayer", "ayúdame con el montaje de un mueble de ikea", "qué tiempo hace hoy", "haz una hoja de cálculo con mis gastos", "pon música", "haz un vídeo de presentación sobre la empresa",
        "crea un vídeo de youtube sobre gatos", "edita el documento", "haz un video explicando la fotosintesis", 0 };
    for (int i = 0; no[i]; ++i) CHECK(!mj_ia_entiende(no[i], &p), "no es un montaje: '%s'", no[i]);
    CHECK(!strcmp(mj_ia_nombre_estilo(MJ_IA_CINE), "de cine"), "nombre del estilo");
    /* ---- nota de un fotograma */
    static uint32_t a[64 * 36], b[64 * 36], c[64 * 36]; struct mj_ia_nota n1, n2, n3;
    for (int i = 0; i < 64 * 36; i++) { a[i] = 0x00050505u; int x = i % 64, y = i / 64; uint32_t v = ((x / 4 + y / 4) & 1) ? 200u : 60u; b[i] = v << 16 | v << 8 | v; c[i] = 0x00808080u; }
    mj_ia_puntua(a, 0, 64, 36, &n1); mj_ia_puntua(b, 0, 64, 36, &n2); mj_ia_puntua(c, 0, 64, 36, &n3);
    CHECK(n1.total < 150 && n2.total >= 650 && n3.total < n2.total && n3.nitidez == 0, "negro %u, nitido y con contraste %u, gris plano %u", n1.total, n2.total, n3.total);
    mj_ia_puntua(b, b, 64, 36, &n1); mj_ia_puntua(b, c, 64, 36, &n3);
    CHECK(n1.mov < n2.mov && n3.mov < 1000, "quieto %u y demasiado movimiento %u puntuan menos que algo de movimiento %u", n1.mov, n3.mov, n2.mov);
    /* ---- pulso */
    static uint8_t env[6000];
    for (int bpm = 80; bpm <= 160; bpm += 20) {
        double per = 93.75 * 60.0 / bpm, fase = 13.0;
        for (int i = 0; i < 6000; i++) { double ph = fmod(i - fase + 10 * per, per); env[i] = (uint8_t)(40 + 150 * exp(-ph / 4.0) + (al() % 12)); }
        uint32_t f; uint32_t r = mj_ia_ritmo(env, 6000, &f);
        CHECK(r >= (uint32_t)bpm * 10u - 40u && r <= (uint32_t)bpm * 10u + 40u, "%d ppm: sale %u decimas", bpm, r);
        CHECK(f >= 110 && f <= 190, "%d ppm: la fase en ~139 ms (un fotograma arriba o abajo): %u", bpm, f);
    }
    for (int i = 0; i < 6000; i++) env[i] = 80;
    CHECK(mj_ia_ritmo(env, 6000, 0) == 0, "sin golpes, sin pulso");
    CHECK(mj_ia_ritmo(env, 100, 0) == 0, "demasiado corto");
    /* ---- elegir */
    static struct mj_ia_medio m[6]; memset(m, 0, sizeof m);
    m[0].ruta = "/v1.mp4"; m[0].tipo = MJ_VIDEO; m[0].fecha = 300; m[0].dur_ms = 20000; m[0].paso_ms = 500; m[0].nn = 40;
    for (int i = 0; i < 40; i++) m[0].nota[i] = (i >= 24 && i < 30) ? 950 : 300;            /* lo bueno: de 12 a 15 s */
    m[1].ruta = "/v2.mp4"; m[1].tipo = MJ_VIDEO; m[1].fecha = 100; m[1].dur_ms = 8000; m[1].paso_ms = 500; m[1].nn = 16;
    for (int i = 0; i < 16; i++) m[1].nota[i] = (i < 4) ? 900 : 200;                         /* lo bueno al principio (se evita el primer medio s) */
    m[2].ruta = "/f.jpg"; m[2].tipo = MJ_FOTO; m[2].fecha = 200; m[2].nota_foto = 700;
    struct mj_ia_trozo t[64]; memset(&p, 0, sizeof p); p.estilo = MJ_IA_AUTO;
    uint32_t nt = mj_ia_elige(m, 3, &p, 0, t, 64);
    CHECK(nt >= 3, "al menos un trozo de cada cosa: %u", nt);
    CHECK(t[0].medio == 1 && t[nt - 1].medio == 0, "en orden de fecha: el primero es v2 y el ultimo v1");
    int bueno = 0; for (uint32_t i = 0; i < nt; i++) if (t[i].medio == 0 && t[i].ent >= 11500 && t[i].sal <= 15500) bueno = 1;
    CHECK(bueno, "de v1 coge lo bueno (12-15 s)");
    for (uint32_t i = 0; i < nt; i++) if (t[i].medio == 1) CHECK(t[i].ent >= 500 && t[i].ent <= 1000, "de v2, al principio pero no el primer medio segundo: %u", t[i].ent);
    uint32_t tot = 0; for (uint32_t i = 0; i < nt; i++) tot += m[t[i].medio].tipo == MJ_FOTO ? t[i].sal : t[i].sal - t[i].ent;
    CHECK(tot <= 60000 && tot >= 6000, "dura lo razonable: %u", tot);
    p.dur_ms = 9000; nt = mj_ia_elige(m, 3, &p, 0, t, 64);
    tot = 0; for (uint32_t i = 0; i < nt; i++) tot += m[t[i].medio].tipo == MJ_FOTO ? t[i].sal : t[i].sal - t[i].ent;
    CHECK(tot >= 7000 && tot <= 12500, "9 s pedidos: %u ms en %u trozos", tot, nt);
    p.dur_ms = 0; p.estilo = MJ_IA_DINAMICO; nt = mj_ia_elige(m, 3, &p, 500, t, 64);
    for (uint32_t i = 0; i < nt; i++) { uint32_t d = m[t[i].medio].tipo == MJ_FOTO ? t[i].sal : t[i].sal - t[i].ent; CHECK(d % 500 == 0 && d >= 1000, "con pulso de 500 ms, cada trozo en golpes: %u", d); }
    for (uint32_t i = 0; i < nt; i++) for (uint32_t j = i + 1; j < nt; j++) if (t[i].medio == t[j].medio && m[t[i].medio].tipo == MJ_VIDEO) CHECK(t[j].ent >= t[i].sal, "no se pisan");
    /* un video casi todo negro (nota 0) con lo bueno de 4 a 6,5 s: no se cogen trozos negros aunque falte duracion */
    { static struct mj_ia_medio n[3]; memset(n, 0, sizeof n);
      n[0].ruta = "/playa.mp4"; n[0].tipo = MJ_VIDEO; n[0].fecha = 1; n[0].dur_ms = 10000; n[0].paso_ms = 500; n[0].nn = 20;
      for (int i = 0; i < 20; i++) n[0].nota[i] = (i >= 8 && i < 13) ? 820 : 0;
      n[1].ruta = "/paseo.mp4"; n[1].tipo = MJ_VIDEO; n[1].fecha = 2; n[1].dur_ms = 5000; n[1].paso_ms = 500; n[1].nn = 10; for (int i = 0; i < 10; i++) n[1].nota[i] = 700;
      n[2].ruta = "/foto.jpg"; n[2].tipo = MJ_FOTO; n[2].fecha = 3; n[2].nota_foto = 600;
      memset(&p, 0, sizeof p); p.estilo = MJ_IA_DINAMICO; p.dur_ms = 15000;
      uint32_t k = mj_ia_elige(n, 3, &p, 500, t, 64);
      int ok = 1; for (uint32_t i = 0; i < k; i++) if (t[i].medio == 0 && (t[i].ent < 3700 || t[i].sal > 6800)) ok = 0;
      CHECK(ok && k >= 3, "de playa solo lo bueno (%u trozos)", k);
    }
    /* ---- montar */
    static struct mj_proy pr;
    memset(&p, 0, sizeof p); p.estilo = MJ_IA_CINE; p.formato = 1; strcpy(p.titulo, "Ayer");
    nt = mj_ia_elige(m, 3, &p, 0, t, 64);
    mj_ia_monta(&pr, m, t, nt, &p, "Montaje de ayer", "/m.mp3", 30000);
    CHECK(pr.n == nt && pr.w == 720 && pr.h == 1280, "vertical con %u clips (%u)", nt, pr.n);
    CHECK(!strcmp(pr.c[0].titulo, "Ayer") && pr.c[0].tit_pos == MJ_TIT_CENTRO, "titulo");
    int cine = 1; for (uint32_t i = 0; i < pr.n; i++) { if (pr.c[i].filtro != MJ_F_CINE || pr.c[i].encaje != MJ_E_LLENAR) cine = 0; }
    CHECK(cine, "filtro de cine y llenar en todos");
    int trans = 0; for (uint32_t i = 1; i < pr.n; i++) if (pr.c[i].trans != MJ_T_CORTE) trans++;
    CHECK(trans == (int)pr.n - 1, "con transiciones");
    CHECK(pr.nm == 1 && !strcmp(pr.m[0].ruta, "/m.mp3") && pr.m[0].fout == 3000, "con musica");
    CHECK(pr.c[pr.n - 1].fout == 1500, "el ultimo se va");
    memset(&p, 0, sizeof p); nt = mj_ia_elige(m, 3, &p, 0, t, 64); mj_ia_monta(&pr, m, t, nt, &p, "Hoy", 0, 0);
    CHECK(pr.w == 1280 && pr.nm == 0 && pr.c[0].filtro == 0 && !strcmp(pr.c[0].titulo, "Hoy"), "horizontal, sin musica, sin filtro, titulo por defecto");
    /* ---- al azar (ASan): frases y material */
    static char fr[300];
    static const char *const pal[] = { "haz", "montaje", "videos", "de", "ayer", "hoy", "minutos", "segundos", "30", "un", "medio", "y", "con", "la", "cancion",
        "titulado", "\"x\"", "vertical", "cine", "sin", "musica", "del", "5", "diciembre", "\xc3\xa1", "\xc3", "exporta", "fotos", "short", "b/n", 0 };
    int npal = 0; while (pal[npal]) npal++;
    for (int it = 0; it < 20000; it++) {
        uint32_t k = 0, nw = 1 + al() % 14; fr[0] = 0;
        for (uint32_t w = 0; w < nw && k < 250; w++) { const char *s = pal[al() % (uint32_t)npal]; size_t l = strlen(s); memcpy(fr + k, s, l); k += (uint32_t)l; fr[k++] = ' '; }
        fr[k] = 0; (void)mj_ia_entiende(fr, &p);
        CHECK(strlen(p.titulo) < sizeof p.titulo && strlen(p.cancion) < sizeof p.cancion && p.dur_ms <= 1800000u, "campos acotados");
    }
    for (int it = 0; it < 300; it++) {
        uint32_t nmed = 1 + al() % 6;
        for (uint32_t i = 0; i < nmed; i++) { m[i].ruta = i & 1 ? "/a.mp4" : "/b.jpg"; m[i].tipo = al() % 3 ? MJ_VIDEO : MJ_FOTO; m[i].dur_ms = 300 + al() % 60000; m[i].paso_ms = 250 + al() % 1000; m[i].nn = al() % (MJ_IA_NOTAS + 1); m[i].fecha = al() % 10; for (uint32_t q = 0; q < m[i].nn; q++) m[i].nota[q] = (uint16_t)(al() % 1001); m[i].nota_foto = (uint16_t)(al() % 1001); }
        memset(&p, 0, sizeof p); p.estilo = (int)(al() % MJ_IA_N); p.formato = (int)(al() % 3); p.dur_ms = al() % 3 ? 0 : 5000 + al() % 200000;
        nt = mj_ia_elige(m, nmed, &p, al() % 2 ? 0 : 300 + al() % 700, t, 64);
        CHECK(nt <= MJ_MAX, "cuantos");
        for (uint32_t i = 0; i < nt; i++) { CHECK(t[i].medio < nmed, "medio valido"); if (m[t[i].medio].tipo == MJ_VIDEO) CHECK(t[i].sal <= m[t[i].medio].dur_ms && t[i].ent < t[i].sal, "trozo dentro del video (%u-%u de %u)", t[i].ent, t[i].sal, m[t[i].medio].dur_ms); }
        mj_ia_monta(&pr, m, t, nt, &p, "z", al() & 1 ? "/m.mp3" : 0, al() % 100000);
        CHECK(pr.n <= nt, "el proyecto no inventa clips");
    }
    printf("[montaje_629] %d comprobaciones, %d fallos\n", comprob, fallos);
    return fallos ? 1 : 0;
}
