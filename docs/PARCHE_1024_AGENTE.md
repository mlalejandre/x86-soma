# Parche 1024: sOMA ya sabe manejar una web a partir de una orden, por ahora en el banco de pruebas

<!-- SOMA_1024_AGENTE -->

El segundo paso de `docs/NAVEGADOR_MODOS.md`: la parte que piensa, separada de la ventana para poder probarla en Linux.

## Lo que hace

- `na_lee_vista`: lee la lista del motor (1023) sin fiarse de ella.
- `na_peticion`: escribe la petición al modelo. El texto de la página va entre marcas que la página no puede cerrar.
- `na_lee_accion` y `na_valida`: entienden la respuesta. Lo que no vale vuelve al modelo con el motivo exacto.
- `na_riesgo`: libre, normal, crítico o de la persona.
- `na_haz`: mueve, pulsa y escribe con las manos que le den (la ventana o el banco).

## Detalles del riesgo

- El botón de un formulario con contraseña, pago o datos personales es crítico aunque se llame «Continuar».
- Intro cuenta como pulsar lo que tiene el foco o, en un campo, el botón de **su** formulario.
- Un titular largo con «pagar» dentro es una noticia y no pregunta; un enlace a `/logout` sí.
- Una dirección escrita por el modelo solo va sin preguntar al mismo sitio, a uno nombrado en el encargo o a un buscador. Una dirección inventada podría sacar datos de la página.
- Tras pulsar un campo se mira dónde ha quedado el foco: si la página lo ha llevado a una contraseña, no se escribe nada.
- Justo antes de actuar se vuelve a pedir la lista y a calcular el riesgo.

## El texto de la página

`W3C_TEXTO` admite un tramo (`y0`, `y1`). El modelo recibe lo que se ve y las dos pantallas siguientes: antes recibía siempre el principio y bajar no le enseñaba nada nuevo.

## Un fallo encontrado con esto

`reset_doc` no olvidaba `fdrag` (el campo pulsado) ni `pide_archivo`: tras enviar un formulario con Intro seguían apuntando al documento anterior y `wd_recicla` los leía. Lo encontró ASan con la tienda de prueba.

## Pruebas

- `tests/test_nav_agente_1024.c`: 161 comprobaciones y 40.000 entradas al azar, con ASan y UBSan.
- `tests/web/agente_1024.html`, con un guion en lugar del modelo: los dos modos, de principio a fin.
- A mano: «cuántos linces había en el último censo» en es.wikipedia.org, cuatro turnos.

## Qué falta

- La ventana, el permiso en pantalla y el segundo puntero (1025 y 1026).
- Probarlo con Seppia: hasta ahora ha contestado Claude o un guion.
- En la tabla de linces de Wikipedia, el texto que recibe el modelo no trae los números de las barras, y la tabla se pinta encima de una foto.
