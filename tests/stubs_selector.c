/* SOMA_926_SELECTOR: un doble del cuadro de abrir y guardar para las pruebas del anfitrion de las aplicaciones (Procesador,
 * Partituras...), que no tienen disco ni pantalla. Hace lo mismo que el de verdad con Intro: al guardar, carpeta + nombre (con la
 * extension que falte); al abrir, lo que se haya elegido con selector_prueba_pon (como si se hubiera pulsado en la lista). Esc
 * cancela. La logica (nombres, extensiones) es la de verdad: selector_logica.h. */
#include <string.h>
#include "../src/ui/selector.h"

void selector_prueba_pon(struct selector *s, const char *ruta);   /* elige esa ruta: su carpeta y su nombre */
void selector_prueba_pon(struct selector *s, const char *ruta)
{
    sel_cpy(s->carpeta, ruta, sizeof s->carpeta); sel_sube(s->carpeta);
    const char *b = ruta; for (const char *q = ruta; *q; ++q) if (*q == '/') b = q + 1;
    sel_cpy(s->nombre, b, sizeof s->nombre); s->nlen = sel_len(s->nombre);
}
void selector_abre(struct selector *s, int modo, const char *titulo, const char *carpeta, const char *nombre, const char *exts)
{
    memset(s, 0, sizeof *s);
    s->activo = 1; s->modo = modo;
    sel_cpy(s->titulo, titulo ? titulo : "", sizeof s->titulo);
    sel_cpy(s->carpeta, carpeta && carpeta[0] ? carpeta : "/usuario/Documentos", sizeof s->carpeta);
    if (nombre) { sel_cpy(s->nombre, nombre, sizeof s->nombre); s->nlen = sel_len(s->nombre); }
    s->next = sel_exts(exts, s->ext, SEL_EXTS_MAX);
}
int selector_activo(const struct selector *s) { return s && s->activo; }
void selector_cierra(struct selector *s) { s->activo = 0; }
const char *selector_ruta(const struct selector *s) { return s->ruta; }
void selector_dibuja(struct selector *s, int32_t x, int32_t y, int32_t w, int32_t h, int32_t mx, int32_t my) { (void)s; (void)x; (void)y; (void)w; (void)h; (void)mx; (void)my; }
int selector_clic(struct selector *s, int32_t mx, int32_t my) { (void)mx; (void)my; return s->activo ? SEL_SIGUE : SEL_NADA; }
int selector_rueda(struct selector *s, int pasos) { (void)pasos; return s->activo ? SEL_SIGUE : SEL_NADA; }
int selector_tecla(struct selector *s, char c)
{
    if (!s->activo) return SEL_NADA;
    if (c == 27) { s->activo = 0; s->ruta[0] = 0; return SEL_CANCELADO; }
    if (c != '\r' && c != '\n' && c != 13) return SEL_SIGUE;
    if (s->modo == SEL_CARPETA) { sel_cpy(s->ruta, s->carpeta, sizeof s->ruta); s->activo = 0; return SEL_LISTO; }
    char nom[SEL_NOMBRE_MAX];
    if (s->modo == SEL_GUARDAR) { if (sel_nombre_final(s->nombre, s->ext, s->next, nom, sizeof nom) != SEL_NOM_BIEN) return SEL_SIGUE; }
    else { if (!s->nombre[0]) return SEL_SIGUE; sel_cpy(nom, s->nombre, sizeof nom); }
    if (!sel_une(s->carpeta, nom, s->ruta, sizeof s->ruta)) return SEL_SIGUE;
    s->activo = 0;
    return SEL_LISTO;
}
int selector_arrastra(struct selector *s, int32_t mx, int32_t my, int held) { (void)s; (void)mx; (void)my; (void)held; return 0; }   /* SOMA_930 */
uint32_t selector_gen(void) { return 0; }   /* SOMA_930 */
