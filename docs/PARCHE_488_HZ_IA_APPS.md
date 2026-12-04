# Parche 488 · La barra dice también cuándo piensa la IA de una aplicación

Usando SOMA como cualquiera: al pedir a la IA de Partituras una partitura, o al Procesador de textos una carta, la barra seguía
diciendo «SOMA libre» durante los segundos (o minutos) que tardaba. Solo contaba las misiones de SOMA. Para quien está mirando la
barra, «libre» mientras algo trabaja parece un cuelgue.

## Qué cambia

- La barra (y la cabecera del panel de SOMA) dicen qué está haciendo la IA dentro de una aplicación, con el icono de IA y el mismo
  color violeta que una misión:
  - «componiendo en Partituras»
  - «escribiendo tu documento» (Procesador de textos)
  - «pensando en tu hoja» (Hoja de cálculo)
- Al terminar, vuelve a «libre» sola.
- La fuente es el estado que ya publicaba cada aplicación (el mismo que hace brillar el borde de su ventana). `src/agent/llm.c`,
  por donde pasan todas las peticiones, es un archivo protegido: no se ha tocado.
- El hueco del estado en la barra se ha ensanchado al texto más largo («componiendo en Partituras»), para que las fichas no bailen
  cuando cambia.

## Pruebas

| Prueba | Resultado |
|---|---|
| QEMU, modelo de pruebas con 10 s de espera: el Procesador de textos, IA, «Escribe una carta corta al ayuntamiento» → la barra y el panel dicen «escribiendo tu documento»; al llegar la respuesta, «libre» | PASS |
| `make hz-check` (los 15 escenarios) | PASS |
| `make WERROR=1` y `make ARCH=aarch64 WERROR=1` | sin avisos |

## Cómo se quita

`python3 parche_488_hz_ia_apps.py --revertir` y `make`.
