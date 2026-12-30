/* gui_iconos.c: el catalogo de aplicaciones (her_dock_items), sus iconos vectoriales, el tamano y sitio con que nace una ventana y
 * la lectura de la hora, la bateria, la red y el volumen para la barra.
 * SOMA_234_GUI_PARTIDO: NO se compila por separado. Lo incluye src/ui/gui.c en su sitio (una sola unidad de
 * compilacion: comparte el estado del escritorio con gui.c, y el nucleo compilado sale identico).
 * SOMA_491_LIMPIEZA: fuera lo del escritorio clasico (iconos en orbita y su rejilla, arrastrarlos, los botones de apagar, el cuadro
 * de estado arrastrable y la orbita de las ventanas apartadas). El orden de her_dock_items no cambia: su etiqueta es la clave que
 * usa el catalogo de Horizonte (horizonte_catalogo.h). */
#define HER_DOCK_ITEM_COUNT 44     /* cada aplicacion nueva va al final (SOMA_1411_NEOGEO_ESTUDIO fue la ultima) */

struct her_dock_item {
    int icon;
    uint32_t color;
    const char *label;
    enum app_mode app;
};

static const struct her_dock_item her_dock_items[HER_DOCK_ITEM_COUNT] = {
    { ICON_AGENT,    0x00E0F2FE,  "SOMA",    APP_AGENT_CHAT },      /* Blanco plasma estelar */
    { ICON_TERMINAL, 0x0038BDF8,  "TERM",    APP_TERMINAL_SHELL },  /* Cian radiación */
    { ICON_BROWSER,  0x0060A5FA,  "WEB",     APP_WEB_BROWSER },     /* Azul fotónico */
    { ICON_FILES,    0x0094A3B8,  "FILES",   APP_FILE_MANAGER },    /* Titanio frío */
    { ICON_IMAGE,    0x00A78BFA,  "IMG",     APP_IMAGE_VIEWER },    /* Nebulosa cuántica */
    { ICON_NOTES,    0x00CBD5E1,  "NOTES",   APP_NOTEPAD },         /* Acero claro / Cristal */
    { ICON_MEMORY,   0x00818CF8,  "MEM",     APP_AGENT_MEMORY },    /* Zafiro sináptico */
    { ICON_LAYOUT,   0x0038BDF8,  "LAYOUT",  APP_LAYOUT },          /* Cian polar */
    { ICON_CODER,    0x0000FF88,  "CODER",   APP_CODER_APP },
    { ICON_PAINT,    0x00F59E0B,  "PAINT",   APP_PAINT },           /* Ámbar / Pintura */
    { ICON_AGENTS,   0x00BAE6FD,  "AGENTES", APP_AGENTS },          /* Éter orbital */
    { ICON_MEDIA,    0x00FB7185,  "MEDIA",   APP_MEDIA },           /* Rosa estelar: pulsar */
    { ICON_PDF,      0x00F87171,  "PDF",     APP_PDF },             /* PARCHE 088: lector de PDF */
    { ICON_MONITOR,  0x0034D399,  "MONITOR", APP_SYSMON },          /* PARCHE 089: monitor del sistema */
    { ICON_MIC,      0x00F87171,  "GRABAR",  APP_RECORDER },        /* SOMA_177_T480S: grabadora de sonido */
    { ICON_CAM,      0x0038BDF8,  "CAMARA",  APP_CAMERA },          /* SOMA_178_T480S: camara web */
    { ICON_SCR,      0x00A78BFA,  "CAPTURA", APP_CAPTURE },         /* SOMA_179_T480S: captura de pantalla */
    { ICON_SETTINGS, 0x0094A3B8,  "AJUSTES", APP_SETTINGS },        /* PARCHE 085: engranaje */
    { ICON_YOUTUBE,  0x00FF4444,  "YOUTUBE", APP_YOUTUBE },         /* SOMA_250_YOUTUBE: videos de YouTube */
    { ICON_AGENDA,   0x0034D399,  "AGENDA",  APP_AGENDA },          /* SOMA_272_AGENDA: calendario */
    { ICON_CORREO,   0x0022D3EE,  "CORREO",  APP_CORREO },          /* SOMA_295_CORREO: correo electronico */
    { ICON_DISCOS,   0x00F59E0B,  "DISCOS",  APP_DISCOS },          /* SOMA_331_DISCOS: discos y particiones (al final: no mueve las posiciones guardadas) */
    { ICON_NOTICIAS, 0x00E2E8F0,  "NOTICIAS", APP_NOTICIAS },       /* SOMA_337_NOTICIAS: noticias (al final) */
    { ICON_CONTACTOS, 0x00F472B6, "CONTACTOS", APP_CONTACTOS },     /* SOMA_357_CONTACTOS: libreta de contactos (al final, junto al calendario) */
    { ICON_HOJA,     0x0022C55E,  "HOJA",    APP_HOJA },            /* SOMA_359_HOJA_VENTANA: hoja de calculo (al final) */
    { ICON_DOCUMENTO, 0x003B82F6, "TEXTOS",  APP_DOCUMENTO },       /* SOMA_368_DOCUMENTOS: procesador de textos (al final, bajo la hoja) */
    { ICON_SSH,      0x0010B981,  "SSH",     APP_SSH },             /* SOMA_370_SSH: terminal SSH (al final, con la red) */
    { ICON_VPN,      0x0022C55E,  "VPN",     APP_VPN },             /* SOMA_371_VPN: escudo con candado (al final) */
    { ICON_MEGADRIVE, 0x00E11D48, "CONSOLAS", APP_MEGADRIVE },    /* SOMA_372_MEGADRIVE: un mando (al final) */
    { ICON_CALCULADORA, 0x00FACC15, "CALCULADORA", APP_CALCULADORA }, /* SOMA_373_MATEMATICO: la calculadora (al final) */
    { ICON_PRIMEROS, 0x0038BDF8,  "ASISTENTE", APP_PRIMEROS },      /* SOMA_406_ASISTENTE: vuelve a abrir los primeros pasos (al final) */
    { ICON_MINERO,   0x00FB923C,  "MINERO",  APP_MINERO },          /* SOMA_415_MINERO: un pico sobre un disco (al final) */
    { ICON_RED,      0x0038BDF8,  "RED",     APP_RED },             /* SOMA_437_RED: mapa de la red local (al final) */
    { ICON_WIKI,     0x00E5E7EB,  "WIKI",    APP_WIKI },            /* SOMA_438_WIKIPEDIA: la Wikipedia sin conexion (al final) */
    { ICON_PARTITURA, 0x00A78BFA, "PARTITURAS", APP_PARTITURA },   /* SOMA_451_PARTITURAS: editor de partituras (al final) */
    { ICON_COMPRESOR, 0x00F59E0B, "COMPRESOR", APP_COMPRESOR },    /* SOMA_460_COMPRESOR: comprimir y descomprimir (al final) */
    { ICON_MONTAJE,  0x00F472B6,  "MONTAJE", APP_MONTAJE },         /* SOMA_624_MONTAJE_APP: el editor de video */
    { ICON_PRESENTA, 0x00FB923C,  "PRESENTA", APP_PRESENTA },       /* SOMA_633_PRES_VENTANA: Presentaciones (al final) */
    { ICON_DESCARGAS, 0x0038BDF8, "DESCARGAS", APP_DESCARGAS },    /* SOMA_733_GESTOR_DESCARGAS: el Gestor de descargas (al final) */
    { ICON_MODELADO, 0x00FFA033,  "MODELADO", APP_MODELADO },      /* SOMA_813_MODELADO_3D: Modelado 3D (al final) */
    { ICON_OBSERVATORIO, 0x0038BDF8, "OBSERVA", APP_OBSERVATORIO },   /* SOMA_1065_OBS_APP: el Observatorio */
    { ICON_SOMAPC, 0x0034D399, "SOMAPC", APP_SOMAPC },   /* SOMA_1203_PC_VENTANA: SOMA PC */
    { ICON_SOMAMAC, 0x00E8DFC4, "SOMAMAC", APP_SOMAMAC },   /* SOMA_1224_MAC_VENTANA: SOMA MAC */
    { ICON_NEOEST, 0x00F5B83D, "CREAJUEGOS", APP_NEOEST },   /* SOMA_1411_NEOGEO_ESTUDIO: Crear juegos */
};

/* SOMA_491_LIMPIEZA: el tamano con que nace una ventana sigue la medida de siempre (antes, el radio de la orbita de los iconos);
 * hz_encaja (gui_horizonte.c) la ajusta despues al area util. */
static int32_t her_win_margen_x(uint32_t cur_w)
{
    int32_t r = (int32_t)(cur_w * 23u / 100u);
    int32_t cap = (int32_t)(cur_w / 2u) - 36;
    if (cap < 40) cap = 40;
    if (r > 280) r = 280;
    if (r > cap) r = cap;
    if (r < 110 && cap >= 110) r = 110;
    if (r > cap) r = cap;
    return r;
}

/* el ancho y el alto iniciales de una ventana (her_win_w/h) */
static void her_win_tam_inicial(uint32_t cur_w, uint32_t cur_h)
{
    int32_t min_w = (cur_w < 900u) ? 180 : ((cur_w < 1200u) ? 220 : HER_MIN_W);
    int32_t max_w = (int32_t)(cur_w / 2u) - her_win_margen_x(cur_w) - 60;
    int32_t avail_w = (int32_t)cur_w - 32;
    int32_t max_h = (int32_t)cur_h - 48;
    if (max_w < min_w) max_w = min_w;
    if (max_w > avail_w) max_w = avail_w;
    if (max_h < HER_MIN_H) max_h = HER_MIN_H;
    if (her_win_w < (uint32_t)min_w || her_win_w > (uint32_t)max_w)
        her_win_w = (uint32_t)max_w;
    if (her_win_h < HER_MIN_H || her_win_h > (uint32_t)max_h)
        her_win_h = (uint32_t)max_h;
}

/* la ventana inicial del escritorio, en una esquina */
static void her_win_esquina(uint32_t cur_w, uint32_t cur_h, int corner)
{
    her_win_tam_inicial(cur_w, cur_h);
    her_win_x = ((corner & 1) == 0 || cur_w <= her_win_w + 32u)
              ? 16u : cur_w - her_win_w - 16u;
    her_win_y = ((corner & 2) == 0 || cur_h <= her_win_h + 48u)
              ? 32u : cur_h - her_win_h - 16u;
}

/* SOMA VECTOR ICONS PATCH v1: iconos vectoriales suavizados, sin recuadro. */


/* Geometria en una rejilla de diseno de 64x64 unidades.
 * X, Y llegan en 1/16 de unidad; los parametros de forma, en unidades. */
static int32_t ic_abs(int32_t v) { return v < 0 ? -v : v; }

static int32_t ic_circ(int32_t X, int32_t Y, int cx, int cy, int r)
{
    int32_t dx = X - cx * 16, dy = Y - cy * 16;
    return (int32_t)her_isqrt((uint32_t)(dx * dx + dy * dy)) - r * 16;
}

static int32_t ic_rbox(int32_t X, int32_t Y, int cx, int cy, int hw, int hh, int r)
{
    int32_t dx = ic_abs(X - cx * 16), dy = ic_abs(Y - cy * 16);
    int32_t qx = dx - (hw - r) * 16, qy = dy - (hh - r) * 16;
    int32_t ox = qx > 0 ? qx : 0, oy = qy > 0 ? qy : 0;
    int32_t inner = qx > qy ? qx : qy;
    if (inner > 0) inner = 0;
    return (int32_t)her_isqrt((uint32_t)(ox * ox + oy * oy)) + inner - r * 16;
}

/* Capsula entre (ax,ay) y (bx,by); hw16 = medio grosor en 1/16 de unidad. */
static int32_t ic_seg(int32_t X, int32_t Y, int ax, int ay, int bx, int by, int hw16)
{
    int32_t px = X - ax * 16, py = Y - ay * 16;
    int32_t vx = (bx - ax) * 16, vy = (by - ay) * 16;
    int32_t l2 = vx * vx + vy * vy;
    int32_t t = l2 ? (px * vx + py * vy) * 256 / l2 : 0;
    if (t < 0) t = 0;
    if (t > 256) t = 256;
    int32_t hx = px - vx * t / 256, hy = py - vy * t / 256;
    return (int32_t)her_isqrt((uint32_t)(hx * hx + hy * hy)) - hw16;
}

static int32_t ic_ell(int32_t X, int32_t Y, int cx, int cy, int rx, int ry)
{
    int32_t dx = (X - cx * 16) * ry / rx, dy = Y - cy * 16;
    int32_t d = (int32_t)her_isqrt((uint32_t)(dx * dx + dy * dy)) - ry * 16;
    return d * rx / ry;
}

#define IC_RING(d, h) (ic_abs(d) - (h))
#define IC_M(v) do { int32_t _v = (v); if (_v < m) m = _v; } while (0)
#define IC_A(v) do { int32_t _v = (v); if (_v < a) a = _v; } while (0)

/* Distancia con signo al trazo principal (dm) y al acento (da). */
static void her_icon_dist(int icon, int32_t X, int32_t Y, int32_t *dm, int32_t *da)
{
    int32_t m = 1 << 20, a = 1 << 20;
    switch (icon) {
    case ICON_CODER:
        IC_M(ic_seg(X, Y, 22, 20, 14, 32, 22));
        IC_M(ic_seg(X, Y, 14, 32, 22, 44, 22));
        IC_M(ic_seg(X, Y, 42, 20, 50, 32, 22));
        IC_M(ic_seg(X, Y, 50, 32, 42, 44, 22));
        IC_A(ic_seg(X, Y, 35, 17, 29, 47, 20));
        break;
    case ICON_AGENT:
        IC_M(IC_RING(ic_circ(X, Y, 32, 32, 20), 24));
        IC_A(ic_circ(X, Y, 32, 32, 9));
        IC_M(ic_circ(X, Y, 46, 18, 3));
        break;
    case ICON_TERMINAL:
        IC_M(IC_RING(ic_rbox(X, Y, 32, 32, 22, 17, 6), 24));
        IC_A(ic_seg(X, Y, 20, 26, 28, 32, 28));
        IC_A(ic_seg(X, Y, 28, 32, 20, 38, 28));
        IC_A(ic_seg(X, Y, 33, 39, 44, 39, 28));
        break;
    case ICON_BROWSER:
        IC_M(IC_RING(ic_circ(X, Y, 32, 32, 20), 24));
        IC_M(IC_RING(ic_ell(X, Y, 32, 32, 9, 20), 20));
        IC_A(ic_seg(X, Y, 12, 32, 52, 32, 20));
        break;
    case ICON_FILES:
        IC_M(IC_RING(ic_rbox(X, Y, 32, 35, 22, 15, 5), 24));
        IC_A(ic_rbox(X, Y, 19, 19, 10, 4, 2));
        IC_A(ic_seg(X, Y, 22, 36, 42, 36, 20));
        break;
    case ICON_IMAGE:
        IC_M(IC_RING(ic_rbox(X, Y, 32, 32, 22, 18, 6), 24));
        IC_A(ic_circ(X, Y, 43, 24, 4));
        IC_M(ic_seg(X, Y, 15, 44, 25, 33, 24));
        IC_M(ic_seg(X, Y, 25, 33, 33, 41, 24));
        IC_M(ic_seg(X, Y, 33, 41, 40, 35, 24));
        IC_M(ic_seg(X, Y, 40, 35, 49, 44, 24));
        break;
    case ICON_NOTES:
        IC_M(IC_RING(ic_rbox(X, Y, 32, 32, 16, 22, 5), 24));
        IC_A(ic_seg(X, Y, 24, 23, 40, 23, 20));
        IC_A(ic_seg(X, Y, 24, 31, 40, 31, 20));
        IC_A(ic_seg(X, Y, 24, 39, 34, 39, 20));
        break;
    case ICON_MEMORY:
        IC_A(ic_circ(X, Y, 32, 17, 6));
        IC_M(ic_seg(X, Y, 32, 23, 16, 42, 20));
        IC_M(ic_seg(X, Y, 32, 23, 32, 42, 20));
        IC_M(ic_seg(X, Y, 32, 23, 48, 42, 20));
        IC_M(IC_RING(ic_circ(X, Y, 16, 46, 5), 20));
        IC_M(IC_RING(ic_circ(X, Y, 32, 46, 5), 20));
        IC_M(IC_RING(ic_circ(X, Y, 48, 46, 5), 20));
        break;
    case ICON_LAYOUT:
        IC_M(IC_RING(ic_rbox(X, Y, 21, 32, 10, 20, 3), 20));
        IC_M(IC_RING(ic_rbox(X, Y, 43, 23, 10, 10, 3), 20));
        IC_A(ic_rbox(X, Y, 43, 45, 10, 6, 3));
        break;
    case ICON_MEDIA:
        IC_M(IC_RING(ic_rbox(X, Y, 32, 32, 24, 18, 6), 24));
        IC_A(ic_seg(X, Y, 27, 24, 27, 40, 28));
        IC_A(ic_seg(X, Y, 27, 24, 41, 32, 28));
        IC_A(ic_seg(X, Y, 27, 40, 41, 32, 28));
        IC_A(ic_circ(X, Y, 31, 32, 5));
        break;
    case ICON_PAINT:
        IC_M(IC_RING(ic_circ(X, Y, 30, 32, 18), 24));
        IC_A(ic_circ(X, Y, 24, 25, 4));
        IC_A(ic_circ(X, Y, 36, 23, 4));
        IC_A(ic_circ(X, Y, 42, 33, 4));
        IC_M(ic_circ(X, Y, 25, 40, 4));
        IC_A(ic_seg(X, Y, 44, 16, 52, 8, 20));
        break;
    case ICON_MIC:                                       /* SOMA_177_T480S: microfono de pie */
        IC_M(IC_RING(ic_rbox(X, Y, 32, 24, 8, 14, 8), 22));
        IC_A(ic_rbox(X, Y, 32, 22, 3, 7, 3));
        IC_M(ic_seg(X, Y, 19, 30, 19, 34, 20)); IC_M(ic_seg(X, Y, 45, 30, 45, 34, 20));
        IC_M(ic_seg(X, Y, 19, 34, 24, 42, 20)); IC_M(ic_seg(X, Y, 45, 34, 40, 42, 20));
        IC_M(ic_seg(X, Y, 24, 42, 40, 42, 20));
        IC_M(ic_seg(X, Y, 32, 42, 32, 52, 22)); IC_M(ic_seg(X, Y, 23, 52, 41, 52, 22));
        break;
    case ICON_CAM:                                       /* SOMA_178_T480S: camara con objetivo */
        IC_M(IC_RING(ic_rbox(X, Y, 32, 36, 22, 14, 6), 22));
        IC_M(ic_seg(X, Y, 22, 21, 42, 21, 20)); IC_M(ic_seg(X, Y, 22, 21, 19, 25, 18)); IC_M(ic_seg(X, Y, 42, 21, 45, 25, 18));
        IC_M(IC_RING(ic_circ(X, Y, 32, 36, 9), 22));
        IC_A(ic_circ(X, Y, 32, 36, 4));
        IC_A(ic_circ(X, Y, 47, 29, 2));
        break;
    case ICON_SCR:                                       /* SOMA_179_T480S: pantalla con marco de captura y punto de grabacion */
        IC_M(ic_seg(X, Y, 14, 22, 14, 14, 20)); IC_M(ic_seg(X, Y, 14, 14, 22, 14, 20)); IC_M(ic_seg(X, Y, 42, 14, 50, 14, 20)); IC_M(ic_seg(X, Y, 50, 14, 50, 22, 20));
        IC_M(ic_seg(X, Y, 14, 42, 14, 50, 20)); IC_M(ic_seg(X, Y, 14, 50, 22, 50, 20)); IC_M(ic_seg(X, Y, 42, 50, 50, 50, 20)); IC_M(ic_seg(X, Y, 50, 42, 50, 50, 20));
        IC_A(ic_circ(X, Y, 32, 32, 8));
        break;
    case ICON_YOUTUBE:                                   /* SOMA_250_YOUTUBE: placa redondeada llena con el triangulo de reproducir */
        IC_M(ic_rbox(X, Y, 32, 32, 25, 18, 9));
        IC_A(ic_seg(X, Y, 28, 25, 28, 39, 26)); IC_A(ic_seg(X, Y, 28, 25, 40, 32, 26)); IC_A(ic_seg(X, Y, 28, 39, 40, 32, 26));
        IC_A(ic_circ(X, Y, 32, 32, 5));
        break;
    case ICON_CORREO:                                    /* SOMA_295_CORREO: sobre con la solapa y un destello de IA */
        IC_M(ic_seg(X, Y, 12, 20, 52, 20, 20)); IC_M(ic_seg(X, Y, 52, 20, 52, 46, 20)); IC_M(ic_seg(X, Y, 52, 46, 12, 46, 20)); IC_M(ic_seg(X, Y, 12, 46, 12, 20, 20));
        IC_M(ic_seg(X, Y, 13, 21, 32, 35, 18)); IC_M(ic_seg(X, Y, 51, 21, 32, 35, 18));
        IC_A(ic_circ(X, Y, 50, 15, 5));
        break;
    case ICON_AGENDA:                                    /* SOMA_272_AGENDA: hoja de calendario con anillas y dos dias marcados */
        IC_M(ic_seg(X, Y, 14, 18, 50, 18, 20)); IC_M(ic_seg(X, Y, 50, 18, 50, 52, 20)); IC_M(ic_seg(X, Y, 50, 52, 14, 52, 20)); IC_M(ic_seg(X, Y, 14, 52, 14, 18, 20));
        IC_M(ic_seg(X, Y, 14, 28, 50, 28, 18)); IC_M(ic_seg(X, Y, 23, 12, 23, 22, 20)); IC_M(ic_seg(X, Y, 41, 12, 41, 22, 20));
        IC_A(ic_circ(X, Y, 24, 40, 4)); IC_A(ic_circ(X, Y, 38, 40, 4));
        break;
    case ICON_CONTACTOS:                                 /* SOMA_357_CONTACTOS: ficha con una persona (cabeza y hombros) y renglones */
        IC_M(ic_seg(X, Y, 12, 14, 52, 14, 20)); IC_M(ic_seg(X, Y, 52, 14, 52, 50, 20)); IC_M(ic_seg(X, Y, 52, 50, 12, 50, 20)); IC_M(ic_seg(X, Y, 12, 50, 12, 14, 20));
        IC_A(ic_circ(X, Y, 26, 27, 5)); IC_A(ic_seg(X, Y, 19, 42, 33, 42, 24));
        IC_M(ic_seg(X, Y, 38, 26, 46, 26, 14)); IC_M(ic_seg(X, Y, 38, 33, 46, 33, 14)); IC_M(ic_seg(X, Y, 38, 40, 44, 40, 14));
        break;
    case ICON_MONTAJE:                                   /* SOMA_624_MONTAJE_APP: una claqueta sobre una tira de pelicula */
        IC_M(ic_seg(X, Y, 10, 26, 54, 26, 20)); IC_M(ic_seg(X, Y, 54, 26, 54, 52, 20)); IC_M(ic_seg(X, Y, 54, 52, 10, 52, 20)); IC_M(ic_seg(X, Y, 10, 52, 10, 26, 20));
        IC_M(ic_seg(X, Y, 10, 24, 50, 12, 20)); IC_A(ic_seg(X, Y, 20, 21, 26, 26, 14)); IC_A(ic_seg(X, Y, 32, 17, 38, 23, 14)); IC_A(ic_seg(X, Y, 44, 13, 50, 19, 14));
        IC_A(ic_seg(X, Y, 28, 33, 28, 45, 16)); IC_A(ic_seg(X, Y, 28, 33, 38, 39, 16)); IC_A(ic_seg(X, Y, 28, 45, 38, 39, 16));
        break;
    case ICON_MODELADO:                                  /* SOMA_813_MODELADO_3D: un cubo en perspectiva con su vertice de delante resaltado */
        IC_M(ic_seg(X, Y, 32, 10, 52, 21, 20)); IC_M(ic_seg(X, Y, 52, 21, 32, 32, 20)); IC_M(ic_seg(X, Y, 32, 32, 12, 21, 20)); IC_M(ic_seg(X, Y, 12, 21, 32, 10, 20));
        IC_M(ic_seg(X, Y, 12, 21, 12, 43, 20)); IC_M(ic_seg(X, Y, 52, 21, 52, 43, 20)); IC_M(ic_seg(X, Y, 32, 32, 32, 54, 20));
        IC_M(ic_seg(X, Y, 12, 43, 32, 54, 20)); IC_M(ic_seg(X, Y, 52, 43, 32, 54, 20));
        IC_A(ic_circ(X, Y, 32, 32, 5));
        break;
    case ICON_SOMAPC:                                    /* SOMA_1203_PC_VENTANA: un monitor sobre su caja, con el cursor y la disquetera */
        IC_M(ic_seg(X, Y, 14, 12, 50, 12, 20)); IC_M(ic_seg(X, Y, 14, 38, 50, 38, 20)); IC_M(ic_seg(X, Y, 14, 12, 14, 38, 20)); IC_M(ic_seg(X, Y, 50, 12, 50, 38, 20));
        IC_M(ic_seg(X, Y, 10, 46, 54, 46, 20)); IC_M(ic_seg(X, Y, 10, 55, 54, 55, 20)); IC_M(ic_seg(X, Y, 10, 46, 10, 55, 20)); IC_M(ic_seg(X, Y, 54, 46, 54, 55, 20));
        IC_A(ic_seg(X, Y, 21, 20, 26, 25, 20)); IC_A(ic_seg(X, Y, 26, 25, 21, 30, 20)); IC_A(ic_seg(X, Y, 30, 30, 37, 30, 20)); IC_A(ic_seg(X, Y, 36, 50, 47, 50, 16));
        break;
    case ICON_SOMAMAC:                                   /* SOMA_1224_MAC_VENTANA: SOMA MAC: un ordenador de una pieza, con su pantalla y su ranura */
        IC_M(ic_seg(X, Y, 15, 8, 49, 8, 20)); IC_M(ic_seg(X, Y, 49, 8, 49, 52, 20)); IC_M(ic_seg(X, Y, 49, 52, 15, 52, 20)); IC_M(ic_seg(X, Y, 15, 52, 15, 8, 20)); IC_M(ic_seg(X, Y, 20, 57, 44, 57, 20));
        IC_A(ic_seg(X, Y, 21, 15, 43, 15, 18)); IC_A(ic_seg(X, Y, 43, 15, 43, 32, 18)); IC_A(ic_seg(X, Y, 43, 32, 21, 32, 18)); IC_A(ic_seg(X, Y, 21, 32, 21, 15, 18)); IC_A(ic_seg(X, Y, 32, 43, 43, 43, 18));
        break;
    case ICON_NEOEST:                                    /* SOMA_1411_NEOGEO_ESTUDIO: un mando de cruceta y botones, con un lapiz encima */
        IC_M(ic_seg(X, Y, 10, 26, 54, 26, 20)); IC_M(ic_seg(X, Y, 54, 26, 58, 48, 20)); IC_M(ic_seg(X, Y, 58, 48, 44, 44, 20)); IC_M(ic_seg(X, Y, 44, 44, 20, 44, 20)); IC_M(ic_seg(X, Y, 20, 44, 6, 48, 20)); IC_M(ic_seg(X, Y, 6, 48, 10, 26, 20));
        IC_M(ic_seg(X, Y, 20, 30, 20, 39, 16)); IC_M(ic_seg(X, Y, 15, 35, 25, 35, 16)); IC_A(ic_circ(X, Y, 42, 37, 3)); IC_A(ic_circ(X, Y, 49, 33, 3));
        IC_A(ic_seg(X, Y, 27, 20, 41, 6, 26)); IC_A(ic_seg(X, Y, 24, 23, 27, 20, 14));
        break;
    case ICON_OBSERVATORIO:                              /* SOMA_1065_OBS_APP: un radar: dos anillos, el barrido y dos emisores */
        IC_M(ic_circ(X, Y, 32, 32, 22)); IC_M(ic_circ(X, Y, 32, 32, 11));
        IC_A(ic_seg(X, Y, 32, 32, 47, 17, 20)); IC_A(ic_circ(X, Y, 22, 40, 3)); IC_A(ic_circ(X, Y, 44, 38, 3));
        break;
    case ICON_DESCARGAS:                                 /* SOMA_733_GESTOR_DESCARGAS: una flecha que baja a una bandeja */
        IC_A(ic_seg(X, Y, 32, 8, 32, 38, 22)); IC_A(ic_seg(X, Y, 20, 28, 32, 40, 22)); IC_A(ic_seg(X, Y, 44, 28, 32, 40, 22));
        IC_M(ic_seg(X, Y, 10, 40, 10, 54, 20)); IC_M(ic_seg(X, Y, 10, 54, 54, 54, 20)); IC_M(ic_seg(X, Y, 54, 54, 54, 40, 20));
        break;
    case ICON_PRESENTA:                                  /* SOMA_633_PRES_VENTANA: una pantalla sobre su pie con unas barras y una linea que sube */
        IC_M(ic_seg(X, Y, 10, 14, 54, 14, 20)); IC_M(ic_seg(X, Y, 54, 14, 54, 44, 20)); IC_M(ic_seg(X, Y, 54, 44, 10, 44, 20)); IC_M(ic_seg(X, Y, 10, 44, 10, 14, 20));
        IC_M(ic_seg(X, Y, 32, 44, 32, 52, 18)); IC_M(ic_seg(X, Y, 24, 54, 40, 54, 18));
        IC_A(ic_seg(X, Y, 18, 38, 18, 32, 22)); IC_A(ic_seg(X, Y, 26, 38, 26, 27, 22)); IC_A(ic_seg(X, Y, 34, 38, 34, 30, 22)); IC_A(ic_seg(X, Y, 42, 38, 46, 22, 16));
        break;
    case ICON_COMPRESOR:                                 /* SOMA_460_COMPRESOR: una caja cerrada con una cremallera en medio */
        IC_M(ic_seg(X, Y, 12, 20, 52, 20, 20)); IC_M(ic_seg(X, Y, 52, 20, 52, 52, 20)); IC_M(ic_seg(X, Y, 52, 52, 12, 52, 20)); IC_M(ic_seg(X, Y, 12, 52, 12, 20, 20));
        IC_M(ic_seg(X, Y, 12, 20, 18, 11, 18)); IC_M(ic_seg(X, Y, 18, 11, 46, 11, 18)); IC_M(ic_seg(X, Y, 46, 11, 52, 20, 18));
        IC_A(ic_seg(X, Y, 32, 21, 32, 51, 14)); IC_A(ic_seg(X, Y, 28, 25, 36, 25, 12)); IC_A(ic_seg(X, Y, 28, 31, 36, 31, 12)); IC_A(ic_seg(X, Y, 28, 37, 36, 37, 12));
        IC_A(ic_circ(X, Y, 32, 45, 4));
        break;
    case ICON_PARTITURA:                                 /* SOMA_451_PARTITURAS: dos corcheas unidas sobre un pentagrama */
        IC_M(ic_seg(X, Y, 8, 22, 56, 22, 12)); IC_M(ic_seg(X, Y, 8, 32, 56, 32, 12)); IC_M(ic_seg(X, Y, 8, 42, 56, 42, 12));
        IC_A(ic_circ(X, Y, 21, 46, 6)); IC_A(ic_circ(X, Y, 43, 41, 6));
        IC_M(ic_seg(X, Y, 26, 46, 26, 15, 20)); IC_M(ic_seg(X, Y, 48, 41, 48, 10, 20)); IC_M(ic_seg(X, Y, 26, 15, 48, 10, 30));
        break;
    case ICON_WIKI:                                      /* SOMA_438_WIKIPEDIA: un globo terraqueo (la esfera de piezas) */
        IC_M(ic_circ(X, Y, 32, 32, 20)); IC_M(ic_seg(X, Y, 12, 32, 52, 32, 18)); IC_M(ic_seg(X, Y, 32, 12, 32, 52, 18));
        IC_M(ic_seg(X, Y, 16, 22, 48, 22, 16)); IC_M(ic_seg(X, Y, 16, 42, 48, 42, 16));
        IC_A(ic_circ(X, Y, 32, 32, 8));
        break;
    case ICON_RED:                                       /* SOMA_437_RED: un nodo central unido a cuatro equipos */
        IC_M(ic_seg(X, Y, 32, 32, 14, 16, 22)); IC_M(ic_seg(X, Y, 32, 32, 50, 16, 22)); IC_M(ic_seg(X, Y, 32, 32, 14, 48, 22)); IC_M(ic_seg(X, Y, 32, 32, 50, 48, 22));
        IC_M(ic_circ(X, Y, 14, 16, 5)); IC_M(ic_circ(X, Y, 50, 16, 5)); IC_M(ic_circ(X, Y, 14, 48, 5)); IC_M(ic_circ(X, Y, 50, 48, 5));
        IC_A(ic_circ(X, Y, 32, 32, 8));
        break;
    case ICON_HOJA:                                      /* SOMA_359_HOJA_VENTANA: hoja con la fila de titulos y la rejilla */
        IC_M(ic_seg(X, Y, 12, 14, 52, 14, 20)); IC_M(ic_seg(X, Y, 52, 14, 52, 50, 20)); IC_M(ic_seg(X, Y, 52, 50, 12, 50, 20)); IC_M(ic_seg(X, Y, 12, 50, 12, 14, 20));
        IC_A(ic_seg(X, Y, 13, 21, 51, 21, 22));
        IC_M(ic_seg(X, Y, 25, 22, 25, 49, 14)); IC_M(ic_seg(X, Y, 38, 22, 38, 49, 14)); IC_M(ic_seg(X, Y, 13, 31, 51, 31, 14)); IC_M(ic_seg(X, Y, 13, 40, 51, 40, 14));
        IC_A(ic_circ(X, Y, 45, 44, 3));
        break;
    case ICON_DOCUMENTO:                                 /* SOMA_368_DOCUMENTOS: pagina con la esquina doblada, titulo y renglones (uno justificado) */
        IC_M(ic_seg(X, Y, 17, 11, 39, 11, 22)); IC_M(ic_seg(X, Y, 17, 11, 17, 53, 22)); IC_M(ic_seg(X, Y, 17, 53, 47, 53, 22));
        IC_M(ic_seg(X, Y, 47, 53, 47, 19, 22)); IC_M(ic_seg(X, Y, 39, 11, 47, 19, 22)); IC_M(ic_seg(X, Y, 39, 11, 39, 19, 18)); IC_M(ic_seg(X, Y, 39, 19, 47, 19, 18));
        IC_A(ic_seg(X, Y, 23, 23, 34, 23, 24));
        IC_M(ic_seg(X, Y, 23, 31, 41, 31, 14)); IC_M(ic_seg(X, Y, 23, 37, 41, 37, 14)); IC_M(ic_seg(X, Y, 23, 43, 35, 43, 14));
        break;
    case ICON_PRIMEROS:                                  /* SOMA_406_ASISTENTE: una lista con tres pasos marcados y una estrella */
        IC_M(ic_seg(X, Y, 14, 12, 42, 12, 20)); IC_M(ic_seg(X, Y, 42, 12, 42, 26, 20)); IC_M(ic_seg(X, Y, 14, 12, 14, 52, 20)); IC_M(ic_seg(X, Y, 14, 52, 36, 52, 20));
        IC_A(ic_seg(X, Y, 19, 21, 22, 24, 18)); IC_A(ic_seg(X, Y, 22, 24, 27, 18, 18)); IC_M(ic_seg(X, Y, 30, 21, 37, 21, 14));
        IC_A(ic_seg(X, Y, 19, 32, 22, 35, 18)); IC_A(ic_seg(X, Y, 22, 35, 27, 29, 18)); IC_M(ic_seg(X, Y, 30, 32, 36, 32, 14));
        IC_M(ic_circ(X, Y, 22, 44, 3)); IC_M(ic_seg(X, Y, 30, 44, 34, 44, 14));
        IC_A(ic_seg(X, Y, 46, 32, 46, 56, 20)); IC_A(ic_seg(X, Y, 34, 44, 58, 44, 20)); IC_A(ic_seg(X, Y, 38, 36, 54, 52, 16)); IC_A(ic_seg(X, Y, 54, 36, 38, 52, 16));
        break;
    case ICON_MINERO:                                    /* SOMA_415_MINERO: un disco con su luz y un pico encima (la cabeza, en acento) */
        IC_M(IC_RING(ic_rbox(X, Y, 32, 44, 21, 10, 5), 22));
        IC_M(ic_seg(X, Y, 18, 44, 34, 44, 14)); IC_A(ic_circ(X, Y, 44, 44, 3));
        IC_M(ic_seg(X, Y, 20, 32, 42, 12, 22));
        IC_A(ic_seg(X, Y, 28, 10, 40, 6, 22)); IC_A(ic_seg(X, Y, 40, 6, 52, 14, 22)); IC_A(ic_seg(X, Y, 52, 14, 54, 20, 18));
        break;
    case ICON_CALCULADORA:                               /* SOMA_373_MATEMATICO: cuerpo, pantalla y teclas (la de igual, en acento) */
        IC_M(ic_seg(X, Y, 18, 10, 46, 10, 20)); IC_M(ic_seg(X, Y, 46, 10, 46, 54, 20)); IC_M(ic_seg(X, Y, 46, 54, 18, 54, 20)); IC_M(ic_seg(X, Y, 18, 54, 18, 10, 20));
        IC_A(ic_seg(X, Y, 23, 17, 41, 17, 20)); IC_A(ic_seg(X, Y, 41, 17, 41, 24, 20)); IC_A(ic_seg(X, Y, 41, 24, 23, 24, 20)); IC_A(ic_seg(X, Y, 23, 24, 23, 17, 20));
        IC_M(ic_circ(X, Y, 25, 32, 2)); IC_M(ic_circ(X, Y, 32, 32, 2)); IC_M(ic_circ(X, Y, 39, 32, 2));
        IC_M(ic_circ(X, Y, 25, 39, 2)); IC_M(ic_circ(X, Y, 32, 39, 2)); IC_M(ic_circ(X, Y, 39, 39, 2));
        IC_M(ic_circ(X, Y, 25, 46, 2)); IC_M(ic_circ(X, Y, 32, 46, 2)); IC_A(ic_seg(X, Y, 37, 45, 41, 45, 18)); IC_A(ic_seg(X, Y, 37, 48, 41, 48, 18));
        break;
    case ICON_MEGADRIVE:                                 /* SOMA_372_MEGADRIVE: un mando: cuerpo, cruceta y tres botones */
        IC_M(ic_seg(X, Y, 12, 26, 52, 26, 20)); IC_M(ic_seg(X, Y, 52, 26, 56, 42, 20)); IC_M(ic_seg(X, Y, 56, 42, 46, 46, 20)); IC_M(ic_seg(X, Y, 46, 46, 40, 40, 20));
        IC_M(ic_seg(X, Y, 40, 40, 24, 40, 20)); IC_M(ic_seg(X, Y, 24, 40, 18, 46, 20)); IC_M(ic_seg(X, Y, 18, 46, 8, 42, 20)); IC_M(ic_seg(X, Y, 8, 42, 12, 26, 20));
        IC_A(ic_seg(X, Y, 15, 33, 25, 33, 18)); IC_A(ic_seg(X, Y, 20, 28, 20, 38, 18));
        IC_A(ic_circ(X, Y, 38, 34, 2)); IC_A(ic_circ(X, Y, 44, 31, 2)); IC_A(ic_circ(X, Y, 50, 29, 2));
        break;
    case ICON_VPN:                                       /* SOMA_371_VPN: escudo con un candado */
        IC_M(ic_seg(X, Y, 15, 13, 49, 13, 20)); IC_M(ic_seg(X, Y, 49, 13, 49, 31, 20)); IC_M(ic_seg(X, Y, 49, 31, 32, 54, 20));
        IC_M(ic_seg(X, Y, 32, 54, 15, 31, 20)); IC_M(ic_seg(X, Y, 15, 31, 15, 13, 20));
        IC_A(ic_seg(X, Y, 24, 32, 40, 32, 18)); IC_A(ic_seg(X, Y, 40, 32, 40, 43, 18)); IC_A(ic_seg(X, Y, 40, 43, 24, 43, 18)); IC_A(ic_seg(X, Y, 24, 43, 24, 32, 18));
        IC_A(ic_seg(X, Y, 27, 32, 27, 26, 16)); IC_A(ic_seg(X, Y, 27, 26, 32, 22, 16)); IC_A(ic_seg(X, Y, 32, 22, 37, 26, 16)); IC_A(ic_seg(X, Y, 37, 26, 37, 32, 16));
        break;
    case ICON_SSH:                                       /* SOMA_370_SSH: pantalla de terminal con el indicador ">_" */
        IC_M(ic_seg(X, Y, 10, 15, 54, 15, 20)); IC_M(ic_seg(X, Y, 54, 15, 54, 49, 20)); IC_M(ic_seg(X, Y, 54, 49, 10, 49, 20)); IC_M(ic_seg(X, Y, 10, 49, 10, 15, 20));
        IC_A(ic_seg(X, Y, 18, 25, 27, 32, 22)); IC_A(ic_seg(X, Y, 27, 32, 18, 39, 22)); IC_A(ic_seg(X, Y, 31, 40, 44, 40, 22));
        break;
    case ICON_NOTICIAS:                                  /* SOMA_337_NOTICIAS: hoja de periodico: titular, foto y columnas */
        IC_M(ic_seg(X, Y, 12, 14, 52, 14, 20)); IC_M(ic_seg(X, Y, 52, 14, 52, 50, 20)); IC_M(ic_seg(X, Y, 52, 50, 12, 50, 20)); IC_M(ic_seg(X, Y, 12, 50, 12, 14, 20));
        IC_A(ic_seg(X, Y, 18, 22, 46, 22, 22));
        IC_M(ic_seg(X, Y, 18, 31, 30, 31, 14)); IC_M(ic_seg(X, Y, 18, 37, 30, 37, 14)); IC_M(ic_seg(X, Y, 18, 43, 30, 43, 14));
        IC_A(ic_seg(X, Y, 36, 31, 46, 31, 14)); IC_A(ic_seg(X, Y, 46, 31, 46, 43, 14)); IC_A(ic_seg(X, Y, 46, 43, 36, 43, 14)); IC_A(ic_seg(X, Y, 36, 43, 36, 31, 14));
        break;
    case ICON_DISCOS:                                    /* SOMA_331_DISCOS: disco con su sector marcado y la luz */
        IC_M(ic_seg(X, Y, 12, 20, 52, 20, 20)); IC_M(ic_seg(X, Y, 52, 20, 52, 46, 20)); IC_M(ic_seg(X, Y, 52, 46, 12, 46, 20)); IC_M(ic_seg(X, Y, 12, 46, 12, 20, 20));
        IC_M(ic_seg(X, Y, 12, 36, 52, 36, 16));
        IC_A(ic_seg(X, Y, 18, 28, 34, 28, 18)); IC_A(ic_circ(X, Y, 45, 41, 3));
        break;
    case ICON_MONITOR:                                   /* PARCHE 089: pantalla con una grafica */
        IC_M(ic_seg(X, Y, 12, 16, 52, 16, 20)); IC_M(ic_seg(X, Y, 52, 16, 52, 44, 20)); IC_M(ic_seg(X, Y, 52, 44, 12, 44, 20)); IC_M(ic_seg(X, Y, 12, 44, 12, 16, 20));
        IC_M(ic_seg(X, Y, 26, 52, 38, 52, 20)); IC_M(ic_seg(X, Y, 32, 44, 32, 52, 18));
        IC_A(ic_seg(X, Y, 17, 36, 25, 30, 18)); IC_A(ic_seg(X, Y, 25, 30, 31, 34, 18)); IC_A(ic_seg(X, Y, 31, 34, 39, 23, 18)); IC_A(ic_seg(X, Y, 39, 23, 47, 27, 18));
        break;
    case ICON_PDF:                                       /* PARCHE 088: hoja con esquina doblada y renglones */
        IC_M(ic_seg(X, Y, 20, 12, 38, 12, 22)); IC_M(ic_seg(X, Y, 20, 12, 20, 52, 22)); IC_M(ic_seg(X, Y, 20, 52, 44, 52, 22));
        IC_M(ic_seg(X, Y, 44, 52, 44, 20, 22)); IC_M(ic_seg(X, Y, 38, 12, 44, 20, 22)); IC_M(ic_seg(X, Y, 38, 12, 38, 20, 18)); IC_M(ic_seg(X, Y, 38, 20, 44, 20, 18));
        IC_A(ic_seg(X, Y, 26, 28, 38, 28, 16)); IC_A(ic_seg(X, Y, 26, 35, 38, 35, 16)); IC_A(ic_seg(X, Y, 26, 42, 34, 42, 16));
        break;
    case ICON_SETTINGS:                                  /* PARCHE 085: engranaje de 8 dientes */
        IC_M(IC_RING(ic_circ(X, Y, 32, 32, 15), 22));
        IC_M(ic_seg(X, Y, 32, 12, 32, 16, 34)); IC_M(ic_seg(X, Y, 32, 48, 32, 52, 34));
        IC_M(ic_seg(X, Y, 12, 32, 16, 32, 34)); IC_M(ic_seg(X, Y, 48, 32, 52, 32, 34));
        IC_M(ic_seg(X, Y, 18, 18, 21, 21, 34)); IC_M(ic_seg(X, Y, 43, 43, 46, 46, 34));
        IC_M(ic_seg(X, Y, 46, 18, 43, 21, 34)); IC_M(ic_seg(X, Y, 18, 46, 21, 43, 34));
        IC_A(ic_circ(X, Y, 32, 32, 6));
        break;
    case ICON_AGENTS:
    default:
        IC_M(ic_seg(X, Y, 32, 17, 15, 46, 18));
        IC_M(ic_seg(X, Y, 32, 17, 49, 46, 18));
        IC_M(ic_seg(X, Y, 15, 46, 49, 46, 18));
        IC_A(ic_circ(X, Y, 32, 17, 7));
        IC_A(ic_circ(X, Y, 15, 46, 7));
        IC_A(ic_circ(X, Y, 49, 46, 7));
        IC_M(ic_circ(X, Y, 32, 37, 3));
        break;
    }
    *dm = m;
    *da = a;
}

/* Composicion "over" con alfa 0..256 (a tambien en 0..256). */
static void ic_over(uint32_t *r, uint32_t *g, uint32_t *b, uint32_t *a,
                    uint32_t col, uint32_t c)
{
    if (!c) return;
    uint32_t ia = (*a * (256u - c)) >> 8;
    uint32_t na = ia + c;
    *r = (((col >> 16) & 255u) * c + *r * ia) / na;
    *g = (((col >> 8) & 255u) * c + *g * ia) / na;
    *b = ((col & 255u) * c + *b * ia) / na;
    *a = na;
}

static uint32_t ic_cov(int32_t d, int32_t pw)
{
    int32_t v = 128 - (d * 256) / pw;
    if (v < 0) v = 0;
    if (v > 256) v = 256;
    return (uint32_t)v;
}

static void her_icon_render(int icon, uint32_t col, int S, uint32_t *out)
{
    uint32_t acc = her_mix256(col, 0x00FFFFFFu, 170u);
    int32_t pw = 1024 / S;
    if (pw < 1) pw = 1;

    for (int j = 0; j < S; ++j) {
        int32_t Y = ((2 * j + 1) * 512) / S;
        for (int i = 0; i < S; ++i) {
            int32_t X = ((2 * i + 1) * 512) / S;
            int32_t dm, da;
            uint32_t r = 0, g = 0, b = 0, a = 0;
            her_icon_dist(icon, X, Y, &dm, &da);
            if (dm > 0 && dm < 112)
                ic_over(&r, &g, &b, &a, col, (uint32_t)((112 - dm) * 44 / 112));
            ic_over(&r, &g, &b, &a, col, ic_cov(dm, pw));
            ic_over(&r, &g, &b, &a, acc, ic_cov(da, pw));
            out[j * S + i] = ((a > 255u ? 255u : a) << 24) | (r << 16) | (g << 8) | b;
        }
    }
}


/* mezcla un pixel con alfa (igual que fb_blend_color, en linea); la usan los iconos de la barra (gui_horizonte.c) */
static inline uint32_t icon_blend(uint32_t bg, uint32_t fg)
{
    uint32_t a = (fg >> 24) & 0xFF;
    if (a == 0) return bg;
    if (a == 255) return fg | 0xFF000000;
    uint32_t inv = 255 - a, t;
    t = ((fg >> 16) & 0xFF) * a + ((bg >> 16) & 0xFF) * inv + 1; uint32_t r = (t + (t >> 8)) >> 8;
    t = ((fg >> 8) & 0xFF) * a + ((bg >> 8) & 0xFF) * inv + 1;   uint32_t g = (t + (t >> 8)) >> 8;
    t = (fg & 0xFF) * a + (bg & 0xFF) * inv + 1;                 uint32_t b = (t + (t >> 8)) >> 8;
    return (r << 16) | (g << 8) | b | 0xFF000000;
}

/* SOMA_202_QEMU_LIGERO_V2: estado del sistema (hora, fecha, bateria, red, volumen), leido como mucho una vez por segundo. Lo usa la
 * barra (SOMA_491_LIMPIEZA: el cuadro de estado arrastrable del escritorio clasico se ha quitado). */
struct hst_snapshot {
    int valid;
    uint64_t ms;
    char hora[9];
    char fecha[11];
    int bateria;  /* -1 desconocida; 0..100 conocida */
    int carga;    /* 0 bateria, 1 cargando, 2 con AC */
    uint32_t minutos;   /* SOMA_615_BATERIA: lo que queda (descargando) o falta (cargando); 0xFFFFFFFF = no se sabe */
    int red;      /* 0 sin interfaz, 1 sin enlace, 2 con enlace sin IP,
                   * 3 enlace e IP, 4 estado no consultable */
    int volumen;  /* -1 sin controlador de audio */
};
static struct hst_snapshot hst;

static volatile int hst_releer;                          /* SOMA_615_BATERIA */
void gui_estado_cambia(void) { hst_releer = 1; gui_despierta(); }

static void hst_dos(char *p, unsigned n)
{
    p[0] = (char)('0' + (n / 10u) % 10u);
    p[1] = (char)('0' + (n % 10u));
}

static void hst_leer(void)
{
    uint64_t ms = timer_get_uptime_ms();
    if (hst.valid && !hst_releer && ms >= hst.ms && ms - hst.ms < 1000u) return;
    hst_releer = 0;
    hst.ms = ms;
    hst.valid = 1;

    {
        struct rtc_time t;
        hora_local(&t);                                  /* SOMA_332_HORA: antes UTC (una hora menos en invierno en Espana) */
        if (t.hour < 24u && t.min < 60u && t.sec < 60u) {
            hst_dos(hst.hora, t.hour); hst.hora[2] = ':';
            hst_dos(hst.hora + 3, t.min); hst.hora[5] = ':';
            hst_dos(hst.hora + 6, t.sec); hst.hora[8] = 0;
        } else {
            const char *s = "--:--:--";
            for (int i = 0; i < 9; ++i) hst.hora[i] = s[i];
        }
        if (t.day >= 1u && t.day <= 31u && t.month >= 1u && t.month <= 12u &&
            t.year >= 2000u && t.year <= 9999u) {
            hst_dos(hst.fecha, t.day); hst.fecha[2] = '/';
            hst_dos(hst.fecha + 3, t.month); hst.fecha[5] = '/';
            hst_dos(hst.fecha + 6, t.year / 100u);
            hst_dos(hst.fecha + 8, t.year % 100u);
            hst.fecha[10] = 0;
        } else {
            const char *s = "--/--/----";
            for (int i = 0; i < 11; ++i) hst.fecha[i] = s[i];
        }
    }

    hst.bateria = -1;
    hst.carga = 0;
    hst.minutos = 0xFFFFFFFFu;
#ifdef __x86_64__
    {
        struct acpi_power_state ps;
        acpi_power_state(&ps);
        if (ps.valid && ps.percent != 0xFFFFFFFFu && ps.percent <= 100u) {
            hst.bateria = (int)ps.percent;
            hst.carga = ps.charging ? 1 : (ps.ac == 1 ? 2 : 0);
            hst.minutos = ps.minutes;                    /* SOMA_615_BATERIA */
        }
    }
#endif

    {
        const struct netif_ops *ni = netif_active();
        if (!ni) hst.red = 0;
        else if (!ni->link) hst.red = 4;
        else if (!ni->link()) hst.red = 1;
        else if ((net_ip[0] | net_ip[1] | net_ip[2] | net_ip[3]) == 0u) hst.red = 2;
        else hst.red = 3;
    }

    hst.volumen = -1;
#ifdef __x86_64__
    if (hda_ready()) {
        int v = hda_get_volume();
        if (v >= 0 && v <= 100) hst.volumen = v;
    }
#endif
}

/* la entrada del catalogo de una aplicacion (para su icono), o -1 */
static int her_catalogo_indice(enum app_mode app)
{
    for (int i = 0; i < HER_DOCK_ITEM_COUNT; ++i)
        if (her_dock_items[i].app == app) return i;
    return -1;
}
