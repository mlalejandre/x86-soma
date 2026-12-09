# Parche 665 — Las respuestas de SOMA con formato y un aviso al terminar

<!-- SOMA_665_AVISOS -->

- **Las respuestas de SOMA en la Terminal salen con formato**, como `cat` de un Markdown (664): títulos en cian, **negrita** en
  ámbar, `código` en verde y listas con `-`. Antes se quitaban los asteriscos y quedaba todo igual.
- **Aviso al terminar**: si una orden en segundo plano (`comprimir`, `extraer`, `descargar`, `| resume`...) o una misión de
  SOMA tarda 5 segundos o más y mientras tanto se ha ido a otra ventana, al acabar sale un aviso («Terminal: ha terminado
  comprimir», «Terminal: ha fallado extraer», «Terminal: SOMA ha terminado lo que le pediste»).
- Colores del Markdown más visibles también en `cat` (la negrita en blanco apenas se distinguía).

`term_mis_texto` (`gui_agente.c`) usa `tc_md_terminal`; los avisos, en `tbg_show` y `agent_turn_finish`.
