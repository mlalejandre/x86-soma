/* SOMA_1429_NEOGEO_ORDENES: el depurador del estudio con ordenes (megadrive neogeo depura ...): lo que entiende, lo que contesta y lo que dice cuando algo no va.
 * Con el emulador en su proceso aparte lo prueba tests/prueba_neogeo_pasos_1429.py, en QEMU */
#include "ng_est_1411.h"
static const char *di(const char *o, int cua) { neo_est_depura(o); CK(neo_est_depura_dice() == 0, "%s: aun no ha contestado", o); pasa(1); const char *s = neo_est_depura_dice(); CK(s != 0, "%s: contesta", o); if (cua) { pasa(cua); neo_est_depura(""); pasa(1); s = neo_est_depura_dice(); } return s ? s : ""; }
int main(void)
{
    prepara(); const char *s = di("", 0); CK(strstr(s, "jugando a nada en el estudio") != 0, "sin nada abierto: %s", s); s = di("paso", 0); CK(strstr(s, "proyecto abierto en el estudio") != 0, "y un paso, menos: %s", s);
    CK(nuevo_proy("plataformas"), "nuevo"); s = di("paso", 0); CK(strstr(s, "Primero hay que jugar") != 0, "sin jugar: %s", s); s = di("baila", 0); CK(strstr(s, "No entiendo") != 0, "una que no hay: %s", s);
    neo_est_depura("juega"); pasa(2); (void)espera_monta(); pasa(200); s = di("lee cuadros", 0); int v = 0; CK(sscanf(s, "cuadros = %d", &v) == 1 && v > 20 && strstr(s, "En marcha"), "lee: %s", s);
    s = di("lee nada_de_nada", 0); CK(strstr(s, "No hay ninguna variable suelta que se llame nada_de_nada") != 0, "una variable que no hay: %s", s); s = di("lee actores", 0); CK(strstr(s, "No hay ninguna variable suelta") != 0, "una tabla no se lee asi: %s", s);
    s = di("para principal", 0); CK(strstr(s, "Va con el archivo y la l") != 0, "sin linea: %s", s); s = di("vigila cuadros", 5); CK(strstr(s, "porque ha cambiado cuadros: ") && strstr(s, "sitio: motor/") && strstr(s, "D0=") && strstr(s, "SR="), "vigila: %s", s);
    int a = 0, b = 0; const char *p = strstr(s, "cuadros: "); CK(p && sscanf(p, "cuadros: %d -> %d", &a, &b) == 2 && b == a + 1, "de %d a %d", a, b); s = di("paso instruccion", 2); CK(strstr(s, "tras un paso") != 0, "una instruccion: %s", s);
    s = di("vigila", 0); CK(strstr(s, "Ya no se vigila") && !g_vig_n[0], "ya no: %s", s); s = di("sigue", 5); CK(strstr(s, "En marcha") != 0, "sigue: %s", s);
    static char largo[400]; memset(largo, 'x', 399); s = di(largo, 0); CK(strstr(s, "No entiendo") != 0, "una muy larga no rompe nada");
    printf("%s Neo Geo, el depurador con ordenes (1429): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", n_ck, fallos); return fallos != 0;
}
