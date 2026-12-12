# Parche 751: aplicar parches y publicar en GitHub sin dolores de cabeza

Marcador: `SOMA_751_PUBLICAR`.

## El problema

Hasta ahora los parches se aplicaban como cambios sin confirmar (`git apply`), y se iban acumulando durante días en la copia del
autor. Por el camino se mezclaban con commits hechos a mano, y al publicar había que rehacer de golpe un estado limpio encima de
lo que tenía GitHub. En el 750 eso fue un parche acumulado de 448 archivos, conflictos a medias y una copia que hubo que deshacer.

Además, cada imagen del pendrive (27 MB) entraba en git y se quedaba para siempre en el historial: el repositorio crecía 27 MB
en cada publicación.

## La solución

Cada parche entra como un **commit** en el momento de aplicarlo, y publicar es comprobar y hacer `git push`.

### `aplicarparches.py` (reescrito)

    python3 aplicarparches.py            aplica los que falten, uno por commit, y borra los .patch tratados
    python3 aplicarparches.py --simular  dice lo que haría, sin tocar nada

- **Solo empieza con la copia limpia.** Si hay cambios sin confirmar, dice cuáles y cómo apartarlos, y no toca nada.
- **Un commit por parche.** Los parches de `git format-patch` entran con `git am --3way`, con el autor y el mensaje que traen.
  Un diff suelto, como un acumulado, entra con `git apply --index` y un commit «Parches A a B (acumulado)».
- **Reconoce lo que ya tienes.** Se salta un parche si:
  - su número está en el asunto de un commit (`SOMA_NNN`, «Parche NNN» o «parches A a B»);
  - lo cubre un acumulado que esté en la carpeta;
  - ya está en el código.
- **Nunca deja nada a medias.** Si un parche no entra, se deshace entero (`git am --abort`). La copia queda exactamente como
  estaba, el `.patch` se conserva y no se sigue con los demás. Además, dice qué mensaje pasarle a Claude.

### `publicar.py` (nuevo)

    python3 publicar.py                comprueba, pasa make ci-nucleo y hace git push
    python3 publicar.py --imagen       además, la imagen del pendrive como Release de GitHub
    python3 publicar.py --simular      lo que haría, sin pruebas y sin subir nada
    python3 publicar.py --sin-pruebas  sin make ci-nucleo (si acabas de pasarlo)

Antes de tocar GitHub comprueba lo siguiente, y para si algo no cuadra:

1. que no hay un `git am`, un rebase o un merge a medias, ni parches `.patch` sin aplicar;
2. que la copia está limpia y en `main`;
3. que tu `main` solo va por delante de GitHub:
   - si GitHub tiene commits que tú no tienes, y tú no tienes nada nuevo, los trae (`git merge --ff-only`);
   - si los dos tenéis commits distintos, por ejemplo por un cambio desde la web, para y dice qué pasarle a Claude;
4. que nada de lo que se sube pasa de 50 MB ni parece una clave (`.env`, `.pem`, `id_rsa`, un `.conf` de la VPN);
5. `make ci-nucleo`, lo mismo que comprueba GitHub al arrancar SOMA en QEMU. La salida va a `build/publicar_ci.log` y, si falla,
   enseña el final.

Después hace `git push origin main` y recuerda mirar la pestaña Actions.

### La imagen del pendrive, en las Releases

`publicar.py --imagen` primero comprueba que está la herramienta `gh` de GitHub; si falta, dice cómo instalarla. Después:

1. hace la imagen con `construyeimagen.py --carpeta`;
2. la sube como Release de GitHub. La etiqueta es `imagen-AAAA-MM-DD`, la Release apunta al commit subido y lleva en las notas
   los últimos cambios.

La página Releases del repositorio siempre tiene la última imagen. Instalar `gh` en el Mac es cosa de una vez:

    brew install gh
    gh auth login

**La primera vez que se ejecuta**, si la imagen sigue en git, `publicar.py` la saca del índice en un commit propio. Los archivos
se quedan en tu carpeta `imagen/`, y `.gitignore` ya no los vuelve a meter. El `README.md`, `imagen/LEEME.md` y el `LEEME` que
escribe `construyeimagen.py` apuntan ahora a las Releases.

## El día a día

    python3 aplicarparches.py      # lo que te mande Claude: un commit por parche
    python3 publicar.py            # cuando quieras subir (mejor tras cada tanda)

Por parte de Claude, en `CLAUDE.md`:

- Antes de cada tanda, partir de `origin/main` del autor.
- Antes de entregar cada parche, pasar `make test-rapido` y `python3 tools/github_check.py`, además de `make ci-nucleo`. El 750
  dolió porque `ci-nucleo` no pasa las pruebas del anfitrión y los fallos se habían ido sumando durante 60 parches.
- Entregar cada parche con `git format-patch`, para que entre con su commit.

## Este parche, la primera vez

El `aplicarparches.py` que tienes ahora es el antiguo: aplicaría este parche sin hacer el commit. Esta vez, aplícalo a mano con
la copia limpia:

    git am parche_751_publicar.patch

A partir de aquí, ya con el nuevo:

    python3 publicar.py

Esa primera vez, además de subir el 751, saca la imagen de git.

## Pruebas

`tests/test_publicar_751.py` trabaja en repositorios de prueba en `/tmp`, sin red: un «GitHub» desnudo, la copia del autor y la de
Claude, que hace los parches con `git format-patch`. Comprueba:

- dos parches entran como dos commits, en orden y con su mensaje;
- uno ya aplicado (o el acumulado 690-750) se reconoce y no se toca;
- con cambios sin confirmar no aplica nada;
- un parche que choca se deshace entero: la copia queda igual, sin `git am` a medias, y los parches se conservan;
- un diff suelto entra como un commit «Parches A a B»;
- publicar sube tras `make ci-nucleo`; y si no hay nada nuevo, lo dice;
- no sube si:
  - hay parches sin aplicar;
  - hay cambios sin confirmar;
  - fallan las pruebas;
  - las historias se han separado;
- trae lo de GitHub si solo hay eso;
- saca la imagen de git y deja el archivo en la carpeta;
- frena un archivo de más de 50 MB y una configuración con claves;
- `--imagen` sin `gh` lo explica;
- `--simular` no sube nada.
