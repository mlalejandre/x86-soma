/* SOMA_910_TACTIL_DESLIZA: desplazar con un dedo en la pantalla tactil, como en un iPad (src/core/tactil.c).
 * Donde el escritorio dice que hay contenido que se desplaza: arrastrar un dedo mueve el contenido pegado al dedo (en vertical,
 * en horizontal o en los dos), al soltar con velocidad sigue solo y frena, un toque para la inercia sin hacer clic, mantener y
 * soltar es clic derecho y mantener y arrastrar es el arrastre de siempre. Donde no, todo igual que en el 617. */
#include <stdio.h>
#include <string.h>
#include "../src/core/tactil.h"

static int fallos;
#define CK(c, ...) do { if (!(c)) { fallos++; printf("FALLO: "); printf(__VA_ARGS__); printf("\n"); } else { printf("bien: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static struct tactil_gesto G;
static int zona_si(int32_t x, int32_t y) { (void)x; (void)y; return 1; }
static int zona_no(int32_t x, int32_t y) { (void)x; (void)y; return 0; }
static int zona_izq(int32_t x, int32_t y) { (void)y; return x < 960; }

/* un dedo (id) en pixeles de una pantalla de 1920x1080 */
static void dedo(int id, int x, int y, uint64_t ms)
{
    struct tactil_marco f; memset(&f, 0, sizeof f);
    f.n = 1; f.c[0].id = (uint16_t)id; f.c[0].toca = 1;
    f.c[0].x = (uint16_t)((uint32_t)x * 65535u / 1919u); f.c[0].y = (uint16_t)((uint32_t)y * 65535u / 1079u);
    tactil_gesto_marco(&G, &f, ms);
}
static void suelta(uint64_t ms) { struct tactil_marco f; memset(&f, 0, sizeof f); tactil_gesto_marco(&G, &f, ms); }
/* saca todo: suma lo desplazado y cuenta pulsaciones */
struct suma { int n, dx, dy, izq, der, ev_des; int32_t x, y; };
static struct suma saca(void)
{
    struct suma s; memset(&s, 0, sizeof s); struct tactil_ev e; int prev = 0;
    while (tactil_gesto_saca(&G, &e)) {
        s.n++; s.dx += e.desx; s.dy += e.desy; if (e.desx || e.desy) { s.ev_des++; s.x = e.x; s.y = e.y; }
        if ((e.botones & 1) && !(prev & 1)) s.izq++;
        if ((e.botones & 2) && !(prev & 2)) s.der++;
        prev = e.botones;
    }
    return s;
}
/* corre el reloj (la inercia) hasta que se para o pasan ms_max; devuelve lo que se desplazo */
static struct suma reloj_hasta(uint64_t desde, uint64_t ms_max, uint64_t *fin)
{
    struct suma t; memset(&t, 0, sizeof t);
    uint64_t ms = desde;
    while (tactil_gesto_activo(&G) && ms < desde + ms_max) { ms += 8; tactil_gesto_reloj(&G, ms); struct suma s = saca(); t.dx += s.dx; t.dy += s.dy; t.n += s.n; t.izq += s.izq; t.der += s.der; t.ev_des += s.ev_des; }
    if (fin) *fin = ms;
    return t;
}

int main(void)
{
    struct suma s;
    tactil_gesto_init(&G, 1920, 1080); G.zona = zona_si;

    /* 1. arrastrar hacia arriba despacio: el contenido sube lo mismo que el dedo, sin clics, y el puntero se queda donde empezo */
    dedo(1, 500, 800, 1000);
    for (int k = 1; k <= 20; k++) dedo(1, 500, 800 - k * 10, 1000 + (uint64_t)k * 30);
    dedo(1, 500, 600, 1700);                                              /* quieto un rato antes de soltar */
    suelta(1800); s = saca();
    CK(s.dy == -200 && s.dx == 0 && s.izq == 0 && s.der == 0, "un dedo 200 px hacia arriba = el contenido sube 200 px, sin clics (dy %d dx %d izq %d der %d)", s.dy, s.dx, s.izq, s.der);
    CK(s.x == 500 && s.y == 800, "el puntero se queda donde se puso el dedo (%d, %d)", s.x, s.y);
    CK(!tactil_gesto_activo(&G) && G.deslizes == 1, "parado antes de soltar: sin inercia (activo %d, deslizamientos %u)", tactil_gesto_activo(&G), G.deslizes);

    /* 2. casi vertical con temblor: solo en vertical */
    dedo(2, 700, 300, 3000);
    for (int k = 1; k <= 10; k++) dedo(2, 700 + (k & 1 ? 4 : -3), 300 + k * 15, 3000 + (uint64_t)k * 40);
    dedo(2, 700, 450, 3500); suelta(3700); s = saca();
    CK(s.dy == 150 && s.dx == 0, "con un poco de temblor a los lados se queda en vertical (dy %d dx %d)", s.dy, s.dx);

    /* 3. horizontal */
    dedo(3, 900, 500, 4000);
    for (int k = 1; k <= 8; k++) dedo(3, 900 - k * 25, 502, 4000 + (uint64_t)k * 40);
    dedo(3, 700, 502, 4500); suelta(4700); s = saca();
    CK(s.dx == -200 && s.dy == 0, "a la izquierda: solo en horizontal (dx %d dy %d)", s.dx, s.dy);

    /* 4. en diagonal: los dos ejes */
    dedo(4, 400, 400, 5000);
    for (int k = 1; k <= 10; k++) dedo(4, 400 + k * 10, 400 + k * 12, 5000 + (uint64_t)k * 40);
    dedo(4, 500, 520, 5500); suelta(5700); s = saca();
    CK(s.dx == 100 && s.dy == 120, "en diagonal: los dos (dx %d dy %d)", s.dx, s.dy);

    /* 5. un golpe rapido: al soltar sigue solo, en el mismo sentido, frena y se para */
    dedo(5, 600, 900, 6000);
    for (int k = 1; k <= 6; k++) dedo(5, 600, 900 - k * 40, 6000 + (uint64_t)k * 10);   /* 4000 px/s */
    suelta(6070); s = saca();
    CK(s.dy == -240 && tactil_gesto_activo(&G), "golpe rapido: 240 px con el dedo y sigue activo (dy %d)", s.dy);
    uint64_t fin; struct suma in = reloj_hasta(6070, 5000, &fin);
    CK(in.dy < -300 && in.dx == 0 && in.izq == 0, "la inercia sigue hacia arriba sola (%d px mas)", in.dy);
    CK(!tactil_gesto_activo(&G) && fin - 6070 < 3000, "y se para sola (en %u ms)", (unsigned)(fin - 6070));
    CK(in.ev_des > 0 && in.ev_des <= (int)((fin - 6070) / TAC_INERCIA_PASO) + 1, "un paso cada %u ms como mucho (%d pasos)", TAC_INERCIA_PASO, in.ev_des);

    /* 6. un toque durante la inercia la para y no es un clic */
    dedo(6, 600, 900, 8000);
    for (int k = 1; k <= 6; k++) dedo(6, 600, 900 - k * 40, 8000 + (uint64_t)k * 10);
    suelta(8070); (void)saca();
    reloj_hasta(8070, 100, &fin); (void)saca();
    CK(tactil_gesto_activo(&G), "a los 100 ms la inercia sigue");
    dedo(7, 1000, 500, fin + 5); suelta(fin + 60); s = saca();
    tactil_gesto_reloj(&G, fin + 200); struct suma s2 = saca();
    CK(s.izq == 0 && s.der == 0 && s2.dy == 0 && s2.dx == 0 && !tactil_gesto_activo(&G), "un toque la para sin hacer clic (izq %d, despues %d px)", s.izq, s2.dy);
    dedo(8, 1000, 500, fin + 400); suelta(fin + 450); s = saca();
    CK(s.izq == 1, "y el siguiente toque ya es un clic (%d)", s.izq);

    /* 7. mantener 0,6 s y soltar = clic derecho (al soltar, donde se puso el dedo) */
    dedo(9, 300, 300, 10000); tactil_gesto_reloj(&G, 10700); s = saca();
    CK(s.der == 0 && tactil_gesto_activo(&G), "a los 0,7 s aun no hay clic derecho (se espera a ver si arrastra)");
    suelta(10900); s = saca();
    CK(s.der == 1 && s.izq == 0, "mantener y soltar = clic derecho (der %d izq %d)", s.der, s.izq);

    /* 8. mantener 0,6 s y arrastrar = boton izquierdo pulsado desde donde empezo (seleccionar, llevar un archivo) */
    {   dedo(10, 300, 300, 12000); tactil_gesto_reloj(&G, 12650);
        dedo(10, 360, 330, 12700); dedo(10, 450, 400, 12750); suelta(12800);
        struct tactil_ev e[16]; int n = 0; while (n < 16 && tactil_gesto_saca(&G, &e[n])) n++;
        int ok = n >= 4 && e[1].botones == 1 && e[1].x == 300 && e[1].y == 300 && e[n - 2].x == 450 && e[n - 1].botones == 0;
        int des = 0; for (int i = 0; i < n; i++) des += e[i].desx || e[i].desy;
        CK(ok && des == 0, "mantener y arrastrar = arrastrar con el boton izquierdo (%d eventos, %d desplazamientos)", n, des);
    }

    /* 9. un toque normal sigue siendo un clic */
    dedo(11, 800, 200, 14000); suelta(14080); s = saca();
    CK(s.izq == 1 && s.dx == 0 && s.dy == 0, "tocar = clic (%d)", s.izq);

    /* 10. donde no se desplaza (barra de titulo, Paint...): arrastrar es el arrastre de siempre */
    G.zona = zona_no;
    dedo(12, 100, 100, 16000); dedo(12, 300, 200, 16040); suelta(16080); s = saca();
    CK(s.izq == 1 && s.dx == 0 && s.dy == 0, "fuera de la zona: arrastrar con el boton izquierdo (izq %d dy %d)", s.izq, s.dy);
    dedo(13, 800, 600, 17000); tactil_gesto_reloj(&G, 17650); s = saca();
    CK(s.der == 1, "fuera de la zona: mantener 0,6 s da el clic derecho en el momento, como antes (%d)", s.der);
    suelta(17700); (void)saca();
    G.zona = 0;
    dedo(14, 100, 100, 18000); dedo(14, 300, 100, 18040); suelta(18080); s = saca();
    CK(s.izq == 1 && s.dx == 0, "sin escritorio que diga la zona: como antes (%d)", s.izq);

    /* 11. la zona se pregunta donde se pone el dedo */
    G.zona = zona_izq;
    dedo(15, 1500, 500, 19000); dedo(15, 1500, 700, 19040); suelta(19080); s = saca();
    CK(s.izq == 1 && s.dy == 0, "empezando fuera (a la derecha): arrastre");
    dedo(16, 500, 500, 20000); dedo(16, 1500, 520, 20040); suelta(20500); s = saca();
    CK(s.izq == 0 && s.dx == 1000, "empezando dentro: desplaza aunque el dedo salga (dx %d)", s.dx);
    G.zona = zona_si;

    /* 12. sin sacar los eventos (escritorio ocupado), lo desplazado no se pierde */
    dedo(17, 960, 100, 21000);
    for (int k = 1; k <= 80; k++) dedo(17, 960, 100 + k * 10, 21000 + (uint64_t)k * 16);
    dedo(17, 960, 900, 22500); suelta(22600); s = saca();
    CK(s.dy == 800, "con la cola llena se suma al ultimo: 800 px (%d)", s.dy);

    /* 13. dos dedos siguen siendo la rueda de siempre */
    {   struct tactil_marco f; memset(&f, 0, sizeof f); f.n = 2; f.c[0].id = 20; f.c[1].id = 21; f.c[0].toca = f.c[1].toca = 1;
        int r = 0; struct tactil_ev e;
        for (int k = 0; k <= 10; k++) { f.c[0].x = 20000; f.c[1].x = 26000; f.c[0].y = f.c[1].y = (uint16_t)(20000 + k * 1215); tactil_gesto_marco(&G, &f, 23000 + (uint64_t)k * 16); }
        suelta(23300); while (tactil_gesto_saca(&G, &e)) r += e.rueda;
        CK(r == 5, "dos dedos: muescas de rueda como antes (%d)", r);
    }

    /* 14. pixeles -> muescas guardando lo que sobra */
    {   int32_t resto = 0; int m = 0;
        for (int k = 0; k < 30; k++) m += tactil_muescas(&resto, 7, 40);                 /* 210 px de 7 en 7 */
        CK(m == 5 && resto == 10, "210 px de 7 en 7 = 5 muescas de 40 px y sobran 10 (%d, %d)", m, resto);
        m = tactil_muescas(&resto, -90, 40);
        CK(m == -2 && resto == 0, "y hacia el otro lado se descuenta (%d, %d)", m, resto);
        CK(tactil_muescas(&resto, 500, 0) == 0 && resto == 0, "una aplicacion sin rueda: nada");
    }

    /* 15. SOMA_918_FUZZ_COBERTURA: fotogramas al azar (0 a 10 dedos, ids, posiciones y tiempos cualesquiera, a veces hacia atras),
     * con y sin zona: nada se sale de la pantalla ni de la cola, y al soltar todo y esperar, el gesto se acaba (nada se queda activo) */
    {   uint32_t sd = 918; int malos = 0, colgados = 0; uint64_t ms = 30000;
        for (int it = 0; it < 200000; it++) {
            struct tactil_marco f; memset(&f, 0, sizeof f);
            sd = sd * 1103515245u + 12345u; f.n = (uint8_t)((sd >> 16) % 4 == 0 ? (sd >> 8) % 11 : (sd >> 8) % 3);
            for (int k = 0; k < f.n; k++) { sd = sd * 1103515245u + 12345u; f.c[k].id = (uint16_t)(sd >> 24) % 5; f.c[k].toca = 1; f.c[k].x = (uint16_t)(sd >> 3); sd = sd * 1103515245u + 12345u; f.c[k].y = (uint16_t)(sd >> 5); }
            sd = sd * 1103515245u + 12345u; ms += (sd >> 16) % 9 == 0 ? 2000 : (sd >> 16) % 40; if ((sd >> 12) % 97 == 0) ms -= 30;   /* a veces hacia atras */
            G.zona = (sd >> 20) & 1 ? zona_izq : (sd >> 21) & 1 ? zona_si : 0;
            tactil_gesto_marco(&G, &f, ms); tactil_gesto_reloj(&G, ms);
            struct tactil_ev e; while (tactil_gesto_saca(&G, &e)) if (e.x < 0 || e.x >= 1920 || e.y < 0 || e.y >= 1080 || e.botones > 3) malos++;
            if ((it & 1023) == 1023) {                                     /* soltar todo y esperar: se acaba */
                suelta(ms); for (int k = 0; k < 400 && tactil_gesto_activo(&G); k++) { ms += 16; tactil_gesto_reloj(&G, ms); (void)saca(); }
                if (tactil_gesto_activo(&G)) colgados++;
            }
        }
        CK(!malos && !colgados, "SOMA_918: 200000 fotogramas al azar: ningun evento fuera de la pantalla (%d) y nada colgado (%d)", malos, colgados);
    }

    printf("test_tactil_910: %s\n", fallos ? "FALLOS" : "TODO BIEN");
    return fallos ? 1 : 0;
}
