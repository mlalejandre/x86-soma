# Parche 471 · Horizonte (H03): la barra

La barra inferior de SOMA Horizonte. **Apagada por defecto**: con ella apagada, nada de este parche se dibuja ni recibe eventos
y el escritorio es exactamente el de antes.

```
escritorio horizonte on      enciende Horizonte (se recuerda: /etc/escritorio.conf, línea HORIZONTE 1)
escritorio horizonte off     vuelve al escritorio de siempre (no cierra ninguna ventana)
escritorio horizonte         dice si está encendido
escritorio tamano 1280x720   resolución de trabajo, como en Ajustes > Pantalla (para probar a otras resoluciones)
```

## La barra

```
[ ¿Qué quieres hacer? ] [ fichas de lo abierto ... (+N) ]      [ orbe SOMA ] [ red ] [ hora ] [ ? ] [ apagar ]
```

| Zona | Qué hace |
|---|---|
| Campo | Lo mismo que la tecla Windows hoy (el orbe al frente con ventanas, la órbita de iconos sin ellas). El parche siguiente lo convierte en un campo de búsqueda. |
| Fichas | Una por ventana abierta, en orden de apertura (no se reordenan al usarlas). La de delante, resaltada; las apartadas, con el borde discontinuo y más apagadas (nunca solo por el color). Un clic la pone delante o la trae de vuelta; sobre la de delante no hace nada (nada desaparece por sorpresa). |
| «+N» | Cuando no caben. Abre **Todo lo abierto**: la lista de todas las ventanas con su estado (delante, a la vista, apartada); clic o flechas e Intro para ir; Esc o clic fuera para volver. |
| SOMA | El orbe mínimo en pequeño. Sin ventanas, el foco va al orbe (se escribe en él); con ventanas, abre la conversación con SOMA. |
| Red | Tres barras: verde con IP, ámbar con enlace sin IP, gris sin enlace. Abre Ajustes. |
| Hora | Hora local. Abre el Calendario. |
| ? | La ayuda completa (F1). |
| Apagar | Menú encima del botón: Apagar, Reiniciar y, si hay contraseña, Bloquear la pantalla. Apagar y Reiniciar piden un segundo clic en 5 s (como las tarjetas de siempre). |

Medidas: 40 px de alto entre 600 y 1399 px de pantalla, 48 desde 1400, 36 por debajo de 600; dianas de 28 px. Con poco
ancho, el campo se estrecha y el texto «SOMA» cede su sitio a las fichas (queda el orbe); el campo, «+N» y el orbe no
desaparecen nunca. La geometría está en `horizonte_geom.h`: una sola fuente para dibujar y para saber qué hay bajo el ratón.

## Las ventanas viven encima de la barra

Con Horizonte encendido, toda ventana queda en el **área útil** (la pantalla menos la barra): al abrirse, al moverla, al
cambiar su tamaño por el borde de abajo, al traerla de vuelta, al cambiar la resolución y al encender Horizonte con ventanas
ya abiertas. Así ninguna aplicación pisa la barra cuando se repinta sola (el navegador, el monitor, la cámara...). No se
agranda ninguna ventana; solo se sube o se ajusta la que no cabe, respetando el mínimo de cada aplicación.

## Lo que también cambia con Horizonte encendido

- El puntero se ve siempre (la barra se puede pulsar). Sin ventanas, la **rueda** sigue recorriendo la respuesta del orbe;
  mover el ratón arriba y abajo ya no la recorre (con el puntero visible movería la respuesta sin querer).
- Las tarjetas de Apagar y Reiniciar de la órbita de iconos suben por encima de la barra.
- La barra no se dibuja con la pantalla bloqueada ni durante los primeros pasos.

## Superficies de Horizonte

«Todo lo abierto» y el menú de apagar son **superficies temporales**: congelan la pantalla (como el orbe al frente), atienden
ratón y teclado y se cierran con Esc, con un clic fuera, con la tecla Windows, si otro hilo pide la pantalla, si se pide el
bloqueo o tras dos minutos sin tocar nada. Las fases siguientes reutilizan este mecanismo (`hz_modal`).

## Archivos

| Archivo | Cambio |
|---|---|
| `src/ui/horizonte_geom.h` (nuevo) | Geometría pura: barra, zonas, reparto de fichas y «+N», área útil y encaje de una ventana. |
| `src/ui/gui_horizonte.c` | Dibujo de la barra, clics, fichas, superficies modales, Todo lo abierto, menú de apagar, encender y apagar. |
| `src/ui/gui_orbe_min.c` | El orbe pequeño (`hzo_mini`). |
| `src/ui/gui.c` | El interruptor, el campo como tecla Windows, el clic en la barra antes que las ventanas, el resaltado al pasar el ratón, la rueda y el área útil al cambiar la resolución. |
| `src/ui/gui_fotograma.c` | La barra al final de cada fotograma; la ventana nace en el área útil. |
| `src/ui/gui_ventanas.c` | Arrastre y redimensión dentro del área útil; la línea HORIZONTE de `/etc/escritorio.conf`. |
| `src/ui/gui_minimizar.c` | Traer una ventana la deja en el área útil. |
| `src/ui/gui_iconos.c` | Las tarjetas de apagar, por encima de la barra. |
| `src/ui/gui.h`, `src/agent/shell_apps.c` | `gui_horizonte`, `gui_horizonte_pon`; `escritorio horizonte`, `escritorio tamano`. |
| `tests/test_hz_geom_471.c` (nuevo) | Prueba del anfitrión (en `make test`). |
| `tools/hz_recorrido.py` | Escenario `barra`. `escritorio ventanas` dice si alguna ventana queda bajo la barra. |
| `Makefile`, `README.md` | La prueba, las dependencias de `gui.o` y una sección «SOMA Horizonte». |

## Pruebas

| Prueba | Resultado |
|---|---|
| `test_hz_geom_471` (ASan/UBSan): ocho resoluciones de 640×480 a 3840×2160 y de 0 a 32 fichas: nada fuera ni solapado, orden fijo, fichas de 72 a 200 px, «+N» cuando no caben, dianas de 24 px o más, encaje de ventanas | PASS (40 066 comprobaciones) |
| Escenario `barra` en QEMU: con la barra, `escritorio prueba todas` (35 aplicaciones), ventanas en el área útil a 1920×1080, 1280×720 y 1024×768, apagar en caliente sin perder ventanas | PASS |
| Capturas en QEMU: barra con 5 ventanas a 1920×1080, con 6 a 1280×720, con 8 a 1024×768 («+2», sin el texto SOMA), Todo lo abierto, menú de apagar | revisadas |
| Clics reales en QEMU (ratón del monitor): ficha → la ventana pasa delante; apagar → menú; «+2» → lista; flechas e Intro | PASS |
| La barra no desaparece con el navegador delante (su camino de dibujo propio) ni tras pedir el bloqueo | PASS |
| `make WERROR=1` y `make ARCH=aarch64 WERROR=1` | sin avisos |

## Cómo se quita

`python3 parche_471_hz_barra.py --revertir` y `make`. Si `/etc/escritorio.conf` tiene la línea `HORIZONTE 1`, un sistema
sin el parche la ignora.
