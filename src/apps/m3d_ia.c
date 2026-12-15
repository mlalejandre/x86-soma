/* SOMA_813_MODELADO_3D: ver m3d_ia.h */
#include <stdint.h>
#include <stddef.h>
#include "m3d_ia.h"
#include "mem.h"
#include "thread.h"

static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cpy(char *d, const char *s, uint32_t cap) { uint32_t i = 0; if (!cap) return; while (s && s[i] && i + 1 < cap) { d[i] = s[i]; i++; } d[i] = 0; }
static void put(char *d, uint32_t cap, uint32_t *p, const char *s) { while (s && *s && *p + 1 < cap) d[(*p)++] = *s++; if (cap) d[*p < cap ? *p : cap - 1] = 0; }
static void putn(char *d, uint32_t cap, uint32_t *p, int v) { char t[12]; int k = 0; if (v < 0) { put(d, cap, p, "-"); v = -v; } do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 11); char r[12]; int j = 0; while (k) r[j++] = t[--k]; r[j] = 0; put(d, cap, p, r); }

const char *const M3D_IA_SISTEMA =
    "Eres el disenador 3D del programa Modelado 3D de SOMA. Describes objetos y escenas con piezas sencillas en un formato de texto "
    "que el programa dibuja en 3D.\n"
    "Responde SOLO con la escena y, al final, una linea que empiece por NOTA: con una frase en castellano que la describa. Nada mas: "
    "ni explicaciones, ni vallas de codigo.\n"
    "Formato, una linea por pieza:\n"
    "titulo <titulo en castellano>\n"
    "<tipo> <nombre> pos=x,y,z tam=x,y,z rot=x,y,z color=<color>\n"
    "Reglas:\n"
    "- Tipos: cubo (una caja), esfera, cilindro (su eje es Z), cono (base abajo y punta arriba), plano (horizontal y sin grosor), "
    "toro (un anillo tumbado; tam z es su grosor), piramide (base cuadrada abajo y punta arriba).\n"
    "- Metros con punto decimal (0.75). Z hacia arriba y el suelo en z=0; X a la derecha; Y hacia el fondo.\n"
    "- pos es el CENTRO de la pieza y tam sus medidas ENTERAS: ancho en X, fondo en Y y alto en Z. Una pieza apoyada en el suelo "
    "tiene pos z = la mitad de su alto. Una encima de otra: pos z = la z de arriba de la de abajo + la mitad de su alto.\n"
    "- rot (opcional) en grados en X, Y y Z. Un cilindro tumbado a lo largo de X: rot=0,90,0; a lo largo de Y: rot=90,0,0. "
    "Girar una pieza en planta: rot=0,0,45.\n"
    "- Colores: rojo verde azul amarillo naranja morado rosa blanco negro gris marron madera piedra cristal dorado plateado celeste "
    "beige turquesa granate crema metal hierba agua ladrillo hormigon arena oliva violeta cobre, o #RRGGBB.\n"
    "- Cada nombre es unico, de una palabra y sin espacios (tablero, pata_1, respaldo).\n"
    "- Construye cada cosa con varias piezas y con medidas reales: una mesa mide 0.75 de alto, el asiento de una silla esta a 0.45, "
    "una puerta mide 2.0 x 0.9, una persona 1.7, una casa de una planta unos 3 de alto.\n"
    "- Todo se apoya en el suelo o encima de otra pieza: nada atraviesa el suelo ni queda en el aire. Si de verdad cuelga o vuela "
    "(una lampara de techo, un pajaro) anade flota=si.\n"
    "- Si te paso la escena que hay y piden cambiarla (mover, anadir, quitar, cambiar colores o medidas), devuelve la escena COMPLETA "
    "con los cambios, conservando los nombres y todo lo que no cambie.\n"
    "Ejemplo:\n"
    "titulo Mesa sencilla\n"
    "cubo tablero pos=0,0,0.73 tam=1.2,0.8,0.04 color=madera\n"
    "cilindro pata_1 pos=0.55,0.35,0.355 tam=0.05,0.05,0.71 color=marron\n"
    "cilindro pata_2 pos=-0.55,0.35,0.355 tam=0.05,0.05,0.71 color=marron\n"
    "cilindro pata_3 pos=0.55,-0.35,0.355 tam=0.05,0.05,0.71 color=marron\n"
    "cilindro pata_4 pos=-0.55,-0.35,0.355 tam=0.05,0.05,0.71 color=marron\n"
    "NOTA: Una mesa de madera con cuatro patas.";

m3d_ia_modelo_fn m3d_ia_modelo;
m3d_lee_fn m3d_ia_lector;

#ifndef WEB_HOST_TEST
#include "llm.h"
static int modelo_soma(const char *sistema, const char *peticion, char *resp, uint32_t cap)
{
    llm_trace_tag("modelado3d");
    resp[0] = 0;
    int ok = llm_chat_texto(sistema, peticion, 4000, resp, cap, 300000u);
    if (ok != 1) cpy(resp, llm_last_error[0] ? llm_last_error : "El modelo de lenguaje no ha contestado (mira Ajustes > Inteligencia artificial).", cap);
    return ok == 1;
}
static m3d_ia_modelo_fn modelo(void) { return m3d_ia_modelo ? m3d_ia_modelo : modelo_soma; }
#else
static m3d_ia_modelo_fn modelo(void) { return m3d_ia_modelo; }
#endif

static void nota_de(const char *r, char *nota, uint32_t cap)
{
    nota[0] = 0;
    for (const char *l = r; *l; ) {
        const char *q = l; while (*q == ' ' || *q == '*') q++;
        if ((q[0] == 'N' || q[0] == 'n') && (q[1] == 'O' || q[1] == 'o') && (q[2] == 'T' || q[2] == 't') && (q[3] == 'A' || q[3] == 'a') && q[4] == ':') {
            q += 5; while (*q == ' ') q++;
            uint32_t k = 0; while (q[k] && q[k] != '\n' && k + 1 < cap) { nota[k] = q[k]; k++; }
            while (k && (nota[k - 1] == ' ' || nota[k - 1] == '\r' || nota[k - 1] == '*')) k--;
            nota[k] = 0; return;
        }
        while (*l && *l != '\n') l++;
        if (*l) l++;
    }
}
/* lee la respuesta en E (de cero) y escribe lo que falla en d. Devuelve cuantos problemas (lineas malas + problemas de la escena) */
static int lee_y_comprueba(const char *r, struct m3d_escena *E, char *d, uint32_t cap)
{
    uint32_t p = 0; if (cap) d[0] = 0;
    m3d_vacia(E);
    struct m3d_lectura L;
    (void)m3d_lee(E, r, sl(r), &L);
    if (m3d_ia_lector) (void)m3d_carga_mallas(E, m3d_ia_lector);
    int n = 0;
    for (int i = 0; i < L.malas && i < M3D_MALAS; i++) {
        put(d, cap, &p, "- La linea "); putn(d, cap, &p, L.mala_linea[i]); put(d, cap, &p, ": "); put(d, cap, &p, L.mala_por[i]); put(d, cap, &p, ".\n"); n++;
    }
    if (L.malas > M3D_MALAS) { put(d, cap, &p, "- Y "); putn(d, cap, &p, L.malas - M3D_MALAS); put(d, cap, &p, " lineas mas que no se entienden.\n"); n++; }
    char pr[1500]; int np = m3d_problemas(E, pr, sizeof pr);
    if (np) { put(d, cap, &p, pr); n += np; }
    return n;
}
#define RESP_CAP (64u * 1024u)
static volatile int g_fase;                                /* 0 disenando, 1 comprobando, 2 corrigiendo */
int m3d_ia_disena(const char *peticion, const char *actual, struct m3d_escena *E, char *texto, uint32_t cap)
{
    uint32_t tp = 0; if (cap) texto[0] = 0;
    m3d_ia_modelo_fn md = modelo();
    if (!md) { put(texto, cap, &tp, "No hay modelo de lenguaje (mira Ajustes > Inteligencia artificial)."); return -1; }
    uint32_t pc = sl(peticion) + (actual ? sl(actual) : 0) + 400;
    char *pr = (char *)kmalloc(pc), *r = (char *)kmalloc(RESP_CAP), *r2 = 0;
    struct m3d_escena *B = m3d_nueva();
    if (!pr || !r || !B) { if (pr) kfree(pr); if (r) kfree(r); if (B) m3d_libera(B); put(texto, cap, &tp, "Sin memoria."); return -1; }
    uint32_t q = 0; pr[0] = 0;
    put(pr, pc, &q, "Lo que pide la persona: "); put(pr, pc, &q, peticion); put(pr, pc, &q, "\n");
    if (actual && actual[0]) { put(pr, pc, &q, "\nLa escena que hay ahora:\n"); put(pr, pc, &q, actual); put(pr, pc, &q, "\n"); }
    g_fase = 0;
    if (!md(M3D_IA_SISTEMA, pr, r, RESP_CAP)) { put(texto, cap, &tp, "La IA no ha contestado: "); put(texto, cap, &tp, r); kfree(pr); kfree(r); m3d_libera(B); return -1; }
    g_fase = 1;
    char fallos[2000];
    int malos = lee_y_comprueba(r, E, fallos, sizeof fallos);
    if (malos || !E->n) {
        g_fase = 2;                                        /* una vez: que la corrija */
        uint32_t pc2 = sl(r) + sl(fallos) + sl(peticion) + 600;
        char *pr2 = (char *)kmalloc(pc2); r2 = (char *)kmalloc(RESP_CAP);
        if (pr2 && r2) {
            uint32_t z = 0; pr2[0] = 0;
            put(pr2, pc2, &z, "Lo que pidio la persona: "); put(pr2, pc2, &z, peticion);
            put(pr2, pc2, &z, "\n\nEsta es tu escena, pero ");
            if (!E->n) put(pr2, pc2, &z, "no tiene ninguna pieza que el programa entienda. Escribela de nuevo, completa, en el formato.\n");
            else { put(pr2, pc2, &z, "tiene errores:\n"); put(pr2, pc2, &z, fallos); put(pr2, pc2, &z, "Devuelvela corregida y completa.\n"); }
            put(pr2, pc2, &z, "\n"); put(pr2, pc2, &z, r);
            if (md(M3D_IA_SISTEMA, pr2, r2, RESP_CAP)) {
                char f2[2000];
                int malos2 = lee_y_comprueba(r2, B, f2, sizeof f2);
                if (B->n && (malos2 <= malos || !E->n)) { m3d_copia(E, B); malos = malos2; cpy(fallos, f2, sizeof fallos); char *t = r; r = r2; r2 = t; }
            }
        }
        if (pr2) kfree(pr2);
    }
    kfree(pr); m3d_libera(B);
    if (!E->n) { put(texto, cap, &tp, "La IA no ha escrito una escena que se pueda dibujar. Prueba a ped\303\255rselo de otra forma."); kfree(r); if (r2) kfree(r2); return -1; }
    char nota[300]; nota_de(r, nota, sizeof nota);
    if (E->titulo[0]) { put(texto, cap, &tp, "\302\253"); put(texto, cap, &tp, E->titulo); put(texto, cap, &tp, "\302\273: "); }
    putn(texto, cap, &tp, E->n); put(texto, cap, &tp, E->n == 1 ? " pieza." : " piezas.");
    if (nota[0]) { put(texto, cap, &tp, " "); put(texto, cap, &tp, nota); }
    if (malos) { put(texto, cap, &tp, " (Ojo: "); putn(texto, cap, &tp, malos); put(texto, cap, &tp, malos == 1 ? " cosa no cuadra; m\303\255rala.)" : " cosas no cuadran; m\303\255ralas.)"); }
    kfree(r); if (r2) kfree(r2);
    return 0;
}

/* ---------------------------------------------------------------- en un hilo */
static volatile int g_estado;
static char *g_pet, *g_act;
static struct m3d_escena *g_res;
static char g_txt[600];
static volatile uint32_t g_t0;
extern uint64_t timer_get_uptime_ms(void);
static void hilo(void *a)
{
    (void)a;
    struct m3d_escena *E = m3d_nueva();
    int r = E ? m3d_ia_disena(g_pet, g_act, E, g_txt, sizeof g_txt) : -1;
    if (!E) cpy(g_txt, "Sin memoria.", sizeof g_txt);
    if (g_pet) { kfree(g_pet); g_pet = 0; }
    if (g_act) { kfree(g_act); g_act = 0; }
    if (r == 0) g_res = E; else if (E) m3d_libera(E);
    __sync_synchronize();
    g_estado = r == 0 ? M3D_IA_LISTA : M3D_IA_FALLO;
}
int m3d_ia_pide(const char *peticion, const char *actual)
{
    if (g_estado == M3D_IA_PENSANDO) return -1;
    if (g_res) { m3d_libera(g_res); g_res = 0; }
    uint32_t n = sl(peticion), m = actual ? sl(actual) : 0;
    g_pet = (char *)kmalloc(n + 1); g_act = m ? (char *)kmalloc(m + 1) : 0;
    if (!g_pet || (m && !g_act)) { if (g_pet) kfree(g_pet); g_pet = 0; if (g_act) kfree(g_act); g_act = 0; return -1; }
    cpy(g_pet, peticion, n + 1); if (m) cpy(g_act, actual, m + 1);
    g_txt[0] = 0; g_fase = 0;
    g_t0 = (uint32_t)timer_get_uptime_ms();
    g_estado = M3D_IA_PENSANDO;
    if (!thread_create("modelado_ia", hilo, 0)) { g_estado = M3D_IA_LIBRE; kfree(g_pet); g_pet = 0; if (g_act) kfree(g_act); g_act = 0; return -1; }
    return 0;
}
int m3d_ia_estado(void) { return g_estado; }
uint32_t m3d_ia_segundos(void) { return g_estado == M3D_IA_PENSANDO ? ((uint32_t)timer_get_uptime_ms() - g_t0) / 1000u : 0; }
const char *m3d_ia_fase(void) { return g_fase == 2 ? "corrigiendo lo que no cuadra" : g_fase == 1 ? "comprobando las piezas" : "dise\303\261ando"; }
int m3d_ia_toma(struct m3d_escena *E, char *texto, uint32_t cap)
{
    int e = g_estado;
    if (e != M3D_IA_LISTA && e != M3D_IA_FALLO) return -1;
    cpy(texto, g_txt, cap);
    int r = -1;
    if (e == M3D_IA_LISTA && g_res) { m3d_copia(E, g_res); m3d_libera(g_res); g_res = 0; r = 0; }
    g_estado = M3D_IA_LIBRE;
    return r;
}

/* ---------------------------------------------------------------- la ruta del orbe */
static void palabras_de(const char *s, char *o, uint32_t cap)   /* minusculas, sin tildes, solo letras y cifras separadas por un espacio */
{
    uint32_t k = 0; int sp = 1;
    for (const unsigned char *p = (const unsigned char *)s; *p && k + 2 < cap; p++) {
        unsigned char c = *p;
        if (c == 0xC3 && p[1]) {
            unsigned char d = *++p;
            c = (d == 0xA1 || d == 0x81) ? 'a' : (d == 0xA9 || d == 0x89) ? 'e' : (d == 0xAD || d == 0x8D) ? 'i' : (d == 0xB3 || d == 0x93) ? 'o' :
                (d == 0xBA || d == 0x9A || d == 0xBC) ? 'u' : (d == 0xB1 || d == 0x91) ? 'n' : ' ';
        } else if (c >= 'A' && c <= 'Z') c = (unsigned char)(c + 32);
        int letra = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
        if (letra) { o[k++] = (char)c; sp = 0; }
        else if (!sp) { o[k++] = ' '; sp = 1; }
    }
    while (k && o[k - 1] == ' ') k--;
    o[k] = 0;
}
static int tiene(const char *t, const char *w)                 /* la palabra (o palabras) w, entera */
{
    uint32_t n = sl(w);
    for (const char *p = t; *p; p++) {
        if (p != t && p[-1] != ' ') continue;
        uint32_t i = 0; while (i < n && p[i] == w[i]) i++;
        if (i == n && (p[n] == ' ' || !p[n])) return 1;
    }
    return 0;
}
/* 1 si es de Modelado 3D: habla de 3D (o de modelar) y pide hacer algo ("disena una silla en 3D", "hazme un modelo 3D de una casa",
 * "modela una mesa", "abre el modelado 3D"); una pregunta ("que impresora 3D me compro") no */
int m3d_ia_quiere(const char *mision)
{
    char t[600]; palabras_de(mision ? mision : "", t, sizeof t);
    static const char *const MODELA[] = { "modela", "modelame", "modelar", "modelalo", "modelala", "modelado", "modelador", 0 };
    int tres = tiene(t, "3d") || tiene(t, "3 d") || tiene(t, "tres dimensiones");
    int modela = 0; for (int i = 0; MODELA[i]; i++) if (tiene(t, MODELA[i])) modela = 1;
    if (!tres && !modela) return 0;
    static const char *const HACER[] = { "disena", "disename", "disenar", "disenarme", "crea", "creame", "crear", "haz", "hazme", "hacer", "hacerme",
        "construye", "construyeme", "construir", "genera", "generame", "generar", "dibuja", "dibujame", "fabrica", "monta", "prepara", "preparame",
        "quiero", "necesito", "abre", "abreme", "abrir", "lanza", "arranca", "modela", "modelame", "modelar", "modelalo", "modelala",
        "anade", "pon", "cambia", "make", "create", "design", "build", 0 };
    for (int i = 0; HACER[i]; i++) if (tiene(t, HACER[i])) return 1;
    /* "una silla en 3D", "un modelo 3D de un coche": una peticion sin verbo */
    if ((t[0] == 'u' && t[1] == 'n' && (t[2] == ' ' || (t[2] == 'a' && t[3] == ' '))) || (t[0] == 'm' && t[1] == 'o' && t[2] == 'd' && t[3] == 'e' && t[4] == 'l' && t[5] == 'o' && t[6] == ' ')) return 1;
    return 0;
}
/* solo quiere abrir el programa ("abre el modelado 3D") */
__attribute__((unused)) static int solo_abrir(const char *t)
{
    static const char *const W[] = { "abre", "abrir", "abreme", "lanza", "arranca", "ejecuta", "el", "la", "de", "programa", "aplicacion", "app",
                                      "modelado", "modelador", "3d", "3", "d", "tres", "dimensiones", "en", "por", "favor", "quiero", "usar", "editor", 0 };
    int abre = tiene(t, "abre") || tiene(t, "abrir") || tiene(t, "abreme") || tiene(t, "lanza") || tiene(t, "arranca") || tiene(t, "ejecuta");
    if (!abre) return 0;
    for (const char *p = t; *p; ) {
        char w[32]; uint32_t k = 0; while (*p && *p != ' ' && k + 1 < sizeof w) w[k++] = *p++;
        w[k] = 0; while (*p == ' ') p++;
        int ok = 0; for (int i = 0; W[i]; i++) { const char *a = W[i], *b = w; while (*a && *a == *b) { a++; b++; } if (!*a && !*b) ok = 1; }
        if (!ok) return 0;
    }
    return 1;
}
#ifndef WEB_HOST_TEST
#include "fs.h"
#include "gui.h"
#include "acceso.h"
#include "unidades.h"
int m3d_ia_orbe(const char *peticion, char *out, uint32_t cap)
{
    uint32_t p = 0; if (cap) out[0] = 0;
    extern int gui_is_running(void);
    char t[600]; palabras_de(peticion, t, sizeof t);
    if (solo_abrir(t)) {
        if (gui_is_running()) { gui_open_modelado(0); put(out, cap, &p, "Abierto Modelado 3D."); }
        else put(out, cap, &p, "Modelado 3D necesita el escritorio.");
        return 0;
    }
    struct m3d_escena *E = m3d_nueva();
    if (!E) { put(out, cap, &p, "Sin memoria."); return -1; }
    char tx[600];
    if (m3d_ia_disena(peticion, 0, E, tx, sizeof tx)) { put(out, cap, &p, "No he podido dise\303\261arlo: "); put(out, cap, &p, tx); m3d_libera(E); return -1; }
    /* se guarda en Proyectos/Modelos 3D con su titulo */
    char dir[160]; dir[0] = 0; (void)acceso_carpeta(ACC_PROYECTOS, dir, sizeof dir); if (!dir[0]) cpy(dir, "/usuario", sizeof dir);
    {   char sub[200]; uint32_t q = 0; sub[0] = 0; put(sub, sizeof sub, &q, dir); put(sub, sizeof sub, &q, "/Modelos 3D");
        if (unid_ruta(sub, 0) >= 0) { uint64_t tt = 0; int es = 0; if (unid_tam(sub, &tt, &es) == 0 ? es : unid_mkdir(sub, 0) == 0) cpy(dir, sub, sizeof dir); } }
    char nb[64]; int j = 0;
    for (const char *z = E->titulo; *z && j < 56; z++) { char c = *z; nb[j++] = (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') ? ' ' : c; }
    nb[j] = 0; if (!j) cpy(nb, "Modelo", sizeof nb);
    char ruta[260]; uint32_t q = 0; ruta[0] = 0;
    put(ruta, sizeof ruta, &q, dir); put(ruta, sizeof ruta, &q, "/"); uint32_t base = q; put(ruta, sizeof ruta, &q, nb); put(ruta, sizeof ruta, &q, ".s3d");
    for (int k = 2; k < 100 && vfs_size(ruta) >= 0; k++) { q = base; ruta[q] = 0; put(ruta, sizeof ruta, &q, nb); put(ruta, sizeof ruta, &q, " "); putn(ruta, sizeof ruta, &q, k); put(ruta, sizeof ruta, &q, ".s3d"); }
    uint32_t bc = 4096u + (uint32_t)E->n * 400u; char *b = (char *)kmalloc(bc);
    int g = -1;
    if (b) { int n = m3d_escribe(E, b, bc); if (n > 0) g = vfs_write(ruta, b, (uint32_t)n) < 0 ? -1 : 0; kfree(b); }
    m3d_libera(E);
    put(out, cap, &p, "He dise\303\261ado "); put(out, cap, &p, tx);
    if (g == 0) {
        put(out, cap, &p, "\nLo tienes en Modelado 3D (guardado en "); put(out, cap, &p, ruta); put(out, cap, &p, ")");
        if (gui_is_running()) { gui_open_modelado(ruta); put(out, cap, &p, ": arrastra para girarlo y p\303\255dele cambios en la barra de abajo.\n"); }
        else { put(out, cap, &p, ". \303\201brelo con: abrir \""); put(out, cap, &p, ruta); put(out, cap, &p, "\"\n"); }
    } else put(out, cap, &p, "\nNo se pudo guardar.\n");
    return 0;
}
#else
int m3d_ia_orbe(const char *peticion, char *out, uint32_t cap) { (void)peticion; if (cap) out[0] = 0; return -1; }
#endif
