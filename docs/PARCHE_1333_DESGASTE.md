# Parche 1333: el bloqueo total del navegador, encontrado; y las letras que se agotaban tras una tarde de uso

<!-- SOMA_1333_DESGASTE -->

Va encima del 1332. El plan está en [NAVEGADOR_JAVASCRIPT.md](NAVEGADOR_JAVASCRIPT.md).

Primer paso de la línea nueva: buscar los fallos que solo salen con el uso largo. Hay dos herramientas nuevas que hacen de persona con prisa durante un buen rato (ir a otra web a medio cargar, pestañas, atrás, clics, rueda, teclas), y han dado con tres fallos.

## El navegador se quedaba bloqueado para siempre

Era el fallo de «se bloquea toda la aplicación y da igual cerrarla y volverla a abrir».

Cuando una página no suelta el navegador, SOMA termina su proceso y lanza otro (parche 1327). Lo mismo al cerrar la ventana. Pero **dos hilos recogían al proceso muerto a la vez**: el que lleva las pestañas y el que dibuja la ventana. Si el segundo llegaba antes, el primero se quedaba esperando para siempre a un proceso que ya no existía. Ese hilo es el que atiende todo lo que se pide (direcciones, pestañas, cerrar), así que el navegador no volvía a contestar hasta reiniciar el equipo.

Pasaba una de cada bastantes veces, según en qué momento cayera el dibujo de la ventana. Salió a los seis minutos de uso al azar en QEMU.

- Recoger, parar y lanzar el proceso se hace ahora de uno en uno (`web_r3.c`).
- Esperar a un proceso que ya se ha llevado otro ya no espera para siempre (`usermode.c`).
- **`navegador turnos`** es la prueba: lanza y para el proceso doce veces mientras otro hilo pregunta sin parar por él. Sin el arreglo se queda colgada a la primera; con él, doce de doce en unos segundos.

## A las treinta webs, las siguientes salían sin su letra

Las letras que trae cada web se guardaban para siempre en una tabla de 218 sitios. Con la ventana abierta toda la tarde la tabla se llenaba, y **desde ahí ninguna web nueva podía poner sus letras**: texto con la letra de respaldo y cuadros en lugar de iconos, hasta cerrar el navegador.

Ahora, cuando no caben más, se sueltan las que ya no usa ninguna página abierta. Las de las pestañas abiertas no se tocan. Probado con 720 letras seguidas.

## Las páginas guardadas en el equipo, sin su letra

Una página abierta desde un archivo (una web guardada, un documento) no cargaba nunca las letras que tuviera a su lado: solo se pedían las de internet. Ahora se cargan, como en Chrome.

## Lo que se ha mirado y está bien

- Con ASan, cinco tandas de 120 a 150 pasos al azar sobre 35 webs: ningún acceso a memoria ya soltada.
- La memoria no crece con el uso: sube y baja con las pestañas abiertas.
- Con todo cerrado quedan unos 160 MB pedidos, y está visto de quién son: 104 de la caché de la red (tiene tope), 21 de letras (ahora se sueltan al pasar de 24), 10 de las pilas de las descargas y 11 de memoria de pintar que se reutiliza. Nada se pierde.
- En QEMU, tres tandas de 40 a 60 pasos con webs grabadas: el navegador contesta siempre y su proceso no se cae.

## Las herramientas

- `python3 tools/banco_web/desgaste.py sitios.txt [--pasos 300] [--semillas 1,2,3] [--san] [--queda]`: el motor suelto, en Linux. Con `--queda` dice quién pidió la memoria que sigue sin devolver con todo cerrado.
- `python3 tests/prueba_desgaste_1333.py [semilla [pasos]]`: el navegador de verdad en QEMU, con las webs grabadas. Cada ocho pasos abre una página de control y comprueba que contesta.

Cada semilla repite siempre lo mismo, para poder volver a un fallo.

## Pruebas

`tests/web/1333` (la letra local, igual que Chrome) y las 720 letras, en `test_motor_web_959.py 1333`, también con ASan. `navegador turnos` y las tandas de QEMU, a mano. Nada se ha probado en el T480s.

## Archivos protegidos

`src/arch/x86_64/web_r3.c` y `web_r3.h` (el turno y su prueba), `src/arch/x86_64/usermode.c` (una línea: no esperar a un proceso que ya se han llevado), `src/agent/shell_apps.c` (la orden `navegador turnos`) y `src/apps/web_page.c` (letras en uso y letras locales). El autor dio permiso el 30 de diciembre de 2026.
