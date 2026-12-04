# Parche 473 · Horizonte (H05): botones de ventana, Deshacer y clic derecho

Con Horizonte encendido (`escritorio horizonte on`), cada ventana lleva en su título tres botones con el mismo orden y el
mismo sitio siempre:

```
 Calculadora                                   –   □   ×
                                            apartar maximizar cerrar
```

Al pasar el ratón por encima, cada botón dice su nombre. Con Horizonte apagado, el título es el de siempre (solo la cruz).

## Lo que hace cada cosa

| Acción | Resultado |
|---|---|
| **–** Apartar | La ventana se aparta a la órbita (como antes con el clic derecho) y su ficha de la barra queda con borde discontinuo. Aviso de 8 s: «Has apartado Calculadora · **Deshacer**». |
| **□** Maximizar | Ocupa el área útil (encima de la barra), no toda la pantalla. Otro clic, o doble clic en el título, la devuelve a su sitio y tamaño. Arrastrar el título de una maximizada la restaura bajo el ratón. Aviso con Deshacer. |
| **×** Cerrar | Cierra como siempre (la misma animación). Si la aplicación tiene cambios sin guardar, el primer clic avisa («Paint: cambios sin guardar. Pulsa × otra vez para cerrar sin guardar») y solo el segundo, en los 8 s siguientes, cierra. |
| Doble clic en el título | Maximizar / restaurar. |
| Clic derecho en una ficha de la barra o en un icono de la órbita | Menú: Poner delante, Apartar, Maximizar/Restaurar, Cerrar (o Traer, si está apartada). Teclado: flechas, Intro, Esc. |
| `escritorio ventanas N apartar\|traer\|maximizar\|cerrar` | Lo mismo desde la consola (N es el número fijo de `escritorio ventanas`). `escritorio ventanas deshacer` deshace lo último. |

Deshacer solo cubre apartar, maximizar y restaurar (no mover ni cerrar: cerrar ya pide confirmación cuando hay algo que perder).
Las ayudas (F1 y las tarjetas de bienvenida) hablan de «– □ ×» y del clic derecho cuando Horizonte está encendido.

Sin Horizonte, el clic derecho en el título aparta la ventana como siempre y nada más cambia.

## Archivos

| Archivo | Cambio |
|---|---|
| `src/ui/gui_horizonte.c` | Botones, maximizar, Deshacer (aviso en la barra), cerrar con confirmación, menú del clic derecho, `escritorio ventanas N ...`. |
| `src/ui/gui_ventanas.c` | Con Horizonte, el título dibuja los tres botones y sabe en cuál cae el clic. |
| `src/ui/gui.c` | Clics en los botones, doble clic, arrastre de una maximizada, clic derecho en la barra y la órbita. Cada ventana guarda si está maximizada y su sitio anterior. |
| `src/ui/gui_ayuda.c` | Textos de ayuda con Horizonte. |
| `src/agent/shell_apps.c`, `src/ui/gui.h` | Las órdenes de consola. |
| `tools/hz_recorrido.py` | Escenario `botones`. |

## Pruebas

| Prueba | Resultado |
|---|---|
| Escenario `botones` de `make hz-check`: apartar y deshacer, maximizar (0,0 1920x1040 con la barra de 40 px) y restaurar, cerrar | PASS |
| Resto de `make hz-check` (ventanas, rendimiento, orbe, todas, barra, campo) | PASS |
| En QEMU con el ratón: los tres botones; aviso de Deshacer y su clic; doble clic en el título; Paint con un trazo: la primera × avisa; menú del clic derecho en una ficha → Cerrar | PASS |
| Ayudas con Horizonte encendido y apagado | revisado en capturas |
| `make WERROR=1` y `make ARCH=aarch64 WERROR=1` | sin avisos |

## Cómo se quita

`python3 parche_473_hz_ventanas.py --revertir` y `make`.
