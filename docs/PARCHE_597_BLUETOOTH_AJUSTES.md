# Parche 597 — Bluetooth: sin congelar el escritorio y su página en Ajustes

<!-- SOMA_597_BLUETOOTH_AJUSTES -->

Con la 596 el Bluetooth ya funciona en el T480s (firmware en marcha, 32 dispositivos encontrados). Quedaban dos cosas: el
escritorio se quedaba congelado unos segundos al encender o buscar, y faltaba gestionarlo desde Ajustes.

## Por qué se congelaba

- Las órdenes del Terminal se ejecutan en el hilo del escritorio, salvo las que se sabe que tardan (`wifi buscar`, `python`…), que
  van en un hilo aparte. `bluetooth` no estaba en esa lista: mientras se cargaba el firmware o se buscaba, el escritorio esperaba.
- Además, el hilo del Bluetooth, con tráfico, hacía `thread_yield` sin parar: buscando, con anuncios llegando todo el rato, no
  soltaba el procesador.

## El cambio

- `bluetooth enciende | buscar | empareja | olvida | apaga` van en el hilo de segundo plano del Terminal.
- El hilo del Bluetooth duerme 1 ms entre vueltas cuando hay tráfico (20 ms en reposo).
- **Ajustes > Bluetooth** (justo debajo de Redes; también `ajustes bluetooth`):
  - interruptor de encendido, estado («Encendido · visible como SOMA»), adaptador y dirección;
  - **Mis dispositivos**: cada vinculado con su icono, tipo, dirección, estado (Conectado / Conectando / No conectado) y
    **Olvidar**;
  - **Dispositivos cercanos**: **Buscar** (la lista se va llenando mientras busca), primero los que dicen su nombre y por
    intensidad, con icono, tipo y barras de señal; opción para ver también los que no dicen su nombre; al elegir uno, **Emparejar**
    (los clásicos aún no);
  - el **código de 6 cifras** de un teclado sale en grande mientras se empareja.
  - Todo lo que tarda va en su propio hilo (`bt_ui_pide`): la página nunca espera. Si algo se ha pedido desde el Terminal, la página
    lo muestra igual (botones desactivados, «Buscando…»). Solo se vuelve a dibujar cuando cambia algo del Bluetooth.

## Comprobado

- `tests/prueba_bluetooth_ajustes_597.py` (nueva, QEMU): con clics de ratón de verdad sobre la página, encender, buscar, elegir el
  ratón, emparejarlo, olvidarlo y apagar; mientras tanto se mueve el puntero y se comprueba que el escritorio lo dibuja enseguida
  (9 de 9 sin congelarse).
- `prueba_bluetooth_589` (14/14), `_590` (12/12) y `_591` (12/12). x86_64 y aarch64 compilan sin avisos. Necesita `make` y
  `make t480s-usb`.
