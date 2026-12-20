# Parche 928: la rueda y el dedo, en el mismo sentido en todas las aplicaciones (SOMA_928_RUEDA_UNICA)

Petición: «en Noticias y Wikipedia el scroll vertical va al revés que en el navegador; hay que unificarlo igual que el
navegador, sobre todo para la pantalla táctil».

## Por qué pasaba

El ratón (`mouse.c`) da la rueda en positivo hacia arriba. El navegador hace lo de siempre: rueda arriba → hacia el principio de
la página (`s_scroll - wheel`). Varias aplicaciones sumaban en lugar de restar, así que en ellas la rueda hacia arriba bajaba. El
deslizar con el dedo (910) llega a cada aplicación como pasos de rueda, así que en esas aplicaciones el dedo también iba al revés.

## Lo que se ha cambiado (ahora todas como el navegador)

| Aplicación | Qué se movía al revés |
|---|---|
| Noticias | la lista y los resultados |
| Wikipedia | el artículo |
| Agentes | la lista |
| Programar | el editor de código, el explorador de proyectos, los proyectos, el registro y el campo de la IA |
| Red | la lista de dispositivos |
| Presentaciones | la tira de diapositivas; y la rueda sobre la diapositiva: abajo, la siguiente |
| Memoria | el campo de edición |
| Monitor del sistema | procesos y equipo |
| PDF (y los PDF dentro del navegador) | la página, el paso de página al llegar al final y la lista lateral |
| Maquetador | la vista |
| Montaje | la biblioteca |
| Ajustes | la página y las listas desplegables |

Se quedan como estaban, porque ya iban bien: la Calculadora (su historial cuenta desde abajo), la terminal SSH (líneas hacia atrás
desde el final), el registro del Monitor, y lo horizontal (la línea de tiempo de Montaje y la tira de miniaturas de Imágenes).

## Prueba

`test_rueda_928` recorre `src/apps` y `src/ui` buscando cualquier desplazamiento que suba con la rueda positiva; solo deja pasar
los de arriba, cada uno con su razón, y comprueba que el navegador (la referencia) sigue igual. Sin el arreglo da 21 fallos.
