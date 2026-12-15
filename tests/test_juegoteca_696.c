/* SOMA_696_JUEGOTECA: prueba de anfitrion de los datos de la Juegoteca (juegoteca.c y el catalogo generado). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "juegoteca.h"

static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { fallos++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static int norm_es(const char *s, const char *esperado) { char o[160]; jt_normaliza(s, o, sizeof o); if (strcmp(o, esperado)) { printf("  '%s' -> '%s'\n", s, o); return 0; } return 1; }
static const char *titulo(int i) { const struct jt_juego *j = jt_juego(i); return j ? j->titulo : "(ninguno)"; }

int main(void)
{
    /* el catalogo */
    CK(jt_n() > 0, "hay juegos en el catalogo");
    for (int c = 0; c < JT_N; c++) { const struct jt_ficha_consola *f = jt_consola(c); CK(f && f->nombre[0] && f->anio > 1970 && f->resumen[0] && f->cpu[0], "ficha de la consola %d", c); }
    CK(!jt_consola(JT_N) && !jt_consola(-1), "fuera de rango");
    CK(jt_consola_por_nombre("Mega Drive") == JT_MD && jt_consola_por_nombre("Neo Geo") == JT_NG && jt_consola_por_nombre("Atari 2600") == JT_A26
       && jt_consola_por_nombre("Super Nintendo") == JT_SNES && jt_consola_por_nombre("Game Gear") == JT_GG && jt_consola_por_nombre("NES") == JT_NES
       && jt_consola_por_nombre("Master System") == JT_SMS && jt_consola_por_nombre("PlayStation") < 0, "los nombres de emu_sis");
    for (int i = 0; i < jt_n(); i++) {
        const struct jt_juego *j = jt_juego(i);
        CK(j->consola >= 0 && j->consola < JT_N && j->titulo[0] && (!j->anio || (j->anio >= 1977 && j->anio <= 2026)) && j->sinopsis && j->caratula,
           "ficha: %s", j->titulo);
        if (j->sinopsis[0] && j->libre < 0) CK(strlen(j->sinopsis) > 60 && (j->anio || j->consola == JT_NGCD) && j->desarrolla[0] && j->genero[0], "ficha escrita completa: %s", j->titulo);   /* SOMA_714; SOMA_730: los de Neo Geo CD que copian la ficha de su cartucho no llevan anio (el de la version en CD no esta en Redump y no se inventa) */
        if (j->sinopsis[0] && j->libre < 0) CK(strlen(j->sinopsis) >= 140, "SOMA_730: sinopsis completa (140 o mas): %s", j->titulo);
        CK(!strstr(j->desarrolla, "?") && !strstr(j->edita, "?"), "SOMA_730: sin dudas de la base (\"Sega ???\"): %s", j->titulo);
        if (j->libre >= 0) {                                             /* SOMA_721_DESCARGAS: los libres */
            const struct jt_libre *lb = jt_libre(j->libre);
            int hex = 1; for (int k = 0; k < 64; k++) hex = hex && strchr("0123456789abcdef", lb->sha256[k]); hex = hex && !lb->sha256[64];
            const char *u = lb->url; const char *pre1 = "https://raw.githubusercontent.com/gbdev/database/", *pre2 = "https://raw.githubusercontent.com/gbadev-org/games/";
            const char *c0 = !strncmp(u, pre1, strlen(pre1)) ? u + strlen(pre1) : !strncmp(u, pre2, strlen(pre2)) ? u + strlen(pre2) : 0;
            int fijado = c0 != 0; for (int k = 0; c0 && k < 40; k++) fijado = fijado && strchr("0123456789abcdef", c0[k]); fijado = fijado && c0 && c0[40] == '/';
            const char *ext = strrchr(lb->archivo, '.');
            CK(hex && fijado && lb->tam > 0 && lb->tam <= (32u << 20) && lb->licencia[0] && j->sinopsis[0] && strstr(j->sinopsis, lb->licencia)
               && (j->consola == JT_GB || j->consola == JT_GBC || j->consola == JT_GBA) && ext && (!strcmp(ext, ".gb") || !strcmp(ext, ".gbc") || !strcmp(ext, ".gba"))
               && (!lb->imagen[0] || !strncmp(lb->imagen, "https://raw.githubusercontent.com/", 34)),
               "libre: %s (sha, commit fijado, licencia, consola, archivo)", j->titulo);
            CK(jt_busca(j->consola, lb->archivo) >= 0, "libre: %s se reconoce por su archivo (%s)", j->titulo, lb->archivo);
        }
        for (int k = i - 1; k >= 0 && k >= i - 60; k--) { const struct jt_juego *o = jt_juego(k); if (o->consola == j->consola && !strcmp(o->titulo, j->titulo)) CK(0, "repetido: %s", j->titulo); }
    }
    CK(jt_n_libres() == 65 && !jt_libre(-1) && !jt_libre(jt_n_libres()), "SOMA_721: 65 juegos libres (Homebrew Hub, licencia declarada)");
    {   int n = 0; for (int i = 0; i < jt_n(); i++) if (jt_juego(i)->libre >= 0) n++; CK(n == jt_n_libres(), "SOMA_721: cada libre esta una vez en el catalogo (%d)", n); }
    {   /* SOMA_714_JUEGOTECA_COMPLETA: el catalogo de cada consola, entero (lo que salio a la venta, segun No-Intro y MAME) y con caratula */
        static const int MIN[JT_N] = { [JT_MD] = 1000, [JT_SMS] = 300, [JT_GG] = 350, [JT_NES] = 1500, [JT_SNES] = 1700, [JT_A26] = 450, [JT_NG] = 140,
            [JT_SG] = 50, [JT_CV] = 120, [JT_MSX] = 400, [JT_PCE] = 300, [JT_GB] = 1000, [JT_GBC] = 900, [JT_A78] = 55, [JT_WS] = 100, [JT_WSC] = 85,
            [JT_GBA] = 1500, [JT_32X] = 30, [JT_LYNX] = 70, [JT_NGP] = 9, [JT_NGPC] = 75, [JT_NGCD] = 90, [JT_MCD] = 230, [JT_CPC] = 2600, [JT_C64] = 2600 };
        int n[JT_N] = { 0 }, car[JT_N] = { 0 }, escritas = 0;
        for (int i = 0; i < jt_n(); i++) { const struct jt_juego *j = jt_juego(i); n[j->consola]++; if (j->caratula[0]) car[j->consola]++; if (j->sinopsis[0]) escritas++; }
        for (int c = 0; c < JT_N; c++) CK(n[c] >= MIN[c] && car[c] * 100 >= n[c] * (c == JT_CPC ? 60 : 80),   /* SOMA_736: del CPC hay caratulas de menos juegos */ "%s: %d juegos (al menos %d), %d con caratula", jt_consola(c)->nombre, n[c], MIN[c], car[c]);
        CK(escritas >= 350, "las fichas escritas a mano siguen (%d)", escritas);
        int sor = jt_busca(JT_MD, "Streets of Rage 2 (USA).md"), sh = jt_busca(JT_MD, "Shinobi III - Return of the Ninja Master (USA).md");
        CK(sor >= 0 && sh >= 0 && sor != sh && jt_juego(sor)->caratula[0], "juegos que no tenian ficha (Streets of Rage 2, Shinobi III)");
        int gb = jt_busca(JT_NG, "Garou - Mark of the Wolves.neo");
        CK(gb >= 0 && !strncmp(jt_juego(gb)->caratula, "Garou - Mark of the Wolves (", 28) , "Neo Geo: Garou, con su caratula de MAME (%s)", gb >= 0 ? jt_juego(gb)->caratula : "-");
    }
    /* normalizar */
    CK(norm_es("Sonic The Hedgehog (USA, Europe) [!]", "sonic the hedgehog"), "No-Intro y GoodTools");
    CK(norm_es("Legend of Zelda, The (U) (PRG1)", "legend of zelda"), "', The' al final");
    CK(norm_es("The Legend of Zelda", "legend of zelda"), "'The' al principio");
    CK(norm_es("Streets_of_Rage_II", "streets of rage 2"), "guiones bajos y numeros romanos");
    CK(norm_es("Pok\303\251mon Pinball", "pokemon pinball"), "acentos de UTF-8");
    CK(norm_es("Beat 'em up & Shoot", "beat em up y shoot"), "apostrofos y &");
    CK(norm_es("Mega Man V", "mega man 5"), "V");
    CK(norm_es("", "") && norm_es("((()))[]", ""), "vacios");
    /* reconocer ROM */
    int s = jt_busca(JT_MD, "/modelos/roms/Sonic The Hedgehog (USA, Europe).md");
    CK(s >= 0 && !strcmp(titulo(s), "Sonic the Hedgehog"), "Sonic por su archivo: %s", titulo(s));
    CK(jt_busca(JT_MD, "Sonic the Hedgehog 2 (World).md") != s, "Sonic 2 no es Sonic");
    CK(jt_busca(JT_SNES, "Sonic The Hedgehog.md") < 0, "en otra consola, no");
    int ms = jt_busca(JT_NG, "/modelos/roms/neogeo/mslug.zip");
    CK(ms >= 0 && !strcmp(titulo(ms), "Metal Slug"), "Metal Slug por su nombre de MAME: %s", titulo(ms));
    CK(jt_busca(JT_NES, "Super Mario Bros. (World).nes") >= 0, "Super Mario Bros. con el punto");
    CK(jt_busca(JT_SNES, "Bare Knuckle II.sfc") < 0 && jt_busca(JT_MD, "Bare Knuckle II (Japan).md") >= 0, "otros nombres (Bare Knuckle II)");
    char k[JT_CLAVE_MAX]; jt_clave(JT_MD, "Sonic the Hedgehog", k, sizeof k);
    CK(!strcmp(k, "md:sonic the hedgehog"), "clave: %s", k);
    jt_clave(JT_NG, "Un t\303\255tulo largu\303\255simo que no cabe en la clave de setenta y dos letras de ninguna manera posible", k, sizeof k);
    CK(strlen(k) < JT_CLAVE_MAX, "clave larga recortada");
    /* la coleccion */
    jt_col_vacia();
    struct jt_mio *m = jt_mio("md:sonic the hedgehog", 1);
    CK(m && m->nota == JT_SIN_NOTA && !m->fav && jt_col_sucia(), "nueva entrada");
    m->fav = 1; m->nota = 9; m->estado = JE_TERMINADO; m->minutos = 125; m->ultima = 29000000;
    strcpy(m->notas, "Lo termin\303\251 con todas las esmeraldas.\nZona favorita: Marble.\tTab y \\barra");
    struct jt_mio *m2 = jt_mio("ng:metal slug", 1); m2->estado = JE_PENDIENTE;
    jt_mio("a26:pitfall", 1);                                            /* vacia: no se guarda */
    CK(jt_mio("md:sonic the hedgehog", 0) == m && !jt_mio("md:nada", 0), "buscar sin crear");
    static char buf[1 << 16];
    uint32_t n = jt_col_escribe(buf, sizeof buf);
    CK(n > 30 && !strncmp(buf, "SOMA-JUEGOTECA 1\n", 17) && !strstr(buf, "a26:pitfall"), "escribir (%u bytes)", n);
    CK(jt_col_escribe(buf, 20) == 0, "si no cabe, 0");
    n = jt_col_escribe(buf, sizeof buf);
    int r = jt_col_lee(buf, n);
    m = jt_mio("md:sonic the hedgehog", 0);
    CK(r == 2 && m && m->fav && m->nota == 9 && m->estado == JE_TERMINADO && m->minutos == 125 && m->ultima == 29000000
       && !strcmp(m->notas, "Lo termin\303\251 con todas las esmeraldas.\nZona favorita: Marble.\tTab y \\barra") && !jt_col_sucia(),
       "ida y vuelta (%d)", r);
    CK(jt_mio("ng:metal slug", 0) && jt_mio("ng:metal slug", 0)->nota == JT_SIN_NOTA, "sin nota");
    /* archivos rotos */
    const char *mal = "SOMA-JUEGOTECA 1\nsin tabulador\nmd:x\t1\t99\t77\t-5\t-1\tnotas\nmd:y\tz\t1\t1\t1\t1\t\nmd:z\t1\t5\t2\t10\t20\t\001ok\n\n";
    r = jt_col_lee(mal, (uint32_t)strlen(mal));
    CK(r == 2 && jt_mio("md:x", 0)->nota == JT_SIN_NOTA && jt_mio("md:x", 0)->estado == JE_NADA && jt_mio("md:x", 0)->minutos == 0
       && !jt_mio("md:y", 0) && !strcmp(jt_mio("md:z", 0)->notas, "ok"), "valores fuera de rango, saneados (%d)", r);
    CK(jt_col_lee("OTRA COSA\nmd:a\t1\t1\t1\t1\t1\t\n", 30) == 0, "sin la cabecera, nada");
    /* SOMA_835_FISICO: en fisico, con fecha y precio, en su propio archivo */
    {   uint32_t f; int32_t pr; char t[40];
        CK(jt_fecha_lee("15/03/1993", &f) && f == 19930315, "fecha dd/mm/aaaa");
        CK(jt_fecha_lee("5-3-93", &f) && f == 19930305, "fecha corta con anio de dos cifras");
        CK(jt_fecha_lee("2024-02-29", &f) && f == 20240229, "fecha aaaa-mm-dd, bisiesto");
        CK(!jt_fecha_lee("29/02/2023", &f) && !jt_fecha_lee("31/04/2000", &f) && !jt_fecha_lee("1/1/1960", &f) && !jt_fecha_lee("hoy", &f), "fechas imposibles, no");
        CK(jt_fecha_lee("", &f) && f == 0, "sin fecha");
        CK(jt_precio_lee("49,95", &pr) && pr == 4995 && jt_precio_lee("49.9", &pr) && pr == 4990 && jt_precio_lee("50", &pr) && pr == 5000, "precios");
        CK(jt_precio_lee("12,50 \342\202\254", &pr) && pr == 1250 && jt_precio_lee("30 EUR", &pr) && pr == 3000, "con el euro");
        CK(!jt_precio_lee("1,234", &pr) && !jt_precio_lee("abc", &pr) && !jt_precio_lee("-5", &pr), "precios raros, no");
        CK(jt_precio_lee("", &pr) && pr == -1, "sin precio");
        jt_fecha_txt(19930315, t, sizeof t); CK(!strcmp(t, "15/03/1993"), "fecha escrita");
        jt_precio_txt(123450, t, sizeof t); CK(!strcmp(t, "1.234,50 \342\202\254"), "precio escrito: %s", t);
        jt_precio_txt(5, t, sizeof t); CK(!strcmp(t, "0,05 \342\202\254"), "centimos: %s", t);
        jt_col_vacia();
        struct jt_mio *a = jt_mio("md:sonic the hedgehog", 1), *b = jt_mio("snes:super metroid", 1), *c = jt_mio("nes:zelda", 1);
        a->fisico = 1; a->compra = 19910723; a->precio = 5995; b->fisico = 1; c->fav = 1;
        CK(a->precio == 5995 && b->precio == -1 && c->precio == -1, "sin precio al crear");
        char buf[4096]; uint32_t n = jt_fis_escribe(buf, sizeof buf);
        CK(n && strstr(buf, "md:sonic the hedgehog\t19910723\t5995\t\n") && strstr(buf, "snes:super metroid\t0\t-1\t\n") && !strstr(buf, "zelda"), "el archivo: %s", buf);
        char col[8192]; uint32_t nc = jt_col_escribe(col, sizeof col);
        CK(nc && !strstr(col, "metroid"), "juegoteca.txt sigue igual (lo de en fisico no va ahi)");
        jt_col_vacia(); (void)jt_col_lee(col, nc);
        CK(jt_fis_lee(buf, n) == 2, "se lee");
        a = jt_mio("md:sonic the hedgehog", 0); b = jt_mio("snes:super metroid", 0); c = jt_mio("nes:zelda", 0);
        CK(a && a->fisico && a->compra == 19910723 && a->precio == 5995 && b && b->fisico && !b->compra && b->precio == -1 && c && c->fav && !c->fisico, "ida y vuelta");
        CK(!jt_col_sucia(), "leer no ensucia");
        const char *roto = "SOMA-JUEGOTECA-FISICO 1\nmd:a\t19991340\t100\t\nmd:b\tx\t1\t\nsin tab\nmd:c\t20000101\t-7\t\n";
        jt_col_vacia();
        CK(jt_fis_lee(roto, (uint32_t)strlen(roto)) == 2 && jt_mio("md:a", 0)->compra == 0 && jt_mio("md:a", 0)->precio == 100 && !jt_mio("md:b", 0) && jt_mio("md:c", 0)->precio == -1, "roto: saneado");
        CK(jt_fis_lee("OTRA\nmd:z\t0\t0\t\n", 18) == 0, "sin cabecera, nada");
    }
    jt_col_vacia();
    char cl[32]; int llenas = 0;
    for (int i = 0; i < JT_MIO_MAX + 10; i++) { snprintf(cl, sizeof cl, "md:juego %d", i); if (jt_mio(cl, 1)) llenas++; }
    CK(llenas == JT_MIO_MAX, "como mucho %d", JT_MIO_MAX);
    printf("%s Juegoteca (696): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", total, fallos);
    return fallos ? 1 : 0;
}
