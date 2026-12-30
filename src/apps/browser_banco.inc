/* SOMA_1330_BANCO: 'navegador banco [niveles] [lista]': una tanda de encargos al navegador autonomo, uno detras de otro y cada uno de cero, con el modelo que haya puesto en SOMA, y un informe en
 * Descargas (banco_navegador.txt) con lo que ha pasado en cada uno: si acaba, los pasos, cuanto tarda el modelo y cuanto las paginas, las fotos que faltan, las webs que no dejan pasar, los errores
 * de los scripts y las caidas. Se incluye en browser.c detras de browser_modos.inc, que apunta aqui lo que va viendo (s_bc).
 *
 * No hay nadie delante: a lo critico se contesta que no, y a una pregunta, que decida o acabe. Lo que pide demostrar que hay una persona se apunta y se deja. */
#define BC_ARCHIVO "/usuario/Descargas/banco_navegador.txt"
#define BC_TOPE 420000u                                             /* siete minutos por encargo */
static const struct { uint8_t nivel; const char *q; } BC_LISTA[] = {
    { 1, "en es.wikipedia.org/wiki/Lugo mira cu\303\241ntos habitantes tiene la ciudad" }, { 1, "en python.org mira cu\303\241l es la \303\272ltima versi\303\263n de Python" },
    { 1, "en elpais.com dime el titular de la noticia principal" }, { 1, "en eltiempo.es/lugo.html mira qu\303\251 tiempo hace hoy en Lugo" },
    { 2, "busca en dle.rae.es qu\303\251 significa la palabra hogaza" }, { 2, "busca en es.wikipedia.org qui\303\251n proyect\303\263 la catedral de Lugo" }, { 2, "en books.toscrape.com mira cu\303\241nto cuesta el primer libro de viajes (Travel)" },
    { 2, "busca en filmaffinity.com qu\303\251 nota tiene El verdugo, de Berlanga" },
    { 3, "busca en casadellibro.com cu\303\241nto cuesta Rebeli\303\263n en la granja en bolsillo" }, { 3, "abre el primer art\303\255culo de xataka.com y resumelo en tres frases" }, { 3, "busca en recetasgratis.net una receta de pulpo a la gallega y dime los ingredientes" },
    { 3, "busca en youtube.com un v\303\255deo de c\303\263mo hacer pan y dime el t\303\255tulo y cu\303\241ntas visualizaciones tiene" },
    { 4, "busca en ikea.com/es/es cu\303\241nto cuesta la estanter\303\255a BILLY blanca de 80 cm de ancho" }, { 4, "busca en es.wallapop.com una bicicleta de ni\303\261o y dime las tres m\303\241s baratas" }, { 4, "en renfe.com busca un tren de Madrid a Valencia para dentro de diez d\303\255as y dime el m\303\241s barato" },
    { 4, "guarda en Descargas una foto grande de la muralla de Lugo de commons.wikimedia.org" }, { 4, "busca en ine.es cu\303\241ntos habitantes tiene la provincia de Lugo" },
    { 5, "compara el precio de El principito en casadellibro.com y en otra librer\303\255a, con cada una en su pesta\303\261a, y dime cu\303\241l sale mejor" }, { 5, "busca tres hoteles en Oviedo para el pr\303\263ximo s\303\241bado, dos personas, y comp\303\241ralos" },
    { 5, "busca el vuelo m\303\241s barato de Santiago a Barcelona del mes que viene" }, { 5, "busca un port\303\241til de 14 pulgadas con 16 GB por menos de 700 euros en dos tiendas y dime cu\303\241l comprar\303\255as" },
    { 6, "mira qu\303\251 piden para renovar el carn\303\251 de conducir, cu\303\241nto cuesta la tasa y d\303\263nde se pide la cita en Lugo" }, { 6, "planea un fin de semana en Santiago con tren desde Lugo, un hotel c\303\251ntrico y dos sitios donde comer, con precios" },
    { 6, "busca pisos de alquiler en Lugo de dos habitaciones por menos de 600 euros en dos webs y dime los cinco mejores" } };
static volatile int s_bc_para; static char s_bc_arg[600];
static void bc_num(struct wb *o, uint32_t v) { char n[16]; int k = wu_itoa((int)v, n); n[k] = 0; wb_add(o, n); }
static void bc_seg(struct wb *o, uint32_t ms) { bc_num(o, ms / 1000); wb_addc(o, ','); wb_addc(o, (char)('0' + ms / 100 % 10)); wb_add(o, " s"); }
static void bc_ima(void)                                            /* las fotos de la pagina que se deja */
{
    s_bc.ok += s_bc.u_ok; s_bc.mal += s_bc.u_mal; s_bc.u_ok = s_bc.u_mal = 0;
}
/* lo llama ag_navega cada vez que mira la pagina */
static void bc_mira(const struct ag *g, int muro)
{
    if (!s_bc_vivo || !s_pg) return;
    if (!wu_streq(s_bc.url, g->url)) { bc_ima(); wu_copy(s_bc.url, g->url, sizeof s_bc.url); s_bc.paginas++; }
    if (s_pg->img_ok > s_bc.u_ok) s_bc.u_ok = s_pg->img_ok;
    if (s_pg->img_fail > s_bc.u_mal) s_bc.u_mal = s_pg->img_fail;
    if (muro) { char l[200], si[90]; na_sitio(g->url, si, sizeof si); uint32_t k = wu_copy(l, si, 90); k = wu_strlen(l); wu_copy(l + k, muro == 1 ? " pide demostrar que hay una persona" : " no deja pasar", sizeof l - k); bc_ojo(l, 0); }
    if (s_jserr_t > s_bc.js_t) { s_bc.js_t = s_jserr_t; s_bc.js++; if (s_bc.js < 4) bc_ojo("error de un script: ", s_jserr); }
}
static void bc_uno(struct wb *o, struct wb *tab, int nivel, const char *q)
{
    uint32_t arr = 0, mue0 = 0, mue1 = 0; (void)arr; memset(&s_bc, 0, sizeof s_bc); s_bc.js_t = web_now_ms();
#if defined(__x86_64__)
    web_r3_stats(&arr, &mue0, 0, 0, 0);
#endif
    kprint("navegador banco: "); kprint(q); kprint("\n");
    uint64_t t0 = web_now_ms(); int n0 = 0, tarde = 0, h = browser_haz(q); const char *r;
    for (; h != 1 && n0 < 100 && !s_bc_para; n0++) { thread_sleep(100); h = browser_haz(q); }
    while (h == 1 && s_ag_on) { thread_sleep(200); if (s_bc_para || (!tarde && web_now_ms() - t0 > BC_TOPE)) { tarde = 1; ag_parar(); } }
    uint32_t ms = (uint32_t)(web_now_ms() - t0); bc_ima();
#if defined(__x86_64__)
    web_r3_stats(&arr, &mue1, 0, 0, 0);
#endif
    int est = s_ia_n ? s_ia[s_ia_n - 1].estado : 0;
    r = h != 1 ? "no ha empezado" : s_bc.toca ? "parado: se ha tocado la p\303\241gina" : tarde ? s_bc_para ? "parado" : "se acab\303\263 el tiempo (7 minutos)" : est == 1 ? "acaba" : "no puede seguir";
    wb_add(o, "\n== Nivel "); bc_num(o, (uint32_t)nivel); wb_add(o, ": "); wb_add(o, q); wb_add(o, "\n   "); wb_add(o, r); wb_add(o, " en "); bc_num(o, s_bc.pasos); wb_add(o, " pasos y "); bc_seg(o, ms);
    wb_add(o, "\n   el modelo: "); bc_seg(o, s_bc.mod); wb_add(o, " (la respuesta m\303\241s lenta, "); bc_seg(o, s_bc.mod_max); wb_add(o, "); esperar a que la p\303\241gina est\303\251 quieta: "); bc_seg(o, s_bc.pag); wb_add(o, " ("); bc_seg(o, s_bc.pag_max); wb_add(o, "); mirarla: "); bc_seg(o, s_bc.mir); wb_add(o, " ("); bc_seg(o, s_bc.mir_max); wb_add(o, "); hacer las acciones: "); bc_seg(o, s_bc.acc); wb_add(o, " ("); bc_seg(o, s_bc.acc_max); wb_add(o, ")\n   ");
    bc_num(o, s_bc.paginas); wb_add(o, " p\303\241ginas; fotos: "); bc_num(o, (uint32_t)s_bc.ok); wb_add(o, " bien y "); bc_num(o, (uint32_t)s_bc.mal); wb_add(o, " sin cargar; errores de scripts: "); bc_num(o, s_bc.js); wb_add(o, "; respuestas del modelo que no val\303\255an: "); bc_num(o, s_bc.malas);
    wb_add(o, "; acciones que no salieron: "); bc_num(o, s_bc.fallos); if (mue1 != mue0) { wb_add(o, "; CA\303\215DAS DEL NAVEGADOR: "); bc_num(o, mue1 - mue0); }
    wb_addc(o, '\n'); if (s_bc.ojo[0]) wb_add(o, s_bc.ojo);
    wb_add(o, "   dice: "); hist_toma(); wb_add(o, s_ag_fin[0] ? s_ag_fin : "-"); hist_suelta(); wb_addc(o, '\n');
    wb_add(tab, "  "); bc_num(tab, (uint32_t)nivel); wb_add(tab, "  "); wb_add(tab, r); wb_add(tab, ", "); bc_num(tab, s_bc.pasos); wb_add(tab, " pasos, "); bc_seg(tab, ms); if (mue1 != mue0) wb_add(tab, ", CA\303\215DA"); if (s_bc.mal) { wb_add(tab, ", "); bc_num(tab, (uint32_t)s_bc.mal); wb_add(tab, " fotos sin cargar"); }
    wb_add(tab, ": "); wb_addn(tab, q, wu_strlen(q) > 70 ? 70 : wu_strlen(q)); wb_addc(tab, '\n');
    /* las pestanas que ha abierto para esto, fuera; la ultima se queda */
    for (int k = 0; k < MAX_TABS && s_ntabs > 1; k++) { int j = -1; for (int i = 0; i < s_ntabs; i++) if (i != s_cur && s_tabs[i]->soma && s_tabs[i]->ctx == s_ag_ctx) j = i; if (j < 0) break; int antes = s_ntabs; (void)q_mete(J_CLOSE, j, 0, 0, 0); for (int t = 0; t < 100 && s_ntabs == antes; t++) thread_sleep(50); }
}
static void bc_hilo(void *arg)
{
    (void)arg; struct wb o = {0}, tab = {0}, cab = {0}; const char *a = s_bc_arg; int n0 = 1, n1 = 9, van = 0; struct wn_resp rs; int hay = 0;
    while (*a == ' ') a++;
    if (*a >= '1' && *a <= '9') { n0 = n1 = *a++ - '0'; if (*a == '-' && a[1] >= '1' && a[1] <= '9') { n1 = a[1] - '0'; a += 2; } while (*a == ' ') a++; }
    gui_open_web(); for (int k = 0; k < 200 && (!s_inited || !s_pg || !s_worker_up); k++) thread_sleep(50);
    if (*a) {                                                         /* otra lista: un renglon por encargo, con el nivel delante; de un archivo o de una direccion */
        struct wn_req rq; memset(&rq, 0, sizeof rq); memset(&rs, 0, sizeof rs); rq.url = a; rq.timeout_ms = 15000;
        if (*a == '/') { uint32_t l = 0; char *d = vfs_read_alloc(a, &l); if (d) { rs.body = d; rs.len = l; hay = 1; } }
        else hay = wn_fetch(&rq, &rs) == 0 && rs.status == 200 && rs.body;
        if (!hay) { kprint("navegador banco: no se pudo leer la lista\n"); clip_toast_ms("No se pudo leer esa lista de encargos", 5000); s_bc_vivo = 0; return; }
    }
    { struct rtc_time h; hora_local(&h); char f[40]; na_hoy(f, sizeof f, h.year, h.month, h.day); wb_add(&cab, "Banco de navegaci\303\263n aut\303\263noma de SOMA\n"); wb_add(&cab, f); wb_add(&cab, "\n\n"); }
    int tot = (int)(sizeof BC_LISTA / sizeof BC_LISTA[0]); const char *l = hay ? rs.body : 0, *fin = hay ? rs.body + rs.len : 0;
    for (int i = 0; !s_bc_para && (hay ? l < fin : i < tot); i++) {
        static char q[600]; int nv; if (hay) { const char *f = l; while (f < fin && *f != '\n') f++; uint32_t k = 0; nv = *l >= '1' && *l <= '9' ? *l - '0' : 1; const char *s = l; while (s < f && (*s == ' ' || (*s >= '0' && *s <= '9'))) s++; while (s < f && k + 1 < sizeof q) q[k++] = *s++; q[k] = 0; l = f + 1; if (!k) continue; }
        else { nv = BC_LISTA[i].nivel; wu_copy(q, BC_LISTA[i].q, sizeof q); }
        if (nv < n0 || nv > n1) continue;
        van++; bc_uno(&o, &tab, nv, q);
        struct wb t = {0}; wb_addn(&t, cab.p, cab.len); if (tab.p) wb_addn(&t, tab.p, tab.len); if (o.p) wb_addn(&t, o.p, o.len);      /* tras cada uno: si se apaga a medias, queda lo hecho */
        if (t.p && vfs_write(BC_ARCHIVO, t.p, t.len) < 0) kprint(o.p ? o.p : "");
        wb_free(&t); wb_free(&o); memset(&o, 0, sizeof o); s_bc_n = van;
        if (s_bc.toca) break;
    }
    if (hay) { if (*a == '/') kfree(rs.body); else wn_free(&rs); }
    kprint("navegador banco: "); kprint_dec((uint32_t)van); kprint(" encargos; guardado en " BC_ARCHIVO "\n"); clip_toast_ms("Banco acabado: el informe est\303\241 en Descargas (banco_navegador.txt)", 6000);
    wb_free(&o); wb_free(&tab); wb_free(&cab); s_bc_vivo = 0;
}
int browser_banco(const char *args)                                   /* 1 = en marcha, 2 = parando, 0 = ocupado o nada que parar, -1 = sin hilos */
{
    while (args && *args == ' ') args++;
    if (args && wu_streq(args, "para")) { if (!s_bc_vivo) return 0; s_bc_para = 1; ag_parar(); return 2; }
    if (s_bc_vivo || s_ag_on) return 0;
    s_bc_vivo = 1; s_bc_para = 0; wu_copy(s_bc_arg, args ? args : "", sizeof s_bc_arg); struct tcb *t = thread_create("navegador_banco", bc_hilo, 0); if (!t) { s_bc_vivo = 0; return -1; }
    thread_set_owner(t, ACCT_WEB); return 1;
}
