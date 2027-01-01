# Parche 1622: la gráfica del T480s, encendida de serie

<!-- SOMA_1622_INTEL_DE_SERIE -->

Va encima del 1621.

## Qué cambia

El cambio de búfer ([1614](PARCHE_1614_INTEL_CAMBIO.md)), el puntero por hardware ([1616](PARCHE_1616_INTEL_PUNTERO.md)) y el plano escalado para el vídeo y los juegos a pantalla completa ([1617](PARCHE_1617_INTEL_PLANO.md)) venían apagados hasta verlos en un equipo de verdad. Se han visto bien en el T480s ([medidas](GRAFICA_T480S.md)), así que **en esa gráfica ya no hay que pedirlos**.

Solo en esa: la UHD 620 con identificador `8086:5917`. Las demás Intel de la misma generación siguen ofrecidas y apagadas. Para añadir otra basta con una línea en `pi_probada` (`src/arch/x86_64/pc_intel.c`), después de pasar en ella `escritorio banco intel`.

Cada cosa se sigue comprobando a sí misma la primera vez que se usa. Si algo no cuadra, lo pinta SOMA como siempre y `pantalla controlador` dice por qué.

## Quitarlo

| Qué | En marcha | En el arranque |
|---|---|---|
| Cambio de búfer | `pantalla cambio off` | `soma.cambio=off` |
| Puntero | `pantalla puntero off` | `soma.puntero=off` |
| Plano escalado | `pantalla plano off` | `soma.plano=off` |

Lo que se apaga en marcha vuelve al reiniciar. Lo del arranque va en la línea del núcleo de GRUB.

## Pruebas

`tests/test_intel_cambio_1614.c`: de serie, solo la gráfica que se ha visto en un equipo de verdad.
