/* SOMA_371_VPN: la aplicacion VPN. Perfiles WireGuard: se pegan o se importan (el .conf que da el proveedor o el router: Mullvad,
 * Proton, IVPN, AirVPN, Fritz!Box, OpenWrt, pfSense, wg-easy...) o se crean a mano con una clave nueva (se ensena la publica para
 * darla de alta en el servidor). Un boton para conectar y desconectar; el estado, la direccion, el ultimo saludo y el trafico a la vista.
 * El tunel lo lleva la pila de red (src/net/vpn.c). */
#ifndef VPN_APP_H
#define VPN_APP_H
#include <stdint.h>
void vpn_app_init(void);
void vpn_app_render(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int focused);
int  vpn_app_click(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h);
int  vpn_app_key(char c);                         /* 0 = Esc en la lista (cerrar la ventana) */
int  vpn_app_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel, int held, int rclick);
int  vpn_app_tick(void);
uint32_t vpn_app_version(void);
int  vpn_app_clip_op(int op);
void vpn_app_importa(const char *ruta, const char *nombre);   /* desde el gestor de archivos: la ventana con ese .conf para guardarlo */
int  vpn_cmd(const char *args, char *out, uint32_t max);   /* la orden `vpn` */
#endif
