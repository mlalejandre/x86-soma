# Parche 484 · El panel de SOMA

Idea del propietario: el orbe de fondo no es cómodo ni útil ahí, gasta recursos y repite lo que ya hace la barra. SOMA pasa a ser
**un asistente que aparece en un lateral cuando lo llamas** y se aparta cuando dejas de usarlo.

## Cómo se usa

| Para... | Haz... |
|---|---|
| Abrir el panel | La **tecla Windows**, el campo «¿Qué quieres hacer?» de la barra, el **orbe de SOMA** de la barra, o simplemente **empezar a escribir** con el escritorio vacío |
| Abrir una aplicación | Escribe parte de su nombre (o algo que quieras hacer) e **Intro**, o elige una categoría, o «Todas las aplicaciones» |
| Preguntar a SOMA | Escribe la pregunta e Intro en «Preguntárselo a SOMA». **El panel no se cierra**: la respuesta llega en él, con formato (listas, tablas, fórmulas) y la barra de fases |
| Quedarte con la respuesta | **Copiar** (o Ctrl+C) y **Guardar** (un `.md` en Documentos con la pregunta como título y nombre; nunca pisa otro) |
| Parar a SOMA | **Parar** en el panel (lo mismo que Esc o el clic derecho en su orbe) |
| Cerrar el panel | **Esc**, la tecla Windows otra vez, la **X**, o un clic fuera del panel. Las ventanas vuelven **a su sitio exacto** |
| Seguir trabajando mientras SOMA piensa | Cierra el panel: la barra dirá «respuesta lista» y su orbe (o la tecla Windows) abre el panel **directamente en la conversación** |

## Qué cambia en pantalla

- **Pantallas anchas** (si a la derecha del panel quedan 900 px y caben todas las ventanas): las ventanas **se apartan a la derecha**
  y se estrechan en proporción (las columnas siguen siendo columnas, una ventana maximizada ocupa todo lo que queda). Al cerrar,
  cada una vuelve a su posición y tamaño exactos. **Pantallas estrechas**: el panel va por encima, con un velo, sin mover nada.
- El panel mide el 23 % del ancho (entre 360 y 480 px) y entra desde la izquierda en unos 60 ms.
- **El fondo queda en calma**: sin orbe animado. Con el escritorio vacío se lee, discreto, «Pulsa la tecla Windows o empieza a
  escribir». La respuesta de SOMA ya no se escribe en el fondo (donde las ventanas la tapaban): va en el panel.
- **Menos consumo en reposo.** Sin nada abierto, el latido del escritorio baja de 30 a 4 fotogramas por segundo (la hora y el
  estado de SOMA de la barra siguen al día). En QEMU (x86_64, 1920×1080, escritorio vacío, 40 s), QEMU usa el **12,2 %** de la CPU
  del anfitrión con el panel frente al **19,2 %** con el orbe de fondo.
- Mientras el panel está abierto, la barra sigue diciendo qué hace SOMA; el panel lo dice también arriba, junto a su orbe.
- El recorrido de 2 minutos y la ayuda (F1) explican el panel.

## Sin regresiones

- **`escritorio lateral off`** vuelve exactamente a lo de antes (Inicio centrado y el orbe mínimo de fondo); `escritorio lateral on`
  trae el panel. Se guarda en `/etc/escritorio.conf` (línea `PANEL`). Con Horizonte apagado, el escritorio de siempre, intacto.
- El agente sigue en su hilo: si pide la pantalla un momento (avisos, abrir un documento), el panel se la cede y sigue abierto;
  si SOMA abre una ventana, el panel se cierra para que la veas.
- `escritorio lateral prueba` aparta las ventanas, comprueba que todas quedan dentro del área de la derecha y que vuelven a su
  sitio exacto (nuevo escenario `lateral` de `make hz-check`).

## Pruebas

| Prueba | Resultado |
|---|---|
| QEMU 1920×1080, arranque desde el pendrive: el panel aparece al arrancar; «archivos» e Intro abre Mis archivos; con dos ventanas, la tecla Windows las aparta; Esc y clic fuera las devuelven a su sitio exacto | PASS |
| QEMU: pregunta desde el panel con el modelo de pruebas: la respuesta llega en el panel con la barra de fases; Guardar crea `Documentos/Explica en tres frases que es una fuga en musica.md` | PASS |
| QEMU: preguntar y cerrar al momento → la barra dice «respuesta lista»; el orbe de la barra abre el panel en la conversación | PASS |
| QEMU: escribir «calcu» con el escritorio vacío abre el panel con «calcu» en el campo | PASS |
| `escritorio lateral prueba` con una ventana en columna y otra maximizada, a 1920×1080 y a 1280×720 | PASS |
| `make hz-check` (los 15 escenarios, con el nuevo `lateral`) | PASS |
| `make WERROR=1` y `make ARCH=aarch64 WERROR=1` | sin avisos |

## Cómo se quita

`python3 parche_484_hz_panel.py --revertir` y `make`. Sin quitarlo: `escritorio lateral off`.
