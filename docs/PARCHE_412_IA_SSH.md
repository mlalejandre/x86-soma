# Parche 412 · Preparar el servidor de IA por SSH desde SOMA

**Hace falta `make`** y volver a grabar el pendrive. Requiere el 411, que arregla la conexión SSH por IP.

```
python3 parche_412_ia_ssh.py
python3 parche_412_ia_ssh.py --comprobar
```

## Para qué

Con el 410, el Mac deja el lanzador del servidor preparado al grabar el pendrive. Con este, el portátil lo hace solo, por SSH:
sirve si el servidor se reinstala, si cambia la clave del lanzador o si no tienes el Mac a mano.

## Cómo se usa

1. La primera vez, en la aplicación SSH:
   - guarda el servidor (Buscar en mi red > Añadir; tiene que ser **la misma dirección** que *Servidor* en Ajustes > IA);
   - conéctate una vez para confirmar su huella;
   - pulsa **Instalar clave**.
2. En Ajustes > IA > Local / red, pulsa **Preparar por SSH**. Con la ventana estrecha es el enlace **por SSH**, junto a
   *Lanzador*. También vale `llm-config preparar` en el terminal.
3. Sale la lista de modelos que el servidor puede arrancar: toca uno.

## Qué hace en el servidor

Una sola orden por SSH (`src/agent/ia_ssh.c`, menos de 1 KB, dentro de `sh -c '...'` para que valga con bash, zsh o fish):

- Sube `soma_lanzador.py` a `~/.local/share/soma/`. Va dentro del núcleo con `.incbin`, así que es la versión de este SOMA.
  Se manda por la entrada de la orden y se lee con `head -c N` (el túnel SSH no puede mandar «fin de entrada»); se comprueba el
  tamaño antes de sustituir el que hubiera.
- Lo instala o actualiza como servicio de usuario con `--actualizar-servicio` (nuevo en el lanzador). Es igual que
  `--instalar-servicio`, pero conserva las variables que ya tenía el servicio (rutas de `llama-server`, de los modelos…, las que
  puso el Mac). Después `daemon-reload`, `enable` y `restart`.
- Si systemd de usuario no está, para el lanzador viejo y arranca el nuevo con `nohup`. El patrón de `pkill` exige que el proceso
  sea `python… …/soma_lanzador.py`: la propia orden lleva ese nombre en su línea, y con un patrón suelto se mataba a sí misma
  (lo encontró la prueba con un `sshd` real).
- Pide `loginctl enable-linger` si ya está o si `sudo` no pide contraseña.
- Escribe la clave del lanzador. SOMA la lee, la guarda cifrada en `/etc/llm.conf`, la borra de la memoria y espera hasta 10 s a
  que el lanzador conteste.

## Lo que puede decir

| Situación | Mensaje |
|---|---|
| no hay equipo guardado con esa dirección | guárdalo en la aplicación SSH, conéctate e Instala la clave |
| huella sin confirmar | conéctate una vez desde la aplicación SSH |
| pide contraseña | Instalar clave en ese equipo |
| llavero cerrado | desbloquea la sesión |
| sin python3 / no se pudo subir | lo que falta en el servidor |
| listo como servicio | y, si no hay linger, `sudo loginctl enable-linger` una vez |
| listo con nohup | tras reiniciar el servidor, repite Preparar por SSH |
| no contesta en el 8086 | ¿un cortafuegos? |

## Pruebas

- `tests/test_ia_ssh_412.c`: la orden cabe con cualquier tamaño, va entera entre comillas simples y lee exactamente N bytes; el
  patrón de `pkill` anclado; leer la salida (con `\r\n`, basura, claves que no son del lanzador); los mensajes caben en Ajustes.
- `tests/test_ia_ssh_412.py` (`make test`) ejecuta la orden de verdad con `sh`:
  - **sin systemd**: sube el lanzador idéntico aunque detrás vengan más bytes, mata el lanzador viejo y deja vivo un proceso que
    solo lleva el nombre en sus argumentos; el nuevo responde con su clave;
  - **con systemd** (simulado): conserva las variables del servicio, que apunta al lanzador nuevo, y pide recargar, activar y
    reiniciar.
  - `pkill` va envuelto para que solo pueda tocar procesos de la prueba: no mata un lanzador real del equipo.
- A mano, en QEMU contra un `sshd` real con un usuario de prueba:
  - `llm-config preparar` lo deja listo; después arrancar un modelo y probarlo da «FUNCIONA … SOMA TEST OK»;
  - el **clic** en «por SSH» de Ajustes > IA hace lo mismo y enseña la lista de modelos.
