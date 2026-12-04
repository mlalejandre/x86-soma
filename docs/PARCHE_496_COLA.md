# Parche 496 · Cola de peticiones a SOMA, con pausa

Petición del propietario: «cola de peticiones a SOMA: cuando se está realizando un dibujo o una partitura y se le pide que busque
noticias o haga un resumen… debe ser como una especie de cola de impresión. Dependiendo del número y las características del LLM
enlazado se podrían paralelizar (debe dejarse programado así). También se debe poder pausar una tarea, preguntando al usuario si
desea pausar la anterior para continuar después con ella».

## Antes

SOMA atendía una misión a la vez y lo que se pedía mientras tanto **se perdía**: «Sigo trabajando en la misión anterior; espera a
que termine» (orbe) o «SOMA sigue con lo anterior: espera o párala» (panel).

## Ahora

- **Cola.** Lo que se pide con SOMA ocupada se apunta y empieza solo al acabar lo anterior, por orden. En el panel, encima de la
  conversación, una franja muestra la cola: *en cola*, *en pausa*, *sigue en su aplicación*, *hecha* (con **ver**, que enseña la
  respuesta guardada, con Copiar) y una ✕ para quitar cada una. Desde el terminal: `agentes cola`, `agentes cola quita N`,
  `agentes cola vacia`.
- **¿Qué hago con esto?** Al preguntar desde el panel con SOMA ocupada sale una tarjeta: *Pausar lo de ahora y hacer esto ya*,
  *Ponerlo en la cola* o *Volver*. Intro elige lo recomendado: pausar si lo de ahora es largo (dibujo, partitura, documento,
  programa, informe… o lleva más de 45 s) y lo nuevo es rápido; si no, la cola.
- **Pausar.** La misión en marcha se para en su **próximo punto seguro**: entre dos órdenes del agente y sin la pantalla cogida
  (ahí no tiene nada a medias). Queda *en pausa* con los pasos ya hechos; lo nuevo se hace primero y después la pausada **se
  reanuda** con esos pasos como contexto («ya se hicieron estos pasos; no los repitas»).
- **Dibujos: en paralelo de verdad.** Un dibujo lo pinta Paint por su cuenta (el agente solo espera), así que no hace falta pararlo:
  sigue en Paint mientras SOMA atiende lo nuevo, y la cola lo marca *hecha* al terminar.
- **Carriles (programado).** La cola reparte según los carriles del modelo de lenguaje activo: un proveedor en la nube con clave
  cuenta 2; un servidor local, las ranuras que tenga (llama.cpp `--parallel N`), que se declaran en `/etc/cola.conf` con
  `ranuras=N` (1 si no se dice; `cola_ranuras_props` ya sabe leer `total_slots` de `/props`); como mucho 4. `agentes cola` lo dice. El agente
  (`src/agent/agent.c`, protegido) guarda su estado en variables globales y atiende **una misión a la vez**, así que hoy el
  escritorio usa `min(carriles, 1)`; cuando el agente tenga estado por misión basta con subir `COLA_NUCLEO`
  (`src/ui/gui_agente.c`): el reparto en varios carriles ya está probado en el anfitrión.

Límites conocidos: una orden que dura mucho por sí sola (componer una partitura, redactar en el Procesador de textos) no tiene
puntos seguros intermedios: la pausa llega al terminar esa orden. Las peticiones del Chat y del Maquetador no pasan por la cola.

## Arreglos encontrados por el camino

- **Un paréntesis de cierre colgaba al agente.** `ar_wants_save` (`src/agent/agent_ruta.c`) buscaba rutas en la misión y, al
  llegar a un `)`, no avanzaba: bucle infinito con el hilo de SOMA al 100 % (el vigilante lo veía: «ningún hilo cedió la CPU»).
  Le pasaba a cualquier misión con «(algo)» que llegara al agente. Prueba nueva en `tests/test_rutas_251.c` (antes se colgaba).
- **Un aviso que se quedaba pintado.** Con el panel abierto, el aviso de abajo («Respuesta copiada»…) no se borraba al caducar;
  ahora el panel repinta lo de debajo.

## Pruebas hechas

| Prueba | Resultado |
|---|---|
| `tests/test_cola_496.c` (orden, pausa, reanudación con pasos, respuestas, cola llena, carriles, `/props`, textos) | 51 comprobaciones bien |
| `tests/test_rutas_251.c` con la misión «haz esto (sin prisa) y luego) aquello» | antes: colgado; ahora: bien |
| QEMU: misión de 6 pasos; a mitad, «qué hora es» → tarjeta → *Pausar* | se pausa tras el paso 3, responde la hora y reanuda con los pasos 1–3 como contexto: «Tarea lenta terminada: 6 pasos» |
| QEMU: «dibuja un faro» y, mientras, «qué hora es» → *Dejarlo en Paint* | la hora al momento; el dibujo sigue y termina en Paint; la cola lo marca *hecha* (con **ver**) |
| QEMU: aviso con el panel abierto | se borra al caducar |
| `make hz-check`, todas las pruebas del anfitrión, `make WERROR=1` en las dos arquitecturas | `hz_recorrido`: todo bien (15 recorridos); anfitrión: 164 pruebas bien, ninguna falla; x86_64 y AArch64 compilan sin avisos |

Archivos: `src/agent/cola.c`, `src/agent/cola.h` (nuevos), `src/ui/gui_agente.c`, `src/ui/gui_panel.c`, `src/ui/gui_prompter.c`,
`src/ui/gui.c`, `src/ui/clipboard.c`, `src/ui/clipboard.h`, `src/agent/agentes_reg.c`, `src/agent/shell_apps.c`,
`src/agent/agent_ruta.c`, `tests/test_cola_496.c`, `tests/test_rutas_251.c`, `Makefile`. Marcas: `SOMA_496_COLA`.
