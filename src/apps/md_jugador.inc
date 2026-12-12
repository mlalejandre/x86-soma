/* SOMA_726_JUGADOR: "el jugador", el agente que lanza videojuegos. Lo que se le pide al orbe, al chat, por voz o en la Terminal
 * ("quiero jugar al Sonic de Mega Drive") lo entiende src/agent/jugador.c y aqui se hace: buscar en tus juegos (y en la Juegoteca),
 * abrirlo, descargarlo si es libre, ensenar su ficha si no tienes la ROM, volver a donde lo dejaste, guardar, cargar, pausar, parar,
 * listar o pedirle a la IA del Programador un juego de Mega Drive. Lo incluye md_app.c (usa la biblioteca, la Juegoteca y las ordenes). */
#include "jugador.h"

/* la partida "donde lo dejaste" (ranura 9) de una ROM de la biblioteca */
static int est9_de(int k)
{
    if (k < 0 || k >= g_nlib || g_lib[k].jt < 0) return 0;
    const char *nom = jt_consola(g_lib[k].jt)->nombre;
    for (int s = 0; EMU_SISTEMAS[s]; s++) {
        if (!iguales(EMU_SISTEMAS[s]->nombre, nom)) continue;
        char b[96], r[160]; md_base(g_lib[k].ruta, b, sizeof b);
        r[0] = 0; cat(r, EMU_SISTEMAS[s]->carpeta, sizeof r); cat(r, "/", sizeof r); cat(r, b, sizeof r); cat(r, ".e9", sizeof r);
        return tam_archivo(r) > 0;
    }
    return 0;
}
static int lib_de_ruta(const char *r) { for (int k = 0; k < g_nlib; k++) if (iguales(g_lib[k].ruta, r)) return k; return -1; }
static const char *lib_titulo(int k, char *tmp, uint32_t cap)
{
    if (g_lib[k].cat >= 0) return jt_juego(g_lib[k].cat)->titulo;
    limpia_nombre(g_lib[k].nombre, tmp, cap); return tmp;
}
static void jg_put_juego(char *o, uint32_t max, uint32_t *p, const char *titulo, int consola, int anio)
{
    put(o, max, p, titulo);
    if (consola >= 0 || anio) {
        put(o, max, p, " (");
        if (consola >= 0) put(o, max, p, jt_consola(consola)->nombre);
        if (anio) { char a[12]; a[0] = 0; num(a, sizeof a, anio); put(o, max, p, consola >= 0 ? ", " : ""); put(o, max, p, a); }
        put(o, max, p, ")");
    }
}
/* la Juegoteca, en una vista (una consola, tus juegos...); con ficha >= 0, la ficha de ese juego del catalogo */
static void jg_ver(int vista, int tengo, int ficha)
{
    if (g_modo == MO_JUEGO && g_jugando) g_pausa = 1;                  /* lo que se estaba jugando espera */
    g_jv = vista; g_jt_tengo = tengo; g_jt_genero = -1; g_bus[0] = 0; tf_set(&g_tfbus, "");
    g_scroll = g_scroll_v = 0; g_cur = 0; g_it_hecho = 0; g_ficha_pend = ficha;
    g_modo = MO_BIBLIO; ++g_ver;
    gui_open_megadrive(0);
}
static int g_jg_grande;                                                /* SOMA_729: la peticion pedia pantalla completa */
static void jg_juega(int k, int seguir)
{
    g_seguir = seguir && est9_de(k);
    gui_open_megadrive(g_lib[k].ruta);
    if (g_jg_grande) maximiza_ventana();
}
/* tus juegos (de una consola o de todas): cuantos y los primeros por titulo en la respuesta */
static int jg_mios(int consola, int *idx, int max)
{
    int n = 0;
    for (int k = 0; k < g_nlib; k++) {
        if (g_lib[k].jt < 0 || (consola >= 0 && g_lib[k].jt != consola)) continue;
        if (n < max) idx[n] = k;
        n++;
    }
    return n;
}
static void jg_lista(char *o, uint32_t max, uint32_t *p, const int *idx, int n, int cuantos)
{
    for (int i = 0; i < n && i < cuantos; i++) {
        char tmp[96]; put(o, max, p, i ? (i + 1 == n || i + 1 == cuantos ? (n > cuantos ? ", " : " y ") : ", ") : "");
        put(o, max, p, lib_titulo(idx[i], tmp, sizeof tmp));
    }
    if (n > cuantos) { char z[16]; z[0] = 0; num(z, sizeof z, n - cuantos); put(o, max, p, " y "); put(o, max, p, z); put(o, max, p, " m\303\241s"); }
}
/* el mejor de tus juegos para lo pedido: indice en la biblioteca (o -1) y su puntuacion */
static int jg_mio_para(int consola, const char *pedido, int *puntos)
{
    int m = -1, mv = 0, mr = 0;
    for (int k = 0; k < g_nlib; k++) {
        if (g_lib[k].jt < 0 || (consola >= 0 && g_lib[k].jt != consola)) continue;
        char tmp[96]; const char *t = lib_titulo(k, tmp, sizeof tmp);
        int v = jug_titulo(pedido, t);
        if (g_lib[k].cat < 0) { int w = jug_titulo(pedido, g_lib[k].nombre); if (w > v) v = w; }   /* y por el nombre del archivo */
        if (v < JUG_VALE) continue;
        int r = 0;
        if (m >= 0 && v >= mv - 60 && v <= mv + 60) { r = jug_raiz(t); if (r > 6) r = 6; if (!mr && m >= 0) { char t2[96]; mr = jug_raiz(lib_titulo(m, t2, sizeof t2)); if (mr > 6) mr = 6; } }
        if (m < 0 || v + 15 * r > mv + 15 * mr) { m = k; mv = v; mr = r; }
    }
    if (puntos) *puntos = mv;
    return m;
}
static uint32_t g_jg_azar = 2463534242u;
static int jg_azar(int n)
{
    g_jg_azar ^= (uint32_t)timer_get_uptime_ms(); g_jg_azar ^= g_jg_azar << 13; g_jg_azar ^= g_jg_azar >> 17; g_jg_azar ^= g_jg_azar << 5;
    return n > 0 ? (int)(g_jg_azar % (uint32_t)n) : 0;
}

/* lo que el agente hace con una frase: 1 si era de juegos (respuesta en out), 0 si no (que siga el agente de siempre) */
int md_app_jugador(const char *frase, char *out, uint32_t max)
{
    struct jug_pet q; uint32_t p = 0;
    if (max) out[0] = 0;
    if (!jug_entiende(frase, &q)) return 0;
    md_app_init();
    lib_asegura();   /* SOMA_737: la lista, sin buscar */
    jt_carga();
    g_jg_grande = q.grande;
    const char *cn = q.consola >= 0 ? jt_consola(q.consola)->nombre : 0;
    static int idx[LIB_MAX];
    switch (q.que) {
    case JUG_CREA:
        if (q.consola != JT_MD) {
            put(out, max, &p, "De momento creo juegos de Mega Drive (en Python, con la IA del Programador). P\303\255demelo as\303\255: \302\253hazme un juego de Mega Drive de naves\302\273.");
            return 1;
        }
        abre_creador_con(frase);
        put(out, max, &p, "Abro el Programador y la IA empieza tu juego de Mega Drive. Cuando acabe, pulsa Probar y se juega en Consolas (y lo encontrar\303\241s en tu Juegoteca).");
        return 1;
    case JUG_LISTA: {
        int n = jg_mios(q.consola, idx, LIB_MAX);
        if (!n) { put(out, max, &p, cn ? "No tienes juegos de " : "Todav\303\255a no tienes juegos"); if (cn) put(out, max, &p, cn);
                  put(out, max, &p, ". Copia tus ROM a "); put(out, max, &p, roms_dir()); put(out, max, &p, " (cada consola en su carpeta) o descarga los libres desde la Juegoteca."); jg_ver(q.consola >= 0 ? q.consola : JV_TODO, 0, -1); return 1; }
        char z[16]; z[0] = 0; num(z, sizeof z, n);
        put(out, max, &p, "Tienes "); put(out, max, &p, z); put(out, max, &p, n == 1 ? " juego" : " juegos");
        if (cn) { put(out, max, &p, " de "); put(out, max, &p, cn); }
        put(out, max, &p, ": "); jg_lista(out, max, &p, idx, n, 12); put(out, max, &p, ".");
        jg_ver(q.consola >= 0 ? q.consola : JV_MIOS, 1, -1);
        return 1; }
    case JUG_BIBLIO: {
        jg_ver(JV_TODO, 0, -1);
        int k = g_nrec ? lib_de_ruta(g_rec[0]) : -1;
        put(out, max, &p, "Abro Consolas.");
        if (k >= 0) { char tmp[96]; put(out, max, &p, " Lo \303\272ltimo fue "); put(out, max, &p, lib_titulo(k, tmp, sizeof tmp)); put(out, max, &p, ": dime \302\253sigue jugando\302\273 y vuelves donde lo dejaste."); }
        return 1; }
    case JUG_PARA: case JUG_PAUSA: case JUG_REANUDA: case JUG_GUARDA: case JUG_CARGA:
        if (!g_jugando) { put(out, max, &p, "Ahora no hay ning\303\272n juego en marcha."); return 1; }
        if (q.que == JUG_PARA) { g_orden = O_PARA; ++g_ver; put(out, max, &p, "Paro "); put(out, max, &p, g_titulo); put(out, max, &p, ". Guardo donde lo dejaste: dime \302\253sigue jugando\302\273 para volver."); return 1; }
        if (q.que == JUG_PAUSA) { g_pausa = 1; ++g_ver; put(out, max, &p, "En pausa. Dime \302\253quita la pausa\302\273 o pulsa Esc para seguir."); return 1; }
        if (q.que == JUG_REANUDA) { g_pausa = 0; g_modo = MO_JUEGO; ++g_ver; put(out, max, &p, "Seguimos."); return 1; }
        g_orden_arg = q.ranura >= 0 ? q.ranura : g_ranura;
        g_orden = q.que == JUG_GUARDA ? O_GUARDA : O_CARGA_EST; ++g_ver;
        { char z[8]; z[0] = 0; num(z, sizeof z, g_orden_arg);
          put(out, max, &p, q.que == JUG_GUARDA ? "Guardo la partida en la ranura " : "Cargo la partida de la ranura "); put(out, max, &p, z); put(out, max, &p, "."); }
        return 1;
    case JUG_ULTIMO: {
        int k = -1;
        for (int i = 0; i < g_nrec && k < 0; i++) k = lib_de_ruta(g_rec[i]);
        if (k < 0) { put(out, max, &p, "Todav\303\255a no has jugado a nada aqu\303\255. Dime a qu\303\251 quieres jugar (\302\253quiero jugar al Sonic de Mega Drive\302\273)."); jg_ver(JV_TODO, 0, -1); return 1; }
        char tmp[96]; int s9 = est9_de(k);
        put(out, max, &p, s9 ? "Vuelvo a " : "Abro "); jg_put_juego(out, max, &p, lib_titulo(k, tmp, sizeof tmp), g_lib[k].jt, 0);
        put(out, max, &p, s9 ? ", donde lo dejaste." : ".");
        jg_juega(k, 1);
        return 1; }
    case JUG_AZAR: {
        int n = jg_mios(q.consola, idx, LIB_MAX); if (n > LIB_MAX) n = LIB_MAX;
        if (!n) { put(out, max, &p, cn ? "No tienes juegos de " : "Todav\303\255a no tienes juegos"); if (cn) put(out, max, &p, cn); put(out, max, &p, " para elegir uno al azar."); return 1; }
        int k = idx[jg_azar(n)]; char tmp[96];
        if (n > 1 && g_nrec && iguales(g_lib[k].ruta, g_rec[0])) {      /* no el de la ultima vez */
            int pos = 0; while (pos < n && idx[pos] != k) pos++;
            k = idx[(pos + 1 + jg_azar(n - 1)) % n];
        }
        put(out, max, &p, "Te pongo "); jg_put_juego(out, max, &p, lib_titulo(k, tmp, sizeof tmp), g_lib[k].jt, g_lib[k].cat >= 0 ? jt_juego(g_lib[k].cat)->anio : 0); put(out, max, &p, ". \302\241A jugar!");
        jg_juega(k, 0);
        return 1; }
    default: break;
    }
    /* JUG_JUEGA / JUG_QUIZA */
    if (!q.titulo[0]) {                                                  /* "quiero jugar a la Neo Geo" */
        int n = jg_mios(q.consola, idx, LIB_MAX);
        if (n == 1) { char tmp[96]; put(out, max, &p, "Abro "); jg_put_juego(out, max, &p, lib_titulo(idx[0], tmp, sizeof tmp), q.consola, 0); put(out, max, &p, ", tu juego de "); put(out, max, &p, cn); put(out, max, &p, "."); jg_juega(idx[0], 0); return 1; }
        jg_ver(q.consola, n > 0, -1);
        if (!n) { put(out, max, &p, "No tienes juegos de "); put(out, max, &p, cn); put(out, max, &p, " todav\303\255a: te ense\303\261o su Juegoteca. Copia sus ROM a "); put(out, max, &p, roms_dir()); put(out, max, &p, "/"); put(out, max, &p, jt_carpeta_rom(q.consola)); put(out, max, &p, "."); return 1; }
        char z[16]; z[0] = 0; num(z, sizeof z, n);
        put(out, max, &p, "Tienes "); put(out, max, &p, z); put(out, max, &p, " juegos de "); put(out, max, &p, cn); put(out, max, &p, ": "); jg_lista(out, max, &p, idx, n, 8);
        put(out, max, &p, ". \302\277A cu\303\241l jugamos? (o dime \302\253sorpr\303\251ndeme\302\273)");
        return 1;
    }
    if (q.que == JUG_INFO) {                                             /* SOMA_730_SINOPSIS: de que va: la ficha y la sinopsis */
        int cv = 0, ci = jug_busca(q.consola, q.titulo, &cv);
        if (ci < 0 || (q.consola < 0 && cv < JUG_SEGURO && !jug_quiere_jugar(frase))) return 0;   /* no era un juego que conozca */
        const struct jt_juego *j = jt_juego(ci);
        jg_put_juego(out, max, &p, j->titulo, j->consola, j->anio);
        if (j->genero[0]) { put(out, max, &p, ": "); put(out, max, &p, j->genero); }
        if (j->desarrolla[0] || j->edita[0]) { put(out, max, &p, j->genero[0] ? ", de " : ": de "); put(out, max, &p, j->desarrolla[0] ? j->desarrolla : j->edita); }
        put(out, max, &p, ".\n");
        { char cl[JT_CLAVE_MAX]; jt_clave(j->consola, j->titulo, cl, sizeof cl); const char *tuya = desc_de(cl);   /* SOMA_732_DESCRIPCION: la tuya, si la escribiste */
          if (tuya) { put(out, max, &p, tuya); put(out, max, &p, " (Tu descripci\303\263n.)"); goto info_hecha; } }
        if (j->sinopsis[0]) put(out, max, &p, j->sinopsis);
        else { char rs[600]; jt_resumen(j, rs, sizeof rs); put(out, max, &p, rs); put(out, max, &p, " (Todav\303\255a no tiene sinopsis escrita: es el resumen del cat\303\241logo.)"); }
    info_hecha:;
        int mv = 0, k = jg_mio_para(j->consola, q.titulo, &mv);
        if (k >= 0 && g_lib[k].cat == ci) { put(out, max, &p, "\nLo tienes: d\303\255me \302\253quiero jugar a "); put(out, max, &p, j->titulo); put(out, max, &p, "\302\273 y lo abro."); }
        else put(out, max, &p, "\nTe ense\303\261o su ficha en la Juegoteca.");
        jg_ver(j->consola, 0, ci);
        return 1;
    }
    int mv = 0, cv = 0;
    int k = jg_mio_para(q.consola, q.titulo, &mv);
    int ci = jug_busca(q.consola, q.titulo, &cv);
    if (q.que == JUG_QUIZA && (k < 0 || mv < JUG_SEGURO)) return 0;     /* "pon tetris" sin tenerlo: no era para mi */
    if (k >= 0 && (ci < 0 || mv >= cv - 80 || g_lib[k].cat == ci)) {
        char tmp[96]; int s9 = q.seguir && est9_de(k);
        put(out, max, &p, s9 ? "Vuelvo a " : "\302\241Vamos! Abro ");
        jg_put_juego(out, max, &p, lib_titulo(k, tmp, sizeof tmp), g_lib[k].jt, g_lib[k].cat >= 0 ? jt_juego(g_lib[k].cat)->anio : 0);
        put(out, max, &p, s9 ? ", donde lo dejaste." : ".");
        jg_juega(k, q.seguir);
        return 1;
    }
    if (ci >= 0) {                                                       /* esta en la Juegoteca, pero no tienes su ROM */
        const struct jt_juego *j = jt_juego(ci);
        const struct jt_libre *lb = jt_libre(j->libre);
        if (lb) {                                                        /* un juego libre: se descarga y se abre al llegar */
            jg_ver(j->consola, 0, ci);
            if (rd_pide(j->consola, ci, j->libre, lb->url, j->titulo)) {
                g_rd_jugar = 1;
                jg_put_juego(out, max, &p, j->titulo, j->consola, j->anio);
                put(out, max, &p, " es libre ("); put(out, max, &p, lb->licencia); put(out, max, &p, "): lo descargo de Homebrew Hub y lo abro en cuanto llegue.");
                return 1;
            }
        }
        jg_ver(j->consola, 0, ci);
        jg_put_juego(out, max, &p, j->titulo, j->consola, j->anio);
        put(out, max, &p, " est\303\241 en la Juegoteca, pero no tienes su ROM: te ense\303\261o su ficha. Si la tienes, c\303\263piala a "); put(out, max, &p, roms_dir()); put(out, max, &p, "/");
        put(out, max, &p, jt_carpeta_rom(j->consola)); put(out, max, &p, " y p\303\255demelo otra vez.");
        if (k >= 0) { char tmp[96]; put(out, max, &p, " De lo que tienes, lo m\303\241s parecido es "); put(out, max, &p, lib_titulo(k, tmp, sizeof tmp)); put(out, max, &p, "."); }
        return 1;
    }
    if (q.que == JUG_QUIZA) return 0;
    if (q.consola < 0 && !jug_quiere_jugar(frase)) return 0;            /* "juega hoy el Madrid": no era de videojuegos */
    put(out, max, &p, "No encuentro \302\253"); put(out, max, &p, q.titulo); put(out, max, &p, "\302\273");
    if (cn) { put(out, max, &p, " para "); put(out, max, &p, cn); }
    put(out, max, &p, " ni entre tus juegos ni en la Juegoteca.");
    { int n = jg_mios(q.consola, idx, LIB_MAX);
      if (n) { put(out, max, &p, " Tienes: "); jg_lista(out, max, &p, idx, n, 6); put(out, max, &p, "."); } }
    return 1;
}
