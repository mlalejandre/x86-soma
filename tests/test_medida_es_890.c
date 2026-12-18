/* SOMA_890_MEDIR_LECTURA: las cuentas de "planificador lectura" (src/core/medida_es.h): suma, media y maximo; repartir la muestra por
 * toda la carpeta; lo que costaria la carpeta entera (sin desbordar con tiempos en ciclos); y los ms con una cifra decimal, sin
 * salirse del bufer. */
#include <stdio.h>
#include <string.h>
#include "medida_es.h"

static int fallos;
#define COMPRUEBA(c, m) do { if (!(c)) { printf("FALLO: %s\n", m); fallos++; } } while (0)

static const char *ms(uint64_t us)
{
    static char o[64]; uint32_t p = 0; o[0] = 0;
    me_fmt_ms(o, sizeof o, &p, us);
    return o;
}

int main(void)
{
    struct me_acum a; me_cero(&a);
    COMPRUEBA(me_media(&a) == 0 && a.max == 0, "vacio: media 0");
    me_pon(&a, 10); me_pon(&a, 30); me_pon(&a, 20);
    COMPRUEBA(a.n == 3 && a.suma == 60 && a.max == 30 && me_media(&a) == 20, "suma, media y maximo");

    COMPRUEBA(me_paso(3000, 200) == 15, "3000 archivos, muestra 200: 1 de cada 15");
    COMPRUEBA(me_paso(5000, 200) == 25, "5000 archivos, muestra 200: 1 de cada 25");
    COMPRUEBA(me_paso(100, 200) == 1 && me_paso(200, 200) == 1, "menos que la muestra: todos");
    COMPRUEBA(me_paso(3000, 0) == 1, "muestra 0: todos");
    {   uint32_t vistos = 0; for (uint32_t i = 0; i < 3001; i++) if (i % me_paso(3001, 200) == 0) vistos++;
        COMPRUEBA(vistos <= 200 && vistos >= 180, "la muestra no pasa de lo pedido (y se acerca)"); }

    COMPRUEBA(me_extrapola(500, 50, 3000) == 30000, "50 archivos en 500: los 3000 en 30000");
    COMPRUEBA(me_extrapola(7, 3, 9) == 21, "con resto: exacto");
    COMPRUEBA(me_extrapola(123, 0, 3000) == 0, "sin ninguno hecho: 0");
    {   uint64_t ciclos = 2400000000ull * 3600ull;                   /* una hora a 2,4 GHz, 200 archivos, 20000 en total */
        COMPRUEBA(me_extrapola(ciclos, 200, 20000) == ciclos * 100ull, "ciclos grandes sin desbordar"); }

    COMPRUEBA(strcmp(ms(0), "0.0 ms") == 0, "0 us");
    COMPRUEBA(strcmp(ms(49), "0.0 ms") == 0 && strcmp(ms(50), "0.1 ms") == 0, "redondeo a la decima");
    COMPRUEBA(strcmp(ms(413300), "413.3 ms") == 0, "413300 us");
    COMPRUEBA(strcmp(ms(22082249), "22082.2 ms") == 0, "22 s");
    {   char o[64] = "media "; uint32_t p = 6; me_fmt_ms(o, sizeof o, &p, 1500);
        COMPRUEBA(strcmp(o, "media 1.5 ms") == 0 && p == 12, "se anade detras"); }
    {   char o[8]; uint32_t p = 0; memset(o, 'x', sizeof o); me_fmt_ms(o, sizeof o, &p, 123456789);
        COMPRUEBA(o[sizeof o - 1] == 0 && p == sizeof o - 1, "no se sale del bufer"); }
    {   char o[4] = "abc"; uint32_t p = 3; me_fmt_ms(o, sizeof o, &p, 1000);
        COMPRUEBA(strcmp(o, "abc") == 0 && p == 3, "bufer lleno: no cambia"); }

    printf("test_medida_es_890: %s\n", fallos ? "MAL" : "bien");
    return fallos ? 1 : 0;
}
