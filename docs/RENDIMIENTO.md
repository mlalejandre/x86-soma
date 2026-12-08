# Rendimiento de SOMA: dónde está y cómo medirlo

<!-- SOMA_574_RENDIMIENTO -->

Resultado de la auditoría de rendimiento y de los parches 539 a 573. Las cifras de QEMU sirven para comparar SOMA consigo mismo;
las que cuentan para la batería son las del T480s, que se miden con el procedimiento de abajo.

## Antes y después, en QEMU (TCG, 512 MiB, 1920 × 1080)

| Situación | Antes (parche 538) | Ahora (573) | Cómo se mide |
|---|---|---|---|
| Escritorio vacío: tiempo en HLT | 90 % | 97-99 % | `make perf-check` |
| Escritorio vacío: despertares por segundo | ~2.000 | ~30 (575) | `tools/perfil_reposo.py --escenarios vacio` |
| Interrupciones del reloj en reposo | 1.000 por segundo | ~210 por segundo | `irq reposo` (parche 562) |
| Dibujar abierto y quieto: en HLT | 63 % | 95 % | `--escenarios dibujar` |
| Terminal abierta y quieta: en HLT | 64 % | 93 % | `--escenarios terminal` |
| Navegador con una página quieta: en HLT | 26 % | 84 % | parche 552 |
| Monitor del sistema abierto: en HLT | 69 % | 86 % | parche 545 |

Lo que sigue despertando con el escritorio vacío (por segundo, desde el 575): el escritorio 20 (duerme como mucho 50 ms) y, una vez
por segundo cada uno, `netd`, `httpd`, `acpisci` y `scrcapd`. La red avisa por MSI, el SCI por el IOAPIC y el servicio aislado ya
no sondea. Con el WiFi conectado, su gestor sigue mirando cada 8 ms (el chip no avisa todavía con interrupciones).

`make perf-check` falla si el escritorio vacío pasa del 8 % de CPU activa o de 250 despertares por segundo, o si una ventana quieta
pasa del 25 % (antes 10 %, 45 % y 1.500). Los umbrales dejan margen para máquinas de integración más lentas.

## Medir en el T480s

Lo que importa es cuánto dura la batería. SOMA lee el consumo de la batería por ACPI (`bateria` muestra «descargando a N mW»).

1. **Preparación.** Batería por encima del 80 %, cargador desenchufado, brillo fijo (`brillo 50`), WiFi como se use a diario,
   sin USB conectados. Arrancar y esperar 2 minutos a que terminen las tareas del arranque.
2. **Escenarios** (5 minutos cada uno, sin tocar nada salvo lo que se dice):
   - escritorio vacío (panel de SOMA cerrado);
   - una ventana quieta: la Hoja de cálculo; después el Navegador con una página ya cargada;
   - escribir en el Procesador de textos a ritmo normal;
   - un vídeo en SOMA Media;
   - SOMA contestando una pregunta larga (el consumo de la red y la pantalla).
3. **Lectura.** Durante cada escenario, `bateria` cada minuto desde la terminal y apuntar los mW. La media de los últimos 3 minutos es la cifra del escenario.
4. **Comparación.** Mismo procedimiento con el sistema de referencia que elija el autor (por ejemplo, la distribución de Linux que
   tenga instalada, con `powertop` o `/sys/class/power_supply/BAT0/power_now`), mismo brillo y misma red.

Apuntar los resultados en la tabla:

| Escenario | SOMA 538 (mW) | SOMA 573 (mW) | Referencia (mW) |
|---|---|---|---|
| Escritorio vacío | | | |
| Hoja de cálculo quieta | | | |
| Navegador con una página quieta | | | |
| Escribir en el Procesador | | | |
| Vídeo | | | |
| SOMA contestando | | | |

Para medir el 538 basta con arrancar un pendrive grabado antes de los parches (o aplicar `--revertir` de 573 a 539 en orden inverso).

## Lo que queda de la hoja de ruta

- **Tablas de páginas aisladas (S1, Meltdown).** Es lo más importante que queda para el T480s: un programa de `cc -run` podría leer
  memoria del núcleo. Pide trampolines de entrada para las llamadas al sistema y todas las interrupciones desde ring 3, con su
  propia tabla de páginas, y una opción de arranque para apagarlo. No se puede comprobar el efecto en QEMU (TCG no es vulnerable),
  solo que todo sigue funcionando; conviene probarlo en el T480s antes de darlo por bueno.
- **Direcciones al azar (S2).** Los programas de ring 3 se enlazan en direcciones fijas; aleatorizar de verdad pide enlazarlos como
  PIE y reubicarlos al cargar.
- **Emuladores fuera del núcleo (S3, S9).** Los núcleos de las Consolas pasan a un servicio de ring 3 (el 571 ya los fuzzea).
- **Interrupciones del WiFi.** El gestor del Intel 8265 mira cada 8 ms con la red conectada: con MSI bajaría mucho en el T480s,
  pero hay que probarlo en el equipo (QEMU no emula ese chip).
