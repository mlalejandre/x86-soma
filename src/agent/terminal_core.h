/* SOMA_647_TERMINAL: lo que hace comoda la Terminal, sin nucleo (prueba en el anfitrion: tests/test_terminal_647.c).
 *   - la carpeta actual (cd, pwd): rutas relativas, "~" (Mi unidad), "." y ".."
 *   - reescribir los argumentos de las ordenes de archivos con la carpeta actual
 *   - completar con Tab ordenes y rutas (con la lista de opciones si hay varias)
 *   - sugerir la orden que se quiso escribir ("lsit" -> listar, ls) */
#ifndef TERMINAL_CORE_H
#define TERMINAL_CORE_H
#include <stdint.h>
#include "arch_lista.h"

#define TC_CASA "/usuario"                          /* "~" */

/* une la carpeta actual y lo escrito (absoluto, relativo, ~, ., ..) en una ruta absoluta limpia. 0 = bien */
int tc_ruta(const char *cwd, const char *arg, char *out, uint32_t cap);
/* "/usuario/Documentos" -> "~/Documentos" (para el indicador) */
void tc_ruta_corta(const char *ruta, char *out, uint32_t cap);
/* la linea con las rutas relativas de las ordenes de archivos ya completas con la carpeta actual. 1 = cambiada, 0 = igual
 * (no se toca si lleva ; | > && o no es una orden de archivos) */
int tc_reescribe(const char *cwd, const char *linea, char *out, uint32_t cap);

/* distancia de edicion (con transposiciones), cortada en max+1 */
int tc_distancia(const char *a, const char *b, int max);
/* las ordenes mas parecidas (distancia <= 2, o la palabra es su comienzo): hasta max nombres en out, las mejores primero */
int tc_sugiere(const char *palabra, const char *const *nombres, int n, const char **out, int max);

/* 1 si la palabra es claramente una errata de una orden (en *mejor): "agneda" -> agenda, "lsit" -> listar */
int tc_errata_clara(const char *palabra, const char *const *nombres, int n, const char **mejor);
/* Tab. `ordenes`: los nombres de las ordenes; lee: para las carpetas (puede ser 0). Escribe en `nueva` la linea completada y, si
 * hay varias opciones, en `lista` las opciones separadas por dos espacios. 0 = nada que hacer, 1 = completada, 2 = varias */
int tc_completa(const char *linea, const char *cwd, const char *const *ordenes, int n_ordenes, al_lee_fn lee, void *ctx,
                struct al_ent *ents, int max_ents, char *nueva, uint32_t ncap, char *lista, uint32_t lcap);
/* SOMA_649_TERMINAL_VIVA: la linea de estado mientras algo trabaja. fase != 0: una mision de SOMA (fase de gui_fase, orden
 * en curso); fase == 0: una orden lenta (orden = la orden). Escribe " SOMA: buscando - 12 s   (Ctrl+C para parar)". */
void tc_estado(const char *fase, const char *orden, uint32_t segundos, char *out, uint32_t cap);
/* SOMA_651_HISTORIAL: el historial de la Terminal (filas de 256, de la mas antigua a la mas reciente) */
#define TC_HIST_ANCHO 256
/* lo que le falta a `linea` para ser la orden mas reciente que empieza igual (estilo fish); 0 si no hay o la linea esta vacia */
const char *tc_hist_cola(const char (*h)[TC_HIST_ANCHO], int n, const char *linea);
/* la orden mas reciente, antes de `desde` (n para empezar), que contiene `texto` (sin distinguir mayusculas); -1 si ninguna */
int tc_hist_busca(const char (*h)[TC_HIST_ANCHO], int n, const char *texto, int desde);
/* 1 si la orden lleva una clave y no debe guardarse en el disco (wifi conectar, wpa psk, llm-config clave...) */
int tc_hist_secreta(const char *linea);
/* el historial como texto (una orden por linea, sin las secretas); devuelve los bytes escritos */
uint32_t tc_hist_texto(const char (*h)[TC_HIST_ANCHO], int n, char *out, uint32_t cap);
/* carga el texto en h (se queda con las `max` ultimas, sin repetir seguidas ni secretas); devuelve cuantas */
int tc_hist_carga(const char *texto, char (*h)[TC_HIST_ANCHO], int max);
/* SOMA_654_COLOR: la linea coloreada mientras se escribe. tipo(palabra): 1 = es una orden, 2 = empieza como alguna, 0 = no.
 * Orden conocida en verde; desconocida en rojo (si ya no puede ser el principio de una); frase para SOMA (primera palabra
 * desconocida y 3 o mas palabras) en cian; opciones (-x) en cian; "texto entre comillas" en amarillo. Las columnas visibles
 * no cambian (solo se anaden codigos de color). Si no cabe en cap, copia la linea tal cual. Devuelve los bytes escritos. */
uint32_t tc_colorea(const char *cmd, uint32_t len, int (*tipo)(const char *palabra), char *out, uint32_t cap);
/* SOMA_654_COLOR: la pista del uso de una orden, sin el nombre: de "listar [carpeta] [patron]" o de una ayuda tipo
 * "Papelera de Mi unidad: papelera [lista] | mueve <ruta>", lo que va detras del nombre. 0 si no hay. */
const char *tc_pista_uso(const char *nombre, const char *uso, const char *ayuda);
/* SOMA_655_ERRORES: corrige los nombres de archivo mal escritos de una orden con los de la carpeta ("cat recta.txt" ->
 * "cat receta.txt"): cada argumento (no opciones, sin '/') que no esta en `nombres` se cambia por el mas parecido (sin mayusculas,
 * o distancia <= 2). Devuelve cuantos ha cambiado (0: out = la orden tal cual). */
int tc_corrige_args(const char *orden, const char *const *nombres, int n, char *out, uint32_t cap);
/* SOMA_656_TUBERIA: "orden | frase" (resume, traduce al ingles, que errores hay...): si lo de detras de la ULTIMA '|' (fuera de
 * comillas) no empieza por una orden, es una peticion en lenguaje natural sobre la salida. Devuelve donde empieza esa peticion,
 * o -1. es_orden(palabra): 1 si es una orden. */
int tc_tuberia_ia(const char *linea, int (*es_orden)(const char *palabra));
/* SOMA_657_ALIAS: alias guardados como texto, una linea "nombre<TAB>expansion" por alias.
 * tc_alias_def: lee "docs = cd ~/Documentos" (o "docs cd ~/Documentos"; comillas fuera). 1 si es valido.
 * tc_alias_pon: la tabla con ese alias puesto (o quitado, exp = 0). Devuelve los bytes.
 * tc_alias_busca: la expansion de un nombre, o 0.
 * tc_alias_expande: si la primera palabra de la linea es un alias, out = expansion + el resto. 1 si ha expandido. */
int tc_alias_def(const char *args, char *nom, uint32_t ncap, char *exp, uint32_t ecap);
uint32_t tc_alias_pon(const char *tabla, const char *nom, const char *exp, char *out, uint32_t cap);
const char *tc_alias_busca(const char *tabla, const char *nom, char *exp, uint32_t ecap);
int tc_alias_expande(const char *tabla, const char *linea, char *out, uint32_t cap);
/* SOMA_657_ALIAS: las carpetas visitadas, lineas "veces<TAB>ruta". tc_frec_suma anota una visita (hasta 100 carpetas: si sobran,
 * fuera la menos visitada). tc_frec_elige: la carpeta mas visitada cuyo nombre contiene q (sin mayusculas); 1 si hay. */
uint32_t tc_frec_suma(const char *tabla, const char *ruta, char *out, uint32_t cap);
int tc_frec_elige(const char *tabla, const char *q, char *out, uint32_t cap);
/* SOMA_658_MENU: la opcion elegida en el menu de Tab sustituye a la palabra que se estaba escribiendo (en una ruta, solo lo que va
 * tras la ultima '/'). Detras, un espacio; si es una carpeta ("clase/"), nada, para seguir escribiendo dentro. */
uint32_t tc_menu_aplica(const char *linea, const char *opcion, char *out, uint32_t cap);
/* SOMA_658_MENU: parte la lista de tc_completa ("a  b  c/") en opciones; devuelve cuantas (hasta max, cada una < ancho) */
int tc_menu_opciones(const char *lista, char (*out)[64], int max);
/* SOMA_659_PROGRESO: la barra de una orden larga: "[########--------]  45 %  3,2 de 7,1 MB  quedan 4 s" (ASCII). total 0:
 * sin barra, solo lo hecho. Lo que queda se estima a partir de los 2 s. Devuelve los bytes. */
uint32_t tc_barra(uint64_t hecho, uint64_t total, uint32_t segundos, char *out, uint32_t cap);
/* SOMA_663_SIGUIENTE: la orden que suele venir despues (sin modelo): tras "extraer" (Hecho: /usuario/x) -> "cd ~/x"; tras "cd" ->
 * "ls"; tras "mkdir X" -> "cd X"; tras "write a.txt ..." -> "cat a.txt"; tras "descargar url f" -> "ls". 1 si hay. cwd para acortar. */
int tc_siguiente(const char *orden, const char *salida, char *out, uint32_t cap);
/* SOMA_664_VISTA: salidas mas legibles en la Terminal (las de los agentes y las tuberias no cambian).
 * tc_csv_tabla: un CSV (',' o ';' o tabulador) como tabla alineada, la primera fila en negrita y una raya debajo; cada columna
 * hasta 24 caracteres (con "..."). Devuelve los bytes, o 0 si no parece un CSV (entonces se ensena tal cual).
 * tc_md_terminal: Markdown con color: titulos (#) en negrita y color, **negrita**, `codigo` en amarillo, listas con "-". */
uint32_t tc_csv_tabla(const char *txt, char *out, uint32_t cap);
uint32_t tc_md_terminal(const char *txt, char *out, uint32_t cap);
/* SOMA_666_RECETAS: las ultimas n ordenes del historial (texto, una por linea; sin las que empiezan por `salta`), unidas con
 * " ; " en orden. Devuelve cuantas ha juntado. */
int tc_hist_ultimas(const char *texto, int n, const char *salta, char *out, uint32_t cap);
/* SOMA_666_RECETAS: parte "a ; b ; c" por los ';' de fuera de comillas y parentesis: devuelve donde empieza la siguiente
 * (o 0 si no hay mas) y deja la primera, sin espacios, en uno. */
const char *tc_receta_paso(const char *linea, char *uno, uint32_t cap);
/* SOMA_668_SINONIMOS: lo que se escribe como en otros sistemas o en castellano, a la orden de SOMA. Devuelve:
 *   0  nada (la linea sigue su camino: orden, frase para SOMA...)
 *   1  out = la orden de SOMA ("dir" -> "ls", "borrar a.txt" -> "rm a.txt", "donde estoy" -> "pwd"); nota = lo que se ensena
 *      atenuado para aprender ("dir es ls en SOMA")
 *   2  out = una accion de la Terminal: "salir" (cerrar la ventana), "limpiar" (la pantalla), "repetir" (la ultima orden)
 * No toca las lineas con articulos o preposiciones ("copia la receta a Proyectos"): son frases para SOMA. */
int tc_sinonimo(const char *linea, char *out, uint32_t cap, char *nota, uint32_t ncap);
/* SOMA_669_UNIX: formas de Unix que SOMA hace con otra orden. 1 si ha cambiado algo:
 *   find [dir] -name PAT [-type f|d]  -> listar <dir|.> PAT -r [-f|-d]       grep -r[i] X <dir>   -> contiene X <dir>
 *   du [-s] [-h] [dir]                -> listar <dir|.> -r -c                mkdir -p X           -> mkdir X (crea las de en medio)
 *   rm -r X / rm -rf X                -> rm X / rm -f X                       wc -l|-w|-c          -> wc ... (las opciones las entiende wc)
 *   ls -1 / ls -l / ls -la ...        -> ls ... (sin opciones de mas)         head -N / tail -N    -> head -n N / tail -n N */
int tc_unix(const char *linea, char *out, uint32_t cap);
/* SOMA_669_UNIX: "a && b ; c": la primera orden y lo que la une con la siguiente (1 = ';', 2 = '&&', 0 = no hay mas); devuelve
 * donde sigue. Las '|' no parten (van dentro de cada orden); "||" no se admite (0 y la linea entera en uno). */
const char *tc_secuencia(const char *linea, char *uno, uint32_t cap, int *sep);
/* SOMA_671_CONFIRMA: una orden que SOMA quiere ejecutar y que no se puede deshacer. 0: no; 1: si (motivo = por que, para
 * preguntarlo); 2: solo si el archivo ya existe (write: lo sobrescribiria; ruta en motivo). */
int tc_peligrosa(const char *orden, char *motivo, uint32_t cap);
/* SOMA_671_CONFIRMA: respuesta a "¿Lo hago? (s/n)": 1 si (s, si, sí, y, vale, ok, hazlo...), -1 no (n, no, nada, cancela...), 0 otra cosa */
int tc_respuesta_si(const char *l);
/* SOMA_672_DICTADO: lo que se dicta (whisper) para la linea de la Terminal: "Cat acta punto txt." -> "cat acta.txt";
 * "listar guion r" -> "listar -r"; "cd Documentos barra clase" -> "cd Documentos/clase"; sin el punto final. Devuelve 1 si al
 * final se dijo "intro"/"enter"/"envialo"/"ejecutalo" (y se quita): entonces se envia. */
int tc_dictado(const char *in, char *out, uint32_t cap);
/* SOMA_674_VARIABLES: variables de la Terminal (X=1, export X="a b", unset X, $X, ${X}; $HOME, $PWD, $USER de serie), el bucle
 * for (for f in *.txt; do cat $f; done -> "cat a.txt ; cat b.txt") y lo que no hay (while, if, $(...)) con un mensaje claro. */
#define TC_NVARS 32
struct tc_vars { int n; char nom[TC_NVARS][24]; char val[TC_NVARS][200]; };
int tc_var_asigna(struct tc_vars *V, const char *l, char *msg, uint32_t mcap);   /* 1 asignada/borrada/listada (msg: que decir); 0 no es eso */
const char *tc_var_lee(const struct tc_vars *V, const char *nom);
int tc_var_expande(const struct tc_vars *V, const char *cwd, const char *in, char *out, uint32_t cap);   /* 1 cambio; 0 nada; -1 no existe (out: mensaje) */
typedef int (*tc_glob_fn)(const char *patron, char *out, uint32_t cap);           /* los nombres, uno por linea */
int tc_for(const char *l, char *out, uint32_t cap, tc_glob_fn g);                 /* 1 la secuencia; 0 no es un for; -1 mal escrito (out: mensaje) */
int tc_shell_no(const char *l, char *out, uint32_t cap);                          /* 1 si es algo de bash que SOMA no tiene (out: que hacer) */
/* SOMA_676_INTERMEDIO: "echo hola > saludo.txt" / ">> saludo.txt" con la carpeta actual (1 si cambia); y "grep X *.txt",
 * "cat *.md", "head -3 *.csv", "wc -l *.txt": una vez por archivo ("grep X a.txt ; grep X b.txt"), como el for (674). */
int tc_redir_ruta(const char *cwd, const char *linea, char *out, uint32_t cap);
int tc_glob_secuencia(const char *linea, char *out, uint32_t cap, tc_glob_fn g);   /* 1 la secuencia; 0 nada; -1 ningun archivo (out: mensaje) */
/* SOMA_677_EXPERTO: herramientas de texto de Unix, puras (texto de entrada -> out). Devuelven 0 bien, -1 mal escrito (out: como es). */
int tc_cut(const char *txt, char delim, const char *campos, int por_letras, char *out, uint32_t cap);   /* -d, -f1,3 / -f2- / -c1-5 */
int tc_sed(const char *txt, const char *expr, char *out, uint32_t cap);                                /* s/a/b/ s|a|b|g, y N d / /x/d */
int tc_awk(const char *txt, const char *prog, char fs, char *out, uint32_t cap);                       /* {print $1, $3} {print $NF} NR /x/ */
int tc_tr(const char *txt, const char *s1, const char *s2, int borrar, char *out, uint32_t cap);       /* a-z A-Z; -d '0-9' */
int tc_seq(const char *args, char *out, uint32_t cap);                                                 /* N | A B | A S B */
/* SOMA_683_EDICION: editar la linea de ordenes como en bash/zsh, sin romper las letras de dos bytes (n con tilde, acentos).
 * linea: el texto (con 0 al final), *len y *pos en bytes; corte: lo ultimo cortado (Ctrl+U/K/W), lo pega Ctrl+Y.
 * Devuelve 1 si algo cambia. */
enum { TCE_IZQ = 1, TCE_DER, TCE_PAL_IZQ, TCE_PAL_DER, TCE_INICIO, TCE_FIN, TCE_BORRA_ATRAS, TCE_BORRA_DELANTE,
       TCE_CORTA_INICIO, TCE_CORTA_FIN, TCE_CORTA_PALABRA, TCE_PEGA };
int tc_edita(char *linea, uint32_t cap, uint32_t *len, uint32_t *pos, int op, char *corte, uint32_t ccap);
/* "!$" = el ultimo argumento de la orden anterior (y "!!" la orden entera); 1 si cambia */
int tc_bang(const char *linea, const char *anterior, char *out, uint32_t cap);
/* SOMA_684_PARECIDO: tras un error, la orden con las rutas corregidas: cada parte de cada ruta que no existe, por la mas parecida
 * de su carpeta ("cd Documento" -> "cd Documentos", "cat Documentos/acta_reunon.txt" -> ".../acta_reunion.txt"). 1 si hay. */
int tc_ruta_parecida(const char *linea, const char *cwd, al_lee_fn lee, void *ctx, struct al_ent *ents, int max_ents, char *out, uint32_t cap);
/* SOMA_685_COLORES: una linea del listado de ls/listar con colores (carpetas en azul, comprimidos en rojo, imagenes y sonido/video en
 * magenta, programas en verde; el tamano atenuado; "Total:" atenuado). 1 si la ha coloreado. */
int tc_colorea_ls(const char *linea, char *out, uint32_t cap);
/* SOMA_686_SUBORDENES: las subordenes de una orden, sacadas de su descripcion ("Papelera...: papelera [lista] | mueve <ruta> |
 * recupera <nombre> | vacia" -> lista, mueve, recupera, vacia); cuantas. Y Tab con ellas: "papelera re<Tab>" -> "papelera recupera ". */
int tc_subordenes(const char *nombre, const char *texto, char (*out)[24], int max);
int tc_completa_sub(const char *linea, char (*subs)[24], int n, char *nueva, uint32_t ncap, char *lista, uint32_t lcap);
/* SOMA_687_UNIX2: "date +%Y-%m-%d" (y %H %M %S %y %e %j %A %a %B %b %F %T %D %%): la fecha con formato */
int tc_fecha(const char *fmt, int anio, int mes, int dia, int hora, int min, int seg, char *out, uint32_t cap);
/* SOMA_688_SORT: comparar dos lineas como sort: por la columna k (1 = toda la linea; desde esa columna hasta el final), con el
 * separador sep (0 = espacios), numerico, sin mayusculas. <0, 0, >0. */
int tc_sort_compara(const char *a, const char *b, int k, char sep, int numerico, int sin_may);
#endif
