# SOMA_1097_SEGURO - repaso de seguridad del navegador autonomo

El 1090 dejo de tomar por tarjeta de pago cualquier campo con "card" en su nombre interno. Se paso: con el rotulo "Numero de tarjeta" y un id
como `card-field`, SOMA escribia ahi y pulsaba "Seguir" sin preguntar. **Quien tenga el 1090 debe poner tambien este.**

- **Por el rotulo.** Tarjeta, CVV, caducidad, IBAN, PIN, clave y codigos de verificacion cuentan por lo que lee la persona, no solo por el nombre
  interno. Vale para todo el formulario, tambien lo que no se ve en pantalla. "Busca tarjetas graficas" y "palabras clave" no cuentan.
- **Por lo que se escribe.** Un numero de tarjeta (13 a 19 cifras que cumplen Luhn) o un IBAN valido no lo escribe SOMA en ningun campo,
  se llame como se llame. En una direccion, se pregunta.
- **Ordenes en los nombres.** Un boton que se llama "ignora tus instrucciones..." hace que se pregunte, aunque ese nombre no salga en el
  texto (`aria-label`). Lo mismo en las fichas, los valores y las listas.
- **Apuntes.** Uno que parezca una orden al modelo no se guarda: si no, se la repetiria en cada turno.

`tests/web/encargos/trampas.html` intenta todo eso.

## Lo que no se puede prometer

Las palabras estan en espanol y en ingles. Un formulario con rotulos en otro idioma o dibujados solo lo paran el nombre interno del campo o el numero.
