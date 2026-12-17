# Parche 862 — Repartir mejor entre los núcleos (fase 1)

<!-- SOMA_862_NUCLEOS -->

Primera fase del análisis de cómo aprovecha SOMA los núcleos del procesador (diciembre de 2026). El modelo no cambia: el núcleo 0
lleva el sistema y los demás calculan los trozos que les manda `smp_parallel` (pintar la pantalla, criptografía), los hilos de
cálculo de la IA, la voz y los emuladores, y la consola que se esté jugando en su núcleo reservado. Este parche quita pérdidas de
ese reparto en x86_64. En AArch64 no cambia nada.

## Lo que pasaba

1. **Con un solo hilo de usuario, todo el reparto iba al núcleo 0.** `smp_parallel_n` miraba si había hilos de usuario (la IA,
   la voz, la mitad del cuadro de un emulador) y, si había uno, calculaba todo en el núcleo 0, aunque quedaran núcleos libres.
   Mientras la IA escribía una respuesta, el escritorio se pintaba con un núcleo.
2. **El orden de los núcleos era el de la tabla del firmware (MADT).** Un reparto en menos trozos que núcleos (`smp_parallel_n`
   con n pequeño) caía en los primeros de la tabla. Si el firmware numera los hilos seguidos (0 y 1 en el mismo núcleo físico),
   el primer secundario era el hermano de hyperthreading del 0.
3. **Con la consola en marcha, el reparto se cortaba en el índice del núcleo reservado** y podía usar su hermano de
   hyperthreading. Le quitaba ciclos a la consola, justo lo que el 857 evita con los hilos de usuario.
4. **Cada trabajo vaciaba la TLB entera del secundario**, por si el núcleo 0 había cambiado las tablas de páginas. Un fotograma
   reparte varias veces; cada vez el secundario volvía a recorrer las tablas desde cero.
5. **El perfil de energía (`energia rendimiento|equilibrado|ahorro`) se aplicaba con `smp_parallel_n`:** con la IA en marcha
   solo llegaba al núcleo 0 y los demás se quedaban con la preferencia de frecuencia (HWP) anterior.

## Qué cambia

- **`src/core/smp_reparto.h`** (lógica pura, con prueba del anfitrión): el orden de los secundarios (uno por cada núcleo físico
  distinto, y distinto del del 0, y después los hermanos de hyperthreading) y la elección para un reparto: los libres en ese
  orden, **sin el hermano de un núcleo ocupado** (hilo de usuario o consola).
- **`smp_parallel_n`** (`src/arch/x86_64/smp.c`) usa esa elección con el reparto tomado (`g_busy`: ni hilos de usuario ni
  reservas nuevas mientras tanto). El trozo `i` va al secundario `sel[i - 1]`; las funciones de trabajo siguen recibiendo
  `idx` = 0..n-1.
- **`smp_cpus()`** dice cuántos se pueden usar ahora (1 + los libres), en lugar de todos o del índice del reservado.
- **TLB:** `vmm_tlb_gen` (`vmm.h`) sube cada vez que el núcleo 0 cambia una entrada de las tablas del núcleo: en el `invlpg` de
  `vmm.c`, en `memprot_apply` y al activar el write-combining del framebuffer (`bootfb.c`). El secundario solo vacía su TLB
  antes de un trabajo si ha cambiado. El orden está garantizado: el núcleo 0 sube la versión antes de publicar la secuencia del
  trabajo (escritura `seq_cst`) y el secundario la lee después de ver la secuencia (lectura `acquire`).
- **Energía:** el perfil tiene una versión; cada secundario la mira antes de cada trabajo (`cpupower_ap_al_dia`) y se pone al
  día. Un núcleo que calcula para la IA recibe el perfil nuevo cuando acaba ese trabajo.
- **`energia` (lecturas por núcleo):** cada núcleo deja su lectura en su sitio (`smp_nucleo_actual`), no en el de su trozo.
  Los ocupados (IA, consola) salen sin lectura en vez de descolocar la lista.

### Qué no se ha tocado, y por qué

- **El reposo de los secundarios.** En el perfil «equilibrado» duermen en C6, y despertar de C6 cuesta unos 85 µs. Usar C1 justo
  después de un trabajo ahorraría ese despertar en los fotogramas seguidos, pero un secundario no tiene reloj propio. Una vez
  dormido en C1, se quedaría así hasta el siguiente trabajo, aunque fueran horas, y el procesador no bajaría a sus estados de
  paquete profundos (batería). Hace falta un temporizador del LAPIC en cada secundario; queda para otra fase. Quien quiera la
  respuesta más rápida tiene `energia rendimiento` (C1 en todos).
- **AArch64:** sin hyperthreading ni hilos de usuario en los secundarios, el orden y la elección no cambian nada. Allí lo
  pendiente es otra cosa (ver el análisis): el núcleo reservado para las consolas y fijar la frecuencia de la Pi 5.

## Regla nueva

Quien cambie una entrada **presente** de las tablas de páginas del núcleo fuera de `vmm_map_page`/`vmm_unmap_page`/
`vmm_protect_page` tiene que llamar a `vmm_tlb_cambio()`. Si no, un núcleo secundario puede seguir usando la traducción vieja.
Crear una entrada donde no había nada no lo necesita: el procesador no guarda en la TLB lo que no está presente.

## Pruebas

- `tests/test_smp_reparto_862.c` (en `make test`): el T480s con las dos numeraciones de la MADT, sin hyperthreading, la IA en
  marcha (solo queda el hermano del 0), la consola reservada (ni el reservado ni su hermano), un núcleo que no arrancó, el límite
  de 16 y el máximo pedido. 21 comprobaciones.
- `tests/prueba_nucleos_862.py` (QEMU, a mano; acepta otra imagen para comparar): SOMA con `-smp 8,cores=4,threads=2`. Con
  una consola en marcha (emula con un hilo de usuario en un secundario), `cpus prueba` reparte en 6: sin ese núcleo ni su
  hermano. Con la imagen del 861 se queda en **1**. Sin consola, 8 con las dos imágenes, y otra vez 8 al parar la consola. El
  cambio de perfil de energía responde con la consola en marcha.
- `test_vmm` y el resto de `make test`, `make ci-nucleo`, `github_check.py`.

## Cómo medirlo en el ThinkPad

QEMU no sirve para medir velocidad (sin aceleración y en un anfitrión con pocos núcleos). En el T480s:

```
cpus
cpus prueba
energia
```

`cpus` dice cuántos núcleos hay en uso y los trabajos de cada uno; `cpus prueba` mide la aceleración con todos. Con la IA
respondiendo, `cpus prueba` antes daba 1 núcleo y ahora debe dar 2 (el 0 y su hermano). Para el escritorio:
`make banco-escritorio` antes y después.
