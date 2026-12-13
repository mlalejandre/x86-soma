/* SOMA_771_ESCRITORIO: a que carpeta va cada archivo al ordenar el escritorio (puro; tests/test_esc_orden_771.c).
 * Por el tipo (la extension), a las carpetas de Mi unidad de siempre y, dentro, a una subcarpeta cuando ayuda a encontrarlo:
 *   Imagenes; Videos; Audio (MIDI aparte); Documentos (PDF, Notas, Hojas de calculo, Presentaciones, Libros, Partituras,
 *   Fuentes); Proyectos/Codigo; Descargas/Comprimidos; las ROM a la carpeta de ROM; lo demas a Descargas; las carpetas, a
 *   Documentos. Devuelve la ruta entera (con las tildes en UTF-8, como las carpetas de SOMA). */
#ifndef ESC_ORDEN_H
#define ESC_ORDEN_H
#include <stdint.h>

#define ESC_IMG  "/usuario/Im\303\241genes"
#define ESC_VID  "/usuario/V\303\255deos"
#define ESC_DOC  "/usuario/Documentos"
#define ESC_ROMS "/modelos/roms"

struct esc_tipo { const char *exts; const char *destino; const char *corto; };
/* el orden importa: la primera lista que tiene la extension */
static const struct esc_tipo ESC_TIPOS[] = {
    { "png jpg jpeg gif bmp webp svg ico tif tiff heic avif", ESC_IMG, "Im\303\241genes" },
    { "mp4 mkv avi mov webm m4v mpg mpeg wmv 3gp", ESC_VID, "V\303\255deos" },
    { "mid midi", "/usuario/Audio/MIDI", "Audio \342\200\272 MIDI" },
    { "mp3 wav ogg flac m4a aac opus wma aiff", "/usuario/Audio", "Audio" },
    { "pdf", ESC_DOC "/PDF", "Documentos \342\200\272 PDF" },
    { "txt md markdown log", ESC_DOC "/Notas", "Documentos \342\200\272 Notas" },
    { "xls xlsx xlsm ods csv tsv hoja", ESC_DOC "/Hojas de c\303\241lculo", "Documentos \342\200\272 Hojas de c\303\241lculo" },
    { "ppt pptx odp key", ESC_DOC "/Presentaciones", "Documentos \342\200\272 Presentaciones" },
    { "epub mobi fb2 djvu", ESC_DOC "/Libros", "Documentos \342\200\272 Libros" },
    { "spt musicxml mxl abc", ESC_DOC "/Partituras", "Documentos \342\200\272 Partituras" },
    { "ttf otf woff woff2", ESC_DOC "/Fuentes", "Documentos \342\200\272 Fuentes" },
    { "doc docx odt rtf sdoc dotx ott tex latex pages", ESC_DOC, "Documentos" },
    { "c h cpp hpp cc py js ts rs go java kt sh lua rb php json html htm css xml yaml yml toml ini conf sl soma ipynb sql",
      "/usuario/Proyectos/C\303\263digo", "Proyectos \342\200\272 C\303\263digo" },
    { "zip tar gz tgz 7z rar bz2 xz zst", "/usuario/Descargas/Comprimidos", "Descargas \342\200\272 Comprimidos" },
    { "nes sfc smc gb gbc gba gen smd sms gg a26 neo n64 z64", ESC_ROMS, "ROM y BIOS" },
};
#define ESC_NTIPOS ((int)(sizeof ESC_TIPOS / sizeof ESC_TIPOS[0]))
#define ESC_OTROS "/usuario/Descargas"
#define ESC_CARPETAS ESC_DOC

/* la extension en minusculas (sin el punto) en e; 0 si no tiene */
static inline int esc_ext(const char *nombre, char *e, uint32_t max)
{
    uint32_t l = 0, p = 0;
    while (nombre[l]) l++;
    for (uint32_t i = l; i > 1; --i) if (nombre[i - 1] == '.') { p = i; break; }   /* ".oculto" no tiene extension */
    if (!p || p == l || l - p + 1 > max) { if (max) e[0] = 0; return 0; }
    uint32_t k = 0;
    for (uint32_t i = p; i < l; ++i) { char c = nombre[i]; e[k++] = (char)(c >= 'A' && c <= 'Z' ? c + 32 : c); }
    e[k] = 0;
    return 1;
}
static inline int esc_en_lista(const char *lista, const char *e)
{
    for (const char *l = lista; *l; ) {
        uint32_t j = 0;
        while (l[j] && l[j] != ' ') j++;
        uint32_t q = 0;
        while (q < j && e[q] && l[q] == e[q]) q++;
        if (q == j && !e[q]) return 1;
        l += j; while (*l == ' ') l++;
    }
    return 0;
}
/* el tipo (indice en ESC_TIPOS) o -1 (otros) */
static inline int esc_tipo(const char *nombre, int es_dir)
{
    char e[12];
    if (es_dir || !esc_ext(nombre, e, sizeof e)) return -1;
    for (int i = 0; i < ESC_NTIPOS; ++i) if (esc_en_lista(ESC_TIPOS[i].exts, e)) return i;
    return -1;
}
/* la carpeta donde va (ruta entera) y como decirlo ("Documentos > PDF") */
static inline const char *esc_destino(const char *nombre, int es_dir, const char **corto)
{
    int t = esc_tipo(nombre, es_dir);
    if (t >= 0) { if (corto) *corto = ESC_TIPOS[t].corto; return ESC_TIPOS[t].destino; }
    if (corto) *corto = es_dir ? "Documentos" : "Descargas";
    return es_dir ? ESC_CARPETAS : ESC_OTROS;
}
#endif
