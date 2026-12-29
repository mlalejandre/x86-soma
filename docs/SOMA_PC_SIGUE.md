# SOMA PC y SOMA MAC: dónde están y cómo seguir

<!-- SOMA_1295_TRASPASO -->

Estado a 29 de diciembre de 2026, tras los parches 1201 a 1296. Para continuar, pega en una conversación nueva el mensaje de
[`EMPEZAR_SESION.md`](EMPEZAR_SESION.md) con esta última línea:

```
Lo que quiero ahora: sigue con SOMA PC y SOMA MAC por docs/SOMA_PC_SIGUE.md. <y aquí, tu petición>
```

El plan y cómo está hecho por dentro: [`SOMA_PC.md`](SOMA_PC.md) y [`SOMA_MAC.md`](SOMA_MAC.md). Este documento es lo que no se ve en el código: qué está comprobado, qué no, y cómo se busca un fallo.

## En qué punto estamos

**La tanda está cerrada, a petición del autor.** No hay nada a medias.

| Qué | Estado | Quién lo ha visto |
|---|---|---|
| MS-DOS 6.22 | instalado y usado | el autor |
| Windows 95, en Pentium, con VGA de 16 colores | arranca, con sonido (1289) | el autor |
| Windows 95 con el controlador de la Cirrus, 256 colores | funciona (1292) | el autor |
| Windows 3.11, en 486 | arranca, y el ratón ya no se para (1288) | el autor |
| Windows 3.11 con sonido | **sin confirmar**: Sound Blaster 1.5, puerto 220, interrupción 5, DMA 1 | nadie |
| Windows 3.11 con 256 colores | **sin confirmar**: «Super VGA (640x480, 256 colors)» | nadie |
| Un solo puntero dentro de Windows (1291) | sin confirmar expresamente | pruebas |
| Una ventana de MS-DOS dentro de Windows (1290) | **sin confirmar** | pruebas |
| *High Color*, 800 x 600 y más en Windows 95 | **sin confirmar** | pruebas |
| Las fichas nuevas y sus esquemas de Wikimedia (1293), y quitar juegos (1294) | sin confirmar | pruebas, y QEMU el borrado |
| FreeDOS, NetBSD, MS-DOS 1.25, 2.0 y 4.0, juegos libres | arrancan | pruebas |
| Los sistemas de Apple | **ninguno visto con su ROM** | nadie |

## Lo que hay que preguntarle al autor al volver

1. ¿Suena Windows 3.11? ¿Reconoce los 256 colores? Su controlador es de 1993 y puede que no conozca nuestra Cirrus.
2. ¿Se ve bien una ventana de MS-DOS dentro de Windows, y *High Color* y 800 x 600 en Windows 95?
3. ¿Ha puesto alguna ROM de Mac? Y con ella, qué dice `abrir somamac informe`.

## Lo siguiente, por orden

1. Lo que falle de la lista de arriba.
2. **Software de verdad**, que es donde salen los fallos escondidos. Lo comercial lo prueba él; lo libre, Claude. Propuesto: CheckIt, Norton SI, Office 95 u Office 4.3, Doom II, Monkey Island y PC Fútbol 5.0 (sus tres muestras), Quake con la Voodoo, demos (Second Reality), Windows NT 4 y OS/2.
3. Esquema y juegos también en las fichas de los Mac y los Apple: basta con añadir líneas B, U, W, G y J en `src/apps/maq_fichas.txt`.
4. Ideas sin fecha: IDE por PCI, joystick, puertos serie y paralelo, MPU-401 inteligente, SCSI de verdad en los Mac, los juegos de DOS en la Juegoteca.

**Cabos sueltos** de los diagnósticos libres: NSSI dice «Keyboard Not Detected» (no toca los puertos 60h y 64h: no se sabe qué mira) y llama «Alliance» a la gráfica en el resumen, aunque en el detalle ponga Cirrus. La pasada de CGA_COMP prueba por prueba, a medias.

## La clase de fallo que más ha costado

**La BIOS de SOMA PC hace las cosas por dentro, y Windows no se entera.** Las rutinas de la ROM son `0F 3F n`, que entrega el trabajo a C. En un PC de verdad, la BIOS usa `IN` y `OUT`, y Windows (en modo V86, con el mapa de puertos de la
TSS) los intercepta para saber qué pasa. Si no hay `IN` ni `OUT`, sus controladores virtuales se quedan esperando o con una idea equivocada. Así eran cuatro fallos distintos:

| Parche | Qué | Síntoma |
|---|---|---|
| 1288 | la IRQ 12 no leía el puerto 60h | el ratón de Windows 3.11 se frenaba y se paraba |
| 1289 | la INT 13h no pasaba por el IDE | `IOS.LOG`: «ESDI trap handler not called»; Windows 95 parado tras la melodía |
| 1290 | la INT 10h cambiaba la gráfica de todos | una ventana de MS-DOS habría estropeado la pantalla |
| 1291 | y, arreglado aquello, `m->modo` ya no decía la verdad | dos punteros, y 16 colores como mucho |

Regla: un servicio de la BIOS que toque un aparato mira `pcc_vedado(c, puerto)`; si está vedado, lo hace la ROM con `IN` y `OUT` de verdad (`tests/asm/pc_hd_1289.asm`, `pc_ventana_1290.asm`). Y **nada fuera de la BIOS se fía de `m->modo`**: para saber
si hay gráficos y cuánto miden, `pcv_talla`. Los demás servicios que tocan aparatos (disquetes por INT 13h, reloj) siguen yendo por dentro.

Al buscarlo, el orden que funcionó: modo a prueba de fallos, quitar aparatos de uno en uno y mirar `hilos` y `caja`. Las primeras hipótesis (APM, «un aparato bloqueado», «el ratón inunda») eran falsas; las descartaron los datos.

## Cómo se busca un fallo en el equipo del autor

En la Terminal de SOMA, **sin apagar el PC**. Contesta con fotos de la pantalla:

| Orden | Qué dice |
|---|---|
| `abrir somapc informe` | registros, código, pila, PIC, VGA, *Sitios* (por dónde anda) y *Fallos*: cada fallo de protección con su instrucción, DX (**el puerto**), AX, la pila y el hilo (1292). Lo guarda, con `BOOTLOG.TXT` e `IOS.LOG`, en Mi unidad, en «SOMA PC informe» |
| `abrir somapc caja` | lo último que se ha hablado con cada aparato, las IRQ y las INT 13h |
| `abrir somapc hilos` | la última llamada al sistema de cada hilo de Windows, y hace cuánto: el que espera, y a qué |
| `abrir somapc vuelta` | por dónde pasa una y otra vez |
| `abrir somapc arranque` | el `BOOTLOG.TXT` de Windows 95 |

«En marcha» con todo quieto y *Sitios* en `0028:C000xxxx` es el núcleo de Windows en reposo: no está colgado, espera algo.

## El laboratorio

El motor de verdad fuera de SOMA, con discos e ISO y un guion. Es lo más rápido para repetir algo:

```
sh tools/lab_pc.sh
printf 'hasta C:\\>|40\nescribe dir~\nespera 2\ntexto\nfoto /tmp/x\n' | build/lab_pc -p mmx -c disco.img
```

Las órdenes del guion están al principio de `tools/lab_pc.c`. Teclea después de que acabe el arranque: la cola del teclado es de 15. El disquete de DOS para esto y para las pruebas de QEMU se hace con `sh tools/lab_pc.sh disquete`; de dónde salen
sus archivos, en `SOMA_PC.md`, «Probar». En él van también `MODE.COM`, `KEYB.EXE`, `KEYBOARD.SYS`, `SYS.COM` y `DEBUG.COM`: alguna prueba usa `SYS`.

## Un parche, de principio a fin

1. Rama `trabajo` desde `origin/main`. **Mirar qué hay publicado**: si al autor le falta uno anterior, el siguiente no entra (pasó con el 1281 y el 1282).
2. El cambio, con su marca `SOMA_NNNN_NOMBRE`, y una prueba que **falle con el código de antes**, dada de alta en el `Makefile`.
3. `alta()` de `tools/entrega.py`: documento, CHANGELOG, README y números.
4. `python3 tools/entrega.py cierra "SOMA_NNNN_NOMBRE: qué hace"`.
5. `python3 tools/entrega.py verifica disquete.img` (hora y media con dos núcleos; comprobar el último de varios vale por todos). Sin nada pesado a la vez: la prueba de sonido falla.
   Pasa **todas** las pruebas del proyecto, no solo las de PC y Mac: comprobar solo esas dejó pasar un fallo del 1276 en la prueba de la Mega Drive, que en GitHub sale en rojo (1296).
6. `python3 tools/entrega.py saca COMMIT NNNN nombre` y mandarle el `.patch`. Él aplica (`python3 aplicarparches.py`) y publica (`python3 publicar.py`).

## Acuerdos con el autor

- **Publica él. Claude no hace `git push`.** Mensajes cortos y en castellano llano; al fallar algo, decirlo sin rodeos, y no dar por hecho lo que no se ha comprobado.
- Las ROM de Apple, MS-DOS, Windows, los sistemas de Apple, los juegos y programas comerciales los pone él: ni se descargan ni entran en el repositorio.
- Nada de código GPL o LGPL, ni de otros emuladores. Se puede comparar el comportamiento con ellos, no copiar.
- Los archivos de `protected.txt`, solo con permiso para ese cambio.
- `struct m68k` no puede cambiar de tamaño. Si cambia `struct pc_ctl` o `pc_req`, sube `PC_VERSION`.
