# Parche 646 — SOMA orquesta lo que se le pide (y la Terminal entiende frases)

<!-- SOMA_646_ORQUESTA -->

Este parche sale de usar SOMA como una persona: en QEMU, con un pendrive de cuatro particiones con archivos de ejemplo, se le
pidieron 47 cosas de todo tipo (una presentación de ocho diapositivas sobre la guerra civil, una sonata en re menor, una carta en
Word, una hoja de gastos, dibujos, cuentas, investigar, noticias, archivos, agenda, contactos, correo, YouTube, red...) y se
miró qué camino tomaba cada una. El modelo de lenguaje se sustituyó por un puente compatible con `/v1/chat/completions` que
deja cada llamada en un archivo y espera la respuesta: así se ve exactamente qué le pide SOMA al modelo y qué hace con lo que
contesta.

## Lo que se encontró

| Petición | Antes | Ahora |
|---|---|---|
| Una frase en la Terminal («muéstrame los archivos de Documentos que empiecen por a») | «Comando no reconocido» | va a SOMA y el resultado sale **en la terminal** |
| `soma <misión>` en la Terminal | «la respuesta sale en su ventana» (no en la terminal) | avisos y respuesta en la terminal |
| «muéstrame los archivos de la carpeta Documentos que empiecen por a» | bucle del modelo, que buscaba en `/mis_archivos` (no existe) | `listar Documentos a*` al momento, sin modelo |
| «cuántos archivos hay en la carpeta Proyectos/web» | LCM: `ls Proyectos` en el RamFS (0 archivos) | `listar Proyectos/web -c` |
| «crea una carpeta llamada Viajes en Documentos» | LCM: `mkdir Documentos` | crea `/usuario/Documentos/Viajes` |
| «renombra carta_banco.txt a carta_al_banco.txt» | «me falta el destino» | renombrado en su carpeta |
| «copia la receta de la paella a la carpeta Proyectos» | bucle del modelo (`cp` admitía rutas de 48 caracteres) | encuentra `receta_paella.txt` y la copia |
| «borra el archivo aviso.log de Descargas» | bucle del modelo | a la **Papelera** (se puede recuperar) |
| «comprime la carpeta Proyectos en un zip» | bucle del modelo | `comprimir /usuario/Proyectos.zip /usuario/Proyectos` |
| «lee el archivo acta_reunion.txt» | LCM: `cat acta_reunion.txt` → no encontrado | lo encuentra en Mi unidad y lo enseña |
| «resume / traduce / explica el documento X» | bucle del modelo sin saber dónde está | una llamada al modelo **con el contenido** |
| «busca el archivo que habla de la paella» | LCM: `find que habla de la paella` | `buscar paella` (nombre y contenido) |
| «recuérdame mañana a las 10…», «qué tengo esta semana», «añade a Juan a mis contactos» | respuesta de charla del modelo: no se apuntaba nada | LCM reentrenado (agenda, contactos) y, si no, el bucle con herramientas |
| «escribe una carta formal… en Word» | el Maquetador (PDF) | el Procesador de textos |
| «presentación de ocho diapositivas» | se pedían 7 al modelo y se quitaba la última (las conclusiones) para el «Gracias» | se piden 6: portada + 6 + cierre = 8 |
| «lee el acta y hazme una presentación con los acuerdos» | la primera aplicación que reconocía una palabra | el modelo lo hace por pasos y encarga la presentación con `pide` |
| Al terminar, el agente abría en el Bloc de notas cualquier archivo tocado | se abría `/agenda/eventos.txt` | solo `/workspace`, `/usuario`, `/apps` |

## Qué cambia

**1. La Terminal entiende frases** (`src/ui/gui.c`, `src/ui/gui_agente.c`). Si la línea no es una orden (`ar_es_frase`), o
empieza por el nombre de una orden pero es una frase («copia la receta a Proyectos», `ar_frase_tras_orden`), o es
`soma <misión>`, va al agente como si se escribiera en el panel (`term_mision`). Lo que SOMA va diciendo (`gui_aviso`) y su
respuesta (`agent_turn_finish`) se escriben en esa sesión de la Terminal: la orden ejecutada, atenuada, y debajo su salida o
el texto del modelo (sin las vallas de código ni los `**`). La terminal de texto (`shell_run`) hace lo mismo con `agent_run`.

**2. `listar`** (`src/agent/shell_listar.c`, lógica pura en `src/agent/arch_lista.c`): los archivos de una carpeta con
filtros, para personas y para la IA.

```
listar [carpeta] [patron] [-c contar] [-d solo carpetas] [-f solo archivos] [-r con subcarpetas]
listar Documentos a*        listar /usuario/Descargas *.pdf -c        listar clase *.txt,*.md -r
```

La carpeta se dice como la diga la persona («documentos», «clase», «Proyectos/web», «imagenes» por «Imágenes»): se busca en
Mi unidad, la menos profunda. El patrón no distingue mayúsculas ni tildes y admite varios separados por comas. `ls` con
comodines (`ls /usuario/Documentos/*.txt`) usa `listar`.

**3. El enrutador de archivos** (`agent_ruta.c`): `ar_archivos` (consultas: qué hay, cuántos, los que empiezan/acaban/contienen,
por extensión o tipo: fotos, música, vídeos, texto) y `ar_accion_archivo` (crear carpeta, renombrar, mover, copiar, borrar,
comprimir, leer, resumir/traducir/explicar y buscar por contenido). Son puros y tienen prueba en el anfitrión. Lo hace
`src/agent/orquesta.c`, que encuentra cada cosa en Mi unidad (`al_busca`: el nombre exacto, sin extensión, o las palabras de
la descripción, «la receta de la paella» → `receta_paella.txt`) y usa `unid_mkdir`, `unid_renombrar`, `papelera mueve`,
`comprimir` y `buscar`. No pisa nada que exista y, si hay varios candidatos igual de buenos, pregunta cuál.

**4. El modelo orquesta** (`agent.c`):
- El prompt del bucle ya no habla de un RamFS ni de `/mis_archivos/`: dice dónde están los archivos de la persona (`/usuario`)
  y documenta `listar`, `buscar`, las órdenes de las aplicaciones y la herramienta nueva **`pide "<petición>"`**, que encarga
  una parte de la misión a la aplicación especialista con las mismas rutas que si la pidiera la persona (presentaciones,
  partituras, Word, hojas, Paint, investigar, noticias, correo, Wikipedia, red, montaje, archivos). Dentro de `pide` no se abre
  otro bucle ni se usa el LCM; si ninguna aplicación la atiende, se le dice al modelo que la haga él.
- `ar_compuesta`: una petición con dos tareas distintas encadenadas va directamente al bucle del modelo (sin respuesta
  directa), que la hace por pasos. «Escribe una carta y guárdala» no cuenta como dos.
- La respuesta directa (una llamada sin herramientas) ya no atiende peticiones de **hacer** algo (agenda, contactos,
  alarmas, música, archivos): el modelo tiene que pedir herramientas, y `ar_direct_ok` las reconoce.

**5. El LCM, reentrenado y medido (no instalado)** con los manifiestos que ya había (agenda, contactos, hoja, html, js, noticias, red local, Wikipedia,
cc): el modelo de fábrica no los conocía (0 % en sus pruebas). La puerta lo rechaza por poco: ver «LCM» abajo.

**6. SOMA mira la pantalla cuando se le pregunta por lo que aparece en ella** (amplía el 497). Antes solo funcionaba si la
pregunta entraba por el panel y con una lista corta de frases (4 de 21 formas naturales de preguntar).
- `ar_pantalla` reconoce muchas más formas: «¿qué me sale?», «lee el error que me sale», «¿qué significa lo que pone en la
  terminal?», «¿de qué va el documento que tengo abierto?», «¿qué es ese icono de la barra?», «¿qué estoy mirando?», y la
  captura con pregunta («haz una captura y dime qué ves»; «haz una captura de pantalla» sola sigue siendo la orden de captura).
- `gui_pantalla_pregunta` (`gui_pantalla.c`): desde cualquier hilo copia la pantalla pidiendo turno a la GUI (o reutiliza la
  copia de debajo del panel si el panel está abierto), la codifica en JPEG y se la pasa al modelo con visión con la pregunta y
  las ventanas abiertas. Respeta el permiso de pantalla. No deja capturas en la carpeta Capturas de la persona.
- El orquestador (`agent_run_core`) la usa para cualquier entrada que no sea el panel: la Terminal, la terminal de texto,
  `soma <misión>`, `pide`.
- El bucle del modelo tiene la herramienta documentada `mirar pantalla "<pregunta>"` (la orden `mirar`, que ya existía, usa
  ahora esa copia en memoria con escritorio). Así una petición compuesta («mira el error que sale en la terminal y apúntalo en
  un archivo de notas en Documentos») se hace por pasos: `mirar pantalla`, `write`, final.

**7. Arreglos sueltos**: `cat`, `cp` y `mv` admiten rutas largas y entre comillas (antes 48-64 caracteres); `cat nombre.txt`
lo busca en Mi unidad; el Bloc de notas en vivo solo abre lo que el agente escribe para la persona; Presentaciones pide al
modelo las diapositivas sin contar portada ni cierre.

## LCM

Medido con los bancos de la puerta (`tools/lcm_ordenes/gate.py`) y el motor C del núcleo (`lcm_host`), el modelo de fábrica
daba 82,3 % de órdenes exactas y 1,84 % de errores, y 0 de 68 en la agenda, 0 de 72 en contactos, 0 de 10 en la Wikipedia...
El repositorio no trae `lcm/modelos/base_metricas.json` (esa carpeta está en `.gitignore`): se generó con esa medida para que la puerta pudiera comparar.
Se reentrenó con `python3 -m tools.lcm_ordenes.reentrena` (dos redes, semillas 11 y 29, n = 150 000, 8 pasadas) y, con el
arreglo del pegado de piezas (`ana@x.es` y `Ana López, móvil...` sin espacios alrededor de `@` ni antes de la coma, en
`traduce.py` y `lcm_ordenes.inc`), se volvió a medir:

| | fábrica | reentrenado |
|---|---|---|
| Órdenes exactas (total) | 82,3 % | 83,4 % |
| Errores (total) | 1,84 % | 2,05 % |
| agenda / contactos / hoja | 0 / 0 / 0 % | 94 / 100 / 100 % |
| html, js, noticias, red local, Wikipedia | 0 % | 100 % |
| cc | 0 % | 63 % |

**La puerta lo rechaza** (más errores en el total y en el banco 4, 3 errores sin preguntar en la agenda —se come el asunto:
«mañana tengo reunión a las 9» → `agenda añadir reunión a las 9`— y `cc` por debajo del 75 %), así que **no se instala**: el
núcleo sigue con el modelo de fábrica. Mientras, la agenda, los contactos y lo demás los atienden el bucle del modelo con sus
órdenes (documentadas en el prompt) y las rutas deterministas de este parche. Para la siguiente vuelta: más frases en
`agenda.json` con el asunto al final y en `cc.json` con verbos como «compila/córrelo», y `--semillas 11,29,41,53`.

## Pruebas

- `tests/test_arch_lista_646.c` (en el `Makefile`): comodines, resolver carpetas, listar, buscar archivos por su nombre o sus
  palabras, 26 frases de consulta, 19 de acciones, 8 compuestas, y qué es una frase en la Terminal.
- `test_pres_636` actualizado (6 diapositivas = portada + 4 + cierre).
- Siguen bien `test_rutas_251`, `test_investiga_288`, `test_oficina_369`, `test_correo_295`, `test_noticias_433`,
  `test_partitura_abc_463`, `test_paint_ia_292`, `test_correo_adj_360` y `tools/audit.py --strict`.
- `test_pantalla_497` ampliado: 50 comprobaciones (18 nuevas, con las que no deben mirar la pantalla).
- En QEMU (q35, pendrive USB de 4 particiones, escritorio), escrito en la Terminal como una persona: listar con filtro, contar,
  crear carpeta, renombrar, copiar, borrar a la Papelera, comprimir, leer, resumir con el modelo, «recuérdame…» con la agenda,
  la sonata en re menor (validada compás a compás) y «lee el acta y hazme una presentación con los acuerdos» (cinco pasos del
  modelo: `listar`, `cat`, `write`, `pide`, final); «¿qué significa el error que sale en la terminal?» (la captura llega al
  modelo y la explicación sale en la terminal) y «mira el error que sale en la terminal y apúntalo en un archivo de notas en
  Documentos» (`mirar pantalla`, `write`, final).
