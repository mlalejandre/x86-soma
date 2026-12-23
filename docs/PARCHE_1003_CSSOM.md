# Parche 1003: los estilos que cambian los scripts se guardan y se leen como en Chrome

<!-- SOMA_1003_CSSOM -->

## Qué falta

- Dentro de `calc()`, Chrome pone primero el porcentaje; aquí se queda en el orden en que se escribió.
- `background`, `transition` y `animation` se devuelven en el orden en que se escribieron.
- Mover un `<style>` de sitio debería vaciar las reglas que le puso un script.
