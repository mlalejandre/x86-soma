/* SOMA_1441_NEOGEO_GRABA: musicas y voces enteras desde un WAV, por el canal ADPCM-B: lo que se convierte, lo que suena en la consola, que se repite, que un efecto la quita, que
 * se para; lo que no se vuelve a convertir; los fallos que se dicen; y el estudio: traer el WAV, su forma, su calidad, y los efectos largos. FOTO=carpeta */
#include "ng_est_1411.h"
#include <math.h>
#include "neo_son.h"
void selector_prueba_pon(struct selector *s, const char *ruta);
static const char *TX(const char *r) { struct fich *f = fi(r); return f ? (const char *)f->d : ""; }
static uint32_t suena_(int cuadros) { t_ruido = 0; pasa(cuadros); return t_ruido; }
static struct ng_son *S_(void) { return &N->son; }
/* un tono de f Hz que dura ms; o, si f es 0, un ruido */
static uint32_t wav_haz(uint8_t **o, int hz, int ca, int bi, int f, int ms, int vol)
{
    uint32_t n = (uint32_t)((int64_t)hz * ms / 1000), by = (uint32_t)(ca * bi / 8), t = 44 + n * by; uint8_t *b = calloc(1, t); memcpy(b, "RIFF", 4); uint32_t v = t - 8; memcpy(b + 4, &v, 4); memcpy(b + 8, "WAVEfmt ", 8); v = 16; memcpy(b + 16, &v, 4); b[20] = 1; b[22] = (uint8_t)ca; v = (uint32_t)hz; memcpy(b + 24, &v, 4); v *= by; memcpy(b + 28, &v, 4); b[32] = (uint8_t)by; b[34] = (uint8_t)bi; memcpy(b + 36, "data", 4); v = n * by; memcpy(b + 40, &v, 4);
    uint32_t s = 7; for (uint32_t i = 0; i < n; i++) { double q; if (f) q = sin(2 * M_PI * f * i / hz); else { s = s * 1103515245u + 12345u; q = (double)(s >> 8 & 0xFFFF) / 32768.0 - 1; } int x = (int)(q * vol); for (int c = 0; c < ca; c++) { if (bi == 8) b[44 + i * by + (uint32_t)c] = (uint8_t)(x / 256 + 128); else { b[44 + i * by + (uint32_t)c * 2] = (uint8_t)x; b[45 + i * by + (uint32_t)c * 2] = (uint8_t)(x >> 8); } } }
    *o = b; return t;
}
static void wav_en(const char *ruta, int hz, int ca, int bi, int f, int ms, int vol) { uint8_t *b; uint32_t n = wav_haz(&b, hz, ca, bi, f, ms, vol); (void)vfs_write(ruta, (const char *)b, n); free(b); }
/* lo que oiria la consola de esos datos */
static int descifra(const uint8_t *d, int n, int16_t *o)
{
    static const int M[8] = { 57, 57, 57, 57, 77, 102, 128, 153 }; int a = 0, s = 127; for (int i = 0; i < n * 2; i++) { int q = i & 1 ? d[i / 2] & 15 : d[i / 2] >> 4, e = (2 * (q & 7) + 1) * s / 8; a += q & 8 ? -e : e; if (a > 32767) a = 32767; if (a < -32768) a = -32768; s = s * M[q & 7] / 64; if (s < 127) s = 127; if (s > 24576) s = 24576; o[i] = (int16_t)a; } return n * 2;
}
/* cuanto hay de un tono en unas muestras (Goertzel), de 0 a 1 */
static double tono(const int16_t *s, int n, double hz, double f) { double re = 0, im = 0, e = 0; for (int i = 0; i < n; i++) { re += s[i] * cos(2 * M_PI * f * i / hz); im += s[i] * sin(2 * M_PI * f * i / hz); e += (double)s[i] * s[i]; } return e < 1 ? 0 : 2 * (re * re + im * im) / (n * e); }
/* lo mismo, con un poco de holgura en el tono y en un trozo corto */
static double cerca(const int16_t *s, int n, double f) { double m = 0; if (n > 8000) n = 8000; for (int i = -10; i <= 10; i++) { double t = tono(s, n, 48000, f * (1 + i / 1000.0)); if (t > m) m = t; } return m; }
/* lo que sale del chip, de una vez */
static int16_t g_oi[48000 * 4]; static int g_noi;
static void oye(int cuadros) { g_noi = 0; for (int i = 0; i < cuadros; i++) { static int16_t s[8192]; ng_cuadro(N); int k = ng_son_saca(&N->son, s, 4096); for (int j = 0; j < k && g_noi < 48000 * 4; j++) g_oi[g_noi++] = s[j * 2]; } }

static void el_conversor(void)
{
    static int16_t o[2000000]; static const int H[][4] = { { 44100, 2, 16, 22050 }, { 22050, 1, 16, 22050 }, { 11025, 1, 8, 16000 }, { 48000, 2, 16, 8000 }, { 32000, 1, 8, 44100 } };
    snprintf(t_carp, sizeof t_carp, "/usuario/w"); for (int i = 0; i < 5; i++) {
        wav_en("/usuario/w/a.wav", H[i][0], H[i][1], H[i][2], 440, 1500, 20000); uint8_t *d; const char *e = ""; int p = nson_graba(&T_ES, "a.wav", H[i][3], &d, &e), q = (H[i][3] * 3 / 2 + 511) / 512; CK(p > 0 && abs(p - q) <= 1, "%d: %d paginas, y se esperaban %d %s", i, p, q, e); if (p <= 0) continue;
        int n = descifra(d, p * 256, o), m = H[i][3]; double t = tono(o + 200, H[i][3] / 5, H[i][3], p > 99 ? 440.0 * H[i][3] * 1.5 / (p * 512) : 440); int mx = 0; for (int k = 200; k < m; k++) if (abs(o[k]) > mx) mx = abs(o[k]); CK(t > 0.97 && mx > 18500 && mx < 21500, "%d: el mismo tono %.3f, y tan alto %d", i, t, mx); CK(n == p * 512, "entero"); free(d); }
    /* al bajar la calidad, lo que no cabe se quita en vez de volverse otro tono: 6000 Hz a 8000 seria uno de 2000 */
    wav_en("/usuario/w/a.wav", 44100, 1, 16, 6000, 1000, 20000); { uint8_t *d; const char *e = ""; int p = nson_graba(&T_ES, "a.wav", 8000, &d, &e); CK(p > 0, "%s", e); (void)descifra(d, p * 256, o); double s = 0; for (int k = 200; k < 7000; k++) s += (double)o[k] * o[k]; s = sqrt(s / 6800); CK(s < 5000, "el chirrido, de 14142 a %.0f", s); free(d); }
    /* a trozos y entero, lo mismo */
    wav_en("/usuario/w/a.wav", 32000, 2, 16, 0, 3000, 12000); { uint8_t *a, *b; const char *e = ""; struct deco_es es = T_ES; es.trozo = 0; int p = nson_graba(&T_ES, "a.wav", 22050, &a, &e), q = nson_graba(&es, "a.wav", 22050, &b, &e); CK(p > 0 && p == q && !memcmp(a, b, (size_t)p * 256), "a trozos y entero: %d %d", p, q); free(a); free(b); }
    /* lo que no vale */
    { uint8_t *d; const char *e = ""; CK(nson_graba(&T_ES, "no.wav", 22050, &d, &e) < 0 && strstr(e, "no lo encuentro"), "%s", e); (void)vfs_write("/usuario/w/b.wav", "RIFF no soy nada de eso, pero me lo hago", 40); CK(nson_graba(&T_ES, "b.wav", 22050, &d, &e) < 0, "un WAV que no lo es: %s", e); CK(nson_graba(&T_ES, "a.wav", 22050, &d, &e) > 0, "y uno bueno"); free(d); int i = busca("/usuario/w/a.wav"); F[i].d[20] = 85; CK(nson_graba(&T_ES, "a.wav", 22050, &d, &e) < 0 && strstr(e, "PCM"), "uno comprimido: %s", e); F[i].d[20] = 1; F[i].d[34] = 24; CK(nson_graba(&T_ES, "a.wav", 22050, &d, &e) < 0, "de 24 bits: %s", e); F[i].d[34] = 16;
      for (int t = 0; t < 400; t++) { uint8_t g[48]; memcpy(g, F[i].d, 48); for (int k = 0; k < 4; k++) F[i].d[4 + (t * 7 + k * 13) % 40] = (uint8_t)(t * 31 + k * 97); int p = nson_graba(&T_ES, "a.wav", 8000, &d, &e); if (p > 0) free(d); memcpy(F[i].d, g, 48); } }
}
static void pon(const char *r, const char *t) { texto_pon(r, t, (uint32_t)strlen(t), 0); }
static int monta_(void) { vuelca(1); monta(M_JUGAR); (void)espera_monta(); return !g_nerr; }

static void la_consola(void)
{
    char b[300]; completa(b, sizeof b, "sonido/tema.wav"); wav_en(b, 44100, 2, 16, 440, 3000, 20000); completa(b, sizeof b, "sonido/grito.wav"); wav_en(b, 22050, 1, 16, 1000, 1500, 20000);
    pon("sonido/tema.txt", "titulo: Un tema\ngrabacion: sonido/tema.wav\nhz: 22050\nvolumen: 15\n"); { char *t = malloc(sl(TX("sonido/efectos.txt")) + 200); snprintf(t, sl(TX("sonido/efectos.txt")) + 1, "%s", TX("sonido/efectos.txt")); snprintf(t + strlen(t), 100, "grito: grabacion sonido/grito.wav hz 16000 vol 12\n"); pon("sonido/efectos.txt", t); free(t); }
    dt_pon("proyecto.txt", "canciones", "portada campo cueva jefe tema"); CK(monta_(), "se monta: %s", g_err_t[0]); const char *a = P("salida/sonido.asm"); CK(strstr(a, "incbin \"salida/datos/g_tema_22050.bin\"") && strstr(a, "g_grito_16000.bin"), "sus datos"); CK(strstr(P("salida/simbolos.txt"), " S_GRITO") || strstr(P("salida/datos.ns"), "S_GRITO"), "S_GRITO"); CK(strstr(P("salida/datos.ns"), "M_TEMA") || strstr(P("salida/simbolos.txt"), "M_TEMA"), "M_TEMA");
    /* no se vuelve a convertir lo que no ha cambiado; y si cambia, si */
    completa(b, sizeof b, "salida/datos/g_tema_22050.bin"); { int i = busca(b); uint32_t n = F[i].n; F[i].d[n - 1] ^= 0x55; uint8_t v = F[i].d[n - 1]; CK(monta_(), "otra vez"); i = busca(b); CK(F[i].d[n - 1] == v, "no se ha vuelto a hacer"); char w[300]; completa(w, sizeof w, "sonido/tema.wav"); wav_en(w, 44100, 2, 16, 440, 3100, 20000); CK(monta_(), "con otro WAV"); i = busca(b); CK(F[i].n != n || F[i].d[n - 1] != v, "ahora si"); }
}
/* en el juego: la musica del primer nivel es la grabacion */
static void en_el_juego(void)
{
    static char no[96]; for (int k = 0; k < g_lni.k; k++) { ruta_de(no, sizeof no, "niveles", g_lni.n[k]); dt_pon(no, "musica", "tema"); } dt_pon("proyecto.txt", "musica", "tema"); CK(monta_(), "se monta: %s", g_err_t[0]);
    CK(abre_nodo("sonido/tema.txt"), "la cancion"); CK(pulsa(A_SONID, 0), "tocar"); (void)espera_monta(); pasa(100); CK(g_sala && !g_nerr, "la sala: %s", g_err_t[0]); struct ng_son *s = S_(); CK(s->b_on && s->b_bucle, "suena, y se repite: %d %d", s->b_on, s->b_bucle); CK(s->reg[0][0x1B] == 255 && (s->reg[0][0x11] & 0xC0) == 0xC0, "volumen %d, lados %02x", s->reg[0][0x1B], s->reg[0][0x11]); int dn = s->reg[0][0x19] | s->reg[0][0x1A] << 8; CK(abs(dn - 26011) < 3, "velocidad: %d", dn);
    oye(40); double t = cerca(g_oi, g_noi, 440); CK(t > 0.9, "sale el tono de 440: %.3f de %d muestras", t, g_noi);
    oye(400); t = cerca(g_oi + g_noi - 20000, 20000, 440); CK(s->b_on && t > 0.9, "y sigue al cabo de siete segundos: %.3f", t);
    CK(pulsa(A_SONID, 1), "parar"); pasa(30); CK(!s->b_on, "callada"); CK(suena_(20) < 200, "del todo");
    dt_pon("sonido/tema.txt", "vuelve", "no"); CK(pulsa(A_SONID, 0), "tocar"); (void)espera_monta(); pasa(100); CK(s->b_on && !s->b_bucle, "una vez"); pasa(200); CK(!s->b_on, "y se acaba"); (void)pulsa(A_SONID, 1);
    /* un efecto largo encima: se queda el; y uno corto, con ella */
    dt_pon("sonido/tema.txt", "vuelve", 0); CK(pulsa(A_SONID, 0), "tocar"); (void)espera_monta(); pasa(100); int ini = s->reg[0][0x12] | s->reg[0][0x13] << 8; CK(s->b_on, "la musica"); { uint8_t o = 0x20; son_mete(&o, 1); } pasa(6); CK(s->b_on && ini == (s->reg[0][0x12] | s->reg[0][0x13] << 8), "un efecto corto no la quita"); int g = -1; efe_lee(); for (int i = 0; i < g_nef; i++) if (igual(g_ef[i].n, "grito")) g = i; CK(g > 0, "el grito"); { uint8_t o = (uint8_t)(0x20 + g); son_mete(&o, 1); } pasa(14); CK(s->b_on && !s->b_bucle && ini != (s->reg[0][0x12] | s->reg[0][0x13] << 8) && s->reg[0][0x1B] == 12 * 17, "un efecto largo, si: %d %d %x %d", s->b_on, s->b_bucle, s->reg[0][0x12] | s->reg[0][0x13] << 8, s->reg[0][0x1B]); oye(30); t = cerca(g_oi, g_noi, 1000); CK(t > 0.8, "suena el grito: %.3f", t); pasa(100); CK(s->b_on && s->b_bucle && ini == (s->reg[0][0x12] | s->reg[0][0x13] << 8), "y al acabar vuelve la musica"); (void)pulsa(A_SONID, 1); pasa(20); { uint8_t o = (uint8_t)(0x20 + g); son_mete(&o, 1); } pasa(14); CK(s->b_on && !s->b_bucle, "sin musica"); pasa(120); CK(!s->b_on, "no vuelve nada"); (void)pulsa(A_SONID, 0); (void)espera_monta(); pasa(60); { uint8_t o = (uint8_t)(0x20 + g); son_mete(&o, 1); o = 4; son_mete(&o, 1); } pasa(20); CK(s->b_on, "parar la musica deja el efecto"); pasa(110); CK(!s->b_on, "y no la despierta"); (void)pulsa(A_SONID, 1);
    /* encima de una cancion con notas: las dos cosas */
    { char *c = strdup(TX("sonido/campo.txt")), *n = malloc(strlen(c) + 200); snprintf(n, strlen(c) + 200, "grabacion: sonido/tema.wav\nhz: 16000\nvolumen: 8\n%s", c); pon("sonido/campo.txt", n); CK(abre_nodo("sonido/campo.txt"), "el campo"); CK(can_lee("campo") && g_ca.nc >= 4, "sigue teniendo sus canales"); CK(pulsa(A_SONID, 0), "tocar"); (void)espera_monta(); pasa(100); CK(!g_nerr && s->b_on && s->reg[0][0x1B] == 8 * 17, "con su grabacion: %s", g_err_t[0]); g_rgrid.w = 0; pinta(); (void)can_lee("campo"); can_escribe(0); CK(!strncmp(TX("sonido/campo.txt"), "grabacion: ", 11) || strstr(TX("sonido/campo.txt"), "\ngrabacion: sonido/tema.wav\nhz: 16000\nvolumen: 8\n"), "al escribirla no se pierde: %.120s", TX("sonido/campo.txt")); (void)pulsa(A_SONID, 1); pon("sonido/campo.txt", c); free(c); free(n); }
    /* en el juego de verdad: suena al empezar la partida y para con calla */
    (void)pulsa(A_JUGAR, 0); (void)espera_monta(); int va = 0; for (int i = 0; i < 900 && !va; i++) { pasa(1); va = N->son.b_on && N->son.b_bucle; if (i % 60 == 30) t_boton = NG_START; else if (i % 60 == 40) t_boton = 0; } CK(va, "en el juego suena"); t_boton = 0; pasa(20);
}
static void los_fallos(void)
{
    static const struct { const char *t, *e; } M[] = { { "grabacion: sonido/nada.wav\n", "no lo encuentro" }, { "grabacion: sonido/tema.wav\nhz: 90000\n", "hz va de 4000 a 44100" }, { "grabacion: sonido/tema.wav\nvolumen: 40\n", "volumen va de 0 a 15" }, { "titulo: nada\n", "patr" }, { "grabacion: sonido/tema.txt\n", "WAV" } };
    char *b = strdup(TX("sonido/tema.txt")); for (int i = 0; i < 5; i++) { pon("sonido/tema.txt", M[i].t); (void)monta_(); int v = 0; for (int k = 0; k < g_nerr; k++) v |= strstr(g_err_t[k], M[i].e) && strstr(g_err_t[k], "tema.txt"); CK(v, "%d: %d %s", i, g_nerr, g_err_t[0]); } pon("sonido/tema.txt", b); free(b); CK(monta_(), "y otra vez bien");
    b = strdup(TX("sonido/efectos.txt")); char *n = malloc(strlen(b) + 100); snprintf(n, strlen(b) + 100, "%sotro: grabacion sonido/grito.wav hz 3 vol 99 pum\n", b); pon("sonido/efectos.txt", n); (void)monta_(); CK(g_nerr >= 1, "un efecto mal: %d", g_nerr); pon("sonido/efectos.txt", b); free(n); free(b);
}
static void el_estudio(void)
{
    wav_en("/usuario/Musica/Mi tema de guerra.wav", 48000, 2, 16, 660, 4000, 22000); (void)vfs_write("/usuario/Musica/roto.wav", "esto no es", 10);
    CK(abre_nodo("sonido/campo.txt"), "una cancion"); foto("270_cancion"); int k0 = g_lca.k; CK(pulsa(A_SONID, 5) && selector_activo(&g_selc), "de un WAV"); selector_prueba_pon(&g_selc, "/usuario/Musica/Mi tema de guerra.wav"); (void)neo_est_key(13); CK(g_lca.k == k0 + 1 && igual(g_sel.n, "mi_tema_de_guerra"), "otra cancion: %s", g_sel.n);
    CK(strstr(TX(g_sel.ruta), "titulo: Mi tema de guerra\ngrabacion: sonido/mi_tema_de_guerra.wav\nhz: 22050\nvolumen: 15\n") != 0, "%s", TX(g_sel.ruta)); char b[300]; completa(b, sizeof b, "sonido/mi_tema_de_guerra.wav"); CK(vfs_size(b) == 44 + 48000 * 4 * 2, "copiado con un canal: %d", vfs_size(b)); pinta(); foto("271_grabada");
    { char t[200]; t[0] = 0; gra_ocupa(t, sizeof t, 22050); CK(strstr(t, "4 segundos") && strstr(t, "43 KB"), "%s", t); int l = 0; for (int i = 0; i < GRA_COL; i++) l += g_gfo.p[i] > 100; CK(l > 900 && !g_gfo.mal, "su forma: %d", l); }
    CK(pulsa(A_SONID, 0), "tocar"); (void)espera_monta(); pasa(100); CK(S_()->b_on && !g_nerr, "suena"); oye(40); CK(cerca(g_oi, g_noi, 660) > 0.9, "su tono"); foto("272_tocando");
    /* sus campos */
    int c = campo_de("hz"); CK(c >= 0, "la calidad"); { int i = zona_de(A_MENU, c); CK(i >= 0 && pulsa(A_MENU, c), "su menu"); int q = -1; for (int j = 0; j < g_pop.n; j++) if (empieza(g_pop.it[j], "8000")) q = j; foto("273_calidad"); CK(q >= 0 && pulsa(A_POP, q), "8000"); CK(strstr(TX(g_sel.ruta), "\nhz: 8000\n") != 0, "%s", TX(g_sel.ruta)); }
    c = campo_de("vuelve"); CK(c >= 0 && pulsa(A_SINO, c * 2 + 1) && strstr(TX(g_sel.ruta), "vuelve: no"), "una vez: %s", TX(g_sel.ruta)); CK(barra_de("volumen") >= 0, "el volumen"); (void)espera_monta(); pasa(60); CK(!g_nerr, "%s", g_err_t[0]);
    CK(pulsa(A_SONID, 6), "otro WAV"); selector_prueba_pon(&g_selc, "/usuario/Musica/roto.wav"); (void)neo_est_key(13); CK(g_msg_mal && strstr(g_msg, "no es un WAV"), "uno roto se dice"); g_dlg.si = 0; CK(vfs_size(b) == 44 + 48000 * 4 * 2, "y no se pierde el que habia"); wav_en("/usuario/Musica/otro.wav", 22050, 1, 8, 300, 500, 20000); (void)pulsa(A_SONID, 6); selector_prueba_pon(&g_selc, "/usuario/Musica/otro.wav"); (void)neo_est_key(13); CK(vfs_size(b) == 44 + 11025 * 2 && !g_gfo.mal, "cambiado: %d", vfs_size(b)); pinta(); CK(g_gfo.w.hz == 22050, "y su forma tambien"); (void)pulsa(A_SONID, 1);
    /* un efecto largo */
    CK(abre_nodo("sonido/efectos.txt"), "los efectos"); int n = g_nef; CK(pulsa(A_EOP, 0) && g_nef == n + 1, "uno nuevo"); CK(pulsa(A_ECLASE, 3) && selector_activo(&g_selc), "pide el WAV"); selector_prueba_pon(&g_selc, "/usuario/Musica/otro.wav"); (void)neo_est_key(13); char q[60]; snprintf(q, sizeof q, "%s: grabacion sonido/%s_larga.wav hz 16000 vol ", g_ef[g_esel].n, g_ef[g_esel].n); CK(g_ef[g_esel].cl == 3 && strstr(TX("sonido/efectos.txt"), q), "escrito: %s", q); (void)espera_monta(); pasa(100); (void)pulsa(A_ETOCA, g_esel); (void)espera_monta(); pasa(8); CK(!g_nerr && S_()->b_on, "suena: %s", g_err_t[0]); foto("274_efecto_largo");
    CK(pulsa(A_EINS, 0), "la calidad"); { int j = 0; while (j < g_pop.n && !empieza(g_pop.it[j], "11025")) j++; CK(j < g_pop.n && pulsa(A_POP, j) && g_ef[g_esel].hz == 11025 && strstr(TX("sonido/efectos.txt"), "hz 11025"), "11025"); } CK(pulsa(A_ECLASE, 0) && g_ef[g_esel].cl == 0 && !strstr(TX("sonido/efectos.txt"), q), "y otra vez de los de antes"); (void)espera_monta(); CK(!g_nerr, "%s", g_err_t[0]);
    for (int i = 0; i < 300 && g_ndes; i++) { t_ms += 100; ctrl(26); } CK(monta_(), "deshecho todo, se monta: %s", g_err_t[0]);
}
int main(void)
{
    prepara(); el_conversor(); CK(nuevo_proy("plataformas"), "nuevo"); la_consola(); en_el_juego(); los_fallos(); el_estudio();
    printf("%s Neo Geo, grabaciones largas (1441): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", n_ck, fallos); return fallos != 0;
}
