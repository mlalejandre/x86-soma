# Parche 486 · Navegar sin sustos

Lo que encontró una persona navegando por primera vez con SOMA.

## Qué arregla

| Lo que pasaba | Con este parche |
|---|---|
| **Pulsar Esc en el navegador (o con el escritorio vacío) cerraba el escritorio entero** y dejaba la pantalla en el modo texto (`soma>`). Quien no conoce SOMA no sabe volver. | Con Horizonte, **Esc nunca saca del escritorio**. En el navegador, Esc suelta la barra de direcciones, cierra la búsqueda o el menú. Sin Horizonte (el escritorio de siempre) se conserva el comportamiento de antes. |
| La página de inicio era la demostración del motor («SOMA OS - Motor Visual HTML & CSS · Renderizado gráfico bare-metal en Ring 0»). | Una página de inicio para personas: un buscador (DuckDuckGo), accesos a Wikipedia, el Diccionario de la RAE, El tiempo (AEMET) y DuckDuckGo, y los atajos útiles. Se genera sola (`/sys/inicio_web.html`) y el botón de inicio lleva a ella. |
| **Alt+Izquierda** no volvía atrás (y Alt+Derecha no iba adelante), como en cualquier navegador. | Funcionan las dos (sin interferir con mantener Alt para dictar: Alt acompañado de otra tecla no dicta). |
| Menú del clic derecho y avisos sin tildes («Copiar direccion», «Atras», «El portapapeles esta vacio») y un aviso que solo decía «aún no está disponible» al copiar. | Con tildes. Al pulsar Ctrl+C en una página, el aviso explica qué se puede copiar (la dirección de un enlace o de una imagen, con el clic derecho). |

Comprobado de paso: un clic en la barra de direcciones ya selecciona toda la dirección (lo que se escribe la sustituye). Lo que se
vio en la primera sesión era el teclado de la prueba (distribución de EE. UU. sobre un SOMA en español), no el navegador.

## Lo que no cambia (y por qué)

Las páginas de error («No se pudo cargar la pagina», «...inicia antes tools/web_gateway.py») las escribe `src/apps/web_page.c`,
que es un **archivo protegido** del proyecto: queda anotado para que lo cambie el propietario (tildes y un texto sin jerga de
desarrollo, por ejemplo «No se ha podido abrir la página. Comprueba la dirección y que hay conexión a Internet.»).

## Pruebas

| Prueba | Resultado |
|---|---|
| QEMU 1920×1080 (arranque con el pendrive): «internet» en el panel abre el navegador con la página de inicio nueva; Ctrl+L y una dirección cargan la página; Alt+Izquierda vuelve a la de inicio | PASS |
| QEMU: Esc dos veces en el navegador y dos veces con el escritorio vacío: el escritorio sigue en pantalla | PASS |
| `make hz-check` | PASS |
| `make WERROR=1` y `make ARCH=aarch64 WERROR=1` | sin avisos |

## Cómo se quita

`python3 parche_486_hz_web.py --revertir` y `make`.
