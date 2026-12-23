# Parche 1025: el navegador con tres modos: manual, asistido y autónomo, y un segundo puntero para SOMA

<!-- SOMA_1025_MODOS -->

El último paso de `docs/NAVEGADOR_MODOS.md`: lo del 1024, en la ventana.

## Cómo se usa

1. Ctrl+Mayús+A abre el panel. Se elige el modo y se escribe el encargo.
2. La tarjeta de abajo dice qué está haciendo o qué quiere hacer. Los botones son Permitir, No y Parar; en una pausa, Seguir y Parar.
3. Si el modelo pregunta algo, se contesta en la línea de escribir.
4. El panel guarda lo que ha ido haciendo.

## Cómo funciona

- **Un hilo propio** (`navegador_agente`) espera a la página, pregunta al modelo y espera a la persona. Ni el escritorio ni la página esperan al modelo.
- **El trabajador del navegador** es el único que habla con el motor, una orden cada vez.
- **El puntero de SOMA** se dibuja encima de la página, recortado a ella. Sus clics van al motor: el ratón del sistema no se entera.
- **Mientras SOMA maneja**, el movimiento de tu ratón no le llega a la página: si no, los dos punteros se pelearían por lo que se resalta.
- **Lo que hace la persona** pasa todo por `q_push`. Pulsar, escribir, ir a otra dirección o cambiar de pestaña para al agente.
- **Justo antes de pulsar** se vuelve a mirar la página: tiene que ser la misma cosa y no tener más riesgo que cuando se aprobó.
- **Como mucho 60 pasos** por encargo.

## Pruebas

- `navegador modos` en QEMU: 15 comprobaciones con un guion en lugar del modelo.
- `tests/test_modos_1025.py`: lo que no se puede perder (los permisos solo con el ratón, volver a mirar antes de pulsar...).
- A mano en QEMU con `tools/banco_web/modelo_a_mano.py`.

## Qué falta

- Usarlo con Seppia. El modelo tarda lo que tarde en cada paso: un encargo de diez pasos son diez respuestas.
- El modelo recibe el texto de las páginas que visita. Con un modelo de fuera (OpenAI, Claude, Gemini) eso sale del equipo, igual que ya pasaba con «Preguntar a SOMA».
