/* SOMA_373_MATEMATICO: el agente "el matematico".
 *   Cualquier pregunta de matematicas que llega a SOMA (orbe, chat, shell) pasa por aqui:
 *   1) si es un calculo directo ("cuanto es 2+2", "raiz cuadrada de 2", "deriva x^3 sin x") lo resuelve el motor exacto, sin modelo;
 *   2) si es un problema (enunciado), el modelo lo plantea pero NO calcula: cada operacion la pide al motor ("calc") y razona con los
 *      resultados exactos que recibe. La respuesta final se comprueba: toda cifra que no salga del enunciado o del motor se devuelve
 *      al modelo para que la calcule de verdad. */
#include <stdint.h>
#include "mate.h"
#include "matematico.h"

#include "llm.h"
#ifdef WEB_HOST_TEST
void *kmalloc(unsigned long n);
void kfree(void *p);
#else
#include "mem.h"
#endif
void kprint(const char *s);
/* SOMA_376_GRAFICAS: abrir la Calculadora con la grafica. En el nucleo, la del escritorio; en las pruebas del anfitrion no hay
 * escritorio (la prueba pone la suya con matematico_pon_abre_calculadora). Un puntero y no un simbolo debil: en macOS un debil sin
 * definir no enlaza (SOMA_377_GITHUB). */
#ifdef WEB_HOST_TEST
static void (*abre_calculadora)(const char *expr) = 0;
#else
void gui_open_calculadora(const char *expr);
static void (*abre_calculadora)(const char *expr) = gui_open_calculadora;
#endif
void matematico_pon_abre_calculadora(void (*f)(const char *expr)) { abre_calculadora = f; }
#ifdef WEB_HOST_TEST
static int (*resuelve_problema)(const char *m, char *o, uint32_t c) = 0;
#else
int problema_orbe(const char *m, char *o, uint32_t c);
static int (*resuelve_problema)(const char *m, char *o, uint32_t c) = problema_orbe;   /* SOMA_464_PROBLEMAS */
#endif
void matematico_pon_problemas(int (*f)(const char *mision, char *out, uint32_t cap)) { resuelve_problema = f; }

/* ---------------------------------------------------------------- texto */
static uint32_t slen(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cpy(char *d, const char *s, uint32_t cap) { uint32_t k = 0; if (!cap) return; while (s && s[k] && k + 1 < cap) { d[k] = s[k]; k++; } d[k] = 0; }
static void cat(char *d, const char *s, uint32_t cap) { uint32_t k = slen(d); while (s && *s && k + 1 < cap) d[k++] = *s++; if (cap) d[k < cap ? k : cap - 1] = 0; }
static int letra(int c) { return (c >= 'a' && c <= 'z') || c == '_' || c == 0xF1; }
static int cifra(int c) { return c >= '0' && c <= '9'; }
/* minusculas y sin tildes; los simbolos se quedan (ñ -> n, ¿¡ fuera) */
static void normaliza(const char *in, char *o, uint32_t cap)
{
    uint32_t k = 0;
    for (uint32_t i = 0; in[i] && k + 2 < cap; i++) {
        unsigned char c = (unsigned char)in[i];
        if (c == 0xC3 && in[i + 1]) {
            unsigned char d = (unsigned char)in[++i]; char r = 0;
            if (d == 0xA1 || d == 0x81) r = 'a'; else if (d == 0xA9 || d == 0x89) r = 'e'; else if (d == 0xAD || d == 0x8D) r = 'i';
            else if (d == 0xB3 || d == 0x93) r = 'o'; else if (d == 0xBA || d == 0x9A || d == 0xBC || d == 0x9C) r = 'u'; else if (d == 0xB1 || d == 0x91) r = 'n';
            if (r) { o[k++] = r; continue; }
            o[k++] = (char)c; o[k++] = (char)d; continue;
        }
        if (c == 0xC2 && (unsigned char)in[i + 1] == 0xBF) { i++; continue; }          /* ¿ */
        if (c == 0xC2 && (unsigned char)in[i + 1] == 0xA1) { i++; continue; }          /* ¡ */
        o[k++] = (char)(c >= 'A' && c <= 'Z' ? c + 32 : c);
    }
    o[k] = 0;
}
static int tiene(const char *s, const char *p)
{
    uint32_t n = slen(p);
    for (uint32_t i = 0; s[i]; i++) {
        uint32_t j = 0; while (j < n && s[i + j] == p[j]) j++;
        if (j == n && (i == 0 || !letra((unsigned char)s[i - 1]))) return 1;
    }
    return 0;
}
static int empieza(const char *s, const char *p) { uint32_t n = slen(p); for (uint32_t i = 0; i < n; i++) if (s[i] != p[i]) return 0; return !letra((unsigned char)s[n]); }
static int cuenta_numeros(const char *s)
{
    int n = 0;
    for (uint32_t i = 0; s[i]; i++) if (cifra(s[i]) && (i == 0 || !(cifra(s[i - 1]) || s[i - 1] == '.' || s[i - 1] == ','))) n++;
    return n;
}
/* reemplaza todas las apariciones de una palabra (con bordes) */
static void reemplaza(char *s, uint32_t cap, const char *de, const char *a)
{
    char *t = (char *)kmalloc(cap); if (!t) return;
    uint32_t n = slen(de), k = 0;
    for (uint32_t i = 0; s[i] && k + 1 < cap;) {
        uint32_t j = 0; while (j < n && s[i + j] == de[j]) j++;
        int borde_i = i == 0 || !letra((unsigned char)s[i - 1]) || !letra((unsigned char)de[0]);
        int borde_f = !letra((unsigned char)s[i + n]) || !letra((unsigned char)de[n - 1]);
        if (j == n && borde_i && borde_f) { for (const char *q = a; *q && k + 1 < cap; q++) t[k++] = *q; i += n; continue; }
        t[k++] = s[i++];
    }
    t[k] = 0;
    cpy(s, t, cap);
    kfree(t);
}
static void recorta(char *s)
{
    uint32_t n = slen(s), i = 0;
    while (s[i] == ' ' || s[i] == ',' || s[i] == ':') i++;
    if (i) { uint32_t k = 0; while (s[i]) s[k++] = s[i++]; s[k] = 0; n = k; }
    while (n && (s[n - 1] == ' ' || s[n - 1] == '?' || s[n - 1] == '.' || s[n - 1] == '!' || s[n - 1] == ',')) s[--n] = 0;
}
static int quita_prefijo(char *s, const char *p)
{
    if (!empieza(s, p)) return 0;
    uint32_t n = slen(p), k = 0; while (s[n] == ' ' || s[n] == ',' || s[n] == ':') n++;
    while (s[n]) s[k++] = s[n++];
    s[k] = 0;
    return 1;
}

/* ---------------------------------------------------------------- deteccion */
static const char *const EXCLUYE[] = { "recuerda", "recordatorio", "alarma", "temporizador", "avisame", "agenda", "cita ", "evento", "calendario",
    "correo", "email", "mail", "abre ", "abrir", "busca en internet", "investiga", "noticias", "programa ", "programa,", "codigo", "script", "python",
    "hoja de calculo", "excel", "documento", "procesador", "dibuja", "pinta", "paint", "cancion", "musica", "video", "foto", "vuelo", "hotel", "receta",
    "el tiempo en", "que tiempo hace", "traduce", "resume", "resumen", 0 };
static const char *const FUERTES[] = { "deriva", "derivada", "derivar", "integral", "integra", "integrar", "primitiva", "limite", "ecuacion", "ecuaciones",
    "inecuacion", "factoriza", "factorizar", "simplifica", "simplificar", "raiz cuadrada", "raiz cubica", "logaritmo", "determinante", "matriz", "matrices",
    "autovalor", "autovalores", "sumatorio", "sumatoria", "serie de", "maximo comun divisor", "minimo comun multiplo", "mcd", "mcm", "es primo", "numero primo",
    "factorial", "seno de", "coseno de", "tangente de", "hipotenusa", "pitagoras", "area de", "area del", "perimetro", "volumen de", "volumen del",
    "probabilidad", "porcentaje", "por ciento", "interes compuesto", "interes simple", "segundo grado", "polinomio", "fraccion", "fracciones", "potencia de",
    "elevado a", "al cuadrado", "al cubo", "radianes", "taylor", "diferencial", "trigonometr", "estadistica", "desviacion", "varianza", "combinaciones",
    "permutaciones", "binomial", "media de", "promedio de", "mediana", "regla de tres", "proporcion", "velocidad media", "aceleracion", "teorema", 0 };
static const char *const VERBOS[] = { "calcula", "calcular", "calculame", "calcule", "resuelve", "resolver", "resuelveme", "halla", "hallar", "averigua",
    "determina", "obten", "cuanto", "cuantos", "cuantas", "cual es el resultado", "demuestra", "comprueba", 0 };
static const char *const PREGUNTAS[] = { "que distancia", "que velocidad", "que tiempo", "cuanto tiempo", "que area", "que superficie", "cuanto mide",
    "cuanto miden", "cuanto pesa", "que porcentaje", "en total", "precio final", "cuanto pago", "cuanto me queda", "cuanto queda", "cuanto falta",
    "cuanto tarda", "cuanto tardan", "recorre", "a que hora se cruzan", "cuantos dias", "que fraccion", "que probabilidad", "que capital",
    "cuanto gana", "cuanto ahorra", "cuanto cuesta en total", "cuanto le toca", "cuanto corresponde", "que interes", "que cuota",
    "que altura", "altura maxima", "que alcance", "que fuerza", "que energia", "que intensidad", "que potencia", "que trabajo", "que aceleracion",
    "con que velocidad", "que masa", "que presion", 0 };   /* SOMA_464_PROBLEMAS: las de fisica */
/* SOMA_464_PROBLEMAS: los enunciados de fisica suelen traer un solo numero ("se deja caer desde 20 m: cuanto tarda?") */
static const char *const FISICA[] = { "se deja caer", "se lanza", "desde una altura", "caida libre", "plano inclinado", "rozamiento", "m/s", "km/h",
    "newton", "julios", "vatios", "ohmios", "resistencia de", "intensidad", "energia cinetica", "energia potencial", "movimiento rectilineo",
    "movimiento uniforme", "proyectil", "masa de", "gravedad", "aceleracion", "fuerza de", "una fuerza", "un muelle", "pendulo", "frecuencia de",
    "periodo de", "longitud de onda", "presion de", "densidad", "temperatura de", "calor especifico", "carga electrica", "campo electrico", 0 };
static int de_lista(const char *s, const char *const *l) { for (int i = 0; l[i]; i++) if (tiene(s, l[i])) return 1; return 0; }
static int palabra_ok(const char *w)
{
    static const char *const OK[] = { "sqrt", "sin", "cos", "tan", "ln", "log", "exp", "pi", "abs", "raiz", "sen", "asin", "acos", "atan",
                    "deriva", "integra", "resuelve", "limite", "factoriza", "simplifica", "expande", "det", "inversa", "mod", "mcd", "mcm", "inf",
                    "sinh", "cosh", "tanh", "fact", "factorial", "comb", "perm", "fib", "max", "min", "aprox", "taylor", "edo", "sumatorio", "esprimo",
                    "factores", "divisores", "ans", "cbrt", "log10", "log2", "gamma", "erf", "redondea", "suelo", "techo", "autovalores", "traspuesta",
                    "rango", "norma", "prodesc", "prodvect", "fraccion", "productorio", "sigprimo", "modpot", "raices", "cociente", "derecha", "izquierda", 0 };
    for (int k = 0; OK[k]; k++) { const char *a = OK[k]; uint32_t m = 0; while (a[m] && a[m] == w[m]) m++; if (!a[m] && !w[m]) return 1; }
    return 0;
}
static int parece_expresion(const char *s);
static int sin_palabras_raras(const char *s) { return parece_expresion(s) >= 0 && parece_expresion(s) != -2; }
static int hay_cifra(const char *s) { for (uint32_t i = 0; s[i]; i++) if (cifra(s[i])) return 1; return 0; }
/* el texto parece una expresion: cifras, operadores y nombres de funciones (-2 si hay palabras que no son de matematicas) */
static int parece_expresion(const char *s)
{
    int ops = 0, cifras = 0, letras_seguidas = 0, palabras_raras = 0;
    for (uint32_t i = 0; s[i]; i++) {
        char c = s[i];
        if (cifra(c)) cifras++;
        else if (c == '+' || c == '-' || c == '*' || c == '/' || c == '^' || c == '=' || c == '!' || c == '%') ops++;
        if (letra((unsigned char)c)) letras_seguidas++;
        else {
            if (letras_seguidas >= 2) {
                char w[24]; uint32_t L = (uint32_t)letras_seguidas < 23 ? (uint32_t)letras_seguidas : 23;
                for (uint32_t j = 0; j < L; j++) w[j] = s[i - (uint32_t)letras_seguidas + j];
                w[L] = 0;
                if (!palabra_ok(w)) palabras_raras++;
            }
            letras_seguidas = 0;
        }
    }
    if (letras_seguidas >= 2) {
        char w[24]; uint32_t L = (uint32_t)letras_seguidas < 23 ? (uint32_t)letras_seguidas : 23; uint32_t n = slen(s);
        for (uint32_t j = 0; j < L; j++) w[j] = s[n - (uint32_t)letras_seguidas + j];
        w[L] = 0;
        if (!palabra_ok(w)) palabras_raras++;
    }
    if (palabras_raras) return -2;
    (void)ops;
    return cifras > 0;
}
int matematico_should_handle(const char *mision)
{
    char *s = (char *)kmalloc(2048); if (!s) return 0;
    normaliza(mision, s, 2048);
    int r = 0;
    char *t = (char *)kmalloc(2048);
    if (t) {
        /* una expresion suelta (o "cuanto es <expresion>") */
        if (matematico_expresion(mision, t, 2048) == 1) r = 1;
        if (!r && matematico_grafica(mision, t, 2048)) r = 1;      /* SOMA_376_GRAFICAS: "dibuja x^2 - 4" */
        kfree(t);
    }
    if (!r && !de_lista(s, EXCLUYE)) {
        int nnum = cuenta_numeros(s);
        int fuerte = de_lista(s, FUERTES), verbo = de_lista(s, VERBOS);
        int expr = 0; for (uint32_t i = 0; s[i]; i++) if (s[i] == '^' || s[i] == '=' || ((s[i] == '+' || s[i] == '*' || s[i] == '/') && i && (cifra(s[i - 1]) || s[i - 1] == ' ' || s[i - 1] == 'x'))) expr = 1;
        int explica = (tiene(s, "que es") || tiene(s, "explica") || tiene(s, "explicame") || tiene(s, "que significa") || tiene(s, "para que sirve") || tiene(s, "historia")) && !nnum && !expr;
        if (fuerte && !explica && (nnum || expr || verbo)) r = 1;
        else if (verbo && expr) r = 1;
        else if (nnum >= 2 && (verbo || de_lista(s, PREGUNTAS))) r = 1;
        else if (nnum >= 1 && de_lista(s, FISICA) && (verbo || de_lista(s, PREGUNTAS) || tiene(s, "?"))) r = 1;          /* SOMA_464_PROBLEMAS */
        else if (nnum >= 1 && verbo && tiene(s, "problema")) r = 1;
        else if (nnum >= 1 && (tiene(s, "cuanto es") || tiene(s, "cuanto son") || tiene(s, "cuanto da") || tiene(s, "cuanto vale") || tiene(s, "cuanto sale"))) r = 1;
    }
    kfree(s);
    return r;
}

/* ---------------------------------------------------------------- de la frase a la expresion */
/* "la derivada de F" -> "deriva(F)"; "integral de F entre a y b" -> "integra(F, x, a, b)"... */
static int envuelve(char *s, uint32_t cap, const char *const *pref, const char *fn)
{
    for (int i = 0; pref[i]; i++) {
        if (!quita_prefijo(s, pref[i])) continue;
        char *t = (char *)kmalloc(cap); if (!t) return 0;
        cpy(t, fn, cap); cat(t, "(", cap); cat(t, s, cap); cat(t, ")", cap);
        cpy(s, t, cap); kfree(t);
        return 1;
    }
    return 0;
}
/* busca " sep " y parte el texto en dos */
static int parte(const char *s, const char *sep, char *a, char *b, uint32_t cap)
{
    uint32_t n = slen(sep);
    for (uint32_t i = 0; s[i]; i++) {
        uint32_t j = 0; while (j < n && s[i + j] == sep[j]) j++;
        if (j == n) {
            uint32_t k = 0; for (uint32_t m = 0; m < i && k + 1 < cap; m++) a[k++] = s[m]; a[k] = 0;
            cpy(b, s + i + n, cap);
            return 1;
        }
    }
    return 0;
}
int matematico_expresion(const char *frase, char *out, uint32_t cap)
{
    char *s = (char *)kmalloc(cap + 64), *a = (char *)kmalloc(cap), *b = (char *)kmalloc(cap), *c = (char *)kmalloc(cap);
    if (!s || !a || !b || !c) { if (s) kfree(s); if (a) kfree(a); if (b) kfree(b); if (c) kfree(c); return 0; }
    normaliza(frase, s, cap);
    recorta(s);
    static const char *const CORTESIA[] = { "oye", "soma", "por favor", "porfa", "dime", "me dices", "podrias decirme", "puedes decirme", "sabes",
        "calcula", "calculame", "calcular", "calcule", "cuanto es", "cuanto son", "cuanto da", "cuanto vale", "cuanto sale", "cuanto resulta",
        "cual es el resultado de", "el resultado de", "que da", "que resultado da", "cuanto", "hazme", "haz", "resultado de", "el valor de", "evalua", 0 };
    for (int vuelta = 0; vuelta < 6; vuelta++) { int q = 0; for (int i = 0; CORTESIA[i]; i++) q |= quita_prefijo(s, CORTESIA[i]); recorta(s); if (!q) break; }
    reemplaza(s, cap, "por favor", "");
    recorta(s);
    /* ordenes en palabras */
    static const char *const P_DER[] = { "la derivada de", "derivada de", "deriva", "derivar", "la derivada", 0 };
    static const char *const P_FAC[] = { "factoriza", "factorizar", "descompon en factores", "descompon", "los factores primos de", "factores primos de", 0 };
    static const char *const P_SIM[] = { "simplifica", "simplificar", 0 };
    static const char *const P_EXP[] = { "expande", "desarrolla", "desarrollar", "expandir", 0 };
    static const char *const P_RES[] = { "resuelve la ecuacion", "resuelve el sistema", "resuelve", "resolver", "resuelveme", "soluciona", 0 };
    static const char *const P_RAI[] = { "la raiz cuadrada de", "raiz cuadrada de", "raiz de", 0 };
    static const char *const P_CUB[] = { "la raiz cubica de", "raiz cubica de", 0 };
    static const char *const P_FCT[] = { "el factorial de", "factorial de", 0 };
    static const char *const P_LN[] = { "el logaritmo neperiano de", "logaritmo neperiano de", "el logaritmo natural de", "logaritmo natural de", 0 };
    static const char *const P_LOG[] = { "el logaritmo de", "logaritmo de", "el logaritmo decimal de", "logaritmo decimal de", 0 };
    static const char *const P_SEN[] = { "el seno de", "seno de", 0 };
    static const char *const P_COS[] = { "el coseno de", "coseno de", 0 };
    static const char *const P_TAN[] = { "la tangente de", "tangente de", 0 };
    static const char *const P_DET[] = { "el determinante de", "determinante de", 0 };
    static const char *const P_INV[] = { "la inversa de", "inversa de", 0 };
    int envuelta = 0;
    if (!envuelta) envuelta = envuelve(s, cap, P_DER, "deriva");
    if (!envuelta) envuelta = envuelve(s, cap, P_FAC, "factoriza");
    if (!envuelta) envuelta = envuelve(s, cap, P_SIM, "simplifica");
    if (!envuelta) envuelta = envuelve(s, cap, P_EXP, "expande");
    if (!envuelta) envuelta = envuelve(s, cap, P_RES, "resuelve");
    if (!envuelta) envuelta = envuelve(s, cap, P_RAI, "sqrt");
    if (!envuelta) envuelta = envuelve(s, cap, P_CUB, "cbrt");
    if (!envuelta) envuelta = envuelve(s, cap, P_FCT, "factorial");
    if (!envuelta) envuelta = envuelve(s, cap, P_LN, "ln");
    if (!envuelta) envuelta = envuelve(s, cap, P_LOG, "log");
    if (!envuelta) envuelta = envuelve(s, cap, P_SEN, "sin");
    if (!envuelta) envuelta = envuelve(s, cap, P_COS, "cos");
    if (!envuelta) envuelta = envuelve(s, cap, P_TAN, "tan");
    if (!envuelta) envuelta = envuelve(s, cap, P_DET, "det");
    if (!envuelta) envuelta = envuelve(s, cap, P_INV, "inversa");
    /* integral de F [entre a y b | de a a b] */
    if (!envuelta && (quita_prefijo(s, "la integral de") || quita_prefijo(s, "integral de") || quita_prefijo(s, "integra") || quita_prefijo(s, "integrar"))) {
        if (parte(s, " entre ", a, b, cap) && parte(b, " y ", b, c, cap)) { cpy(s, "integra(", cap); cat(s, a, cap); cat(s, ", x, ", cap); cat(s, b, cap); cat(s, ", ", cap); cat(s, c, cap); cat(s, ")", cap); }
        else if (parte(s, " desde ", a, b, cap) && parte(b, " hasta ", b, c, cap)) { cpy(s, "integra(", cap); cat(s, a, cap); cat(s, ", x, ", cap); cat(s, b, cap); cat(s, ", ", cap); cat(s, c, cap); cat(s, ")", cap); }
        else { cpy(a, s, cap); cpy(s, "integra(", cap); cat(s, a, cap); cat(s, ")", cap); }
        envuelta = 1;
    }
    /* limite de F cuando x tiende a A */
    if (!envuelta && (quita_prefijo(s, "el limite de") || quita_prefijo(s, "limite de") || quita_prefijo(s, "limite"))) {
        if (parte(s, " cuando ", a, b, cap) && parte(b, " tiende a ", b, c, cap)) {
            recorta(b);
            const char *lado = "";
            if (parte(c, " por la derecha", c, a, cap)) lado = ", derecha"; else if (parte(c, " por la izquierda", c, a, cap)) lado = ", izquierda";
            if (empieza(c, "infinito")) cpy(c, "inf", cap);
            char *t = (char *)kmalloc(cap); if (t) { cpy(t, "limite(", cap); cat(t, a, cap); cat(t, ", ", cap); cat(t, b, cap); cat(t, ", ", cap); cat(t, c, cap); cat(t, lado, cap); cat(t, ")", cap); cpy(s, t, cap); kfree(t); }
            envuelta = 1;
        }
    }
    /* mcd / mcm de a y b; "es primo N" */
    if (!envuelta && (quita_prefijo(s, "el maximo comun divisor de") || quita_prefijo(s, "maximo comun divisor de") || quita_prefijo(s, "el mcd de") || quita_prefijo(s, "mcd de"))) { reemplaza(s, cap, " y ", ", "); cpy(a, s, cap); cpy(s, "mcd(", cap); cat(s, a, cap); cat(s, ")", cap); envuelta = 1; }
    if (!envuelta && (quita_prefijo(s, "el minimo comun multiplo de") || quita_prefijo(s, "minimo comun multiplo de") || quita_prefijo(s, "el mcm de") || quita_prefijo(s, "mcm de"))) { reemplaza(s, cap, " y ", ", "); cpy(a, s, cap); cpy(s, "mcm(", cap); cat(s, a, cap); cat(s, ")", cap); envuelta = 1; }
    if (!envuelta && (quita_prefijo(s, "es primo el") || quita_prefijo(s, "es primo") || quita_prefijo(s, "es el numero"))) { if (parte(s, " primo", a, b, cap)) cpy(s, a, cap); cpy(a, s, cap); cpy(s, "esprimo(", cap); cat(s, a, cap); cat(s, ")", cap); envuelta = 1; }
    if (!envuelta && parte(s, " es primo", a, b, cap) && !b[0]) { quita_prefijo(a, "el"); quita_prefijo(a, "es"); cpy(s, "esprimo(", cap); cat(s, a, cap); cat(s, ")", cap); envuelta = 1; }
    /* porcentajes: "el 15% de 80", "15 por ciento de 80" */
    reemplaza(s, cap, "por ciento de", "% *");
    reemplaza(s, cap, "por ciento", "%");
    reemplaza(s, cap, "% de", "% *");
    quita_prefijo(s, "el");
    /* operadores en palabras */
    reemplaza(s, cap, "multiplicado por", "*");
    reemplaza(s, cap, "dividido entre", "/");
    reemplaza(s, cap, "dividido por", "/");
    reemplaza(s, cap, "elevado al", "^");
    reemplaza(s, cap, "elevado a", "^");
    reemplaza(s, cap, "al cuadrado", "^2");
    reemplaza(s, cap, "al cubo", "^3");
    reemplaza(s, cap, "grados", "\xC2\xB0");
    reemplaza(s, cap, "mas", "+");
    reemplaza(s, cap, "menos", "-");
    reemplaza(s, cap, "por", "*");
    reemplaza(s, cap, "entre", "/");
    reemplaza(s, cap, "infinito", "inf");
    /* "3 x 4" entre cifras: por */
    for (uint32_t i = 1; s[i] && s[i + 1] && s[i + 2]; i++) if (s[i] == 'x' && s[i - 1] == ' ' && s[i + 1] == ' ' && i >= 2 && cifra(s[i - 2]) && cifra(s[i + 2])) s[i] = '*';
    recorta(s);
    mate_coma_decimal(s, out, cap);
    /* sin palabras que no sean de matematicas, y con algo que calcular */
    int r = sin_palabras_raras(out) && (hay_cifra(out) || envuelta);
    if (r) {
        int util = 0; for (uint32_t i = 0; out[i]; i++) if (cifra(out[i]) || out[i] == 'x' || out[i] == '(') util = 1;
        if (!util) r = 0;
    }
    kfree(s); kfree(a); kfree(b); kfree(c);
    return r;
}

/* ---------------------------------------------------------------- SOMA_376_GRAFICAS: "dibuja x^2 - 4"
 * "dibuja / representa / grafica / traza / pinta [la grafica de | la funcion] F [y G] [entre a y b | desde a hasta b]" -> grafica([F, G], x, a, b).
 * F tiene que ser una expresion en x (sin palabras que no sean de matematicas): "dibuja un gato" no es una grafica. */
static void palabras_a_operadores(char *s, uint32_t cap)
{
    reemplaza(s, cap, "multiplicado por", "*"); reemplaza(s, cap, "dividido entre", "/"); reemplaza(s, cap, "dividido por", "/");
    reemplaza(s, cap, "elevado al", "^"); reemplaza(s, cap, "elevado a", "^"); reemplaza(s, cap, "al cuadrado", "^2"); reemplaza(s, cap, "al cubo", "^3");
    reemplaza(s, cap, "mas", "+"); reemplaza(s, cap, "menos", "-"); reemplaza(s, cap, "por", "*");
    reemplaza(s, cap, "seno de x", "sin(x)"); reemplaza(s, cap, "coseno de x", "cos(x)"); reemplaza(s, cap, "tangente de x", "tan(x)");
    reemplaza(s, cap, "raiz de x", "sqrt(x)"); reemplaza(s, cap, "logaritmo de x", "ln(x)"); reemplaza(s, cap, "sen", "sin");
    { uint32_t k = 0; for (uint32_t i = 0; s[i]; i++) { if (s[i] == ' ' && s[i + 1] == '^') continue; s[k++] = s[i]; } s[k] = 0; }   /* "x ^2" -> "x^2" */
    recorta(s);
}
int matematico_grafica(const char *frase, char *out, uint32_t cap)
{
    uint32_t C = 1024;
    char *s = (char *)kmalloc(C), *a = (char *)kmalloc(C), *b = (char *)kmalloc(C), *c = (char *)kmalloc(C);
    int ok = 0;
    if (!s || !a || !b || !c) goto fin;
    normaliza(frase, s, C); recorta(s);
    static const char *const CORT[] = { "oye", "soma", "por favor", "porfa", "puedes", "podrias", "me", "quiero que", "quiero", 0 };
    for (int v = 0; v < 4; v++) { int q = 0; for (int i = 0; CORT[i]; i++) q |= quita_prefijo(s, CORT[i]); recorta(s); if (!q) break; }
    static const char *const VERBO[] = { "dibujame", "dibuja", "dibujar", "representame", "representa", "representar", "graficame", "grafica", "graficar",
        "trazame", "traza", "trazar", "pintame", "pinta", "pintar", "hazme la grafica de", "haz la grafica de", "muestrame la grafica de", "ensename la grafica de",
        "dame la grafica de", "ver la grafica de", "la grafica de", 0 };
    int verbo = 0; for (int i = 0; VERBO[i] && !verbo; i++) verbo = quita_prefijo(s, VERBO[i]);
    if (!verbo) goto fin;
    recorta(s);
    static const char *const REL[] = { "me", "la grafica de", "la grafica", "el grafico de", "la funcion", "las funciones", "la curva", "la recta", "la parabola",
        "f(x) =", "f(x)=", "y =", "y=", 0 };
    for (int v = 0; v < 4; v++) { int q = 0; for (int i = 0; REL[i]; i++) q |= quita_prefijo(s, REL[i]); recorta(s); if (!q) break; }
    reemplaza(s, C, "por favor", ""); recorta(s);
    /* el intervalo */
    char ia[64] = "", ib[64] = "";
    if (parte(s, " entre ", a, b, C) && parte(b, " y ", b, c, C)) { cpy(s, a, C); cpy(ia, b, sizeof ia); cpy(ib, c, sizeof ib); }
    else if (parte(s, " desde ", a, b, C) && parte(b, " hasta ", b, c, C)) { cpy(s, a, C); cpy(ia, b, sizeof ia); cpy(ib, c, sizeof ib); }
    else if (parte(s, " de x = ", a, b, C) && parte(b, " a ", b, c, C)) { cpy(s, a, C); cpy(ia, b, sizeof ia); cpy(ib, c, sizeof ib); }
    recorta(ia); recorta(ib);
    reemplaza(ia, sizeof ia, "menos", "-"); reemplaza(ib, sizeof ib, "menos", "-");
    /* las funciones: separadas por " y ", "," o ";" */
    reemplaza(s, C, " y ", ";");
    char lista[900]; lista[0] = 0; int nf = 0;
    {
        const char *p = s;
        while (*p && nf < 4) {
            uint32_t k = 0; int prof = 0;
            while (*p && !(prof == 0 && (*p == ';' || *p == ',')) && k + 1 < C) { if (*p == '(' || *p == '[') prof++; if (*p == ')' || *p == ']') prof--; c[k++] = *p++; }
            c[k] = 0; if (*p) p++;
            recorta(c); if (!c[0]) continue;
            palabras_a_operadores(c, C);
            mate_coma_decimal(c, b, C);
            /* una expresion en x, sin palabras raras */
            int tiene_x = 0; for (uint32_t i = 0; b[i]; i++) if (b[i] == 'x' && (i == 0 || !letra((unsigned char)b[i - 1])) && !letra((unsigned char)b[i + 1])) tiene_x = 1;
            if (!tiene_x || parece_expresion(b) == -2) goto fin;
            if (nf) cat(lista, ", ", sizeof lista);
            cat(lista, b, sizeof lista); nf++;
        }
    }
    if (!nf) goto fin;
    cpy(out, "grafica(", cap);
    if (nf > 1) { cat(out, "[", cap); cat(out, lista, cap); cat(out, "]", cap); } else cat(out, lista, cap);
    if (ia[0] && ib[0] && parece_expresion(ia) != -2 && parece_expresion(ib) != -2) { cat(out, ", x, ", cap); cat(out, ia, cap); cat(out, ", ", cap); cat(out, ib, cap); }
    cat(out, ")", cap);
    ok = 1;
fin:
    if (s) kfree(s);
    if (a) kfree(a);
    if (b) kfree(b);
    if (c) kfree(c);
    return ok;
}

/* ---------------------------------------------------------------- orquestacion con el modelo */
#define MAX_CALC 16
struct paso { char orden[320]; char res[700]; f64 v; int es_num; };
struct trabajo {
    struct mate_sesion ses;
    struct mate_res r;
    struct paso p[MAX_CALC]; int np;
    char prompt[14000];
    char resp[4096];
    char accion[24], cmd[600], verdict[3000];
};
static void prompt_base(struct trabajo *w, const char *mision)
{
    uint32_t cap = sizeof w->prompt;
    cpy(w->prompt,
        "IDENTIDAD: Eres EL MATEMATICO de SOMA. Resuelves problemas de matematicas, pero NUNCA calculas de memoria: TODA operacion, "
        "por sencilla que sea (incluso 2+2), se la pides al motor matematico exacto de SOMA con la accion calc, que te devuelve el resultado "
        "exacto (fracciones, radicales, simbolico) y su aproximacion decimal. Tu planteas el problema, eliges las operaciones, interpretas "
        "los resultados y redactas la respuesta.\n"
        "FORMATO (solo JSON): {\"thought\":\"breve\",\"action\":\"calc\",\"cmd\":\"<expresion para el motor>\"} o "
        "{\"thought\":\"breve\",\"action\":\"final\",\"verdict\":\"<respuesta para el usuario en castellano>\"}\n"
        "REGLAS: 1) Un calculo por paso; puedes guardar valores (a := 3) y usar ans (el ultimo resultado). 2) En la respuesta final usa SOLO "
        "cifras que te haya dado el motor (copiadas tal cual, o redondeadas diciendo que es aproximado) o que esten en el enunciado. "
        "3) Explica el planteamiento en pocas lineas y da el resultado con sus unidades. 4) Si el motor da un error, corrige la expresion. "
        "5) Decimales con punto.\n", cap);
    cat(w->prompt, "MOTOR:\n", cap);
    cat(w->prompt, mate_ayuda(), cap);
    cat(w->prompt, "\n\nPROBLEMA: ", cap);
    cat(w->prompt, mision, cap);
    cat(w->prompt, "\n", cap);
}
static void historial(struct trabajo *w, const char *aviso)
{
    uint32_t cap = sizeof w->prompt;
    if (w->np) cat(w->prompt, "\nCALCULOS HECHOS POR EL MOTOR (resultados exactos):\n", cap);
    for (int i = 0; i < w->np; i++) {
        char n[8]; n[0] = '['; n[1] = (char)('1' + (i >= 9 ? 0 : i)); n[2] = ']'; n[3] = ' '; n[4] = 0;
        if (i >= 9) { n[1] = (char)('0' + (i + 1) / 10); n[2] = (char)('0' + (i + 1) % 10); n[3] = ']'; n[4] = ' '; n[5] = 0; }
        cat(w->prompt, n, cap); cat(w->prompt, "calc ", cap); cat(w->prompt, w->p[i].orden, cap); cat(w->prompt, "  ->  ", cap); cat(w->prompt, w->p[i].res, cap); cat(w->prompt, "\n", cap);
    }
    if (aviso && *aviso) { cat(w->prompt, "\nAVISO DEL VERIFICADOR: ", cap); cat(w->prompt, aviso, cap); cat(w->prompt, "\n", cap); }
    cat(w->prompt, "\nSiguiente paso (JSON):", cap);
}
/* la siguiente cifra de s desde *i (con punto o coma decimal); 0 si no hay mas */
static int sig_num(const char *s, uint32_t *i, char *num, uint32_t cap, f64 *v)
{
    uint32_t k = *i;
    while (s[k] && !(cifra(s[k]) && !(k > 0 && (letra((unsigned char)s[k - 1]) || (s[k - 1] >= 'A' && s[k - 1] <= 'Z') || cifra(s[k - 1]))))) k++;
    if (!s[k]) { *i = k; return 0; }
    uint32_t n = 0;
    while (s[k] && (cifra(s[k]) || ((s[k] == '.' || s[k] == ',') && cifra(s[k + 1]))) && n + 1 < cap) { num[n++] = s[k] == ',' ? '.' : s[k]; k++; }
    num[n] = 0;
    *i = k;
    *v = f64_parse(num, 0);
    return 1;
}
static f64 fabs_(f64 x) { return x & ~(1ULL << 63); }
/* la cifra sale del enunciado, de una orden o de un resultado del motor (exacta, o un redondeo suyo) */
static int cifra_conocida(struct trabajo *w, const char *mision, const char *num, f64 v)
{
    if (slen(num) <= 1) return 1;                                                    /* 0..9: pasos, exponentes */
    /* p% del enunciado escrito como 1 + p/100, 1 - p/100, p/100 o 100 - p */
    { uint32_t q = 0; char m[64]; f64 p;
      while (sig_num(mision, &q, m, sizeof m, &p)) {
          f64 cien = f64_from_i64(100), c[4];
          c[0] = f64_add(F64_ONE, f64_div(p, cien)); c[1] = f64_sub(F64_ONE, f64_div(p, cien)); c[2] = f64_div(p, cien); c[3] = f64_sub(cien, p);
          for (int i = 0; i < 4; i++) if (f64_lt(fabs_(f64_sub(c[i], v)), f64_parse("1e-12", 0))) return 1;
      } }
    if (f64_lt(v, f64_from_i64(13)) && f64_is_int(v)) return 1;
    const char *fuentes[MAX_CALC * 2 + 1]; int nf = 0;
    fuentes[nf++] = mision;
    for (int i = 0; i < w->np; i++) { fuentes[nf++] = w->p[i].orden; fuentes[nf++] = w->p[i].res; }
    for (int i = 0; i < nf; i++) {
        const char *s = fuentes[i]; char m[64]; f64 u; uint32_t q = 0;
        if (!s) continue;
        /* tal cual en el texto */
        uint32_t n = slen(num);
        for (uint32_t j = 0; s[j]; j++) { uint32_t t = 0; while (t < n && (s[j + t] == num[t] || (num[t] == '.' && s[j + t] == ','))) t++; if (t == n && !cifra(s[j + n]) && (j == 0 || !cifra(s[j - 1]))) return 1; }
        /* o como redondeo de un valor */
        while (sig_num(s, &q, m, sizeof m, &u)) {
            if (f64_eq(u, v)) return 1;
            int dec = 0; const char *pt = num; while (*pt && *pt != '.') pt++; if (*pt) { pt++; while (cifra(*pt)) { dec++; pt++; } }
            f64 esc = f64_pow(f64_from_i64(10), f64_from_i64(dec));
            /* el valor, o en tanto por ciento (x 100), redondeado como lo escribe el modelo */
            for (int pc = 0; pc < 2; pc++) {
                f64 uu = pc ? f64_mul(u, f64_from_i64(100)) : u;
                f64 ru = f64_div(f64_round(f64_mul(uu, esc)), esc);
                if (f64_lt(fabs_(f64_sub(ru, v)), f64_div(f64_parse("0.51", 0), esc))) return 1;
            }
        }
    }
    return 0;
}
static int verifica_final(struct trabajo *w, const char *mision, const char *txt, char *aviso, uint32_t cap)
{
    char num[64]; f64 v; int malas = 0; uint32_t q = 0;
    aviso[0] = 0;
    char lista[300]; lista[0] = 0;
    while (1) {
        uint32_t q0 = q;
        if (!sig_num(txt, &q, num, sizeof num, &v)) break;
        if (cifra_conocida(w, mision, num, v)) continue;
        /* "C(4,2)": con coma puede ser una lista y no un decimal */
        int coma = 0; for (uint32_t j = q0; j < q; j++) if (txt[j] == ',') coma = 1;
        if (coma) {
            int bien = 1; char parte_[64]; uint32_t k = 0;
            for (const char *t = num;; t++) {
                if (*t == '.' || !*t) { parte_[k] = 0; if (k && !cifra_conocida(w, mision, parte_, f64_parse(parte_, 0))) bien = 0; k = 0; if (!*t) break; continue; }
                if (k + 1 < sizeof parte_) parte_[k++] = *t;
            }
            if (bien) continue;
        }
        if (malas < 6) { if (lista[0]) cat(lista, ", ", sizeof lista); cat(lista, num, sizeof lista); }
        malas++;
    }
    if (malas) {
        cpy(aviso, "estas cifras de tu respuesta no salen de ningun calculo del motor ni del enunciado: ", cap);
        cat(aviso, lista, cap);
        cat(aviso, ". Calculalas con calc (no de memoria) y vuelve a responder.", cap);
    }
    return malas;
}
static void apunta_calculo(struct trabajo *w, const char *orden)
{
    if (w->np >= MAX_CALC) { for (int i = 1; i < MAX_CALC; i++) w->p[i - 1] = w->p[i]; w->np = MAX_CALC - 1; }
    struct paso *p = &w->p[w->np++];
    cpy(p->orden, orden, sizeof p->orden);
    char *o = (char *)kmalloc(4096);
    mate_evalua(&w->ses, orden, &w->r);
    if (o) { mate_formatea(&w->r, o, 4096); cpy(p->res, o, sizeof p->res); kfree(o); }
    p->es_num = w->r.es_num; p->v = w->r.valor;
    kprint("[MATEMATICO] calc "); kprint(orden); kprint(" -> "); kprint(p->res); kprint("\n");
}
static void respuesta_directa(const char *expr, struct mate_res *r, char *out, uint32_t cap)
{
    char *o = (char *)kmalloc(4096);
    out[0] = 0;
    if (!o) return;
    mate_formatea(r, o, 4096);
    if (!r->ok) { cpy(out, "El motor matematico no ha podido calcularlo: ", cap); cat(out, r->err, cap); cat(out, ".", cap); kfree(o); return; }
    cat(out, expr, cap);
    if (r->tipo[0] == 's' && r->tipo[1] == 'o') cat(out, "\nSoluciones: ", cap);       /* soluciones */
    else if (r->tipo[0] == 'a') cat(out, "\nGuardado: ", cap);                      /* asignacion */
    else cat(out, " = ", cap);
    cat(out, o, cap);
    cat(out, "\n(Calculado por el motor matematico exacto de SOMA.)", cap);
    kfree(o);
}
int matematico_directo(const char *mision, char *out, uint32_t cap)
{
    out[0] = 0;
    char *ex = (char *)kmalloc(2048);
    struct mate_res *r = (struct mate_res *)kmalloc(sizeof *r);
    int hecho = 0;
    if (ex && r && matematico_grafica(mision, ex, 2048)) {            /* SOMA_376_GRAFICAS: se dibuja en la Calculadora */
        mate_evalua(0, ex, r);
        kprint("[MATEMATICO] grafica: "); kprint(ex); kprint("\n");
        if (r->ok) {
            if (abre_calculadora) abre_calculadora(ex);
            cpy(out, abre_calculadora ? "Te la dibujo en la Calculadora. " : "", cap);
            cat(out, r->txt, cap);
            cat(out, "\n(Analizado por el motor matematico exacto de SOMA.)", cap);
        } else { cpy(out, "No puedo dibujar eso: ", cap); cat(out, r->err, cap); cat(out, ".", cap); }
        kfree(ex); kfree(r);
        return 1;
    }
    if (ex && r && matematico_expresion(mision, ex, 2048) == 1) {
        mate_evalua(0, ex, r);
        if (r->ok) {
            kprint("[MATEMATICO] calculo directo: "); kprint(ex); kprint("\n");
            respuesta_directa(ex, r, out, cap);
            hecho = 1;
        }
    }
    if (ex) kfree(ex);
    if (r) kfree(r);
    return hecho;
}
int matematico_run(const char *mision, char *out, uint32_t cap)
{
    out[0] = 0;
    /* 1) calculo directo, sin modelo */
    if (matematico_directo(mision, out, cap)) return 1;
    /* SOMA_464_PROBLEMAS: un problema con enunciado, por fases y a la vista en la Calculadora */
    if (resuelve_problema && resuelve_problema(mision, out, cap) == 1) return 1;
    out[0] = 0;
    struct trabajo *w = (struct trabajo *)kmalloc(sizeof *w);
    if (!w) { cpy(out, "No hay memoria para el matematico.", cap); return 0; }
    uint8_t *z = (uint8_t *)w; for (uint32_t i = 0; i < sizeof *w; i++) z[i] = 0;
    /* 2) el modelo plantea; el motor calcula */
    kprint("[MATEMATICO] El modelo plantea el problema y cada calculo lo hace el motor exacto.\n");
    char aviso[600]; aviso[0] = 0;
    int correcciones = 0, ok = 0, fallos_llm = 0;
    for (int paso = 0; paso < 20; paso++) {
        prompt_base(w, mision);
        historial(w, aviso);
        aviso[0] = 0;
        w->resp[0] = 0;
        if (!llm_chat_json(w->prompt, w->resp, sizeof w->resp, 120000)) {
            if (++fallos_llm >= 2) break;
            continue;
        }
        w->accion[0] = w->cmd[0] = w->verdict[0] = 0;
        llm_json_get(w->resp, "action", w->accion, sizeof w->accion);
        llm_json_get(w->resp, "cmd", w->cmd, sizeof w->cmd);
        llm_json_get(w->resp, "verdict", w->verdict, sizeof w->verdict);
        if (w->accion[0] == 'c' || (w->accion[0] == 't' && w->cmd[0])) {                /* calc (o tool con calc ...) */
            char *c = w->cmd;
            if (c[0] == 'c' && c[1] == 'a' && c[2] == 'l' && c[3] == 'c' && c[4] == ' ') c += 5;
            if (!*c) { cpy(aviso, "la accion calc necesita una expresion en cmd", sizeof aviso); continue; }
            apunta_calculo(w, c);
            continue;
        }
        if (w->accion[0] == 'f') {
            if (!w->verdict[0]) { cpy(aviso, "falta la respuesta en verdict", sizeof aviso); continue; }
            if (!w->np && correcciones < 2) { cpy(aviso, "no has pedido ningun calculo al motor: haz las operaciones con calc antes de responder", sizeof aviso); correcciones++; continue; }
            if (verifica_final(w, mision, w->verdict, aviso, sizeof aviso) && correcciones < 2) { correcciones++; kprint("[MATEMATICO] verificador: "); kprint(aviso); kprint("\n"); continue; }
            cpy(out, w->verdict, cap);
            if (aviso[0]) { cat(out, "\n(Aviso: hay cifras que el motor no ha comprobado.)", cap); }
            /* los calculos, para que se vea de donde sale cada cifra */
            cat(out, "\n\nCalculos del motor matematico exacto:", cap);
            for (int i = 0; i < w->np; i++) { cat(out, "\n  ", cap); cat(out, w->p[i].orden, cap); cat(out, "  ->  ", cap); cat(out, w->p[i].res, cap); }
            ok = 1;
            break;
        }
        cpy(aviso, "accion desconocida: usa calc o final", sizeof aviso);
    }
    if (!ok && !out[0]) {
        if (w->np) {
            cpy(out, "No he terminado de razonar el problema, pero estos son los calculos exactos que llevo:", cap);
            for (int i = 0; i < w->np; i++) { cat(out, "\n  ", cap); cat(out, w->p[i].orden, cap); cat(out, "  ->  ", cap); cat(out, w->p[i].res, cap); }
        } else {
            cpy(out, "No tengo el modelo de IA disponible para plantear el problema. Si me das la operacion la calculo con el motor exacto "
                     "(por ejemplo: resuelve(x^2-5x+6=0), integra(x*e^x, x), 15% * 80).", cap);
        }
    }
    kfree(w);
    return ok;
}
