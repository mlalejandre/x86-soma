/* SOMA_366_AGENDA_IA: ver agenda_ia.h */
#include "agenda_ia.h"

const char AIA_SYS_CONTACTO[] =
    "Eres el asistente de la libreta de contactos de SOMA. El usuario describe a una persona con sus palabras. Extrae SOLO lo que dice "
    "(no inventes nada) y responde SOLO con lineas \"campo: valor\", una por dato, con estos campos:\n"
    "nombre, apellidos, apodo, email, movil, fijo, telefono, calle (via y numero, p. ej. \"Calle Melancolia 12\"; piso y puerta si "
    "los dice), ciudad (localidad o pueblo), cp, provincia, pais, nacimiento (AAAA-MM-DD; si no dice el ano, --MM-DD), empresa, cargo, "
    "web, grupo (Familia, Amigos, Trabajo u otro que diga), relacion (tia, primo, jefa, vecino... tal como la dice, sin \"mi\"), "
    "nota (cualquier otro dato util, breve).\n"
    "Si menciona un parentesco, grupo: Familia. Escribe nombres y lugares con mayusculas iniciales y acentos correctos. No anadas "
    "explicaciones ni Markdown.";

const char AIA_SYS_CITA[] =
    "Eres el asistente del calendario de SOMA. El usuario dice una cita o un recordatorio con sus palabras. Responde SOLO con lineas "
    "\"campo: valor\":\n"
    "titulo (corto, sin la fecha ni la hora), fecha (AAAA-MM-DD, calculada desde la fecha de hoy que te doy), hora (HH:MM en 24 h; "
    "omitela si no la dice), todo_el_dia (si/no), duracion (minutos, si la dice o se deduce), lugar, aviso (minutos de antelacion, si "
    "pide aviso), repite (no, diario, semanal, mensual, anual, laborables), categoria (General, Trabajo, Deporte, Salud, Social, Viaje, "
    "Familia, Estudio), nota.\n"
    "\"Por la tarde\" sin hora: 17:00; \"por la manana\": 09:00; \"a mediodia\": 13:00; \"por la noche\": 21:00. No anadas explicaciones.";

/* ---------------------------------------------------------------- utilidades */
static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cpy(char *d, uint32_t cap, const char *s) { uint32_t i = 0; while (s && s[i] && i + 1 < cap) { d[i] = s[i]; i++; } if (cap) d[i] = 0; }
static void cat(char *d, uint32_t cap, const char *s) { uint32_t n = sl(d); if (n < cap) cpy(d + n, cap - n, s); }
static void put(char *o, uint32_t cap, uint32_t *p, const char *s) { if (!cap) return; uint32_t q = *p; if (q >= cap) { o[cap - 1] = 0; return; } while (s && *s && q + 1 < cap) o[q++] = *s++; o[q] = 0; *p = q; }   /* SOMA_642_GCC15 */
static void putn(char *o, uint32_t cap, uint32_t *p, int v, int ancho) { char b[12]; int i = 11; b[i] = 0; unsigned u = v < 0 ? 0 : (unsigned)v; do { b[--i] = (char)('0' + u % 10); u /= 10; ancho--; } while ((u || ancho > 0) && i > 0); put(o, cap, p, b + i); }
/* recorre las lineas "campo: valor" (con o sin vinetas, comillas o negritas) */
typedef void (*aia_fn)(const char *campo, const char *valor, void *a);
static void lineas(const char *r, aia_fn fn, void *a)
{
    char campo[32], valor[CT_NOTA];
    for (const char *l = r; l && *l; ) {
        const char *e = l; while (*e && *e != '\n') e++;
        const char *s = l; while (s < e && (*s == ' ' || *s == '-' || *s == '*' || *s == '\t' || *s == '`' || *s == '"')) s++;
        const char *dp = s; while (dp < e && *dp != ':') dp++;
        if (dp < e && dp > s && dp - s < (long)sizeof campo) {
            uint32_t k = 0; for (const char *q = s; q < dp; q++) if (*q != '*' && *q != '"' && *q != '`') campo[k++] = *q;
            while (k && campo[k - 1] == ' ') k--;
            campo[k] = 0;
            const char *v = dp + 1; while (v < e && (*v == ' ' || *v == '*' || *v == '"')) v++;
            const char *z = e; while (z > v && (z[-1] == '\r' || z[-1] == ' ' || z[-1] == '*' || z[-1] == '"' || z[-1] == ',' || z[-1] == '.')) z--;
            k = 0; while (v < z && k + 1 < sizeof valor) valor[k++] = *v++;
            valor[k] = 0;
            if (campo[0] && valor[0]) fn(campo, valor, a);
        }
        l = *e ? e + 1 : e;
    }
}
static int vacio_o_nada(const char *v)
{
    char f[24]; ct_pliega(v, f, sizeof f);
    static const char *const NADA[] = { "-", "no", "ninguno", "ninguna", "desconocido", "desconocida", "n/a", "null", "none", "no lo dice", "(vacio)", "vacio", 0 };
    for (int i = 0; NADA[i]; i++) { const char *a = NADA[i], *b = f; while (*a && *a == *b) { a++; b++; } if (!*a && !*b) return 1; }
    return 0;
}

/* ---------------------------------------------------------------- contactos */
struct ctx_c { struct ct_contacto *c; int n; char rel[64]; };
static void campo_c(const char *campo, const char *valor, void *a)
{
    struct ctx_c *x = (struct ctx_c *)a;
    if (vacio_o_nada(valor)) return;
    char f[32]; ct_pliega(campo, f, sizeof f);
    for (char *q = f; *q; q++) if (*q == ' ' || *q == '-') *q = '_';
    const char *k = f;
    if (!ct_es_campo(f)) {                                         /* sinonimos que no conoce ct_pon_campo */
        static const struct { const char *de, *a; } SIN[] = {
            { "direccion", "calle" }, { "domicilio", "calle" }, { "localidad", "ciudad" }, { "poblacion", "ciudad" }, { "pueblo", "ciudad" },
            { "municipio", "ciudad" }, { "codigo_postal", "cp" }, { "fecha_de_nacimiento", "nacimiento" }, { "fecha_nacimiento", "nacimiento" },
            { "cumpleanos", "nacimiento" }, { "correo", "email" }, { "correo_electronico", "email" }, { "e_mail", "email" }, { "telefono_movil", "movil" },
            { "celular", "movil" }, { "telefono_fijo", "fijo" }, { "pagina_web", "web" }, { "trabajo", "empresa" }, { "puesto", "cargo" },
            { "notas", "nota" }, { "nombre_completo", "nombre" }, { 0, 0 } };
        k = 0;
        for (int i = 0; SIN[i].de; i++) { const char *p = SIN[i].de, *q = f; while (*p && *p == *q) { p++; q++; } if (!*p && !*q) { k = SIN[i].a; break; } }
        if (!k) {
            if ((f[0] == 'r' && f[1] == 'e' && f[2] == 'l') || (f[0] == 'p' && f[1] == 'a' && f[2] == 'r')) cpy(x->rel, sizeof x->rel, valor);   /* relacion, parentesco */
            return;
        }
    }
    if (k[0] == 'n' && k[1] == 'o' && k[2] == 't' && k[3] == 'a') {   /* las notas se acumulan */
        if (x->c->nota[0]) { cat(x->c->nota, CT_NOTA, "; "); cat(x->c->nota, CT_NOTA, valor); x->n++; return; }
    }
    if (ct_pon_campo(x->c, k, valor) == 0) x->n++;
}
int aia_contacto(const char *resp, struct ct_contacto *c)
{
    struct ctx_c x; x.c = c; x.n = 0; x.rel[0] = 0;
    if (!resp) return 0;
    lineas(resp, campo_c, &x);
    /* "nombre: Ana Garcia Lopez" sin apellidos: se parte */
    if (c->nombre[0] && !c->apellidos[0]) {
        char *sp = c->nombre; while (*sp && *sp != ' ') sp++;
        if (*sp == ' ') { *sp = 0; cpy(c->apellidos, CT_APE, sp + 1); }
    }
    if (x.rel[0]) {                                                /* el parentesco va a la nota (y a Familia) */
        char r[96] = ""; uint32_t n = sl(x.rel);
        cpy(r, sizeof r, x.rel); if (r[0] >= 'a' && r[0] <= 'z') r[0] = (char)(r[0] - 32);
        (void)n;
        if (c->nota[0]) { char t[CT_NOTA]; cpy(t, sizeof t, r); cat(t, sizeof t, "; "); cat(t, sizeof t, c->nota); cpy(c->nota, CT_NOTA, t); }
        else cpy(c->nota, CT_NOTA, r);
        x.n++;
        if (!c->grupo[0]) {
            static const char *const FAM[] = { "tia", "tio", "prim", "herman", "madre", "padre", "abuel", "sobrin", "suegr", "cunad", "hij", "nieto", "nieta", "mama", "papa", "espos", "marido", "mujer", "novi", "pareja", "padrin", "madrin", 0 };
            char f[64]; ct_pliega(x.rel, f, sizeof f);
            for (int i = 0; FAM[i]; i++) { const char *p = FAM[i], *q = f; while (*p && *p == *q) { p++; q++; } if (!*p) { cpy(c->grupo, CT_GRUPO, "Familia"); break; } }
        }
    }
    return ct_vacio(c) ? 0 : x.n;
}
void aia_completa_contacto(struct ct_contacto *c, const struct ct_contacto *r)
{
    for (int i = 0; i < CT_NEMAIL; i++) {
        if (!r->email[i][0]) continue;
        int ya = 0; for (int j = 0; j < CT_NEMAIL; j++) { char a[CT_EMAIL], b[CT_EMAIL]; ct_pliega(c->email[j], a, sizeof a); ct_pliega(r->email[i], b, sizeof b); const char *p = a, *q = b; while (*p && *p == *q) { p++; q++; } if (!*p && !*q && a[0]) ya = 1; }
        if (!ya) for (int j = 0; j < CT_NEMAIL; j++) if (!c->email[j][0]) { cpy(c->email[j], CT_EMAIL, r->email[i]); c->t_email[j] = r->t_email[i]; break; }
    }
    for (int i = 0; i < CT_NTEL; i++) {
        if (!r->tel[i][0]) continue;
        char di[40]; uint32_t k = 0; for (const char *s = r->tel[i]; *s && k + 1 < sizeof di; s++) if (*s >= '0' && *s <= '9') di[k++] = *s; di[k] = 0;
        int ya = 0;
        for (int j = 0; j < CT_NTEL && !ya; j++) { char dj[40]; uint32_t q = 0; for (const char *s = c->tel[j]; *s && q + 1 < sizeof dj; s++) if (*s >= '0' && *s <= '9') dj[q++] = *s; dj[q] = 0; if (q && q == k) { uint32_t z = 0; while (z < k && di[z] == dj[z]) z++; ya = z == k; } }
        if (!ya) for (int j = 0; j < CT_NTEL; j++) if (!c->tel[j][0]) { cpy(c->tel[j], CT_TEL, r->tel[i]); c->t_tel[j] = r->t_tel[i]; break; }
    }
    if (!c->nac_m && r->nac_m) { c->nac_y = r->nac_y; c->nac_m = r->nac_m; c->nac_d = r->nac_d; }
    if (!c->nombre[0] && !c->apellidos[0] && (r->nombre[0] || r->apellidos[0])) { cpy(c->nombre, CT_NOM, r->nombre); cpy(c->apellidos, CT_APE, r->apellidos); }
}

/* ---------------------------------------------------------------- citas */
static const char *const DSEM[7] = { "lunes", "martes", "mi\303\251rcoles", "jueves", "viernes", "s\303\241bado", "domingo" };
void aia_prompt_cita(char *o, uint32_t cap, const char *frase, int y, int m, int d, int h, int mi, int dsem)
{
    uint32_t p = 0; if (cap) o[0] = 0;
    put(o, cap, &p, "Hoy es "); put(o, cap, &p, DSEM[dsem >= 0 && dsem < 7 ? dsem : 0]); put(o, cap, &p, " ");
    putn(o, cap, &p, y, 4); put(o, cap, &p, "-"); putn(o, cap, &p, m, 2); put(o, cap, &p, "-"); putn(o, cap, &p, d, 2);
    put(o, cap, &p, " y son las "); putn(o, cap, &p, h, 2); put(o, cap, &p, ":"); putn(o, cap, &p, mi, 2);
    put(o, cap, &p, ".\nLo que dice el usuario: "); put(o, cap, &p, frase);
}
struct ctx_e { struct ag_ev *e; int y, m, d, h, mi, tiene_fecha, tiene_hora, todo; };
static int num(const char **s, int *v, int maxd)
{
    const char *p = *s; while (*p == ' ') p++;
    if (!(*p >= '0' && *p <= '9')) return 0;
    int n = 0, k = 0; while (*p >= '0' && *p <= '9' && k < maxd) { n = n * 10 + (*p - '0'); p++; k++; }
    *v = n; *s = p; return 1;
}
static int empieza(const char *f, const char *k) { while (*k) { if (*f++ != *k++) return 0; } return 1; }
static void campo_e(const char *campo, const char *valor, void *a)
{
    struct ctx_e *x = (struct ctx_e *)a;
    char f[32]; ct_pliega(campo, f, sizeof f);
    char v[CT_NOTA]; ct_pliega(valor, v, sizeof v);
    if (vacio_o_nada(valor) && !empieza(f, "repite") && !empieza(f, "todo")) return;
    if (empieza(f, "titulo") || empieza(f, "asunto")) cpy(x->e->titulo, AG_TIT, valor);
    else if (empieza(f, "fecha") || empieza(f, "dia")) {
        const char *s = valor; int a1, a2, a3;
        if (num(&s, &a1, 4) && (*s == '-' || *s == '/') && (s++, num(&s, &a2, 2)) && (*s == '-' || *s == '/') && (s++, num(&s, &a3, 4))) {
            if (a1 > 31) { x->y = a1; x->m = a2; x->d = a3; } else { x->d = a1; x->m = a2; x->y = a3 < 100 ? 2000 + a3 : a3; }
            if (x->m >= 1 && x->m <= 12 && x->d >= 1 && x->d <= 31 && x->y >= 1970 && x->y < 2200) x->tiene_fecha = 1;
        }
    } else if (empieza(f, "hora")) {
        const char *s = valor; int hh, mm = 0;
        if (num(&s, &hh, 2)) { if (*s == ':' || *s == '.' || *s == 'h') { s++; (void)num(&s, &mm, 2); } if (hh < 24 && mm < 60) { x->h = hh; x->mi = mm; x->tiene_hora = 1; } }
    } else if (empieza(f, "todo")) x->todo = v[0] == 's' || v[0] == 'y' || v[0] == 't';
    else if (empieza(f, "duracion")) { const char *s = valor; int n; if (num(&s, &n, 5)) { while (*s == ' ') s++; if (*s == 'h') n *= 60; if (n > 0 && n < 60 * 24 * 14) x->e->dur = (uint32_t)n; } }
    else if (empieza(f, "lugar") || empieza(f, "sitio") || empieza(f, "donde")) cpy(x->e->lugar, AG_LUG, valor);
    else if (empieza(f, "aviso") || empieza(f, "recordatorio")) { const char *s = valor; int n; if (num(&s, &n, 5)) { while (*s == ' ') s++; if (*s == 'h') n *= 60; else if (*s == 'd') n *= 1440; if (n >= 0 && n < 30000) x->e->antes = (int16_t)n; } }
    else if (empieza(f, "repite") || empieza(f, "repeticion")) {
        x->e->rep = empieza(v, "diari") || empieza(v, "cada dia") ? AG_REP_DIA : empieza(v, "seman") ? AG_REP_SEM : empieza(v, "mensual") ? AG_REP_MES
                  : empieza(v, "anual") || empieza(v, "cada ano") ? AG_REP_ANO : empieza(v, "labor") ? AG_REP_LAB : AG_REP_NO;
        if (x->e->rep) x->e->cada = 1;
    } else if (empieza(f, "categoria")) {
        for (int c = 0; c < AG_NCAT; c++) { char n[24]; ct_pliega(ag_nombre_cat(c), n, sizeof n); if (empieza(v, n)) { x->e->cat = (uint8_t)c; break; } }
    } else if (empieza(f, "nota")) cpy(x->e->nota, AG_NOTA, valor);
}
int aia_cita(const char *resp, struct ag_ev *e)
{
    char *z = (char *)e; for (uint32_t k = 0; k < sizeof *e; k++) z[k] = 0;
    e->antes = -1; e->cada = 1;
    struct ctx_e x; x.e = e; x.y = x.m = x.d = x.h = x.mi = 0; x.tiene_fecha = x.tiene_hora = x.todo = 0;
    if (!resp) return -1;
    lineas(resp, campo_e, &x);
    if (!x.tiene_fecha || !e->titulo[0]) return -1;
    if (x.m == 2 && x.d > 29) return -1;
    if (x.todo || !x.tiene_hora) { e->todo_dia = 1; e->ini = ag_min(x.y, x.m, x.d, 0, 0); e->dur = 0; }
    else e->ini = ag_min(x.y, x.m, x.d, x.h, x.mi);
    if (!e->rep) e->cada = 1;
    return 0;
}
