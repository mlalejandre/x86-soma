# Parche 753: todo listo para empezar una sesión de cero

Marcador: `SOMA_753_SESION`.

Para que una conversación nueva con Claude retome el proyecto sin perder nada y entregue los parches como espera el flujo de los
parches 751 y 752.

## Lo que trae

- **`docs/EMPEZAR_SESION.md`**, para el autor:
  - el mensaje para pegar al empezar una conversación;
  - su parte del trabajo: `aplicarparches.py`, `publicar.py` y `publicar.py --imagen` (la primera vez, con `gh`);
  - qué hacer si algo se tuerce.
- **`CLAUDE.md`**, para Claude:
  - **«Empezar una sesión de cero»**:
    - el repositorio, y trabajar sobre `origin/main` sin hacer nunca `git push`;
    - preparar la máquina;
    - de dónde sale el número del siguiente parche;
    - qué leer y cuándo preguntar.
  - **«Cómo son los parches»**, reescrito: el apartado hablaba de los parches antiguos en Python. Ahora dice:
    - lo que lleva cada parche: marca, documento, CHANGELOG, README, pruebas, exportador, índice, auditoría y archivos protegidos;
    - qué comprobar antes de entregarlo, según lo que toque;
    - cómo entregarlo con `git format-patch`;
    - lo que hace el autor con él.
  - El estado hasta el 753 y **«Lo siguiente»**: el Deconstructor completo, `fuzz_js` con clang, Amiga y MS-DOS aparcados.
- **`tools/prepara_sesion.sh`**: deja lista una máquina de trabajo nueva. Se puede repetir.
  - Instala QEMU de x86_64 y de ARM, grub y xorriso, el compilador cruzado de aarch64, clang con ASan y los compiladores de GitHub.
  - Comprueba que todo responde y que llega a GitHub.
  - Con `--compila`, además, compila las dos arquitecturas con `-Werror`.

En la sesión de los parches 745 a 752 faltaban QEMU de ARM y el ASan de clang: dieron fallos que no eran de SOMA.

## Comprobado

`sh tools/prepara_sesion.sh` en la máquina de esta sesión: instala lo que falta y la comprobación sale toda «bien».
`audit.py --strict`: «bien».
