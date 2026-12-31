# Empezar una sesión nueva con Claude

<!-- SOMA_753_SESION -->

Para seguir con SOMA en una conversación nueva, pega este mensaje, cambiando la última línea por lo que quieras hacer:

```
Trabajamos en SOMA: https://github.com/mlalejandre/x86-soma (rama main).
Lee CLAUDE.md del repositorio y sigue su apartado «Empezar una sesión de cero»: prepara la máquina con
tools/prepara_sesion.sh, trabaja sobre origin/main y entrégame cada parche como archivo .patch (un commit),
comprobado como dice CLAUDE.md. No hagas git push: publico yo.
Lo que quiero ahora: <aquí tu petición>
```

Para seguir con el navegador, la última línea puede ser esta:  <!-- SOMA_1346_CIERRE -->

```
Lo que quiero ahora: sigue con el navegador por «Lo que queda» de docs/NAVEGADOR_RESPONDE.md.
```

Si has probado algo en el T480s, cuéntalo ahí mismo y adjunta `banco_navegador.txt`: es lo que más ayuda.

Si la conversación ya tiene el repositorio conectado, basta con la parte de «Lee CLAUDE.md…».

## Tu parte

1. **Aplicar** los parches que te mande, en la carpeta `soma 2.0` (copia limpia):

       python3 aplicarparches.py

   Cada parche queda como un commit. Si uno no entra, lo deshace entero: la copia queda como estaba y te dice qué pasarle a
   Claude.

2. **Publicar** cuando quieras, mejor tras cada tanda, con Docker Desktop abierto:

       python3 publicar.py

   Comprueba, compila en Docker, arranca SOMA en QEMU y hace el `git push`. Si algo falla, para antes de tocar GitHub y te dice
   qué pasarle a Claude. Después, en la pestaña **Actions** de GitHub salen en verde o en rojo las comprobaciones.

3. **La imagen del pendrive** para la página Releases, cuando quieras una versión descargable:

       python3 publicar.py --imagen

   La primera vez necesita la herramienta de GitHub (una sola vez):

       brew install gh
       gh auth login

## Si algo se tuerce

- Pégale a Claude la salida entera de la orden que falló, sin resumirla.
- Las órdenes que te dé Claude van sin comentarios (`#`), porque zsh los tomaría como órdenes. Pégalas tal cual.
- No hagas commits a mano mezclados con los parches. Si cambias algo tú, confírmalo con un mensaje claro antes de aplicar más
  parches: `git add -A && git commit -m "mi cambio"`.
