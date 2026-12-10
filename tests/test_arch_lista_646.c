/* SOMA_646_ORQUESTA: preguntas sobre archivos (ar_archivos) y la lista con filtros (al_lista, al_resuelve, al_glob) en el anfitrion.
 *   cc -Isrc/agent tests/test_arch_lista_646.c src/agent/arch_lista.c src/agent/agent_ruta.c && ./a.out */
#include <stdio.h>
#include <string.h>
#include "arch_lista.h"
#include "agent_ruta.h"

static int fallos;
static void ck(int ok, const char *d) { if (!ok) fallos++; printf("%s %s\n", ok ? "  ok   " : "  FALLO", d); }

/* un arbol falso: rutas completas; las carpetas acaban en '/' */
static const struct { const char *ruta; unsigned tam; } FS[] = {
    { "/usuario/Documentos/", 0 }, { "/usuario/Descargas/", 0 }, { "/usuario/Proyectos/", 0 }, { "/usuario/Im\303\241genes/", 0 },
    { "/usuario/Documentos/acta_reunion.txt", 95 }, { "/usuario/Documentos/agenda.md", 52 }, { "/usuario/Documentos/Apuntes.txt", 2048 },
    { "/usuario/Documentos/balance.csv", 80 }, { "/usuario/Documentos/clase/", 0 }, { "/usuario/Documentos/clase/tema1.txt", 30 },
    { "/usuario/Documentos/clase/examen_abril.txt", 20 }, { "/usuario/Documentos/clase/mi nota.txt", 4 }, { "/usuario/Documentos/._agenda.md", 4096 },
    { "/usuario/Descargas/informe.pdf", 3500000 }, { "/usuario/Descargas/aviso.log", 4 }, { "/usuario/Descargas/foto.JPG", 120000 },
    { "/usuario/Proyectos/web/", 0 }, { "/usuario/Proyectos/web/index.html", 40 }, { "/usuario/Proyectos/web/app.js", 21 },
    { "/usuario/Im\303\241genes/playa.png", 50000 }, { "/usuario/Documentos/receta_paella.txt", 60 }, { "/usuario/Documentos/carta_banco.txt", 40 },
};
static int lee(void *ctx, const char *ruta, struct al_ent *out, int max)
{
    (void)ctx;
    if (!ruta) return -1;
    size_t rl = strlen(ruta); int n = 0, existe = 0;
    char dir[600]; snprintf(dir, sizeof dir, "%s/", ruta);
    if (!strcmp(ruta, "/usuario")) existe = 1;
    for (size_t i = 0; i < sizeof FS / sizeof FS[0]; i++) if (!strcmp(FS[i].ruta, dir)) existe = 1;
    if (!existe) return -1;
    for (size_t i = 0; i < sizeof FS / sizeof FS[0]; i++) {
        const char *r = FS[i].ruta;
        if (strncmp(r, dir, rl + 1)) continue;
        const char *resto = r + rl + 1; size_t k = strcspn(resto, "/");
        if (!k || (resto[k] == '/' && resto[k + 1])) continue;          /* mas hondo */
        if (n >= max) break;
        memcpy(out[n].nombre, resto, k); out[n].nombre[k] = 0; out[n].tam = FS[i].tam; out[n].carpeta = resto[k] == '/';
        n++;
    }
    return n;
}

static struct al_ent ents[64];
static char cola[64][AL_RUTA];
static struct al_hit hits[64];
static struct al_trabajo W = { ents, 64, cola, 64, hits, 64 };

static void ruta(const char *frase, const char *esperado)
{
    char o[300]; int r = ar_archivos(frase, o, sizeof o);
    char d[700]; snprintf(d, sizeof d, "'%s' -> '%s' (esperado '%s')", frase, r ? o : "(no)", esperado ? esperado : "(no)");
    ck(esperado ? (r && !strcmp(o, esperado)) : !r, d);
}

int main(void)
{
    printf("glob\n");
    ck(al_glob("a*", "acta.txt") && al_glob("a*", "Apuntes.txt") && !al_glob("a*", "balance.csv"), "a* sin distinguir mayusculas");
    ck(al_glob("*.jpg", "foto.JPG") && al_glob("*.jpg,*.png", "x.png") && !al_glob("*.jpg|*.png", "x.gif"), "extensiones y alternativas");
    ck(al_glob("im*", "Im\303\241genes") && al_glob("*agen*", "Im\303\241genes"), "sin tildes");
    ck(al_glob("t?ma*", "tema1.txt") && !al_glob("*.txt", "txt"), "? y el punto");

    printf("resolver carpetas\n");
    char r[AL_RUTA];
    ck(al_resuelve(lee, 0, &W, "/usuario", "documentos", r, sizeof r) == 0 && !strcmp(r, "/usuario/Documentos"), "documentos -> /usuario/Documentos");
    ck(al_resuelve(lee, 0, &W, "/usuario", "clase", r, sizeof r) == 0 && !strcmp(r, "/usuario/Documentos/clase"), "clase (dentro de Documentos)");
    ck(al_resuelve(lee, 0, &W, "/usuario", "Proyectos/web", r, sizeof r) == 0 && !strcmp(r, "/usuario/Proyectos/web"), "Proyectos/web");
    ck(al_resuelve(lee, 0, &W, "/usuario", "imagenes", r, sizeof r) == 0 && !strcmp(r, "/usuario/Im\303\241genes"), "imagenes -> Imagenes con tilde");
    ck(al_resuelve(lee, 0, &W, "/usuario", "/usuario/descargas", r, sizeof r) == 0 && !strcmp(r, "/usuario/Descargas"), "ruta con otra grafia");
    ck(al_resuelve(lee, 0, &W, "/usuario", "Recetas", r, sizeof r) != 0, "una carpeta que no existe");

    printf("listar\n");
    char out[4000];
    int n = al_lista(lee, 0, &W, "/usuario/Documentos", "a*", 0, out, sizeof out);
    ck(n == 3 && strstr(out, "acta_reunion.txt") && strstr(out, "agenda.md") && strstr(out, "Apuntes.txt") && !strstr(out, "._agenda") && strstr(out, "Total: 3 archivos"), "a* en Documentos (sin los ocultos)");
    printf("%s", out);
    n = al_lista(lee, 0, &W, "/usuario/Documentos", "*.txt", AL_RECURSIVO, out, sizeof out);
    ck(n == 7 && strstr(out, "clase/tema1.txt") && strstr(out, "clase/examen_abril.txt"), "*.txt con subcarpetas");
    n = al_lista(lee, 0, &W, "/usuario/Documentos", "", AL_CARPETAS, out, sizeof out);
    ck(n == 1 && strstr(out, "clase/") && strstr(out, "1 carpeta"), "solo carpetas");
    n = al_lista(lee, 0, &W, "/usuario/Descargas", "", AL_CUENTA, out, sizeof out);
    ck(n == 3 && !strstr(out, "informe.pdf") && strstr(out, "Total: 3 archivos (3,4 MB)"), "contar (sin la lista) y el tamano");
    printf("%s", out);
    n = al_lista(lee, 0, &W, "/usuario/Nada", "", 0, out, sizeof out);
    ck(n < 0 && strstr(out, "No existe"), "carpeta que no existe");

    printf("frases\n");
    ruta("muestrame los archivos de la carpeta Documentos que empiecen por la letra a", "listar Documentos a*");
    ruta("Mu\303\251strame los ficheros de la carpeta documentos que empiezan por 'ac'", "listar documentos ac*");
    ruta("lista los archivos de Descargas", "listar Descargas");
    ruta("cuantos archivos hay en la carpeta Proyectos/web", "listar Proyectos/web -c");
    ruta("\302\277Qu\303\251 hay en la carpeta Proyectos?", "listar Proyectos");
    ruta("ens\303\251\303\261ame los txt de Documentos", "listar Documentos *.txt");
    ruta("dime los archivos .log de Descargas", "listar Descargas *.log");
    ruta("cuantos pdf hay en Descargas", "listar Descargas *.pdf -c");
    ruta("lista los archivos de la carpeta clase que terminen en abril.txt", "listar clase *abril.txt");
    ruta("muestrame los archivos de Documentos cuyo nombre contenga tema", "listar Documentos *tema*");
    ruta("busca los archivos que empiecen por examen", "listar /usuario examen* -r");
    ruta("muestrame las fotos de Descargas", "listar Descargas *.jpg,*.jpeg,*.png,*.gif,*.bmp,*.webp");
    ruta("que carpetas hay en Documentos", "listar Documentos -d");
    ruta("muestrame los archivos de /usuario/Documentos/clase", "listar /usuario/Documentos/clase");
    ruta("ens\303\251\303\261ame los archivos de texto de la carpeta clase", "listar clase *.txt,*.md");
    ruta("lista todos los archivos de Documentos y sus subcarpetas", "listar Documentos -r");
    /* lo que no es una consulta de archivos */
    ruta("borra el archivo aviso.log de Descargas", 0);
    ruta("crea una carpeta llamada Viajes en Documentos", 0);
    ruta("lee el archivo acta_reunion.txt", 0);
    ruta("busca el archivo que habla de la paella", 0);
    ruta("abre la carpeta Documentos", 0);
    ruta("comprime la carpeta Proyectos en un zip", 0);
    ruta("hazme una presentacion sobre la guerra civil", 0);
    ruta("muestrame archivos", 0);
    ruta("cuanta memoria ram me queda libre", 0);
    ruta("busca en internet archivos de musica libres", 0);

    printf("acciones con archivos\n");
    struct { const char *f; int op; const char *a, *b; } AC[] = {
        { "crea una carpeta llamada Viajes en Documentos", AR_AA_CARPETA, "Viajes", "Documentos" },
        { "cr\303\251ame una carpeta nueva que se llame Fotos del verano", AR_AA_CARPETA, "Fotos del verano", "" },
        { "haz una carpeta Recibos dentro de la carpeta Descargas", AR_AA_CARPETA, "Recibos", "Descargas" },
        { "renombra carta_banco.txt a carta_al_banco.txt", AR_AA_RENOMBRA, "carta_banco.txt", "carta_al_banco.txt" },
        { "cambia el nombre del archivo agenda.md por agenda_vieja.md", AR_AA_RENOMBRA, "agenda.md", "agenda_vieja.md" },
        { "copia la receta de la paella a la carpeta Proyectos", AR_AA_COPIA, "receta de la paella", "Proyectos" },
        { "mueve el archivo aviso.log a Documentos", AR_AA_MUEVE, "aviso.log", "Documentos" },
        { "copia la receta de la paella a Proyectos", AR_AA_COPIA, "receta de la paella", "Proyectos" },
        { "borra el archivo aviso.log de Descargas", AR_AA_BORRA, "aviso.log", "Descargas" },
        { "elimina carta_banco.txt", AR_AA_BORRA, "carta_banco.txt", "" },
        { "borra para siempre el archivo prueba.txt", AR_AA_BORRA, "prueba.txt", "" },          /* SOMA_671_CONFIRMA */
        { "borra prueba.txt definitivamente", AR_AA_BORRA, "prueba.txt", "" },
        { "elimina del todo aviso.log de Descargas", AR_AA_BORRA, "aviso.log", "Descargas" },
        { "borra aviso.log de Descargas para siempre", AR_AA_BORRA, "aviso.log", "Descargas" },
        { "comprime la carpeta Proyectos en un zip", AR_AA_COMPRIME, "Proyectos", "" },
        { "lee el archivo acta_reunion.txt", AR_AA_LEE, "acta_reunion.txt", "" },
        { "resume el documento acta_reunion.txt", AR_AA_IA, "acta_reunion.txt", "" },
        { "traduce al ingles el archivo receta_paella.txt", AR_AA_IA, "receta_paella.txt", "" },
        { "busca el archivo que habla de la paella", AR_AA_BUSCA, "paella", "" },
        { "\302\277d\303\263nde tengo el documento sobre el banco?", AR_AA_BUSCA, "banco", "" },
        { "abre la carpeta Documentos", AR_AA_NADA, "", "" },
        { "muestrame los archivos de la carpeta Documentos que empiecen por la letra a", AR_AA_NADA, "", "" },
        { "borra la cita 3 de la agenda", AR_AA_NADA, "", "" },
        { "escribe una carta formal al ayuntamiento en word", AR_AA_NADA, "", "" },
    };
    for (size_t i = 0; i < sizeof AC / sizeof AC[0]; i++) {
        struct ar_accion q; ar_accion_archivo(AC[i].f, &q);
        char d[600]; snprintf(d, sizeof d, "'%s' -> op %d a='%s' b='%s'", AC[i].f, q.op, q.a, q.b);
        ck(q.op == AC[i].op && (!AC[i].op || (!strcmp(q.a, AC[i].a) && !strcmp(q.b, AC[i].b))), d);
    }
    {   struct ar_accion q; ar_accion_archivo("borra para siempre el archivo prueba.txt", &q); ck(!strcmp(q.formato, "siempre"), "para siempre: sin Papelera");
        ar_accion_archivo("borra prueba.txt", &q); ck(!q.formato[0], "borrar a secas: a la Papelera"); }
    {   struct ar_accion q; ar_accion_archivo("lee la receta de la paella", &q);   /* SOMA_678_DIARIO */
        ck(q.op == AR_AA_LEE && !strcmp(q.a, "receta de la paella") && !strcmp(q.formato, "suave"), "lee la receta de la paella");
        ar_accion_archivo("resume el acta de la reunion", &q); ck(q.op == AR_AA_IA && !strcmp(q.a, "acta de la reunion"), "resume el acta");
        ar_accion_archivo("lee el archivo acta_reunion.txt", &q); ck(q.op == AR_AA_LEE && !q.formato[0], "lee el archivo: como antes");
        ar_accion_archivo("lee lo que pone en la pantalla", &q); ck(q.op != AR_AA_LEE, "la pantalla no es un archivo"); }
    ck(ar_es_frase("borra b.txt definitivamente"), "borrar definitivamente: una frase");
    ck(!ar_frase_tras_orden("hora +%A %e de %B"), "hora +formato: la orden");   /* SOMA_687 */
    ck(!ar_frase_tras_orden("write \"mi nota.txt\" \"hola\""), "write con comillas: es la orden");
    printf("buscar un archivo por su nombre\n");
    char otros[300];
    ck(al_busca(lee, 0, &W, "/usuario", "acta_reunion.txt", 0, r, sizeof r, otros, sizeof otros) == 0 && !strcmp(r, "/usuario/Documentos/acta_reunion.txt"), "nombre exacto");
    ck(al_busca(lee, 0, &W, "/usuario", "ACTA_REUNION", 1, r, sizeof r, otros, sizeof otros) == 0 && !strcmp(r, "/usuario/Documentos/acta_reunion.txt"), "sin extension ni mayusculas");
    ck(al_busca(lee, 0, &W, "/usuario", "la receta de la paella", 1, r, sizeof r, otros, sizeof otros) == 0 && !strcmp(r, "/usuario/Documentos/receta_paella.txt"), "por sus palabras");
    ck(al_busca(lee, 0, &W, "/usuario", "examen de abril", 1, r, sizeof r, otros, sizeof otros) == 0 && !strcmp(r, "/usuario/Documentos/clase/examen_abril.txt"), "en una subcarpeta");
    ck(al_busca(lee, 0, &W, "/usuario", "Proyectos", 2, r, sizeof r, otros, sizeof otros) == 0 && !strcmp(r, "/usuario/Proyectos"), "una carpeta");
    ck(al_busca(lee, 0, &W, "/usuario", "tema", 1, r, sizeof r, otros, sizeof otros) == 0 && strstr(r, "tema1.txt"), "una parte del nombre");
    ck(al_busca(lee, 0, &W, "/usuario", "mi nota.txt", 0, r, sizeof r, otros, sizeof otros) == 0 && strstr(r, "mi nota.txt"), "un nombre con solo palabras vacias");   /* SOMA_671_CONFIRMA */
    ck(al_busca(lee, 0, &W, "/usuario", "la nota", 0, r, sizeof r, otros, sizeof otros) == -1, "palabras vacias que no son un nombre: nada");
    ck(al_busca(lee, 0, &W, "/usuario", "factura de la luz", 1, r, sizeof r, otros, sizeof otros) == -1, "nada");
    ck(al_busca(lee, 0, &W, "/usuario", "/usuario/Documentos/agenda.md", 1, r, sizeof r, otros, sizeof otros) == 0 && !strcmp(r, "/usuario/Documentos/agenda.md"), "una ruta");

    printf("peticiones compuestas\n");
    ck(ar_compuesta("lee el acta de la reunion y hazme una presentacion con los acuerdos"), "leer y luego una presentacion");
    ck(ar_compuesta("investiga el cambio climatico y mandale un correo a Ana con lo que encuentres"), "investigar y mandar");
    ck(ar_compuesta("busca las ultimas noticias de Apple y luego resumemelas en una hoja"), "buscar y luego resumir");
    ck(!ar_compuesta("escribe una carta al banco y guardala en word"), "escribir y guardar: una sola tarea");
    ck(ar_compuesta("mira el error que sale en la terminal y apuntalo en un archivo de notas en Documentos"), "mirar la pantalla y apuntarlo");
    ck(ar_compuesta("lee lo que pone en la pantalla y guardalo en un archivo"), "leer y guardar: dos tareas");
    ck(!ar_compuesta("crea un informe sobre las energias renovables y guardalo en un documento"), "crear y guardar");
    ck(!ar_compuesta("hazme una presentacion sobre la guerra civil y la posguerra"), "una tarea con un tema compuesto");
    ck(!ar_compuesta("muestrame los archivos de Documentos y Descargas"), "dos carpetas");
    ck(!ar_compuesta("haz una captura y dime que ves"), "...y dime: la respuesta, no otra tarea");
    ck(!ar_compuesta("abre el navegador y pon el brillo al 50"), "dos ordenes sencillas (las encadena el LCM)");

    printf("frase o orden (terminal)\n");
    ck(ar_es_frase("muestrame los archivos de Documentos"), "una frase");
    ck(ar_es_frase("hola") && ar_es_frase("\302\277qu\303\251 hora es?"), "saludo y pregunta");
    ck(!ar_es_frase("lsx") && !ar_es_frase("cat a | grep b") && !ar_es_frase("1234"), "orden mal escrita, tuberia, numero");

    ck(ar_frase_tras_orden("copia la receta de la paella a la carpeta Proyectos") && ar_frase_tras_orden("correo a ana@ejemplo.com diciendole que llego tarde"), "frase que empieza por una orden");
    ck(!ar_frase_tras_orden("copia hacer") && !ar_frase_tras_orden("ls /usuario/Documentos") && !ar_frase_tras_orden("agenda anadir el lunes a las 9 dentista")
       && !ar_frase_tras_orden("buscar paella") && !ar_frase_tras_orden("cat a.txt b.txt"), "ordenes de verdad");
    printf("test_arch_lista_646: %s\n", fallos ? "FALLOS" : "TODO BIEN");
    return fallos ? 1 : 0;
}
