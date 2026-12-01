/* SOMA_437_RED: red_proto.c (fabricantes, clasificacion, nombres por DNS inverso/mDNS/NetBIOS) con datos normales y hostiles */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "red_proto.h"
static int f, n;
#define CK(c, m) do { n++; if (!(c)) { f++; printf("FALLO: %s\n", m); } } while (0)
static int bit(uint16_t p) { return 1 << red_puerto_bit(p); }
int main(void)
{
    char nm[64]; uint8_t b[600]; int pista;
    /* fabricantes */
    { uint8_t m[6] = { 0xB8, 0x27, 0xEB, 1, 2, 3 }; CK(red_fabricante(m, &pista) && !strcmp(red_fabricante(m, 0), "Raspberry Pi") && pista == RC_RASPBERRY, "oui raspberry"); }
    { uint8_t m[6] = { 0x52, 0x54, 0x00, 0x12, 0x34, 0x56 }; CK(red_fabricante(m, &pista) && pista == RC_VIRTUAL, "oui qemu"); }
    { uint8_t m[6] = { 0x11, 0x22, 0x33, 0, 0, 0 }; CK(!red_fabricante(m, &pista) && pista == RC_DESCONOCIDO, "oui desconocido"); }
    { uint8_t m[6] = { 0xDA, 0xA1, 0x19, 0, 0, 1 }; CK(red_mac_privada(m), "mac privada"); }
    { uint8_t m[6] = { 0xB8, 0x27, 0xEB, 0, 0, 1 }; CK(!red_mac_privada(m), "mac de fabrica"); }
    { uint8_t m[6] = { 0x03, 0, 0, 0, 0, 1 }; CK(!red_mac_privada(m), "multicast no es privada"); }
    /* clasificacion */
    struct red_info d; memset(&d, 0, sizeof d);
    d.router = 1; CK(red_clasifica(&d) == RC_ROUTER, "router"); d.router = 0;
    d.yo = 1; CK(red_clasifica(&d) == RC_SOMA, "yo"); d.yo = 0;
    d.nombre = "Juans-iPhone"; CK(red_clasifica(&d) == RC_MOVIL, "iphone por nombre");
    d.nombre = "Galaxy-S21"; CK(red_clasifica(&d) == RC_MOVIL, "galaxy");
    d.nombre = "jonas-pc"; CK(red_clasifica(&d) == RC_PC, "jonas-pc no es un NAS");
    d.nombre = "HP-OfficeJet-Pro"; CK(red_clasifica(&d) == RC_IMPRESORA, "impresora por nombre");
    d.nombre = "raspberrypi"; CK(red_clasifica(&d) == RC_RASPBERRY, "raspberrypi");
    d.nombre = "DiskStation"; CK(red_clasifica(&d) == RC_NAS, "nas");
    d.nombre = "LG-TV"; CK(red_clasifica(&d) == RC_TV, "tv");
    d.nombre = "shelly1-ABC"; CK(red_clasifica(&d) == RC_IOT, "shelly");
    d.nombre = 0;
    d.puertos = bit(9100) | bit(80); CK(red_clasifica(&d) == RC_IMPRESORA, "impresora por puerto");
    d.puertos = bit(8009); CK(red_clasifica(&d) == RC_TV, "chromecast");
    d.puertos = bit(62078); CK(red_clasifica(&d) == RC_MOVIL, "iphone por puerto");
    d.puertos = bit(554) | bit(80); CK(red_clasifica(&d) == RC_CAMARA, "camara");
    d.puertos = bit(445) | bit(139) | bit(3389); CK(red_clasifica(&d) == RC_PC, "windows");
    d.puertos = bit(445) | bit(5000); CK(red_clasifica(&d) == RC_NAS, "nas por puertos");
    d.puertos = bit(22); CK(red_clasifica(&d) == RC_SERVIDOR, "solo ssh");
    d.puertos = bit(80); CK(red_clasifica(&d) == RC_IOT, "solo web");
    d.puertos = 0; CK(red_clasifica(&d) == RC_DESCONOCIDO, "nada");
    { uint8_t m[6] = { 0xDA, 0xA1, 0x19, 0, 0, 1 }; memcpy(d.mac, m, 6); CK(red_clasifica(&d) == RC_MOVIL, "mac privada -> movil"); }
    { uint8_t m[6] = { 0x00, 0x0E, 0x58, 0, 0, 1 }; memcpy(d.mac, m, 6); CK(red_clasifica(&d) == RC_ALTAVOZ, "sonos por fabricante"); }
    CK(!strcmp(red_clase_nombre(RC_ROUTER), "Router") && red_clase_nombre(99) && red_clase_nombre(-1), "nombres de clase");
    CK(red_puerto_bit(9100) >= 0 && red_puerto_bit(12345) == -1 && red_puerto_nombre(80)[0] && !red_puerto_nombre(1)[0], "puertos");
    /* rango */
    { uint8_t ip[4] = { 192, 168, 1, 37 }, mk[4] = { 255, 255, 255, 0 }; int a, z; red_rango(ip, mk, &a, &z); CK(a == 1 && z == 254, "rango /24"); }
    { uint8_t ip[4] = { 10, 0, 2, 15 }, mk[4] = { 255, 255, 0, 0 }; int a, z; red_rango(ip, mk, &a, &z); CK(a == 1 && z == 254, "rango /16 -> nuestra /24"); }
    { uint8_t ip[4] = { 192, 168, 1, 70 }, mk[4] = { 255, 255, 255, 192 }; int a, z; red_rango(ip, mk, &a, &z); CK(a == 65 && z == 126, "rango /26"); }
    /* limpiar nombres */
    red_limpia_nombre("Juans-MacBook.local", nm, sizeof nm); CK(!strcmp(nm, "Juans-MacBook"), "sin .local");
    red_limpia_nombre("a\x01\x7f\xc3z", nm, sizeof nm); CK(!strcmp(nm, "a???z"), "solo imprimibles");
    red_limpia_nombre("abcdefghijklmnopqrstuvwxyz", nm, 8); CK(strlen(nm) == 7, "recorte");
    /* PTR: consulta */
    { uint8_t ip[4] = { 192, 168, 1, 37 }; int k = red_ptr_consulta(0x1234, ip, b, sizeof b);
      CK(k > 12 && b[0] == 0x12 && b[1] == 0x34 && b[12] == 2 && b[13] == '3' && b[14] == '7', "ptr consulta"); CK(red_ptr_consulta(1, ip, b, 10) == -1, "ptr sin sitio"); }
    /* PTR: respuesta con compresion */
    {
        uint8_t ip[4] = { 192, 168, 1, 37 }; int k = red_ptr_consulta(0xBEEF, ip, b, sizeof b);
        b[2] = 0x81; b[3] = 0x80; b[7] = 1;
        uint8_t ans[] = { 0xC0, 0x0C, 0, 12, 0, 1, 0, 0, 0, 60, 0, 21, 12, 'J','u','a','n','s','-','i','P','h','o','n','e', 3, 'l','a','n', 0 };
        ans[11] = (uint8_t)(sizeof ans - 12);
        memcpy(b + k, ans, sizeof ans);
        CK(red_ptr_respuesta(b, k + (int)sizeof ans, 0xBEEF, nm, sizeof nm) == 1 && !strcmp(nm, "Juans-iPhone"), "ptr respuesta");
        CK(red_ptr_respuesta(b, k + (int)sizeof ans, 0xBEEE, nm, sizeof nm) == 0, "ptr otro id");
        CK(red_ptr_respuesta(b, k + 5, 0xBEEF, nm, sizeof nm) == 0, "ptr cortada");
        /* bucle de punteros */
        uint8_t m2[64]; memset(m2, 0, sizeof m2); m2[0] = 0; m2[1] = 1; m2[2] = 0x81; m2[3] = 0x80; m2[7] = 1;
        m2[12] = 0xC0; m2[13] = 12; m2[14] = 0; m2[15] = 12; m2[16] = 0; m2[17] = 1; m2[22] = 0; m2[23] = 2; m2[24] = 0xC0; m2[25] = 24;
        CK(red_ptr_respuesta(m2, 26, 1, nm, sizeof nm) == 0, "ptr bucle de punteros");
    }
    /* NBSTAT */
    {
        int k = red_nbstat_consulta(0x4242, b, sizeof b);
        CK(k == 50 && b[12] == 32 && b[13] == 'C' && b[14] == 'K' && b[46] == 0 && b[47] == 0x21, "nbstat consulta");
        uint8_t r[200]; memset(r, 0, sizeof r);
        memcpy(r, b, 46); r[2] = 0x84; r[3] = 0; r[5] = 0; r[7] = 1;
        int o = 46; r[o] = 0; r[o + 1] = 0x21; r[o + 3] = 1; o += 8; r[o] = 0; r[o + 1] = 1 + 18 * 2; o += 2;
        r[o++] = 2;
        memcpy(r + o, "WORKGROUP      ", 15); r[o + 15] = 0; r[o + 16] = 0x84; o += 18;   /* grupo: no */
        memcpy(r + o, "SALON-PC       ", 15); r[o + 15] = 0; r[o + 16] = 0x04; o += 18;
        CK(red_nbstat_respuesta(r, o, 0x4242, nm, sizeof nm) == 1 && !strcmp(nm, "SALON-PC"), "nbstat respuesta");
        CK(red_nbstat_respuesta(r, o - 10, 0x4242, nm, sizeof nm) == 0, "nbstat cortada");
        r[o - 36 + 0] = 0; /* nada */
    }
    /* datos al azar: nunca se sale */
    srand(367);
    for (int it = 0; it < 20000; it++) {
        int len = rand() % 300; for (int i = 0; i < len; i++) b[i] = (uint8_t)rand();
        if (len > 4 && (it & 1)) { b[0] = 0; b[1] = 7; b[2] |= 0x80; b[3] &= 0xF0; }
        (void)red_ptr_respuesta(b, len, 7, nm, sizeof nm);
        (void)red_nbstat_respuesta(b, len, 7, nm, sizeof nm);
        CK(strlen(nm) < sizeof nm, "azar: nombre acotado");
    }
    printf("test_red_437: %d comprobaciones, %d fallos\n", n, f);
    return f ? 1 : 0;
}
