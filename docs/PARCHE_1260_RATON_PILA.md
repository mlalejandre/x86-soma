# Parche 1260: Windows 3.1 se paraba con «Internal stack overflow»

<!-- SOMA_1260_RATON_PILA -->

Va encima del 1259. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué pasaba

El autor arrancó Windows 3.1 en el 486 y se paró en el logotipo con «Internal stack overflow. System halted». Era el ratón, por dos cosas juntas:

- SOMA PC mandaba hasta ocho datos del ratón por milisegundo. Uno de verdad manda uno.
- La rutina del BIOS que los atiende daba por terminado cada aviso con las interrupciones abiertas. Si ya había otro dato esperando, entraba antes de salir del anterior, y así uno dentro de otro.

DOS solo tiene sitio para nueve a la vez (`STACKS=9,256`). Con Windows arrancando, que atiende cada aviso despacio, se acababa enseguida.

Ahora se cierran las interrupciones antes de terminar, y el ratón manda como mucho dos datos por milisegundo. El puntero cruza una pantalla de 640 puntos en dos décimas de segundo.

De paso, mover el ratón en Windows cuesta menos procesador.

## Comprobado

- `test_pc_ide_1220`, con un programa nuevo (`tests/asm/pc_raton_pila_1260.asm`): un ratón moviéndose y una rutina lenta. Antes llegaba a 203 avisos, uno dentro de otro. Ahora, uno.
- **Sin comprobar**: con Windows 3.1, que aquí no lo hay.

## Archivos protegidos

No toca ninguno.
