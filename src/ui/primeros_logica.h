/* SOMA_400_PRIMEROS_PASOS: la logica del asistente de primeros pasos (sin pantalla; tests/test_primeros_400.c).
 * El dibujo y las teclas estan en src/ui/gui_primeros.c. */
#ifndef SOMA_PRIMEROS_LOGICA_H
#define SOMA_PRIMEROS_LOGICA_H
#include <stdint.h>

#define PP_CONF          "/etc/primeros_pasos.conf"   /* "hecho=1": ya se completo o se salto; no se abre solo otra vez */
#define PP_TECLADO_CONF  "/etc/teclado.conf"          /* "es" o "us": la distribucion elegida (antes solo por la linea de GRUB) */

/* Pasos del asistente (uno por linea: los parches siguientes anaden los suyos). PP_FIN = cerrado. */
enum {
    PP_BIENVENIDA = 0,
    PP_TECLADO,
    PP_CLAVE,
    PP_RESUMEN,
    PP_RED,              /* SOMA_401_PRIMEROS_RED */
    PP_IA,               /* SOMA_402_PRIMEROS_IA */
    PP_MEMORIA,          /* SOMA_403_PRIMEROS_MEMORIA */
    PP_DETALLES,         /* SOMA_403_PRIMEROS_MEMORIA */
    PP_NTIPOS,
    PP_FIN = 99
};
/* El orden en que se ven (uno por linea; -1 al final) */
static const int pp_orden[] = {
    PP_BIENVENIDA,
    PP_TECLADO,
    PP_RED,              /* SOMA_401_PRIMEROS_RED */
    PP_CLAVE,
    PP_IA,               /* SOMA_402_PRIMEROS_IA: despues de la contrasena (asi la clave de la IA ya va al llavero) */
    PP_MEMORIA,          /* SOMA_403_PRIMEROS_MEMORIA */
    PP_DETALLES,         /* SOMA_403_PRIMEROS_MEMORIA */
    PP_RESUMEN,
    -1
};
static inline int pp_npasos(void) { int n = 0; while (pp_orden[n] >= 0) n++; return n; }
static inline int pp_indice(int paso) { for (int i = 0; pp_orden[i] >= 0; i++) if (pp_orden[i] == paso) return i; return -1; }
static inline const char *pp_nombre(int paso)
{
    switch (paso) {
    case PP_BIENVENIDA: return "Bienvenida";
    case PP_TECLADO:    return "Teclado";
    case PP_CLAVE:      return "Contrase\303\261a";
    case PP_RESUMEN:    return "Listo";
    case PP_RED:        return "Red";             /* SOMA_401_PRIMEROS_RED */
    case PP_IA:         return "IA";              /* SOMA_402_PRIMEROS_IA */
    case PP_MEMORIA:    return "Memoria";         /* SOMA_403_PRIMEROS_MEMORIA */
    case PP_DETALLES:   return "Detalles";        /* SOMA_403_PRIMEROS_MEMORIA */
    default:            return "";
    }
}
/* Lo que hace el usuario en un paso */
enum { PPA_SIGUE = 1, PPA_ATRAS, PPA_SALIR };

/* Archivos que dicen que este SOMA ya se configuro antes (si existe alguno, el asistente no se abre solo) */
static const char *const pp_ya_configurado[] = {
    PP_CONF, PP_TECLADO_CONF, "/etc/llm.conf", "/etc/wifi.conf", "/etc/secreto/sesion.conf", "/etc/ayuda.conf",
    "/etc/memoria.conf", "/etc/correo.conf", 0
};

/* 1 si hay que abrir el asistente solo al arrancar. `existe(ruta)` = 1 si el archivo existe. `automatico` = 1 si el arranque lo
 * maneja una prueba (QEMU con ordenes, URL, selftest o opt/soma/sin_asistente). */
static inline int pp_abrir_al_arrancar(int (*existe)(const char *ruta), int automatico)
{
    if (automatico || !existe) return 0;
    for (int i = 0; pp_ya_configurado[i]; i++) if (existe(pp_ya_configurado[i])) return 0;
    return 1;
}

/* /etc/teclado.conf: 1 = espanola, 0 = EE. UU., -1 = no dice nada valido. Acepta "es", "us", "teclado=es"... con espacios. */
static inline int pp_teclado_de_conf(const char *s)
{
    if (!s) return -1;
    while (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r') s++;
    if (s[0] == 't' && s[1] == 'e' && s[2] == 'c' && s[3] == 'l' && s[4] == 'a' && s[5] == 'd' && s[6] == 'o' && s[7] == '=') s += 8;
    int es = (s[0] == 'e' || s[0] == 'E') && (s[1] == 's' || s[1] == 'S');
    int us = (s[0] == 'u' || s[0] == 'U') && (s[1] == 's' || s[1] == 'S');
    if (!es && !us) return -1;
    char c = s[2];
    if (c && c != ' ' && c != '\t' && c != '\n' && c != '\r') return -1;
    return es ? 1 : 0;
}

/* El paso que viene despues de `accion` en `paso`. Salir cierra desde cualquier paso; Atras no sale de la bienvenida. */
static inline int pp_mueve(int paso, int accion)
{
    int i = pp_indice(paso), n = pp_npasos();
    if (i < 0) return PP_FIN;
    if (accion == PPA_SALIR) return PP_FIN;
    if (accion == PPA_ATRAS) return pp_orden[i > 0 ? i - 1 : 0];
    if (accion == PPA_SIGUE) return i + 1 < n ? pp_orden[i + 1] : PP_FIN;
    return paso;
}

/* Rectangulo y si un punto cae dentro */
struct pp_rect { int32_t x, y, w, h; };
static inline int pp_dentro(struct pp_rect r, int32_t px, int32_t py) { return px >= r.x && py >= r.y && px < r.x + r.w && py < r.y + r.h; }

/* La tarjeta central (como la de la pantalla de bloqueo, mas grande) y sus botones, para una pantalla de w x h. */
static inline struct pp_rect pp_tarjeta(uint32_t w, uint32_t h)
{
    int32_t tw = (int32_t)w - 80 < 760 ? (int32_t)w - 80 : 760, th = (int32_t)h - 80 < 520 ? (int32_t)h - 80 : 520;
    if (tw < 320) tw = 320;
    if (th < 300) th = 300;
    struct pp_rect r = { ((int32_t)w - tw) / 2, ((int32_t)h - th) / 2, tw, th };
    return r;
}
/* boton 0 = Siguiente (abajo a la derecha), 1 = Atras (abajo a la izquierda), 2 = Ahora no (arriba a la derecha) */
static inline struct pp_rect pp_boton(uint32_t w, uint32_t h, int cual)
{
    struct pp_rect t = pp_tarjeta(w, h), r;
    r.h = 44; r.w = 220; r.y = t.y + t.h - 28 - r.h;
    if (cual == 0) r.x = t.x + t.w - 32 - r.w;
    else if (cual == 1) { r.w = 130; r.x = t.x + 32; }
    else { r.w = 120; r.h = 34; r.x = t.x + t.w - 24 - r.w; r.y = t.y + 20; }
    return r;
}
/* Las dos opciones grandes de un paso (teclado: espanol / EE. UU.; contrasena: ponerla / ahora no): 0 izquierda, 1 derecha */
static inline struct pp_rect pp_opcion(uint32_t w, uint32_t h, int cual)
{
    struct pp_rect t = pp_tarjeta(w, h), r;
    int32_t gap = 24, ow = (t.w - 64 - gap) / 2;
    r.w = ow; r.h = 140; r.y = t.y + 166; r.x = t.x + 32 + (cual ? ow + gap : 0);
    return r;
}

/* ---------------------------------------------------------------- SOMA_401_PRIMEROS_RED: la lista de WiFi */
#define PP_RED_FILAS 5
struct pp_red { char ssid[33]; int rssi, sec, guardada; };
/* Deja en `out` una fila por nombre de red (la de mejor senal), sin nombres vacios, de mejor a peor senal; como mucho `max`.
 * Devuelve cuantas. */
static inline int pp_redes_ordena(const struct pp_red *in, int n, struct pp_red *out, int max)
{
    int k = 0;
    for (int i = 0; i < n; i++) {
        if (!in[i].ssid[0]) continue;
        int j = 0;
        while (j < k) { int a = 0; while (out[j].ssid[a] && out[j].ssid[a] == in[i].ssid[a]) a++; if (out[j].ssid[a] == in[i].ssid[a]) break; j++; }
        if (j < k) { if (in[i].rssi > out[j].rssi) { out[j].rssi = in[i].rssi; out[j].sec = in[i].sec; } if (in[i].guardada) out[j].guardada = 1; continue; }
        if (k < max) out[k++] = in[i];
        else {                                                           /* llena: sustituye a la peor si esta es mejor */
            int peor = 0; for (int m = 1; m < k; m++) if (out[m].rssi < out[peor].rssi) peor = m;
            if (in[i].rssi > out[peor].rssi) out[peor] = in[i];
        }
    }
    for (int i = 1; i < k; i++) { struct pp_red v = out[i]; int j = i; while (j > 0 && out[j - 1].rssi < v.rssi) { out[j] = out[j - 1]; j--; } out[j] = v; }
    return k;
}
/* barras de senal (0..4) para un RSSI en dBm */
static inline int pp_barras(int rssi) { return rssi >= -55 ? 4 : rssi >= -65 ? 3 : rssi >= -75 ? 2 : rssi >= -85 ? 1 : 0; }
/* fila i de la lista de redes (debajo del estado de la conexion) */
static inline struct pp_rect pp_fila_red(uint32_t w, uint32_t h, int i)
{
    struct pp_rect t = pp_tarjeta(w, h), r;
    r.x = t.x + 32; r.w = t.w - 64; r.h = 40; r.y = t.y + 184 + i * 44;
    return r;
}

/* ---------------------------------------------------------------- SOMA_402_PRIMEROS_IA */
enum { PPI_EQUIPO = 0, PPI_RED, PPI_NUBE };            /* donde esta el modelo */
enum { PPF_TIPO = 0, PPF_DATOS, PPF_MODELO, PPF_PRUEBA };   /* fases del paso: elegir donde, servidor o clave, modelo, prueba */
#define PP_MODELOS_MAX 48
/* tres tarjetas en fila (0 izquierda .. 2 derecha) */
static inline struct pp_rect pp_opcion3(uint32_t w, uint32_t h, int cual)
{
    struct pp_rect t = pp_tarjeta(w, h), r;
    int32_t gap = 18, ow = (t.w - 64 - 2 * gap) / 3;
    r.w = ow; r.h = 150; r.y = t.y + 160; r.x = t.x + 32 + cual * (ow + gap);
    return r;
}
/* Parte `buf` (una entrada por linea, como llm_list_models) en `out` (punteros dentro de buf; cambia los \n por 0). Quita los \r,
 * los espacios de los extremos y las lineas vacias. Devuelve cuantas (como mucho max). */
static inline int pp_parte_lineas(char *buf, const char **out, int max)
{
    int n = 0;
    char *p = buf;
    while (p && *p && n < max) {
        char *fin = p; while (*fin && *fin != '\n') fin++;
        char sig = *fin; *fin = 0;
        char *a = p; while (*a == ' ' || *a == '\t') a++;
        char *z = fin; while (z > a && (z[-1] == ' ' || z[-1] == '\t' || z[-1] == '\r')) *--z = 0;
        if (*a) out[n++] = a;
        p = sig ? fin + 1 : fin;
    }
    return n;
}
/* el primer elemento visible para que `sel` quede dentro de una ventana de `vis` filas */
static inline int pp_desde(int sel, int vis, int n)
{
    if (vis <= 0 || n <= vis) return 0;
    int d = sel - vis / 2;
    if (d < 0) d = 0;
    if (d > n - vis) d = n - vis;
    return d;
}

/* ---------------------------------------------------------------- SOMA_403_PRIMEROS_MEMORIA: filas de ajustes */
enum { PPT_INTERRUPTOR = 0, PPT_SELECTOR, PPT_TEXTO };
/* fila i de ajustes (debajo del titulo y la explicacion) */
static inline struct pp_rect pp_fila_aj(uint32_t w, uint32_t h, int i)
{
    struct pp_rect t = pp_tarjeta(w, h), r;
    r.x = t.x + 32; r.w = t.w - 64; r.h = 50; r.y = t.y + 166 + i * 58;
    return r;
}
/* El valor de `clave` en un texto "a=1 b=hola c=" (lo que dice `memoria config`). 1 = esta (vacio vale). */
static inline int pp_conf_valor(const char *txt, const char *clave, char *out, unsigned cap)
{
    if (cap) out[0] = 0;
    if (!txt || !clave || !*clave) return 0;
    for (const char *p = txt; *p; p++) {
        if (p != txt && p[-1] != ' ' && p[-1] != '\n' && p[-1] != '\t') continue;
        const char *a = p, *b = clave;
        while (*b && *a == *b) { a++; b++; }
        if (*b || *a != '=') continue;
        a++;
        unsigned n = 0;
        while (*a && *a != ' ' && *a != '\n' && *a != '\t' && *a != '\r') { if (n + 1 < cap) out[n++] = *a; a++; }
        if (cap) out[n < cap ? n : cap - 1] = 0;
        return 1;
    }
    return 0;
}
/* siguiente indice en un ciclo de n (paso +1 o -1) */
static inline int pp_ciclo(int i, int paso, int n) { if (n <= 0) return 0; i = (i + paso) % n; return i < 0 ? i + n : i; }

#endif
