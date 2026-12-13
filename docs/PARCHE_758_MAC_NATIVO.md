# Parche 758: la comprobación de publicar.py en el Mac funciona de verdad

Marcador: `SOMA_758_MAC_NATIVO`.

## Qué pasaba

Con el 757, `python3 publicar.py` compila en el Mac las pruebas del anfitrión antes de subir (`tools/mac_check.py --nativo`).
La primera vez que el autor lo usó, se negó a subir con «HARIAN FALLAR LA CI DEL MAC: 277»: fallaban todas, y todas con el mismo
error del enlazador:

    ld: open() failed, errno=2 (No such file or directory) for '/tmp/soma_ci_mac/1336_....out'

No eran las pruebas. `mac_check.py` dejaba cada prueba compilada en una carpeta fija de `/tmp` que nunca creaba. En la máquina
donde se preparó el 757 esa carpeta ya existía (la crea el modo con zig), así que allí funcionaba y no se vio.

## El arreglo

- Cada compilación, con el `cc` del Mac o con zig, deja su salida en una carpeta temporal propia (`tempfile.mkdtemp`), que se
  crea en ese momento y se borra al acabar. Ya no se usa ninguna carpeta fija.
- Lo que el 757 guardó en el Mac (`build/mac_check/nativo.json`, con las 277 como «falla») deja de valer: cambia la versión de lo
  guardado. Si no, la siguiente vez habría repetido el mismo resultado sin volver a compilar.
- Un resultado «no se ha podido mirar» (no hay `cc`, o no pudo escribir su salida) no se guarda: se vuelve a mirar.
- **Red de seguridad:** si fallan a la vez la mitad o más de las órdenes (y al menos 20), lo roto es la comprobación o el
  compilador del equipo, no las pruebas. `mac_check` lo dice, enseña el primer error, no guarda nada y sale con 2 («no
  comprobado»). `publicar.py` avisa y sigue con la subida, en vez de bloquearla por algo que no es.

## Pruebas

En `tests/test_mac_check_757.py`:

- El modo del Mac (`nativa`) con el `cc` del equipo y una carpeta temporal recién creada: un programa bueno compila y enlaza,
  uno malo falla con su error, y no queda nada ni en la carpeta ni en la temporal.
- `sospechoso()`: 277 de 361 es la herramienta; 30 de 361 son fallos de verdad.
- Ninguna de las herramientas del Mac nombra una carpeta fija; es lo que habría cazado el fallo, porque la prueba de
  compilar no lo veía en una máquina donde la carpeta ya existía.
- `mac_check.py --nativo` de principio a fin con el `cc` de Linux y sin esa carpeta: `TODO BIEN`.
