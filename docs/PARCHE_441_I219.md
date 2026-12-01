# Parche 441: Ethernet Intel I219 de las generaciones nuevas

Un **Dell OptiPlex 5090** (i3-10305T, chipset de la serie 500) arrancaba SOMA bien pero sin red con el cable puesto. El informe
decía «00:1F.6 8086:15F9 … no: este Ethernet aún no» y `red`, «eth0: no hay tarjeta Intel e1000/e1000e».

La 8086:15F9 es una **Intel I219-LM (14)** de Tiger Lake: la misma familia que la del ThinkPad T480s (MAC en el chipset, PHY
externo por MDIO), pero la lista de números del driver acababa en la generación de 2019 (Cannon y Comet Lake 10 y 11).

## Qué cambia

- `src/drivers/e1000e.c` acepta, por el camino de los PCH (quitar el modo ULP con el ME o sin él, el semáforo del PHY, los
  ajustes de transmisión de Sunrise Point y posteriores), las I219 que Linux lleva con el mismo código (`e1000_pch_cnp` y
  posteriores):

| Generación | Números (8086:) |
|---|---|
| Comet Lake (I219 12) | 0D53, 0D55 |
| Tiger Lake (13, 14, 15) | 15FB, 15FC, **15F9**, 15FA, 15F4, 15F5 |
| Alder Lake (16, 17, 19) | 1A1E, 1A1F, 1A1C, 1A1D, 550C, 550D |
| Raptor Lake (22, 23) | 0DC7, 0DC8, 0DC5, 0DC6 |
| Meteor Lake (18) | 550A, 550B |
| Lunar Lake (20, 21) | 550E, 550F, 5510, 5511 |

- Si hay un Ethernet Intel (clase 0200) que no está en la lista, `red` y el informe dicen «hay un Ethernet Intel 8086:XXXX que
  este driver aún no conoce», en vez de «no hay tarjeta».
- El informe de arranque (`Guardar informe`) marca esas tarjetas como «SI: Ethernet Intel (e1000e)».

## Cómo comprobarlo en el equipo

`red` debe decir `eth0 (Ethernet Intel): I217/I218/I219 del chipset (8086:15F9) | enlace 1000 Mbit/s duplex`, con la línea del
PHY y del modo ULP; luego el gestor de red pide dirección por DHCP solo. Si no sale el enlace, `red` y el informe traen el
estado del PHY (BMSR), el del MAC (STATUS) y el del ME (FWSM) para seguir.

## Pruebas

- `tests/test_e1000e_441.c`: el driver con un bus PCI de mentira (el Dell: puente LPC en 00:1F.0 y la tarjeta en 00:1F.6): cada
  número nuevo es una I219 del chipset; las de antes siguen igual; la 15F9 se acepta y sigue arrancándose; un Ethernet Intel
  desconocido sale con su número; ni un WiFi Intel ni un Realtek se toman por esta familia.
- En QEMU, las tarjetas e1000 (82540EM) y e1000e (82574L) siguen con red.
