/* SOMA_1439_NEOGEO_BUSCA: el indice del programa, buscar en todo el proyecto, ir a donde se hace algo, ver donde se usa y cambiarle el nombre sin tocar lo que se llama igual
 * y es otra cosa. En las plantillas, en un programa hecho para esto y en uno de ensamblador. FOTO=carpeta */
#include "ng_est_1411.h"
static const char *TX(const char *r) { struct fich *f = fi(r); return f ? (const char *)f->d : ""; }
static void pon(const char *rel, const char *t) { texto_pon(rel, t, (uint32_t)strlen(t), 0); vuelca(1); }
static int veces(const char *t, const char *q) { int n = 0; for (const char *p = t; (p = strstr(p, q)); p += strlen(q)) n++; return n; }
/* pone el cursor en la vez k (de 1 en adelante) que sale q en el archivo abierto, des letras mas alla */
static void cur(const char *q, int k, int des) { uint32_t n; const char *t = ce_text(&n), *p = t - 1; while (k-- && p) p = strstr(p + 1, q); CK(p != 0, "no esta en el texto: %s", q); if (p) ce_elige((uint32_t)(p - t) + (uint32_t)des, 0); }
static int linea(void) { int l, c, n, s; ce_status(&l, &c, &n, &s); return l; }
static const char *elegido(void) { static char b[80]; uint32_t n, p = ce_cursor(); const char *t = ce_text(&n); uint32_t a = p; while (a && id_c(t[a - 1])) a--; snprintf(b, sizeof b, "%.*s", (int)(p - a), t + a); return b; }
static void renombra_(const char *a) { accion(A_BUS, 3, 0, 0); if (!g_dlg.si) return; pinta(); tf_set(&g_dtf, a); pinta(); (void)pulsa(A_DLG_OK, 0); pinta(); }
static const char *const PRO =
    "# un programa de prueba\n"                                            /* 1 */
    "import motor, datos, juego\n"                                         /* 2 */
    "VELOCIDAD = 2                       # constante\n"                    /* 3 */
    "vida: u8 = 3\n"                                                       /* 4 */
    "total: i16\n"                                                         /* 5 */
    "enum Modo: QUIETO, ANDANDO, SALTANDO\n"                               /* 6 */
    "\n"                                                                   /* 7 */
    "struct Bicho:\n"                                                      /* 8 */
    "    x: i16, y: i16                  # su sitio\n"                     /* 9 */
    "    vida: u8\n"                                                       /* 10 */
    "    sig: ptr[Bicho]\n"                                                /* 11 */
    "\n"                                                                   /* 12 */
    "struct Otro:\n"                                                       /* 13 */
    "    vida: u8\n"                                                       /* 14 */
    "\n"                                                                   /* 15 */
    "bichos: Bicho[8]\n"                                                   /* 16 */
    "otro: Otro\n"                                                         /* 17 */
    "muestra: const Bicho[] = [\n"                                         /* 18 */
    "    Bicho(x=1, vida=2),\n"                                            /* 19 */
    "]\n"                                                                  /* 20 */
    "# suma dos: vida no es nada aqui\n"                                   /* 21 */
    "def suma(a: i16, b: i16 = 0) -> i16: return a + b\n"                  /* 22 */
    "\n"                                                                   /* 23 */
    "def hiere_(b: Bicho, cuanto: u8):\n"                                  /* 24 */
    "    b.vida -= cuanto                # la vida\n"                      /* 25 */
    "    p = b.sig\n"                                                      /* 26 */
    "    p.vida = 0\n"                                                     /* 27 */
    "    if vida: vida -= 1\n"                                             /* 28 */
    "    for i in range(8): total += bichos[i].vida\n"                     /* 29 */
    "    escribe(1, 1, \"la vida\")\n"                                     /* 30 */
    "\n"                                                                   /* 31 */
    "def cuenta_(vida: u8) -> i16:\n"                                      /* 32 */
    "    r: i16 = suma(vida, b=2)\n"                                       /* 33 */
    "    asm:\n"                                                           /* 34 */
    "        moveq   #3,d0               ; suma no\n"                      /* 35 */
    "        .otra:\n"                                                      /* 36 */
    "        sub.w   #1,{r}\n"                                             /* 37 */
    "        dbra    d0,.otra\n"                                           /* 38 */
    "        jsr     suma\n"                                               /* 39 */
    "    return r + otro.vida\n"                                           /* 40 */
    "\n"                                                                   /* 41 */
    "def principal():\n"                                                   /* 42 */
    "    a = &actores[0]\n"                                                /* 43 */
    "    a.vida = VELOCIDAD\n"                                             /* 44 */
    "    total = suma(1, 2) + cuenta_(3)\n"                                /* 45 */
    "    crea(P_HEROE, 1, 2)\n"                                            /* 46 */
    "    suena(S_SALTO)\n";                                                /* 47 */
int main(void)
{
    prepara(); CK(nuevo_proy("plataformas"), "nuevo"); const char *C = "codigo/principal.ns"; g_vista = 1; pon(C, PRO); CK(abre_nodo(C), "el codigo"); pinta(); CK(g_pest == PE_TEXTO, "en Codigo"); foto("250_barra");
    /* el indice */
    ix_haz(); int a = ix_arch(C); CK(a >= 0 && g_nix > 900, "indice: %d", g_nix);
    { int f = ix_global("suma"), h = ix_global("hiere_"); CK(f >= 0 && g_ix[f].que == SI_FUN && g_ix[f].l == 22 && ix_local(f, "a") >= 0 && ix_local(f, "b") >= 0, "suma, con sus dos"); CK(h >= 0 && g_ix[h].l == 24 && g_ix[h].l2 >= 30 && g_ix[h].l2 <= 31 && ix_local(h, "p") >= 0 && ix_local(h, "i") >= 0 && ix_local(h, "vida") < 0 && ix_local(h, "total") < 0, "hiere_: hasta la %d", g_ix[h].l2);
      CK(ix_campo("Bicho", "y") >= 0 && ix_campo("Bicho", "sig") >= 0 && ix_campo("Otro", "vida") >= 0 && ix_campo("Otro", "x") < 0, "los campos"); int an = ix_global("ANDANDO"); CK(an >= 0 && g_ix[an].que == SI_CONST && !strcmp(g_ix[an].due, "Modo"), "los enumerados"); CK(g_ix[ix_global("VELOCIDAD")].que == SI_CONST && g_ix[ix_global("total")].que == SI_VAR && g_ix[ix_global("muestra")].que == SI_CONST, "constantes y variables"); }
    { int m = ix_global("mueve"), n = 0; CK(m >= 0 && g_ix[m].que == SI_FUN && !strcmp(g_ixf[g_ix[m].arch], "motor/juego.ns"), "las del motor"); int p = ix_global("pinta"); CK(p >= 0 && g_ix[p].que == SI_FUN, "de pinta, la de NeoScript y no la etiqueta"); for (int i = 0; i < g_nix; i++) n += g_ix[i].que == SI_FUN; CK(n > 180, "funciones: %d", n); }
    /* de que estructura es algo */
    { char o[40]; const char *t = TX(C); int h = ix_global("hiere_"), pr = ix_global("principal"); (void)pr; const char *q = strstr(t, "p.vida"); CK(tipo_antes(t, (uint32_t)(q - t) + 1, h, o) && !strcmp(o, "Bicho"), "p sale de b.sig: %s", o); q = strstr(t, "bichos[i].vida"); CK(tipo_antes(t, (uint32_t)(q - t) + 9, h, o) && !strcmp(o, "Bicho"), "bichos[i]: %s", o); q = strstr(t, "a.vida = VEL"); CK(tipo_antes(t, (uint32_t)(q - t) + 1, ix_funcion(a, 44), o) && !strcmp(o, "Actor"), "&actores[0]: %s", o); }
    /* ir a donde se hace */
#define DEF(q, k, d, L) do { cur(q, k, d); accion(A_BUS, 1, 0, 0); CK(g_sel.tipo == N_COD && !strcmp(g_sel.ruta, C) && linea() == (L), "%s: linea %d y es la %d (%s)", q, linea(), L, g_msg); } while (0)
    DEF("suma(1, 2)", 1, 2, 22); DEF("cuenta_(3)", 1, 0, 32); DEF("VELOCIDAD\n", 1, 3, 3); DEF("b.vida", 1, 3, 10); DEF("otro.vida", 1, 6, 14); DEF("otro.vida", 1, 1, 17); DEF("cuanto   ", 1, 1, 24); DEF("if vida", 1, 4, 4); DEF("suma(vida", 1, 6, 32); DEF("vida=2", 1, 1, 10); DEF("d0,.otra", 1, 5, 36); DEF("jsr     suma", 1, 9, 22); DEF("ptr[Bicho]", 1, 5, 8);
    CK(g_nvu > 8, "se apunta de donde se salta: %d", g_nvu); accion(A_BUS, 4, 0, 0); CK(linea() == 11, "y se vuelve: %d", linea());
    cur("actores[0]", 1, 1); t_veces[0x58]++; pasa(2); t_veces[0x58]++; pasa(2); CK(!strcmp(g_sel.ruta, "motor/juego.ns") && !strcmp(elegido(), "actores"), "con F12, al motor: %s, %s", g_sel.ruta, elegido()); pinta(); foto("251_motor"); accion(A_BUS, 4, 0, 0); CK(!strcmp(g_sel.ruta, C) && linea() == 43, "y vuelta");
    cur("P_HEROE", 1, 3); accion(A_BUS, 1, 0, 0); CK(!strcmp(g_sel.ruta, "personajes/heroe.txt"), "P_HEROE: %s", g_sel.ruta); accion(A_BUS, 4, 0, 0); cur("S_SALTO", 1, 3); accion(A_BUS, 1, 0, 0); CK(!strcmp(g_sel.ruta, "sonido/efectos.txt"), "S_SALTO: %s", g_sel.ruta); accion(A_BUS, 4, 0, 0); cur("datos, juego", 1, 8); accion(A_BUS, 1, 0, 0); CK(!strcmp(g_sel.ruta, "motor/juego.ns"), "un modulo: %s", g_sel.ruta); accion(A_BUS, 4, 0, 0);
    /* donde se usa */
#define USOS(q, k, d, N) do { cur(q, k, d); accion(A_BUS, 2, 0, 0); pinta(); CK(g_ha_que == 2 && g_nha == (N), "%s: %d y son %d", q, g_nha, N); } while (0)
    USOS("suma(1, 2)", 1, 2, 4); USOS("otro.vida", 1, 6, 2); USOS("b.vida", 1, 3, 5); USOS("vida: u8 = 3", 1, 1, 3); USOS("vida: u8) ->", 1, 1, 2); pinta(); foto("252_usos"); USOS("b: i16 = 0", 1, 0, 3); USOS("d0,.otra", 1, 5, 2); CK(pulsa(A_BUSR, 0) && linea() == 36, "pulsar en uno lleva alli: %d", linea());
    /* cambiar nombres: solo lo que es */
    static char antes[4000]; snprintf(antes, sizeof antes, "%s", TX(C));
    cur("b.vida", 1, 3); accion(A_BUS, 3, 0, 0); CK(g_dlg.si && strstr(g_dlg.txt, "5 veces"), "dice cuantas: %s", g_dlg.txt); pinta(); foto("253_nombre"); tf_set(&g_dtf, "energia"); (void)pulsa(A_DLG_OK, 0); pinta(); const char *t = TX(C);
    CK(strstr(t, "    energia: u8\n    sig") && strstr(t, "Bicho(x=1, energia=2)") && strstr(t, "b.energia -= cuanto                # la vida\n") && strstr(t, "p.energia = 0") && strstr(t, "bichos[i].energia") && strstr(t, "otro.vida") && strstr(t, "a.vida = VEL") && strstr(t, "if vida: vida -= 1") && strstr(t, "\"la vida\"") && strstr(t, "struct Otro:\n    vida: u8"), "el campo de Bicho y no los otros:\n%s", t); CK(!strcmp(elegido(), "energia"), "el cursor se queda en el: %s", elegido());
    ctrl(26); pinta(); CK(!strcmp(TX(C), antes), "se deshace");
    cur("vida: u8 = 3", 1, 1); renombra_("vidas_"); t = TX(C); CK(strstr(t, "\nvidas_: u8 = 3") && strstr(t, "if vidas_: vidas_ -= 1") && veces(t, "vidas_") == 3 && strstr(t, "def cuenta_(vida: u8)") && strstr(t, "suma(vida, b=2)"), "la de fuera"); ctrl(26); pinta(); CK(!strcmp(TX(C), antes), "se deshace");
    cur("vida: u8) ->", 1, 1); renombra_("nuevo"); t = TX(C); CK(strstr(t, "cuenta_(nuevo: u8)") && strstr(t, "suma(nuevo, b=2)") && veces(t, "nuevo") == 2, "la de dentro"); ctrl(26); pinta();
    cur("b: i16 = 0", 1, 0); renombra_("segundo_"); t = TX(C); CK(strstr(t, "def suma(a: i16, segundo_: i16 = 0) -> i16: return a + segundo_\n") && strstr(t, "suma(vida, segundo_=2)"), "un parametro: %.60s", strstr(t, "def suma")); ctrl(26); pinta();
    cur("r: i16 = suma", 1, 0); renombra_("res"); t = TX(C); CK(strstr(t, "    res: i16 = suma(") && strstr(t, "{res}\n") && strstr(t, "return res + otro"), "tambien dentro del ensamblador"); ctrl(26); pinta(); cur("suma(1, 2)", 1, 0); renombra_("mas"); t = TX(C); CK(strstr(t, "def mas(a") && strstr(t, "jsr     mas") && strstr(t, "; suma no") && strstr(t, "# suma dos"), "una funcion"); ctrl(26); pinta(); CK(!strcmp(TX(C), antes), "todo como estaba");
    /* lo que no se deja */
#define NO(q, k, d, nom, dice) do { cur(q, k, d); g_msg[0] = 0; renombra_(nom); CK(!strcmp(TX(C), antes) && strstr(g_msg, dice), "%s -> %s: %s", q, nom, g_msg); g_dlg.si = 0; } while (0)
    NO("suma(1, 2)", 1, 0, "cuenta_", "Ya hay"); NO("suma(1, 2)", 1, 0, "mueve", "Ya hay"); NO("suma(1, 2)", 1, 0, "while", "lenguaje"); NO("suma(1, 2)", 1, 0, "dos cosas", "sin espacios"); NO("suma(1, 2)", 1, 0, "2do", "cifra"); NO("actores[0]", 1, 0, "x", "del motor"); NO("P_HEROE", 1, 0, "x", "\303\241rbol"); NO("range(8)", 1, 0, "x", "lenguaje"); NO("cuanto: u8", 1, 1, "p", "Ya hay");
    /* con el boton derecho */
    { cur("suma(1, 2)", 1, 0); pinta(); int x, y, h; ce_cursor_en(&x, &y, &h); (void)neo_est_mouse(x + 4, y + h / 2, 0, 0, (uint32_t)t_w, (uint32_t)t_h, 0, 0, 1); pinta(); CK(g_pop.si && g_pop.n == 4, "el menu"); foto("254_menu"); CK(pulsa(A_POP, 0) && linea() == 22, "y va: %d", linea()); }
    /* buscar en todo y cambiarlo */
    { g_ctrl = g_shift = 1; t_teclas[0x21] = 1; (void)neo_est_key(6); g_ctrl = g_shift = 0; t_teclas[0x21] = 0; CK(g_dlg.si, "Ctrl+Mayus+F"); tf_set(&g_dtf, "Baboso"); (void)pulsa(A_DLG_OK, 0); pinta(); g_ha_desp = 99999; pinta(); foto("255_buscar"); int per = 0, niv = 0; for (int i = 0; i < g_nha; i++) { per += !strcmp(g_ha[i].r, "proyecto.txt"); niv += !strncmp(g_ha[i].r, "niveles/", 8); } CK(g_ha_que == 1 && per >= 1 && niv >= 7 && g_nha < 60, "en los niveles y en el proyecto: %d %d de %d", per, niv, g_nha); CK(pulsa(A_BUSR, g_nha - 1) && g_pest == PE_TEXTO && !strcmp(g_sel.ruta, g_ha[g_nha - 1].r), "ir a uno: %s", g_sel.ruta);
      int n0 = g_ha_tot, d0 = g_ndes; CK(pulsa(A_BUS, 6) && g_dlg.si, "cambiarlo por"); tf_set(&g_dtf, "verdoso"); (void)pulsa(A_DLG_OK, 0); pinta(); CK(g_ha_tot == n0 && strstr(TX("proyecto.txt"), "verdoso") && !strstr(TX("niveles/campo.txt"), "baboso"), "en todas partes: %d", g_ha_tot); CK(g_ndes > d0, "."); accion(A_DES, 0, 0, 0); pinta(); CK(strstr(TX("proyecto.txt"), "baboso") && strstr(TX("niveles/campo.txt"), "baboso") && !strstr(TX("niveles/cueva.txt"), "verdoso") && !strstr(TX("niveles/jefe.txt"), "verdoso"), "y se deshace de una vez"); busca_todo("esto no esta"); pinta(); CK(g_ha_que == 1 && !g_nha, "nada"); (void)pulsa(A_BUS, 5); CK(!g_ha_que, "se cierra"); }
    /* las plantillas: cada cosa que se usa se encuentra */
    { static const char *const PL[] = { "lucha", "puzle", "naves", "aventura" }; for (int k = 0; k < 4; k++) { accion(A_CASA, 0, 0, 0); tf_set(&g_ntf, PL[k]); pinta(); CK(nuevo_proy(PL[k]), "%s", PL[k]); g_vista = 1; CK(abre_nodo(C), "codigo de %s", PL[k]); if (g_pest != PE_TEXTO) elige_pest(PE_TEXTO, 0); ix_haz(); struct fich *f = fi(C); struct lex x; uint32_t p, q; int tot = 0, mal = 0; lex_abre(&x, (const char *)f->d, f->n, 0);
        while (lex_id(&x, &p, &q)) { struct pal_ w; if (x.en || es_clave((const char *)f->d + p, q - p) || !palabra(p, &w)) continue; int s; char st[40], r[96]; uint32_t pp; tot++; if (que_es(&w, &s, st) || de_datos(w.n, r, sizeof r, &pp)) continue; if (de_soma(w.n, st)) continue; char m[96]; snprintf(m, sizeof m, "motor/%s.ns", w.n); if (ix_arch(m) >= 0 || strstr("datos principal inline A_ANDA", w.n) || strstr(TX("salida/simbolos.txt"), w.n)) continue; if (mal++ < 6) printf("   %s: linea %d, %s\n", PL[k], w.l, w.n); } CK(tot > 2 && mal * 50 <= tot, "%s: %d de %d sin encontrar", PL[k], mal, tot); } }
    /* y en ensamblador */
    { accion(A_CASA, 0, 0, 0); tf_set(&g_ntf, "ens"); pinta(); CK(nuevo_proy("ensamblador"), "ensamblador"); g_vista = 1; const char *A = "codigo/principal.asm"; CK(abre_nodo(A), "principal.asm"); if (g_pest != PE_TEXTO) elige_pest(PE_TEXTO, 0); ix_haz(); int e = -1; for (int i = 0; i < g_nix && e < 0; i++) if (g_ix[i].que == SI_ETQ && !strcmp(g_ixf[g_ix[i].arch], A)) e = i; CK(e >= 0, "etiquetas"); if (e >= 0) { char n[40]; snprintf(n, sizeof n, "%s", g_ix[e].n); ce_elige(g_ix[e].p, 0); struct pal_ w; int s; char st[40]; (void)palabra(g_ix[e].p, &w); int q = que_es(&w, &s, st); ha_vacia(2, n); int u = usos(&w, q, s, st, uso_apunta); renombra_("otra_cosa"); int k = 0; for (int i = 0; i < g_ncod; i++) { char r[96]; snprintf(r, sizeof r, "codigo/%s", g_cod[i]); k += veces(TX(r), "otra_cosa"); } CK(u >= 1 && k == u && ix_global(n) < 0, "%s: %d y %d", n, u, k); CK(espera_monta() && !g_nerr, "y se monta: %s", g_nerr ? g_err_t[0] : ""); } }
    printf("%s Neo Geo, buscar y cambiar nombres (1439): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", n_ck, fallos); return fallos != 0;
}
