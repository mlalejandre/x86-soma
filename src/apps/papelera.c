/* SOMA_603_PAPELERA: lo que se borra en Mi unidad no desaparece: va a /usuario/Papelera, de donde se puede recuperar (vuelve a su
 * sitio) o borrar para siempre (Vaciar). De donde vino cada cosa se apunta en /etc/papelera.txt ("nombre en la papelera" TAB "ruta
 * original"), fuera de la vista del usuario. Los nombres repetidos se numeran: "carta (2).docx". */
#include "papelera.h"
#include "fs.h"
#include "mem.h"
#include "unidades.h"
#include "exfat.h"
#include "soma_str.h"
#include "console.h"

#define INDICE "/etc/papelera.txt"

static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cpy(char *d, uint32_t cap, const char *s) { uint32_t i = 0; if (!cap) return; while (s && s[i] && i + 1 < cap) { d[i] = s[i]; i++; } d[i] = 0; }
static void cat(char *d, uint32_t cap, const char *s) { uint32_t n = sl(d); while (s && *s && n + 1 < cap) d[n++] = *s++; if (cap) d[n < cap ? n : cap - 1] = 0; }
static int empieza(const char *a, const char *b) { while (*b) if (*a++ != *b++) return 0; return 1; }
static int igual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static const char *base(const char *r) { const char *b = r; for (; *r; r++) if (*r == '/' && r[1]) b = r + 1; return b; }

int pap_es(const char *r) { return r && empieza(r, PAP_DIR) && (r[sizeof PAP_DIR - 1] == 0 || r[sizeof PAP_DIR - 1] == '/'); }
int pap_admite(const char *r) { return r && empieza(r, "/usuario/") && !pap_es(r) && r[9]; }
static int existe(const char *r) { uint64_t t; int dir; (void)dir; return vfs_size(r) >= 0 || unid_tam(r, &t, &dir) == 0; }

/* ---------------------------------------------------------------- el indice */
static char *lee_indice(uint32_t *n) { char *b = vfs_read_alloc(INDICE, n); if (!b) { *n = 0; } return b; }
/* la ruta original de un nombre de la papelera (1 si esta) */
static int origen_de(const char *nombre, char *o, uint32_t cap)
{
    uint32_t n; char *b = lee_indice(&n); int ok = 0;
    if (!b) return 0;
    for (char *l = b; *l && !ok; ) {
        char *e = l; while (*e && *e != '\n') e++;
        char *t = l; while (t < e && *t != '\t') t++;
        if (t < e && (uint32_t)(t - l) == sl(nombre)) {
            uint32_t k = 0; while (l + k < t && l[k] == nombre[k]) k++;
            if (l + k == t) { uint32_t m = (uint32_t)(e - t - 1); if (m + 1 > cap) m = cap - 1; for (uint32_t i = 0; i < m; i++) o[i] = t[1 + i]; o[m] = 0; ok = 1; }
        }
        l = *e ? e + 1 : e;
    }
    kfree(b);
    return ok;
}
/* quita la linea de un nombre (o todas si nombre es 0) y anade otra si nueva != 0 */
static int reescribe(const char *quita, const char *nueva)
{
    uint32_t n; char *b = lee_indice(&n);
    uint32_t cap = n + (nueva ? sl(nueva) : 0) + 2; char *o = (char *)kmalloc(cap); uint32_t p = 0;
    if (!o) { if (b) kfree(b); return -1; }
    if (b && quita) for (char *l = b; *l; ) {
        char *e = l; while (*e && *e != '\n') e++;
        char *t = l; while (t < e && *t != '\t') t++;
        int es = (uint32_t)(t - l) == sl(quita); for (uint32_t k = 0; es && l + k < t; k++) if (l[k] != quita[k]) es = 0;
        if (!es && e > l) { for (char *z = l; z < e; z++) o[p++] = *z; o[p++] = '\n'; }
        l = *e ? e + 1 : e;
    }
    if (nueva) { for (const char *z = nueva; *z; z++) o[p++] = *z; o[p++] = '\n'; }
    int r = vfs_write(INDICE, o, p) < 0 ? -1 : 0;
    kfree(o); if (b) kfree(b);
    return r;
}
/* "carta.docx" -> "carta (2).docx" si ya hay uno con ese nombre en dir */
static void libre(const char *dir, const char *nombre, char *o, uint32_t cap)
{
    char r[PAP_RUTA]; cpy(r, sizeof r, dir); cat(r, sizeof r, "/"); cat(r, sizeof r, nombre);
    if (!existe(r)) { cpy(o, cap, r); return; }
    const char *pto = 0; for (const char *z = nombre; *z; z++) if (*z == '.' && z != nombre) pto = z;
    for (int k = 2; k < 1000; k++) {
        char t[PAP_RUTA]; uint32_t q = 0; t[0] = 0;
        cpy(t, sizeof t, dir); cat(t, sizeof t, "/"); q = sl(t);
        for (const char *z = nombre; *z && (!pto || z < pto) && q + 1 < sizeof t; z++) t[q++] = *z;
        t[q] = 0; cat(t, sizeof t, " ("); { char nb[12]; uint32_t p = 0; soma_str_put_dec(nb, sizeof nb, &p, (uint32_t)k); cat(t, sizeof t, nb); } cat(t, sizeof t, ")");
        if (pto) cat(t, sizeof t, pto);
        if (!existe(t)) { cpy(o, cap, t); return; }
    }
    cpy(o, cap, r);
}

/* ---------------------------------------------------------------- mover, recuperar, vaciar */
int pap_mueve(const char *r, char *msg, uint32_t cap)
{
    if (cap) msg[0] = 0;
    if (!pap_admite(r)) { cpy(msg, cap, "Solo va a la Papelera lo de Mi unidad (/usuario)."); return -1; }
    if (!existe(PAP_DIR) && vfs_unid_mkdir(PAP_DIR) != 0) { cpy(msg, cap, "No se pudo crear la Papelera."); return -2; }
    char d[PAP_RUTA]; libre(PAP_DIR, base(r), d, sizeof d);
    if (vfs_unid_rename(r, d) != 0) { cpy(msg, cap, "No se pudo mover a la Papelera."); return -3; }
    char l[PAP_RUTA * 2]; cpy(l, sizeof l, base(d)); cat(l, sizeof l, "\t"); cat(l, sizeof l, r);
    (void)reescribe(base(d), l);
    cpy(msg, cap, "En la Papelera: "); cat(msg, cap, base(d));
    return 0;
}
int pap_recupera(const char *r, char *msg, uint32_t cap)
{
    if (cap) msg[0] = 0;
    char rr[PAP_RUTA];
    if (r[0] != '/') { cpy(rr, sizeof rr, PAP_DIR "/"); cat(rr, sizeof rr, r); r = rr; }  /* solo el nombre */
    if (!pap_es(r) || igual(r, PAP_DIR)) { cpy(msg, cap, "Eso no esta en la Papelera."); return -1; }
    const char *nm = base(r);
    char o[PAP_RUTA];
    if (!origen_de(nm, o, sizeof o)) { cpy(o, sizeof o, "/usuario/"); cat(o, sizeof o, nm); }   /* sin apunte: a la raiz */
    char dir[PAP_RUTA]; cpy(dir, sizeof dir, o); { uint32_t k = sl(dir); while (k && dir[k - 1] != '/') k--; if (k > 1) k--; dir[k] = 0; }
    if (dir[0] && !igual(dir, "/usuario") && !existe(dir)) (void)vfs_unid_mkdir(dir);   /* la carpeta de donde salio, si ya no esta */
    char d[PAP_RUTA]; libre(dir[0] ? dir : "/usuario", base(o), d, sizeof d);
    if (vfs_unid_rename(r, d) != 0) { cpy(msg, cap, "No se pudo recuperar."); return -2; }
    (void)reescribe(nm, 0);
    cpy(msg, cap, "Recuperado en "); cat(msg, cap, d);
    return 0;
}
int pap_vacia(char *msg, uint32_t cap)
{
    if (cap) msg[0] = 0;
    int n = 0;
    if (existe(PAP_DIR)) {
        int total = 0, cuantos = 64;
        struct exfat_dirent *d = (struct exfat_dirent *)kmalloc((size_t)cuantos * sizeof *d);
        if (!d) { cpy(msg, cap, "Memoria insuficiente."); return -1; }
        for (int vuelta = 0; vuelta < 1000; vuelta++) {           /* de 64 en 64 */
            int k = unid_listar(PAP_DIR, d, cuantos, &total);
            if (k <= 0) break;
            for (int i = 0; i < k; i++) { char r[PAP_RUTA]; cpy(r, sizeof r, PAP_DIR "/"); cat(r, sizeof r, d[i].name); if (vfs_unid_borrar_rec(r) == 0) n++; }
        }
        kfree(d);
    }
    (void)vfs_write(INDICE, "", 0);
    cpy(msg, cap, "Papelera vaciada: "); { char nb[12]; uint32_t p = 0; soma_str_put_dec(nb, sizeof nb, &p, (uint32_t)n); cat(msg, cap, nb); }
    cat(msg, cap, n == 1 ? " elemento borrado para siempre." : " elementos borrados para siempre.");
    return n;
}
int pap_cuenta(void)
{
    if (!existe(PAP_DIR)) return 0;
    static struct exfat_dirent uno; int total = 0;
    return unid_listar(PAP_DIR, &uno, 1, &total) >= 0 ? total : 0;
}

/* ---------------------------------------------------------------- orden "papelera" */
static int pal(const char *a, const char *w) { while (*w && *a == *w) { a++; w++; } return !*w && (*a == 0 || *a == ' '); }
int pap_cmd(const char *a, char *out, uint32_t max)
{
    uint32_t p = 0; char m[256];
    if (max) out[0] = 0;
    while (a && *a == ' ') a++;
    if (!a || !*a || pal(a, "lista")) {
        int n = pap_cuenta();
        soma_str_put(out, max, &p, "Papelera ("); soma_str_put(out, max, &p, PAP_DIR); soma_str_put(out, max, &p, "): ");
        soma_str_put_dec(out, max, &p, (uint32_t)n); soma_str_put(out, max, &p, n == 1 ? " elemento\n" : " elementos\n");
        uint32_t k; char *b = lee_indice(&k);
        if (b) { for (char *l = b; *l; ) { char *e = l; while (*e && *e != '\n') e++; char c = *e; *e = 0;
                    char *t = l; while (*t && *t != '\t') t++;
                    if (*t) { *t = 0; soma_str_put(out, max, &p, "  "); soma_str_put(out, max, &p, l); soma_str_put(out, max, &p, "   <- "); soma_str_put(out, max, &p, t + 1); soma_str_put(out, max, &p, "\n"); }
                    *e = c; l = *e ? e + 1 : e; } kfree(b); }
        soma_str_put(out, max, &p, "(papelera mueve <ruta> | recupera <nombre> | vacia)");
        return 1;
    }
    if (pal(a, "mueve")) { a += 5; while (*a == ' ') a++; pap_mueve(a, m, sizeof m); soma_str_put(out, max, &p, m); return 1; }
    if (pal(a, "recupera")) { a += 8; while (*a == ' ') a++; pap_recupera(a, m, sizeof m); soma_str_put(out, max, &p, m); return 1; }
    if (pal(a, "vacia")) { pap_vacia(m, sizeof m); soma_str_put(out, max, &p, m); return 1; }
    soma_str_put(out, max, &p, "Uso: papelera [lista] | mueve <ruta> | recupera <nombre> | vacia");
    return 1;
}
