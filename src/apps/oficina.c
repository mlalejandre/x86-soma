/* SOMA_369_OFICINA: ver oficina.h */
#include <stdint.h>
#include <stddef.h>
#include "oficina.h"
#ifndef OFICINA_PURA
#include "doc.h"
#include "doc_core.h"
#include "doc_ia.h"
#include "hoja.h"
#include "hoja_core.h"
#include "hoja_integra.h"
#include "gui.h"
#include "fs.h"
#include "mem.h"
#include "llm.h"
#include "inv_tema.h"
#include "rtc.h"
#include "hora.h"
#endif

static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) ++n; return n; }
static void put(char *o, uint32_t cap, uint32_t *p, const char *s) { if (!cap) return; uint32_t q = *p; if (q >= cap) { o[cap - 1] = 0; return; } while (s && *s && q + 1 < cap) o[q++] = *s++; o[q] = 0; *p = q; }   /* SOMA_642_GCC15 */
static void cpy(char *d, uint32_t cap, const char *s) { uint32_t p = 0; if (cap) d[0] = 0; put(d, cap, &p, s); }
static char baja(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }
/* palabra o frase entera, sin mayusculas (las tildes del texto se comparan tal cual: las listas llevan las dos formas) */
static int tiene(const char *s, const char *w)
{
    uint32_t n = sl(w);
    for (const char *p = s; *p; ++p) {
        if (p != s && ((baja(p[-1]) >= 'a' && baja(p[-1]) <= 'z') || (uint8_t)p[-1] >= 0x80)) continue;
        uint32_t i = 0; while (i < n && p[i] && baja(p[i]) == w[i]) ++i;
        if (i == n && !((baja(p[n]) >= 'a' && baja(p[n]) <= 'z') || (uint8_t)p[n] >= 0x80)) return 1;
    }
    return 0;
}

/* ---------------------------------------------------------------- piezas puras */
void of_titulo(const char *md, char *out, uint32_t cap)
{
    if (cap) out[0] = 0;
    const char *l = md, *uno = 0;
    while (l && *l) {
        const char *q = l; while (*q == ' ') ++q;
        const char *fin = q; while (*fin && *fin != '\n') ++fin;
        if (*q == '#') { uno = q; break; }
        if (!uno && fin > q) uno = q;
        l = *fin ? fin + 1 : fin;
    }
    if (!uno) return;
    while (*uno == '#' || *uno == ' ' || *uno == '>' || *uno == '-') ++uno;
    uint32_t k = 0;
    for (const char *p = uno; *p && *p != '\n' && k + 1 < cap && k < 70; ++p) {
        if (*p == '*' || *p == '_' || *p == '`' || *p == '~' || *p == '\r') continue;
        out[k++] = *p;
    }
    while (k && (out[k - 1] == ' ' || out[k - 1] == ':' || out[k - 1] == '.')) --k;
    out[k] = 0;
    /* que no quede un caracter UTF-8 a medias */
    while (k && ((uint8_t)out[k - 1] & 0x80)) { uint32_t i = k - 1; while (i && ((uint8_t)out[i] & 0xC0) == 0x80) --i; uint8_t c = (uint8_t)out[i]; uint32_t L = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1; if (i + L == k) break; out[i] = 0; k = i; }
}
void of_nombre(const char *t, char *out, uint32_t cap)
{
    uint32_t k = 0; int esp = 0;
    for (const char *p = t; *p && k + 1 < cap && k < 60; ++p) {
        char c = *p;
        if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|' || c == '.' || c == ';' || (uint8_t)c < 32) c = ' ';
        if (c == ' ') { if (!k || esp) continue; esp = 1; } else esp = 0;
        out[k++] = c;
    }
    while (k && out[k - 1] == ' ') --k;
    while (k && ((uint8_t)out[k - 1] & 0x80)) { uint32_t i = k - 1; while (i && ((uint8_t)out[i] & 0xC0) == 0x80) --i; uint8_t c = (uint8_t)out[i]; uint32_t L = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1; if (i + L == k) break; k = i; }
    if (!k) { cpy(out, cap, "Documento"); return; }
    out[k] = 0;
}
const char *of_ext_texto(const char *m) { return tiene(m, "odt") || tiene(m, "libreoffice") || tiene(m, "writer") || tiene(m, "opendocument") ? ".odt" : ".docx"; }
const char *of_ext_hoja(const char *m) { return tiene(m, "ods") || tiene(m, "libreoffice") || tiene(m, "calc") || tiene(m, "opendocument") ? ".ods" : ".xlsx"; }
int of_resumir(const char *m)
{
    static const char *const R[] = { "resume", "resumeme", "resumelo", "resumir", "resumen", "de que va", "de qu\303\251 va", 0 };
    for (int i = 0; R[i]; ++i) if (tiene(m, R[i])) return 1;
    return 0;
}
int of_fila(const char *l, uint32_t n, char c[][OF_CELDA], int max)
{
    uint32_t a = 0; while (a < n && (l[a] == ' ' || l[a] == '\r')) ++a;
    uint32_t b = n; while (b > a && (l[b - 1] == ' ' || l[b - 1] == '\r')) --b;
    if (a >= b) return 0;
    int tab = 0, bar = 0; for (uint32_t i = a; i < b; ++i) { if (l[i] == '\t') tab = 1; if (l[i] == '|') bar = 1; }
    char sep = tab ? '\t' : bar ? '|' : 0;
    if (!sep) return 0;
    if (sep == '|') { if (l[a] == '|') ++a; if (b > a && l[b - 1] == '|') --b; }
    /* fila separadora de Markdown: | --- | :---: | */
    { int solo = 1; for (uint32_t i = a; i < b; ++i) if (!(l[i] == '-' || l[i] == ':' || l[i] == '|' || l[i] == ' ' || l[i] == '\t')) { solo = 0; break; } if (solo) return 0; }
    int k = 0;
    for (uint32_t i = a; i <= b && k < max; ) {
        uint32_t j = i; while (j < b && l[j] != sep) ++j;
        uint32_t x = i, y = j; while (x < y && l[x] == ' ') ++x; while (y > x && l[y - 1] == ' ') --y;
        uint32_t q = 0;
        for (uint32_t z = x; z < y && q + 1 < OF_CELDA; ++z) { if ((l[z] == '*' && z + 1 < y && l[z + 1] == '*') ) { ++z; continue; } if (l[z] == '`') continue; c[k][q++] = l[z]; }
        c[k][q] = 0; ++k;
        if (j >= b) break;
        i = j + 1;
    }
    return k;
}

#ifndef OFICINA_PURA
/* ---------------------------------------------------------------- contexto para el agente */
static int habla_de_textos(const char *m)
{
    static const char *const P[] = { "documento", "documentos", "procesador", "word", "docx", "odt", "carta", "parrafo", "p\303\241rrafo", "parrafos",
        "p\303\241rrafos", "redaccion", "redacci\303\263n", "escrito", "informe", "textos", 0 };
    for (int i = 0; P[i]; ++i) if (tiene(m, P[i])) return 1;
    for (int i = 0; i < DOC_ABIERTOS; ++i) if (doc_doc(i)) {
        char nb[64]; cpy(nb, sizeof nb, doc_titulo(i)); for (char *z = nb; *z; ++z) { if (*z == '.') { *z = 0; break; } *z = baja(*z); }
        if (sl(nb) >= 4 && tiene(m, nb)) return 1;
    }
    return 0;
}
static void doc_contexto(const char *mision, char *dst, uint32_t max, uint32_t *pos)
{
    if (*pos + 800 >= max || !habla_de_textos(mision)) return;
    int tok = gui_turn_begin();
    int i = doc_actual(); struct dc_doc *d = doc_doc(i);
    if (!d) {
        put(dst, max, pos, "\n[PROCESADOR DE TEXTOS: no hay ning\303\272n documento abierto. textos escribe <Markdown> (crea uno) | textos abrir /usuario/Documentos/archivo.docx | textos nuevo NOMBRE. "
                           "Para un documento con formato que la persona pueda editar (carta, informe, acta, contrato...) usa el procesador: textos escribe y despu\303\251s textos guardar NOMBRE.docx y textos ventana.]");
        gui_turn_end(tok); return;
    }
    uint32_t w, c; dc_cuenta(d, &w, &c);
    put(dst, max, pos, "\n[PROCESADOR DE TEXTOS abierto: "); put(dst, max, pos, doc_ruta(i)); if (doc_cambiado(i)) put(dst, max, pos, " (sin guardar)");
    char n[16]; uint32_t q = 0; n[0] = 0; { char t[12]; int k = 0; uint32_t v = d->np; do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v); while (k) { n[q++] = t[--k]; } n[q] = 0; }
    put(dst, max, pos, ". "); put(dst, max, pos, n); put(dst, max, pos, " p\303\241rrafos.");
    put(dst, max, pos, " \303\223rdenes: textos ver [n-m] | textos escribe <Markdown al final> | textos inserta N <texto> | textos cambia N <texto> | textos borra N-M | "
                       "textos estilo N titulo1|titulo2|vinetas|numerada|cita|normal | textos alinea N centro | textos reemplazar A por B | textos guardar [ARCHIVO.docx|.odt|.pdf] | textos ventana"
                       " (Markdown: # titulo, ## apartado, - vi\303\261eta, **negrita**). Primeros p\303\241rrafos:\n");
    char *t = (char *)kmalloc(DC_MAXN * 2 + 64);
    if (t) {
        for (uint32_t k = 0; k < d->np && k < 20 && *pos + 400 < max; ++k) {
            struct dc_doc uno = *d; uno.p = &d->p[k]; uno.np = 1; uno.cap = 1;   /* SOMA_431_FORMATO: con la tabla de atributos */
            struct dc_par vf; int sin = dc_par_final(&vf, d, k); if (sin) uno.p = &vf;   /* SOMA_1060_CAMBIOS: sin lo borrado */
            uint32_t L = dc_a_markdown(&uno, t, DC_MAXN * 2 + 64); if (sin) dc_par_suelta(&vf); while (L && t[L - 1] == '\n') t[--L] = 0;
            if (L > 220) { uint32_t z = 217; while (z && ((uint8_t)t[z] & 0xC0) == 0x80) --z; t[z] = 0; put(t + z, 8, &z, "\342\200\246"); }
            for (char *z = t; *z; ++z) if (*z == '\n' || *z == ']') *z = ' ';
            char nn[12]; uint32_t qq = 0; { char tt[12]; int kk = 0; uint32_t v = k + 1; do { tt[kk++] = (char)('0' + v % 10); v /= 10; } while (v); while (kk) nn[qq++] = tt[--kk]; nn[qq] = 0; }
            put(dst, max, pos, nn); put(dst, max, pos, " "); put(dst, max, pos, t[0] ? t : "(vac\303\255o)"); put(dst, max, pos, "\n");
        }
        if (d->np > 20) put(dst, max, pos, "(\342\200\246 textos ver 21-40 para seguir)\n");
        kfree(t);
    }
    put(dst, max, pos, "]");
    gui_turn_end(tok);
}
void oficina_contexto(const char *mision, char *dst, uint32_t max, uint32_t *pos)
{
    if (!mision || !dst || !pos) return;
    hoja_contexto(mision, dst, max, pos);
    doc_contexto(mision, dst, max, pos);
}

/* ---------------------------------------------------------------- redactar un documento */
static const char SYS_TEXTO[] =
    "Eres el redactor de SOMA. Escribe el documento que pide la persona, completo y listo para usar, en el idioma de la petici\303\263n. "
    "Formato: Markdown sencillo. La primera l\303\255nea, el t\303\255tulo con '# '. Despu\303\251s ## para los apartados si hacen falta, - para vi\303\261etas, "
    "1. para listas numeradas, > para citas, **negrita** y *cursiva*; una l\303\255nea en blanco entre p\303\241rrafos. En una carta: lugar y fecha, saludo, "
    "cuerpo, despedida y firma, cada uno en su p\303\241rrafo. Los datos que no conozcas (nombres, direcciones, cantidades) d\303\251jalos entre corchetes, "
    "[as\303\255], para que la persona los complete. Sin explicaciones antes ni despu\303\251s y sin vallas de c\303\263digo.";
static const char SYS_HOJA[] =
    "Eres el asistente de la hoja de c\303\241lculo de SOMA. Crea la tabla que pide la persona. Responde SOLO as\303\255: la primera l\303\255nea, "
    "TITULO: y un nombre corto para el libro; despu\303\251s las filas, una por l\303\255nea, con las columnas separadas por TABULADORES (la primera fila, "
    "los t\303\255tulos de las columnas). N\303\272meros sin s\303\255mbolo de moneda y con coma decimal (1234,50); fechas dd/mm/aaaa. Si hacen falta totales, "
    "medias o c\303\241lculos, usa f\303\263rmulas en castellano que empiecen por = (SUMA, PROMEDIO, SI, CONTAR.SI...) con ';' entre argumentos y "
    "referencias como B2:B9 (la fila 1 son los t\303\255tulos). Si faltan datos, deja filas preparadas con ejemplos realistas y f\303\241ciles de cambiar. "
    "Sin explicaciones ni vallas de c\303\263digo. Como mucho 200 filas y 20 columnas.";
static const char SYS_EDITA[] =
    "Eres el asistente del procesador de textos de SOMA. Te paso un documento en Markdown y lo que quiere la persona. Devuelve SOLO el documento "
    "resultante, entero, en el mismo Markdown (# t\303\255tulos, ## apartados, - vi\303\261etas, 1. numeradas, > citas, **negrita**, *cursiva*), sin "
    "explicaciones ni vallas de c\303\263digo. Conserva la estructura y el formato salvo que te pidan cambiarlos. Si es una traducci\303\263n, trad\303\272celo todo.";
static const char SYS_RESUME[] =
    "Resume en castellano (o en el idioma que pida la persona) el documento que te paso: primero una frase con de qu\303\251 va y despu\303\251s los puntos "
    "principales en vi\303\261etas. Breve y fiel al texto; no inventes nada.";

static char *pide(const char *sys, const char *pr, uint32_t cap, char *err, uint32_t ecap)
{
    char *r = (char *)kmalloc(cap); if (!r) { cpy(err, ecap, "Sin memoria."); return 0; }
    r[0] = 0;
    int ok = llm_chat_texto(sys, pr, 6000, r, cap, 300000u);   /* SOMA_565_IA_SIN_RAZONAR */
    if (ok != 1) { cpy(err, ecap, llm_last_error[0] ? llm_last_error : "El modelo de lenguaje no ha contestado (mira Ajustes > Inteligencia artificial)."); kfree(r); return 0; }
    return r;
}
static void fecha(char *o, uint32_t cap)
{
    struct rtc_time t; hora_local(&t);
    static const char *const M[] = { "enero", "febrero", "marzo", "abril", "mayo", "junio", "julio", "agosto", "septiembre", "octubre", "noviembre", "diciembre" };
    uint32_t p = 0; o[0] = 0; char n[8];
    n[0] = (char)('0' + t.day / 10); n[1] = (char)('0' + t.day % 10); n[2] = 0; put(o, cap, &p, t.day >= 10 ? n : n + 1);
    put(o, cap, &p, " de "); put(o, cap, &p, t.month >= 1 && t.month <= 12 ? M[t.month - 1] : "");
    put(o, cap, &p, " de "); { char y[8]; uint32_t v = t.year; int k = 0; char tt[8]; do { tt[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 6); int j = 0; while (k) y[j++] = tt[--k]; y[j] = 0; put(o, cap, &p, y); }
}
/* ruta libre: carpeta + nombre + ext, o "nombre 2", "nombre 3"... */
static void ruta_libre(const char *dir, const char *nombre, const char *ext, char *out, uint32_t cap)
{
    for (int k = 1; k < 100; ++k) {
        uint32_t p = 0; out[0] = 0; put(out, cap, &p, dir); put(out, cap, &p, nombre);
        if (k > 1) { char n[8]; n[0] = ' '; if (k >= 10) { n[1] = (char)('0' + k / 10); n[2] = (char)('0' + k % 10); n[3] = 0; } else { n[1] = (char)('0' + k); n[2] = 0; } put(out, cap, &p, n); }
        put(out, cap, &p, ext);
        if (vfs_size(out) < 0) return;
    }
}
static void avance(char *o, uint32_t cap, uint32_t *p, const char *md, uint32_t max)
{
    uint32_t n = sl(md);
    if (n <= max) { put(o, cap, p, md); return; }
    uint32_t k = max; while (k && md[k] != '\n') --k;
    if (k < max / 2) { k = max; while (k && ((uint8_t)md[k] & 0xC0) == 0x80) --k; }
    for (uint32_t i = 0; i < k && *p + 1 < cap; ++i) o[(*p)++] = md[i];
    o[*p < cap ? *p : cap - 1] = 0;
    put(o, cap, p, "\n\342\200\246");
}
int oficina_texto(const char *mision, char *out, uint32_t cap)
{
    uint32_t p = 0; if (cap) out[0] = 0;
    char f[48]; fecha(f, sizeof f);
    uint32_t pc = sl(mision) + 200; char *pr = (char *)kmalloc(pc); if (!pr) { cpy(out, cap, "Sin memoria."); return -1; }
    uint32_t q = 0; pr[0] = 0; put(pr, pc, &q, "Hoy es "); put(pr, pc, &q, f); put(pr, pc, &q, ".\nLo que pide la persona: "); put(pr, pc, &q, mision);
    llm_trace_tag("textos");
    char err[220]; char *r = pide(SYS_TEXTO, pr, 96u * 1024u, err, sizeof err);
    kfree(pr);
    if (!r) { put(out, cap, &p, "No he podido redactarlo: "); put(out, cap, &p, err); return -1; }
    int er; char *md = doc_ia_limpia(r, &er);
    char tit[80], nb[80], ruta[200]; of_titulo(md, tit, sizeof tit); of_nombre(tit[0] ? tit : "Documento", nb, sizeof nb);
    ruta_libre(doc_carpeta(), nb, of_ext_texto(mision), ruta, sizeof ruta);
    struct dc_doc x;
    if (dc_de_markdown(&x, md, sl(md))) { kfree(r); cpy(out, cap, "Sin memoria."); return -1; }
    int tok = gui_turn_begin();
    const char *base = ruta; for (const char *z = ruta; *z; ++z) if (*z == '/') base = z + 1;
    int k = doc_nuevo(base);
    char msg[300]; msg[0] = 0; int g = -1; uint32_t w = 0, c = 0;
    if (k >= 0) {
        struct dc_doc *d = doc_doc(k); dc_libera(d); *d = x; doc_toca(k);
        dc_cuenta(d, &w, &c);
        g = doc_guarda(k, ruta, msg, sizeof msg);
        doc_pon_actual(k);
    } else dc_libera(&x);
    gui_turn_end(tok);
    if (k < 0) { kfree(r); cpy(out, cap, "Hay 8 documentos abiertos en el Procesador de textos: cierra alguno y p\303\255demelo otra vez."); return -1; }
    extern int gui_is_running(void);
    if (gui_is_running()) gui_open_documento(0);
    put(out, cap, &p, "He escrito \302\253"); put(out, cap, &p, tit[0] ? tit : "el documento"); put(out, cap, &p, "\302\273 en el Procesador de textos");
    { char n[12]; uint32_t v = w; int kk = 0; char tt[12]; do { tt[kk++] = (char)('0' + v % 10); v /= 10; } while (v); int j = 0; while (kk) n[j++] = tt[--kk]; n[j] = 0; put(out, cap, &p, " ("); put(out, cap, &p, n); put(out, cap, &p, " palabras)"); }
    if (g == 0) { put(out, cap, &p, " y lo he guardado en "); put(out, cap, &p, ruta); put(out, cap, &p, "."); }
    else { put(out, cap, &p, ". No se pudo guardar: "); put(out, cap, &p, msg); }
    put(out, cap, &p, gui_is_running() ? " Lo tienes abierto para revisarlo" : " \303\201brelo con: textos ventana");
    { int corchetes = 0; for (const char *z = md; *z; ++z) if (*z == '[') { corchetes = 1; break; } put(out, cap, &p, corchetes ? "; completa lo que est\303\241 [entre corchetes].\n\n" : ".\n\n"); }
    avance(out, cap, &p, md, 900);
    kfree(r);
    return 0;
}

/* ---------------------------------------------------------------- una hoja de calculo */
int oficina_hoja(const char *mision, char *out, uint32_t cap)
{
    uint32_t p = 0; if (cap) out[0] = 0;
    char f[48]; fecha(f, sizeof f);
    uint32_t pc = sl(mision) + 200; char *pr = (char *)kmalloc(pc); if (!pr) { cpy(out, cap, "Sin memoria."); return -1; }
    uint32_t q = 0; pr[0] = 0; put(pr, pc, &q, "Hoy es "); put(pr, pc, &q, f); put(pr, pc, &q, ".\nLo que pide la persona: "); put(pr, pc, &q, mision);
    llm_trace_tag("hoja");
    char err[220]; char *r = pide(SYS_HOJA, pr, 96u * 1024u, err, sizeof err);
    kfree(pr);
    if (!r) { put(out, cap, &p, "No he podido preparar la hoja: "); put(out, cap, &p, err); return -1; }
    /* titulo y filas */
    char tit[80]; tit[0] = 0;
    static char cel[OF_COLS][OF_CELDA];
    char (*filas)[OF_COLS][OF_CELDA] = (char (*)[OF_COLS][OF_CELDA])kmalloc(200u * sizeof *filas);
    int ncol[200]; int nf = 0, maxc = 0;
    if (!filas) { kfree(r); cpy(out, cap, "Sin memoria."); return -1; }
    for (const char *l = r; *l && nf < 200; ) {
        const char *fin = l; while (*fin && *fin != '\n') ++fin;
        const char *z = l; while (*z == ' ' || *z == '*' || *z == '#') ++z;
        if ((baja(z[0]) == 't' && baja(z[1]) == 'i' && baja(z[2]) == 't' && baja(z[3]) == 'u' && baja(z[4]) == 'l' && baja(z[5]) == 'o' && z[6] == ':') ||
            (baja(z[0]) == 't' && (uint8_t)z[1] == 0xC3 && (uint8_t)z[2] == 0x8D)) {
            const char *v = z; while (*v && *v != ':') ++v; if (*v) ++v; while (*v == ' ') ++v;
            uint32_t k = 0; while (v + k < fin && k + 1 < sizeof tit && k < 60) { tit[k] = v[k]; ++k; } while (k && (tit[k - 1] == ' ' || tit[k - 1] == '*' || tit[k - 1] == '\r')) --k; tit[k] = 0;
        } else {
            int n = of_fila(l, (uint32_t)(fin - l), cel, OF_COLS);
            if (n > 0) { for (int c = 0; c < n; ++c) cpy(filas[nf][c], OF_CELDA, cel[c]); ncol[nf] = n; if (n > maxc) maxc = n; ++nf; }
        }
        l = *fin ? fin + 1 : fin;
    }
    kfree(r);
    if (!nf || maxc < 1) { kfree(filas); cpy(out, cap, "El modelo no ha devuelto una tabla. Prueba a pedirla de otra forma (por ejemplo: \302\253con columnas concepto, importe y fecha\302\273)."); return -1; }
    char nb[80], ruta[200]; of_nombre(tit[0] ? tit : "Libro", nb, sizeof nb);
    ruta_libre(hoja_carpeta(), nb, of_ext_hoja(mision), ruta, sizeof ruta);
    const char *base = ruta; for (const char *z = ruta; *z; ++z) if (*z == '/') base = z + 1;
    int tok = gui_turn_begin();
    int k = hoja_nuevo(base); char msg[300]; msg[0] = 0; int g = -1; int formulas = 0, mal = 0;
    if (k >= 0) {
        struct hj_libro *l = hoja_libro(k);
        { char hn[32]; uint32_t j = 0; for (const char *z = nb; *z && j < 31; ++z) { char c = *z; if (c == '[' || c == ']' || c == '\'') continue; hn[j++] = c; } hn[j] = 0; while (j && ((uint8_t)hn[j - 1] & 0x80)) { uint32_t i = j - 1; while (i && ((uint8_t)hn[i] & 0xC0) == 0x80) --i; uint8_t c = (uint8_t)hn[i]; uint32_t L = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1; if (i + L == j) break; hn[i] = 0; j = i; } if (hn[0]) (void)hj_hoja_renombra(l, 0, hn); }
        struct hj_estilo e = *hj_estilo_de(l, 0); e.negrita = 1; e.fondo = 0x01DBEAFEu; e.bordes = 2; uint32_t id = hj_estilo_id(l, &e);
        uint32_t ancho[OF_COLS]; for (int c = 0; c < OF_COLS; ++c) ancho[c] = 0;
        for (int fi = 0; fi < nf; ++fi) for (int c = 0; c < ncol[fi]; ++c) {
            const char *v = filas[fi][c]; if (!v[0]) continue;
            uint32_t L = 0; for (const char *z = v; *z; ++z) if (((uint8_t)*z & 0xC0) != 0x80) ++L;
            if (v[0] != '=' && L > ancho[c]) ancho[c] = L;
            if (fi == 0) { (void)hj_pon_txt(l, 0, 0, (uint32_t)c, v); (void)hj_pon_estilo(l, 0, 0, (uint32_t)c, (uint16_t)id); continue; }
            int er = 0;
            if (hj_escribe(l, 0, (uint32_t)fi, (uint32_t)c, v, &er) != 0) { (void)hj_pon_txt(l, 0, (uint32_t)fi, (uint32_t)c, v); ++mal; }
            else if (v[0] == '=') ++formulas;
        }
        for (int c = 0; c < maxc; ++c) { uint32_t w = ancho[c] * 8 + 26; if (w < 70) w = 70; if (w > 380) w = 380; hj_pon_ancho(&l->h[0], (uint32_t)c, (uint16_t)w); }
        l->h[0].inmov_f = 1;
        hoja_toca(k);
        g = hoja_guarda(k, ruta, msg, sizeof msg);
        hoja_pon_actual(k);
    }
    gui_turn_end(tok);
    kfree(filas);
    if (k < 0) { cpy(out, cap, "Hay 8 libros abiertos en la Hoja de c\303\241lculo: cierra alguno y p\303\255demelo otra vez."); return -1; }
    extern int gui_is_running(void);
    if (gui_is_running()) gui_open_hoja(0);
    char n1[12], n2[12], n3[12];
    { int vs[3] = { nf - 1, maxc, formulas }; char *ds[3] = { n1, n2, n3 }; for (int t = 0; t < 3; ++t) { uint32_t v = (uint32_t)(vs[t] < 0 ? 0 : vs[t]); int kk = 0; char tt[12]; do { tt[kk++] = (char)('0' + v % 10); v /= 10; } while (v); int j = 0; while (kk) ds[t][j++] = tt[--kk]; ds[t][j] = 0; } }
    put(out, cap, &p, "He preparado \302\253"); put(out, cap, &p, tit[0] ? tit : nb); put(out, cap, &p, "\302\273 en la Hoja de c\303\241lculo: ");
    put(out, cap, &p, n1); put(out, cap, &p, nf - 1 == 1 ? " fila de datos y " : " filas de datos y "); put(out, cap, &p, n2); put(out, cap, &p, maxc == 1 ? " columna" : " columnas");
    if (formulas) { put(out, cap, &p, ", con "); put(out, cap, &p, n3); put(out, cap, &p, formulas == 1 ? " f\303\263rmula" : " f\303\263rmulas"); }
    if (g == 0) { put(out, cap, &p, ". Guardada en "); put(out, cap, &p, ruta); put(out, cap, &p, "."); }
    else { put(out, cap, &p, ". No se pudo guardar: "); put(out, cap, &p, msg); }
    if (mal) put(out, cap, &p, " (Alguna f\303\263rmula no se entend\303\255a y ha quedado como texto: rev\303\255sala.)");
    put(out, cap, &p, gui_is_running() ? " La tienes abierta para revisarla." : " \303\201brela con: hoja ventana");
    return 0;
}

/* ---------------------------------------------------------------- el documento abierto */
int oficina_edita(const char *mision, char *out, uint32_t cap)
{
    uint32_t p = 0; if (cap) out[0] = 0;
    int tok = gui_turn_begin();
    int i = doc_actual(); uint32_t n = 0; char *md = i >= 0 ? doc_markdown(i, &n) : 0; uint32_t ver = doc_version();
    char tit[96]; cpy(tit, sizeof tit, i >= 0 ? doc_titulo(i) : "");
    gui_turn_end(tok);
    if (i < 0) { cpy(out, cap, "No hay ning\303\272n documento abierto en el Procesador de textos: \303\241brelo (textos abrir ARCHIVO) y p\303\255demelo otra vez."); return -1; }
    if (!md) { cpy(out, cap, "Sin memoria."); return -1; }
    if (n > 40u * 1024u) { kfree(md); cpy(out, cap, "El documento es muy largo para pas\303\241rselo entero al modelo: elige un trozo en la ventana y usa el bot\303\263n IA."); return -1; }
    int resumir = of_resumir(mision);
    uint32_t pc = n + sl(mision) + 200; char *pr = (char *)kmalloc(pc); if (!pr) { kfree(md); cpy(out, cap, "Sin memoria."); return -1; }
    uint32_t q = 0; pr[0] = 0; put(pr, pc, &q, "El documento:\n"); put(pr, pc, &q, md); put(pr, pc, &q, "\n\nLo que quiere la persona: "); put(pr, pc, &q, mision);
    kfree(md);
    llm_trace_tag("textos");
    char err[220]; char *r = pide(resumir ? SYS_RESUME : SYS_EDITA, pr, 128u * 1024u, err, sizeof err);
    kfree(pr);
    if (!r) { put(out, cap, &p, "No he podido hacerlo: "); put(out, cap, &p, err); return -1; }
    int er; char *t = doc_ia_limpia(r, &er);
    if (resumir || er) {
        put(out, cap, &p, "Resumen de \302\253"); put(out, cap, &p, tit); put(out, cap, &p, "\302\273:\n\n"); put(out, cap, &p, t);
        kfree(r); return 0;
    }
    struct dc_doc x; if (dc_de_markdown(&x, t, sl(t))) { kfree(r); cpy(out, cap, "Sin memoria."); return -1; }
    tok = gui_turn_begin();
    int ok = doc_actual() == i && doc_doc(i) && doc_version() == ver;
    if (ok) { struct dc_doc *d = doc_doc(i); doc_paso(i, 0); dc_libera(d); *d = x; doc_toca(i); }
    else dc_libera(&x);
    gui_turn_end(tok);
    kfree(r);
    if (!ok) { cpy(out, cap, "El documento ha cambiado mientras lo hac\303\255a: no lo he tocado. P\303\255demelo otra vez."); return -1; }
    extern int gui_is_running(void);
    if (gui_is_running()) gui_open_documento(0);
    put(out, cap, &p, "Hecho en \302\253"); put(out, cap, &p, tit); put(out, cap, &p, "\302\273 (sin guardar todav\303\255a: Ctrl+S lo guarda y Ctrl+Z en la ventana lo deshace).");
    return 0;
}
#endif
