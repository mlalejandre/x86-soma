# SOMA_1110_COLA_WIFI - la WiFi manda antes lo que corre prisa, y el informe cuenta tambien lo que se recibe

El informe del T480s con el 1108 y el 1109 decia que el motor ya no es el freno (YouTube: 0,9 s trabajando de 9,7) y que las cuatro webs bajaban a unos 3-5 Mbit/s entre
todas sus conexiones, con preguntas de nombres de medio segundo y todavia 16 tramas tiradas en Marca. El motor, en el banco y con buena red, pinta esa misma YouTube en 2 s.

## La causa mas probable

En la radio solo habla uno a la vez, por turnos. El punto de acceso manda en cada turno un paquete de decenas de tramas; SOMA, **una sola** (la tarjeta no envia en paquetes). Al bajar
una web, casi todo lo que SOMA manda son acuses de recibo (uno por cada dos segmentos): se amontonaban en la tarjeta, la descarga iba al paso de esos acuses, y las preguntas de
nombres, los saludos y las peticiones esperaban su turno detras de ellos. El 1108 agrando esa fila; no la ordeno.

**Esto se ha comprobado en un simulador, no en la tarjeta**: la prueba usa la pila de red de verdad, pero la radio es un modelo. El informe nuevo dira si en el T480s era eso.

## Que cambia

- **Una cola ordenada** (`src/drivers/wifi_cola.c`): en la tarjeta solo hay 16 tramas; las demas esperan en SOMA. Lo que no es un acuse sale antes (y un acuse por cada cuatro), y un acuse
  que confirma mas ocupa el sitio del que ya esperaba de la misma conexion. Los repetidos, que avisan de que falta un trozo, salen los tres primeros. Es lo que hacen Linux (CAKE) y otros.
- **La cuenta de lo que hay en la tarjeta** sale del numero de trama que trae cada respuesta: si se pierde una, la siguiente la corrige.
- **Nombres**: caben 64 preguntas a la vez. El codigo contaba con 32, pero solo habia sitio para 16, y una portada pregunta mas de 30. Si el servidor de nombres no contesta a la primera, se
  pregunta tambien al segundo que da el router. Con la VPN puesta, solo al del tunel.
- `wifi cola off` vuelve a lo de antes hasta apagar, para comparar; `wifi cola on`, a lo nuevo. `wifi cola` ensena como ha ido.

## Medidas (simulador)

24 servidores, 3,6 MB, linea de 100 Mbit/s y 16 ms:

| | 1109: todo | ahora | 1109: saludo medio | ahora | 1109: peor nombre | ahora |
|---|---|---|---|---|---|---|
| Radio limpia | 0,91 s | 0,68 s | 42 ms | 31 ms | 59 ms | 28 ms |
| Dos vecinos en el canal | 2,5 s | 1,1 s | 357 ms | 64 ms | 128 ms | 58 ms |
| Seis vecinos | 6,8 s | 2,0 s | 425 ms | 127 ms | 287 ms | 189 ms |

## El informe dice mas

`navegador diagnostico` espera a que la pagina este cargada y pintada (YouTube salia a medias, con su programa aun bajando) y anade:

- `al recibir: desordenados, repetidos`: lo que se pierde al bajar.
- `Servidor de nombres: N respuestas, media, la peor`: lo que tarda el, sin contar lo que tarde el motor en mirarlo.
- `WiFi ...`: norma, ancho, senal, velocidades, lo bajado y el mejor segundo; huecos, tramas sin sitio y cuantas habia de golpe (cerca de 248, la tarjeta tira); lo enviado, los
  reintentos, los acuses ahorrados y lo que mas ha esperado una trama.

## Lo que no era de SOMA

`pixelcounter.marca.com` y `pixelcounter.elmundo.es` firman el saludo cifrado con SHA-1. OpenSSL lo rechaza igual que SOMA. No se admite: es una firma que se puede falsificar.

## Pruebas

- `tests/test_aire_1110.c`: la cola pieza a pieza (tambien con tramas rotas, con ASan) y las tres radios de la tabla.
- `tests/test_iwl_rx_447.c`: el controlador de verdad enviando, con respuestas que se pierden, y el renglon del informe.
- `tests/test_red_1101.c`: 40 nombres a la vez y el servidor de reserva.
- El Mundo y YouTube de verdad dentro de SOMA en QEMU (sin WiFi: QEMU no emula la tarjeta).
