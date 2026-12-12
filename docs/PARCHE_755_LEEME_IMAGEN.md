# Parche 755: después de publicar la imagen, la copia sigue limpia

Marcador: `SOMA_755_LEEME_IMAGEN`.

`construyeimagen.py --carpeta` reescribe `imagen/LEEME.md` con la fecha y el tamaño de la imagen que acaba de hacer. Tras
`python3 publicar.py --imagen` ese archivo quedaba cambiado, y el siguiente `aplicarparches.py` se negaba a empezar:

    Tu copia tiene cambios sin confirmar. Para que ningun parche quede a medias, no toco nada:
        M imagen/LEEME.md

El `LEEME.md` de git es el general, porque la imagen y sus datos están en la página Releases. Ahora `publicar.py` lo deja como
estaba después de publicar la imagen, haya salido bien o no.

Prueba nueva en `tests/test_publicar_751.py`: tras `--imagen`, `imagen/LEEME.md` es el de git y la copia está limpia. Se prueba
con un `construyeimagen.py` y un `gh` de mentira.
