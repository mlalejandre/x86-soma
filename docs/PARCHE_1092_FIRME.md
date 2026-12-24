# SOMA_1092_FIRME - respuestas raras, webs que no dejan pasar y vueltas en circulo

- **Como contesta un modelo.** Se entienden "CLIC en el boton [3]", `ESCRIBE "Madrid" en 4`, JSON en un renglon, lo que va tras `</think>`,
  "VOLVER", "BAJAR" y direcciones sin `https://`. "ESCRIBE 4 = Madrid" ya no escribe el igual.
- **`BUSCA palabras`**: va al buscador sin que el modelo escriba la direccion.
- **Comprobaciones de que hay una persona.** SOMA no las contesta: el motor no ofrece lo que hay dentro de esos marcos (reCAPTCHA,
  hCaptcha, Cloudflare y otros) y al modelo se le dice que use otra web o que la persona lo resuelva. Lo mismo si la web dice que no deja pasar.
  Un articulo largo que hable de ello no cuenta.
- **Vueltas.** La misma accion viendo lo mismo: a la tercera no se hace y se le dice; a la quinta se pregunta a la persona. Esperar no cuenta.
- **El modelo no contesta.** Se intenta dos veces mas (a los 2 y a los 6 s) antes de dejar el encargo.
