# Parche 1285: Windows y los bloques de mas de 64 KB

<!-- SOMA_1285_LAR -->

Va encima del 1284. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Que pasaba

Windows 95 en modo seguro cerraba el Administrador de dispositivos con un «general protection fault» al abrir la Sound Blaster. Con los detalles que mando el autor se ha podido seguir: el controlador de pantalla guardaba en memoria
un trozo de pantalla de 429 lineas, en un bloque de 13480h bytes, y faltaba siempre justo al llegar al byte 3480h. Los mismos digitos sin el primero: el bloque habia perdido los bits altos de su tamano.

La causa es la instruccion `LAR`, que lee los permisos de un segmento. En 32 bits devuelve tambien los cuatro bits altos del limite. Los manuales de Intel los dan por indefinidos, y SOMA PC los devolvia a cero, pero un procesador de verdad los
devuelve tal cual (medido en un Xeon: 00CFF300h). Un sistema que lee asi los permisos, los cambia y los vuelve a escribir recortaba **todos sus bloques de mas de 64 KB**.

## Que cambia

- `LAR` devuelve los bits altos del limite, como el procesador de verdad.
- Una suma con acarreo (`ADC`, `SBB` y otras que leen y escriben) a caballo de dos paginas, si falta la segunda, falta antes de tocar las banderas: antes se repetia con otro acarreo. Y CR2 dice el principio de la pagina que falta.
- `abrir somapc informe`: en *Fallos* salen tambien los de pagina, con la direccion, cuantas veces y hace cuanto.

## Pruebas

`tests/test_pc_lar_1285.c`, en el 386, el 486, el Pentium y el Pentium MMX: un bloque de 13480h bytes, sus permisos leidos y vueltos a escribir, y una palabra escrita en 347Fh. Sin el arreglo falta en el mismo sitio que Windows. Y el `ADC` a caballo de dos paginas.

**Sin comprobar con Windows**, que lo pone el autor: el fallo del Administrador de dispositivos es este seguro; que Windows 95 y 3.1 se paren al iniciarse por lo mismo es lo mas probable, pero no esta demostrado.

## Archivos protegidos

No toca ninguno.
