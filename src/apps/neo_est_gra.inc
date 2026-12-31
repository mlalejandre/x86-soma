/* SOMA_1441_NEOGEO_GRABA: grabaciones largas: una musica entera o una voz, de un WAV, por el canal ADPCM-B de la consola (incluido en neo_est.c). Una cancion la lleva en
 * "grabacion:", "hz:" y "volumen:"; un efecto es "nombre: grabacion sonido/x.wav hz 16000 vol 15". Los WAV no pasan por la lista de archivos del estudio, que son megas */
static const int HZ_[] = { 8000, 11025, 16000, 22050, 32000, 44100 };
static const char *const HZ_Q[] = { "como un tel\303\251fono", "regular", "para una voz", "para una m\303\272sica", "muy buena", "como un disco" };
struct wavi { uint32_t ini, ns, tam; int hz, ca, bi; };
static uint32_t gle(const uint8_t *p, int n) { uint32_t v = 0; for (int i = 0; i < n; i++) v |= (uint32_t)p[i] << (8 * i); return v; }
static const char *wav_mira(const char *ruta, struct wavi *w)             /* 0 si vale; si no, por que no */
{
    memset(w, 0, sizeof *w); int t = vfs_size(ruta); uint8_t b[24]; if (t < 44 || vfs_read_at(ruta, 0, b, 12) < 12 || !empieza((const char *)b, "RIFF") || b[8] != 'W' || b[9] != 'A') return "Ese archivo no es un WAV.";
    w->tam = (uint32_t)t; int f = 0; for (uint32_t i = 12; i + 8 <= w->tam && !w->ini; ) { if (vfs_read_at(ruta, i, b, 8) < 8) break; uint32_t l = gle(b + 4, 4); if (l > w->tam - i - 8) l = w->tam - i - 8; if (b[0] == 'd' && b[1] == 'a') { w->ini = i + 8; w->ns = l; } else if (b[0] == 'f' && b[1] == 'm' && l >= 16 && vfs_read_at(ruta, i + 8, b, 16) >= 16) { f = (int)gle(b, 2); w->ca = (int)gle(b + 2, 2); w->hz = (int)gle(b + 4, 4); w->bi = (int)gle(b + 14, 2); } i += 8 + l + (l & 1); }
    if ((f != 1 && f != 0xFFFE) || !w->ini || w->hz < 1000 || w->hz > 200000 || w->ca < 1 || w->ca > 8 || (w->bi != 8 && w->bi != 16)) return "Ese WAV no vale: tiene que ser de 8 o 16 bits, sin comprimir.";
    w->ns /= (uint32_t)(w->ca * w->bi / 8); return w->ns ? 0 : "Ese WAV est\303\241 vac\303\255o.";
}
static int wav_m(const struct wavi *w, const uint8_t *p) { int v = 0; for (int c = 0; c < w->ca; c++) v += w->bi == 8 ? ((int)p[c] - 128) * 256 : (int16_t)(p[c * 2] | p[c * 2 + 1] << 8); return v / w->ca; }
/* lo copia al proyecto con un solo canal y 16 bits. 1 si ha ido bien */
static int wav_copia(const char *de, const char *a, const struct wavi *w)
{
    uint32_t by = (uint32_t)(w->ca * w->bi / 8), n = w->ns; if (n > 60u << 20) { avisa_("Esa grabaci\303\263n es demasiado larga.", "", 1); return 0; }
    uint8_t *o = (uint8_t *)kmalloc((size_t)n * 2 + 44), *b = (uint8_t *)kmalloc(65536); if (!o || !b) { if (o) kfree(o); if (b) kfree(b); avisa_("No hay memoria para una grabaci\303\263n tan larga.", "", 1); return 0; }
    static const uint8_t C[44] = { 'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 16, 0, 'd', 'a', 't', 'a' }; memcpy(o, C, 44); uint32_t V[4][2] = { { 4, 36 + n * 2 }, { 24, (uint32_t)w->hz }, { 28, (uint32_t)w->hz * 2 }, { 40, n * 2 } }; for (int k = 0; k < 4; k++) for (int j = 0; j < 4; j++) o[V[k][0] + (uint32_t)j] = (uint8_t)(V[k][1] >> (8 * j));
    uint32_t k = 0, por = 65536 / by; int ok = 1; while (k < n && ok) { uint32_t c = n - k < por ? n - k : por; if (vfs_read_at(de, w->ini + (uint64_t)k * by, b, c * by) < (int)(c * by)) { ok = 0; break; } for (uint32_t i = 0; i < c; i++) { int v = wav_m(w, b + i * by); o[44 + (k + i) * 2] = (uint8_t)v; o[45 + (k + i) * 2] = (uint8_t)(v >> 8); } k += c; }
    char r[320]; completa(r, sizeof r, a); if (ok && vfs_write(r, (const char *)o, 44 + n * 2) < 0) { carpetas_de(a); ok = vfs_write(r, (const char *)o, 44 + n * 2) >= 0; } kfree(o); kfree(b); if (!ok) avisa_("No se ha podido copiar al proyecto: ", a, 1); else { fi_olvida(a); g_cambio = ahora(); g_ver++; } return ok;
}
static int g_gra_que;                                                     /* a que va el WAV que se trae: 0 una cancion nueva, 1 la que se ve, 2 el efecto elegido */
static void gra_pide(int que) { g_gra_que = que; selector_abre(&g_selc, SEL_ABRIR, que == 2 ? "Traer una grabaci\303\263n" : "Traer una m\303\272sica", 0, 0, "wav"); g_selq = SQ_GRABA; }
static void gra_trae(const char *ruta)
{
    struct wavi w; const char *e = wav_mira(ruta, &w); if (e) { avisa_(e, "", 1); return; }
    const char *z = ruta; for (const char *p = ruta; *p; p++) if (*p == '/') z = p + 1; char no[96], nom[40], r[96] = "sonido/", t[300]; cpy(no, z, sizeof no); for (uint32_t i = sl(no); i; i--) if (no[i - 1] == '.') { no[i - 1] = 0; break; } if (!limpio(no, nom, sizeof nom)) cpy(nom, "grabacion", sizeof nom);
    if (g_gra_que == 1) cpy(nom, g_sel.n, sizeof nom); else if (g_gra_que == 2) { if (g_esel >= g_nef) return; cpy(nom, g_ef[g_esel].n, sizeof nom); }
    else { int k = g_lca.k; anade(N_CANCION, nom, 0); if (g_lca.k == k) return; cpy(nom, g_lca.n[g_lca.k - 1], sizeof nom); }
    /* que no pise la voz de otro */
    cat(r, nom, sizeof r); cat(r, g_gra_que == 2 ? "_larga.wav" : ".wav", sizeof r); if (g_gra_que != 2) { ins_lee(); for (int i = 0; i < g_nin; i++) if (g_in[i].cl == 2 && igual(g_in[i].wav, r)) { cpy(r, "sonido/", sizeof r); cat(r, nom, sizeof r); cat(r, "_musica.wav", sizeof r); break; } }
    if (!wav_copia(ruta, r, &w)) return;
    if (g_gra_que == 2) { struct efe q = g_ef[g_esel]; q.cl = 3; q.ins = -1; q.nn = 0; q.desl = q.canal = 0; cpy(q.wav, r, sizeof q.wav); if (q.hz < 4000) q.hz = 16000; efe_pon(g_esel, &q); efecto_toca(g_esel); avisa("Tra\303\255da."); return; }
    char c[96]; ruta_de(c, sizeof c, "sonido", nom); if (g_gra_que == 1) { dt_pon(c, "grabacion", r); avisa("Tra\303\255da."); return; }
    for (char *p = no; *p; p++) if ((uint8_t)*p < 32) *p = ' ';
    t[0] = 0; cat(t, "titulo: ", sizeof t); cat(t, no, sizeof t); cat(t, "\ngrabacion: ", sizeof t); cat(t, r, sizeof t); cat(t, "\nhz: 22050\nvolumen: 15\n", sizeof t); texto_pon(c, t, sl(t), 0); avisa("Tra\303\255da. Pulsa Tocar para o\303\255rla como sale de la consola.");
}
static int gra_de(const char *cancion, char *o, uint32_t cap) { char r[96]; ruta_de(r, sizeof r, "sonido", cancion); return dt(r, "grabacion", o, cap) && o[0] && !igual(o, "no"); }
/* ---- la forma, mirada por encima: de cada columna, unos cuantos trozos */
#define GRA_COL 1000
static struct { char r[96]; uint32_t tam; struct wavi w; const char *mal; uint8_t p[GRA_COL]; } g_gfo;
static void gra_mira(const char *ruta)
{
    char r[320]; completa(r, sizeof r, ruta); uint32_t t = (uint32_t)vfs_size(r); if (igual(g_gfo.r, ruta) && g_gfo.tam == t) return;
    cpy(g_gfo.r, ruta, sizeof g_gfo.r); g_gfo.tam = t; memset(g_gfo.p, 0, sizeof g_gfo.p); g_gfo.mal = wav_mira(r, &g_gfo.w); if (g_gfo.mal) return;
    static uint8_t b[1024]; struct wavi *w = &g_gfo.w; uint32_t by = (uint32_t)(w->ca * w->bi / 8), c = 512 / by; for (int i = 0; i < GRA_COL; i++) { int mx = 0; for (int k = 0; k < 2; k++) { uint32_t s = (uint32_t)(((uint64_t)i * 2 + (uint32_t)k) * w->ns / (GRA_COL * 2)); int n = vfs_read_at(r, w->ini + (uint64_t)s * by, b, c * by); for (int j = 0; j + (int)by <= n; j += (int)by) { int v = wav_m(w, b + j); if (v < 0) v = -v; if (v > mx) mx = v; } } g_gfo.p[i] = (uint8_t)(mx >> 7 > 255 ? 255 : mx >> 7); }
}
static void gra_ocupa(char *o, uint32_t cap, int hz)                      /* "1:32, y ocupa 0,96 MB de los 16 que caben" */
{
    if (g_gfo.mal || !g_gfo.w.hz) return;
    uint32_t s = g_gfo.w.ns / (uint32_t)g_gfo.w.hz, kb = (uint32_t)((uint64_t)g_gfo.w.ns * (uint32_t)hz / (uint32_t)g_gfo.w.hz / 2048); if (s < 60) { pon_cent(o, cap, (int)((uint64_t)g_gfo.w.ns * 10 / (uint32_t)g_gfo.w.hz) * 10); cat(o, " segundos", cap); } else { num(o, cap, s / 60); cat(o, s % 60 < 10 ? ":0" : ":", cap); num(o, cap, s % 60); cat(o, " minutos", cap); }
    cat(o, ". En el cartucho ocupa ", cap); if (kb < 1024) { num(o, cap, kb); cat(o, " KB", cap); } else { pon_cent(o, cap, (int)((uint64_t)kb * 100 / 1024)); cat(o, " MB", cap); } cat(o, " de los 16 MB que hay para todas las voces y grabaciones.", cap);
}
static void pinta_forma(int x, int y, int w, int h, const char *ruta, int hz)
{
    rr(x, y, w, h, 8, 0x000B101Au); gra_mira(ruta); if (g_gfo.mal) { txcen(x, y, w, h, g_gfo.mal, 13, K_ERR, 0); return; }
    for (int i = 0; i < w - 12; i++) { int a = i * GRA_COL / (w - 12), b = (i + 1) * GRA_COL / (w - 12), m = 0; for (int k = a; k < b || k == a; k++) if (g_gfo.p[k] > m) m = g_gfo.p[k]; int q = m * (h - 16) / 512; rect(x + 6 + i, y + h / 2 - q, 1, q * 2 + 1, CLASES_K[3]); }
    char t[60]; t[0] = 0; num(t, sizeof t, g_gfo.w.hz); cat(t, " Hz", sizeof t); if (hz < g_gfo.w.hz) { cat(t, "; en la consola, ", sizeof t); num(t, sizeof t, hz); } tx(x + 10, y + 4, 18, t, 11, K_DIM, 0);
}
static void pinta_graba(int x, int y, int w, int h, const char *ruta)     /* una cancion que es solo una grabacion */
{
    int xx = x, su = g_toca && igual(g_can_n, g_sel.n); xx += boton(xx, y, 0, 32, su ? I_CIERRA : I_PLAY, su ? "Parar" : "Tocar", su ? 1 : 2, A_SONID, su ? 1 : 0, su ? "Parar" : "O\303\255rla como sale de la consola") + 10; xx += boton(xx, y, 0, 32, I_MAS, "Otro WAV", 0, A_SONID, 6, "Cambiar la grabaci\303\263n por otra") + 6;
    char v[20]; int hz = 22050; const char *q = v; char r[96]; cpy(r, g_sel.ruta, sizeof r); if (dt(r, "hz", v, sizeof v)) (void)entero(&q, &hz); int fh = h - 130; if (fh > 260) fh = 260; if (fh < 60) return;
    pinta_forma(x, y + 44, w, fh, ruta, hz); char t[200]; t[0] = 0; gra_ocupa(t, sizeof t, hz);
    (void)parrafo(x, y + 54 + fh, w, 20, t, 13, K_TXT, 2); (void)parrafo(x, y + 78 + fh, w, 18, "Es una grabaci\303\263n entera: suena como en el WAV, pero ocupa mucho m\303\241s que una canci\303\263n con notas. Solo puede sonar una a la vez, y encima caben todos los efectos.", 12, K_DIM, 3);
}
static void pop_hz(void) { for (int i = 0; i < 6; i++) { char t[48]; t[0] = 0; num(t, sizeof t, HZ_[i]); cat(t, "|", sizeof t); cat(t, HZ_Q[i], sizeof t); pop_mas(t); } }
