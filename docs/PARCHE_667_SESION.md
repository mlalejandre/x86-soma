# Parche 667 — La Terminal sigue donde la dejaste

<!-- SOMA_667_SESION -->

La carpeta en la que estabas (`cd`) se guarda en `/etc/terminal_cwd.txt`. Al abrir una Terminal, también después de
reiniciar, empieza ahí y lo dice:

```
Sigues en ~/Documentos/clase (cd vuelve a Mi unidad)
soma ~/Documentos/clase>
```

Si la carpeta ya no existe, o era Mi unidad, empieza en Mi unidad como siempre. Con el historial (651), los alias y las carpetas
visitadas (657), la Terminal recuerda lo importante entre reinicios.

`cmd_cd` guarda (`shell_listar.c`); el banner la recupera (`gui_ventanas.c`).
