#!/usr/bin/env python3
# SOMA_832_VIDEO_EN_PAGINA: el video dentro de la pagina. Prueba de fuente; de punta a punta: tests/prueba_video_832.py (QEMU + red).
import os
import re
import sys

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ok = fallos = 0


def ck(cond, msg):
    global ok, fallos
    if cond:
        ok += 1
    else:
        fallos += 1
        print("FALLO:", msg)


def lee(r):
    with open(os.path.join(RAIZ, r), encoding="utf-8", errors="replace") as f:
        return f.read()


br = lee("src/apps/browser.c")
wp = lee("src/apps/web_page.c")
ws = lee("src/user/websvc.c")
abi = lee("src/core/web_r3_abi.h")
yt = lee("src/apps/youtube_nativo.c")
me = lee("src/apps/media.c")
vp = lee("src/arch/x86_64/vplay_sys.c")

ck("wl_node_rect(p->lay, v, &x, &y, &w, &h)" in wp, "el motor dice donde esta el <video>")
ck(abi.find("media_x, media_y, media_w, media_h") < abi.find("char     url[4096];"), "su sitio va antes de url[] en w3_state")
ck("S->media_x = P->media_x;" in ws, "websvc lo publica")
ck("if (p->media_w > 0 && p->media_h > 0) { s_vid_pide++; q_push(J_VIDEO" in br, "con sitio, se ve en la pagina; sin el, como antes")
ck("case J_VIDEO: vid_arranca(p, j->s);" in br, "lo arranca el hilo trabajador (vps_start puede esperar)")
ck("uint32_t vps_gen(void) { return PL->gen; }" in vp, "vps_gen")
ck("if (vps_gen() != s_vid_gen) { s_vid_on = 0; return; }" in br, "si otro lo arranca, el de la pagina se retira")
ck("if (vps_gen() == mi_gen) vps_stop();" in yt and 'if (vps_gen() != mi_gen) { why = "otro reproductor"; break; }' in yt, "YouTube no para el video del navegador")
ck("if (vps_gen() != mi_gen) { otro = 1; break; }" in me and "if (!otro) vps_stop();" in me, "Media tampoco")
ck("if (!p || !wu_streq(p->url, s_vid_pag)) vid_para();" in br, "se para al cambiar de pagina o de pestana")
ck("vid_para();                                       /* SOMA_832: y el video de la pagina */" in br, "y al cerrar la ventana")
ck("if (!p->dd_sel && vid_clic(p, &g, mx, my)) return 0;" in br, "los clics en el video son suyos")
m = re.search(r"static void vid_pinta\(struct wpage \*p, const struct geo \*g\)\n\{(.*?)\n\}\n", br, re.S)
c = m.group(1) if m else ""
ck("fb_set_clip(g->vx, g->vy, g->vw - SB_W, g->vh);" in c and "fb_blit_scale_suave(" in c, "se pinta recortado a la vista, con la proporcion del video")
ck(br.find("vid_pinta(p, &g);") > br.find("snap_take(g.vx, g.vy, pw, ph);"), "encima de la pagina, fuera de su instantanea")
ck("MIX(vs); MIX(vi.state);" in br, "cada fotograma nuevo repinta")
print("test_video_832: %d bien, %d fallos" % (ok, fallos))
sys.exit(1 if fallos else 0)
