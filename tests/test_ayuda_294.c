/* SOMA_294_AYUDA: pruebas en el anfitrion de la ayuda rapida de SOMA (src/ui/ayuda.h): que hace cada tecla o clic (sin quitarle
 * nada al usuario), donde va la tarjeta, sus textos y el texto sin acentos.
 * SOMA_491_LIMPIEZA: los consejos al iniciar, la bienvenida y el ajuste guardado se quitaron (490); sus pruebas, con ellos. */
#include <stdio.h>
#include <string.h>
#include "ayuda.h"

static int ok_n, total;
static void chk(int c, const char *que) { total++; if (c) ok_n++; else printf("FALLO: %s\n", que); }

int main(void)
{
    struct ayuda a;
    ay_arranque(&a, 1);
    chk(a.modo == AY_NADA, "al arrancar, cerrada");
    chk(ay_evento(&a, AYEV_ESC) == 0, "Esc sin ayuda a la vista: no es para la ayuda");
    chk(ay_evento(&a, AYEV_CLIC_CUERPO) == 0 && ay_evento(&a, AYEV_CLIC_X) == 0, "clic sin ayuda a la vista: sigue su camino");
    chk(ay_evento(&a, AYEV_F1) == (AY_CONSUME | AY_REPINTA) && a.modo == AY_TARJETA, "F1 la abre");
    chk(ay_evento(&a, 999) == 0 && a.modo == AY_TARJETA, "otros eventos no la tocan");
    chk(ay_evento(&a, AYEV_CLIC_CUERPO) == AY_CONSUME && a.modo == AY_TARJETA, "clic dentro: no atraviesa ni la cierra");
    chk(ay_evento(&a, AYEV_F1) == (AY_CONSUME | AY_REPINTA) && a.modo == AY_NADA, "F1 otra vez la cierra");
    ay_evento(&a, AYEV_F1);
    chk(ay_evento(&a, AYEV_ESC) == (AY_CONSUME | AY_REPINTA) && a.modo == AY_NADA, "Esc la cierra");
    ay_evento(&a, AYEV_F1);
    chk(ay_evento(&a, AYEV_CLIC_X) == (AY_CONSUME | AY_REPINTA) && a.modo == AY_NADA, "la X la cierra");

    /* donde va la tarjeta */
    static const uint32_t pant[][2] = { {640,400}, {800,600}, {1024,768}, {1280,720}, {1280,800}, {1366,768}, {1440,900}, {1920,1080}, {2560,1440}, {3840,2160} };
    int dentro = 1, zonas = 1;
    for (unsigned k = 0; k < sizeof pant / sizeof pant[0]; k++) {
        uint32_t w = pant[k][0], h = pant[k][1], bar = 44;
        struct ay_rect t = ay_rect_tarjeta(w, h, bar);
        if (t.x < 0 || t.y < 0 || t.x + t.w > (int32_t)w || t.y + t.h > (int32_t)(h - bar)) dentro = 0;
        struct ayuda z; ay_arranque(&z, 1);
        if (ay_zona(&z, w, h, bar, t.x + 5, t.y + 5) != AY_ZONA_NADA) zonas = 0;         /* cerrada: nada es de la ayuda */
        ay_evento(&z, AYEV_F1);
        struct ay_rect x = ay_rect_x(t), pie = ay_rect_pie(t);
        if (ay_zona(&z, w, h, bar, x.x + 5, x.y + 5) != AY_ZONA_X || ay_zona(&z, w, h, bar, t.x + t.w / 2, t.y + AY_TAR_CAB + 5) != AY_ZONA_CUERPO
            || ay_zona(&z, w, h, bar, pie.x + 4, pie.y + 4) != AY_ZONA_CUERPO
            || ay_zona(&z, w, h, bar, t.x + t.w, t.y) != AY_ZONA_NADA || ay_zona(&z, w, h, bar, t.x - 1, t.y) != AY_ZONA_NADA) zonas = 0;
        if (pie.y + pie.h > t.y + t.h || x.x + 28 > t.x + t.w) zonas = 0;
    }
    chk(dentro, "la tarjeta cabe en la pantalla, encima de la barra (de 640x400 a 3840x2160)");
    chk(zonas, "la X y el cuerpo se reconocen; fuera de la tarjeta no es de la ayuda");
    chk(ay_zona_evento(AY_ZONA_X) == AYEV_CLIC_X && ay_zona_evento(AY_ZONA_CUERPO) == AYEV_CLIC_CUERPO && ay_zona_evento(AY_ZONA_NADA) == 0, "zona -> evento");

    /* sin la fuente con acentos */
    { char b[200];
      ay_ascii("Mant\303\251n Alt", b, sizeof b); chk(!strcmp(b, "Manten Alt"), "quita la tilde");
      ay_ascii("\302\241Hola! \302\277Qu\303\251? \303\221and\303\272 \303\201", b, sizeof b); chk(!strcmp(b, "Hola! Que? Nandu A"), "signos de apertura, enes y mayusculas");
      ay_ascii("a\342\200\246b\360\237\230\200c", b, sizeof b); chk(!strcmp(b, "a-b-c"), "otros caracteres: un guion");
      ay_ascii("abcdef", b, 4); chk(!strcmp(b, "abc"), "respeta el tope");
      int limpio = 1;
      for (int v = 0; v < 2; v++) {
          struct ayuda z; ay_arranque(&z, v);
          for (int i = 0; i < AY_NFILAS; i++) { ay_ascii(ay_fila_texto(&z, i), b, sizeof b); for (int k = 0; b[k]; k++) if ((unsigned char)b[k] >= 0x80) limpio = 0; if (strlen(b) > 120 || strlen(ay_filas[i].tecla) > 24) limpio = 0; }
      }
      chk(limpio, "todos los textos se pueden escribir sin acentos y caben"); }

    /* los textos dicen lo que hay (el escritorio de la barra y el panel de SOMA) */
    { struct ayuda z; ay_arranque(&z, 0);
      chk(strstr(ay_fila_texto(&z, 1), "micr\303\263fono") != 0, "sin microfono no promete la voz");
      chk(!strcmp(ay_fila_texto(&z, 99), "") && !strcmp(ay_fila_texto(&z, -1), ""), "fuera de rango: nada");
      int f1 = 0, viejo = 0, panel = 0;
      for (int i = 0; i < AY_NFILAS; i++) {
          if (!strcmp(ay_filas[i].tecla, "F1")) f1 = 1;
          if (strstr(ay_filas[i].texto, "rbita") || strstr(ay_filas[i].texto, "agujero") || strstr(ay_filas[i].texto, "orbe al frente")) viejo = 1;
          if (strstr(ay_filas[i].texto, "panel de SOMA")) panel = 1;
      }
      chk(f1, "la ayuda dice como cerrarla");
      chk(!viejo, "ningun texto habla del escritorio clasico (orbita, agujero negro, orbe al frente)");
      chk(panel && strstr(ay_filas[5].texto, "barra") && strstr(ay_filas[4].texto, "maximiza"), "habla del panel de SOMA, la barra y los botones de la ventana"); }

    printf("== test_ayuda_294: %d/%d\n", ok_n, total);
    return ok_n == total ? 0 : 1;
}
