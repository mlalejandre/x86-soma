/* SOMA_590_BLUETOOTH_LE: piezas puras de la pila de bajo consumo (las usa btsvc, ring 3; probadas en el anfitrion en
 * tests/test_bt_590.c con los vectores de la especificacion):
 *   - SMP: las funciones c1 y s1 del emparejamiento "legacy" (Vol 3, Parte H, 2.2.3 y 2.2.4). Todo en el orden en que va por el
 *     aire (el byte menos significativo primero); por dentro, AES-128 con los bytes al reves, como manda la especificacion.
 *   - HID: donde estan los modificadores y las teclas del teclado en un Report Map, y el informe "boot" de 8 bytes. */
#ifndef SOMA_BT_LE_H
#define SOMA_BT_LE_H
#include <stdint.h>
void bt_e(const uint8_t k[16], const uint8_t p[16], uint8_t out[16]);
void bt_c1(const uint8_t k[16], const uint8_t r[16], const uint8_t preq[7], const uint8_t pres[7], uint8_t iat, const uint8_t ia[6],
           uint8_t rat, const uint8_t ra[6], uint8_t out[16]);
void bt_s1(const uint8_t k[16], const uint8_t r1[16], const uint8_t r2[16], uint8_t out[16]);

/* SOMA_591_BLUETOOTH_SC: LE Secure Connections (Vol 3, Parte H, 2.2.5-2.2.8). Estas, en el orden en que las escribe la
 * especificacion (el byte mas significativo primero); quien las usa da la vuelta a lo que va por el aire. A1/A2: tipo || direccion. */
void bt_cmac(const uint8_t k[16], const uint8_t *m, uint32_t n, uint8_t out[16]);
void bt_f4(const uint8_t u[32], const uint8_t v[32], const uint8_t x[16], uint8_t z, uint8_t out[16]);
void bt_f5(const uint8_t w[32], const uint8_t n1[16], const uint8_t n2[16], const uint8_t a1[7], const uint8_t a2[7], uint8_t mackey[16], uint8_t ltk[16]);
void bt_f6(const uint8_t w[16], const uint8_t n1[16], const uint8_t n2[16], const uint8_t r[16], const uint8_t io[3], const uint8_t a1[7],
           const uint8_t a2[7], uint8_t out[16]);

struct bt_kbd_map { uint8_t ok, has_id, id, keys_n; uint16_t mod_off, keys_off, bytes; };   /* desplazamientos en bits, sin el Report ID */
int bt_kbd_map_parse(const uint8_t *d, uint32_t n, struct bt_kbd_map *m);           /* 1 si hay un teclado */
/* el informe del teclado (sin el byte del Report ID) -> boot: modificadores, 0, seis teclas. 0 si es corto */
int bt_kbd_boot(const struct bt_kbd_map *m, const uint8_t *r, uint32_t len, uint8_t out[8]);
#endif
