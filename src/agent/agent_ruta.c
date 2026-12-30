/* SOMA_251_RUTAS: ver agent_ruta.h */
#include "agent_ruta.h"

#define AR_MAX 1024

/* minusculas, sin tildes, todo lo que no es letra o numero pasa a espacio; con espacios al principio y al final */
static uint32_t norm_k(const char *in, char *out, uint32_t cap, int keep_star)
{
    uint32_t n = 0;
    if (cap < 3) return 0;
    out[n++] = ' ';
    for (const unsigned char *p = (const unsigned char *)in; *p && n + 2 < cap; p++) {
        unsigned char c = *p; char r;
        if (c == 0xC3 && p[1]) {
            unsigned char d = *++p;
            switch (d) { case 0xA1: case 0x81: case 0xA0: case 0xA4: r = 'a'; break; case 0xA9: case 0x89: case 0xA8: case 0xAB: r = 'e'; break;
                         case 0xAD: case 0x8D: case 0xAC: case 0xAF: r = 'i'; break; case 0xB3: case 0x93: case 0xB2: case 0xB6: r = 'o'; break;
                         case 0xBA: case 0x9A: case 0xBC: case 0x9C: case 0xB9: r = 'u'; break; case 0xB1: case 0x91: r = 'n'; break; case 0xA7: case 0x87: r = 'c'; break;
                         default: r = ' '; }
        } else if (c >= 0x80) { r = ' '; while ((p[1] & 0xC0) == 0x80) p++; }
        else if (c >= 'A' && c <= 'Z') r = (char)(c + 32);
        else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || (keep_star && c == '*')) r = (char)c;
        else r = ' ';
        if (r == ' ' && out[n - 1] == ' ') continue;
        out[n++] = r;
    }
    if (out[n - 1] != ' ') out[n++] = ' ';
    out[n] = 0;
    return n;
}
static uint32_t norm(const char *in, char *out, uint32_t cap) { return norm_k(in, out, cap, 0); }
static int strncmp_(const char *a, const char *b, uint32_t n) { while (n && *a && *a == *b) { a++; b++; n--; } return n ? (unsigned char)*a - (unsigned char)*b : 0; }
static int strcmp_(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (unsigned char)*a - (unsigned char)*b; }
static int match_at(const char *t, const char *ph)
{
    /* t apunta a un inicio de palabra; ph ya normalizada, sin espacios a los lados, palabras con '*' opcional */
    while (*ph) {
        if (*ph == '*') { while (*t && *t != ' ') t++; ph++; continue; }
        if (*ph == ' ') { if (*t != ' ') return 0; while (*ph == ' ') ph++; t++; continue; }
        if (*t != *ph) return 0;
        t++; ph++;
    }
    return *t == ' ';
}
int ar_word(const char *text, const char *phrase)
{
    if (!text || !phrase || !*phrase) return 0;
    char t[AR_MAX], ph[128];
    norm(text, t, sizeof t);
    norm_k(phrase, ph, sizeof ph, 1);                    /* la frase igual, conservando los '*' */
    uint32_t k = 0; while (ph[k]) k++;
    while (k && ph[k - 1] == ' ') k--;
    ph[k] = 0;
    const char *phs = ph; while (*phs == ' ') phs++;
    if (!*phs) return 0;
    for (uint32_t i = 0; t[i]; i++) if (t[i] == ' ' && t[i + 1] && match_at(t + i + 1, phs)) return 1;
    return 0;
}
int ar_any(const char *text, const char *const *ph) { for (int i = 0; ph[i]; i++) if (ar_word(text, ph[i])) return 1; return 0; }

static int is_ext(const char *s, uint32_t n)
{
    static const char *const ext[] = { ".txt", ".md", ".html", ".htm", ".soma", ".py", ".csv", ".json", ".tex", ".log", ".sh", ".c", ".h", 0 };
    for (int i = 0; ext[i]; i++) {
        uint32_t el = 0; while (ext[i][el]) el++;
        if (n > el) { uint32_t k = 0; while (k < el && (s[n - el + k] | 32) == ext[i][k]) k++; if (k == el) return 1; }
    }
    return 0;
}
int ar_wants_save(const char *m, char *path, uint32_t cap)
{
    if (cap) path[0] = 0;
    if (!m) return 0;
    /* una ruta o un nombre de archivo en la mision */
    for (const char *p = m; *p; ) {
        while (*p == ' ' || *p == '\'' || *p == '"' || *p == '(' || *p == ',') p++;
        const char *a = p; while (*p && *p != ' ' && *p != '\'' && *p != '"' && *p != ',' && *p != ')') p++;
        if (p == a) { if (*p) p++; continue; }               /* SOMA_496_COLA: un ")" suelto dejaba este bucle girando para siempre */
        uint32_t n = (uint32_t)(p - a);
        while (n && (a[n - 1] == '.' || a[n - 1] == ':' || a[n - 1] == ';')) n--;
        int slash = 0; for (uint32_t i = 0; i < n; i++) if (a[i] == '/') slash = 1;
        if (n > 1 && ((a[0] == '/' && slash && n > 2) || is_ext(a, n))) {
            if (n > 4 && a[0] == 'h' && a[1] == 't' && a[2] == 't' && a[3] == 'p') continue;    /* un enlace no es un archivo */
            uint32_t o = 0;
            if (a[0] != '/') { const char *w = "/workspace/"; while (*w && o + 1 < cap) path[o++] = *w++; }
            for (uint32_t i = 0; i < n && o + 1 < cap; i++) path[o++] = a[i];
            if (cap) path[o] = 0;
            return 1;
        }
    }
    static const char *const save[] = { "guarda", "guardalo", "guardala", "guardalos", "guardar", "guardarlo", "guardarla", "guardame", "salva", "salvalo",
                                        "en un archivo", "en el archivo", "a un archivo", "en un fichero", "en el fichero", "en un documento de texto",
                                        "crea un archivo", "crea el archivo", "escribe un archivo", "escribelo en", "graba", "grabalo", 0 };
    return ar_any(m, save);
}

int ar_mayordomo(const char *m)
{
    static const char *const action[] = { "muestra", "mostrar", "muestrame", "lista", "listar", "listame", "busca", "buscar", "encuentra", "localiza", "crea", "crear",
                                          "lee", "leer", "elimina", "borra", "borrar", "copia", "copiar", "mueve", "renombra", "consulta", "dime", "indica",
                                          "diagnostica", "comprueba", "revisa", "cuanta", "cuanto", "cuantos", "cuantas", "show", "list", "find", "create", "read", "inspect", "how much", 0 };
    static const char *const object[] = { "ram", "memoria ram", "memoria libre", "memoria del sistema", "uso de memoria", "heap", "disco", "discos", "archivo", "archivos",
                                          "fichero", "ficheros", "carpeta", "carpetas", "directorio", "directorios", "almacenamiento", "espacio libre", "espacio en disco",
                                          "inodo", "inodos", "vfs", "ramfs", "hardware", "estado del sistema", "uptime", "disk", "file", "files", "folder", "directory", "memory", 0 };
    static const char *const writing[] = { "redacta", "redactar", "redaccion", "informe", "escribe sobre", "texto", "contenido", "sobre", "write about", "nota sobre",
                                           "poema", "cuento", "historia", "resumen", "explica", "explicame", 0 };
    int has_path = 0; for (const char *p = m; *p; p++) if (p[0] == '/' && ((p[1] | 32) == 'w' || (p[1] | 32) == 'm')) { has_path = 1; break; }
    int a = ar_any(m, action), o = ar_any(m, object) || has_path;
    if (ar_any(m, writing) && !ar_word(m, "ram") && !ar_word(m, "disco")) return 0;
    return a && o;
}

int ar_direct_ok(const char *m)
{
    if (!m || !*m) return 0;
    for (const char *p = m; *p; p++) if (*p == '/' || (p[0] == '.' && (p[1] == 's' || p[1] == 't') && (p[2] == 'o' || p[2] == 'x'))) return 0;   /* rutas, .soma, .txt */
    static const char *const tools[] = {
        /* tiempo real e internet */
        "busca", "buscar", "buscame", "investiga", "investigar", "noticias", "noticia", "ahora mismo", "actual", "actuales", "actualmente", "ultima hora",
        "ultimas", "ultimos", "precio", "precios", "cotizacion", "bolsa", "clima", "que tiempo hace", "tiempo que hace", "el tiempo en", "web", "internet",
        "pagina", "url", "enlace", "descarga", "descargar", "navegador", "resultado del partido", "quien gano",
        /* sistema y archivos */
        "archivo", "archivos", "fichero", "ficheros", "carpeta", "carpetas", "directorio", "disco", "ram", "memoria del sistema", "cpu", "procesador", "bateria",
        "wifi", "direccion ip", "ping", "ejecuta", "ejecutar", "abre", "abrir", "lanza", "instala", "comando", "terminal", "procesos", "estado del sistema",
        "informacion del sistema", "ajustes", "volumen", "brillo", "captura de pantalla", "graba", "grabar", "camara", "microfono",
        /* agentes y programas */
        "delega", "agente", "agentes", "mayordomo", "buscador", "compila", "codigo soma", "memoria de soma", "recuerda", "recuerdas",
        /* SOMA_369_OFICINA: lo que esta en el procesador de textos o en la hoja de calculo se toca con sus ordenes */
        "el documento", "al documento", "del documento", "mi documento", "este documento", "documento abierto", "procesador de textos", "hoja de calculo", "hojas de calculo", "excel",
        "celda", "celdas", "la hoja", "mi hoja", "el libro",
        /* SOMA_646_ORQUESTA: lo que hay que HACER en el equipo (agenda, contactos, alarmas, musica...): nunca una respuesta de charla */
        "recuerdame", "recordatorio", "recordatorios", "agenda", "calendario", "apunta", "apuntame", "anota", "cita", "citas", "contacto", "contactos",
        "alarma", "temporizador", "telefono de", "movil de", "reproduce", "pon musica", "ponme musica", "cancion", "renombra", "comprime",
        "descomprime", "papelera", "mis archivos", "mi unidad", 0 };
    return !ar_any(m, tools);
}

/* SOMA_288_INVESTIGA: ver agent_ruta.h */
int ar_investiga(const char *m)
{
    if (!m || !*m) return 0;
    for (const char *p = m; *p; p++) if (p[0] == '/' && p[1] != '/' && (p == m || p[-1] == ' ')) return 0;    /* una ruta del sistema */
    static const char *const no[] = { "archivo", "archivos", "fichero", "ficheros", "carpeta", "carpetas", "directorio", "disco", "pendrive", "usb",
                                      "youtube", "video", "videos", "cancion", "canciones", "musica", "memoria de soma", "en tu memoria", "recuerdas",
                                      "mis notas", "mi correo", "codigo fuente", "el codigo", "este codigo", "programa", "app", "aplicacion",
                                      "ip", "dns", "ping", "mac", "red local", "wifi", "ram", "memoria libre", "cpu", "bateria", "procesos", 0 };
    if (ar_any(m, no)) return 0;
    static const char *const si[] = { "investiga", "investigar", "investigame", "investigalo", "investigues", "haz una investigacion", "una investigacion sobre",
                                      "busca informacion", "buscame informacion", "busca info", "buscar informacion", "recopila informacion", "informate",
                                      "averigua", "averiguame", "averiguar", "ultimas noticias", "noticias de", "noticias sobre", "ultima hora de",
                                      "que se sabe de", "que se sabe sobre", "documentate", "research", "look up", 0 };
    if (ar_any(m, si)) return 2;
    static const char *const ver[] = { "busca", "buscar", "buscame", "buscalo", "buscala", "mira", "miralo", "consulta", "consultalo", "encuentra", "encuentrame", 0 };
    static const char *const red[] = { "en internet", "por internet", "en la web", "en la red", "en google", "online", "en linea", 0 };
    return ar_any(m, ver) && ar_any(m, red);
}

/* SOMA_1027_PESTANAS: ver agent_ruta.h */
static int ar_dominio(const char *m)                                 /* hay algo como renfe.com o www.aemet.es (no un archivo.txt) */
{
    for (const char *p = m; *p; p++) {
        if (*p != '.' || p == m) continue;
        int antes = 0, tras = 0; for (const char *q = p - 1; q >= m && (((*q | 32) >= 'a' && (*q | 32) <= 'z') || (*q >= '0' && *q <= '9') || *q == '-'); q--) antes++;
        const char *e = p + 1; while (((*e | 32) >= 'a' && (*e | 32) <= 'z')) { e++; tras++; }
        if (antes >= 2 && tras >= 2 && tras <= 6 && (*e == 0 || *e == ' ' || *e == '/' || *e == ',' || *e == '.' || *e == '?') && !is_ext(p - antes, (uint32_t)(e - p + antes))) return 1;
    }
    return 0;
}
int ar_navega(const char *m)
{
    if (!m || !*m) return 0;
    /* SOMA_1329_DE_CERO: "quiero que uses el navegador web para..." (o utilices, abras, con el...): dicho asi, es un encargo del navegador aunque hable de archivos */
    static const char *const con[] = { "uses", "use", "usar", "usa", "usando", "utilices", "utilice", "utilizar", "utiliza", "utilizando", "emplea", "emplees", "abras", 0 };
    static const char *const fuera[] = { "navegador de archivos", "como se usa", "como uso", "como usar", "como puedo", "como se puede", "un programa", "el programa", "una app", "una aplicacion", "codigo", "script", 0 };
    if (ar_word(m, "navegador") && ar_any(m, fuera)) return 0;
    int pal0 = 1; for (const char *p = m; *p; p++) if (*p == ' ' && p[1] && p[1] != ' ') pal0++;
    if (pal0 >= 5 && ar_word(m, "navegador") && ar_any(m, con)) return 1;
    static const char *const cero[] = { "reinicia la navegacion", "reinicia el navegador", "reinicia el contexto del navegador", "de cero en el navegador", "de cero la navegacion", "de cero con el navegador", 0 };
    if (ar_any(m, cero)) return 1;
    static const char *const no[] = { "archivo", "archivos", "fichero", "carpeta", "carpetas", "terminal", "ajustes", "mi unidad", "pendrive", "el documento", "la hoja", "codigo fuente", 0 };
    if (ar_any(m, no)) return 0;
    int pal = 1; for (const char *p = m; *p; p++) if (*p == ' ' && p[1] && p[1] != ' ') pal++;
    if (pal < 4) return 0;                                              /* "abre el navegador", "navega a marca.com": ordenes, no encargos */
    static const char *const si[] = { "navega", "navegar", "navegue", "navegues", "navegando", "con el navegador", "en el navegador", "desde el navegador", "por el navegador",
        "con el navegador web", "con tu navegador", "en tu navegador", "usa el navegador", "usando el navegador", "utiliza el navegador", "utilizando el navegador", "usar el navegador", "abre el navegador y", "abre el navegador para",
        "compara precios", "comparame precios", "comparar precios", "compara los precios", "comparame los precios", "compara el precio", "busca el mejor precio", "buscame el mejor precio",
        "abre pestanas", "abre varias pestanas", "en pestanas", "en otra pestana", "en una pestana", "en varias pestanas", "pestana nueva", "nueva pestana", 0 };
    if (ar_any(m, si)) return 1;
    static const char *const ve[] = { "entra en", "entra a", "entra al", "metete en", "ve a", "vete a", "abre", "visita", "mira en", "busca en", "mirame en", "buscame en", "consulta en", 0 };
    return ar_dominio(m) && ar_any(m, ve) && (ar_word(m, "y") || ar_word(m, "para"));   /* un sitio con nombre y algo que hacer en el */
}

/* SOMA_433_NOTICIAS_IA: ver agent_ruta.h */
int ar_noticias(const char *m)
{
    if (!m || !*m) return 0;
    for (const char *p = m; *p; p++) if (p[0] == '/' && p[1] != '/' && (p == m || p[-1] == ' ')) return 0;    /* una ruta del sistema */
    static const char *const no[] = { "archivo", "archivos", "fichero", "ficheros", "carpeta", "carpetas", "disco", "pendrive", "youtube", "video", "videos",
                                      "memoria de soma", "en tu memoria", "recuerdas", "mis notas", "correo", "correos", "email", "mail", "abre", "abrir",
                                      "guarda", "guardar", "categoria", "categorias", "ajustes", "canal rss", "fuente rss", "programa", "codigo", 0 };
    if (ar_any(m, no)) return 0;
    static const char *const marca[] = { "noticias relacionadas con", "noticias acerca de", "noticias recientes sobre", "noticias recientes de",
        "noticias actuales sobre", "noticias actuales de", "noticias actuales del", "noticias mas recientes sobre", "noticias mas recientes de",   /* SOMA_493 */
        "noticias de hoy sobre", "noticias importantes sobre", "noticias importantes de", "noticias de actualidad sobre", "noticias nuevas sobre",
        "noticias sobre", "noticias de", "noticias del", "noticia sobre", "noticias que hay sobre", "noticias que hay de", "noticias hay de",
        "noticias hay sobre", "ultima hora sobre",
        "ultima hora de", "titulares sobre", "titulares de", "novedades sobre", "news about", "news on", 0 };
    static const char *const relleno[] = { "el", "la", "los", "las", "lo", "un", "una", "hoy", "ayer", "esta", "este", "estos", "semana", "semanas", "mes",
        "meses", "ano", "ultima", "ultimas", "ultimo", "ultimos", "hora", "horas", "dia", "dias", "ahora", "mismo", "forma", "reciente", "recientes",
        "recientemente", "actualidad", "que", "hay", "de", "del", "en", "y", "por", "favor", "porfa", "manana", "tarde", "noche", "portada", "hoy en dia", 0 };
    char t[AR_MAX]; norm(m, t, sizeof t);
    int pos = -1, len = 0;
    for (int i = 0; marca[i]; i++) {
        char ph[64]; uint32_t k = norm(marca[i], ph, sizeof ph);    /* " noticias de " -> "noticias de" */
        if (k < 3) continue;
        ph[k - 1] = 0;
        for (uint32_t z = 0; t[z]; z++) if (t[z] == ' ' && t[z + 1] && match_at(t + z + 1, ph + 1) && (int)z > pos) { pos = (int)z; len = (int)k - 1; }
    }
    if (pos < 0) return 0;
    /* tiene que quedar alguna palabra que no sea de tiempo ni de relleno: "noticias de hoy" no es un tema */
    for (const char *w = t + pos + len; *w; ) {
        while (*w == ' ') w++;
        if (!*w) break;
        const char *e = w; while (*e && *e != ' ') e++;
        int rel = 0;
        for (int i = 0; relleno[i] && !rel; i++) { uint32_t k = 0; while (relleno[i][k] && w + k < e && relleno[i][k] == w[k]) k++; if (!relleno[i][k] && w + k == e) rel = 1; }
        if (!rel) return 1;
        w = e;
    }
    return 0;
}

void ar_consulta(const char *m, char *out, uint32_t cap)
{
    /* por palabras: se comparan normalizadas pero se copian las originales (con sus tildes y enes: "ano" no es "año") */
    static const char *const fuera[] = { "puedes", "podrias", "por favor", "porfa", "investiga", "investigar", "investigame", "investigalo", "haz una investigacion",
        "una investigacion", "busca", "buscar", "buscame", "buscalo", "buscala", "mira", "miralo", "consulta", "consultalo", "encuentra", "encuentrame", "averigua",
        "averiguame", "informate", "documentate", "recopila", "en internet", "por internet", "en la web", "en la red", "en google", "online", "en linea",
        "informacion", "info", "sobre", "acerca de", "que se sabe", 0 };
    enum { NW = 64 };
    const char *wa[NW]; uint32_t wl[NW]; char wn[NW][32]; int nw = 0, quita[NW];
    for (const char *p = m; *p && nw < NW; ) {
        while (*p && (*p == ' ' || *p == ',' || *p == '.' || *p == '?' || *p == '!' || *p == ':' || *p == ';' || *p == '"' || *p == '\'' ||
                      ((unsigned char)p[0] == 0xC2 && ((unsigned char)p[1] == 0xBF || (unsigned char)p[1] == 0xA1)))) p += ((unsigned char)*p == 0xC2) ? 2 : 1;
        if (!*p) break;
        const char *a = p;
        while (*p && *p != ' ' && *p != ',' && *p != '.' && *p != '?' && *p != '!' && *p != ':' && *p != ';' && *p != '"' && !((unsigned char)p[0] == 0xC2 && ((unsigned char)p[1] == 0xBF || (unsigned char)p[1] == 0xA1))) p++;
        char w[64]; uint32_t k = 0; for (const char *c = a; c < p && k + 1 < sizeof w; c++) w[k++] = *c;
        w[k] = 0;
        char n[40]; norm(w, n, sizeof n);
        uint32_t z = 0; const char *nn = n; while (*nn == ' ') nn++;
        while (nn[z] && nn[z] != ' ' && z + 1 < sizeof wn[0]) { wn[nw][z] = nn[z]; z++; }
        wn[nw][z] = 0;
        wa[nw] = a; wl[nw] = (uint32_t)(p - a); quita[nw] = 0; nw++;
    }
    for (int i = 0; fuera[i]; i++) {
        char ph[64]; norm(fuera[i], ph, sizeof ph);
        const char *f[6]; int nf = 0; static char pw[6][32];
        for (const char *c = ph; *c && nf < 6; ) { while (*c == ' ') c++; if (!*c) break; uint32_t z = 0; while (*c && *c != ' ' && z + 1 < sizeof pw[0]) pw[nf][z++] = *c++; pw[nf][z] = 0; f[nf] = pw[nf]; nf++; while (*c && *c != ' ') c++; }
        for (int k = 0; k + nf <= nw; k++) {
            int ok = 1; for (int j = 0; j < nf && ok; j++) { const char *x = wn[k + j], *y = f[j]; while (*x && *x == *y) { x++; y++; } ok = !*x && !*y; }
            if (ok) for (int j = 0; j < nf; j++) quita[k + j] = 1;
        }
    }
    int k0 = 0;
    for (;;) {                                                       /* sin articulos ni "de" sueltos al principio */
        while (k0 < nw && quita[k0]) k0++;
        if (k0 < nw) { const char *x = wn[k0]; if (!strcmp_(x, "de") || !strcmp_(x, "del") || !strcmp_(x, "el") || !strcmp_(x, "la") || !strcmp_(x, "los") || !strcmp_(x, "las") || !strcmp_(x, "que") || !strcmp_(x, "me")) { quita[k0] = 1; continue; } }
        break;
    }
    uint32_t q = 0;
    for (int k = 0; k < nw; k++) {
        if (quita[k]) continue;
        if (q && q + 1 < cap) out[q++] = ' ';
        for (uint32_t z = 0; z < wl[k] && q + 1 < cap; z++) out[q++] = wa[k][z];
    }
    while (q && (out[q - 1] == ' ' || out[q - 1] == '?')) q--;
    if (cap) out[q] = 0;
    if (!q) { while (m[q] && q + 1 < cap) { out[q] = m[q]; q++; } if (cap) out[q] = 0; }
}

/* SOMA_292_PAINT_IA: ver agent_ruta.h */
int ar_dibujo(const char *m)
{
    if (!m || !*m) return 0;
    static const char *const no[] = { "grafico", "graficos", "grafica", "graficas", "diagrama", "diagramas", "esquema", "tabla", "funcion", "curva", "plano",
        "flujo", "ascii", "svg", "codigo", "programa", "html", "latex", "documento", "informe", "presentacion", "archivo", "archivos", "fichero",
        "ficheros", "carpeta", "carpetas", "directorio", "directorios", "arbol de", "memoria", "disco",
        "como se dibuja", "como dibujar", "como se pinta", "como pintar", "como dibujo", "explica", "explicame", "ensename a", "con letras", "con texto", 0 };
    if (ar_any(m, no)) return 0;
    static const char *const verbo[] = { "dibuja", "dibujame", "dibujar", "dibujes", "pinta", "pintame", "pintar", "haz un dibujo", "hazme un dibujo",
        "crea un dibujo", "ilustra", "ilustrame", 0 };
    if (ar_word(m, "paint") && ar_any(m, verbo)) return 1;
    static const char *const solo[] = { "dibujame", "dibuja un", "dibuja una", "dibuja unos", "dibuja unas", "dibuja el", "dibuja la", "dibuja los",
        "dibuja las", "dibuja mi", "haz un dibujo", "hazme un dibujo", "crea un dibujo", "pintame un", "pintame una", "pinta un", "pinta una",
        "ilustrame", "ilustra un", "ilustra una", 0 };
    return ar_any(m, solo);
}

/* SOMA_463_PARTITURA_IA: ver agent_ruta.h */
int ar_partitura(const char *m)
{
    if (!m || !*m) return 0;
    static const char *const no[] = { "letra de", "la letra", "poema", "poesia", "explica", "explicame", "que es", "que son", "como se", "como hago",
        "ensename", "busca", "buscame", "reproduce", "pon musica", "ponme musica", "escucha", "youtube", "spotify", "radio", "playlist", "lista de reproduccion",
        "codigo", "programa que", "html", "historia de", "sobre el", "sobre la", "sobre los", "sobre las", "ensayo", "articulo", "un texto",
        "documento", "informe", "en word", "correo", "email", 0 };
    if (ar_any(m, no)) return 0;
    static const char *const verbo[] = { "crea", "creame", "compon", "componme", "componer", "escribe", "escribeme", "haz", "hazme", "genera", "generame",
        "inventa", "inventate", "inventame", "improvisa", "arregla", "armoniza", "armonizame", "quiero", "necesito", "dame", "prepara", "preparame", 0 };
    if (!ar_any(m, verbo)) return 0;
    static const char *const musica[] = { "melodia", "melodias", "partitura", "partituras", "pentagrama", "pentagramas", "compases", "un compas", "midi",
        "una pieza", "pieza musical", "una musica", "musica para", "cancion para piano", "cancion instrumental", "un vals", "una marcha", "un minueto", "un canon",
        "una fuga", "un preludio", "una sonatina", "una sonata", "una nana", "un villancico", "un himno", "un coral", "un estudio para", "una danza",
        "un tango", "un bolero", "un blues", "una giga", "una polka", "un pasodoble", "una fanfarria", "en do mayor", "en re mayor", "en mi mayor",
        "en fa mayor", "en sol mayor", "en la mayor", "en si mayor", "en do menor", "en re menor", "en mi menor", "en fa menor", "en sol menor",
        "en la menor", "en si menor", 0 };
    return ar_any(m, musica);
}

/* SOMA_295_CORREO: ver agent_ruta.h */
int ar_correo(const char *m)
{
    if (!m || !*m) return 0;
    /* "envialo" y parecidos: solo si es una frase corta (confirma el borrador del orbe) */
    { uint32_t pal = 0; int en = 0; for (const char *p = m; *p; p++) { int l = *p != ' ' && *p != ',' && *p != '.' && *p != '!'; if (l && !en) pal++; en = l; }
      static const char *const conf[] = { "envialo", "enviala", "mandalo", "mandala", "envia el correo", "envia el email", "envia el mail", "manda el correo",
                                          "manda el email", "envia el borrador", "manda el borrador", "enviar el correo", "si envialo", "si mandalo", "envialo ya", "ya puedes enviarlo", 0 };
      if (pal <= 6 && ar_any(m, conf)) return AR_CO_ENVIA; }
    static const char *const obj[] = { "correo", "correos", "email", "emails", "e-mail", "e-mails", "mail", "mails", "emilio", "emilios", "bandeja de entrada", 0 };
    if (!ar_any(m, obj)) return 0;
    static const char *const no[] = { "en internet", "por internet", "en la web", "en google", "programa", "programame", "script", "codigo", "html", "funcion",
        "que es un correo", "que es el correo", "como funciona el correo", "como funciona un correo", "explica", "explicame", "protocolo", "smtp", "imap", "pop3",
        "servidor de correo", "correo basura en", "spam en internet", 0 };
    if (ar_any(m, no)) return 0;
    static const char *const abre[] = { "abre el correo", "abre correo", "abre mi correo", "abre la app de correo", "abre la aplicacion de correo", "abre el gestor de correo",
        "abre el cliente de correo", "abre el email", "abre mi email", "abre el mail", "abreme el correo", 0 };
    if (ar_any(m, abre)) return AR_CO_ABRE;
    static const char *const busca[] = { "busca", "buscame", "busques", "encuentra", "encuentrame", "localiza", "localizame", 0 };
    if (ar_any(m, busca)) return AR_CO_BUSCA;
    static const char *const escribe[] = { "escribe", "escribeme", "escribele", "escribirle", "redacta", "redactame", "redactale", "manda", "mandale", "mandar",
        "envia", "enviale", "enviar", "prepara", "preparame", "preparale", "responde", "respondele", "responder", "contesta", "contestale", "contestar", "redactar", 0 };
    if (ar_any(m, escribe)) return AR_CO_REDACTA;
    static const char *const lee[] = { "tengo correo*", "tengo email*", "tengo mail*", "correos nuevos", "correo nuevo", "emails nuevos", "mails nuevos", "mis correos", "mi correo",
        "mis emails", "mis mails", "mi email", "bandeja de entrada", "lee", "leeme", "resume", "resumeme", "resumen", "que correos", "hay correos", "algun correo",
        "revisa", "revisame", "mira", "comprueba", "ha llegado", "han llegado", "he recibido", "me ha escrito", "sin leer", 0 };
    if (ar_any(m, lee)) return AR_CO_LEE;
    return 0;
}

/* SOMA_369_OFICINA: ver agent_ruta.h */
int ar_oficina(const char *m)
{
    if (!m || !*m) return 0;
    static const char *const no[] = { "programa", "programame", "codigo", "script", "html", "javascript", "app", "aplicacion de", "explica", "explicame",
        "que es", "que son", "como se", "como hago", "como funciona", "como puedo", "ensename", "pdf", "maqueta", "maquetar", "maquetado", "una presentacion", "la presentacion", "presentaciones", "diapositivas",
        "correo", "email", "e-mail", "mail", "en internet", "busca en", 0 };
    if (ar_any(m, no)) return 0;
    static const char *const edita[] = { "corrige", "corrigeme", "corregir", "revisa", "revisame", "mejora", "mejorame", "traduce", "traducelo", "traduceme",
        "reescribe", "reescribelo", "resume", "resumeme", "resumelo", "acorta", "acortalo", "alarga", "alargalo", "amplia", "amplialo", "formaliza", "pasalo a limpio", 0 };
    static const char *const doc_abierto[] = { "el documento", "mi documento", "este documento", "ese documento", "el documento abierto", "el texto del procesador",
        "el procesador", "lo que tengo en el procesador", "el word", "mi word", 0 };
    if (ar_any(m, edita) && ar_any(m, doc_abierto)) return AR_OF_EDITA;
    static const char *const crea[] = { "escribe", "escribeme", "redacta", "redactame", "haz", "hazme", "crea", "creame", "prepara", "preparame", "genera",
        "generame", "elabora", "elaborame", "monta", "montame", "pon", "ponme", "dame", "quiero", "necesito", 0 };
    if (!ar_any(m, crea)) return 0;
    static const char *const hoja[] = { "hoja de calculo", "hojas de calculo", "en excel", "un excel", "de excel", "el excel", "xlsx", "ods", "en una hoja",
        "una hoja con", "libro de calculo", "en la hoja", "calc", 0 };
    if (ar_any(m, hoja)) return AR_OF_HOJA;
    static const char *const texto[] = { "en word", "un word", "de word", "documento word", "docx", "odt", "procesador de textos", "en el procesador",
        "con el procesador", "libreoffice writer", "writer", "documento de texto", "en un documento", "un documento", "en documento", "como documento",
        "documento editable", 0 };
    if (ar_any(m, texto)) return AR_OF_TEXTO;
    return 0;
}

/* SOMA_437_RED: ver agent_ruta.h */
int ar_red(const char *m)
{
    if (!m || !*m) return 0;
    static const char *const no[] = { "red social", "redes sociales", "red neuronal", "redes neuronales", "programa", "codigo", "internet sobre",
                                      "noticias", "correo", 0 };
    if (ar_any(m, no)) return 0;
    static const char *const abre[] = { "abre la red local", "abreme la red local", "abre el mapa de la red", "abre el mapa de red", "mapa de mi red",
        "mapa de la red", "explorador de red", "explorador de la red", "explora mi red", "explora la red", "red local", 0 };
    static const char *const escanea[] = { "escanea mi red", "escanea la red", "analiza mi red", "analiza la red", "rastrea mi red", "busca equipos en mi red",
        "busca dispositivos en mi red", "que dispositivos hay en mi red", "que equipos hay en mi red", "que hay en mi red", "que hay conectado a mi red",
        "que hay conectado a mi wifi", "quien esta conectado a mi wifi", "quien esta conectado a mi red", "quien hay en mi red", "dispositivos conectados a mi red",
        "dispositivos conectados a mi wifi", "equipos conectados a mi red", "equipos conectados a mi wifi", "dispositivos de mi red", "equipos de mi red",
        "cuantos dispositivos hay en mi red", "cuantos equipos hay en mi red", 0 };
    if (ar_any(m, escanea)) return AR_RE_ESCANEA;
    if (ar_any(m, abre)) return AR_RE_ABRE;
    return 0;
}
/* SOMA_438_WIKIPEDIA: ver agent_ruta.h */
int ar_wiki(const char *m)
{
    if (!m || !*m) return 0;
    static const char *const no[] = { "programa", "codigo", "edita la wikipedia", "editar la wikipedia", "noticias", 0 };
    if (ar_any(m, no)) return 0;
    static const char *const abre[] = { "abre la wikipedia", "abreme la wikipedia", "abre wikipedia", "descarga la wikipedia", "descargar la wikipedia",
        "actualiza la wikipedia", "actualizar la wikipedia", 0 };
    if (ar_any(m, abre)) return AR_WI_ABRE;
    static const char *const preg[] = { "en la wikipedia", "segun la wikipedia", "de la wikipedia", "wikipedia offline", "wikipedia sin conexion",
        "wikipedia local", "con la wikipedia", "mira en la wikipedia", "consulta la wikipedia", 0 };
    if (ar_any(m, preg)) return AR_WI_PREGUNTA;
    return 0;
}

/* SOMA_497_PANTALLA: ver agent_ruta.h */
int ar_pantalla(const char *m)
{
    if (!m || !*m) return 0;
    /* SOMA_646_ORQUESTA: "haz una captura y dime que ves": captura + pregunta = mirar la pantalla (sola, "haz una captura" es la orden) */
    {
        static const char *const cap[] = { "captura", "pantallazo", "screenshot", 0 };
        static const char *const preg[] = { "y dime", "dime que", "que ves", "que hay", "que pone", "que sale", "y explica", "y explicame", "y analiza",
            "analizala", "y describe", "describela", "y lee", "leela", "y comenta", "y resume", "y mira", "mirala", "que significa", "y ayudame", 0 };
        if (ar_any(m, cap) && ar_any(m, preg)) return ar_any(m, (const char *const[]){ "como hago", "como lo hago", "ayudame", "que hago", 0 }) ? 2 : 1;
    }
    static const char *const no[] = { "captura de pantalla", "haz una captura", "hazme una captura", "graba la pantalla", "grabar la pantalla", "brillo",
        "resolucion", "apaga la pantalla", "bloquea la pantalla", "pantalla completa", "fondo de pantalla", "salvapantallas", "pantalla de bloqueo",
        "segunda pantalla", "otra pantalla", "pantalla externa", "dibuja", "dibujame", "pinta", "escribe", "redacta", "busca en internet", 0 };
    if (ar_any(m, no)) return 0;
    static const char *const directo[] = { "que hay en mi pantalla", "que hay en la pantalla", "que hay en pantalla", "que sale en pantalla",
        "que sale en la pantalla", "que sale en mi pantalla", "que estoy viendo", "que ves en mi pantalla", "que ves en la pantalla", "mira mi pantalla",
        "mira la pantalla", "mira lo que", "analiza mi pantalla", "analiza la pantalla", "analiza lo que", "describe mi pantalla",
        "describe la pantalla", "describe lo que", "explicame lo que veo", "explicame lo que estoy viendo", "explica lo que veo",
        "explica lo que estoy viendo", "lee lo que pone", "leeme lo que pone", "que pone aqui", "que dice aqui", "que significa esto",
        "que es esto", "que es eso que", 0 };
    static const char *const como[] = { "como hago esto", "como se hace esto", "como hago eso", "como lo hago aqui", "como hago aqui",
        "que hago aqui", "que hago ahora aqui", "que tengo que hacer aqui", "que tengo que pulsar", "que pulso", "donde pulso", "donde le doy",
        "donde esta el boton", "en que boton", "que boton", "como sigo aqui", "como continuo aqui", "ayudame con esto", "ayudame con esta ventana",
        "ayudame con esta aplicacion", "ayudame con este programa", "no se como hacer esto", "no se que hacer aqui", "no se usar esto",
        "como se usa esta", "como se usa este", "como uso esta", "como uso este", "como funciona esta", "como funciona este", 0 };
    static const char *const cosa[] = { "en pantalla", "en la pantalla", "en mi pantalla", "esta ventana", "esta aplicacion", "este programa",
        "este error", "este mensaje", "este aviso", "esta alerta", "este cuadro", "este grafico", "esta grafica", "esta imagen", "esta foto",
        "esta tabla", "esta pagina", "esta web", "este formulario", "este documento", "esta hoja", "este codigo", "lo que estoy viendo",
        "lo que veo", "lo que tengo delante", "lo que tengo abierto", 0 };
    static const char *const ver[] = { "mira", "mirame", "analiza", "analizame", "explica", "explicame", "describe", "describeme", "lee", "leeme",
        "resume", "resumeme", "revisa", "revisame", "traduce", "traduceme", "corrige", "comenta", "que es", "que significa", "que pone",
        "que dice", "que ves", "que hay", "que opinas de", "que te parece", "ves", "entiendes", "por que sale", "por que aparece", 0 };
    if (ar_any(m, como)) return 2;
    if (ar_any(m, directo)) return 1;
    if (ar_any(m, cosa) && ar_any(m, ver)) return 1;
    /* SOMA_646_ORQUESTA: mas formas de preguntar por lo que se ve: "que me sale", "el error que sale en la terminal", "la ventana que
     * tengo abierta", "ese icono de la barra", "que estoy mirando"... (antes solo 4 de 21 de estas iban a mirar la pantalla) */
    {
        static const char *const solo[] = { "que ves", "que ves ahi", "que estas viendo", "que estoy mirando", "que tengo delante", "que tengo abierto",
            "que es eso", "que es esto que me sale", "que me sale", "que me aparece", "que pone ahi", "que dice ahi", 0 };
        char t[160]; uint32_t n = norm(m, t, sizeof t);
        while (n && t[n - 1] == ' ') t[--n] = 0;
        const char *a = t; while (*a == ' ') a++;
        for (int k = 0; solo[k]; k++) if (!strcmp_(a, solo[k])) return 1;
        static const char *const cosa2[] = { "que tengo abierta", "que tengo abierto", "que tengo delante", "que tengo en pantalla", "que me sale",
            "que me aparece", "que me ha salido", "que me ha aparecido", "me acaba de salir", "me acaba de aparecer", "me esta saliendo",
            "que aparece en pantalla", "que aparece en la pantalla", "que sale en pantalla", "en la ventana de delante", "la ventana de delante",
            "de la barra", "este icono", "ese icono", "esa ventana", "esta ventana", "ese mensaje", "ese error", "ese aviso", "ese boton", "el error que sale",
            "el mensaje que sale", "el error que aparece", "lo que sale en la terminal", "que sale en la terminal", "en la terminal",
            "en el navegador", "en esta pestana", "lo que pone en", "lo que hay en pantalla", "lo que aparece", 0 };
        static const char *const ver2[] = { "que", "dime", "lee", "leeme", "explica", "explicame", "significa", "pone", "dice", "cuantas", "cuantos",
            "de que va", "pidiendo", "pide", "virus", "te parece", "arreglar", "arreglo", "arreglarlo", "resume", "resumeme", "traduce", "traduceme",
            "describe", "analiza", "ves", "hay", "es", "sale", "aparece", 0 };
        static const char *const no2[] = { "abre", "abreme", "abrir", "busca en", "cierra", "cierrala", "pon ", "escribe en la terminal",
            "ejecuta", "instala", "tele", "television", "agenda", "en la tele", 0 };
        if (ar_any(m, cosa2) && ar_any(m, ver2) && !ar_any(m, no2)) return ar_any(m, (const char *const[]){ "como lo arreglo", "como arreglarlo", "como se arregla", "como hago", "que hago", "donde pulso", 0 }) ? 2 : 1;
    }
    return 0;
}

/* ======================================================================================== SOMA_646_ORQUESTA: archivos */
#define AA_NW 48
struct aa_pal { const char *o; uint32_t ol; char f[64]; };   /* la palabra original (con sus mayusculas y tildes) y plegada */
static int aa_corta(const char *m, struct aa_pal *w, int max)
{
    int n = 0;
    const unsigned char *p = (const unsigned char *)m;
    while (*p && n < max) {
        /* separadores: espacio, coma, punto y coma, dos puntos, signos de pregunta y exclamacion, comillas angulares */
        while (*p == ' ' || *p == ',' || *p == ';' || *p == ':' || *p == '?' || *p == '!' || *p == '(' || *p == ')' ||
               (p[0] == 0xC2 && (p[1] == 0xBF || p[1] == 0xA1 || p[1] == 0xAB || p[1] == 0xBB))) p += (p[0] == 0xC2) ? 2 : 1;
        if (!*p) break;
        const unsigned char *a = p;
        while (*p && *p != ' ' && *p != ',' && *p != ';' && *p != '?' && *p != '!' && *p != '(' && *p != ')' &&
               !(p[0] == 0xC2 && (p[1] == 0xBF || p[1] == 0xA1 || p[1] == 0xAB || p[1] == 0xBB))) {
            if (*p == ':' && !(p[1] == '/' || (p[1] >= '0' && p[1] <= '9'))) break;
            p++;
        }
        const unsigned char *e = p;
        while (e > a && (e[-1] == '.' || e[-1] == '"' || e[-1] == '\'')) e--;    /* el punto final y las comillas de cierre */
        while (a < e && (*a == '"' || *a == '\'')) a++;
        if (e <= a) continue;
        w[n].o = (const char *)a; w[n].ol = (uint32_t)(e - a);
        char tmp[64]; uint32_t k = 0; for (const unsigned char *c = a; c < e && k + 1 < sizeof tmp; c++) tmp[k++] = (char)*c;
        tmp[k] = 0;
        char nf[80]; norm_k(tmp, nf, sizeof nf, 1);                          /* sin tildes ni signos; '*' se conserva */
        const char *s = nf; while (*s == ' ') s++;
        k = 0; while (s[k] && k + 1 < sizeof w[n].f) { w[n].f[k] = s[k]; k++; }
        while (k && w[n].f[k - 1] == ' ') k--;
        w[n].f[k] = 0;
        n++;
    }
    return n;
}
static int aa_es(const struct aa_pal *w, int i, int n, const char *const *l)
{
    if (i < 0 || i >= n) return 0;
    for (int k = 0; l[k]; k++) if (!strcmp_(w[i].f, l[k])) return 1;
    return 0;
}
static void aa_put(char *o, uint32_t cap, uint32_t *p, const char *s, uint32_t n)
{
    for (uint32_t i = 0; i < n && s[i] && *p + 1 < cap; i++) o[(*p)++] = s[i];
    if (cap) o[*p < cap ? *p : cap - 1] = 0;
}
static void aa_puts(char *o, uint32_t cap, uint32_t *p, const char *s) { aa_put(o, cap, p, s, 0xFFFFu); }

/* las carpetas de Mi unidad que se nombran sin decir "carpeta" */
static int aa_carpeta_conocida(const char *f)
{
    static const char *const k[] = { "documentos", "descargas", "imagenes", "audio", "musica", "videos", "proyectos", "escritorio",
                                     "fotos", "papelera", 0 };
    for (int i = 0; k[i]; i++) if (!strcmp_(f, k[i])) return 1;
    return 0;
}

int ar_archivos(const char *m, char *orden, uint32_t cap)
{
    if (cap) orden[0] = 0;
    if (!m || !*m) return 0;
    static const char *const no[] = { "crea", "crear", "creame", "borra", "borrar", "borrame", "elimina", "eliminar", "eliminame", "copia",
        "copiar", "copiame", "mueve", "mover", "renombra", "renombrar", "comprime", "comprimir", "descomprime", "extrae", "lee", "leer",
        "leeme", "abre", "abreme", "abrir", "resume", "resumeme", "resumir", "escribe", "escribeme", "edita", "editar", "envia", "enviame",
        "manda", "mandame", "imprime", "imprimir", "sube", "subir", "descarga", "descargar", "guarda", "guardar", "traduce", "convierte",
        "ordena", "organiza", "limpia", "vacia", "en internet", "en la web", "en google", "correo", "email", "noticias", "youtube",
        "presentacion", "en word", "en excel", "hoja de calculo", "dibuja", "programa", "codigo", "que contengan la palabra",
        "que contienen la palabra", "que hablen de", "que hable de", "que traten de", "que trate de", "sobre", "dentro del texto", 0 };
    if (ar_any(m, no)) return 0;
    static const char *const obj[] = { "archivo", "archivos", "fichero", "ficheros", "carpeta", "carpetas", "subcarpetas", "directorio",
        "directorios", "elementos", "cosas", "documentos", "fotos", "imagenes", "videos", "canciones", "pdf", "pdfs", "txt", "que hay en",
        "que tengo en", 0 };
    static const char *const ver[] = { "muestra", "muestrame", "mostrar", "ensena", "ensename", "lista", "listame", "listar", "dime",
        "dame", "que hay", "que tengo", "cuales", "cuales son", "cuantos", "cuantas", "ver", "quiero ver", "saca", "sacame", "busca",
        "buscame", "encuentra", "encuentrame", "localiza", "hay", "contiene", "tiene", "show", "list", 0 };
    if (!ar_any(m, obj) || !ar_any(m, ver)) return 0;

    static struct aa_pal w[AA_NW];
    int n = aa_corta(m, w, AA_NW);
    char carpeta[200]; carpeta[0] = 0;
    char pref[64], suf[64], cont[64]; pref[0] = suf[0] = cont[0] = 0;
    const char *ext[8]; int next = 0;
    int cuenta = ar_any(m, (const char *const[]){ "cuantos", "cuantas", "cuanto", "numero de", 0 });
    int solo_dir = 0, solo_arch = 0, rec = 0;
    if (ar_any(m, (const char *const[]){ "subcarpetas", "y sus carpetas", "en todas las carpetas", "recursivamente", "dentro de todas", "incluidas las subcarpetas", 0 })) rec = 1;
    static const char *const art[] = { "la", "el", "los", "las", "un", "una", "mi", "mis", "tu", "de", "del", "llamada", "llamado", "que", "se", "llama", 0 };
    static const char *const relleno_val[] = { "la", "las", "el", "letra", "letras", "palabra", "texto", "cadena", "caracter", "caracteres",
        "una", "un", "silaba", "prefijo", "sufijo", "extension", "nombre", "terminacion", 0 };
    /* la carpeta */
    for (int i = 0; i < n && !carpeta[0]; i++) {
        static const char *const kc[] = { "carpeta", "directorio", "subcarpeta", 0 };
        if (!aa_es(w, i, n, kc)) continue;
        int j = i + 1;
        while (j < n && aa_es(w, j, n, art)) j++;
        if (j >= n) break;
        if (!strcmp_(w[j].f, "personal") || !strcmp_(w[j].f, "principal")) { uint32_t q = 0; aa_puts(carpeta, sizeof carpeta, &q, "/usuario"); break; }
        static const char *const malo[] = { "que", "con", "donde", "y", "en", "actual", 0 };
        if (aa_es(w, j, n, malo)) continue;
        uint32_t q = 0; aa_put(carpeta, sizeof carpeta, &q, w[j].o, w[j].ol);
    }
    if (!carpeta[0]) for (int i = 0; i < n && !carpeta[0]; i++) {         /* "/usuario/Documentos", "Proyectos/web" */
        int barra = 0; for (uint32_t k = 0; k < w[i].ol; k++) if (w[i].o[k] == '/') barra = 1;
        if (barra && !(w[i].ol > 4 && w[i].o[0] == 'h' && w[i].o[1] == 't')) { uint32_t q = 0; aa_put(carpeta, sizeof carpeta, &q, w[i].o, w[i].ol); }
    }
    if (!carpeta[0]) for (int i = 1; i < n && !carpeta[0]; i++) {         /* "de Descargas", "en Documentos" */
        static const char *const pre[] = { "de", "en", "dentro", 0 };
        if (!aa_es(w, i - 1, n, pre) && !(i >= 2 && aa_es(w, i - 2, n, pre) && aa_es(w, i - 1, n, (const char *const[]){ "mi", "mis", "la", "el", "de", 0 }))) continue;
        if (aa_carpeta_conocida(w[i].f)) {
            /* "fotos"/"videos"/"documentos" pueden ser el tipo ("las fotos de Descargas"): solo es carpeta si va tras "en"/"de" y no hay otra */
            uint32_t q = 0; aa_put(carpeta, sizeof carpeta, &q, w[i].o, w[i].ol);
        }
    }
    if (!carpeta[0] && ar_any(m, (const char *const[]){ "mi unidad", "mis archivos", "mis ficheros", "mis carpetas", "todos mis archivos", 0 })) {
        uint32_t q = 0; aa_puts(carpeta, sizeof carpeta, &q, "/usuario");
    }
    /* los filtros */
    for (int i = 0; i < n; i++) {
        static const char *const vpref[] = { "empiecen", "empiezan", "empieza", "empiece", "comiencen", "comienzan", "comienza", "comience", "empezando", "comenzando", 0 };
        static const char *const vsuf[] = { "terminen", "terminan", "termina", "termine", "acaben", "acaban", "acaba", "acabe", "terminados", "acabados", "finalicen", 0 };
        static const char *const vcont[] = { "contengan", "contienen", "contiene", "contenga", "tengan", "tienen", "lleven", "llevan", "incluyan", "incluyen", 0 };
        char *dst = 0; uint32_t dcap = 0;
        if (aa_es(w, i, n, vpref)) { dst = pref; dcap = sizeof pref; }
        else if (aa_es(w, i, n, vsuf)) { dst = suf; dcap = sizeof suf; }
        else if (aa_es(w, i, n, vcont) && ar_any(m, (const char *const[]){ "nombre", "en el nombre", "su nombre", 0 })) { dst = cont; dcap = sizeof cont; }
        else if (!strcmp_(w[i].f, "cuyo") && i + 2 < n && !strcmp_(w[i + 1].f, "nombre")) {
            if (aa_es(w, i + 2, n, vpref)) { dst = pref; dcap = sizeof pref; i += 2; }
            else if (aa_es(w, i + 2, n, vsuf)) { dst = suf; dcap = sizeof suf; i += 2; }
            else if (aa_es(w, i + 2, n, vcont)) { dst = cont; dcap = sizeof cont; i += 2; }
        }
        if (!dst || dst[0]) continue;
        int j = i + 1;
        static const char *const prep[] = { "por", "con", "en", "de", 0 };
        while (j < n && (aa_es(w, j, n, prep) || aa_es(w, j, n, relleno_val) || !strcmp_(w[j].f, "su") || !strcmp_(w[j].f, "el"))) j++;
        if (j >= n) continue;
        uint32_t q = 0; aa_put(dst, dcap, &q, w[j].o, w[j].ol);
    }
    /* extensiones */
    static const char *const exts[] = { "txt", "md", "pdf", "csv", "doc", "docx", "odt", "xls", "xlsx", "ods", "ppt", "pptx", "pres", "jpg", "jpeg",
        "png", "gif", "bmp", "webp", "mp3", "flac", "ogg", "wav", "mp4", "mkv", "webm", "avi", "mov", "html", "htm", "css", "js", "py", "c",
        "h", "json", "log", "zip", "rar", "7z", "tar", "gz", "iso", "abc", "soma", "tex", "svg", 0 };
    for (int i = 0; i < n && next < 8; i++) {
        const char *f = w[i].f;
        int punto = w[i].o[0] == '.' || (w[i].ol > 1 && w[i].o[0] == '*' && w[i].o[1] == '.');
        int ok = 0; for (int k = 0; exts[k]; k++) if (!strcmp_(f, exts[k]) || (f[0] == '*' && !strcmp_(f + 1, exts[k]))) ok = 1;
        if (!ok) continue;
        if (!strcmp_(f, "c") || !strcmp_(f, "h") || !strcmp_(f, "md") || !strcmp_(f, "abc")) {   /* "por la c": una letra, no una extension */
            if (!punto && !(i > 0 && (!strcmp_(w[i - 1].f, "extension") || !strcmp_(w[i - 1].f, "archivos") || !strcmp_(w[i - 1].f, "ficheros") || !strcmp_(w[i - 1].f, "los")))) continue;
        }
        /* si la palabra ya es el valor de un filtro ("que acaben en log") no es una extension aparte */
        int ya = 0; uint32_t k2 = 0;
        if (suf[0]) { char sf[64]; norm(suf, sf, sizeof sf); while (sf[k2] == ' ') k2++; const char *a = sf + k2, *b = f; while (*a && *a == *b) { a++; b++; } if ((!*a || *a == ' ') && !*b) ya = 1; }
        if (ya) continue;
        if (pref[0]) { char pf[64]; norm(pref, pf, sizeof pf); const char *a = pf; while (*a == ' ') a++; const char *b = f; while (*a && *a == *b) { a++; b++; } if ((!*a || *a == ' ') && !*b) continue; }
        int rep = 0; for (int k = 0; k < next; k++) if (!strcmp_(ext[k], f[0] == '*' ? f + 1 : f)) rep = 1;
        if (!rep) ext[next++] = f[0] == '*' ? f + 1 : f;
    }
    if (!next) {
        if (ar_any(m, (const char *const[]){ "de texto", "archivos de texto", "ficheros de texto", "textos", 0 })) { ext[next++] = "txt"; ext[next++] = "md"; }
        else if (ar_any(m, (const char *const[]){ "fotos", "imagenes", "fotografias", "imagen", 0 }) && strcmp_(carpeta, "Fotos") && strcmp_(carpeta, "Imagenes")) {
            int es_carpeta = 0; char cf[64]; norm(carpeta, cf, sizeof cf);
            if (ar_word(cf, "imagenes") || ar_word(cf, "fotos")) es_carpeta = 1;
            if (!es_carpeta) { ext[next++] = "jpg"; ext[next++] = "jpeg"; ext[next++] = "png"; ext[next++] = "gif"; ext[next++] = "bmp"; ext[next++] = "webp"; }
        } else if (ar_any(m, (const char *const[]){ "canciones", "musica", "audios", 0 })) {
            char cf[64]; norm(carpeta, cf, sizeof cf);
            if (!ar_word(cf, "audio") && !ar_word(cf, "musica")) { ext[next++] = "mp3"; ext[next++] = "flac"; ext[next++] = "ogg"; ext[next++] = "wav"; ext[next++] = "m4a"; }
        } else if (ar_any(m, (const char *const[]){ "videos", "peliculas", 0 })) {
            char cf[64]; norm(carpeta, cf, sizeof cf);
            if (!ar_word(cf, "videos")) { ext[next++] = "mp4"; ext[next++] = "mkv"; ext[next++] = "webm"; ext[next++] = "avi"; ext[next++] = "mov"; }
        }
    }
    if (ar_any(m, (const char *const[]){ "solo carpetas", "solo las carpetas", "que carpetas", "las carpetas", "subcarpetas hay", "cuantas carpetas", 0 })) solo_dir = 1;
    else if (ar_any(m, (const char *const[]){ "solo archivos", "solo los archivos", "solo ficheros", 0 })) solo_arch = 1;
    int filtro = pref[0] || suf[0] || cont[0] || next;
    if (!carpeta[0] && !filtro && !solo_dir) return 0;                      /* "muestrame archivos": demasiado vago */
    if (!carpeta[0]) {
        /* sin carpeta: toda Mi unidad (con subcarpetas) si hay filtro y se habla de archivos */
        if (!ar_any(m, (const char *const[]){ "archivo", "archivos", "fichero", "ficheros", "fotos", "imagenes", "videos", "canciones", "pdf", "pdfs", "txt", 0 })) return 0;
        uint32_t q = 0; aa_puts(carpeta, sizeof carpeta, &q, "/usuario"); rec = 1;
    }
    /* el patron */
    char pat[200]; uint32_t q = 0; pat[0] = 0;
    int nalt = next ? next : 1;
    for (int a = 0; a < nalt; a++) {
        if (a) aa_puts(pat, sizeof pat, &q, ",");
        if (pref[0]) aa_puts(pat, sizeof pat, &q, pref);
        if (pref[0] || cont[0] || suf[0] || next) aa_puts(pat, sizeof pat, &q, "*");
        if (cont[0]) { aa_puts(pat, sizeof pat, &q, cont); aa_puts(pat, sizeof pat, &q, "*"); }
        if (suf[0] && !next) aa_puts(pat, sizeof pat, &q, suf);
        if (next) {
            if (suf[0]) aa_puts(pat, sizeof pat, &q, suf);
            aa_puts(pat, sizeof pat, &q, "."); aa_puts(pat, sizeof pat, &q, ext[a]);
        }
    }
    /* "*.txt" ya lleva el punto; "que acaben en .log" -> "*.log" */
    for (uint32_t i = 0; pat[i]; i++) if (pat[i] == '.' && pat[i + 1] == '.') { for (uint32_t k = i; pat[k]; k++) pat[k] = pat[k + 1]; }
    for (uint32_t i = 0; pat[i]; i++) if (pat[i] == '*' && pat[i + 1] == '*') { for (uint32_t k = i; pat[k]; k++) pat[k] = pat[k + 1]; i--; }
    uint32_t o = 0;
    aa_puts(orden, cap, &o, "listar ");
    /* una carpeta con espacios va entre comillas */
    int esp = 0; for (uint32_t i = 0; carpeta[i]; i++) if (carpeta[i] == ' ') esp = 1;
    if (esp) aa_puts(orden, cap, &o, "\"");
    aa_puts(orden, cap, &o, carpeta);
    if (esp) aa_puts(orden, cap, &o, "\"");
    if (pat[0]) { aa_puts(orden, cap, &o, " "); aa_puts(orden, cap, &o, pat); }
    if (cuenta) aa_puts(orden, cap, &o, " -c");
    if (solo_dir) aa_puts(orden, cap, &o, " -d");
    if (solo_arch) aa_puts(orden, cap, &o, " -f");
    if (rec) aa_puts(orden, cap, &o, " -r");
    return 1;
}

/* SOMA_646_ORQUESTA: ver agent_ruta.h. Una frase: al menos dos palabras con letras, o una pregunta, o un saludo. */
int ar_es_frase(const char *l)
{
    if (!l) return 0;
    while (*l == ' ') l++;
    if (!*l) return 0;
    int pal = 0, en = 0, letras = 0, raros = 0;
    for (const unsigned char *p = (const unsigned char *)l; *p; p++) {
        int es = *p != ' ';
        if (es && !en) pal++;
        en = es;
        if ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || *p >= 0x80) letras++;
        if (*p == '|' || *p == '>' || *p == '<' || *p == '=' || *p == '{' || *p == '}' || *p == '$' || *p == '`') raros++;
    }
    if (raros) return 0;
    if (!letras) return 0;
    static const char *const sal[] = { "hola", "buenas", "buenos dias", "buenas tardes", "buenas noches", "gracias", "ayuda", "ayudame", 0 };
    uint32_t L = 0; while (l[L]) L++;
    while (L && l[L - 1] == ' ') L--;
    if (pal == 1) return ar_any(l, sal) || (L > 1 && l[L - 1] == '?');
    return pal >= 2;
}

/* SOMA_646_ORQUESTA: ver agent_ruta.h (ar_accion_archivo) */
static void aa_junta(const struct aa_pal *w, int i, int j, char *o, uint32_t cap)    /* palabras [i, j) en su forma original */
{
    uint32_t q = 0; if (cap) o[0] = 0;
    for (int k = i; k < j; k++) { if (q) aa_puts(o, cap, &q, " "); aa_put(o, cap, &q, w[k].o, w[k].ol); }
}
static int aa_pos(const struct aa_pal *w, int n, int desde, const char *const *l)   /* primera palabra de la lista desde `desde` */
{
    for (int i = desde; i < n; i++) if (aa_es(w, i, n, l)) return i;
    return -1;
}
static int aa_pos_ult(const struct aa_pal *w, int n, int desde, const char *const *l)
{
    int r = -1; for (int i = desde; i < n; i++) if (aa_es(w, i, n, l)) r = i;
    return r;
}
/* salta articulos y "el archivo", "la carpeta", "el documento"... */
static int aa_salta_det(const struct aa_pal *w, int n, int i)
{
    static const char *const det[] = { "el", "la", "los", "las", "un", "una", "mi", "mis", "este", "esta", "ese", "esa", "de", "del", "al", 0 };
    static const char *const cosa[] = { "archivo", "fichero", "documento", "carpeta", "directorio", "nota", "texto", "llamado", "llamada", "que", "se", "llama",
                                        "nuevo", "nueva", "con", "nombre", 0 };
    while (i < n && (aa_es(w, i, n, det) || aa_es(w, i, n, cosa))) i++;
    return i;
}
static int aa_tiene_ext(const struct aa_pal *x)
{
    for (uint32_t k = 1; k + 1 < x->ol; k++) if (x->o[k] == '.' && x->o[k + 1] != '.') return 1;
    return 0;
}
int ar_accion_archivo(const char *m, struct ar_accion *q)
{
    q->op = AR_AA_NADA; q->a[0] = q->b[0] = q->formato[0] = 0;
    if (!m || !*m) return 0;
    static const char *const fuera[] = { "en internet", "en la web", "en google", "correo", "email", "youtube", "presentacion", "en word", "en excel",
        "hoja de calculo", "dibuja", "partitura", "noticias", "programa que", "codigo", 0 };
    if (ar_any(m, fuera)) return 0;
    if (ar_pantalla(m)) return 0;                     /* "de que va el documento que tengo abierto": se mira la pantalla */
    static struct aa_pal w[AA_NW];
    int n = aa_corta(m, w, AA_NW);
    if (n < 2) return 0;
    int i0 = 0;
    static const char *const cortesia[] = { "por", "favor", "porfa", "puedes", "podrias", "quiero", "que", "me", "soma", "oye", "hola", "necesito", 0 };
    while (i0 < n - 1 && aa_es(w, i0, n, cortesia)) i0++;
    const char *v = w[i0].f;
    int hay_cosa = ar_any(m, (const char *const[]){ "archivo", "archivos", "fichero", "ficheros", "documento", "documentos", "carpeta", "carpetas", "directorio", "nota", "notas", "apuntes", 0 });
    int ext = 0; for (int i = 0; i < n; i++) if (aa_tiene_ext(&w[i])) ext = 1;

    /* --- buscar por lo que contiene: "busca el archivo que habla de la paella", "donde tengo el documento sobre el banco" */
    {
        static const char *const vb[] = { "busca", "buscame", "buscar", "encuentra", "encuentrame", "localiza", "localizame", "donde", "dime", 0 };
        static const char *const sobre[] = { "habla", "hable", "hablan", "hablen", "trata", "trate", "tratan", "traten", "sobre", "contiene", "contenga", "contengan",
                                             "contienen", "menciona", "mencione", "acerca", "palabra", "palabras", "pone", "ponga", 0 };
        if (aa_es(w, i0, n, vb) && hay_cosa) {
            int k = aa_pos(w, n, i0 + 1, sobre);
            if (k > 0) {
                int j = k + 1;
                static const char *const sl[] = { "de", "del", "sobre", "acerca", "la", "el", "las", "los", "palabra", "palabras", "texto", "que", "pone", 0 };
                while (j < n && aa_es(w, j, n, sl)) j++;
                if (j < n) { aa_junta(w, j, n, q->a, sizeof q->a); q->op = AR_AA_BUSCA; return 1; }
            }
            static const char *const en_mis[] = { "en mis archivos", "en mi unidad", "en mis documentos", "entre mis archivos", 0 };
            if (ar_any(m, en_mis)) {
                int j = i0 + 1; while (j < n && (aa_es(w, j, n, (const char *const[]){ "en", "mis", "mi", "archivos", "unidad", "documentos", "entre", 0 }))) j++;
                int e = n;
                for (int t = j; t < n; t++) if (!strcmp_(w[t].f, "en") && t + 1 < n && (!strcmp_(w[t + 1].f, "mis") || !strcmp_(w[t + 1].f, "mi"))) { e = t; break; }
                if (j < e) { aa_junta(w, j, e, q->a, sizeof q->a); q->op = AR_AA_BUSCA; return 1; }
            }
        }
    }
    /* --- crear una carpeta */
    {
        static const char *const vc[] = { "crea", "creame", "crear", "haz", "hazme", "hacer", "genera", "anade", 0 };
        static const char *const kc[] = { "carpeta", "directorio", 0 };
        int kp = aa_pos(w, n, i0, kc);
        if (aa_es(w, i0, n, vc) && kp > i0 && kp <= i0 + 3) {
            int j = kp + 1;
            static const char *const ll[] = { "nueva", "nuevo", "llamada", "llamado", "que", "se", "llame", "de", "con", "el", "nombre", "titulada", 0 };
            while (j < n && aa_es(w, j, n, ll)) j++;
            static const char *const en[] = { "en", "dentro", 0 };
            int e = aa_pos(w, n, j, en);
            if (e < 0) e = n;
            if (j >= e) return 0;
            aa_junta(w, j, e, q->a, sizeof q->a);
            if (e < n) { int k = aa_salta_det(w, n, e + 1); if (k < n && !strcmp_(w[k].f, "de")) k++; k = aa_salta_det(w, n, k); if (k < n) aa_junta(w, k, n, q->b, sizeof q->b); }
            q->op = AR_AA_CARPETA; return 1;
        }
    }
    /* --- renombrar, mover, copiar */
    {
        static const char *const vr[] = { "renombra", "renombrame", "renombrar", 0 };
        static const char *const vm[] = { "mueve", "mueveme", "mover", "lleva", "llevate", "pasa", "pasame", 0 };
        static const char *const vcp[] = { "copia", "copiame", "copiar", "duplica", 0 };
        int op = aa_es(w, i0, n, vr) ? AR_AA_RENOMBRA : aa_es(w, i0, n, vm) ? AR_AA_MUEVE : aa_es(w, i0, n, vcp) ? AR_AA_COPIA : 0;
        int ia = i0 + 1;
        if (!op && (!strcmp_(v, "cambia") || !strcmp_(v, "cambiale")) && i0 + 2 < n && !strcmp_(w[i0 + 2].f, "nombre")) {   /* "cambia el nombre de X a Y" */
            op = AR_AA_RENOMBRA; ia = i0 + 3;
        }
        if (op && !hay_cosa && !ext && n >= 3 && aa_carpeta_conocida(w[n - 1].f)) hay_cosa = 1;   /* "copia la receta a Proyectos" */
        if (op && (hay_cosa || ext)) {
            int a0 = aa_salta_det(w, n, ia);
            int sep = -1;
            if (op == AR_AA_RENOMBRA) sep = aa_pos_ult(w, n, a0 + 1, (const char *const[]){ "a", "como", "por", "para", 0 });
            else {
                int kc = aa_pos_ult(w, n, a0 + 1, (const char *const[]){ "carpeta", "directorio", 0 });
                if (kc > 0) { sep = kc; while (sep > a0 && aa_es(w, sep - 1, n, (const char *const[]){ "la", "el", "a", "en", "dentro", "de", "hacia", "al", 0 })) sep--; }
                else sep = aa_pos_ult(w, n, a0 + 1, (const char *const[]){ "a", "en", "al", "hacia", 0 });
            }
            if (sep <= a0 || sep >= n - 1) return 0;
            aa_junta(w, a0, sep, q->a, sizeof q->a);
            int b0 = sep;
            static const char *const sb[] = { "a", "como", "por", "para", "que", "se", "llame", "en", "al", "hacia", "dentro", "de", "la", "el", "carpeta", "directorio",
                                              "nombre", "nuevo", 0 };
            while (b0 < n && aa_es(w, b0, n, sb)) b0++;
            if (b0 >= n) return 0;
            aa_junta(w, b0, n, q->b, sizeof q->b);
            q->op = op; return 1;
        }
    }
    /* --- borrar (a la Papelera) */
    {
        static const char *const vd[] = { "borra", "borrame", "borrar", "elimina", "eliminame", "eliminar", "tira", "quita", 0 };
        if (aa_es(w, i0, n, vd) && (hay_cosa || ext) && !ar_any(m, (const char *const[]){ "papelera vacia", "vacia la papelera", "la cita", "el evento", "contacto", "correo", 0 })) {
            /* SOMA_671_CONFIRMA: "para siempre", "definitivamente"...: sin Papelera (se pregunta antes) */
            static const char *const pm[] = { "para", "siempre", "definitivamente", "permanentemente", "del", "todo", "sin", "papelera", "pasar", "por", 0 };
            int perm = ar_any(m, (const char *const[]){ "para siempre", "definitivamente", "permanentemente", "del todo", "sin papelera", "sin pasar por la papelera", 0 });
            int a0 = aa_salta_det(w, n, i0 + 1);
            while (perm && a0 < n && aa_es(w, a0, n, pm)) a0 = aa_salta_det(w, n, a0 + 1);
            int e = aa_pos(w, n, a0 + 1, (const char *const[]){ "de", "del", "en", 0 });
            if (perm) { int e2 = aa_pos(w, n, a0 + 1, (const char *const[]){ "para", "definitivamente", "permanentemente", "sin", 0 });
                        if (e2 > a0) { n = e2; e = aa_pos(w, n, a0 + 1, (const char *const[]){ "de", "del", "en", 0 }); }
                        if (e > a0 && e + 1 < n && !strcmp_(w[e + 1].f, "todo")) { n = e; e = -1; }
                        uint32_t z = 0; aa_puts(q->formato, sizeof q->formato, &z, "siempre"); }
            /* "borra el archivo aviso.log de Descargas": la carpeta va aparte (b) */
            if (e > a0 && e + 1 < n) { int k = aa_salta_det(w, n, e + 1); if (k < n) aa_junta(w, k, n, q->b, sizeof q->b); }
            else e = n;
            if (a0 >= e) return 0;
            aa_junta(w, a0, e, q->a, sizeof q->a);
            q->op = AR_AA_BORRA; return 1;
        }
    }
    /* --- comprimir */
    {
        static const char *const vz[] = { "comprime", "comprimeme", "comprimir", "empaqueta", "zipea", 0 };
        int hz = aa_es(w, i0, n, vz) || (ar_any(m, (const char *const[]){ "haz un zip", "hazme un zip", "crea un zip", "haz un archivo zip", 0 }) );
        if (hz) {
            int a0 = aa_es(w, i0, n, vz) ? i0 + 1 : aa_pos(w, n, i0, (const char *const[]){ "zip", 0 }) + 1;
            a0 = aa_salta_det(w, n, a0);
            int e = aa_pos(w, n, a0 + 1, (const char *const[]){ "en", "como", "a", "con", 0 });
            if (e < 0) e = n;
            if (a0 >= e) return 0;
            aa_junta(w, a0, e, q->a, sizeof q->a);
            const char *fm = "zip";
            if (ar_any(m, (const char *const[]){ "tar gz", "tar.gz", "tgz", 0 })) fm = "tar.gz";
            else if (ar_word(m, "tar")) fm = "tar";
            uint32_t z = 0; aa_puts(q->formato, sizeof q->formato, &z, fm);
            q->op = AR_AA_COMPRIME; return 1;
        }
    }
    /* --- leer, o hacer algo con lo que dice (resumir, traducir, corregir, explicar...) */
    {
        static const char *const vl[] = { "lee", "leeme", "leer", "muestrame", "muestra", "ensename", "ensena", "abre", "abreme", 0 };
        static const char *const vi[] = { "resume", "resumeme", "resumir", "explica", "explicame", "traduce", "traduceme", "corrige", "corrigeme", "revisa",
                                          "revisame", "analiza", "analizame", "comenta", "valora", "mejora", "que dice", "que pone", "de que trata", "de que va", 0 };
        int es_l = aa_es(w, i0, n, vl), es_i = aa_es(w, i0, n, vi) || ar_any(m, (const char *const[]){ "que dice", "que pone", "de que trata", "de que va", 0 });
        /* SOMA_678_DIARIO: "lee la receta de la paella", "resume el acta de la reunion": sin extension ni "archivo"; se prueba
         * con lo que sigue al verbo y, si no hay ningun archivo asi, sigue el camino de siempre (formato "suave") */
        if ((aa_es(w, i0, n, (const char *const[]){ "lee", "leeme", "leer", 0 }) || es_i) && !ext && i0 + 2 < n + 1
            && !ar_any(m, (const char *const[]){ "el archivo", "el fichero", "el documento", "la nota", "mis apuntes", "el contenido de", "pantalla", "correo", "web", "pagina", "noticias", 0 })) {
            int a = aa_salta_det(w, n, i0 + 1);
            if (es_i && !aa_es(w, i0, n, vi)) a = n;                       /* "que dice X": no */
            if (a < n) {
                int e = aa_pos(w, n, a + 1, (const char *const[]){ "y", "en", "al", "para", 0 });
                aa_junta(w, a, e > a ? e : n, q->a, sizeof q->a);
                uint32_t z = 0; aa_puts(q->formato, sizeof q->formato, &z, "suave");
                q->op = es_i ? AR_AA_IA : AR_AA_LEE; return 1;
            }
        }
        if ((es_l || es_i) && (ext || ar_any(m, (const char *const[]){ "el archivo", "el fichero", "el documento", "la nota", "mis apuntes", "el contenido de", 0 }))) {
            if (es_l && (!strcmp_(v, "abre") || !strcmp_(v, "abreme")) && !ar_any(m, (const char *const[]){ "contenido", 0 })) return 0;   /* abrir: la aplicacion */
            if (es_l && !ext && !ar_any(m, (const char *const[]){ "contenido", "el archivo", "el fichero", "el documento", "la nota", 0 })) return 0;
            /* lo nombrado: la palabra con extension, o lo que va tras "archivo"/"documento" */
            int a = -1, e = n;
            for (int i = i0; i < n; i++) if (aa_tiene_ext(&w[i])) { a = i; e = i + 1; break; }
            if (a < 0) {
                int k = aa_pos(w, n, i0, (const char *const[]){ "archivo", "fichero", "documento", "nota", "apuntes", 0 });
                if (k < 0) return 0;
                a = aa_salta_det(w, n, k + 1);
                if (!strcmp_(w[k].f, "apuntes")) a = k;
                int z = aa_pos(w, n, a + 1, (const char *const[]){ "y", "en", "al", "para", 0 });
                e = z > a ? z : n;
            }
            if (a >= n || a >= e) return 0;
            aa_junta(w, a, e, q->a, sizeof q->a);
            q->op = es_i ? AR_AA_IA : AR_AA_LEE; return 1;
        }
    }
    return 0;
}

/* SOMA_646_ORQUESTA: ver agent_ruta.h (ar_compuesta) */
int ar_compuesta(const char *m)
{
    if (!m || !*m) return 0;
    static const char *const tarea[] = { "haz", "hazme", "hacer", "crea", "creame", "crear", "prepara", "preparame", "genera", "generame", "escribe",
        "escribeme", "escribele", "redacta", "redactame", "manda", "mandame", "mandale", "envia", "enviame", "enviale", "envialo", "enviala",
        "mandalo", "mandala", "resume", "resumeme", "resumelo", "traduce", "traduceme", "traducelo", "dibuja", "dibujame", "compon", "componme",
        "apunta", "apuntame", "anota", "recuerdame", "muestra", "muestrame", "ensename", "dime", "lista", "listame", "investiga", "busca", "buscame",
        "lee", "leeme", "copia", "mueve", "borra", "comprime", "convierte", "conviertelo", "pasalo", "calcula", "explica", "explicame", "monta", "montame",
        "mira", "mirame", "fijate", "apuntalo", "apuntala", "anotalo", "anotala", "averigua", 0 };
    /* tras mirar, leer o buscar algo, "y guardalo" es otra tarea (escribir un archivo), no la misma */
    static const char *const obtener[] = { "mira", "mirame", "fijate", "lee", "leeme", "busca", "buscame", "investiga", "averigua", 0 };
    static const char *const misma[] = { "guarda", "guardalo", "guardala", "guardalos", "guardame", "abre", "abrelo", "abrela", "abremelo", "ponlo",
        "ponla", "dejalo", "dejala", "pasamelo",
        "dime", "cuentame", "explicame", "describe", "describeme", 0 };   /* "...y dime que ves": es la respuesta, no otra tarea */
    static struct aa_pal w[AA_NW];
    int n = aa_corta(m, w, AA_NW);
    int antes = 0, obt = 0;
    for (int i = 0; i < n; i++) {
        if (aa_es(w, i, n, tarea)) { if (!antes) { antes = 1; obt = aa_es(w, i, n, obtener); continue; } }
        if (!antes || strcmp_(w[i].f, "y") || i + 1 >= n) continue;
        int j = i + 1;
        static const char *const rel[] = { "luego", "despues", "tambien", "ademas", "a", "continuacion", "encima", "me", "le", "por", "ultimo", "con", "eso", "lo", "que", "encuentres", 0 };
        while (j < n && aa_es(w, j, n, rel) && !aa_es(w, j, n, tarea)) j++;
        if (j >= n) break;
        if (aa_es(w, j, n, misma)) { if (obt && strncmp_(w[j].f, "guard", 5) == 0) return 1; continue; }
        if (aa_es(w, j, n, tarea)) return 1;
        /* con pronombres pegados: "resumemelas", "traducemelo", "enviaselo", "mandaselo" */
        static const char *const raiz[] = { "resum", "traduc", "envia", "mandal", "mandas", "mandam", "escribe", "redact", "dibuj", "prepar", "conviert",
                                            "apunt", "anot", 0 };
        for (int k = 0; raiz[k]; k++) { const char *a = raiz[k], *b = w[j].f; while (*a && *a == *b) { a++; b++; } if (!*a) return 1; }
    }
    return 0;
}

/* SOMA_646_ORQUESTA: ver agent_ruta.h (ar_frase_tras_orden) */
int ar_frase_tras_orden(const char *l)
{
    if (!l || !ar_es_frase(l)) return 0;
    {   const char *z = l; while (*z && *z != ' ') z++; while (*z == ' ') z++;
        if (*z == '"' || *z == '\'' || *z == '+' || *z == '-' || *z == '$' || *z == '%') return 0; }   /* SOMA_671: comillas = argumento; 687: +formato, -opcion, $VAR */
    static struct aa_pal w[AA_NW];
    int n = aa_corta(l, w, AA_NW);
    if (n < 3) return 0;
    static const char *const det[] = { "el", "la", "los", "las", "un", "una", "unos", "unas", "mi", "mis", "tu", "tus", "su", "sus", "de", "del", "al", "a",
        "que", "todos", "todas", "este", "esta", "estos", "estas", "ese", "esa", "lo", "le", "les", "me", "con", "para", "por", "sobre", "en", 0 };
    for (uint32_t k = 0; k < w[1].ol; k++) if (w[1].o[k] == '/' || w[1].o[k] == '-' || w[1].o[k] == '.') return 0;   /* ruta, opcion o archivo */
    return aa_es(w, 1, n, det);
}
