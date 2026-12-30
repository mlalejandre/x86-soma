# Parche 1325: las fotos se descodifican al tamaño al que se ven, y solo las que están cerca

<!-- SOMA_1325_FOTOS -->

Va encima del 1324. El plan está en [NAVEGADOR_JAVASCRIPT.md](NAVEGADOR_JAVASCRIPT.md).

Una foto ocupa en memoria cuatro octetos por punto, venga como venga. La portada de Filmaffinity son 185 carteles de unos 800x1200 que se ven a 156x229: se descodificaban enteros, 540 MB en total, y se encogían después. La razón es que, al llegar la foto, la página aún no sabía a qué tamaño iba a salir, porque dependía de lo que midiera.

## Qué cambia

- **Al llegar solo se lee la cabecera**, que dice lo que mide. Con eso se coloca la página. La foto se guarda como ha venido (JPEG, PNG o WebP).
- **Se descodifica cuando ya se sabe a qué tamaño se ve**, y directamente a ese tamaño, en otro núcleo como hasta ahora.
- **Solo las que están cerca**: a menos de una pantalla y media. Las demás esperan a que se baje hasta ellas.
- **Las que se sueltan por falta de memoria** conservan su hueco: la página ya no salta al volver.
- **Si una foto crece** (se abre, se agranda la ventana), se vuelve a descodificar más grande. Mientras tanto se ve la que había. Antes se quedaba borrosa.
- Lo que pide los puntos al momento (`drawImage`, WebGL, «Guardar imagen») los descodifica ahí mismo.

Está en `src/apps/web_fotos.inc`.

## Las fotos de móvil, derechas

Un móvil guarda la foto tumbada y apunta hacia dónde estaba la cámara (Exif). SOMA no lo leía y salían de lado. Ahora se giran, las ocho posibilidades, en el navegador y en todo lo que abre un JPEG: el visor, el chat, los documentos y los montajes.

## Medidas

Webs grabadas, motor compilado para Linux en la máquina de la sesión, 1900x940:

| Web | Memoria máxima | Tiempo de procesador |
|---|---|---|
| filmaffinity.com | de 434 a 263 MB | de 4,6 a 1,8 s |
| rtve.es | de 258 a 163 MB | de 1,5 a 0,9 s |
| correos.es | de 380 a 368 MB | igual |
| elcorteingles.es, xataka.com | igual | igual |

En las dos últimas la memoria no está en las fotos. Las 16 webs grabadas se ven igual, salvo diferencias pequeñas en la reducción de algunas fotos. Nada se ha medido en el T480s.

## Pruebas

`tests/web/1325/`: lo que miden, lo que ocupan, lo que se ve y lo que lee `drawImage` de quince fotos, comparado con Chrome, incluidas las ocho orientaciones y una a 3.000 puntos de distancia. ASan en cinco webs con muchas fotos, sin novedad.

`tests/test_seleccion_818.py` buscaba en `websvc.c` un texto que cambió el 1324: puesto al día aquí. **El 1324 y este se publican juntos.**

## Archivos protegidos

`src/apps/web_page.c` (carga de imágenes). El autor dio permiso el 30 de diciembre de 2026 para tocar lo que hiciera falta en la tanda del navegador.
