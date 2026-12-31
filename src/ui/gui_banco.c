/* SOMA_1601_BANCO: lo que el banco del escritorio (src/core/banco_esc.c, orden `escritorio banco`) necesita saber y mover del escritorio.
 * Lo incluye gui.c. Solo lee el estado de las ventanas (desde el hilo del banco, entre cesiones: el planificador es cooperativo) y mueve el
 * puntero por el camino de siempre, como un raton USB. */
int gui_banco_listo(void) { return gui_desktop_live ? 1 : 0; }
int gui_banco_abiertas(void) { return her_num_windows; }
/* SOMA_1608_INFORMES: las abiertas o apartadas que no son la Terminal: en el portatil la orden se escribe en ella, y no tiene nada sin guardar */
int gui_banco_ajenas(void)
{
    int n = 0;
    for (int i = 0; i < her_num_windows; ++i) n += her_windows[i].app != APP_TERMINAL_SHELL;
    for (int i = 0; i < her_min_count; ++i) n += her_minimized[i].app != APP_TERMINAL_SHELL;
    return n;
}
/* la ventana de delante: r = x, y, ancho, alto, maximizada. Devuelve 0 si no hay ninguna */
int gui_banco_frente(int32_t r[5])
{
    if (her_num_windows <= 0) return 0;
    const struct her_win_node *w = &her_windows[her_num_windows - 1];
    r[0] = (int32_t)w->x; r[1] = (int32_t)w->y; r[2] = (int32_t)w->w; r[3] = (int32_t)w->h; r[4] = w->max ? 1 : 0;
    return 1;
}
/* lleva el puntero a (x, y) con el boton izquierdo pulsado o suelto y gira la rueda */
void gui_banco_raton(int32_t x, int32_t y, int boton, int rueda)
{
    int32_t ax, ay; mouse_sombra(&ax, &ay);                 /* SOMA_1613: desde donde QUEDARA el puntero con lo que el escritorio aun no ha leido: si da una vuelta larga, no se pasa de largo */
    int32_t dx = x - ax, dy = y - ay;
    mouse_inject_puntos(dx, -dy, boton ? 1u : 0u, rueda);   /* SOMA_1611: puntos de pantalla, sin la velocidad de Ajustes */
}
int gui_banco_titulo_alto(void) { return HER_TITLE_H; }
