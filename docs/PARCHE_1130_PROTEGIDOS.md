# SOMA_1130_PROTEGIDOS - qué parches de la noche tocan archivos protegidos

Solo documentos. El autor dio permiso el 25-12 para modificar cualquier archivo, también los de `protected.txt`, y la regla es que el parche que toque uno lo diga. Los documentos del 1124 y del 1126 decían que no habían tocado ninguno, y
era falso; los del 1117, 1118, 1119, 1121 y 1122 no lo decían. Corregidos.

| Parche | Archivos de `protected.txt` |
|---|---|
| 1117 | `src/apps/web_net.c`, `src/apps/web_page.c` |
| 1118 | `src/apps/web_page.c`, `src/arch/x86_64/web_r3.c`, `src/core/web_r3_abi.h`, `src/user/websvc.c` |
| 1119 | `src/apps/web_net.c`, `src/apps/web_page.c`, `src/user/websvc.c` |
| 1121 | `src/apps/web_page.c`, `src/core/web_r3_abi.h`, `src/user/websvc.c` |
| 1122 | `src/apps/web_page.c` |
| 1124 | `src/apps/web_page.c` |
| 1126 | `src/apps/web_net.c`, `src/apps/web_page.c` |

El 1115, 1116, 1120, 1123, 1125, 1127, 1128 y 1129 no tocan ninguno. Para saberlo de un parche: `git show --name-only --format= HEAD | grep -xFf protected.txt`.
