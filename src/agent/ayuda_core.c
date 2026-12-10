/* SOMA_648_AYUDA: ver ayuda_core.h */
#include "ayuda_core.h"

static uint32_t al(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void aput(char *o, uint32_t cap, uint32_t *p, const char *s, uint32_t n)
{
    for (uint32_t i = 0; i < n && s[i] && *p + 1 < cap; i++) o[(*p)++] = s[i];
    if (cap) o[*p < cap ? *p : cap - 1] = 0;
}
/* minusculas, sin tildes, solo letras, cifras y espacios (y los signos utiles en una orden: . / * - _) */
static void apliega(const char *in, char *out, uint32_t cap)
{
    uint32_t n = 0; if (!cap) return;
    for (const unsigned char *p = (const unsigned char *)(in ? in : ""); *p && n + 1 < cap; p++) {
        unsigned char c = *p; char r;
        if (c == 0xC3 && p[1]) {
            unsigned char d = *++p;
            switch (d) { case 0xA1: case 0x81: r = 'a'; break; case 0xA9: case 0x89: r = 'e'; break; case 0xAD: case 0x8D: r = 'i'; break;
                         case 0xB3: case 0x93: r = 'o'; break; case 0xBA: case 0x9A: case 0xBC: case 0x9C: r = 'u'; break; case 0xB1: case 0x91: r = 'n'; break;
                         default: r = ' '; }
        } else if (c >= 0x80) { r = ' '; while ((p[1] & 0xC0) == 0x80) p++; }
        else if (c >= 'A' && c <= 'Z') r = (char)(c + 32);
        else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '/' || c == '*' || c == '-' || c == '_') r = (char)c;
        else r = ' ';
        if (r == ' ' && (n == 0 || out[n - 1] == ' ')) continue;
        out[n++] = r;
    }
    while (n && out[n - 1] == ' ') n--;
    out[n] = 0;
}
static int aeq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static int aempieza(const char *s, const char *p) { while (*p && *s == *p) { s++; p++; } return !*p; }
/* la palabra w esta en la frase f (plegadas), como palabra entera o como comienzo de una ("compri*") */
static int atiene(const char *f, const char *w)
{
    uint32_t wl = al(w); int raiz = wl && w[wl - 1] == '*'; if (raiz) wl--;
    for (const char *s = f; *s; ) {
        while (*s == ' ') s++;
        const char *a = s; while (*s && *s != ' ') s++;
        uint32_t l = (uint32_t)(s - a);
        if (raiz ? l >= wl : l == wl) { uint32_t i = 0; while (i < wl && a[i] == w[i]) i++; if (i == wl) return 1; }
    }
    return 0;
}
static int atiene_alguna(const char *f, const char *const *l) { for (int i = 0; l[i]; i++) if (atiene(f, l[i])) return 1; return 0; }

int ay_es_pregunta(const char *linea, char *pregunta, uint32_t cap)
{
    uint32_t p = 0; if (cap) pregunta[0] = 0;
    if (!linea) return 0;
    const char *s = linea; while (*s == ' ') s++;
    if (*s == '?') { s++; while (*s == ' ' || *s == ':') s++; aput(pregunta, cap, &p, s, al(s)); return 1; }
    if ((s[0] == 'a' || s[0] == 'A') && aempieza(s + 1, "yuda") && (s[5] == ' ' || s[5] == ':')) {
        const char *r = s + 5; while (*r == ' ' || *r == ':') r++;
        if (!*r) return 0;
        aput(pregunta, cap, &p, r, al(r)); return 1;
    }
    char f[512]; apliega(s, f, sizeof f);
    static const char *const directas[] = { "que orden", "que comando", "con que orden", "con que comando", "cual es la orden", "cual es el comando",
        "hay alguna orden", "hay algun comando", "para que sirve", "que hace la orden", "que hace el comando", "como se usa", "como uso la orden",
        "como uso el comando", "que ordenes", "que comandos", 0 };
    for (int i = 0; directas[i]; i++) if (aempieza(f, directas[i])) { aput(pregunta, cap, &p, s, al(s)); return 1; }
    if (!aempieza(f, "como ")) return 0;
    /* "como ...": solo si va de hacer algo con el equipo (si no, "como hago una tortilla" es para SOMA) */
    static const char *const equipo[] = { "orden", "ordenes", "comando*", "terminal", "archivo*", "fichero*", "carpeta*", "directorio*", "documento*",
        "disco", "memoria", "ram", "red", "wifi", "ip", "zip", "rar", "compri*", "descompri*", "copi*", "muev*", "mover", "renombr*", "borr*",
        "elimin*", "list*", "instal*", "agenda", "cita*", "recordatorio*", "contacto*", "correo*", "imprim*", "volumen", "brillo", "bluetooth",
        "papelera", "usb", "pendrive", "contrasena", "calculadora", "historial", "procesos", "pantallazo", "captura", "hora", "fecha", "extrae*",
        "extraer", "buscar", "busco", "encuentro", "ruta", "subcarpeta*", "unidad", "foto*", "imagen*", "musica", "cancion*", "video*", 0 };   /* SOMA_668: + fotos, musica, videos */
    if (!atiene_alguna(f, equipo)) return 0;
    aput(pregunta, cap, &p, s, al(s));
    return 1;
}

void ay_peticion(const char *pregunta, char *out, uint32_t cap)
{
    uint32_t p = 0; if (cap) out[0] = 0;
    char f[512]; apliega(pregunta, f, sizeof f);
    static const char *const relleno[] = { "como", "puedo", "podria", "podemos", "se", "puede", "hago", "hacer", "para", "hay", "que", "debo", "tengo",
        "quiero", "orden", "ordenes", "comando", "comandos", "con", "cual", "es", "la", "el", "alguna", "algun", "uso", "usar", "sirve", "me", "lo",
        "hace", "una", "un", "en", "soma", "terminal", "de", "manera", "forma", "mejor", "facil", "hago", "consigo", "necesito", "y", 0 };
    static const struct { const char *de, *a; } irr[] = { { "hacer", "haz" }, { "hago", "haz" }, { "poner", "pon" }, { "pongo", "pon" }, { "decir", "di" },
        { "salir", "sal" }, { "tener", "ten" }, { "ir", "ve" }, { "voy", "ve" }, { "ver", "muestra" }, { "veo", "muestra" }, { "creo", "crea" },
        { "crear", "crea" }, { "leo", "lee" }, { "leer", "lee" }, { "muevo", "mueve" }, { "mover", "mueve" }, { "encuentro", "encuentra" },
        { "encontrar", "encuentra" }, { "enciendo", "enciende" }, { "encender", "enciende" }, { "cierro", "cierra" }, { "cerrar", "cierra" },
        { "extraigo", "extrae" }, { "extraer", "extrae" }, { "vuelvo", "vuelve" }, { "volver", "vuelve" }, { "quito", "quita" }, { "subo", "sube" },
        { "subir", "sube" }, { "abro", "abre" }, { "abrir", "abre" }, { "escribo", "escribe" }, { "escribir", "escribe" }, { "envio", "envia" },
        { "imprimo", "imprime" }, { "imprimir", "imprime" }, { "comprimo", "comprime" }, { "comprimir", "comprime" }, { "descomprimo", "descomprime" },
        { "descomprimir", "descomprime" }, { "elijo", "elige" }, { "elegir", "elige" }, { "pido", "pide" }, { "pedir", "pide" }, { "sigo", "sigue" },
        { "reinicio", "reinicia" }, { "consigo", "consigue" }, { 0, 0 } };
    const char *s = f;
    while (*s) {
        while (*s == ' ') s++;
        const char *a = s; while (*s && *s != ' ') s++;
        char w[64]; uint32_t l = (uint32_t)(s - a), k = 0; for (; k < l && k + 1 < sizeof w; k++) w[k] = a[k];
        w[k] = 0;
        int es_relleno = 0; for (int i = 0; relleno[i]; i++) if (aeq(w, relleno[i])) es_relleno = 1;
        if (es_relleno && !p) continue;                                     /* el relleno del principio fuera */
        if (!p) {                                                           /* el primer verbo, en imperativo */
            const char *v = 0;
            for (int i = 0; irr[i].de; i++) if (aeq(w, irr[i].de)) v = irr[i].a;
            char x[64];
            if (!v && l > 3 && w[l - 2] == 'a' && w[l - 1] == 'r') { uint32_t z = 0; aput(x, sizeof x, &z, w, l - 1); v = x; }                 /* copiar -> copia */
            else if (!v && l > 3 && (w[l - 2] == 'e' || w[l - 2] == 'i') && w[l - 1] == 'r') { uint32_t z = 0; aput(x, sizeof x, &z, w, l - 2); aput(x, sizeof x, &z, "e", 1); v = x; }
            else if (!v && l > 3 && w[l - 1] == 'o') { uint32_t z = 0; aput(x, sizeof x, &z, w, l - 1); aput(x, sizeof x, &z, "a", 1); v = x; }   /* copio -> copia */
            aput(out, cap, &p, v ? v : w, al(v ? v : w));
            continue;
        }
        aput(out, cap, &p, " ", 1); aput(out, cap, &p, w, l);
    }
}

static const struct { const char *const *verbo; const char *const *objeto; struct ay_tarea t; } TAREAS[] = {
    { (const char *const[]){ "limpia", "borra", "vacia", 0 }, (const char *const[]){ "pantalla", "terminal", 0 },
      { "clear", "clear   (o Ctrl+L)", "clear", 0 } },
    { (const char *const[]){ "descomprime", "extrae", "abre", "saca", 0 }, (const char *const[]){ "zip", "rar", "7z", "comprimido", "comprimida", "tar", "gz", 0 },
      { "extraer", "extraer <archivo comprimido> [carpeta]", "extraer fotos.zip", "descomprime fotos.zip" } },
    { (const char *const[]){ "comprime", "empaqueta", "zipea", "haz", 0 }, (const char *const[]){ 0 },
      { "comprimir", "comprimir <nombre.zip> <archivo o carpeta>", "comprimir Proyectos.zip Proyectos", "comprime la carpeta Proyectos" } },
    { (const char *const[]){ "renombra", "cambia", 0 }, (const char *const[]){ "nombre", "renombra", 0 },
      { "mv", "mv <archivo> <nombre nuevo>", "mv carta.txt carta_banco.txt", "renombra carta.txt a carta_banco.txt" } },
    { (const char *const[]){ "mueve", "pasa", "lleva", 0 }, (const char *const[]){ "archivo*", "fichero*", "carpeta*", "documento*", "foto*", 0 },
      { "mv", "mv <archivo> <carpeta>/", "mv nota.txt Documentos/", "mueve nota.txt a Documentos" } },
    { (const char *const[]){ "copia", "duplica", 0 }, (const char *const[]){ "archivo*", "fichero*", "carpeta*", "documento*", "foto*", 0 },
      { "cp", "cp <archivo> <destino>", "cp nota.txt Descargas/nota.txt", "copia nota.txt a Descargas" } },
    { (const char *const[]){ "borra", "elimina", "quita", "tira", 0 }, (const char *const[]){ "archivo*", "fichero*", "carpeta*", "documento*", "foto*", 0 },
      { "rm", "rm <archivo>   (en Mi unidad va a la Papelera: deshaz la devuelve; rm -f borra para siempre)",
        "rm nota.txt", "borra nota.txt de Documentos" } },   /* SOMA_653_DESHAZ */
    { (const char *const[]){ "crea", "haz", "anade", 0 }, (const char *const[]){ "carpeta*", "directorio*", 0 },
      { "mkdir", "mkdir <carpeta>   (dentro de la carpeta actual)", "mkdir Viajes", "crea una carpeta Viajes en Documentos" } },
    { (const char *const[]){ "crea", "escribe", "haz", "anade", 0 }, (const char *const[]){ "archivo*", "fichero*", "nota", "notas", 0 },
      { "write", "write <archivo> <texto>", "write nota.txt comprar pan", 0 } },
    { (const char *const[]){ "entra", "cambia", "ve", "vuelve", "sube", "muevete", 0 }, (const char *const[]){ "carpeta*", "directorio*", 0 },
      { "cd", "cd <carpeta>   (cd .. sube una, cd ~ vuelve a Mi unidad, cd - a la anterior)", "cd Documentos", 0 } },
    { (const char *const[]){ "busca", "encuentra", "localiza", 0 }, (const char *const[]){ "archivo*", "fichero*", "documento*", "foto*", "nota*", 0 },
      { "buscar", "buscar <palabras>   (por el nombre y por lo que contienen; listar <carpeta> <patron> -r por el nombre)", "buscar factura luz", "busca el archivo que habla de la factura de la luz" } },
    { (const char *const[]){ "lista", "muestra", "ensena", "mira", 0 }, (const char *const[]){ "archivo*", "fichero*", "carpeta*", "hay", "documentos", 0 },
      { "ls", "ls [carpeta]   (listar <carpeta> <patron> para filtrar: listar Documentos *.pdf)", "listar Documentos *.pdf", "muestrame los pdf de Documentos" } },
    { (const char *const[]){ "lee", "muestra", "abre", 0 }, (const char *const[]){ "contenido", "texto", 0 },
      { "cat", "cat <archivo>", "cat nota.txt", "lee el archivo nota.txt" } },
    { (const char *const[]){ "calcula", "resuelve", "opera", "suma", "multiplica", "divide", 0 }, (const char *const[]){ 0 },
      { "calc", "calc <expresion>   (exacto: 1/3+1/6, 2^100, resuelve(x^2-2=0), deriva(x^3; x))", "calc 230*15/100", "cuanto es el 15 por ciento de 230" } },
    { (const char *const[]){ "apunta", "anota", "recuerda", "agenda", "pon", 0 }, (const char *const[]){ "agenda", "cita*", "recordatorio*", "calendario", "evento*", "recuerdame", 0 },
      { "agenda", "agenda anadir <cuando> <que>   (agenda hoy | manana | semana para verla)", "agenda anadir manana a las 10 dentista", "recuerdame manana a las 10 ir al dentista" } },
    { (const char *const[]){ 0 }, (const char *const[]){ "contacto*", 0 },
      { "contactos", "contactos anadir <nombre>, movil <numero>, email <correo>   (contactos <nombre> para buscar)", "contactos anadir Ana Lopez, movil 600112233", "guarda a Ana Lopez en contactos con el movil 600112233" } },
    { (const char *const[]){ 0 }, (const char *const[]){ "historial", 0 },
      { "history", "history   (o las flechas arriba y abajo en la linea de ordenes)", "history", 0 } },
    { (const char *const[]){ 0 }, (const char *const[]){ "memoria", "ram", 0 },
      { "ram", "ram [-s]", "ram -s", "cuanta memoria me queda" } },
    { (const char *const[]){ 0 }, (const char *const[]){ "espacio", "disco", "almacenamiento", 0 },
      { "df", "df   (y du <carpeta> para lo que ocupa cada cosa)", "du /usuario", "cuanto espacio me queda" } },
    { (const char *const[]){ 0 }, (const char *const[]){ "ip", "red", "wifi", "internet", "conexion", 0 },
      { "red", "red   (wifi buscar | wifi conectar <red> <clave> para el WiFi)", "red", "que ip tengo" } },
    { (const char *const[]){ 0 }, (const char *const[]){ "proceso*", "programas abiertos", 0 },
      { "ps", "ps   (procs para los programas de usuario)", "ps", 0 } },
    { (const char *const[]){ 0 }, (const char *const[]){ "hora", "fecha", 0 },
      { "hora", "hora", "hora", "que hora es" } },
    { (const char *const[]){ 0 }, (const char *const[]){ "volumen", 0 },
      { "audio", "audio vol <0-100>", "audio vol 50", "pon el volumen al 50" } },
    { (const char *const[]){ "veo", "ver", "muestra", "ensena", "miro", "mira", "mirar", "abro", "abre", "abrir", "encuentro", 0 }, (const char *const[]){ "foto*", "imagen*", 0 },   /* SOMA_668_SINONIMOS */
      { "abrir", "abrir <foto o carpeta>   (abrir Imagenes abre la carpeta; doble clic en una foto la abre)", "abrir Imagenes", "abre la carpeta de las fotos" } },
    { (const char *const[]){ "guarda", "guardo", "graba", "grabo", "crea", "creo", "hago", "haz", 0 }, (const char *const[]){ "atajo*", "receta*", "alias", "varias ordenes", "ultimas ordenes", 0 },   /* SOMA_666_RECETAS */
      { "alias", "alias <nombre> = <orden>   (alias <nombre> -u 3: las 3 \303\272ltimas \303\263rdenes, una detr\303\241s de otra)", "alias limpieza -u 3", 0 } },
    { (const char *const[]){ 0 }, (const char *const[]){ "deshacer", "deshaz", "deshago", "deshaga", "deshace", 0 },   /* SOMA_653_DESHAZ */
      { "deshaz", "deshaz   (vuelve atr\303\241s lo \303\272ltimo movido, renombrado o mandado a la Papelera; otra vez lo rehace)", "deshaz", "deshaz lo \303\272ltimo" } },
    { (const char *const[]){ 0 }, (const char *const[]){ "papelera", 0 },
      { "papelera", "papelera [lista] | papelera recupera <nombre> | papelera vacia", "papelera", 0 } },
    { (const char *const[]){ 0 }, (const char *const[]){ 0 }, { 0, 0, 0, 0 } },
};
const struct ay_tarea *ay_tarea(const char *peticion)
{
    char f[512]; apliega(peticion, f, sizeof f);
    for (int i = 0; TAREAS[i].t.orden; i++) {
        int v = !TAREAS[i].verbo[0], o = !TAREAS[i].objeto[0];
        if (!v) {                                                           /* el verbo, al principio de la peticion */
            const char *s = f; char w[64]; uint32_t k = 0; while (*s && *s != ' ' && k + 1 < sizeof w) w[k++] = *s++;
            w[k] = 0;
            for (int j = 0; TAREAS[i].verbo[j]; j++) if (aeq(w, TAREAS[i].verbo[j])) v = 1;
        }
        if (!o) o = atiene_alguna(f, TAREAS[i].objeto);
        if (v && o) {
            if (aeq(TAREAS[i].t.orden, "comprimir") && atiene_alguna(f, (const char *const[]){ "zip", "comprime", "comprimido", "empaqueta", "zipea", 0 }) == 0) continue;
            return &TAREAS[i].t;
        }
    }
    return 0;
}

int ay_orden_nombrada(const char *pregunta, const char *const *nombres, int n)
{
    char f[512]; apliega(pregunta, f, sizeof f);
    static const char *const sobre[] = { "sirve", "hace", "usa", "uso", "funciona", "significa", "ayuda", "opciones", 0 };
    if (!atiene_alguna(f, sobre)) return -1;
    int mejor = -1; uint32_t ml = 0;
    for (int i = 0; i < n; i++) {
        uint32_t l = al(nombres[i]);
        if (l < 2) continue;
        if (atiene(f, nombres[i]) && l > ml) { mejor = i; ml = l; }
    }
    return mejor;
}

int ay_puntua(const char *pregunta, const char *nombre, const char *descripcion)
{
    char f[512], d[600]; apliega(pregunta, f, sizeof f); apliega(descripcion, d, sizeof d);
    static const char *const vacia[] = { "como", "puedo", "para", "orden", "comando", "quiero", "hacer", "tengo", "una", "unos", "unas", "los", "las",
                                         "del", "con", "que", "por", "esta", "este", "sobre", "cual", 0 };
    int pts = 0;
    for (const char *s = f; *s; ) {
        while (*s == ' ') s++;
        const char *a = s; while (*s && *s != ' ') s++;
        uint32_t l = (uint32_t)(s - a);
        if (l < 3) continue;
        char w[40]; uint32_t k = 0; for (; k < l && k + 1 < sizeof w; k++) w[k] = a[k];
        w[k] = 0;
        int v = 0; for (int i = 0; vacia[i]; i++) if (aeq(w, vacia[i])) v = 1;
        if (v) continue;
        if (aeq(w, nombre)) { pts += 5; continue; }
        char r[8]; uint32_t rl = l < 5 ? l : 5; for (uint32_t i = 0; i < rl; i++) r[i] = w[i];
        r[rl] = '*'; r[rl + 1] = 0;
        if (atiene(d, r)) pts += 2;
        char nm[48]; apliega(nombre, nm, sizeof nm);
        if (rl >= 4) { uint32_t i = 0; while (i < rl && nm[i] == w[i]) i++; if (i == rl) pts += 3; }   /* "comprimo" ~ comprimir */
    }
    return pts;
}

/* SOMA_655_ERRORES */
static char ae_min(char c)
{
    if (c >= 'A' && c <= 'Z') return (char)(c - 'A' + 'a');
    return c;
}
static int ae_empieza(const char *a, const char *b) { while (*b) { if (ae_min(*a) != *b) return 0; a++; b++; } return 1; }
static int ae_contiene(const char *a, const char *fin, const char *b)
{
    for (; a < fin; a++) { const char *x = a, *y = b; while (*y && x < fin && ae_min(*x) == *y) { x++; y++; } if (!*y) return 1; }
    return 0;
}
int ay_es_error(const char *s)
{
    if (!s) return 0;
    while (*s == ' ' || *s == '\n' || *s == '\r') s++;
    if (*s == 27) { while (*s && *s != 'm') s++; if (*s) s++; }          /* un color al principio */
    const char *fin = s; while (*fin && *fin != '\n') fin++;
    if (fin == s) return 0;
    static const char *const pre[] = { "error", "uso:", "uso ", "no se pudo", "no se puede", "no existe", "no he podido", "no puedo", "fallo",
                                       "falta ", "no encontr", "denegad", "permiso denegado", "no encuentro", 0 };   /* SOMA_684: + "No encuentro la carpeta..." */
    for (int i = 0; pre[i]; i++) if (ae_empieza(s, pre[i])) return 1;
    /* "orden: no ..." / "orden: error" / "orden: fallo" */
    const char *dp = s; while (dp < fin && *dp != ':' && *dp != ' ') dp++;
    if (dp < fin && *dp == ':' && dp > s && dp[1] == ' ') {
        const char *r = dp + 2;
        if (ae_empieza(r, "no ") || ae_empieza(r, "error") || ae_empieza(r, "fallo") || ae_empieza(r, "uso") || ae_empieza(r, "falta")) return 1;
    }
    static const char *const en[] = { "no existe", "no encontrad", "no se pudo", "no se ha podido", "sin permiso", 0 };
    for (int i = 0; en[i]; i++) if (ae_contiene(s, fin, en[i])) return 1;
    return 0;
}
int ay_pide_explicacion(const char *l)
{
    if (!l) return 0;
    char b[80]; uint32_t k = 0;
    for (const char *p = l; *p && k + 1 < sizeof b; p++) {
        unsigned char c = (unsigned char)*p;
        if (c == 0xC2 && (unsigned char)p[1] == 0xBF) { p++; continue; }            /* ¿ */
        if (c == 0xC3) { unsigned char d = (unsigned char)p[1]; p++;               /* tildes fuera */
            c = d == 0xA1 ? 'a' : d == 0xA9 ? 'e' : d == 0xAD ? 'i' : d == 0xB3 ? 'o' : d == 0xBA ? 'u' : d == 0x89 ? 'e' : ' '; }
        if (c == '?' || c == '!' || c == '.') continue;
        b[k++] = ae_min((char)c);
    }
    while (k && b[k - 1] == ' ') k--;
    b[k] = 0;
    char *a = b; while (*a == ' ') a++;
    if (!*a) return l[0] == '?' || (l[0] == (char)0xC2);                 /* "?" sola */
    static const char *const fr[] = { "por que", "porque", "que ha pasado", "que pasa", "que paso", "que ha fallado", "que falla",
                                      "explica el error", "explicame el error", "explica", "explicamelo", "por que falla", "por que no funciona",
                                      "que he hecho mal", "no funciona", "ayuda con el error", 0 };
    for (int i = 0; fr[i]; i++) { const char *x = a, *y = fr[i]; while (*y && *x == *y) { x++; y++; } if (!*y && !*x) return 1; }
    return 0;
}
