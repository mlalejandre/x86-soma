/* SOMA_711_32X: el programa de los SH-2 del cartucho de prueba del 32X (ver tests/asm/s32x_711_sh.s). Los resultados van a la
 * SDRAM (0x0603E000, R[]) para que los mire tests/test_32x_711.c, y algunos a los registros de comunicacion para la 68000.
 *   sh4-linux-gnu-gcc -mb -m4-nofpu -mdiv=call-div1 -O2 -ffreestanding -fno-builtin -S (y las macros de s32x_mac_711.s) */
#include <stdint.h>
#define SIS ((volatile uint16_t *)0x20004000)
#define VDP ((volatile uint16_t *)0x20004100)
#define PAL ((volatile uint16_t *)0x20004200)
#define FB  ((volatile uint16_t *)0x24000000)
#define R   ((volatile uint32_t *)0x2603E000)
#define DIVU ((volatile int32_t *)0xFFFFFF00)
uint32_t prueba(uint32_t *sal);
void abre_int(void);
void duerme(void);

void int_v(void) { SIS[0x16 / 2] = 1; R[8]++; }
void int_cmd(void) { SIS[0x1A / 2] = 1; R[11]++; }
static uint32_t muestra;
void int_pwm(void)
{
    SIS[0x1C / 2] = 1;
    uint16_t v = ((muestra / 25) & 1) ? 785 : 262;          /* 22 kHz / 50 = 440 Hz */
    SIS[0x38 / 2] = v;
    muestra++; R[13] = muestra;
}
void int_wdt(void)
{
    *(volatile uint16_t *)0xFFFFFE80 = 0xA527;               /* OVF a 0, sigue en intervalo, /8192 */
    R[12]++;
}

void maestro(void)
{
    R[0] = 0x4D414553;                                      /* "MAES": ha arrancado */
    R[1] = prueba((uint32_t *)0x26030000);
    /* la division del chip */
    DIVU[0] = 7; DIVU[1] = -100; R[2] = (uint32_t)DIVU[5]; R[3] = (uint32_t)DIVU[4];
    DIVU[0] = 3; DIVU[4] = 1; DIVU[5] = 0; R[4] = (uint32_t)DIVU[5];
    /* el temporizador libre cuenta */
    {   volatile uint8_t *frt = (volatile uint8_t *)0xFFFFFE10;
        frt[6] = 0;                                         /* /8 */
        uint16_t a = (uint16_t)(frt[2] << 8); a |= frt[3];
        for (volatile int i = 0; i < 200; i++) {}
        uint16_t b = (uint16_t)(frt[2] << 8); b |= frt[3];
        R[7] = (uint16_t)(b - a); }
    /* espera a que la 68000 le de el VDP */
    while (!(SIS[0] & 0x8000)) {}
    PAL[0] = 0; PAL[1] = 0x001F; PAL[2] = 0x8000 | 0x03E0; PAL[3] = 0x7C00; PAL[4] = 0x03FF;
    for (int y = 0; y < 224; y++) FB[y] = (uint16_t)(0x100 + y * 160);
    for (int y = 0; y < 224; y++)
        for (int x = 0; x < 160; x++) FB[0x100 + y * 160 + x] = x < 80 ? 0x0101 : 0x0202;
    VDP[2] = 159; VDP[3] = 0x100 + 200 * 160; VDP[4] = 0x0303;          /* relleno automatico: la linea 200 */
    while (VDP[5] & 2) {}
    *(volatile uint16_t *)(0x24020000 + (0x100 + 10 * 160 + 5) * 2) = 0x0400;   /* linea 10, punto 10: color 4; el 11 no cambia */
    VDP[0] = 1;                                             /* bytes con paleta, el 32X delante */
    VDP[5] = 1;                                             /* que se vea el banco 1 (en el siguiente retrazado) */
    while (!(VDP[5] & 1)) {}
    R[5] = 0x56444F4B;                                      /* "VDOK" */
    SIS[0] = 8;                                             /* la interrupcion V */
    abre_int();
    /* la cola DREQ: 16 palabras de la 68000 a la SDRAM por la DMA */
    {   volatile uint32_t *dma = (volatile uint32_t *)0xFFFFFF80;
        dma[0] = 0x20004012; dma[1] = 0x26038000; dma[2] = 16; dma[3] = 0x4401;   /* destino +, origen fijo, palabras, DREQ */
        *(volatile uint32_t *)0xFFFFFFB0 = 1;
        SIS[0x2C / 2] = 1;
        while (!(dma[3] & 2)) {}
        uint32_t s = 0; volatile uint16_t *d = (volatile uint16_t *)0x26038000;
        for (int i = 0; i < 16; i++) s += d[i];
        R[6] = s;
        SIS[0x2C / 2] = 2; }
    /* el mando (lo pasa la 68000) cambia el color 1 */
    for (;;) {
        uint16_t p = SIS[0x2E / 2];
        PAL[1] = (p & 0x10) ? 0x03FF : 0x001F;              /* B: amarillo; si no, rojo */
        R[9] = p;
        duerme();
    }
}

void esclavo(void)
{
    R[10] = 0x45534C41;                                     /* "ESLA" */
    SIS[0x32 / 2] = 1047;                                   /* 22 kHz */
    SIS[0x30 / 2] = 0x0105;                                 /* interrupcion en cada pulso; los dos canales */
    SIS[0] = 3;                                             /* CMD y PWM */
    *(volatile uint16_t *)0xFFFFFEE4 = 0x5100;              /* VCRWDT */
    *(volatile uint16_t *)0xFFFFFEE2 = 0x0020;              /* IPRA: el perro guardian, nivel 2 */
    *(volatile uint16_t *)0xFFFFFE80 = 0x5A00;              /* WTCNT = 0 */
    *(volatile uint16_t *)0xFFFFFE80 = 0xA527;              /* intervalo, en marcha, /8192 */
    abre_int();
    for (;;) duerme();
}
