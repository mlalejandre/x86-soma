/* SOMA_382_MANDOS: prueba de anfitrion de src/core/mandos.c (descriptores HID, Xbox 360 y One, perfiles, captura y guardado). */
#include <stdio.h>
#include <string.h>
#include "mandos.h"

static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { fallos++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* un mando generico (el habitual "USB Gamepad" de 0079:0006): X Y Z Z Rz de 8 bits, cruceta de 4 bits con estado nulo, 12 botones y 8 bits del fabricante */
static const uint8_t GENERICO[] = {
    0x05,0x01, 0x09,0x04, 0xA1,0x01, 0xA1,0x02, 0x75,0x08, 0x95,0x05, 0x15,0x00, 0x26,0xFF,0x00, 0x35,0x00, 0x46,0xFF,0x00,
    0x09,0x30, 0x09,0x31, 0x09,0x32, 0x09,0x32, 0x09,0x35, 0x81,0x02,
    0x75,0x04, 0x95,0x01, 0x25,0x07, 0x46,0x3B,0x01, 0x65,0x14, 0x09,0x39, 0x81,0x42,
    0x65,0x00, 0x75,0x01, 0x95,0x0C, 0x25,0x01, 0x45,0x01, 0x05,0x09, 0x19,0x01, 0x29,0x0C, 0x81,0x02,
    0x06,0x00,0xFF, 0x75,0x01, 0x95,0x08, 0x25,0x01, 0x45,0x01, 0x09,0x01, 0x81,0x02, 0xC0,
    0xA1,0x02, 0x75,0x08, 0x95,0x07, 0x46,0xFF,0x00, 0x26,0xFF,0x00, 0x09,0x02, 0x91,0x02, 0xC0, 0xC0 };
/* como el de un DualShock 4: informe 1, LX LY RX RY, cruceta, 14 botones, contador, L2 R2 (Rx Ry) y datos del fabricante */
static const uint8_t DS4[] = {
    0x05,0x01, 0x09,0x05, 0xA1,0x01, 0x85,0x01, 0x09,0x30, 0x09,0x31, 0x09,0x32, 0x09,0x35, 0x15,0x00, 0x26,0xFF,0x00, 0x75,0x08, 0x95,0x04, 0x81,0x02,
    0x09,0x39, 0x15,0x00, 0x25,0x07, 0x35,0x00, 0x46,0x3B,0x01, 0x65,0x14, 0x75,0x04, 0x95,0x01, 0x81,0x42, 0x65,0x00,
    0x05,0x09, 0x19,0x01, 0x29,0x0E, 0x15,0x00, 0x25,0x01, 0x75,0x01, 0x95,0x0E, 0x81,0x02,
    0x06,0x00,0xFF, 0x09,0x20, 0x75,0x06, 0x95,0x01, 0x15,0x00, 0x25,0x7F, 0x81,0x02,
    0x05,0x01, 0x09,0x33, 0x09,0x34, 0x15,0x00, 0x26,0xFF,0x00, 0x75,0x08, 0x95,0x02, 0x81,0x02,
    0x06,0x00,0xFF, 0x09,0x21, 0x95,0x36, 0x81,0x02, 0xC0 };
/* dos informes (2: otra cosa; 3: el mando), ejes de 16 bits con signo y la cruceta como cuatro botones (0x90-0x93) */
static const uint8_t MULTI[] = {
    0x05,0x01, 0x09,0x05, 0xA1,0x01,
    0x85,0x02, 0x06,0x00,0xFF, 0x09,0x01, 0x75,0x08, 0x95,0x03, 0x81,0x02,
    0x85,0x03, 0x05,0x01, 0x09,0x30, 0x09,0x31, 0x16,0x00,0x80, 0x26,0xFF,0x7F, 0x75,0x10, 0x95,0x02, 0x81,0x02,
    0x09,0x90, 0x09,0x91, 0x09,0x92, 0x09,0x93, 0x15,0x00, 0x25,0x01, 0x75,0x01, 0x95,0x04, 0x81,0x02,
    0x75,0x04, 0x95,0x01, 0x81,0x03,
    0x05,0x09, 0x19,0x01, 0x29,0x08, 0x95,0x08, 0x75,0x01, 0x81,0x02, 0xC0 };
/* el del DualSense (mando de PS5) por USB: informe 1 con X Y Z Rz Rx Ry, contador, cruceta, 15 botones y datos del fabricante */
static const uint8_t DUALSENSE[] = {
    0x05,0x01, 0x09,0x05, 0xA1,0x01, 0x85,0x01, 0x09,0x30, 0x09,0x31, 0x09,0x32, 0x09,0x35, 0x09,0x33, 0x09,0x34, 0x15,0x00, 0x26,0xFF,0x00, 0x75,0x08, 0x95,0x06, 0x81,0x02,
    0x06,0x00,0xFF, 0x09,0x20, 0x95,0x01, 0x81,0x02,
    0x05,0x01, 0x09,0x39, 0x15,0x00, 0x25,0x07, 0x35,0x00, 0x46,0x3B,0x01, 0x65,0x14, 0x75,0x04, 0x95,0x01, 0x81,0x42, 0x65,0x00,
    0x05,0x09, 0x19,0x01, 0x29,0x0F, 0x15,0x00, 0x25,0x01, 0x75,0x01, 0x95,0x0F, 0x81,0x02,
    0x06,0x00,0xFF, 0x09,0x21, 0x95,0x0D, 0x81,0x02,
    0x06,0x00,0xFF, 0x09,0x22, 0x15,0x00, 0x26,0xFF,0x00, 0x75,0x08, 0x95,0x34, 0x81,0x02,
    0x85,0x02, 0x09,0x23, 0x95,0x2F, 0x91,0x02, 0xC0 };
/* un teclado: no es un mando */
static const uint8_t TECLADO[] = { 0x05,0x01, 0x09,0x06, 0xA1,0x01, 0x05,0x07, 0x19,0xE0, 0x29,0xE7, 0x15,0x00, 0x25,0x01, 0x75,0x01, 0x95,0x08, 0x81,0x02, 0xC0 };
/* botones en matriz (cada hueco de 8 bits trae el numero del boton pulsado) */
static const uint8_t MATRIZ[] = { 0x05,0x01, 0x09,0x04, 0xA1,0x01, 0x05,0x09, 0x19,0x01, 0x29,0x10, 0x15,0x01, 0x25,0x10, 0x75,0x08, 0x95,0x02, 0x81,0x00,
                                  0x05,0x01, 0x09,0x30, 0x09,0x31, 0x15,0x81, 0x25,0x7F, 0x75,0x08, 0x95,0x02, 0x81,0x02, 0xC0 };

int main(void)
{
    struct mando_disp d; struct mando_estado e; char nb[64];
    /* ---- descriptores */
    CK(mandos_es_mando(GENERICO, sizeof GENERICO) && mandos_es_mando(DS4, sizeof DS4) && !mandos_es_mando(TECLADO, sizeof TECLADO), "que es un mando");
    CK(mandos_parsea(GENERICO, sizeof GENERICO, &d) == 0 && d.botones == 12 && d.hat && !d.con_id && (d.ejes & 0x27) == 0x27, "generico: 12 botones, cruceta, X Y Z Rz (%d %d %x)", d.botones, d.hat, d.ejes);
    { uint8_t r[8] = { 0x80, 0x00, 0x80, 0x80, 0xFF, 0x0F | (0x05 << 4), 0x20, 0x00 };   /* Y arriba del todo, Rz a tope, cruceta suelta, botones 1 y 3 y 10 */
      memset(&e, 0, sizeof e); e.hat = -1; mandos_decodifica(&d, r, sizeof r, &e);
      CK(e.ejes[0] > -200 && e.ejes[0] < 200 && e.ejes[1] == -32768 && e.ejes[5] == 32767, "ejes: %d %d %d", e.ejes[0], e.ejes[1], e.ejes[5]);
      CK(e.hat == -1, "cruceta suelta (valor nulo 15): %d", e.hat);
      CK(e.botones == ((1u << 0) | (1u << 2) | (1u << 9)), "botones 1, 3 y 10: %08X", e.botones);
      r[5] = 0x02; mandos_decodifica(&d, r, sizeof r, &e); CK(e.hat == 2 && e.botones == (1u << 9), "cruceta a la derecha y solo el 10: %d %08X", e.hat, e.botones); }
    CK(mandos_parsea(DS4, sizeof DS4, &d) == 0 && d.con_id && d.botones == 14 && (d.ejes & 0x3F) == 0x3F, "DS4: informe con identificador, 14 botones, 6 ejes");
    { uint8_t r[64]; memset(r, 0, sizeof r); r[0] = 1; r[1] = 0x80; r[2] = 0x80; r[3] = 0x80; r[4] = 0x80; r[5] = 0x08 | 0x20; r[6] = 0x01 | 0x20; r[8] = 0x00; r[9] = 0xFF;
      memset(&e, 0, sizeof e); mandos_decodifica(&d, r, sizeof r, &e);
      CK(e.hat == -1 && e.botones == ((1u << 1) | (1u << 4) | (1u << 9)), "DS4: Cruz, L1 y Options: %08X hat %d", e.botones, e.hat);
      CK(e.ejes[3] == -32768 && e.ejes[4] == 32767, "DS4: L2 suelto y R2 a fondo: %d %d", e.ejes[3], e.ejes[4]);
      r[0] = 2; r[5] = 0x00; struct mando_estado e2 = e; mandos_decodifica(&d, r, sizeof r, &e2);
      CK(!memcmp(&e, &e2, sizeof e), "un informe de otro identificador no toca nada"); }
    CK(mandos_parsea(MULTI, sizeof MULTI, &d) == 0 && d.con_id && d.botones == 8 && d.hat && (d.ejes & 3) == 3, "dos informes, ejes con signo y cruceta en botones");
    { uint8_t r[7] = { 3, 0x00, 0x80, 0xFF, 0x7F, 0x01 | 0x08, 0x81 };     /* X = -32768, Y = 32767, arriba + izquierda, botones 1 y 8 */
      memset(&e, 0, sizeof e); mandos_decodifica(&d, r, sizeof r, &e);
      CK(e.ejes[0] == -32768 && e.ejes[1] == 32767, "ejes de 16 bits con signo: %d %d", e.ejes[0], e.ejes[1]);
      CK(e.hat == 7 && e.botones == 0x81, "cruceta arriba-izquierda (7) y botones 1 y 8: %d %08X", e.hat, e.botones);
      uint8_t corto[3] = { 3, 0, 0 }; struct mando_estado e2 = e; mandos_decodifica(&d, corto, sizeof corto, &e2); CK(e2.botones == e.botones, "un informe corto no lee de mas"); }
    CK(mandos_parsea(TECLADO, sizeof TECLADO, &d) != 0, "un teclado no se parsea como mando");
    CK(mandos_parsea(MATRIZ, sizeof MATRIZ, &d) == 0, "botones en matriz");
    { uint8_t r[4] = { 3, 12, 0x81, 0x7F }; memset(&e, 0, sizeof e); mandos_decodifica(&d, r, sizeof r, &e);
      CK(e.botones == ((1u << 2) | (1u << 11)) && e.ejes[0] == -32768 && e.ejes[1] == 32767, "matriz: botones 3 y 12; ejes de 8 bits con signo: %08X %d %d", e.botones, e.ejes[0], e.ejes[1]); }
    { uint8_t basura[300]; for (int i = 0; i < 300; i++) basura[i] = (uint8_t)(i * 37 + 11); mandos_parsea(basura, sizeof basura, &d); mandos_parsea(GENERICO, 7, &d); CK(1, "descriptores rotos sin salirse"); }

    /* ---- DualSense (PS5) */
    CK(mandos_parsea(DUALSENSE, sizeof DUALSENSE, &d) == 0 && d.con_id && d.botones == 15 && d.hat && (d.ejes & 0x3F) == 0x3F, "DualSense: 15 botones, cruceta y 6 ejes");
    {   /* LX a la izquierda, R2 a fondo, cruceta abajo, Cruz, Circulo, Options, PS y el boton de silencio */
        uint8_t r[64]; memset(r, 0, sizeof r);
        r[0] = 1; r[1] = 0x00; r[2] = 0x80; r[3] = 0x80; r[4] = 0x80; r[5] = 0x00; r[6] = 0xFF; r[7] = 0x33;
        r[8] = 0x04 | 0x20 | 0x40; r[9] = 0x20; r[10] = 0x01 | 0x04;
        memset(&e, 0, sizeof e); mandos_decodifica(&d, r, sizeof r, &e);
        CK(e.hat == 4 && e.botones == ((1u << 1) | (1u << 2) | (1u << 9) | (1u << 12) | (1u << 14)), "DualSense: abajo, Cruz, Circulo, Options, PS y silencio: %d %08X", e.hat, e.botones);
        CK(e.ejes[0] == -32768 && e.ejes[4] == 32767 && e.ejes[3] == -32768, "DualSense: stick izquierdo, R2 a fondo y L2 suelto: %d %d %d", e.ejes[0], e.ejes[4], e.ejes[3]);
        mandos_reinicia();
        int ps = mandos_conecta(1, MT_HID, 0x054C, 0x0CE6, "DualSense", DUALSENSE, sizeof DUALSENSE);
        r[6] = 0x00; r[8] = 0x08; r[9] = 0; r[10] = 0; mandos_informe(ps, r, sizeof r);     /* reposo */
        r[8] = 0x00 | 0x20; r[9] = 0x20 | 0x10; r[10] = 0x01; r[6] = 0xFF; mandos_informe(ps, r, sizeof r);
        uint32_t f = mandos_funciones_jugador(0);
        CK(f == ((1u << MF_ARRIBA) | (1u << MF_SUR) | (1u << MF_START) | (1u << MF_SELECT) | (1u << MF_PAUSA)), "DualSense: arriba, Cruz = abajo, Options = Start, Create = Select, PS = pausa (R2 no hace nada): %08X", f);
        char nb2[48];
        CK(!strcmp(mandos_nombre_control(MC_BOTON(14), MT_HID, 0x054C, nb2, sizeof nb2), "Panel t\303\241ctil") && !strcmp(mandos_nombre_control(MC_EJE(4, 1), MT_HID, 0x054C, nb2, sizeof nb2), "R2")
           && !strcmp(mandos_nombre_control(MC_EJE(5, 0), MT_HID, 0x054C, nb2, sizeof nb2), "Stick der. arriba"), "DualSense: nombres (panel, R2, stick derecho)");
        uint8_t o[64]; int n = mandos_informe_luz(0x054C, 0x0CE6, 0, o, sizeof o);
        CK(n == 48 && o[0] == 0x02 && o[2] == 0x14 && o[44] == 0x04 && o[45] == 0 && o[47] == 255, "DualSense: luz azul y un LED de jugador");
        n = mandos_informe_luz(0x054C, 0x0CE6, 1, o, sizeof o); CK(n == 48 && o[44] == 0x0A && o[45] == 255 && o[47] == 0, "DualSense: jugador 2, luz roja y dos LED");
        n = mandos_informe_luz(0x054C, 0x09CC, 0, o, sizeof o); CK(n == 32 && o[0] == 0x05 && o[1] == 0x02 && o[8] == 255, "DualShock 4: luz azul");
        CK(mandos_informe_luz(0x045E, 0x028E, 0, o, sizeof o) == 0, "un Xbox no tiene luz que poner");
        CK(mandos_jugador_de(ps) == 0, "el DualSense es el jugador 1");
        mandos_reinicia();
    }
    /* ---- Xbox */
    { uint8_t r[20] = { 0x00, 0x14, 0x01 | 0x10, 0x10 | 0x02, 0x00, 0xFF, 0x00, 0x80, 0xFF, 0x7F, 0, 0, 0, 0 };
      memset(&e, 0, sizeof e); CK(mandos_xbox360(r, sizeof r, &e), "Xbox 360: informe de controles");
      CK(e.botones == ((1u << 0) | (1u << 5) | (1u << 7)) && e.hat == 0, "Xbox 360: A, RB, Start y cruceta arriba: %08X %d", e.botones, e.hat);
      CK(e.ejes[0] == -32768 && e.ejes[1] == -32767 && e.ejes[2] == -32768 && e.ejes[5] == 32767, "Xbox 360: stick izquierdo a la izquierda y arriba, RT a fondo: %d %d %d %d", e.ejes[0], e.ejes[1], e.ejes[2], e.ejes[5]);
      r[0] = 0x01; CK(!mandos_xbox360(r, sizeof r, &e), "Xbox 360: otros informes (LED) no"); }
    { uint8_t r[18] = { 0x20, 0x00, 0x05, 0x0E, 0x04 | 0x20, 0x08 | 0x10, 0xFF, 0x03, 0, 0, 0xFF, 0x7F, 0x00, 0x80, 0, 0, 0, 0 };
      memset(&e, 0, sizeof e); CK(mandos_xboxone(r, sizeof r, &e), "Xbox One: informe de controles");
      CK(e.botones == ((1u << 1) | (1u << 4) | (1u << 7)) && e.hat == 2, "Xbox One: B, LB, Menu y cruceta derecha: %08X %d", e.botones, e.hat);
      CK(e.ejes[2] == 32767 && e.ejes[0] == 32767 && e.ejes[1] == 32767, "Xbox One: LT a fondo (10 bits), stick a la derecha y abajo: %d %d %d", e.ejes[2], e.ejes[0], e.ejes[1]);
      uint8_t g[6] = { 0x07, 0x20, 0x01, 0x02, 0x01, 0x5B }; mandos_xboxone(g, sizeof g, &e); CK(e.botones & (1u << 10), "Xbox One: boton Xbox (informe 0x07)"); }

    /* ---- conectados, perfiles y funciones */
    mandos_reinicia();
    int a = mandos_conecta(1, MT_XBOX360, 0x045E, 0x028E, "Controller", 0, 0);
    int b = mandos_conecta(2, MT_HID, 0x0079, 0x0006, "USB Gamepad", GENERICO, sizeof GENERICO);
    CK(a == 0 && b == 1 && mandos_cuantos() == 2, "dos mandos: %d %d", a, b);
    CK(mandos_conecta(1, MT_HID, 1, 2, "", TECLADO, sizeof TECLADO) < 0, "un teclado no entra");
    CK(mandos_jugador(0) == 0 && mandos_jugador(1) == 1, "jugador 1 el primero, jugador 2 el segundo");
    mandos_intercambia(); CK(mandos_jugador(0) == 1 && mandos_jugador(1) == 0, "intercambiados"); mandos_intercambia();
    { uint8_t r[20] = { 0x00, 0x14, 0x02, 0x10 | 0x80, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };   /* abajo, A, Y */
      mandos_informe(a, r, sizeof r);
      uint32_t f = mandos_funciones_jugador(0);
      CK(f == ((1u << MF_ABAJO) | (1u << MF_SUR) | (1u << MF_NORTE)), "Xbox: abajo, sur (A) y norte (Y): %08X", f);
      r[2] = 0; r[3] = 0; r[5] = 0xFF; r[8] = 0x00; r[9] = 0x80;          /* RT a fondo (no hace nada) y stick izquierdo abajo del todo */
      mandos_informe(a, r, sizeof r); f = mandos_funciones_jugador(0);
      CK(f == (1u << MF_ABAJO), "el stick hace de cruceta y los gatillos en reposo no cuentan: %08X", f); }
    { uint8_t r[8] = { 0x80, 0x80, 0x80, 0x80, 0x80, 0x0F, 0x00, 0x00 }; mandos_informe(b, r, sizeof r);   /* reposo */
      r[5] = 0x0F | 0x20; r[6] = 0x20; mandos_informe(b, r, sizeof r);                                    /* botones 2 y 10 */
      uint32_t f = mandos_funciones_jugador(1);
      CK(f == ((1u << MF_SUR) | (1u << MF_START)), "generico (DInput): boton 2 = sur, 10 = Start: %08X", f);
      r[5] = 0x05; r[6] = 0; mandos_informe(b, r, sizeof r); f = mandos_funciones_jugador(1);
      CK(f == ((1u << MF_ABAJO) | (1u << MF_IZQ)), "generico: cruceta abajo-izquierda: %08X", f); }
    /* captura: lo que ya estaba pulsado no cuenta; lo nuevo, si */
    { const struct mando *m = mandos_get(b); uint32_t base[2]; mandos_base(m, base);
      CK(mandos_captura(m, base) == 0, "nada nuevo");
      uint8_t r[8] = { 0x80, 0x80, 0x80, 0x80, 0x80, 0x06 | 0x40, 0x00, 0x00 }; mandos_informe(b, r, sizeof r);
      CK(mandos_captura(m, base) == MC_BOTON(3), "captura el boton 3");
      r[5] = 0x0F; r[0] = 0xFF; mandos_informe(b, r, sizeof r); mandos_base(m, base);
      r[0] = 0x00; mandos_informe(b, r, sizeof r);
      CK(mandos_captura(m, base) == MC_EJE(0, 0), "captura el eje X hacia la izquierda: %04X", mandos_captura(m, base)); }
    /* perfiles: cambiar, que no se repita, restablecer, guardar y leer */
    mandos_perfil_pon(b, MF_SUR, 0, MC_BOTON(3));
    struct mando_perfil *p = mandos_perfil(b);
    CK(p->c[MF_SUR][0] == MC_BOTON(3) && p->c[MF_ESTE][0] == 0, "el boton 3 pasa a sur y deja de ser este");
    uint32_t c0 = mandos_cambios(); mandos_perfil_pon(b, MF_L, 1, MC_EJE(2, 1)); CK(mandos_cambios() != c0, "cambiar un perfil se nota");
    static char txt[4096]; int n = mandos_perfiles_texto(txt, sizeof txt);
    CK(n > 0 && strstr(txt, "perfil 0079:0006") && strstr(txt, "perfil 045E:028E"), "perfiles en texto:\n%s", txt);
    struct mando_perfil copia = *p;
    mandos_perfil_restablece(b); CK(p->c[MF_ESTE][0] == MC_BOTON(3) && p->c[MF_SUR][0] == MC_BOTON(2), "restablecer vuelve a los de fabrica");
    mandos_reinicia();
    CK(mandos_perfiles_lee(txt, n) == 2, "se leen los dos perfiles");
    b = mandos_conecta(2, MT_HID, 0x0079, 0x0006, "USB Gamepad", GENERICO, sizeof GENERICO);
    CK(!memcmp(mandos_perfil(b), &copia, sizeof copia), "al volver a conectarlo, su perfil guardado");
    CK(mandos_perfiles_lee("perfil 0079:0006 zz\nbasura\n", 27) == 0, "lineas rotas se ignoran");
    /* fabricas */
    struct mando_perfil q; mandos_perfil_defecto(MT_HID, 0x054C, 0x09CC, 1, &q);
    CK(q.c[MF_SUR][0] == MC_BOTON(2) && q.c[MF_ESTE][0] == MC_BOTON(3) && q.c[MF_PAUSA][0] == MC_BOTON(13) && q.c[MF_ARRIBA][0] == MC_HAT(0), "DualShock 4: Cruz abajo, Circulo a la derecha, PS");
    mandos_perfil_defecto(MT_HID, 0x0810, 0xE501, 0, &q);
    CK(q.c[MF_SUR][0] == MC_BOTON(3) && q.c[MF_NORTE][0] == MC_BOTON(1) && q.c[MF_ARRIBA][0] == MC_EJE(1, 0), "clon de SNES: B = 3, X = 1, cruceta por ejes");
    /* nombres */
    CK(!strcmp(mandos_nombre_control(MC_BOTON(1), MT_XBOX360, 0x045E, nb, sizeof nb), "A"), "nombre: A");
    CK(!strcmp(mandos_nombre_control(MC_BOTON(2), MT_HID, 0x054C, nb, sizeof nb), "Cruz"), "nombre: Cruz");
    CK(!strcmp(mandos_nombre_control(MC_BOTON(12), MT_HID, 0x0079, nb, sizeof nb), "Bot\303\263n 12"), "nombre: Boton 12 (%s)", nb);
    CK(!strcmp(mandos_nombre_control(MC_EJE(1, 0), MT_XBOXONE, 0, nb, sizeof nb), "Stick izq. arriba"), "nombre: stick (%s)", nb);
    CK(!strcmp(mandos_nombre_control(MC_EJE(5, 1), MT_XBOX360, 0, nb, sizeof nb), "RT"), "nombre: RT");
    CK(!strcmp(mandos_nombre_control(MC_HAT(3), MT_HID, 0, nb, sizeof nb), "Cruceta izquierda"), "nombre: cruceta");
    mandos_desconecta_dueno(2); CK(mandos_cuantos() == 0 && mandos_jugador(0) < 0 && mandos_funciones_jugador(0) == 0, "desconectar");
    printf("%s mandos USB (382): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", total, fallos);
    return fallos ? 1 : 0;
}
