# SOMA_1123_MEMORIA - una web grande ya no deja de contestar a los clics

Encargo de prueba del navegador autónomo: «busca el hotel más barato en Sevilla para dos personas del 15 al 17 de enero». Llegaba bien hasta la lista de hoteles de trivago.es y ahí, a veces, la página dejaba de contestar: se
pulsaba «Ordena por» y no pasaba nada, ni al navegador ni a la persona.

## Que era

La página es una aplicación grande: 480 MB de objetos en SOMA. Mientras cambia la pantalla tiene un rato la vieja y la nueva a la vez, y llegaba al tope de memoria del JavaScript (1 GB en un equipo de 8). SOMA paraba el guion sin
haber recogido antes lo que ya no era de nadie: 500 MB de los 1000 estaban para tirar. Y a una página así, parada a la mitad, no le vuelve a funcionar nada.

## Que cambia

- **Antes de decir que no hay memoria se recoge**, y lo que cuenta para el tope es lo que está en uso, no los trozos con huecos.
- **Lo analizado de una función que no se usa se suelta.** Una web ejecuta una sola vez la mitad de lo que trae (la preparación de cada módulo), y SOMA guardaba su análisis para siempre. Ahora, si una función no se ha llamado en
  dos recogidas (al menos tres segundos), se suelta, y si se la vuelve a llamar se analiza otra vez: lo que hace Chrome con su código. twitch.tv pasa de 236 MB a 177.
- `width: stretch` y `-webkit-fill-available` (la cabecera de rumbo.es no llegaba al borde) y las columnas `fit-content(100%)` (los títulos de airbnb.es, partidos en dos líneas).

## Con que cuidado

Lo que se está ejecutando no se pierde: cada llamada en marcha tiene en la pila las sentencias por las que va, y la pila cuenta como dueña (el recolector la mira entera). La llamada coge al empezar el cuerpo, las variables y los
nombres, y no los vuelve a mirar en la función. No se sueltan las que llevan `eval` ni las que llevan una plantilla con etiqueta: la lista de textos de una plantilla tiene que ser siempre la misma (lit la usa de clave).

## Pruebas

Bloque 1123 de `tests/test_motor_web_959.py`: `suelta.html` (recursivas, clases con privados, generadores, async, plantillas con etiqueta, `arguments`, cierres, errores) normal y con `HL_SUELTA=1 HL_GC_STRESS=400` y `3000`, que lo
suelta todo en cada recogida, también lo que está a medias; `str.html` y `gri.html`, comparadas con Chrome. Además, el archivo de pruebas entero (375) con `HL_SUELTA=1 HL_GC_STRESS=30000`: 375 bien.

## Lo que falta

Un objeto de SOMA ocupa 112 octetos más sus propiedades; el de Chrome, 12. Es lo siguiente si hace falta más memoria.
