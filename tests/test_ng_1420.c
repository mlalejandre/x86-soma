/* SOMA_1420_NEOGEO_AVENTURA: el juego de muestra, El faro dormido, por dentro y por fuera: se monta sin avisos, se ve bien, va a 60 cuadros, y el
 * explorador se lo pasa entero. FOTO=carpeta. EXPLORA=1: ademas, lo explora entero (minutos) */
#include "ng_est_1411.h"
static const char *TX(const char *r) { struct fich *f = fi(r); return f ? (const char *)f->d : ""; }
static int linea_(const char *t) { for (int i = 0; i < g_nli; i++) if (!strcmp(g_li[i].t, t)) return i; return -1; }
static int dice(const char *t) { int i = linea_(t); return i < 0 ? -1 : g_li[i].e; }
static void perfil(const char *q) { printf("%s:", q); static int o[1500]; int n = 0; for (int i = 0; i < g_nfd; i++) if (g_fd[i].cic > 1500) o[n++] = i; for (int i = 1; i < n; i++) for (int j = i; j && g_fd[o[j]].cic > g_fd[o[j - 1]].cic; j--) { int t = o[j]; o[j] = o[j - 1]; o[j - 1] = t; } for (int i = 0; i < n && i < 14; i++) printf(" %s %.1f%%", g_fd[o[i]].n, g_fd[o[i]].cic * 100.0 / NGM_CUADRO); printf("\n"); }
int main(void)
{
    prepara(); pinta(); foto("160_inicio"); CK(pulsa(A_PLANT, 4) && g_plant == 4, "la primera de la lista"); CK(nuevo_proy("aventura"), "nuevo"); (void)pulsa(A_VISTA, 1); (void)pulsa(A_JUGAR, 0); (void)espera_monta(); CK(!g_nerr, "se monta: %s", g_err_t[0]); CK(!strstr(TX("salida/informe.txt"), "colores"), "sin juntar colores: %s", strstr(TX("salida/informe.txt"), "Avisos")); (void)neo_est_key(27);
    static const char *const NI[] = { "playa", "pinar", "cueva", "faro", "cima" };
    for (int i = 0; i < 5; i++) {
        char r[60], q[40]; snprintf(r, sizeof r, "niveles/%s.txt", NI[i]); CK(abre_nodo(r) && pulsa(A_JUGAR_NIVEL, 0), "%s", r); (void)espera_monta(); CK(!g_nerr, "%s", g_err_t[0]); pasa(30); snprintf(q, sizeof q, "16%d_%s", i + 1, NI[i]); (void)neo_est_key(27); CK(abre_nodo("proyecto.txt") && pulsa(A_PEST, PE_DEP), "por dentro"); nj_orden(NJ_SIGUE, 0);
        g_foco_juego = 0; uint32_t p0 = rv("perdidos", 0, 2); for (int k = 0; k < 8; k++) { t_boton = NG_A; pasa(30); t_boton = NG_DCHA | (k & 1 ? NG_A : 0); pasa(50); } t_boton = 0; pinta(); if (getenv("PERFIL")) perfil(NI[i]); uint32_t pe = rv("perdidos", 0, 2) - p0; CK(pe < 40, "%s: %u cuadros perdidos", NI[i], pe); foto(q);
    }
    /* las partidas que lleva: si el motor cambia y dejan de valer, se hacen otra vez (docs/PARCHE_1420) */
    nj_orden(NJ_PARA, 0); { const char *q = getenv("EXPLORA") ? "segundos 3600\n" : "segundos 1\n"; char r[200]; snprintf(r, sizeof r, "%s/salida/prueba_que.txt", g_carpeta); vfs_write(r, q, (int)strlen(q)); static struct deco_res dr; char err[600] = ""; snprintf(t_carp, sizeof t_carp, "%s", g_carpeta); CK(!neo_proy_hace(6, &T_ES, &dr, err, sizeof err), "el explorador: %s", err); fi_olvida("salida/pruebas.txt"); }
    for (int i = 0; i < 5; i++) { struct prue q; CK(pru_lee("partida ", NI[i], &q, 0) && q.pasa && q.lento < 60, "%s: pasa %d, lento %d", NI[i], q.pasa, q.lento); }
    /* la lista para el cartucho */
    CK(pulsa(A_PEST, PE_CART), "Cartucho"); pinta(); foto("167_lista"); CK(dice("Se monta") == LI_BIEN && dice("Se pueden pasar") == LI_BIEN && dice("Va a 60 cuadros") == LI_BIEN && dice("Lo que gasta") == LI_FALTA && dice("Los textos") == LI_BIEN && dice("Quien lo firma") == LI_MIRA && dice("C\303\263digo de seguridad") == LI_MIRA, "lo que queda: %d %d %d %d %d %d", dice("Se monta"), dice("Se pueden pasar"), dice("Va a 60 cuadros"), dice("Lo que gasta"), dice("Los textos"), dice("Quien lo firma"));
    dt_pon("proyecto.txt", "autor", "Yo"); dt_pon("proyecto.txt", "numero", "9123"); { uint8_t se[600] = { 0 }; fi_pon("datos/seguridad.bin", se, sizeof se, 0); } pinta(); CK(dice("Quien lo firma") == LI_BIEN && dice("N\303\272mero de juego") == LI_BIEN && dice("C\303\263digo de seguridad") == LI_BIEN, "firmado"); fi_pon("datos/seguridad.bin", 0, 0, 0);
    CK(pulsa(A_LISTA, linea_("Lo que gasta")), "a jugar"); (void)espera_monta(); (void)neo_est_key(27); pasa(200); CK(abre_nodo("proyecto.txt") && pulsa(A_PEST, PE_CART), "otra vez"); pinta(); CK(dice("Sprites por l\303\255nea") == LI_BIEN && dice("Perro guardi\303\241n") == LI_BIEN && dice("Procesador") == LI_BIEN, "medido: %d %d %d", dice("Sprites por l\303\255nea"), dice("Perro guardi\303\241n"), dice("Procesador")); foto("168_lista"); CK(pulsa(A_LISTA, linea_("Se pueden pasar")) && g_pest == PE_PRU, "lleva a Pruebas");
    dt_pon("personajes/nora.txt", "vida", "900"); monta(M_VIVO); (void)espera_monta(); CK(g_nerr, "un error"); (void)abre_nodo("proyecto.txt"); (void)pulsa(A_PEST, PE_CART); pinta(); CK(dice("Se monta") == LI_MAL, "lo dice"); foto("169_mal");
    printf("%s Neo Geo, la aventura (1420): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", n_ck, fallos); return fallos != 0;
}
