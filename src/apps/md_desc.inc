/* SOMA_732_DESCRIPCION: tu descripcion de cada juego (incluido en md_app.c, antes de md_juegoteca.inc).
 * En la ficha, "Editar descripcion" cambia la sinopsis por un campo de varias lineas con el texto actual (la sinopsis del catalogo o
 * el resumen). "Guardar" la deja como la descripcion de ESE juego: la ficha la pinta en lugar de la del catalogo (con "Tu
 * descripcion" encima) y el jugador la usa para "de que va". "Restaurar la original" la quita. Se guardan en
 * /etc/juegoteca_desc.txt, una por linea: clave, tabulador y el texto (\n y \\ escapados). La clave es la de la coleccion
 * ("md:sonic the hedgehog"): tambien vale para un juego sin ROM o una ROM fuera del catalogo. */
#define DESC_CONF "/etc/juegoteca_desc.txt"
#define DESC_MAX 512                                                     /* juegos con descripcion propia */
#define DESC_TXT 2000                                                    /* bytes de una descripcion */
struct desc_e { char clave[JT_CLAVE_MAX]; char *txt; };
static struct desc_e g_desc[DESC_MAX]; static int g_ndesc, g_desc_leido;
static void desc_lee(void)
{
    if (g_desc_leido) return;
    g_desc_leido = 1;
    uint32_t n = 0; char *b = vfs_read_alloc(DESC_CONF, &n); if (!b) return;
    for (uint32_t i = 0; i < n && g_ndesc < DESC_MAX; ) {
        uint32_t j = i; while (j < n && b[j] != '\n') j++;
        uint32_t t = i; while (t < j && b[t] != '\t') t++;
        if (t < j && t - i < JT_CLAVE_MAX && t > i) {
            char *x = (char *)kmalloc(j - t);
            if (x) {
                uint32_t k = 0;
                for (uint32_t p = t + 1; p < j && k + 1 < DESC_TXT; p++) {
                    if (b[p] == '\\' && p + 1 < j) { p++; x[k++] = b[p] == 'n' ? '\n' : b[p]; } else if (b[p] != '\r') x[k++] = b[p];
                }
                x[k] = 0;
                struct desc_e *e = &g_desc[g_ndesc++]; uint32_t c = 0; for (uint32_t p = i; p < t; p++) e->clave[c++] = b[p]; e->clave[c] = 0; e->txt = x;
            }
        }
        i = j + 1;
    }
    kfree(b);
}
static int desc_guarda(void)
{
    uint32_t cap = 64; for (int i = 0; i < g_ndesc; i++) cap += sl(g_desc[i].clave) + 2 * sl(g_desc[i].txt) + 3;
    char *o = (char *)kmalloc(cap); if (!o) return -1;
    uint32_t k = 0;
    for (int i = 0; i < g_ndesc; i++) {
        for (const char *c = g_desc[i].clave; *c; c++) o[k++] = *c;
        o[k++] = '\t';
        for (const char *c = g_desc[i].txt; *c; c++) { if (*c == '\n') { o[k++] = '\\'; o[k++] = 'n'; } else if (*c == '\\') { o[k++] = '\\'; o[k++] = '\\'; } else if (*c != '\r') o[k++] = *c; }
        o[k++] = '\n';
    }
    int r = vfs_write(DESC_CONF, o, k) < 0 ? -1 : 0;
    kfree(o);
    return r;
}
/* la tuya, o 0 */
static const char *desc_de(const char *clave)
{
    desc_lee();
    if (!clave || !clave[0]) return 0;
    for (int i = 0; i < g_ndesc; i++) if (iguales(g_desc[i].clave, clave)) return g_desc[i].txt;
    return 0;
}
/* pone (texto con algo) o quita (vacio o 0) la de un juego. 0 bien */
static int desc_pon_g(const char *clave, const char *txt, int guarda);
static int desc_pon(const char *clave, const char *txt) { return desc_pon_g(clave, txt, 1); }
/* SOMA_854_JUEGOTECA_EXPORTA: guarda = 0, sin escribir el archivo (al importar muchas, se guarda una vez al final) */
static int desc_pon_g(const char *clave, const char *txt, int guarda)
{
    desc_lee();
    if (!clave || !clave[0] || sl(clave) >= JT_CLAVE_MAX) return -1;
    while (txt && (*txt == ' ' || *txt == '\n')) txt++;
    uint32_t n = txt ? sl(txt) : 0; while (n && (txt[n - 1] == ' ' || txt[n - 1] == '\n')) n--;
    if (n >= DESC_TXT) n = DESC_TXT - 1;
    int i = 0; while (i < g_ndesc && !iguales(g_desc[i].clave, clave)) i++;
    if (!n) { if (i < g_ndesc) { kfree(g_desc[i].txt); g_desc[i] = g_desc[--g_ndesc]; } return guarda ? desc_guarda() : 0; }
    char *x = (char *)kmalloc(n + 1); if (!x) return -1;
    for (uint32_t k = 0; k < n; k++) x[k] = txt[k];
    x[n] = 0;
    if (i == g_ndesc) { if (g_ndesc >= DESC_MAX) { kfree(x); return -1; } g_ndesc++; cpy(g_desc[i].clave, clave, sizeof g_desc[i].clave); g_desc[i].txt = 0; }
    if (g_desc[i].txt) kfree(g_desc[i].txt);
    g_desc[i].txt = x;
    return guarda ? desc_guarda() : 0;
}
/* el editor de la ficha */
static struct tfield g_tfdesc; static char g_desc_buf[DESC_TXT]; static int g_desc_edita = -1;   /* el item que se edita (-1 nada) */
