#ifndef SOMA_HID_PROTO_H
#define SOMA_HID_PROTO_H
/* PARCHE 047: logica pura de USB HID (teclado y raton en protocolo "boot"): informe de teclado -> scancodes PS/2 (juego 1) y
 * decodificacion del informe de raton. Probada en el host (tests/test_hid.c). */
#include <stdint.h>
/* Escribe en out el scancode (1 byte, o 0xE0 + byte) de la tecla con ese "usage" HID (0x04..0x65). Devuelve cuantos bytes (0 = sin equivalente). */
int hid_usage_to_set1(uint8_t usage, uint8_t *out);
/* Compara dos informes de teclado de 8 bytes (modificadores, reservado, 6 teclas) y escribe los scancodes PS/2 de las pulsaciones y
 * liberaciones. Orden: modificadores pulsados, teclas liberadas, teclas pulsadas, modificadores liberados. Un informe de
 * desbordamiento (tecla 0x01) se ignora. Devuelve el numero de bytes escritos (maximo max; nunca parte una secuencia E0 xx). */
int hid_kbd_diff(const uint8_t prev[8], const uint8_t cur[8], uint8_t *out, int max);
struct hid_mouse { int16_t dx, dy; int8_t wheel; uint8_t buttons; };  /* dy positivo = hacia abajo (convencion HID) */
int hid_mouse_parse(const uint8_t *r, uint32_t len, struct hid_mouse *m);   /* 0 si el informe es demasiado corto */
/* SOMA_434_RUEDA: con el protocolo "boot" muchos ratones USB no mandan la rueda (el 4.o byte no existe o va a 0). Se lee el
 * descriptor de informe (HID report descriptor) para saber donde van los botones, X, Y y la rueda, y se usa el protocolo
 * "report": vale tambien para los informes con Report ID y con ejes de 12 o 16 bits. */
struct hid_mouse_map {
    uint8_t ok, has_id, id, bt_n;                 /* ok = hay X e Y; has_id: el informe empieza por el Report ID */
    uint16_t bt_off, x_off, y_off, w_off;         /* en bits, sin contar el byte del Report ID */
    uint8_t x_sz, y_sz, w_sz;                     /* 0 = no hay (la rueda) */
    uint16_t bytes;                               /* largo del informe (sin el Report ID) */
};
int hid_mouse_map_parse(const uint8_t *d, uint32_t n, struct hid_mouse_map *m);   /* 1 si sirve */
int hid_mouse_parse_map(const struct hid_mouse_map *mp, const uint8_t *r, uint32_t len, struct hid_mouse *m);   /* 0 = no es de este raton */
#endif
