# Parche 1280: Lo que se ve usando SOMA PC como la primera vez

<!-- SOMA_1280_COMO_USUARIO -->

Va encima del 1279. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

Se arrancó SOMA en QEMU y se usó SOMA PC y SOMA MAC con el ratón y el teclado, sin la Terminal, anotando cada tropiezo.

## Qué cambia

- **Cerrar la ventana con el ordenador encendido avisa.** Antes lo apagaba en el acto, con Windows y lo que hubiera sin guardar dentro. Ahora pide pulsar la × otra vez. También en la lista de ventanas y con la ventana apartada.
- **C: vacía.** Decía «Crear uno», pero solo se creaba pulsando justo en esas palabras; en el resto de la caja pedía elegir uno. Ahora toda la caja lo crea, y en el recuadro hay un botón «Ya tengo uno». En SOMA MAC, igual.
- **El disco duro, con el PC encendido, no se toca**: ni se expulsa ni se cambia ni se crea. En uno de verdad tampoco se puede, y hacerlo estropea lo que esté escribiendo.
- **El selector de disquetes se abre donde se cogió el último**, y no siempre en Mi unidad. En SOMA MAC, igual.
- **El Turbo vuelve a estar puesto al apagar.** Si se quitaba para un juego, al día siguiente el 486 iba a 8 MHz sin que se supiera por qué.
- **Sound Blaster 16**: al acabar un sonido, la última muestra se quedaba puesta en la salida, y al empezar el siguiente se oía un chasquido.
- Las tarjetas dicen la velocidad elegida para cada ordenador, Reset se ve apagado cuando no sirve, y la lista de juegos dice bien dónde se crea el disco.

## Comprobado

- `test_pc_app_1203`, `test_mac_app_1224` y `test_pc_sb16_1215`, con los casos nuevos.
- Otra vez a mano en QEMU: el recuadro nuevo, el aviso al cerrar y el segundo clic.

## Archivos protegidos

No toca ninguno.
