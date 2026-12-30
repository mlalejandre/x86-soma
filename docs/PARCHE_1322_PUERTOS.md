# Parche 1322: un MessagePort cruza de verdad a otro hilo o a otro marco

<!-- SOMA_1322_PUERTOS -->

Va encima del 1321. El plan está en [NAVEGADOR_JAVASCRIPT.md](NAVEGADOR_JAVASCRIPT.md).

Una página puede pasar un extremo de un `MessageChannel` a un *worker* o a un marco, y hablar con él por ahí. Lo hacen vscode.dev (su programa de extensiones), Comlink, Partytown y los marcos de pago y de vídeo. Hasta ahora, a un *worker* le llegaba un puerto sin nadie al otro lado, y a un marco no le llegaba ninguno: se esperaba para siempre.

## Qué cambia

- **Entre página y worker**, y entre dos workers a los que la página les da un extremo a cada uno: los mensajes van y vuelven, con su memoria transferida, sus propios puertos y en su orden. Lo que se mandó antes de cruzar llega detrás.
- **Entre página y marco** (y entre ventanas de la misma web): `event.ports` trae el puerto y funciona.
- **Un puerto que ya se ha dado** no se puede volver a dar: `DataCloneError`, como en Chrome.
- `close()` y `terminate()` sueltan el enlace.

## Cómo está hecho

No hay canal nuevo: los mensajes de un puerto van por la cola que ya une a los dos lados, con una marca delante (`\u0001P` si el mensaje se lleva puertos, `\u0001M` si es para un puerto). La página no puede fabricar esa marca: lo suyo va siempre en JSON. Un puerto que se va por dos enlaces se queda reenviando en la página de en medio.

## Medido

vscode.dev, abierta de verdad: 735 elementos, los mismos que Chrome (734), y su programa de extensiones ya contesta: salen avisos suyos que antes no llegaban.

## Pruebas

`tests/web/1322/hilos.html` y `marco.html`, con lo que da Chrome.

## Lo que queda

- Dentro de la misma página, el puerto que llega es el mismo objeto que se dio, no uno nuevo.
- `BroadcastChannel` no pasa puertos (en Chrome tampoco).

## Archivos protegidos

Ninguno.
