# Parche 433 · Noticias: buscar con IA y la ventana que se pintaba encima

**Hace falta `make`.** Requiere el 361.

## 1. El Navegador se pintaba dentro de Noticias

### El fallo (el vídeo del 30/11)

Con una noticia abierta en el Navegador, un clic en otra noticia de la ventana de Noticias pintaba el Navegador **dentro del
marco de Noticias**, con su tamaño y en su sitio, y la ventana del Navegador de verdad quedaba detrás con lo de antes.

### La causa (`src/ui/gui_fotograma.c`, `her_open_app`)

Cuando la aplicación que se abre ya tiene ventana, `her_open_app` la trae delante (`her_bring_to_front`), pero no cambiaba la
geometría activa (`her_win_x/y/w/h`). Seguía siendo la de la ventana desde la que se pulsó, en este caso Noticias, y el
`HER_SYNC_WIN()` que viene después le daba al Navegador el marco de Noticias para pintarse. La primera vez no pasaba porque el
Navegador aún no estaba abierto (la rama de ventana nueva sí pone la geometría).

Ahora, al traer delante una ventana existente, la geometría activa pasa a ser la suya. Arregla lo mismo en los otros sitios que
abren una aplicación desde otra: Contactos → Correo, Cámara u Hoja, y el aviso de Noticias del 361.

### Prueba

En QEMU, con un canal RSS local (cinco noticias que enlazan a páginas locales): clic en la 1.ª (se abre el Navegador) y clic en
la 2.ª con el Navegador ya abierto. Con el código del 361, el Navegador sale pintado dentro de Noticias, igual que en el vídeo; con
este parche, Noticias se queda como está y el Navegador abre la 2.ª noticia en su ventana.

## 2. Buscar con IA

Pestaña nueva **Buscar con IA**, la primera de Noticias, en morado. Arriba hay un cuadro: se escribe lo que se quiere y se pulsa
Intro o **Buscar**. En esa pestaña, todo lo que se teclea va al cuadro.

1. **El plan.** El modelo recibe la petición y la fecha y devuelve el tema, cuántos días atrás (1, 3, 7, 30 o 90; 7 si no se dice)
   y de 3 a 8 búsquedas: en español, con el tema, sus nombres alternativos y productos, personas o hechos relacionados que sean
   noticia, y en inglés si el tema tiene interés fuera de España. Para «las últimas noticias sobre Apple» salen cosas como
   `Apple`, `iPhone`, `Tim Cook`, `Apple inteligencia artificial`, `Apple news` (EN). El tema siempre va como primera búsqueda.
2. **Las búsquedas.** Cada una va a Google Noticias (`rss/search?q=…+when:7d`, edición de España o de EE. UU.) por netsvc, y el
   XML se lee en leesvc (ring 3), como el resto de Noticias. La lista enseña lo que se está haciendo: «La IA prepara las
   búsquedas…», «Buscando «iPhone 18» (2/6)…», «Buscando (en inglés)…».
3. **Juntar.** Solo lo del periodo, sin repetidos (mismo titular o mismo enlace) y de lo más nuevo a lo más viejo: hasta 60
   titulares. Un clic abre la noticia en la web del medio (361).
4. **El informe.** El modelo escribe, a la derecha, lo más importante y lo más reciente, agrupado por subtemas y con cada dato
   citado [n] (el número del titular de la izquierda). Usa solo los titulares que tratan de lo pedido y dice si algo solo lo
   cuenta un medio. **Rehacer** lo vuelve a escribir; **Actualizar** repite la búsqueda; **Guardar en memoria** lo guarda en el
   cartucho Noticias.

**Sin modelo de IA** también busca: el tema sale de la frase (lo que va detrás de «sobre», «noticias de», «acerca de»…, sin
«las últimas», «hoy», «esta semana»…) y los días, de «hoy», «ayer», «esta semana», «este mes»…; se busca en español y en
inglés y la lista sale igual, sin informe.

Va en su propio hilo (`noticias-busca`): las demás pestañas siguen cargando mientras tanto.

### Integrado en SOMA

* **El orbe y el agente**: una petición de noticias de un tema («encuéntrame las últimas noticias sobre Tesla», «qué noticias hay
  de la DANA», «titulares sobre el Barcelona») va directa a esta búsqueda (`ar_noticias`, en `src/agent/agent_ruta.c`), abre
  Noticias en Buscar con IA si el escritorio está en marcha y contesta con el informe y los 15 primeros titulares. Si no hay tema
  («dame las noticias de hoy», «última hora») sigue yendo a `investiga`, como antes.
* **Orden**: `noticias busca <lo que quieras>` (en el terminal y para los agentes); espera al informe, hasta 10 minutos.
* **El modelo** la tiene en su lista de herramientas.
* **LCM**: `lcm/manifiestos/noticias.json` (orden `noticias busca {T}`, 9 patrones de frase y 6 pruebas). El LCM la aprende al
  reentrenarlo (`python3 -m tools.lcm_ordenes.reentrena`, ver `lcm/README.md`); hasta entonces, el orbe llega por el agente.

### Archivos

| Archivo | Cambio |
|---|---|
| `src/ui/gui_fotograma.c` | la geometría de la ventana que se trae delante |
| `src/apps/noticias_rss.c/.h` | `nt_busca_plan`, `nt_busca_heur`, `nt_busca_completa`, `nt_busca_url` |
| `src/apps/noticias.c/.h` | `NTC_BUSCA`, hilo `noticias-busca`, informe con su propio prompt, `noticias busca`, `noticias_busca_espera` |
| `src/apps/noticias_gui.c` | pestaña Buscar con IA, cuadro, fases, textos de ayuda y pie |
| `src/agent/agent_ruta.c/.h`, `src/agent/agent.c` | `ar_noticias` y el camino del agente; la herramienta para el modelo |
| `src/agent/shell.c` | ayuda de `noticias` |
| `lcm/manifiestos/noticias.json` | manifiesto del LCM |

## Prueba

* `tests/test_noticias_433.c` (en `make ci`, con ASan y UBSan) tiene 38 comprobaciones: el plan del modelo con sus adornos
  (guiones, asteriscos, números, minúsculas, comillas, repetidas, más de 8, larguísimas), días fuera de rango, respuestas que no
  son un plan; el tema primero; el plan sin modelo con frases reales (también la de tu mensaje: sale `apple`, 7 días); las
  direcciones de búsqueda; cuándo va el agente a Noticias y cuándo no, y que `investiga` sigue igual; 20 000 entradas hostiles.
* `make ci` también valida los manifiestos del LCM.
* En QEMU: `noticias busca …` y `soma quiero que me encuentres las últimas noticias sobre apple` llegan a la búsqueda (`[NOTICIAS]`);
  `soma dame las noticias de hoy` sigue en `[INVESTIGA]`. La pestaña, el cuadro, el teclado y los mensajes se ven bien.
* `make ARCH=x86_64 WERROR=1` y `make ARCH=aarch64 WERROR=1` sin avisos; `boot-smoke` y `sbx-check` pasan.

**Lo que no he podido probar desde aquí** es la búsqueda contra Google Noticias y el informe con un modelo real: este entorno no
llega a Google ni tiene el servidor de IA. En QEMU se ve el camino sin red («No se pudo descargar ninguna búsqueda») y sin modelo
(el plan sale de la frase).
