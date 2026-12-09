# Parche 678 — El día a día con SOMA desde la Terminal

<!-- SOMA_678_DIARIO -->

Ronda de pruebas pidiéndole cosas a SOMA con frases, como se haría cada día. Ya iban bien sin el modelo: «muéstrame los archivos
de Documentos», «busca el archivo que habla de la paella», «renombra carta_banco.txt a carta_al_banco.txt», «comprime la carpeta
Proyectos», «qué hora es», «borra el archivo aviso.log de Descargas» (a la Papelera) y `deshaz`. Arreglado:

| Escribió | Antes | Ahora |
|---|---|---|
| «lee la receta de la paella» | se lo pasaba al modelo | la busca en Mi unidad y la enseña (sin modelo) |
| «resume el acta de la reunión» | al modelo, sin el archivo | encuentra acta_reunion.txt y se lo pasa al modelo con su contenido |
| «reinicia el ordenador» → «Voy a reiniciar. ¿Lo hago?» → `n` | «No existe la orden n» (la respuesta no llegaba a SOMA) | `¿Lo hago? (s/n) n` → «Vale, lo dejo.» |
| «vacía la papelera» | al modelo | `Vas a hacer: papelera vacia (vacía la Papelera: no se podrá recuperar)` y pregunta |

- `ar_accion_archivo`: «lee/léeme X» y «resume/explica/traduce X» sin extensión ni la palabra «archivo»: se prueba con X
  (formato `suave`); si no hay ningún archivo así, `orquesta_archivo` lo deja al camino de siempre. La pantalla, el correo,
  la web o las noticias no se toman por archivos.
- El LCM (257) ya preguntaba antes de reiniciar o borrar, pero solo se le podía contestar desde el orbe. Ahora la Terminal
  pone `¿Lo hago? (s/n)` y le pasa la respuesta (`lcm_hay_pendiente`); otra orden cualquiera lo cancela. Lo que el LCM ya ha
  confirmado no se vuelve a preguntar (671).
- Lo dicho con palabras que se traduce a algo sin vuelta atrás (`tc_sinonimo` + `tc_peligrosa`) pregunta antes; las órdenes
  escritas tal cual siguen sin preguntar, como en cualquier terminal.

Pruebas: `tests/test_arch_lista_646.c` y `tests/test_terminal_677.c`.
