/* SOMA_726_JUGADOR: "el jugador", el agente que lanza videojuegos (ver jugador.h). Puro: sin memoria dinamica ni nada del sistema. */
#include "jugador.h"
#include "juegoteca.h"

#define JN_PAL 40                /* palabras de una frase */
#define JN_LON 32                /* letras de una palabra */

static uint32_t jl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static int jig(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return !*a && !*b; }
static void jcpy(char *d, const char *s, uint32_t cap) { uint32_t i = 0; if (!cap) return; while (s && s[i] && i + 1 < cap) { d[i] = s[i]; i++; } d[i] = 0; }
static int es_num(const char *w) { if (!*w) return 0; for (; *w; w++) if (*w < '0' || *w > '9') return 0; return 1; }

/* ---------------------------------------------------------------- normalizar */
static const char *const NUMS[][2] = {
    { "uno", "1" }, { "dos", "2" }, { "tres", "3" }, { "cuatro", "4" }, { "cinco", "5" }, { "seis", "6" }, { "siete", "7" },
    { "ocho", "8" }, { "nueve", "9" }, { "diez", "10" }, { "ii", "2" }, { "iii", "3" }, { "iv", "4" }, { 0, 0 } };
void jug_normaliza(const char *s, char *o, uint32_t cap)
{
    char t[320]; uint32_t k = 0; int esp = 1;
    for (const unsigned char *p = (const unsigned char *)(s ? s : ""); *p && k + 4 < sizeof t; p++) {
        unsigned char c = *p;
        if (c == 0xC3 && p[1]) {                                     /* vocales con tilde o dieresis y la enye (y sus mayusculas) */
            unsigned char d = (unsigned char)(p[1] | 0x20); p++;
            c = d == 0xA1 || d == 0xA0 || d == 0xA4 || d == 0xA2 ? 'a' : d == 0xA9 || d == 0xA8 || d == 0xAB || d == 0xAA ? 'e'
              : d == 0xAD || d == 0xAC || d == 0xAF || d == 0xAE ? 'i' : d == 0xB3 || d == 0xB2 || d == 0xB6 || d == 0xB4 ? 'o'
              : d == 0xBA || d == 0xB9 || d == 0xBC || d == 0xBB ? 'u' : d == 0xB1 ? 'n' : d == 0xA7 ? 'c' : ' ';
        } else if (c >= 0x80) c = ' ';                                /* el resto de UTF-8 (los signos de abrir: ¿ ¡) */
        if (c >= 'A' && c <= 'Z') c = (unsigned char)(c + 32);
        if (c == '&') { if (!esp) t[k++] = ' '; t[k++] = 'y'; t[k++] = ' '; esp = 1; continue; }
        if (c == '\'') continue;
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) { t[k++] = (char)c; esp = 0; }
        else if (!esp) { t[k++] = ' '; esp = 1; }
    }
    while (k && t[k - 1] == ' ') k--;
    t[k] = 0;
    uint32_t m = 0; if (cap) o[0] = 0;
    int i = 0;
    for (char *q = t; *q; i++) {
        char *w = q; while (*q && *q != ' ') q++;
        char fin = *q; *q = 0;
        const char *v = w;
        for (int n = 0; NUMS[n][0]; n++) if (jig(w, NUMS[n][0])) { v = NUMS[n][1]; break; }
        if (jig(w, "v") && i > 0) v = "5";
        if (m && m + 1 < cap) o[m++] = ' ';
        for (const char *z = v; *z && m + 1 < cap; z++) o[m++] = *z;
        if (fin) q++;
    }
    if (cap) o[m < cap ? m : cap - 1] = 0;
}
/* en palabras (dentro de b, que se rompe) */
static int parte(char *b, char **w, int max)
{
    int n = 0;
    for (char *q = b; *q && n < max; ) {
        while (*q == ' ') q++;
        if (!*q) break;
        w[n++] = q; while (*q && *q != ' ') q++;
        if (*q) *q++ = 0;
    }
    return n;
}

/* ---------------------------------------------------------------- las consolas por su nombre (lo mas largo primero) */
struct jalias { const char *n; int c; };
static const struct jalias ALIAS[] = {
    { "neo geo pocket color", JT_NGPC }, { "neogeo pocket color", JT_NGPC }, { "ngpc", JT_NGPC },
    { "game boy advance", JT_GBA }, { "gameboy advance", JT_GBA }, { "gba", JT_GBA },
    { "game boy color", JT_GBC }, { "gameboy color", JT_GBC }, { "gbc", JT_GBC },
    { "wonderswan color", JT_WSC }, { "wonder swan color", JT_WSC },
    { "neo geo pocket", JT_NGP }, { "neogeo pocket", JT_NGP }, { "ngp", JT_NGP },
    { "neo geo cd", JT_NGCD }, { "neogeo cd", JT_NGCD },
    { "sega mega drive", JT_MD }, { "sega genesis", JT_MD }, { "mega drive 32x", JT_32X }, { "sega 32x", JT_32X },
    { "super nintendo", JT_SNES }, { "supernintendo", JT_SNES }, { "super nes", JT_SNES }, { "super famicom", JT_SNES }, { "snes", JT_SNES },
    { "sega master system", JT_SMS }, { "master system", JT_SMS }, { "mastersystem", JT_SMS },
    { "mega drive", JT_MD }, { "megadrive", JT_MD }, { "genesis", JT_MD },
    { "mega cd", JT_MCD }, { "megacd", JT_MCD }, { "sega cd", JT_MCD },
    { "game gear", JT_GG }, { "gamegear", JT_GG },
    { "game boy", JT_GB }, { "gameboy", JT_GB },
    { "nintendo nes", JT_NES }, { "famicom", JT_NES }, { "nes", JT_NES },
    { "atari 2600", JT_A26 }, { "atari 7800", JT_A78 }, { "atari lynx", JT_LYNX }, { "lynx", JT_LYNX }, { "2600", JT_A26 }, { "7800", JT_A78 },
    { "neo geo aes", JT_NG }, { "neo geo mvs", JT_NG }, { "neo geo", JT_NG }, { "neogeo", JT_NG }, { "mvs", JT_NG },
    { "sg 1000", JT_SG }, { "sg1000", JT_SG },
    { "colecovision", JT_CV }, { "coleco vision", JT_CV }, { "coleco", JT_CV },
    { "msx", JT_MSX }, { "msx2", JT_MSX },
    { "pc engine", JT_PCE }, { "pcengine", JT_PCE }, { "turbografx 16", JT_PCE }, { "turbografx", JT_PCE }, { "turbo grafx", JT_PCE },
    { "wonderswan", JT_WS }, { "wonder swan", JT_WS },
    { "32x", JT_32X }, { "32 x", JT_32X },
    { "atari", JT_A26 },
    { 0, -1 } };
/* la consola que nombran las palabras w[i..]: cuantas palabras ocupa (0 si ninguna) */
static int alias_en(char **w, int n, int i, int *c)
{
    int mejor = 0;
    for (int a = 0; ALIAS[a].n; a++) {
        char b[48]; jcpy(b, ALIAS[a].n, sizeof b);
        char *aw[6]; int an = parte(b, aw, 6);
        if (an <= mejor || i + an > n) continue;
        int ok = 1; for (int k = 0; k < an && ok; k++) if (!jig(w[i + k], aw[k])) ok = 0;
        if (ok) { mejor = an; *c = ALIAS[a].c; }
    }
    return mejor;
}
int jug_consola(const char *norm)
{
    char b[320]; jcpy(b, norm, sizeof b);
    char *w[JN_PAL]; int n = parte(b, w, JN_PAL), c = -1;
    for (int i = 0; i < n; i++) if (alias_en(w, n, i, &c)) return c;
    return -1;
}

/* ---------------------------------------------------------------- puntuar un titulo */
static int vacia(const char *w)                                      /* palabras que no cuentan al comparar */
{
    static const char *const V[] = { "the", "of", "y", "and", "de", "del", "el", "la", "los", "las", "a", "an", "un", "una", "en", "to", 0 };
    for (int i = 0; V[i]; i++) if (jig(w, V[i])) return 1;
    return 0;
}
static int distancia(const char *a, const char *b, int tope)          /* Damerau (con trasposicion), hasta tope */
{
    int la = (int)jl(a), lb = (int)jl(b);
    if (la > JN_LON || lb > JN_LON) return tope + 1;
    if (la - lb > tope || lb - la > tope) return tope + 1;
    static int d[JN_LON + 1][JN_LON + 1];
    for (int i = 0; i <= la; i++) d[i][0] = i;
    for (int j = 0; j <= lb; j++) d[0][j] = j;
    for (int i = 1; i <= la; i++) {
        int fila = 99;
        for (int j = 1; j <= lb; j++) {
            int c = a[i - 1] == b[j - 1] ? 0 : 1;
            int v = d[i - 1][j] + 1; if (d[i][j - 1] + 1 < v) v = d[i][j - 1] + 1; if (d[i - 1][j - 1] + c < v) v = d[i - 1][j - 1] + c;
            if (i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1] && d[i - 2][j - 2] + 1 < v) v = d[i - 2][j - 2] + 1;
            d[i][j] = v; if (v < fila) fila = v;
        }
        if (fila > tope) return tope + 1;
    }
    return d[la][lb];
}
static int pref(const char *p, const char *s) { while (*p && *p == *s) { p++; s++; } return !*p; }
/* lo que vale la palabra pedida q contra la del titulo t (0-100) */
static int casa(const char *q, const char *t)
{
    if (jig(q, t)) return 100;
    if (es_num(q) && !es_num(t) && pref(q, t) && t[jl(q)] >= 'a' && t[jl(q)] <= 'z') return 85;   /* "2048" -> "2048gb" */
    if (es_num(q) || es_num(t)) return 0;                             /* los numeros, exactos */
    uint32_t lq = jl(q), lt = jl(t);
    if (lq >= 3 && pref(q, t)) return 80;                             /* "zeld" -> "zelda" (se oyo a medias) */
    if (lt >= 4 && pref(t, q)) return 70;                             /* "streets" -> "street" */
    if (lq >= 4 && lt >= 4 && distancia(q, t, 1) <= 1) return 75;     /* "sonik" -> "sonic" */
    if (lq >= 8 && lt >= 8 && distancia(q, t, 2) <= 2) return 55;
    return 0;
}
int jug_puntua(const char *pedido, const char *titulo)
{
    char bq[200], bt[200]; jcpy(bq, pedido, sizeof bq); jcpy(bt, titulo, sizeof bt);
    if (!bq[0] || !bt[0]) return 0;
    if (jig(bq, bt)) return 1000;
    char *q[JN_PAL], *t[JN_PAL]; int nq = parte(bq, q, JN_PAL), nt = parte(bt, t, JN_PAL);
    int usada[JN_PAL] = { 0 };
    int suma = 0, cuenta = 0, falta = 0, orden = 1, ultima = -1, primera = 1, hay_num_q = 0, t_contenido = 0, aprox = 0;
    for (int j = 0; j < nt; j++) if (!vacia(t[j])) t_contenido++;
    for (int i = 0; i < nq; i++) {
        if (es_num(q[i])) hay_num_q = 1;
        if (vacia(q[i])) continue;
        int mejor = 0, mj = -1, dos_q = 0, dos_t = 0;
        for (int j = 0; j < nt; j++) {
            if (usada[j]) continue;
            int v = casa(q[i], t[j]);
            if (v > mejor) { mejor = v; mj = j; dos_q = dos_t = 0; }
            if (j + 1 < nt && !usada[j + 1]) {                          /* "megaman" = "mega man" */
                char u[72]; jcpy(u, t[j], 36); uint32_t l = jl(u); jcpy(u + l, t[j + 1], 36);
                if (jig(q[i], u) && 95 > mejor) { mejor = 95; mj = j; dos_t = 1; dos_q = 0; }
            }
            if (i + 1 < nq) {                                           /* "spider man" = "spiderman" */
                char u[72]; jcpy(u, q[i], 36); uint32_t l = jl(u); jcpy(u + l, q[i + 1], 36);
                if (jig(u, t[j]) && 100 >= mejor) { mejor = 100; mj = j; dos_q = 1; dos_t = 0; }
            }
        }
        if (mejor == 0 && jig(q[i], "1")) {                             /* "sonic 1" es "sonic the hedgehog" (sin numero) */
            int tn = 0; for (int j = 0; j < nt; j++) if (es_num(t[j])) tn = 1;
            if (!tn) { suma += 90; cuenta++; continue; }
        }
        if (mejor == 0) { falta++; cuenta++; if (es_num(q[i])) return 0; continue; }
        suma += mejor; cuenta++; if (mejor < 95) aprox = 1;
        usada[mj] = 1; if (dos_t) usada[mj + 1] = 1;
        if (mj < ultima) orden = 0;
        ultima = mj;
        if (primera) { int f = 0; while (f < nt && vacia(t[f])) f++; if (mj != f) primera = 0; }
        if (dos_q) i++;
    }
    if (!cuenta) return 0;
    if (falta && (falta > 1 || cuenta < 3)) return 0;                  /* sobra una palabra como mucho, y solo en peticiones largas */
    int cubre = 0; for (int j = 0; j < nt; j++) if (usada[j] && !vacia(t[j])) cubre++;
    int p = 600 * suma / (100 * cuenta);
    p += t_contenido ? 250 * cubre / t_contenido : 250;
    if (orden) p += 60;
    if (primera) p += 40;
    if (!aprox && !falta) p += 100;                                    /* todas las palabras tal cual: antes que una con faltas */
    if (falta) p -= 150;
    if (!hay_num_q) for (int j = 0; j < nt; j++) if (es_num(t[j]) && !usada[j] && !jig(t[j], "1")) { p -= 80; break; }   /* la segunda parte, no */
    return p < 0 ? 0 : p > 999 ? 999 : p;
}

/* ---------------------------------------------------------------- entender la frase */
static int en(const char *w, const char *const *l) { for (int i = 0; l[i]; i++) if (jig(w, l[i])) return 1; return 0; }
static int hay(char **w, int n, const char *const *l) { for (int i = 0; i < n; i++) if (en(w[i], l)) return 1; return 0; }

static const char *const V_CREA[] = { "crea", "creame", "crear", "haz", "hazme", "hacer", "hacerme", "genera", "generame", "generar", "programa", "programame",
                                      "programar", "disena", "disename", "desarrolla", "inventa", "inventame", "construye", "escribe", "escribeme", 0 };
static const char *const V_FUERTE[] = { "jugar", "juguemos", "jugamos", "jugaremos", "jugaria", "jugarme", 0 };
static const char *const V_FLOJO[] = { "pon", "ponme", "ponmelo", "abre", "abreme", "arranca", "arrancame", "lanza", "lanzame", "inicia", "iniciame",
                                       "carga", "cargame", "dame", "ejecuta", "juega", "quiero", 0 };
static const char *const N_JUEGO[] = { "juego", "videojuego", "jueguecito", "partida", "partidita", 0 };
static const char *const N_OTRAS[] = { "archivo", "archivos", "documento", "documentos", "carpeta", "pdf", "musica", "cancion", "canciones", "video", "videos",
                                       "pelicula", "foto", "fotos", "imagen", "imagenes", "web", "pagina", "correo", "email", "calculadora", "terminal",
                                       "ajustes", "navegador", "radio", "podcast", "programador", "editor", "texto", "hoja", "presentacion", "app",
                                       "aplicacion", "ventana", "url", "http", "https", "www", "temporizador", "alarma", "recordatorio", "nota", "notas",
                                       "luz", "brillo", "volumen", "wifi", "bluetooth", "equipo", "partido", "liga", "futbol", "baloncesto", 0 };
static const char *const RELLENO[] = { "quiero", "queria", "quisiera", "me", "te", "nos", "apetece", "gustaria", "vamos", "venga", "anda", "a", "al", "el",
                                       "la", "los", "las", "un", "una", "unos", "unas", "de", "del", "jugar", "juega", "juegue", "juguemos", "jugamos",
                                       "jugando", "jugaremos", "jugaria", "jugarme", "partida", "partidita", "echar", "echemos", "echamos", "echo", "otra",
                                       "pon", "ponme", "ponmelo", "abre", "abreme", "arranca", "arrancame", "lanza", "lanzame", "inicia", "iniciame",
                                       "carga", "cargame", "dame", "ejecuta", "juego", "videojuego", "jueguecito", "mi", "mis", "tu", "en", "con", "ahora",
                                       "ya", "porfa", "por", "favor", "porfavor", "soma", "oye", "hey", "hola", "consola", "puedes", "podrias", "quieres",
                                       "sigue", "seguir", "continua", "continuar", "retoma", "retomar", "vuelve", "volver", "que", "poder", "rato", "poco",
                                       "podemos", "podriamos", "puedo", "podria", "dejame", "deja", "vale",
                                       "para", "ir", "voy", 0 };
static const char *const COLA[] = { "por", "favor", "porfa", "porfavor", "ahora", "ya", "un", "rato", "poco", "gracias", "soma", "venga", "anda",
                                    "juego", "videojuego", "de", "la", "el", "a", "al", "en", "con", "mismo", "rapido", "please", 0 };

int jug_entiende(const char *frase, struct jug_pet *p)
{
    p->que = JUG_NADA; p->consola = -1; p->ranura = -1; p->seguir = 0; p->grande = 0; p->titulo[0] = 0;
    char b[320]; jug_normaliza(frase, b, sizeof b);
    char *w0[JN_PAL]; int n0 = parte(b, w0, JN_PAL);
    if (!n0) return JUG_NADA;
    /* SOMA_729: "en pantalla completa", "a toda pantalla", "en grande", "maximizado": fuera de la frase y apuntado */
    { int k = 0;
      for (int i = 0; i < n0; i++) {
          int quita = 0;
          if (jig(w0[i], "pantalla") && i + 1 < n0 && jig(w0[i + 1], "completa")) { quita = 2; }
          else if (jig(w0[i], "toda") && i + 1 < n0 && jig(w0[i + 1], "pantalla")) { quita = 2; }
          else if (jig(w0[i], "grande") || jig(w0[i], "maximizado") || jig(w0[i], "maximizada") || jig(w0[i], "maximizalo")) quita = 1;
          if (quita) { p->grande = 1; if (k && (jig(w0[k - 1], "en") || jig(w0[k - 1], "a"))) k--; i += quita - 1; continue; }
          w0[k++] = w0[i];
      }
      n0 = k; if (!n0) return JUG_NADA; }
    /* la consola: fuera de la frase (con el "de la" de delante) */
    char *w[JN_PAL]; int n = 0;
    for (int i = 0; i < n0; ) {
        int c = -1, k = alias_en(w0, n0, i, &c);
        if (k) {
            if (p->consola < 0) p->consola = c;
            int quita = 0;                                               /* "de la", "en la", "a la", "para la", "del", "al" */
            while (quita < 2 && n > 0 && (jig(w[n - 1], "de") || jig(w[n - 1], "del") || jig(w[n - 1], "en") || jig(w[n - 1], "la") || jig(w[n - 1], "el")
                                          || jig(w[n - 1], "para") || jig(w[n - 1], "consola"))) { n--; quita++; }
            if (n > 0 && jig(w[n - 1], "consola")) n--;
            i += k; continue;
        }
        w[n++] = w0[i++];
    }
    static const char *const LISTA_V[] = { "que", "cuales", "cuantos", "lista", "listar", "listame", "ensename", "muestrame", "dime", "tengo", "mis", "enumera", 0 };
    static const char *const JUEGOS[] = { "juegos", "videojuegos", 0 };
    static const char *const PARA_V[] = { "cierra", "cerrar", "cierrame", "para", "parar", "quita", "quitar", "sal", "salir", "salte", "termina", "terminar",
                                          "apaga", "apagar", "deten", "detener", "acaba", "acabar", 0 };
    static const char *const PARA_N[] = { "juego", "partida", "emulador", "consola", "consolas", "emulacion", "videojuego", 0 };
    static const char *const PAUSA[] = { "pausa", "pausar", "pausalo", "pausala", "pausame", 0 };
    static const char *const REANUDA[] = { "reanuda", "reanudar", "reanudalo", "quita", "quitar", "continua", "continuar", "sigue", "seguir", "despausa", 0 };
    static const char *const GUARDA_V[] = { "guarda", "guardar", "guardame", "graba", "grabar", "salva", "salvar", 0 };
    static const char *const CARGA_V[] = { "carga", "cargar", "cargame", "recupera", "recuperar", 0 };
    static const char *const ESTADO_N[] = { "partida", "estado", "progreso", "ranura", "guardado", "guardada", "hueco", 0 };
    static const char *const SIGUE_V[] = { "sigue", "seguir", "continua", "continuar", "retoma", "retomar", "vuelve", "volver", "reanuda", "reanudar", 0 };
    static const char *const ULTIMO[] = { "ultimo", "ultima", 0 };
    static const char *const AZAR[] = { "sorprendeme", "cualquiera", "cualquier", "azar", "aleatorio", "algo", "random", 0 };
    static const char *const BIBLIO[] = { "juegoteca", "consolas", "emulador", "emuladores", "biblioteca", "ludoteca", 0 };
    int fuerte = hay(w, n, V_FUERTE), flojo = hay(w, n, V_FLOJO), juego = hay(w, n, N_JUEGO), otras = hay(w, n, N_OTRAS);
    /* SOMA_730_SINOPSIS: "de que va X", "de que trata X", "hablame de X", "cuentame algo del X", "que sabes de X", "informacion sobre X",
     * "la ficha de X" y, con "juego" o una consola, "que es X". El titulo es lo que queda; Consolas decide si es un juego que conoce */
    if (!fuerte) {
        int a = -1;
        for (int i = 0; i < 3 && i + 2 < n && a < 0; i++)                 /* "(ensename) la ficha de X" */
            if (jig(w[i], "ficha") && (jig(w[i + 1], "de") || jig(w[i + 1], "del"))) a = i + 2;
        if (a < 0) {
        if (n > 3 && jig(w[0], "de") && jig(w[1], "que") && (jig(w[2], "va") || jig(w[2], "trata") || jig(w[2], "iba"))) a = 3;
        else if (n > 1 && (jig(w[0], "hablame") || jig(w[0], "cuentame") || jig(w[0], "explicame") || jig(w[0], "informacion")
                          || jig(w[0], "info"))) {
            a = 1;
            if (a < n && jig(w[a], "algo")) a++;
            if (a < n && (jig(w[a], "de") || jig(w[a], "del") || jig(w[a], "sobre"))) a++;
            else a = -1;
        }
        else if (n > 3 && jig(w[0], "que") && jig(w[1], "sabes") && (jig(w[2], "de") || jig(w[2], "del") || jig(w[2], "sobre"))) a = 3;
        else if (n > 2 && jig(w[0], "que") && (jig(w[1], "es") || jig(w[1], "era")) && (juego || p->consola >= 0)) a = 2;
        }
        if (a > 0 && !(otras && !juego)) {
            int z = n;
            while (a < z && en(w[a], RELLENO)) a++;
            while (z > a && en(w[z - 1], COLA)) z--;
            uint32_t k = 0;
            for (int i = a; i < z; i++) {
                uint32_t l = jl(w[i]);
                if (k + l + 2 >= sizeof p->titulo) break;
                if (k) p->titulo[k++] = ' ';
                for (uint32_t m = 0; m < l; m++) p->titulo[k++] = w[i][m];
            }
            p->titulo[k] = 0;
            if (p->titulo[0]) { p->que = JUG_INFO; return p->que; }
            return JUG_NADA;
        }
    }
    /* hazme un juego de Mega Drive de naves */
    if (hay(w, n, V_CREA) && juego && !fuerte) {
        if (p->consola >= 0) p->que = JUG_CREA;
        return p->que;
    }
    if (otras && !fuerte && !juego && p->consola < 0) return JUG_NADA;
    /* que juegos tengo */
    if (hay(w, n, JUEGOS) && (hay(w, n, LISTA_V)) && !fuerte) { p->que = JUG_LISTA; return p->que; }
    /* pausa / quita la pausa */
    if (hay(w, n, PAUSA) && !otras) { p->que = hay(w, n, REANUDA) ? JUG_REANUDA : JUG_PAUSA; return p->que; }
    if ((jig(w[0], "reanuda") || jig(w[0], "reanudar") || jig(w[0], "despausa")) && (n == 1 || juego)) { p->que = JUG_REANUDA; return p->que; }
    /* cierra el juego */
    if (hay(w, n, PARA_V) && hay(w, n, PARA_N) && !hay(w, n, ESTADO_N + 1)) {
        int quita_pausa = 0; for (int i = 0; i < n; i++) if (jig(w[i], "quita") || jig(w[i], "quitar")) quita_pausa = 1;
        if (!quita_pausa || !hay(w, n, PAUSA)) { p->que = JUG_PARA; return p->que; }
    }
    /* guarda / carga la partida (ranura N) */
    int g = hay(w, n, GUARDA_V), c = hay(w, n, CARGA_V) && hay(w, n, ESTADO_N);
    if ((g && (hay(w, n, ESTADO_N) || juego)) || c) {
        for (int i = 0; i < n; i++) if (es_num(w[i]) && jl(w[i]) == 1) p->ranura = w[i][0] - '0';
        p->que = g ? JUG_GUARDA : JUG_CARGA; return p->que;
    }
    /* el ultimo juego / sigue con mi partida (de X) */
    int sigue = hay(w, n, SIGUE_V) && (juego || hay(w, n, V_FUERTE) || jig(w[n - 1], "jugando") || hay(w, n, ULTIMO));
    for (int i = 0; i < n; i++) if (jig(w[i], "jugando") && i > 0 && en(w[i - 1], SIGUE_V)) sigue = 1;
    if (hay(w, n, ULTIMO) && (juego || fuerte || sigue || hay(w, n, (const char *const[]){ "jugue", "jugado", "jugaba", "jugando", 0 }))) { p->que = JUG_ULTIMO; return p->que; }
    /* abre la juegoteca / las consolas */
    if (hay(w, n, BIBLIO) && !fuerte && (flojo || n <= 2)) { p->que = JUG_BIBLIO; return p->que; }
    /* sorprendeme (con algo de Neo Geo) */
    int azar = hay(w, n, AZAR) && (fuerte || flojo || juego || p->consola >= 0 || jig(w[0], "sorprendeme"));
    if (!fuerte && !flojo && !juego && !sigue && !azar) return JUG_NADA;
    if (otras && !fuerte) return JUG_NADA;
    if (azar) { p->que = JUG_AZAR; return p->que; }
    /* el titulo: lo que queda sin las palabras de pedir (delante) ni las de cortesia (detras) */
    int a = 0, z = n;
    while (a < z && en(w[a], RELLENO)) a++;
    while (z > a && en(w[z - 1], COLA)) z--;
    uint32_t k = 0;
    for (int i = a; i < z; i++) {
        uint32_t l = jl(w[i]);
        if (k + l + 2 >= sizeof p->titulo) break;
        if (k) p->titulo[k++] = ' ';
        for (uint32_t m = 0; m < l; m++) p->titulo[k++] = w[i][m];
    }
    p->titulo[k] = 0;
    if (sigue && !p->titulo[0]) { p->que = JUG_ULTIMO; return p->que; }
    p->seguir = sigue;
    if (fuerte || juego || p->consola >= 0 || sigue) {
        if (!p->titulo[0] && p->consola < 0) { p->que = flojo && !fuerte && juego ? JUG_AZAR : JUG_BIBLIO; return p->que; }   /* "ponme un juego" / "quiero jugar" */
        p->que = JUG_JUEGA; return p->que;
    }
    if (!p->titulo[0]) return JUG_NADA;                                 /* "abre" a secas */
    p->que = JUG_QUIZA;
    return p->que;
}

/* ---------------------------------------------------------------- buscar en el catalogo */
/* el titulo principal: hasta " - ", ": " o " ~ " ("Super Mario Land 2 - 6 Golden Coins" -> "Super Mario Land 2") */
static void principal(const char *t, char *o, uint32_t cap)
{
    uint32_t i = 0;
    for (; t[i] && i + 1 < cap; i++) {
        if (i && t[i] == ' ' && (t[i + 1] == '-' || t[i + 1] == '~') && t[i + 2] == ' ') break;
        if (t[i] == ':' && t[i + 1] == ' ') break;
        o[i] = t[i];
    }
    o[i] = 0;
}
int jug_titulo(const char *pedido, const char *titulo)
{
    char a[200], b[200]; jt_normaliza(titulo, a, sizeof a);
    int v = jug_puntua(pedido, a);
    principal(titulo, b, sizeof b);
    if (b[0] && jl(b) < jl(titulo)) { char c[200]; jt_normaliza(b, c, sizeof c); int w = jug_puntua(pedido, c); if (w > v) v = w; }
    return v;
}
/* cuantos titulos del catalogo empiezan por este (el principal): la raiz de una saga ("Sonic The Hedgehog" -> 2, 3, Spinball...) */
int jug_raiz(const char *titulo)
{
    char b[200], r[200]; principal(titulo, b, sizeof b); jt_normaliza(b, r, sizeof r);
    uint32_t l = jl(r); if (!l) return 0;
    int n = 0;
    for (int i = 0; ; i++) {
        const struct jt_juego *j = jt_juego(i); if (!j) break;
        char t[200]; jt_normaliza(j->titulo, t, sizeof t);
        if (pref(r, t) && t[l] == ' ') n++;
    }
    return n;
}
int jug_busca(int consola, const char *pedido, int *puntos)
{
    static int cand[16], cp[16]; int nc = 0, best = 0;
    for (int i = 0; ; i++) {
        const struct jt_juego *j = jt_juego(i); if (!j) break;
        if (consola >= 0 && j->consola != consola) continue;
        int v = jug_titulo(pedido, j->titulo);
        if (v < JUG_VALE || v < best - 60) continue;
        if (v > best) {                                               /* los que se quedan lejos del nuevo mejor, fuera */
            best = v; int k = 0; for (int m = 0; m < nc; m++) if (cp[m] >= best - 60) { cand[k] = cand[m]; cp[k++] = cp[m]; } nc = k;
        }
        if (nc < 16) { cand[nc] = i; cp[nc++] = v; }
    }
    int m = -1, mv = -1;
    for (int k = 0; k < nc; k++) {
        const struct jt_juego *j = jt_juego(cand[k]);
        int r = jug_raiz(j->titulo); if (r > 6) r = 6;
        int v = cp[k] + 15 * r;                                       /* la raiz de la saga, antes que un titulo raro */
        if (v > mv || (v == mv && j->anio && jt_juego(m)->anio && j->anio < jt_juego(m)->anio)) { mv = v; m = cand[k]; }
    }
    if (puntos) *puntos = m >= 0 ? jug_titulo(pedido, jt_juego(m)->titulo) : 0;
    return m;
}
int jug_quiere_jugar(const char *frase)
{
    char b[320]; jug_normaliza(frase, b, sizeof b);
    char *w[JN_PAL]; int n = parte(b, w, JN_PAL);
    static const char *const J[] = { "jugar", "juguemos", "jugamos", "jugaremos", "partida", "partidita", "videojuego", "juego", 0 };
    return hay(w, n, J);
}
