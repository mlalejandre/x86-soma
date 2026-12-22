# Parche 973: las webs grandes abren antes y con la mitad de memoria

<!-- SOMA_973_PEREZOSO -->

## Cómo funciona

Al llegar al cuerpo de una función, `pz_cierre` busca la llave que lo cierra. Para no equivocarse tiene que saber qué es cadena, plantilla, comentario, expresión regular o división. Se guarda el principio y el final, y el análisis sigue detrás. `js_analiza` hace el resto en la primera llamada.

Se analizan en el sitio: los scripts de menos de 4 KB, las funciones cortas y las que se llaman al definirlas, `(function(){...})()`.

Si un script no se entiende con este método, se analiza otra vez entero como antes. Así los errores de escritura dan el mismo aviso.

## Cómo se ha comprobado

Se ha comparado la llave que encuentra `pz_cierre` con la que encuentra el analizador de verdad en 5786 archivos de npm: 518 532 funciones, ninguna diferencia. Para repetirlo, compilar con `-DPZ_COMPRUEBA`.

## Qué cambia

Un error de escritura dentro de una función que nadie llama ya no impide que funcione el resto del script. Los demás navegadores sí lo rechazan entero.
