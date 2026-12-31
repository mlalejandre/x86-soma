# Parche 1342: lo que paraba la página sin ser JavaScript: expresiones regulares, dibujos SVG y degradados

<!-- SOMA_1342_DETRAS -->

Va encima del 1341. La línea de trabajo está en [NAVEGADOR_RESPONDE.md](NAVEGADOR_RESPONDE.md).

Paso 3 de la línea de trabajo: que el ratón y el teclado respondan mientras la página carga. Antes de tocar nada se midió, en 98 webs grabadas, de qué está hecho cada tramo de más de 50 ms en que la página no atiende.

## Lo que se midió, y lo que cambia del plan

- El 77 % de esos tramos (por muestreo: es aproximado) es ejecutar JavaScript de la página. Una de las funciones que más pesa (el aviso de cookies de OneTrust, que llevan muchas webs) se comparó con V8 sin su compilador: 342 ns por vuelta allí, 370 aquí. **Ahí no hay un fallo que arreglar.**
- **Analizar los scripts es poco más del 3 %.** Llevarlo a otro núcleo era la idea del plan: es la parte más delicada y quitaría muy poco. Se deja para más adelante.
- Entre script y script ya se atiende a la persona cada 25 ms (parches 152 y 1302).

Lo que sí compensa es quitar los trabajos del propio motor que estaban mal planteados. Salieron tres.

## 1. Expresiones regulares que miran hacia atrás

`(?<=password=)[^&]+` busca lo que va detrás de `password=`. El motor, en **cada letra** del texto, probaba **todos los comienzos posibles** hasta el principio. Con un texto de 5.000 letras son doce millones de intentos. microsoft.com limpia así sus direcciones: dos segundos seguidos parada.

Ahora se empareja de derecha a izquierda, como dice la norma, y las letras donde no puede haber nada se saltan.

De paso se arregla un fallo antiguo: lo que capturaba un camino que luego se descartaba se quedaba puesto.

## 2. Dibujos SVG

- **Los escudos y logotipos se dibujaban a su medida, 1200x1200, para verlos a 30 puntos** (sport.es lleva 119). Ahora se lee lo que miden en su primera etiqueta, se guardan como vienen y se dibujan al tamaño al que se ven, como las fotos desde el 1325.
- **Un logotipo SVG con `object-fit: contain`, o con relleno, salía aplastado.** Ya no.

## 3. Degradados

Cada punto de un degradado hacía una división, y cuatro si era redondo. Ahora se multiplica por el inverso, y la distancia al centro se calcula cada cuatro puntos. Los colores cambian como mucho en 1 de 255.

## Medido

| | Antes | Ahora |
|---|---|---|
| microsoft.com, la tarea más larga | 2.053 ms | 313 ms |
| Limpiar una dirección de 5.150 letras con cuatro de estas expresiones | 840 ms | menos de 1 ms |
| Pintar una página llena de degradados, dos pantallas | 32 ms | 13 a 22 ms |

En las 98 webs, 4 segundos cada una, una sola vez: 140,7 s de procesador antes y 139,6 ahora. La diferencia es casi toda de microsoft.com. En europapress.es la tarea más larga sube unos 10 ms sobre 145.

## Pruebas

- **`tests/test_regex_1342.py`** (nueva): miles de expresiones al azar en los dos motores de SOMA y, si está, en Node, incluidos los grupos que capturan. 0 diferencias en 150.000. El motor de antes daba 11 distintas de cada 6.000.
- `tests/test_motor_web_959.py 1342`, con `tests/web/1342`: SVG de cinco clases en siete formas de ponerles medida, comparados con Chrome.
- ASan en las pruebas y en tres tandas de uso al azar sobre 118 webs: sin errores.

## Límites

- Un SVG sin `viewBox`, sin ancho y sin alto se escala; en Chrome no. Es raro.
- El mismo archivo SVG puesto a la vez con formas distintas se dibuja una sola vez, y en alguna sale estirado.

## Archivos protegidos

`src/apps/web_page.c` (a qué tamaño se pide un SVG). El autor dio permiso el 30 de diciembre de 2026.
