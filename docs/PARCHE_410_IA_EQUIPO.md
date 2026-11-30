# Parche 410 · La IA en el portátil

**Hace falta `make`** y volver a grabar el pendrive (`python ejecutar.py` → 8, t480s-usb). Requiere el 409.

```
python3 parche_410_ia_equipo.py
python3 parche_410_ia_equipo.py --comprobar
```

## Lo que pasaba

En QEMU, `ejecutar.py` entra por SSH en el servidor (192.168.1.200), arranca `llama-server` con el modelo elegido en el puerto
8087 y lo **para al salir**. SOMA, dentro de QEMU, solo tiene que hablar con el 8087.

En el portátil no hay nadie que haga eso. Para eso está el **lanzador** (`tools/soma_lanzador.py`, desde el parche 196): un servicio
pequeño que corre en el servidor, escucha en el 8086, lista los `.gguf` y arranca o para `llama-server` cuando SOMA se lo pide.
Solo atiende a la red local y con una clave. Si no estaba instalado, o no tenía la clave, Ajustes > IA no podía hacer nada:

- **Ver modelos** preguntaba a `llama-server` (8087), que estaba apagado;
- **Arrancar servidor** decía «falta la clave del lanzador».

## Qué cambia

### En el Mac: `ejecutar.py`

Al grabar el pendrive del T480s (`tools/ia_equipo.py`):

1. Comprueba el SSH con el servidor: el mismo de QEMU, `SERVER_USER@SERVER_IP`. Si no hay SSH sin contraseña, dice cómo
   arreglarlo (`ssh-copy-id`) y el pendrive se graba igual, sin `IA.TXT`.
2. Sube `tools/soma_lanzador.py` a `~/.local/share/soma/` del servidor y lo instala como servicio de usuario de systemd
   (`soma-lanzador`). Le pasa las variables de entorno que tengas en el Mac (`LLAMA_SERVER_BIN`, `MODELS_DIR`, `REMOTE_CTX`…),
   así usa lo mismo que en QEMU. Lo reinicia, para que corra la versión nueva.
   - Si systemd de usuario no está, lo arranca con `nohup` y avisa.
   - Si el servicio no va a arrancar solo con el servidor (linger) y `sudo` pide contraseña, dice la orden:
     `sudo loginctl enable-linger <usuario>`, una sola vez.
3. Lee la clave del lanzador y comprueba desde el Mac que el lanzador responde con ella. Si no, avisa: puede ser el cortafuegos o
   el puerto.
4. Escribe `IA.TXT` (servidor, clave del lanzador y modelo por defecto) en la partición SISTEMA del pendrive, a través de
   `construyeimagen.py --ia-txt` y `soma_disco.SISTEMA_EXTRA`. La copia del Mac se borra al terminar.

Otras formas de usarlo:

- `python ejecutar.py --preparar-ia`: solo prepara el servidor y enseña la clave, para ponerla a mano.
- `python ejecutar.py --sin-ia`: graba sin tocar el servidor.

### En SOMA

- **`IA.TXT`** (`llm_semilla_usb`, `llm_semilla_aplica`):
  - Se lee al arrancar, antes de la prueba del LLM. Si hay contraseña de sesión, espera a que se abra el llavero, porque
    `/etc/llm.conf` va cifrado.
  - El servidor y la clave se ponen siempre. El modelo, solo si no había uno. El proveedor pasa a «Local / red» solo si el que
    había no se podía usar (sin clave).
  - Si un valor no vale, no se cambia nada.
  - Después `IA.TXT` se reescribe en su sitio con un texto sin datos: la clave no se queda en el pendrive.
  - `llm-config semilla` lo hace a mano.
- **Diagnóstico** (`llm_diagnostico`, `llm-config diagnostico`). Prueba `GET /health` del servidor (o `/v1/models`, para Strata) y
  `GET /v1/estado` del lanzador, con la clave si la hay. Las respuestas posibles:

  | Lo que ve | Lo que dice |
  |---|---|
  | sin IP | Sin red: conecta el cable o la WiFi |
  | `/health` 200 / 503 | responde / está cargando |
  | apagado, lanzador 200 | pulsa Arrancar servidor y elige un modelo |
  | apagado, lanzador 401 sin clave | falta la clave: `python3 soma_lanzador.py --clave` en el servidor |
  | lanzador 401 con clave | la clave no es la del servidor |
  | lanzador 403 | el lanzador solo atiende a la red local |
  | nada | ¿está encendido? La primera vez: `python ejecutar.py --preparar-ia` |

- **Ajustes > IA** usa el diagnóstico en los tres botones. Si `llama-server` está apagado y el lanzador contesta, **Ver modelos**
  enseña directamente los modelos que se pueden arrancar.

## Pruebas

- `tests/test_ia_equipo_410.c` (`make test`): `IA.TXT` normal, con `\r\n` y relleno, en blanco, con valores malos (no cambia
  nada), con campos que no tocan (`clave.claude` se ignora), sin pisar el modelo ni un proveedor que funciona. Cada caso del
  diagnóstico, y que su texto cabe en el aviso de Ajustes.
- `tests/test_ia_equipo_410.py` (`make test`): `preparar()` contra un servidor simulado. El SSH se ejecuta en el propio equipo con
  un HOME temporal, sin systemd ni sudo, y con el **lanzador real**. Tiene que dejarlo respondiendo, con su clave, y avisar del
  `nohup`. Sin SSH, explica `ssh-copy-id`. También comprueba que `IA.TXT` acaba en SISTEMA de un pendrive hecho por
  `soma_disco.grabar` y que están las opciones nuevas.
- En QEMU (a mano):
  - Con un pendrive USB emulado con `IA.TXT` y el lanzador real en el anfitrión: SOMA lo importa al arrancar y lo deja en blanco.
    El diagnóstico dice «apagado, pero el lanzador responde». `llm-config lanzar 1` arranca el modelo y `llm-config probar` da
    «FUNCIONA … SOMA TEST OK». En Ajustes > IA, Ver modelos enseña los del lanzador.
  - Sin clave, con la clave mala y sin nadie: los mensajes de la tabla.
