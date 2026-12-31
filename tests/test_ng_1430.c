/* SOMA_1430_NEOGEO_COMPARA: se fija una version del juego, se cambia algo y se juegan las mismas partidas en las dos: igual, solo se ve distinta, o se juega
 * distinto, y en que cuadro se separan. FOTO=carpeta */
#include "ng_est_1411.h"
static const char *TX(const char *r) { struct fich *f = fi(r); return f ? (const char *)f->d : ""; }
static void espera_prueba(void) { for (int i = 0; i < 60 && g_monta; i++) pasa(1); }
static int compara_(struct cmp_ *q) { (void)pulsa(A_PRU, 5); espera_prueba(); pinta(); return cmp_lee("campo", q); }
int main(void)
{
    prepara(); CK(nuevo_proy("plataformas") && abre_nodo("proyecto.txt") && pulsa(A_PEST, PE_PRU), "pruebas"); pinta(); CK(pulsa(A_PRVE, 1) && g_pr_ver == 1, "comparar versiones"); pinta(); CK(zona_de(A_PRU, 4) >= 0 && zona_de(A_PRU, 5) < 0, "aun no hay con que comparar"); foto("190_sin_fijar");
    CK(pulsa(A_PRU, 4), "fijar"); espera_prueba(); pinta(); CK(g_ref_hay == 1 && !g_nerr && g_ref_f[0], "fijada: %s", g_ref_f); CK(zona_de(A_PRU, 5) < 0 || !g_lpr.k, "y sin partidas no se compara"); CK(empieza(TX("salida/referencia.txt"), "niveles: campo"), "con sus niveles: %.40s", TX("salida/referencia.txt")); foto("191_sin_partidas");
    /* una partida: correr a la derecha y saltar */
    { static const char P[] = "nivel: campo\nmando: 40*0 60*8 20*24 60*8 20*24 70*8 20*24 60*8 40*0\n"; fi_pon("pruebas/campo.txt", (uint8_t *)strdup(P), sizeof P - 1, 0); lee_lista("pruebas", &g_lpr); cpy(g_lpr.n[g_lpr.k++], "campo", 32); escribe_lista("pruebas", &g_lpr); } pinta();
    struct cmp_ q; CK(compara_(&q) && !q.falta && q.vis == -1 && q.cam == -1 && q.foto == -1, "sin cambiar nada, exactamente igual: imagen %d, camino %d", q.vis, q.cam); CK(strstr(g_msg, "1 partida sale exactamente igual") != 0, "lo dice: %s", g_msg); CK(q.l[0].cua > 200 && q.l[0].cua == q.l[1].cua && q.l[0].med == q.l[1].med && q.l[0].med > 50 && q.l[0].max >= q.l[0].med && q.l[0].max < 1100, "%u cuadros, %u por mil de media y %u de maximo", q.l[0].cua, q.l[0].med, q.l[0].max); foto("192_igual");
    /* otro color de fondo: se juega igual, pero se ve distinta */
    { struct fich *f = fi("graficos/heroe.png"); CK(f != 0, "el heroe"); struct img *m = im("graficos/heroe.png"); int w = m->w, h = m->h; uint32_t *px = malloc((size_t)(w * h) * 4); for (int i = 0; i < w * h; i++) px[i] = m->px[i] ? (m->px[i] ^ 0x00404040u) | 0xFF000000u : 0xFFFF00FFu; size_t cap = (size_t)(w * h) * 4 + 4096; uint8_t *o = malloc(cap); void *wk = malloc(png_work_size(w, h)); size_t k = png_encode_rgb(px, w, h, o, cap, wk); fi_pon("graficos/heroe.png", o, (uint32_t)k, 0); free(px); free(wk); }
    CK(compara_(&q) && q.vis >= 0 && q.cam == -1 && q.pct >= 50 && q.foto == 0 && q.l[0].r == q.l[1].r, "el heroe de otro color: desde el cuadro %d, el %d %%, camino %d", q.vis, q.pct, q.cam); { struct img *a = im("salida/compara_0_antes.png"), *b = im("salida/compara_0_ahora.png"); int d = 0; CK(a && b && a->px && b->px && a->w == 320 && a->h == 224, "las dos fotos"); if (a && b && a->px && b->px) for (int i = 0; i < 320 * 224; i++) d += a->px[i] != b->px[i]; CK(d > 100 && d < 2000, "solo cambia el heroe: %d puntos", d); } foto("193_se_ve_distinta");
    /* mas velocidad: se separan */
    dt_pon("personajes/heroe.txt", "velocidad", "3"); CK(compara_(&q) && q.cam > 30 && q.cam < 60 && q.xy[2] > q.xy[0], "corre mas: se separan en el %d, de %d a %d", q.cam, q.xy[0], q.xy[2]); foto("194_se_separan");
    /* la version fijada no la toca montar otras veces; y fijar otra vez deja las dos iguales */
    CK(pulsa(A_PRU, 4), "fijar la de ahora"); espera_prueba(); pinta(); CK(!cmp_lee("campo", &q), "lo de antes ya no vale"); CK(compara_(&q) && q.vis == -1 && q.cam == -1, "y es igual a si misma");
    /* un nivel nuevo, que la fijada no tenia */
    { static const char P[] = "nivel: otro\nmando: 40*0\n"; fi_pon("pruebas/dos.txt", (uint8_t *)strdup(P), sizeof P - 1, 0); lee_lista("pruebas", &g_lpr); cpy(g_lpr.n[g_lpr.k++], "dos", 32); escribe_lista("pruebas", &g_lpr); struct fich *f = fi("niveles/campo.txt"); fi_pon("niveles/otro.txt", (uint8_t *)strdup((const char *)f->d), f->n, 0); lee_lista("niveles", &g_lni); cpy(g_lni.n[g_lni.k++], "otro", 32); escribe_lista("niveles", &g_lni); }
    CK(compara_(&q) && q.vis == -1, "la de siempre, igual"); CK(cmp_lee("dos", &q) && q.falta == 2, "la del nivel nuevo: no estaba en la fijada (%d)", q.falta); foto("195_falta");
    /* los numeros no estropean lo del explorador */
    (void)pulsa(A_PRVE, 0); pinta(); CK(zona_de(A_PRU, 0) >= 0, "y las pruebas siguen donde estaban");
    /* un fallo al montar se dice */
    fi_pon("niveles/otro.txt", (uint8_t *)strdup("esto no\n"), 8, 0); (void)pulsa(A_PRVE, 1); pinta(); (void)pulsa(A_PRU, 5); espera_prueba(); CK(g_nerr > 0, "si no se monta, lo dice: %s", g_nerr ? g_err_t[0] : "nada");
    printf("%s Neo Geo, comparar versiones (1430): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", n_ck, fallos); return fallos != 0;
}
