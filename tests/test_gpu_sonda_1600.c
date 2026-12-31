/* SOMA_1600_GPU_SONDA: prueba de anfitrion de la sonda de la grafica (src/arch/x86_64/gpu_sonda.c) con un hardware simulado.
 * La sonda no puede escribir: struct gs_acceso solo tiene lecturas. Aqui se le pone el estado que deja el firmware en un portatil con
 * UHD 620 (el panel por el transcodificador eDP, un plano encendido, puntero y escaladores apagados) y se comprueba que:
 *   - dice que grafica es, cuanta memoria tiene reservada y cuanto mide su tabla de direcciones;
 *   - entiende el transcodificador eDP (por eso PIPECONF de A, B y C sale apagado en el T480s) y la tuberia que lo alimenta;
 *   - describe el plano del panel (formato, bytes por linea, tamano) y encuentra su memoria fisica por la tabla;
 *   - el resumen dice lo que el plan necesita: puntero libre y sin reparto, planos y escaladores libres, ahorro y retrazado;
 *   - sin grafica Intel, con una generacion que no conoce, con el firmware habiendo encendido cosas, y con un bufer corto;
 *   - `pantalla grafica lee`: registros sueltos en crudo y su modo de uso. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "gpu_sonda.h"

static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { fallos++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
#define HAY(t, que) CK(strstr((t), (que)) != NULL, "falta \"%s\"", (que))
#define NO_HAY(t, que) CK(strstr((t), (que)) == NULL, "sobra \"%s\"", (que))

struct maq {
    uint32_t pci0[64], pci2[64];                       /* configuracion de 00:00.0 y 00:02.0 */
    struct { uint32_t off, v; } reg[64]; int nreg;
    struct { uint32_t i; uint64_t v; } gtt[8]; int ngtt;
    uint32_t dsl, rc6, rc6_paso, esperado_ms, lecturas;
};
static void pon(struct maq *m, uint32_t off, uint32_t v) { m->reg[m->nreg].off = off; m->reg[m->nreg].v = v; m->nreg++; }
static void cambia(struct maq *m, uint32_t off, uint32_t v) { for (int i = 0; i < m->nreg; i++) if (m->reg[i].off == off) { m->reg[i].v = v; return; } pon(m, off, v); }
static uint32_t f_pci(void *c, uint32_t dev, uint32_t off) { struct maq *m = c; return dev == 2 ? m->pci2[(off & 0xFCu) >> 2] : dev == 0 ? m->pci0[(off & 0xFCu) >> 2] : 0xFFFFFFFFu; }
static uint32_t f_reg(void *c, uint32_t off)
{
    struct maq *m = c;
    m->lecturas++;
    if (off >= GS_REG_MAX || (off & 3u)) { fallos++; printf("FALLO: lectura fuera de los registros: 0x%x\n", off); return 0; }
    if (off == 0x70000u) return m->dsl;                /* la linea de barrido de la tuberia A */
    if (off == 0x138108u) return m->rc6;
    for (int i = 0; i < m->nreg; i++) if (m->reg[i].off == off) return m->reg[i].v;
    return 0;
}
static uint64_t f_gtt(void *c, uint32_t i) { struct maq *m = c; for (int k = 0; k < m->ngtt; k++) if (m->gtt[k].i == i) return m->gtt[k].v; return 0; }
static void f_espera(void *c, uint32_t ms) { struct maq *m = c; m->esperado_ms += ms; m->dsl = (m->dsl + ms * 66u) % 1112u; if (ms >= 100u) m->rc6 += m->rc6_paso; }

/* un portatil con UHD 620 tal como lo deja el firmware */
static void portatil(struct maq *m)
{
    memset(m, 0, sizeof *m);
    m->pci2[0x00 >> 2] = 0x59178086u; m->pci2[0x04 >> 2] = 0x00100407u; m->pci2[0x08 >> 2] = 0x03000007u;
    m->pci2[0x10 >> 2] = 0xEB000004u; m->pci2[0x18 >> 2] = 0xC000000Cu; m->pci2[0x34 >> 2] = 0x40u; m->pci2[0x3C >> 2] = 0x0000010Bu;
    m->pci2[0x40 >> 2] = 0x00007009u; m->pci2[0x70 >> 2] = 0x0000AC10u; m->pci2[0xAC >> 2] = 0x0000D005u; m->pci2[0xD0 >> 2] = 0x00000001u;
    m->pci2[0x50 >> 2] = 0x02C1u; m->pci0[0x50 >> 2] = 0x02C1u; m->pci2[0x5C >> 2] = 0x8A000000u; m->pci2[0xFC >> 2] = 0x89F5C018u;
    pon(m, 0x7F008, 0xC0000000u); pon(m, 0x6F400, 0x82000002u);
    pon(m, 0x6F000, (2079u << 16) | 1919u); pon(m, 0x6F00C, (1111u << 16) | 1079u);
    pon(m, 0x6001C, (1919u << 16) | 1079u);
    pon(m, 0x70180, 0x84000000u); pon(m, 0x70188, 120u); pon(m, 0x70190, (1079u << 16) | 1919u); pon(m, 0x7019C, 0x00100000u);
    pon(m, 0x70240, 0x80004030u); pon(m, 0x7027C, (0x37Bu << 16) | 0u);
    pon(m, 0x44404, 0xFFFFFFFFu);
    m->gtt[0].i = 0; m->gtt[0].v = 0x8A000003ull; m->gtt[1].i = 0x100; m->gtt[1].v = 0x8A100003ull; m->ngtt = 2;
    m->dsl = 500; m->rc6 = 0x00123456u; m->rc6_paso = 150000u;
}

int main(void)
{
    static char t[32768];
    struct maq m; struct gs_acceso a = { f_pci, f_reg, f_gtt, f_espera, &m };

    /* --- el portatil, sin que SOMA haya encontrado el barrido */
    portatil(&m);
    uint32_t n = gpu_sonda_texto(&a, 0, t, sizeof t);
    CK(n == strlen(t) && n > 3000 && n + 1 < sizeof t, "longitud %u", n);
    HAY(t, "Solo lectura"); HAY(t, "0x8086:0x5917"); HAY(t, "UHD 620 (Kaby Lake R)"); HAY(t, "generacion 9, la que conoce esta sonda");
    HAY(t, "memoria si, bus master si"); HAY(t, "BAR0 (registros y tabla de direcciones) 0x00000000eb000000"); HAY(t, "MSI en 0xac (apagada)");
    HAY(t, "memoria reservada 64 MiB, tabla de direcciones 8 MiB (1048576 entradas, 4096 MiB direccionables)");
    HAY(t, "la memoria reservada empieza en 0x8a000000");
    HAY(t, "transcodificador eDP: CONF 0xc0000000"); HAY(t, "encendido: 1920x1080 visibles de 2080x1112; puerto A, DisplayPort, 8 bits por color, 2 carriles; lo alimenta la tuberia A");
    HAY(t, "transcodificador A: CONF 0x00000000");                    /* lo que confundia al 903: A, B y C salen apagados */
    HAY(t, "tuberia A: SRC 0x077f0437 (1920x1080), linea de barrido 500 y 3 ms despues 698 (se mueve)"); HAY(t, "tuberia B: SRC 0x00000000 (1x1), linea de barrido 0 y 3 ms despues 0 (parada)");
    HAY(t, "tuberia del panel para lo que sigue: A (la primera con el plano 1 encendido, o la A)");
    HAY(t, "tuberia A, plano 1: CTL 0x84000000 encendido, RGB 8:8:8:8, orden BGRX, lineal, giro 0"); HAY(t, "(7680 bytes por linea)"); HAY(t, "tamano 1920x1080");
    HAY(t, "reparto del bufer: bloques 0 a 891, marca 0: 0x80004030 (activa, 48 bloques, 1 lineas)");
    HAY(t, "tuberia A, plano 2: CTL 0x00000000 apagado"); HAY(t, "tuberia A, puntero: CTL 0x00000000 apagado");
    HAY(t, "tuberia B: sin planos ni puntero encendidos");
    HAY(t, "es la entrada 256 de la tabla: 0x000000008a100003, presente, memoria fisica 0x000000008a100000 (dentro de la reservada)");
    HAY(t, "1A: CTRL 0x00000000 apagado"); HAY(t, "1C: CTRL"); NO_HAY(t, "2C: CTRL");
    HAY(t, "compresion del bufer (FBC): CTL 0x00000000 apagada"); HAY(t, "firmware DMC sin cargar");
    HAY(t, "avanza 150000 (si la unidad es 1,28 us, unos 192 ms descansando de 250)");
    HAY(t, "tuberia A: ISR 0x00000000 IMR 0xffffffff IIR 0x00000000 IER 0x00000000; retrazado (bit 0): sin habilitar, enmascarada");
    HAY(t, "puntero por hardware: apagado, libre; SIN reparto del bufer de pantalla: habra que darselo");
    HAY(t, "planos de la tuberia del panel: 1 encendido, 2 apagado, libre, 3 apagado, libre (lo comparte con el puntero)");
    HAY(t, "escaladores de esa tuberia: 1 libre, 2 libre"); HAY(t, "la superficie del panel esta en la memoria reservada; tabla de 8 MiB, reservada de 64 MiB");
    HAY(t, "retrazado por interrupcion: maestra apagada, la del panel sin habilitar y enmascarada");
    HAY(t, "ahorro: reposo del motor SI (el contador avanza), FBC no, PSR no, PSR2 no, estados DC no, firmware DMC no");
    HAY(t, "  DC_STATE_EN 0x045504 = 0x00000000"); HAY(t, "  PLANE_WM_1A_1 0x070244 = "); HAY(t, "  RC_CONTROL 0x00a090 = ");
    CK(strstr(t, "-- fin de la sonda --") != NULL && t[n - 1] == '\n', "no acaba bien");
    CK(m.esperado_ms >= 250 && m.esperado_ms < 400, "espera %u ms", m.esperado_ms);

    /* --- con el barrido del 885 encontrado, y con el firmware habiendo encendido puntero, escalador, ahorro e interrupciones */
    portatil(&m);
    pon(&m, 0x70080, 0x04000027u); pon(&m, 0x7017C, (0x383u << 16) | 0x37Cu); pon(&m, 0x68180, 0x80000000u); pon(&m, 0x68174, (1920u << 16) | 1080u);
    pon(&m, 0x68280, 0x80000000u | (2u << 25)); pon(&m, 0x43208, 0x80000000u); pon(&m, 0x6F800, 0x80000000u); pon(&m, 0x6F840, 0x40000000u);
    pon(&m, 0x45504, 2u); pon(&m, 0x80000, 0x12345678u); pon(&m, 0x44200, 0x80000000u); pon(&m, 0x4440C, 1u);
    cambia(&m, 0x44404, 0xFFFFFFFEu);                                 /* IMR de la tuberia A sin mascara en el bit 0 */
    m.rc6_paso = 0;
    struct gs_pantalla pt = { 1920, 1080, 32, 0xC0000000ull, 1, 0, 16683, 1112, 1080 };
    n = gpu_sonda_texto(&a, &pt, t, sizeof t);
    HAY(t, "la del firmware: 1920x1080, 32 bits, framebuffer en 0x00000000c0000000"); HAY(t, "en uso, tuberia A, 16683 us por cuadro (59,94 Hz), 1080 lineas visibles de 1112");
    HAY(t, "tuberia del panel para lo que sigue: A (la del barrido)");
    HAY(t, "puntero: CTL 0x04000027 encendido, 64x64 ARGB"); HAY(t, "1A: CTRL 0x80000000 encendido, escala la salida de la tuberia, ventana 1920x1080 en 0,0");
    HAY(t, "2A: CTRL 0x84000000 encendido, escala el plano 2");
    HAY(t, "PSR): CTL 0x80000000 encendido, estado 0x40000000 (el panel se refresca solo ahora mismo)"); HAY(t, "DC_STATE_EN 0x00000002 (hasta DC6); firmware DMC cargado");
    HAY(t, "NO avanza (el motor no entra en reposo, o el contador no existe)"); HAY(t, "retrazado (bit 0): habilitada, sin mascara");
    HAY(t, "puntero por hardware: YA encendido por el firmware; tiene reparto del bufer de pantalla"); HAY(t, "escaladores de esa tuberia: 1 en uso, 2 en uso");
    HAY(t, "maestra encendida, la del panel habilitada y sin mascara"); HAY(t, "reposo del motor NO se ve, FBC si, PSR si, PSR2 no, estados DC si, firmware DMC si");

    /* --- sin grafica Intel (QEMU): se dice y no se lee ningun registro */
    portatil(&m); m.pci2[0] = 0x11111234u;
    n = gpu_sonda_texto(&a, 0, t, sizeof t);
    HAY(t, "No hay una grafica Intel en 00:02.0"); NO_HAY(t, "== Memoria"); HAY(t, "-- fin de la sonda --");
    CK(m.lecturas == 0, "se leyeron %u registros de una grafica que no es Intel", m.lecturas);
    portatil(&m); m.pci2[0x08 >> 2] = 0x02000000u;                    /* Intel, pero no es una grafica */
    (void)gpu_sonda_texto(&a, 0, t, sizeof t);
    HAY(t, "No hay una grafica Intel en 00:02.0");

    /* --- una generacion que la sonda no conoce: se avisa y se sigue (los valores en crudo valen igual) */
    portatil(&m); m.pci2[0] = 0x9A498086u;
    (void)gpu_sonda_texto(&a, 0, t, sizeof t);
    HAY(t, "sin nombre en la lista de la sonda; generacion NO reconocida"); HAY(t, "== Registros en crudo");

    /* --- memoria reservada grande (codigos de 0xF0 en adelante: de 4 en 4 MiB) y sin tabla */
    portatil(&m); m.pci2[0x50 >> 2] = 0xF101u;
    (void)gpu_sonda_texto(&a, 0, t, sizeof t);
    HAY(t, "memoria reservada 8 MiB, tabla de direcciones 0 MiB (0 entradas, 0 MiB direccionables)");

    /* --- un bufer corto: nunca se escribe fuera y siempre acaba en cero */
    for (uint32_t cap = 0; cap < 600; cap += 37) {
        char *b = malloc(cap + 1u); memset(b, 'Z', cap + 1u);
        portatil(&m);
        uint32_t k = gpu_sonda_texto(&a, 0, b, cap);
        CK(b[cap] == 'Z' && (cap == 0 || (k < cap && b[k] == 0 && strlen(b) == k)), "bufer de %u: longitud %u", cap, k);
        free(b);
    }

    /* --- registros sueltos */
    portatil(&m);
    n = gpu_sonda_lee_texto(&a, 0x70180, 3, t, sizeof t);
    CK(strcmp(t, "  0x070180 = 0x84000000\n  0x070184 = 0x00000000\n  0x070188 = 0x00000078\n") == 0 && n == strlen(t), "lee: %s", t);
    (void)gpu_sonda_lee_texto(&a, 0x70180, 0, t, sizeof t);
    CK(strcmp(t, "  0x070180 = 0x84000000\n") == 0, "lee sin cuenta: %s", t);
    (void)gpu_sonda_lee_texto(&a, 0x70182, 1, t, sizeof t); HAY(t, "multiplo de 4");
    (void)gpu_sonda_lee_texto(&a, 0x200000, 1, t, sizeof t); HAY(t, "por debajo de 0x200000");
    n = gpu_sonda_lee_texto(&a, 0x1FFFF8, 500, t, sizeof t);          /* como mucho 64 y sin pasar del final */
    CK(strcmp(t, "  0x1ffff8 = 0x00000000\n  0x1ffffc = 0x00000000\n") == 0, "lee al final: %s", t);
    n = gpu_sonda_lee_texto(&a, 0x40000, 500, t, sizeof t);
    { uint32_t lineas = 0; for (uint32_t i = 0; i < n; i++) if (t[i] == '\n') lineas++; CK(lineas == 64, "%u lineas", lineas); }

    /* SOMA_1611_BANCO_PORTATIL: en el T480s el firmware pone el panel en la direccion 0 de la tabla: es una direccion como otra */
    portatil(&m); cambia(&m, 0x7019C, 0u);
    (void)gpu_sonda_texto(&a, &pt, t, sizeof t);
    HAY(t, "la superficie del panel (0x00000000) es la entrada 0 de la tabla"); HAY(t, "la superficie del panel esta en la memoria reservada");
    HAY(t, "de las primeras 8192 entradas (32 MiB): 2 presentes, 1 seguidas desde la 0 (0 MiB)");
    printf("test_gpu_sonda_1600: %d comprobaciones, %d fallos\n", total, fallos);
    return fallos ? 1 : 0;
}
