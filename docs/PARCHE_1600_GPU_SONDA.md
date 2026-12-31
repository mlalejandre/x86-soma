# Parche 1600: la sonda de la gráfica

<!-- SOMA_1600_GPU_SONDA -->

Primer parche de una línea de trabajo nueva: [GRAFICA_PLAN.md](GRAFICA_PLAN.md), el plan para que el escritorio vaya a 60 fotogramas por segundo y aproveche el hardware de la gráfica. Va encima del 1341; del 1342 al 1599 quedan libres para el navegador y la suite de videojuegos.

## Para qué sirve

SOMA dibuja en la pantalla que deja preparada el firmware y no toca la gráfica. Antes de usar su hardware (el puntero, el cambio de búfer en el retrazado, los planos con escala, el ahorro) hay que saber **cómo la deja el firmware en el equipo de verdad**, porque en QEMU esa gráfica no existe y un error ahí es una pantalla en negro.

La orden nueva lo deja escrito, y **no escribe ningún registro**:

```
pantalla grafica
```

Enseña el informe y lo guarda en segundo plano en `GRAFICA.TXT` del pendrive y en `/grafica.txt`. Tarda un cuarto de segundo, lo que espera para ver si el contador de reposo de la gráfica avanza.

## Qué cuenta el informe

- **Qué gráfica es** y si es de la generación que la sonda conoce (la 9: Skylake, Kaby Lake, Coffee Lake). Con otra, lo dice y deja los valores en crudo.
- **Su memoria**: cuánta tiene reservada, cuánto mide su tabla de direcciones y dónde está de verdad la imagen que se ve.
- **La pantalla**: los cuatro transcodificadores y las tres tuberías, con sus tiempos. En un portátil el panel va por el transcodificador eDP, que tiene sus registros aparte. Por eso el parche 903 vio las tuberías A, B y C «apagadas» en el T480s.
- **Los planos y el puntero** de cada tubería: formato, bytes por línea, tamaño, superficie, su parte del búfer de pantalla y sus marcas.
- **Los escaladores**, las **interrupciones** de pantalla y el **ahorro**: compresión del búfer, autorrefresco del panel, estados DC, si está cargado el firmware DMC y si el motor gráfico entra en reposo.
- **Un resumen para el plan**: si el puntero está libre y tiene sitio en el búfer de pantalla, qué planos y escaladores quedan libres, y qué ahorro falta por activar.
- **Un centenar de registros en crudo**, para poder mirar después lo que haga falta sin otra ronda en el portátil.

Para un registro suelto, sin parche nuevo:

```
pantalla grafica lee 70180 8
```

Lee ocho registros seguidos desde ese desplazamiento (en hexadecimal), 64 como mucho.

## Lo que no hace

- No escribe en la gráfica. Algunos registros del motor solo se leen bien después de despertarlo, y despertarlo es escribir: se leen igual y el informe avisa de que pueden no ser fiables.
- No cambia cómo se dibuja ni cuesta nada si no se usa.
- Solo existe en x86_64. En QEMU dice que no hay una gráfica Intel.

## Cómo está hecho

`src/arch/x86_64/gpu_sonda.c`. La parte que escribe el texto no toca el hardware: lo lee a través de `struct gs_acceso`, que solo tiene lecturas. El núcleo le pone los accesos de verdad, que proyectan BAR0 página a página según se pide; la prueba le pone un hardware simulado.

La orden cuelga de `pantalla` (`shell_apps.c`) porque la tabla de órdenes está en `shell.c`, que es un archivo protegido. Por lo mismo no sale en la ayuda de `pantalla`.

Los nombres y los bits son los de los manuales públicos de Intel para Kaby Lake.

## Pruebas

`tests/test_gpu_sonda_1600.c` (87 comprobaciones, con ASan): un portátil con UHD 620 como lo deja el firmware, el mismo con puntero, escalador, ahorro e interrupciones ya encendidos, sin gráfica Intel, una generación desconocida, un búfer corto y los registros sueltos.

En QEMU, `tests/prueba_sonda_1600.py`: `pantalla grafica` dice que no hay gráfica Intel, no lee ningún registro, guarda el informe en `/grafica.txt` y el sistema sigue.

**En el T480s no se ha pasado.** Es lo siguiente: arrancar, escribir `pantalla grafica` y mandar `GRAFICA.TXT`.
