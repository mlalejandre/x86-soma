# SOMA_1090_NAVEGA - pedirle vuelos, ofertas y reservas al modo autonomo

Se han hecho encargos corrientes (vuelos, tres ofertas de un juego, un hotel, una mesa) con el motor de SOMA y el nucleo del agente, sobre
webs locales hechas con lo que llevan las de verdad: propuestas al escribir, calendario propio, listas con su desplazamiento, precios con
los centimos en pequeno, enlaces con seguimiento, avisos y marcos. El de vuelos y varios pasos de los otros, tambien dentro de SOMA en
QEMU. Contestaba un guion, no un modelo.

## Lo que fallaba

| Encargo | Fallo | Ahora |
|---|---|---|
| Vuelos | `origin-card-input` se tomaba por la tarjeta de pagar: SOMA no escribia el origen | "card" cuenta como pago solo si va sola o con algo que lo diga |
| Vuelos | los dias del calendario (`role=gridcell`) no salian | salen, con su mes y el elegido marcado |
| Vuelos | BAJA no movia la lista de resultados | mueve la caja de dentro si la pagina ya no da mas |
| Vuelos | campos "sin nombre" (`aria-labelledby`) y botones que son un dibujo | se leen; un dibujo se llama como su id, entre parentesis |
| Ofertas | ocho "Ver oferta" iguales | cada uno lleva `de:` y su producto; antes de pulsar se busca el del mismo producto |
| Ofertas | los enlaces llegaban cortados: no se podian abrir en otra pestana | `NUEVA n` abre el enlace n; una direccion cortada se rechaza |
| Ofertas | "20<sup>90</sup>" salia en tres renglones, y el tachado como si fuera el precio | "(antes 69,99 EUR) 20,90 EUR" |
| Ofertas | al cambiar de pagina se perdian los precios vistos | renglon `APUNTA:`; los apuntes van en cada turno |
| Buscar | Intro en Google (un `<textarea>`) pedia permiso | no, si el campo y su boton son de buscar; un comentario sigue preguntando |
| Hotel | una fecha decia "hecho" y quedaba vacia | se entiende 10/2/2027 o "10 de febrero de 2027" y se pega entera |
| Hotel | un deslizador no se podia mover | `ESCRIBE n 120` |
| Todos | de una lista larga solo las 24 primeras opciones | se busca la que diga al desplegarla (hasta 96) |
| Mesa | no se leia lo que contesta un widget en un marco | su texto va aparte, como datos de otra web |
| Todos | no sabia que dia es hoy | la fecha va en cada turno |
| Todos | repetia lo que no hacia nada | se le dice que no ha cambiado nada |

## Lo que no cambia

Pagar, enviar datos, publicar y descargar siguen preguntando, y contrasenas y tarjetas las escribe la persona. El riesgo lo sigue
calculando SOMA. `NUEVA n` tiene el mismo riesgo que pulsar ese enlace. Los apuntes y los marcos se ensenan al modelo como datos.

## Lo que queda

- Probarlo en webs de verdad y con el modelo de SOMA: aqui no se ha hecho.
- Los menus que solo se abren al pasar el raton por encima no se ven.
- Lo que solo tiene un oyente de JavaScript, sin `cursor: pointer` ni papel, no sale en la lista.
- Lo que queda fuera por la derecha con el panel abierto no se alcanza.

Banco: `build/banco/motor web -q -G "encargo"`. Ahora sigue tambien los enlaces que abren pestana.
