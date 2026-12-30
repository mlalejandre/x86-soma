/* horizonte_catalogo.h: SOMA_472_HZ_CAMPO: catalogo de lo que se puede abrir desde el campo «¿Que quieres hacer?» y busqueda
 * determinista (sin IA, sin memoria dinamica, siempre en el mismo orden). Logica pura: prueba del anfitrion en
 * tests/test_hz_catalogo_472.c, que comprueba ademas que hay una entrada por cada aplicacion del inventario del escritorio.
 *
 * Cada entrada se une con her_dock_items por la etiqueta (clave), que es tambien la clave de /etc/escritorio.conf y no cambia.
 * El nombre es el que ve la persona; los alias recogen el nombre de antes, nombres en ingles y los de otros sistemas; los verbos,
 * lo que se quiere hacer. La orden es la de la consola que abre lo mismo (solo si existe de verdad; si no, vacia). */
#ifndef HORIZONTE_CATALOGO_H
#define HORIZONTE_CATALOGO_H
#include <stdint.h>

enum {                                   /* categorias de Inicio (una aplicacion puede estar en varias) */
    HZC_ESCRIBIR = 1, HZC_INTERNET = 2, HZC_COMUNICAR = 4, HZC_MIS_COSAS = 8,
    HZC_MUSICA = 16, HZC_CREAR = 32, HZC_APRENDER = 64, HZC_EQUIPO = 128
};
#define HZC_N 8

struct hz_cat { const char *clave, *nombre, *alias, *verbos, *orden; uint8_t cat; };

/* Una por cada icono del escritorio, en el mismo orden que her_dock_items. */
static const struct hz_cat hz_catalogo[] = {
    { "SOMA", "Hablar con SOMA", "soma chat agente asistente ia ayudante preguntar conversacion", "preguntar hablar pedir ayuda", "", HZC_COMUNICAR },
    { "TERM", "Terminal", "term terminal consola shell cmd bash linea de ordenes simbolo del sistema", "ordenes programar", "terminal", HZC_EQUIPO },
    { "WEB", "Internet", "web navegador internet chrome firefox safari edge explorador paginas", "navegar buscar leer", "navegador", HZC_INTERNET },
    { "FILES", "Mis archivos", "files archivos ficheros carpetas explorador finder documentos mis cosas", "guardar buscar ordenar copiar", "archivos", HZC_MIS_COSAS },
    { "IMG", "Fotos e im\303\241genes", "img imagenes fotos visor galeria", "ver mirar", "imagen", HZC_MIS_COSAS | HZC_MUSICA },
    { "NOTES", "Notas", "notes notas bloc de notas notepad apuntes texto", "apuntar escribir anotar", "", HZC_ESCRIBIR },
    { "MEM", "Memoria de SOMA", "mem memoria recuerdos agentmem", "recordar", "memview", HZC_EQUIPO },
    { "LAYOUT", "Maquetador", "layout maquetador latex pdf maqueta", "maquetar componer imprimir", "", HZC_ESCRIBIR | HZC_CREAR },
    { "CODER", "Programar", "coder programador editor de codigo ide studio python c javascript", "programar codigo", "coder", HZC_CREAR | HZC_EQUIPO },
    { "PAINT", "Dibujar", "paint pintar dibujo lienzo", "dibujar pintar", "paint", HZC_CREAR },
    { "AGENTES", "Agentes", "agentes misiones especialistas", "delegar", "agentes", HZC_EQUIPO },
    { "MEDIA", "M\303\272sica y v\303\255deo", "media reproductor musica video peliculas canciones audio", "escuchar ver reproducir", "media", HZC_MUSICA },
    { "PDF", "Lector de PDF", "pdf lector acrobat documentos", "leer", "pdf", HZC_MIS_COSAS | HZC_APRENDER },
    { "MONITOR", "Monitor del sistema", "monitor sistema procesos rendimiento administrador de tareas", "vigilar", "monitor", HZC_EQUIPO },
    { "GRABAR", "Grabadora", "grabar grabadora microfono voz audio", "grabar", "grabadora", HZC_MUSICA | HZC_CREAR },
    { "CAMARA", "C\303\241mara", "camara webcam foto selfie", "hacer fotos", "camara", HZC_MUSICA | HZC_CREAR },
    { "CAPTURA", "Captura de pantalla", "captura pantallazo grabar pantalla screenshot", "capturar", "captura", HZC_CREAR | HZC_EQUIPO },
    { "AJUSTES", "Ajustes", "ajustes configuracion preferencias opciones panel de control settings", "configurar cambiar", "ajustes", HZC_EQUIPO },
    { "YOUTUBE", "YouTube", "youtube videos", "ver escuchar", "youtube", HZC_MUSICA | HZC_INTERNET },
    { "AGENDA", "Calendario", "agenda calendario citas eventos fechas", "planificar recordar", "agenda", HZC_COMUNICAR },
    { "CORREO", "Correo", "correo email mail gmail outlook mensajes", "escribir enviar leer", "correo", HZC_COMUNICAR | HZC_ESCRIBIR },
    { "DISCOS", "Discos", "discos particiones formatear usb pendrive", "formatear", "discos", HZC_EQUIPO },
    { "NOTICIAS", "Noticias", "noticias periodico prensa titulares", "leer informarse", "noticias", HZC_INTERNET | HZC_APRENDER },
    { "CONTACTOS", "Contactos", "contactos libreta agenda de contactos personas", "llamar escribir", "contactos", HZC_COMUNICAR },
    { "HOJA", "Hoja de c\303\241lculo", "hoja hoja de calculo excel tabla numbers cuentas", "calcular sumar", "hoja", HZC_ESCRIBIR | HZC_CREAR },
    { "TEXTOS", "Procesador de textos", "textos documento word escritor carta informe pages", "escribir redactar", "textos", HZC_ESCRIBIR },
    { "SSH", "SSH", "ssh servidor remoto conexion remota", "conectar", "ssh", HZC_EQUIPO | HZC_INTERNET },
    { "VPN", "VPN", "vpn wireguard red privada tunel", "conectar", "vpn", HZC_EQUIPO | HZC_INTERNET },   /* SOMA_512_PANEL: tambien en Internet */
    { "CONSOLAS", "Juegos", "consolas juegos juegoteca megadrive master system game gear nes snes super nintendo atari 2600 neo geo mando emulador retro caratulas", "jugar", "consolas", HZC_MUSICA },   /* SOMA_701: la Juegoteca, el Atari y la Neo Geo */
    { "CALCULADORA", "Calculadora", "calculadora calc cuentas matematicas problemas", "calcular resolver", "calculadora", HZC_APRENDER | HZC_CREAR },
    { "ASISTENTE", "Primeros pasos", "asistente primeros pasos configurar bienvenida", "empezar configurar", "primeros_pasos", HZC_EQUIPO },
    { "MINERO", "El Minero", "minero rescatar recuperar archivos borrados", "rescatar recuperar", "minero", HZC_EQUIPO | HZC_MIS_COSAS },
    { "RED", "Red local", "red red local equipos wifi", "explorar", "red", HZC_EQUIPO },
    { "WIKI", "Wikipedia", "wiki wikipedia enciclopedia", "aprender consultar leer", "wiki", HZC_APRENDER },
    { "PARTITURAS", "Partituras", "partituras musica notas piano componer", "componer tocar", "partituras", HZC_MUSICA | HZC_CREAR },
    { "COMPRESOR", "Compresor", "compresor zip rar 7z comprimir descomprimir", "comprimir descomprimir", "", HZC_MIS_COSAS },
    { "MONTAJE", "Montaje", "montaje editor de video imovie editar video pelicula", "montar editar cortar", "montaje", HZC_MUSICA | HZC_CREAR },   /* SOMA_624_MONTAJE_APP */
    { "PRESENTA", "Presentaciones", "presentaciones powerpoint keynote diapositivas presentacion transparencias charla", "presentar diapositivas exponer", "presenta", HZC_CREAR },   /* SOMA_633_PRES_VENTANA */
    { "DESCARGAS", "Descargas", "descargas gestor de descargas bajar archivos pausar reanudar", "descargar bajar", "descargar lista", HZC_INTERNET | HZC_MIS_COSAS },   /* SOMA_733_GESTOR_DESCARGAS */
    { "MODELADO", "Modelado 3D", "modelado 3d tres dimensiones blender modelar disenar maqueta objetos piezas cad obj stl impresora 3d", "modelar disenar construir", "", HZC_CREAR },   /* SOMA_813_MODELADO_3D */
    { "OBSERVA", "Observatorio", "observatorio radar electromagnetico senales wifi bluetooth emisores mapa de senales ondas antenas canales", "detectar escuchar vigilar rastrear", "", HZC_EQUIPO | HZC_APRENDER },   /* SOMA_1065_OBS_APP: el Observatorio */
    { "SOMAPC", "SOMA PC", "soma pc somapc ms-dos msdos dos ordenador antiguo emulador x86 pc 8086 386 486 disquete", "juegos retro doom monkey island dosbox", "", HZC_EQUIPO | HZC_MUSICA },   /* SOMA_1203_PC_VENTANA: SOMA PC */
    { "SOMAMAC", "SOMA MAC", "soma mac somamac macintosh apple ordenador antiguo emulador 68000 plus se classic system finder disquete", "juegos retro hypercard macpaint macwrite", "", HZC_EQUIPO | HZC_MUSICA },   /* SOMA_1224_MAC_VENTANA: SOMA MAC */
    { "CREAJUEGOS", "Crear juegos", "crear juegos videojuegos juego neo geo neogeo estudio motor sprites niveles personajes cartucho programar juegos", "crear hacer disenar programar un juego", "", HZC_CREAR },   /* SOMA_1411_NEOGEO_ESTUDIO */
};
#define HZ_CATALOGO_N ((int)(sizeof hz_catalogo / sizeof hz_catalogo[0]))
/* SOMA_644_LANZADORES: filas de una lista de Inicio (una categoria o lo encontrado). Antes eran 10 contando «Volver»: en «Crear»
 * (11 aplicaciones) no salian Montaje ni Presentaciones, y en «El equipo» (13) faltaban SSH, VPN, Primeros pasos, El Minero y la
 * Red local. Ahora cabe siempre el catalogo entero mas «Volver» (la lista se desplaza), y el compilador lo comprueba. */
#define HZ_INI_FILAS 48
_Static_assert(HZ_CATALOGO_N + 1 <= HZ_INI_FILAS, "una categoria de Inicio debe poder mostrar todas sus aplicaciones");

static const char *const hz_cat_nombre[HZC_N] = {
    "Escribir", "Internet", "Correo y contactos", "Mis cosas", "M\303\272sica y v\303\255deo", "Crear", "Aprender", "El equipo"
};

/* ---- texto normalizado: minusculas y sin acentos (a e i o u u n), solo letras, cifras y espacios ---- */
static inline uint32_t hz_norm(const char *s, char *out, uint32_t max)
{
    uint32_t n = 0; int sp = 1;
    for (const unsigned char *p = (const unsigned char *)s; p && *p && n + 1 < max; ++p) {
        char c = 0;
        if (*p == 0xC3 && p[1]) {
            unsigned char d = p[1]; ++p;
            if (d == 0xA1 || d == 0x81) c = 'a'; else if (d == 0xA9 || d == 0x89) c = 'e'; else if (d == 0xAD || d == 0x8D) c = 'i';
            else if (d == 0xB3 || d == 0x93) c = 'o'; else if (d == 0xBA || d == 0x9A || d == 0xBC || d == 0x9C) c = 'u';
            else if (d == 0xB1 || d == 0x91) c = 'n'; else c = ' ';
        } else if (*p >= 'A' && *p <= 'Z') c = (char)(*p - 'A' + 'a');
        else if ((*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9')) c = (char)*p;
        else if (*p >= 0x80) continue;
        else c = ' ';
        if (c == ' ') { if (sp) continue; sp = 1; } else sp = 0;
        out[n++] = c;
    }
    while (n && out[n - 1] == ' ') n--;
    out[n] = 0;
    return n;
}

/* Lo escrito es una orden para el Terminal si empieza por '>' (tras espacios): devuelve lo que va despues (sin espacios
 * delante), o 0 si no es una orden. */
static inline const char *hz_es_orden(const char *q)
{
    while (q && *q == ' ') ++q;
    if (!q || *q != '>') return 0;
    ++q;
    while (*q == ' ') ++q;
    return q;
}

/* a es prefijo de b */
static inline int hz_pref(const char *a, const char *b) { while (*a && *a == *b) { ++a; ++b; } return *a == 0; }

/* una errata: misma longitud con una letra distinta, o una letra de mas o de menos (palabras de 5 o mas) */
static inline int hz_errata(const char *a, uint32_t la, const char *b, uint32_t lb)
{
    if (la < 5 || lb < 5) return 0;
    if (la == lb) { int d = 0; for (uint32_t i = 0; i < la; ++i) if (a[i] != b[i] && ++d > 1) return 0; return d == 1; }
    if (la + 1 == lb || lb + 1 == la) {
        const char *l = la > lb ? a : b, *c = la > lb ? b : a; uint32_t nl = la > lb ? la : lb, i = 0, j = 0; int salto = 0;
        while (i < nl && j < nl - 1) { if (l[i] == c[j]) { ++i; ++j; } else { if (salto++) return 0; ++i; } }
        return 1;
    }
    return 0;
}

/* ¿la palabra q (len lq) coincide con alguna palabra del texto t (normalizado)? 2 prefijo, 1 errata, 0 no */
static inline int hz_palabra(const char *q, uint32_t lq, const char *t)
{
    int mejor = 0;
    while (*t) {
        while (*t == ' ') ++t;
        const char *w = t; uint32_t lw = 0; while (t[lw] && t[lw] != ' ') ++lw;
        if (!lw) break;
        int pre = lq <= lw; for (uint32_t i = 0; pre && i < lq; ++i) if (q[i] != w[i]) pre = 0;
        if (pre) return 2;
        if (hz_errata(q, lq, w, lw)) mejor = 1;
        t = w + lw;
    }
    return mejor;
}

/* Puntuacion de la entrada e para la consulta q (ya normalizada, no vacia):
 *   100 = igual al nombre
 *    97 = el principio del nombre, acabando en palabra («musica» -> «Musica y video»)
 *    95 = igual a una palabra de los alias («word», «excel», «term»)
 *    92 = el principio del nombre, a media palabra («calcu» -> «Calculadora»)
 *    85 = el principio de una palabra de los alias
 *    70 = cada palabra de la consulta empieza una palabra del nombre, los alias o los verbos
 *    40 = cada palabra coincide, alguna con una errata
 *     0 = nada */
static inline int hz_puntua(const struct hz_cat *e, const char *q)
{
    char nom[96], ali[256], ver[96];
    hz_norm(e->nombre, nom, sizeof nom); hz_norm(e->alias, ali, sizeof ali); hz_norm(e->verbos, ver, sizeof ver);
    uint32_t lq = 0; while (q[lq]) ++lq;
    if (!lq) return 0;
    int igual = 1; for (uint32_t i = 0; i <= lq; ++i) if (q[i] != nom[i]) { igual = 0; break; }
    if (igual) return 100;
    if (lq >= 2 && hz_pref(q, nom)) return (nom[lq] == ' ') ? 97 : 92;
    {   /* palabras de los alias */
        int mejor = 0;
        const char *a = ali;
        while (*a) {
            if (lq >= 2 && hz_pref(q, a)) { const char *r = a + lq; int v = (*r == 0 || *r == ' ') ? 95 : 85; if (v > mejor) mejor = v; }
            while (*a && *a != ' ') ++a;
            while (*a == ' ') ++a;
        }
        if (mejor) return mejor;
    }
    int peor = 2, cuentan = 0;
    const char *p = q;
    while (*p) {
        while (*p == ' ') ++p;
        uint32_t lw = 0; while (p[lw] && p[lw] != ' ') ++lw;
        if (!lw) break;
        if (lw <= 2) { p += lw; continue; }               /* «la», «de», «el», «a»: no cuentan ni a favor ni en contra */
        int m = hz_palabra(p, lw, nom), m2 = hz_palabra(p, lw, ali), m3 = hz_palabra(p, lw, ver);
        if (m2 > m) m = m2;
        if (m3 > m) m = m3;
        if (m < peor) peor = m;
        if (!peor) return 0;
        cuentan++;
        p += lw;
    }
    if (!cuentan) return 0;                                  /* solo palabras cortas: nada */
    return peor == 2 ? 70 : 40;
}

/* SOMA_485_HZ_FRASES: palabras que no dicen que aplicacion se quiere («quiero», «una», «para»...) */
static inline int hz_vacia(const char *w, uint32_t lw)
{
    static const char *const v[] = { "quiero", "quisiera", "necesito", "puedes", "podrias", "puedo", "hazme", "haz", "dame", "pon", "ponme",
        "abre", "abrir", "abreme", "ver", "una", "uno", "unos", "unas", "para", "por", "con", "sin", "del", "los", "las", "que", "como",
        "sobre", "esta", "este", "esto", "eso", "mis", "tus", "sus", "algo", "hacer", "nueva", "nuevo", "otra", "otro", "muy", "mas",
        "ayudame", "ayuda", "favor", "porfa", "porfavor", "tengo", "voy", "vamos", "hay", "mi", "tu" };
    for (uint32_t i = 0; i < sizeof v / sizeof v[0]; ++i) {
        uint32_t k = 0; while (k < lw && v[i][k] && v[i][k] == w[k]) ++k;
        if (k == lw && !v[i][k]) return 1;
    }
    return 0;
}
/* ¿la palabra w (len lw) es una palabra de t (normalizado), o el principio (5+ letras) de una? */
static inline int hz_palabra_fuerte(const char *w, uint32_t lw, const char *t)
{
    while (*t) {
        while (*t == ' ') ++t;
        const char *x = t; uint32_t lx = 0; while (x[lx] && x[lx] != ' ') ++lx;
        if (!lx) break;
        if (lw <= lx && (lw == lx || lw >= 5)) { uint32_t i = 0; while (i < lw && w[i] == x[i]) ++i; if (i == lw) return 1; }
        t = x + lx;
    }
    return 0;
}
/* SOMA_485_HZ_FRASES: una frase («quiero escribir una partitura», «escribir una carta al ayuntamiento») no coincide palabra por
 * palabra con ninguna aplicacion, pero nombra una. 30..65 (por debajo de las coincidencias de antes): cada palabra que es el
 * nombre o un alias suma 15; un verbo, 5. Hace falta al menos un nombre o alias: los verbos solos no bastan («escribir algo»). */
static inline int hz_intencion(const struct hz_cat *e, const char *q)
{
    char nom[96], ali[256], ver[96];
    hz_norm(e->nombre, nom, sizeof nom); hz_norm(e->alias, ali, sizeof ali); hz_norm(e->verbos, ver, sizeof ver);
    int fuertes = 0, verbos = 0;
    const char *p = q;
    while (*p) {
        while (*p == ' ') ++p;
        uint32_t lw = 0; while (p[lw] && p[lw] != ' ') ++lw;
        if (!lw) break;
        if (lw >= 3 && !hz_vacia(p, lw)) {
            if (hz_palabra_fuerte(p, lw, nom) || hz_palabra_fuerte(p, lw, ali)) fuertes++;
            else if (hz_palabra_fuerte(p, lw, ver)) verbos++;
        }
        p += lw;
    }
    if (!fuertes) return 0;
    int v = 30 + 15 * fuertes + 5 * verbos;
    return v > 65 ? 65 : v;
}

/* Las `max` mejores entradas para la consulta (texto tal cual lo escribe la persona). Devuelve cuantas; idx[] y pts[] en orden
 * de puntuacion y, a igual puntuacion, en el orden del catalogo (estable). */
static inline int hz_busca(const char *consulta, int *idx, int *pts, int max)
{
    char q[128]; hz_norm(consulta, q, sizeof q);
    if (!q[0] || max <= 0) return 0;
    int n = 0;
    for (int i = 0; i < HZ_CATALOGO_N; ++i) {
        int s = hz_puntua(&hz_catalogo[i], q);
        if (s <= 0) s = hz_intencion(&hz_catalogo[i], q);   /* SOMA_485_HZ_FRASES */
        if (s <= 0) continue;
        int k;
        if (n < max) k = n++;
        else { if (s <= pts[max - 1]) continue; k = max - 1; }
        while (k > 0 && pts[k - 1] < s) { idx[k] = idx[k - 1]; pts[k] = pts[k - 1]; --k; }
        idx[k] = i; pts[k] = s;
    }
    return n;
}
#endif
