/* SOMA_629_MONTAJE_IA: el montaje automatico (ver montaje_ia_core.h). Puro: sin memoria propia ni dependencias del nucleo. */
#include "montaje_ia_core.h"

static void zero(void *p, uint32_t n) { uint8_t *b = (uint8_t *)p; while (n--) *b++ = 0; }
static void cpy(char *d, uint32_t cap, const char *s) { uint32_t i = 0; if (!cap) return; for (; s && s[i] && i + 1 < cap; ++i) d[i] = s[i]; d[i] = 0; }
static uint32_t mn(uint32_t a, uint32_t b) { return a < b ? a : b; }

/* ================================================================== entender la peticion */
/* minusculas y sin tildes (UTF-8 de las vocales con tilde, la dieresis y la enye) */
static void normaliza(const char *s, char *o, uint32_t cap)
{
    uint32_t k = 0;
    for (const unsigned char *p = (const unsigned char *)s; *p && k + 1 < cap; ++p) {
        unsigned char c = *p;
        if (c == 0xC3 && p[1]) {
            unsigned char d = *++p; char r = 0;
            switch (d) { case 0xA1: case 0x81: r = 'a'; break; case 0xA9: case 0x89: r = 'e'; break; case 0xAD: case 0x8D: r = 'i'; break;
                         case 0xB3: case 0x93: r = 'o'; break; case 0xBA: case 0x9A: case 0xBC: case 0x9C: r = 'u'; break; case 0xB1: case 0x91: r = 'n'; break; default: r = ' '; }
            o[k++] = r; continue;
        }
        if (c == 0xC2 && p[1]) { ++p; o[k++] = ' '; continue; }       /* signos de apertura y otros */
        if (c >= 'A' && c <= 'Z') c = (unsigned char)(c + 32);
        o[k++] = (char)c;
    }
    o[k] = 0;
}
static int letra(char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); }
/* la palabra (o frase) w esta en t con limites de palabra; devuelve donde acaba o 0 */
static const char *esta(const char *t, const char *w)
{
    for (const char *s = t; *s; ++s) {
        if (s != t && letra(s[-1])) continue;
        const char *a = s, *b = w; while (*b && *a == *b) { ++a; ++b; }
        if (!*b && !letra(*a)) return a;
    }
    return 0;
}
static int alguna(const char *t, const char *const *ws) { for (; *ws; ++ws) if (esta(t, *ws)) return 1; return 0; }
static const char *const NUMS[][2] = { { "un", "1" }, { "uno", "1" }, { "una", "1" }, { "dos", "2" }, { "tres", "3" }, { "cuatro", "4" }, { "cinco", "5" },
    { "seis", "6" }, { "siete", "7" }, { "ocho", "8" }, { "nueve", "9" }, { "diez", "10" }, { "quince", "15" }, { "veinte", "20" }, { "treinta", "30" },
    { "cuarenta", "40" }, { "cuarenta y cinco", "45" }, { "cincuenta", "50" }, { "noventa", "90" } };
/* el numero justo antes de la posicion u (digitos o en letra); -1 si no hay */
static int32_t numero_antes(const char *t, const char *u)
{
    const char *e = u; while (e > t && e[-1] == ' ') --e;
    const char *b = e; while (b > t && letra(b[-1])) --b;
    if (b == e) return -1;
    if (*b >= '0' && *b <= '9') { int32_t v = 0; for (const char *q = b; q < e; ++q) { if (*q < '0' || *q > '9') return -1; v = v * 10 + (*q - '0'); if (v > 100000) return -1; } return v; }
    uint32_t n = (uint32_t)(e - b);
    for (unsigned i = 0; i < sizeof NUMS / sizeof *NUMS; ++i) { const char *w = NUMS[i][0]; uint32_t k = 0; while (w[k]) ++k; if (k == n) { uint32_t j = 0; while (j < n && b[j] == w[j]) ++j; if (j == n) { int32_t v = 0; for (const char *q = NUMS[i][1]; *q; ++q) v = v * 10 + (*q - '0'); return v; } } }
    return -1;
}
static const char *const MESES[12] = { "enero", "febrero", "marzo", "abril", "mayo", "junio", "julio", "agosto", "septiembre", "octubre", "noviembre", "diciembre" };
/* texto tras la marca: entre comillas, o hasta una coma, un punto o " y " */
static void texto_tras(const char *orig_norm, const char *desde, char *o, uint32_t cap, int conserva_original, const char *orig)
{
    while (*desde == ' ' || *desde == ':') ++desde;
    const char *a = desde, *f;
    if (*a == '"' || *a == '\'') { char q = *a++; f = a; while (*f && *f != q) ++f; }
    else {
        static const char *const FIN[] = { " y ", " en ", " con ", " para ", " sin ", " de medio", " de un ", " de una ", " de dos ", " de tres ", " estilo", " vertical", " cuadrado", 0 };
        f = a;
        while (*f && *f != ',' && *f != '.' && *f != ';') {
            int corta = 0;
            if (f > a + 1) for (int k = 0; FIN[k]; ++k) { const char *x = f, *y = FIN[k]; while (*y && *x == *y) { ++x; ++y; } if (!*y) { corta = 1; break; } }
            if (!corta && f > a + 1 && f[0] == ' ' && f[1] == 'd' && f[2] == 'e' && f[3] == ' ' && f[4] >= '0' && f[4] <= '9') corta = 1;   /* " de 30 segundos" */
            if (corta) break;
            ++f;
        }
    }
    while (f > a && f[-1] == ' ') --f;
    uint32_t n = (uint32_t)(f - a); if (n + 1 > cap) n = cap - 1;
    if (conserva_original && orig) {
        /* el titulo se copia del original (con mayusculas y tildes): se cuenta en letras del normalizado */
        uint32_t ini = (uint32_t)(a - orig_norm), quiere = n, k = 0, i = 0, pos = 0;
        const unsigned char *s = (const unsigned char *)orig;
        while (s[i] && pos < ini) { if (s[i] == 0xC3 || s[i] == 0xC2) i++; i++; pos++; }
        while (s[i] && quiere && k + 3 < cap) { if ((s[i] == 0xC3 || s[i] == 0xC2) && s[i + 1]) { o[k++] = (char)s[i++]; } o[k++] = (char)s[i++]; quiere--; }
        o[k] = 0;
    } else { for (uint32_t i = 0; i < n; ++i) o[i] = a[i]; o[n] = 0; }
}
const char *mj_ia_nombre_estilo(int e)
{
    static const char *const N[MJ_IA_N] = { "autom\xc3\xa1tico", "din\xc3\xa1mico", "tranquilo", "de cine", "antiguo", "en blanco y negro", "alegre" };
    return e >= 0 && e < MJ_IA_N ? N[e] : N[0];
}
int mj_ia_entiende(const char *frase, struct mj_ia_pide *p)
{
    static char t[600];
    zero(p, sizeof *p); p->musica = -1;
    if (!frase) return 0;
    normaliza(frase, t, sizeof t);
    /* ---- es una peticion de montaje? */
    static const char *const OBJ[] = { "montaje", "montajes", "recopilatorio", "compilacion", "video resumen", "resumen en video", "videoresumen",
        "un video con", "un video de", "una pelicula con", "un clip con", "un short", "un reel", "un tiktok", 0 };
    static const char *const VERBO[] = { "haz", "hazme", "haga", "crea", "creame", "monta", "montame", "prepara", "preparame", "genera", "generame",
        "junta", "juntame", "une", "edita", "editame", "quiero", "necesito", "puedes hacer", "me haces", "podrias hacer", 0 };
    static const char *const MATERIAL[] = { "videos", "fotos", "clips", "grabaciones", "vacaciones", "imagenes", "mis video", 0 };
    static const char *const NO[] = { "que es un montaje", "como se hace", "como hago", "explica", "explicame", "tutorial", "curso de", "busca en internet",
        "youtube", "reproduce", "ponme el video", "ver el video", "montaje de muebles", "montaje de un mueble", "montar un mueble", "montaje electrico", 0 };
    int base = !alguna(t, NO) && alguna(t, VERBO) && (alguna(t, OBJ) || (esta(t, "monta") || esta(t, "montame") || esta(t, "junta") || esta(t, "edita")));
    int material = alguna(t, MATERIAL), montaje = esta(t, "montaje") || esta(t, "montajes") || esta(t, "recopilatorio") || esta(t, "compilacion");
    int es = 0;
    /* ---- cuando */
    if (esta(t, "anteayer") || esta(t, "antes de ayer")) { p->cuando = MJ_IA_DIAS; p->dias = 2; }
    else if (esta(t, "ayer")) p->cuando = MJ_IA_AYER;
    else if (esta(t, "hoy") || esta(t, "de esta manana") || esta(t, "de esta tarde")) p->cuando = MJ_IA_HOY;
    else if (esta(t, "esta semana") || esta(t, "ultima semana") || esta(t, "ultimos siete dias") || esta(t, "ultimos 7 dias") || esta(t, "semana pasada")) p->cuando = MJ_IA_SEMANA;
    else if (esta(t, "este mes") || esta(t, "ultimo mes") || esta(t, "mes pasado") || esta(t, "ultimos treinta dias") || esta(t, "ultimos 30 dias")) p->cuando = MJ_IA_MES;
    for (int m = 0; m < 12; ++m) {
        const char *e = esta(t, MESES[m]); if (!e) continue;
        const char *de = e - 1; while (de > t && *de != ' ') --de;         /* "5 de diciembre": "de" antes del mes y el numero antes */
        const char *pm = e; while (pm > t && letra(pm[-1])) --pm;
        const char *q = pm; while (q > t && q[-1] == ' ') --q;
        if (q - t >= 2 && q[-2] == 'd' && q[-1] == 'e') {
            int32_t d = numero_antes(t, q - 2);
            if (d >= 1 && d <= 31) { p->cuando = MJ_IA_FECHA; p->dia = (uint8_t)d; p->mes = (uint8_t)(m + 1);
                const char *y = e; while (*y == ' ') ++y; if (y[0] == 'd' && y[1] == 'e' && y[2] == ' ') { int32_t a = 0; const char *z = y + 3; while (*z >= '0' && *z <= '9') a = a * 10 + (*z++ - '0'); if (a >= 2000 && a < 2200) p->anio = (uint16_t)a; } }
        }
        (void)de;
    }
    /* que sea un montaje: el verbo y lo que se pide, y o bien "montaje" o bien el material o la fecha ("un video con las fotos de ayer") */
    es = base && (montaje || material || p->cuando != MJ_IA_TODO);
    if (!es && montaje && esta(t, "automatico") && !alguna(t, NO)) es = 1;
    /* ---- cuanto */
    for (const char *u = t; *u; ++u) {
        const char *f;
        if (u != t && letra(u[-1])) continue;
        if ((f = esta(u, "minuto")) == u + 6 || (f = esta(u, "minutos")) == u + 7) {
            int32_t v = numero_antes(t, u); uint32_t ms = v > 0 ? (uint32_t)v * 60000u : 60000u;
            if (esta(f, "y medio") == f + 8 || esta(f, " y medio") == f + 8) ms += 30000u;
            if (u >= t + 6 && esta(u - 6, "medio") == u - 1) ms = 30000u;
            p->dur_ms = ms;
        } else if ((f = esta(u, "segundos")) == u + 8 || (f = esta(u, "seg")) == u + 3 || (f = esta(u, "s")) == u + 1) {
            int32_t v = numero_antes(t, u); if (v > 0 && v <= 3600) p->dur_ms = (uint32_t)v * 1000u;
        }
    }
    if (!p->dur_ms && (esta(t, "corto") || esta(t, "cortito") || esta(t, "breve"))) p->dur_ms = 30000u;
    if (!p->dur_ms && esta(t, "largo")) p->dur_ms = 180000u;
    if (p->dur_ms && p->dur_ms < 5000u) p->dur_ms = 5000u;
    if (p->dur_ms > 1800000u) p->dur_ms = 1800000u;
    /* ---- estilo */
    static const char *const DIN[] = { "dinamico", "energico", "rapido", "con ritmo", "ritmico", "movido", "trepidante", "frenetico", "potente", "accion", 0 };
    static const char *const TRA[] = { "tranquilo", "relajado", "lento", "suave", "emotivo", "emocionante", "romantico", "sereno", "calmado", 0 };
    static const char *const CIN[] = { "de cine", "cine", "cinematografico", "cinematografica", "peliculero", "como una pelicula", "epico", 0 };
    static const char *const ANT[] = { "antiguo", "retro", "vintage", "nostalgico", "de los 80", "de los ochenta", "viejo", 0 };
    static const char *const VIV[] = { "alegre", "colorido", "vivo", "veraniego", "festivo", "divertido", 0 };
    if (esta(t, "blanco y negro") || esta(t, "b n") || esta(t, "b/n") || esta(t, "byn")) p->estilo = MJ_IA_BN;
    else if (alguna(t, CIN)) p->estilo = MJ_IA_CINE;
    else if (alguna(t, ANT)) p->estilo = MJ_IA_ANTIGUO;
    else if (alguna(t, DIN)) p->estilo = MJ_IA_DINAMICO;
    else if (alguna(t, TRA)) p->estilo = MJ_IA_TRANQUILO;
    else if (alguna(t, VIV)) p->estilo = MJ_IA_VIVO;
    /* ---- formato */
    static const char *const VER[] = { "vertical", "tiktok", "short", "shorts", "reel", "reels", "historia", "historias", "stories", "para el movil", 0 };
    if (alguna(t, VER)) p->formato = 1;
    else if (esta(t, "cuadrado") || esta(t, "instagram")) p->formato = 2;
    /* ---- musica */
    if (esta(t, "sin musica") || esta(t, "sin cancion") || esta(t, "solo el sonido") || esta(t, "con su sonido") || esta(t, "sin banda sonora")) p->musica = 0;
    else {
        const char *c = esta(t, "con la cancion"); if (!c) c = esta(t, "con el tema"); if (!c) c = esta(t, "con la musica de"); if (!c) c = esta(t, "cancion");
        if (c) { texto_tras(t, c, p->cancion, sizeof p->cancion, 0, 0); p->musica = 1; }
        else if (esta(t, "con musica") || esta(t, "musica de fondo") || esta(t, "con una cancion") || esta(t, "banda sonora")) p->musica = 1;
    }
    /* ---- que material */
    if (esta(t, "solo videos") || esta(t, "solo los videos") || esta(t, "sin fotos") || esta(t, "solo con los videos")) p->solo = 1;
    else if (esta(t, "solo fotos") || esta(t, "solo las fotos") || esta(t, "con las fotos de") || esta(t, "con mis fotos") || esta(t, "presentacion de fotos") || esta(t, "sin videos")) p->solo = 2;
    /* ---- exportar */
    static const char *const EXP[] = { "exporta", "exportalo", "exportala", "exportar", "guardalo como video", "guardalo en videos", "en mp4", "el mp4", "y guardalo", "listo para subir", "para subir", 0 };
    if (alguna(t, EXP)) p->exporta = 1;
    /* ---- titulo */
    const char *ti = esta(t, "titulado"); if (!ti) ti = esta(t, "con el titulo"); if (!ti) ti = esta(t, "titulo"); if (!ti) ti = esta(t, "que se llame"); if (!ti) ti = esta(t, "llamado");
    if (ti) texto_tras(t, ti, p->titulo, sizeof p->titulo, 1, frase);
    return es;
}

/* ================================================================== analisis de un fotograma */
void mj_ia_puntua(const uint32_t *px, const uint32_t *prev, uint32_t w, uint32_t h, struct mj_ia_nota *n)
{
    zero(n, sizeof *n);
    if (!px || w < 4 || h < 4) return;
    uint64_t s = 0, s2 = 0, gr = 0, dm = 0; uint32_t k = 0;
    for (uint32_t y = 0; y + 1 < h; y += 2) for (uint32_t x = 0; x + 1 < w; x += 2) {
        uint32_t v = px[y * w + x], r = (v >> 16) & 255u, g = (v >> 8) & 255u, b = v & 255u, Y = (77 * r + 150 * g + 29 * b) >> 8;
        uint32_t v1 = px[y * w + x + 1], Y1 = (77 * ((v1 >> 16) & 255u) + 150 * ((v1 >> 8) & 255u) + 29 * (v1 & 255u)) >> 8;
        uint32_t v2 = px[(y + 1) * w + x], Y2 = (77 * ((v2 >> 16) & 255u) + 150 * ((v2 >> 8) & 255u) + 29 * (v2 & 255u)) >> 8;
        s += Y; s2 += (uint64_t)Y * Y; gr += (Y > Y1 ? Y - Y1 : Y1 - Y) + (Y > Y2 ? Y - Y2 : Y2 - Y);
        if (prev) { uint32_t q = prev[y * w + x], Yp = (77 * ((q >> 16) & 255u) + 150 * ((q >> 8) & 255u) + 29 * (q & 255u)) >> 8; dm += Y > Yp ? Y - Yp : Yp - Y; }
        k++;
    }
    uint32_t media = (uint32_t)(s / k), var = (uint32_t)(s2 / k - (uint64_t)media * media), desv = 0;
    while ((desv + 1) * (desv + 1) <= var) desv++;
    uint32_t nit = (uint32_t)(gr * 10u / k), mov = prev ? (uint32_t)(dm * 10u / k) : 80u;        /* en decimas de nivel */
    n->expo = media >= 60 && media <= 190 ? 1000u : media < 60 ? (media <= 15 ? 0 : (media - 15) * 1000u / 45u) : (media >= 245 ? 0 : (245 - media) * 1000u / 55u);
    n->contraste = mn(1000u, desv * 1000u / 55u);
    n->nitidez = mn(1000u, nit * 1000u / 220u);
    n->mov = mov < 30 ? 600u + mov * 13u : mov <= 200 ? 1000u : (mov >= 533 ? 0u : 1000u - (mov - 200) * 3u);
    n->total = (n->expo * 35u + n->contraste * 20u + n->nitidez * 30u + n->mov * 15u) / 100u;
    if (n->expo < 200) n->total = n->total * n->expo / 200u;      /* un fotograma casi negro o quemado no vale, por bien que salga lo demas */
}

/* ================================================================== el pulso de la musica */
uint32_t mj_ia_ritmo(const uint8_t *env, uint32_t n, uint32_t *fase_ms)
{
    if (fase_ms) *fase_ms = 0;
    if (!env || n < 400) return 0;
    /* comienzos: lo que sube la envolvente (media de 3 para quitar el rizado) */
    static int32_t on[8192]; uint32_t m = n > 8192 ? 8192 : n;
    on[0] = 0;
    for (uint32_t i = 1; i < m; ++i) {
        int32_t a = (int32_t)env[i] + (i + 1 < m ? env[i + 1] : env[i]) + env[i - 1], b = (int32_t)env[i - 1] + (i >= 2 ? env[i - 2] : env[i - 1]) + (i >= 3 ? env[i - 3] : env[0]);
        on[i] = a > b ? a - b : 0;
    }
    /* autocorrelacion entre 60 y 180 ppm (93,75 picos por segundo: de 94 a 31 picos), con preferencia suave por los 120 ppm */
    int64_t mejor = 0; uint32_t lag = 0;
    for (uint32_t L = 31; L <= 94; ++L) {
        int64_t s = 0; for (uint32_t i = L; i < m; ++i) s += (int64_t)on[i] * on[i - L];
        int64_t d = (int64_t)L - 47; if (d < 0) d = -d;
        s = s * (128 - (d > 40 ? 40 : d)) / 128;
        if (s > mejor) { mejor = s; lag = L; }
    }
    if (!lag || mejor <= 0) return 0;
    /* afinar: periodo con decimas de pico (16 pasos entre lag-1 y lag+1) y fase, con un peine sobre toda la cancion (un periodo
     * entero se desviaria al acumular decenas de golpes) */
    int64_t mf = -1; uint32_t fase16 = 0, per16 = lag * 16u;
    for (uint32_t P = lag * 16u - 16u; P <= lag * 16u + 16u; ++P) {
        for (uint32_t f = 0; f < P; f += 4) {
            int64_t s = 0; uint32_t golpes = 0;
            for (uint64_t x = f; (x >> 4) < m; x += P) { s += on[x >> 4]; golpes++; }
            if (!golpes) continue;
            s = s * 64 / golpes;
            if (s > mf) { mf = s; fase16 = f; per16 = P; }
        }
    }
    if (fase_ms) *fase_ms = (uint32_t)((uint64_t)fase16 * 512u * 1000u / (48000u * 16u));
    return (uint32_t)(60ull * 10u * 48000u * 16u / (512ull * per16));   /* ppm * 10 */
}

/* ================================================================== que trozos */
static uint32_t largo_estilo(int e) { return e == MJ_IA_DINAMICO ? 2200u : e == MJ_IA_TRANQUILO ? 5000u : e == MJ_IA_CINE ? 3800u : e == MJ_IA_ANTIGUO ? 4000u : 3000u; }
static uint32_t cuadra(uint32_t ms, uint32_t beat)                 /* a un numero entero de golpes (minimo 2) */
{
    if (!beat) return ms;
    uint32_t k = (ms + beat / 2) / beat; if (k < 2) k = 2;
    return k * beat;
}
/* la mejor ventana de l ms del video que no pise lo usado y cuya nota media pase de "umbral" (en milesimas). 1 = hallada */
static int ventana(const struct mj_ia_medio *m, uint32_t l, const uint8_t *usado, uint32_t umbral, uint32_t *ini, uint64_t *nota)
{
    uint32_t dur = m->dur_ms, paso = m->paso_ms ? m->paso_ms : 500u, ancho = (l + paso - 1) / paso; if (!ancho) ancho = 1;
    if (l > dur) return 0;
    uint32_t ini_min = dur > l + 1000u ? 500u : 0, fin_max = dur - (dur > l + 1000u ? 500u : 0);
    uint64_t mejor_v = 0; int hallado = 0;
    for (uint32_t s0 = ini_min; s0 + l <= fin_max; s0 += paso) {
        uint32_t a = s0 / paso, b = a + ancho; uint64_t v = 0; int libre = 1;
        for (uint32_t q = a; q < b; ++q) { if (q < MJ_IA_NOTAS && usado[q]) { libre = 0; break; } v += q < m->nn ? m->nota[q] : 400u; }
        if (!libre) continue;
        v = v / ancho;
        if (v < umbral) continue;
        uint64_t centro = (uint64_t)(s0 + l / 2) * 1000u / (dur ? dur : 1);      /* desempate: hacia el centro */
        uint64_t vv = v * 1000u + 30u - (centro > 500u ? centro - 500u : 500u - centro) * 30u / 500u;
        if (!hallado || vv > mejor_v) { mejor_v = vv; *ini = s0; hallado = 1; }
    }
    if (hallado && nota) *nota = mejor_v / 1000u;
    return hallado;
}
static void marca_usado(const struct mj_ia_medio *m, uint32_t ini, uint32_t l, uint8_t *usado)
{
    uint32_t paso = m->paso_ms ? m->paso_ms : 500u, a = ini / paso, b = (ini + l) / paso + 1;
    for (uint32_t q = a > 0 ? a - 1 : 0; q < b + 1 && q < MJ_IA_NOTAS; ++q) usado[q] = 1;
}
/* el listón de un video: los trozos buenos (no menos del 60 % del mejor, ni de 300) */
static uint32_t liston(const struct mj_ia_medio *m, uint32_t l)
{
    static uint8_t usado[MJ_IA_NOTAS]; for (uint32_t z = 0; z < MJ_IA_NOTAS; ++z) usado[z] = 0;
    uint32_t ini; uint64_t v = 0;
    if (!ventana(m, l, usado, 0, &ini, &v)) return 0xFFFFFFFFu;
    uint32_t u = (uint32_t)(v * 60u / 100u); return u < 300u ? (v >= 300u ? 300u : (uint32_t)v) : u;
}
/* cuantos trozos buenos caben en un video */
static uint32_t caben(const struct mj_ia_medio *m, uint32_t l, uint32_t umbral)
{
    static uint8_t usado[MJ_IA_NOTAS]; for (uint32_t z = 0; z < MJ_IA_NOTAS; ++z) usado[z] = 0;
    uint32_t k = 0, ini;
    while (k < 64 && ventana(m, l, usado, umbral, &ini, 0)) { marca_usado(m, ini, l, usado); k++; }
    return k;
}
uint32_t mj_ia_elige(const struct mj_ia_medio *m, uint32_t nm, const struct mj_ia_pide *p, uint32_t beat_ms, struct mj_ia_trozo *t, uint32_t max)
{
    if (!nm || !max) return 0;
    if (max > MJ_MAX) max = MJ_MAX;
    uint32_t L = cuadra(largo_estilo(p->estilo), beat_ms), Lf = cuadra(largo_estilo(p->estilo) * 13u / 10u, beat_ms);
    if (L < MJ_MIN_MS) L = MJ_MIN_MS;
    /* lo que hay: cuanto podria durar todo */
    uint64_t hay = 0; for (uint32_t i = 0; i < nm; ++i) hay += m[i].tipo == MJ_FOTO ? Lf : m[i].dur_ms;
    uint32_t objetivo = p->dur_ms ? p->dur_ms : (uint32_t)(hay < 60000u ? hay : 60000u);
    if (objetivo > hay) objetivo = (uint32_t)hay;
    uint32_t piezas = (objetivo + L / 2) / L; if (!piezas) piezas = 1; if (piezas > max) piezas = max;
    /* cuantos trozos de cada video: proporcional a la raiz de su duracion, al menos uno de cada (si caben), ninguno mas de los que caben */
    static uint32_t cupo[256], raiz[256], orden[256], cabe[256], umb[256]; uint32_t n2 = nm > 256 ? 256 : nm;
    uint64_t sum = 0;
    for (uint32_t i = 0; i < n2; ++i) {
        uint32_t d = m[i].tipo == MJ_FOTO ? 0 : m[i].dur_ms / 100u, r = 0; while ((r + 1) * (r + 1) <= d) r++;
        raiz[i] = m[i].tipo == MJ_FOTO ? 18u : r + 1u; sum += raiz[i]; cupo[i] = 0;
        if (m[i].tipo == MJ_FOTO) { cabe[i] = 1; umb[i] = 0; }
        else { uint32_t l = L > m[i].dur_ms ? m[i].dur_ms : L; umb[i] = liston(&m[i], l); cabe[i] = umb[i] == 0xFFFFFFFFu ? 0 : caben(&m[i], l, umb[i]); }
    }
    /* si sobra material, los mejores: nota media (videos) o la de la foto */
    for (uint32_t i = 0; i < n2; ++i) orden[i] = i;
    for (uint32_t i = 0; i < n2; ++i) for (uint32_t j = i + 1; j < n2; ++j) {
        uint32_t a = orden[i], b = orden[j], na = 0, nb = 0;
        if (m[a].tipo == MJ_FOTO) na = m[a].nota_foto; else { uint64_t s = 0; for (uint32_t k = 0; k < m[a].nn; ++k) s += m[a].nota[k]; na = m[a].nn ? (uint32_t)(s / m[a].nn) : 500u; }
        if (m[b].tipo == MJ_FOTO) nb = m[b].nota_foto; else { uint64_t s = 0; for (uint32_t k = 0; k < m[b].nn; ++k) s += m[b].nota[k]; nb = m[b].nn ? (uint32_t)(s / m[b].nn) : 500u; }
        if (nb > na) { orden[i] = b; orden[j] = a; }
    }
    uint32_t dados = 0;
    for (uint32_t i = 0; i < n2 && dados < piezas; ++i) { uint32_t k = orden[i]; if (cabe[k] && (m[k].tipo == MJ_FOTO || m[k].dur_ms >= MJ_MIN_MS)) { cupo[k] = 1; dados++; } }
    while (dados < piezas) {                                          /* el resto, a los videos con sitio, por su raiz */
        uint32_t mejor = 0xFFFFFFFFu; uint64_t mv = 0;
        for (uint32_t i = 0; i < n2; ++i) {
            if (m[i].tipo == MJ_FOTO || !cupo[i] || cupo[i] >= cabe[i]) continue;   /* solo trozos buenos que quepan sin pisarse */
            uint64_t v = (uint64_t)raiz[i] * 1000u / (cupo[i] + 1);
            if (v > mv) { mv = v; mejor = i; }
        }
        if (mejor == 0xFFFFFFFFu) break;
        cupo[mejor]++; dados++;
    }
    (void)sum;
    /* los trozos de cada video: las mejores ventanas sin pisarse, en orden de tiempo */
    uint32_t nt = 0;
    static struct mj_ia_trozo tmp[MJ_MAX];
    for (uint32_t i = 0; i < n2 && nt < max; ++i) {
        if (!cupo[i]) continue;
        if (m[i].tipo == MJ_FOTO) { t[nt].medio = i; t[nt].ent = 0; t[nt].sal = Lf > MJ_FOTO_MAX ? MJ_FOTO_MAX : Lf < 500u ? 500u : Lf; nt++; continue; }
        uint32_t dur = m[i].dur_ms, l = L > dur ? dur : L, k = 0;
        static uint8_t usado[MJ_IA_NOTAS];
        for (uint32_t z = 0; z < MJ_IA_NOTAS; ++z) usado[z] = 0;
        for (uint32_t c = 0; c < cupo[i] && nt + k < max; ++c) {
            uint32_t ini;
            if (!ventana(&m[i], l, usado, umb[i] == 0xFFFFFFFFu ? 0 : umb[i], &ini, 0)) break;
            marca_usado(&m[i], ini, l, usado);
            tmp[k].medio = i; tmp[k].ent = ini; tmp[k].sal = ini + l; k++;
        }
        for (uint32_t x = 0; x < k; ++x) for (uint32_t y = x + 1; y < k; ++y) if (tmp[y].ent < tmp[x].ent) { struct mj_ia_trozo z = tmp[x]; tmp[x] = tmp[y]; tmp[y] = z; }
        for (uint32_t x = 0; x < k; ++x) t[nt++] = tmp[x];
    }
    /* en el orden en que se grabaron */
    for (uint32_t x = 0; x < nt; ++x) for (uint32_t y = x + 1; y < nt; ++y) {
        const struct mj_ia_medio *a = &m[t[x].medio], *b = &m[t[y].medio];
        if (b->fecha < a->fecha || (b->fecha == a->fecha && t[y].medio < t[x].medio) || (t[y].medio == t[x].medio && t[y].ent < t[x].ent)) { struct mj_ia_trozo z = t[x]; t[x] = t[y]; t[y] = z; }
    }
    return nt;
}

/* ================================================================== el proyecto */
void mj_ia_monta(struct mj_proy *pr, const struct mj_ia_medio *m, const struct mj_ia_trozo *t, uint32_t nt, const struct mj_ia_pide *p,
                 const char *nombre, const char *musica, uint32_t musica_ms)
{
    mj_nuevo(pr, nombre && *nombre ? nombre : "Montaje");
    if (p->formato == 1) (void)mj_formato(pr, 720, 1280, 30); else if (p->formato == 2) (void)mj_formato(pr, 720, 720, 30);
    int estilo = p->estilo;
    for (uint32_t i = 0; i < nt && pr->n < MJ_MAX; ++i) {
        const struct mj_ia_medio *me = &m[t[i].medio];
        if (me->tipo == MJ_FOTO) { if (mj_anade(pr, me->ruta, MJ_FOTO, 0) != 0) continue; (void)mj_recorta(pr, pr->n - 1, 0, t[i].sal); }
        else { if (mj_anade(pr, me->ruta, MJ_VIDEO, me->dur_ms) != 0) continue; if (mj_recorta(pr, pr->n - 1, t[i].ent, t[i].sal) != 0) { (void)mj_borra(pr, pr->n - 1); continue; } }
        uint32_t k = pr->n - 1;
        if (p->formato) (void)mj_encaje(pr, k, MJ_E_LLENAR);           /* vertical o cuadrado: sin bandas */
        int f = estilo == MJ_IA_CINE ? MJ_F_CINE : estilo == MJ_IA_ANTIGUO ? MJ_F_ANTIGUO : estilo == MJ_IA_BN ? MJ_F_BN : estilo == MJ_IA_VIVO ? MJ_F_VIVO : MJ_F_NADA;
        (void)mj_filtro(pr, k, f);
        if (k) {
            int tr; uint32_t ms;
            switch (estilo) {
            case MJ_IA_DINAMICO: tr = (k % 4 == 0) ? MJ_T_DESLIZA : MJ_T_CORTE; ms = 400; break;
            case MJ_IA_TRANQUILO: tr = MJ_T_FUNDIDO; ms = 900; break;
            case MJ_IA_CINE: tr = (k % 3 == 0) ? MJ_T_NEGRO : MJ_T_FUNDIDO; ms = 700; break;
            case MJ_IA_ANTIGUO: case MJ_IA_BN: tr = MJ_T_FUNDIDO; ms = 600; break;
            case MJ_IA_VIVO: tr = (k % 2) ? MJ_T_DESLIZA : MJ_T_FUNDIDO; ms = 450; break;
            default: tr = (k % 3 == 0) ? MJ_T_FUNDIDO : MJ_T_CORTE; ms = 500; break;
            }
            (void)mj_transicion(pr, k, tr, ms);
        }
    }
    if (pr->n) {
        char tt[MJ_TITULO]; cpy(tt, sizeof tt, p->titulo[0] ? p->titulo : nombre ? nombre : "");
        if (tt[0]) (void)mj_titulo(pr, 0, tt, MJ_TIT_CENTRO);
        (void)mj_fundidos(pr, pr->n - 1, 0, 1500);                    /* el sonido del ultimo se va */
    }
    if (musica && *musica && pr->n) {
        int k = mj_musica_pon(pr, musica, 0, musica_ms);
        if (k >= 0) { pr->m[k].bucle = musica_ms && musica_ms < mj_total(pr) ? 1 : 0; pr->m[k].fin = 800; pr->m[k].fout = 3000; }
        if (estilo == MJ_IA_DINAMICO) pr->atenua = 50;                /* con ritmo, la musica manda mas */
    }
    pr->normaliza = 1;                                                /* SOMA_630_MONTAJE_ACABADO: volumen parejo al exportar */
}
