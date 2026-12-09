/* SOMA_648_AYUDA: la ayuda interactiva de la Terminal (src/agent/ayuda_core.c) en el anfitrion.
 *   cc -Isrc/agent tests/test_ayuda_648.c src/agent/ayuda_core.c && ./a.out */
#include <stdio.h>
#include <string.h>
#include "ayuda_core.h"

static int fallos, n;
static void ck(int ok, const char *d) { n++; if (!ok) { fallos++; printf("  FALLO %s\n", d); } }
static void preg(const char *l, int esp, const char *q)
{
    char o[300]; int r = ay_es_pregunta(l, o, sizeof o);
    char d[700]; snprintf(d, sizeof d, "es_pregunta('%s') = %d '%s'", l, r, o); ck(r == esp && (!q || !strcmp(o, q)), d);
}
static void pet(const char *q, const char *esp)
{
    char o[300]; ay_peticion(q, o, sizeof o);
    char d[700]; snprintf(d, sizeof d, "peticion('%s') = '%s' (esperado '%s')", q, o, esp); ck(!strcmp(o, esp), d);
}
static void tarea(const char *q, const char *orden)
{
    char p[300]; ay_peticion(q, p, sizeof p);
    const struct ay_tarea *t = ay_tarea(p);
    char d[700]; snprintf(d, sizeof d, "tarea('%s' -> '%s') = %s (esperado %s)", q, p, t ? t->orden : "(nada)", orden ? orden : "(nada)");
    ck(orden ? (t && !strcmp(t->orden, orden)) : !t, d);
}
int main(void)
{
    preg("? como comprimo una carpeta", 1, "como comprimo una carpeta");
    preg("?como copio archivos", 1, "como copio archivos");
    preg("ayuda: como se borra un archivo", 1, "como se borra un archivo");
    preg("ayuda", 0, 0);
    preg("\302\277C\303\263mo comprimo una carpeta?", 1, 0);
    preg("\302\277qu\303\251 orden muestra la memoria?", 1, 0);
    preg("para que sirve grep", 1, 0);
    preg("como hago una tortilla de patatas", 0, 0);
    preg("muestrame los archivos de Documentos", 0, 0);
    preg("ls /usuario", 0, 0);

    pet("como comprimo una carpeta", "comprime una carpeta");
    pet("\302\277C\303\263mo puedo copiar un archivo a otra carpeta?", "copia un archivo a otra carpeta");
    pet("como se borra un archivo", "borra un archivo");
    pet("como hago para crear una carpeta nueva", "crea una carpeta nueva");
    pet("como veo los archivos que hay", "muestra los archivos que hay");

    tarea("como comprimo una carpeta", "comprimir");
    tarea("como descomprimo un zip", "extraer");
    tarea("como copio un archivo", "cp");
    tarea("como se mueve un archivo a otra carpeta", "mv");
    tarea("como renombro un archivo", "mv");
    tarea("como cambio el nombre de un fichero", "mv");
    tarea("como borro un archivo", "rm");                     /* SOMA_653_DESHAZ: rm ya manda a la Papelera */
    tarea("como deshago lo ultimo", "deshaz");
    tarea("como veo mis fotos", "abrir");
    tarea("como guardo las ultimas ordenes como un atajo", "alias");
    tarea("como creo una carpeta", "mkdir");
    tarea("como entro en una carpeta", "cd");
    tarea("como busco un documento", "buscar");
    tarea("como veo los archivos de una carpeta", "ls");
    tarea("como limpio la pantalla", "clear");
    tarea("como apunto una cita en la agenda", "agenda");
    tarea("como guardo un contacto", "contactos");
    tarea("que orden muestra la memoria", "ram");
    tarea("como se cuanto espacio tengo en el disco", "df");
    tarea("como calculo una raiz cuadrada", "calc");
    tarea("como hago una tortilla", 0);

    static const char *const nom[] = { "ls", "grep", "listar", "cd", "comprimir", "calc", "papelera" };
    ck(ay_orden_nombrada("para que sirve grep", nom, 7) == 1, "nombrada: grep");
    ck(ay_orden_nombrada("como se usa listar", nom, 7) == 2, "nombrada: listar (no ls)");
    ck(ay_orden_nombrada("como comprimo una carpeta", nom, 7) == -1, "sin 'sirve/usa': no");
    ck(ay_puntua("como comprimo una carpeta en zip", "comprimir", "Comprime archivos y carpetas: comprimir <destino.zip>") >
       ay_puntua("como comprimo una carpeta en zip", "ls", "Lista una carpeta"), "puntua: comprimir antes que ls");
    printf("test_ayuda_648: %d comprobaciones, %d fallos\n", n, fallos);
    return fallos ? 1 : 0;
}
