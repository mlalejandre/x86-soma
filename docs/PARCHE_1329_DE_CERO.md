# Parche 1329: la navegación asistida y autónoma puede empezar de cero, y se le puede pedir a SOMA con una frase

<!-- SOMA_1329_DE_CERO -->

Va encima del 1328. El plan está en [NAVEGADOR_JAVASCRIPT.md](NAVEGADOR_JAVASCRIPT.md).

## Empezar de cero

SOMA no recuerda un encargo cuando empieza el siguiente, pero **arrancaba en la página donde había acabado el anterior y con todas las pestañas a la vista**, así que seguía por ahí. Ahora:

- En el panel hay un botón, **«Empezar de cero»**. Borra lo hablado, abre una pestaña limpia y, de las que ya había, el modelo no ve ni la lista ni puede volver a ellas. Si SOMA estaba con algo, primero se para. En modo manual borra la conversación y deja la página, porque ahí se pregunta sobre ella.
- También escribiéndolo: «empieza de cero», «reinicia el contexto», «empieza de cero y busca un hotel en Oviedo», o con `navegador haz de cero`.
- **No se cierra nada**: lo que encontró sigue en sus pestañas para la persona. Solo si ya no caben más, se cierra la más vieja de las que abrió SOMA en un encargo anterior; las de la persona no se tocan.
- Si se escribe otro encargo en el panel sin pulsar el botón, sigue donde estaba, como hasta ahora, pero se le dice al modelo que lo abierto es de un encargo ya acabado y que no siga por ahí si el nuevo no habla de eso.

## Pedírselo a SOMA con una frase

«Quiero que uses el navegador web para buscar un hotel en Oviedo» no iba al navegador: se reconocía «usa el navegador», pero no «uses», «utilices» ni «abras», y si la frase hablaba de un archivo, tampoco. Ahora:

- Esas frases son un encargo del navegador en modo autónomo, se digan en el panel de SOMA, en el orbe, en la Terminal o en la consola.
- **Es lo mismo que escribirlo en el panel del navegador**: se quita «quiero que uses el navegador web para» y llega «buscar un hotel en Oviedo».
- Un encargo de fuera empieza siempre de cero, salvo que hable de lo que hay abierto («en esta página…», «sigue con…»).
- «¿Cómo se usa el navegador para…?» y «escribe un programa que use el navegador» siguen sin ser encargos.

Lo que no cambia: ninguna frase puede dar un permiso. Lo crítico lo aprueba la persona con el ratón.

## Pruebas

`navegador modos` (en el sistema, con un modelo de mentira): 27 de 27, seis nuevas. `test_nav_agente_1024` y `test_navega_1027`, con las frases de arriba. Con un modelo de verdad no se ha probado en esta sesión: no hay ninguno al alcance.

## Archivos protegidos

`src/agent/shell.c`: dos llamadas (una frase escrita en la consola pasa por `soma_frase`, que la lleva al navegador si lo pide) y la ayuda de `navegador`. El autor dio permiso el 30 de diciembre de 2026.
