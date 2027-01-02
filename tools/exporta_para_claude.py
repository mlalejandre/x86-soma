#!/usr/bin/env python3
"""tools/exporta_para_claude.py (SOMA_262_GITHUB) - prepara un .txt para pasarselo a Claude cuando hay que hacer un parche.

Desde la raiz de SOMA:

    python3 tools/exporta_para_claude.py                      lo cambiado desde el ultimo commit (lo mas util casi siempre)
    python3 tools/exporta_para_claude.py --tema lcm           un tema (--temas los lista); se pueden poner varios: --tema voz,orbe
    python3 tools/exporta_para_claude.py src/ui/gui.c "src/lang/*.c"     archivos o patrones concretos
    python3 tools/exporta_para_claude.py --tema llm --cambiados          se combinan
    python3 tools/exporta_para_claude.py --funcion lang_compile          y el archivo donde se define una funcion

Siempre lleva una cabecera con el estado del repositorio (rama, ultimos commits, que hay sin subir), los parches aplicados (con
respaldo), la tabla de ordenes del terminal y los archivos de mas de 20 MB. Crea para_claude_AAAAMMDD_HHMM.txt (no se sube a
GitHub). No incluye nunca .conf, claves ni binarios; tapa con [OCULTO] tokens de API y credenciales dentro de URL.

Es distinto de exportar_txt.py (el proyecto entero por partes): este es para una conversacion concreta."""
import argparse
import glob
import os
import re
import subprocess
import sys
from datetime import datetime

MAX_LINEAS = 8000
SECRETO = re.compile(r"(gh[pousr]_[A-Za-z0-9]{20,}|github_pat_[A-Za-z0-9_]{20,}|sk-ant-[A-Za-z0-9_\-]{20,}|sk-(proj-)?[A-Za-z0-9_\-]{20,}"
                     r"|AIza[0-9A-Za-z_\-]{30,}|xox[abprs]-[A-Za-z0-9\-]{10,})")
URL_CRED = re.compile(r"(https?://)[^/\s:@]+(:[^/\s@]*)?@")
CLAVE_PRIVADA = re.compile(r"-----BEGIN [A-Z ]*PRIVATE KEY-----.*?-----END [A-Z ]*PRIVATE KEY-----", re.S)
NUNCA = (".conf", ".key", ".pem", ".env", ".p12", ".pfx")
BINARIO = (".o", ".bin", ".img", ".iso", ".elf", ".efi", ".png", ".jpg", ".jpeg", ".gif", ".bmp", ".wav", ".mp3", ".ogg", ".avi",
           ".mp4", ".mkv", ".zip", ".gz", ".xz", ".7z", ".tar", ".pyc", ".pt", ".onnx", ".gguf", ".a", ".so", ".dylib", ".ttf",
           ".otf", ".psf", ".pdf", ".webp", ".raw", ".dat", ".npz", ".npy", ".safetensors", ".ucode", ".whl")
IGNORAR_DIR = {".git", "build", "out", "__pycache__", "node_modules", "toolchain", ".parche_backup", "exportacion", "modelos",
               "third_party", "isodir", "snapshots", "backups"}

TEMAS = {
    "lcm": (["src/agent/lcm_*.inc", "src/agent/agent.c", "src/agent/shell.c", "src/apps/settings.c", "tests/test_lcm_*.c",
             "tools/lcm_ordenes/*.py", "tools/lcm_ordenes/README.md", "docs/PARCHE_25[378]_LCM*.md"],
            "el LCM (traductor de peticiones a ordenes, charla, Ajustes > LCM)"),
    "voz": (["docs/PARCHE_1651_ESCRIBE_ANTES.md", "docs/PARCHE_1650_MICRO_SIN_HUECOS.md", "tests/test_micrec_1650.c", "docs/PARCHE_1649_TEXTO_VIVO.md", "docs/PARCHE_1648_DICTADO_PAUSA.md", "docs/PARCHE_1647_DICTADO_ADELANTADO.md", "src/core/voz_abi.h", "tests/test_voz_vivo_1647.cpp", "tests/prueba_dictado_1647.py", "docs/PARCHE_1646_DICTADO_FIEL.md", "tests/test_voz_1646.cpp", "docs/PARCHE_1645_RECONOCER_AGIL.md", "tests/test_voz_q51_1645.c", "docs/PARCHE_1644_BANCO_DICTADO.md", "docs/DICTADO_MEDIDAS.md", "tools/banco_dictado.py", "tools/banco_dictado/corpus.txt", "tests/test_banco_dictado_1644.py", "src/ui/gui_voz.c", "src/arch/x86_64/voz_sys.[ch]", "src/core/audio_sys.[ch]", "src/core/micrec.[ch]", "src/core/habla_texto.h",
             "src/user/voz/*.h", "src/user/voz/*.c", "src/user/voz/*.cpp", "src/user/voz/*.ld", "tests/test_tts_*.c", "tests/test_mic*.c"],
            "voz: dictado (whisper), lectura en voz alta (Piper), microfono y sonido"),
    "orbe": (["src/apps/chat_md.[ch]", "src/ui/gui_prompter.c", "src/ui/gui_estado.c", "src/ui/gui_agente.c", "src/ui/gui_fotograma.c",
              "src/ui/gui.c", "src/ui/sysicon.[ch]", "tests/test_orbe_*.c"],
             "el orbe: texto de las respuestas, barra de fases, turnos del agente"),
    "llm": (["docs/PARCHE_355_STRATA.md", "docs/PARCHE_356_STRATA_UNO.md", "tests/test_strata_355.py", "tests/prueba_strata_qemu_355.py", "src/agent/llm.[ch]", "src/agent/llm_proto.[ch]", "src/agent/llm_limites*.inc", "src/agent/agent.[ch]", "src/net/http.[ch]",
             "src/apps/web_net.h", "tests/test_llm_*.c"],
            "el dialogo con el modelo de lenguaje (proveedores, tamanos, llm-limites)"),
    "archivos": (["src/apps/fm.[ch]", "src/apps/fm_edit.h", "src/apps/fm_trabajo.inc", "src/apps/fop.[ch]", "src/apps/fop_soma.[ch]", "docs/PARCHE_941_REEMPLAZO_SEGURO.md",   # SOMA_762_MOTOR_ARCHIVOS
                  "tests/test_fop_762.c", "tests/test_fop_soma_762.c", "tests/test_fm_trabajo_762.py", "tests/prueba_archivos_762.py", "docs/PARCHE_762_MOTOR_ARCHIVOS.md",
                  "src/apps/fm_sel.h", "src/ui/clipboard.[ch]", "tests/test_fm_sel_763.c", "tests/test_fm_seleccion_763.py", "tests/prueba_seleccion_763.py",   # SOMA_763_SELECCION_MULTIPLE
                  "docs/PARCHE_763_SELECCION_MULTIPLE.md",
                  "src/ui/gui_arrastre.[ch]", "tests/test_arrastre_764.py", "tests/prueba_arrastrar_764.py", "docs/PARCHE_764_ARRASTRAR.md",   # SOMA_764_ARRASTRAR
                  "tests/test_soltar_765.py", "docs/PARCHE_765_SOLTAR.md",   # SOMA_765_SOLTAR
                  "src/apps/fm_fecha.h", "tests/test_fm_fecha_766.c", "tests/test_fm_largos_766.py", "docs/PARCHE_766_FECHAS.md",   # SOMA_766_FECHAS
                  "tests/test_buscar_767.py", "docs/PARCHE_767_BUSCAR.md",   # SOMA_767_BUSCAR
                  "src/apps/fm_extra.inc", "src/core/medios.[ch]", "tests/test_archivos_768.py", "tests/prueba_archivos_768.py", "docs/PARCHE_768_ARCHIVOS_AUDITORIA.md",   # SOMA_768
                  "src/apps/fm_lote.h", "src/apps/fm_lote.inc", "tests/test_fm_lote_769.c", "tests/test_renombrar_lote_769.py", "tests/prueba_lote_769.py", "docs/PARCHE_769_RENOMBRAR_LOTE.md",   # SOMA_769
                  "src/apps/fm_pestanas.h", "src/apps/fm_pestanas.inc", "tests/test_fm_pestanas_770.c", "tests/test_pestanas_770.py", "tests/prueba_pestanas_770.py", "docs/PARCHE_770_PESTANAS.md",   # SOMA_770
                  "src/apps/esc_orden.h", "src/apps/escritorio.[ch]", "src/ui/gui_escritorio.c", "tests/test_esc_orden_771.c", "tests/test_escritorio_771.py", "tests/prueba_escritorio_771.py", "docs/PARCHE_771_ESCRITORIO.md",   # SOMA_771
                  "src/ui/dock_geom.h", "src/ui/gui_dock.c", "tests/test_dock_772.c", "tests/test_dock_772.py", "tests/prueba_dock_772.py", "docs/PARCHE_772_DOCK.md", "tests/test_dock_794.c", "docs/PARCHE_794_DOCK_SOLAPA.md",   # SOMA_772 y SOMA_794
                  "tests/test_iret_773.py", "tests/prueba_iret_773.py", "docs/PARCHE_773_IRET.md",   # SOMA_773
                  "src/apps/savedlg.[ch]", "src/apps/papelera.[ch]", "src/core/acceso.[ch]",   # SOMA_761_ROMS_EDITABLES
                  "tests/test_fm_273.c", "tests/test_acceso_363.c", "tests/*archivos_571*", "tests/test_roms_editables_761.py",
                  "docs/PARCHE_268_ACCESO.md", "docs/PARCHE_273_ARCHIVOS.md", "docs/PARCHE_363_ACCESO_USUARIO.md", "docs/PARCHE_551_ARCHIVOS_QUIETOS.md",
                  "docs/PARCHE_603_PAPELERA.md", "docs/PARCHE_761_ROMS_EDITABLES.md"],
                 "el gestor de Archivos: carpetas, copiar y pegar, papelera y donde puede escribir la persona"),
    "agente": (["src/agent/agent.[ch]", "src/agent/agent_ruta.[ch]", "src/agent/shell.[ch]", "src/agent/shell_agente.c", "src/agent/lcm_soma.inc"],
               "el orquestador, las rutas de una peticion y el terminal"),
    "maquetador": (["src/agent/docagent.[ch]", "src/apps/docgen.[ch]", "src/apps/layout.[ch]", "tests/test_docgen_*.c"],
                   "documentos: redaccion, paginacion, revision y PDF"),
    "programador": (["src/apps/coder_core.[ch]", "src/apps/coder_app.[ch]", "src/apps/coder_run.[ch]", "src/apps/coder_demo.h", "tests/test_coder_*.c", "tests/stubs_lang.c"],
                    "el programador y SOMA Studio"),
    "lang": (["src/lang/*.[ch]", "src/ui/gui_lang.c", "src/user/python.c", "src/user/python/mpconfigport.h"],
             "SOMA-LANG (compilador y maquina virtual) y Python"),
    "github": (["README.md", "CHANGELOG.md", ".gitignore", ".gitattributes", "subir_github.py", ".github/workflows/*.yml", "Makefile",
                "construyeimagen.py", "imagen/LEEME.md", "tools/exporta_para_claude.py"],
               "publicacion: README, CHANGELOG, .gitignore, subir_github.py, CI"),
    "correo": (["src/apps/correo.[ch]", "src/apps/correo_core.[ch]", "src/apps/correo_red.[ch]", "src/agent/shell_correo.c",
                "tests/test_correo*_295.*", "tests/correo_servidores_295.py", "docs/PARCHE_295_CORREO.md"],
               "el correo: IMAP/SMTP, la IA del correo y el orbe"),   # SOMA_297_GITHUB
    "ayuda": (["src/ui/ayuda.h", "src/ui/gui_ayuda.c", "tests/test_ayuda*_294.c", "docs/PARCHE_294_AYUDA.md"],
              "la bienvenida del orbe y la ayuda rapida (F1)"),   # SOMA_297_GITHUB
    "ia": (["src/user/ia/*.cpp", "src/user/ia/*.c", "src/user/ia/*.ld", "src/core/ia_abi.h", "src/arch/x86_64/ia_sys.[ch]",
            "tools/ia_modelos_prueba.py", "tests/prueba_ia_329.py", "docs/PARCHE_329_IA_LOCAL.md"],
           "el motor de IA local (llama.cpp en ring 3): embeddings de la memoria y LLM pequenos"),   # SOMA_329_IA_LOCAL
    "discos": (["src/core/discos_core.[ch]", "src/apps/discos.[ch]", "src/apps/discos_gui.[ch]", "src/core/blk.[ch]",
                "tests/test_discos_331.c", "tests/prueba_discos_331.py", "docs/PARCHE_331_DISCOS.md"],
               "la aplicacion Discos: particiones, formato e imagenes"),   # SOMA_331_DISCOS
    "hora": (["src/core/hora.[ch]", "src/core/zona.[ch]", "src/arch/*/rtc.[ch]", "tests/test_zona_332.c", "tests/prueba_hora_332.py",
              "docs/PARCHE_332_HORA.md"],
             "la zona horaria y la hora del sistema"),   # SOMA_332_HORA
    "noticias": (["src/apps/noticias*.[ch]", "src/user/leesvc.c", "tests/test_noticias_337.c", "tests/prueba_noticias_337.py",
                  "docs/PARCHE_337_NOTICIAS.md"],
                 "la aplicacion Noticias: RSS/Atom, categorias y resumen con IA"),   # SOMA_339_GITHUB
    "agentes": (["src/agent/agentes_reg.[ch]", "src/apps/agentes_gui.[ch]", "src/agent/agent.c", "tests/test_agentes_338.c",
                 "tests/prueba_agentes_338.py", "docs/PARCHE_338_AGENTES.md"],
                "la aplicacion Agentes y el registro de misiones"),   # SOMA_339_GITHUB
    "investiga": (["src/agent/shell_investiga.c", "src/agent/inv_tema.[ch]", "src/agent/busca_web.[ch]", "src/agent/web_lee.[ch]",
                   "tests/test_inv_tema_336.c", "tests/test_investiga_288.c", "docs/PARCHE_336_INVESTIGA_TEMAS.md"],
                  "investigar en internet: tema, fuentes e informe"),   # SOMA_339_GITHUB
    "servicios": (["src/user/*svc.c", "src/user/tlstun.c", "src/user/zdec.c", "src/user/imgdec.c", "src/user/sbxrt.h",
                   "src/arch/x86_64/sandbox.[ch]", "src/arch/x86_64/usermode.[ch]"],
                  "servicios aislados de ring 3 y el sandbox"),   # SOMA_339_GITHUB
    "youtube": (["src/apps/youtube*.[ch]", "src/apps/yt_*.h", "src/apps/yt_*.c", "tests/test_yt_busquedas_335.c", "tests/prueba_yt_335.py"],
                "YouTube: busqueda con IA, ficha y reproduccion"),   # SOMA_339_GITHUB
    "navegador": (["docs/PARCHE_1638_FOTOS_SIMD.md", "src/core/jpeg_simd.h", "tests/test_fotos_simd_1638.*",
                 "docs/PARCHE_1346_CIERRE.md", "docs/PARCHE_1345_DEVUELVE.md", "docs/PARCHE_1344_MENOS_MEMORIA.md", "docs/PARCHE_1343_A_LA_VEZ.md", "docs/PARCHE_1342_DETRAS.md", "docs/PARCHE_1341_AMEDIAS.md", "docs/PARCHE_1340_ENCIMA.md", "docs/PARCHE_1339_CNN.md", "docs/PARCHE_1338_MEDIDAS.md", "docs/PARCHE_1337_ANCLA.md", "docs/PARCHE_1336_ZOOM_ENTERO.md", "docs/PARCHE_1335_FIJOS.md", "docs/PARCHE_1334_PINZA.md", "docs/PARCHE_1333_DESGASTE.md", "docs/PARCHE_1332_FONDO.md", "docs/PARCHE_1331_ESCRIBE.md", "docs/PARCHE_1330_BANCO_AUTONOMO.md", "docs/PARCHE_1329_DE_CERO.md", "docs/PARCHE_1328_INTERACCION.md", "docs/PARCHE_1327_ATASCOS.md", "docs/PARCHE_1326_MEMORIA_JS.md", "docs/PARCHE_1325_FOTOS.md", "docs/PARCHE_1324_NOMBRE.md", "docs/PARCHE_1323_AL_DETALLE.md", "docs/PARCHE_1322_PUERTOS.md", "docs/PARCHE_1321_ARRANQUE.md", "docs/PARCHE_1320_FOTOS.md", "docs/PARCHE_1319_CSS.md", "docs/PARCHE_1318_NORMA.md", "docs/PARCHE_1317_RECORRIDOS.md", "docs/PARCHE_1316_VIVO.md", "docs/PARCHE_1315_NODOS.md", "docs/PARCHE_1314_INSTRUCCIONES.md", "docs/PARCHE_1313_CLAVES.md", "docs/PARCHE_1312_JSON.md", "docs/PARCHE_1311_MEMORIA.md", "docs/PARCHE_1310_MEDIDORES.md", "docs/NAVEGADOR_JAVASCRIPT.md", "docs/PARCHE_1309_FRANJA.md", "docs/PARCHE_1308_GUARDADO.md", "docs/PARCHE_1307_CRISTAL.md", "docs/PARCHE_1306_FIGURAS.md", "docs/PARCHE_1305_SCROLL.md", "docs/PARCHE_1304_RUEDA.md", "docs/PARCHE_1303_TROZOS.md", "docs/PARCHE_1302_PARONES.md", "docs/PARCHE_1301_LIENZO.md", "docs/PARCHE_1300_PIXELES.md", "docs/PARCHE_1299_IMAGENES.md", "docs/PARCHE_1298_RATON.md", "docs/PARCHE_1297_RITMO.md", "docs/NAVEGADOR_FLUIDEZ.md", "docs/PARCHE_1136_WEBGL.md", "docs/PARCHE_1135_RADAR.md", "docs/PARCHE_1134_DECIMALES.md", "docs/PARCHE_1133_CHINO.md", "docs/PARCHE_1132_FIRMA.md", "docs/PARCHE_1131_PASOS.md", "docs/PARCHE_1130_PROTEGIDOS.md", "docs/PARCHE_1129_MARCOS.md", "docs/PARCHE_1128_ANTEPASADOS.md", "docs/PARCHE_1127_CRUCES.md", "docs/PARCHE_1126_TABLAS.md", "docs/PARCHE_1125_FORMAS.md", "docs/PARCHE_1124_PUBLICAS.md", "docs/PARCHE_1123_MEMORIA.md", "docs/PARCHE_1122_MASWEBS.md", "docs/PARCHE_1121_GUARDA.md", "docs/PARCHE_1120_ATRIBUTOS.md", "docs/PARCHE_1119_ESTILOS.md", "docs/PARCHE_1118_SALTOS.md", "docs/PARCHE_1117_FOTOS.md", "docs/PARCHE_1116_ESPERAS.md", "docs/PARCHE_1115_BANDA.md", "docs/PARCHE_1114_SOMBRAS.md", "docs/PARCHE_1113_TROZOS.md", "src/apps/web_vivos.inc", "docs/PARCHE_1112_SUBRAYADO.md", "tests/web/subrayado_1112.html", "docs/PARCHE_1111_FETCH_CACHE.md", "tests/web/cache_1111.html", "docs/PARCHE_1110_COLA_WIFI.md", "src/drivers/wifi_cola.h", "src/drivers/wifi_cola.c", "tests/test_aire_1110.c", "docs/PARCHE_1109_ESTADO.md", "docs/NAVEGADOR_SIGUE.md", "tools/unicode_props.pl", "src/apps/web_regex_props.h", "tools/boot_smoke.py", "tests/web/traza_1109.html", "docs/PARCHE_1108_RAFAGAS.md", "src/arch/x86_64/iwl.c", "src/arch/x86_64/smp.c", "src/arch/x86_64/usermode.c", "docs/PARCHE_1107_GRUPOS.md", "tests/web/grupos_1107.html", "tests/web/icono_1107.ttf", "docs/PARCHE_1106_MAC_VERSION.md", "docs/PARCHE_1105_CACHE.md", "src/apps/web_hcache.c", "src/apps/web_hcache.h", "docs/PARCHE_1104_CIFRADO_RAPIDO.md", "tests/cifrado_1104.c", "tests/test_cifrado_1104.py", "src/core/x509.c", "docs/PARCHE_1103_MAC_ENLAZA.md", "docs/PARCHE_1102_RED_MAC.md", "docs/PARCHE_1101_RED_SIN_ESPERAS.md", "tests/test_red_1101.c", "tools/banco_web/lazo.c", "tools/banco_web/red_lejana.py", "src/net/tcp.c", "src/net/dns.c", "src/user/unet.c", "docs/PARCHE_1100_PAGINA.md", "tests/web/pagina_1100.html", "docs/PARCHE_1098_ENCAJE.md", "docs/PARCHE_1099_REALES.md", "src/apps/web_inicial.inc", "src/apps/web_js_intl.js", "tests/web/encaje_1098.html", "tests/web/pistas_1098.html", "tests/web/altos_1098.html", "tests/web/varios_1098.html", "tests/web/plantillas_1098.html", "tests/web/dibujo_abierto_1098.html", "tests/web/zona_1098.html", "tests/web/intl_1098.js", "tests/web/reales_1099.html", "tests/web/fichas_1099.html", "docs/PARCHE_1040_CERTCLIENTE.md", "src/apps/web_js_subtitulos.js", "src/apps/web_mse.inc", "tests/web/1039_reproductores.html", "docs/PARCHE_1039_REPRODUCTORES.md", "tests/web/1038_deprisa.html", "tests/web/1038_hermanos.html", "docs/PARCHE_1038_DEPRISA.md", "src/apps/web_completa.inc", "src/ui/gui_web_completa.c", "tests/web/1037/completa.html", "docs/PARCHE_1037_COMPLETA.md", "src/apps/web_recoloca.inc", "tests/web/1036_recoloca.html", "docs/PARCHE_1036_RECOLOCA.md", "src/apps/web_conversa.h", "tests/test_conversa_1035.c", "tests/prueba_conversa_1035.py", "docs/PARCHE_1035_CONVERSA.md", "src/apps/web_repinta.inc", "docs/PARCHE_1034_REPINTA.md", "src/core/web_anillo.h", "tests/test_anillo_1033.c", "tests/prueba_compositor_1033.py", "docs/PARCHE_1033_COMPOSITOR.md", "src/apps/web_js_medios.js", "src/apps/web_medios.inc", "src/apps/web_mse.inc", "docs/PARCHE_1032_VIDEO.md", "src/apps/web_hilos.h", "docs/PARCHE_1031_NUCLEOS.md", "src/apps/web_precarga.inc", "docs/PARCHE_1030_PRECARGA.md", "tests/test_latido_1029.py", "tests/prueba_juego_fondo_1029.py", "docs/PARCHE_1029_JUEGO_FLUIDO.md", "tests/web/1028_ambitos.html", "tools/banco_web/velocidad.py", "docs/PARCHE_1028_AMBITOS.md", "tests/test_navega_1027.c", "docs/PARCHE_1027_PESTANAS.md", "tests/test_panel_1026.py", "docs/PARCHE_1026_PANEL.md", "src/apps/browser_modos.inc", "tests/test_modos_1025.py", "tools/banco_web/modelo_a_mano.py", "docs/PARCHE_1025_MODOS.md", "src/apps/nav_agente.[ch]", "tests/test_nav_agente_1024.c", "tests/web/agente_1024*.html", "tools/banco_web/agente.py", "docs/PARCHE_1024_AGENTE.md", "src/apps/web_elems.inc", "tests/web/1023_elementos.html", "docs/NAVEGADOR_MODOS.md", "docs/PARCHE_1023_ELEMENTOS.md", "tests/web/1022_ranuras.html", "docs/PARCHE_1022_RANURAS.md", "tests/web/1021_proxy.html", "docs/PARCHE_1021_PROXY.md", "tests/web/1019_portadas.html", "docs/PARCHE_1019_PORTADAS.md", "src/core/tls12.inc,", "tests/test_tls12_1018.py", "docs/PARCHE_1018_TLS12.md", "tests/test_html_275.c", "docs/PARCHE_1016_PILA.md", "tests/fuzz_js_200.c", "docs/PARCHE_1015_FUZZJS.md", "tests/jsrun_host_274/run.sh", "docs/PARCHE_1014_PRUEBASJS.md", "tests/web/1013_medidas.html", "docs/PARCHE_1013_MEDIDAS.md", "tests/web/bajar_1012.html", "tests/web/bajar_1012.txt", "docs/PARCHE_1012_BAJAR.md", "tests/web/1011_lienzo.html", "src/apps/web_js_lienzo.js", "src/apps/web_js_lienzo.h", "src/apps/web_lienzo.inc", "src/core/jpeg_dht.inc", "docs/PARCHE_1011_LIENZO.md", "tests/web/1010_letras.html", "src/apps/web_js_letras.js", "src/apps/web_js_letras.h", "docs/PARCHE_1010_LETRAS.md", "tests/web/1009_social.html", "docs/PARCHE_1009_SOCIAL.md", "tests/web/1008_firme.html", "tests/web/1008/a.css", "tests/web/1008/b.css", "tests/web/1008/c.css", "tests/web/1008/p.css", "tests/web/1008/c.js", "tests/web/1008/m.js", "docs/PARCHE_1008_FIRME.md", "tests/web/1007_fluido.html", "tools/banco_web/perfil.py", "docs/PARCHE_1007_FLUIDO.md", "tests/web/1006_nativos.html", "src/apps/web_f64_mate.inc", "docs/PARCHE_1006_NATIVOS.md", "tests/web/1005_hojas.html", "docs/PARCHE_1005_HOJAS.md", "tests/web/1004_cierres.html", "docs/PARCHE_1004_CIERRES.md", "src/apps/web_cssom.inc", "tests/web/1003_cssom.html", "docs/PARCHE_1003_CSSOM.md", "src/user/web_aes.c", "tests/test_gcm_hw_1002.c", "src/core/tlscrypto.c", "docs/PARCHE_1002_CIFRADO.md", "src/apps/web_js_tiempos.js", "src/apps/web_js_tiempos.h", "tests/web/1001_tiempos.html", "docs/PARCHE_1001_TIEMPOS.md", "src/apps/web_h2.inc", "src/apps/web_hpack.h", "tools/hpack_h.py", "tests/fuzz_h2_1000.c", "tests/web/1000_reparto.html", "docs/PARCHE_1000_HTTP2.md", "tests/web/999_modulos.html", "docs/PARCHE_999_MODULOS.md", "src/apps/web_bimg.inc", "src/apps/web_bpinta.inc", "tests/web/998_remates.html", "tests/web/998/rejilla.png", "docs/PARCHE_998_REMATES.md", "tests/web/997_enlaces.html", "tests/web/997/init.js", "tests/web/997/pasa.js", "tests/web/997/a.js", "tests/web/997/b.js", "docs/PARCHE_997_ENLACES.md", "src/apps/web_forma.inc", "tests/web/996_pares.html", "tests/web/996/formas.ttf", "tools/fuentes_prueba_996.py", "tools/kern_996.py", "docs/PARCHE_996_PARES.md", "src/apps/web_wvar.inc", "tests/web/995_letras.html", "tests/web/995/variable.woff", "tests/web/995/postscript.otf", "tests/web/995/griega.ttf", "tools/fuentes_prueba_995.py", "docs/PARCHE_995_LETRAS.md", "src/apps/web_incr.inc", "tests/web/994_almomento.html", "docs/PARCHE_994_ALMOMENTO.md", "src/apps/web_entidades.inc", "tools/entidades_html.py", "tests/web/993_reales2.html", "docs/PARCHE_993_MASREALES.md", "src/apps/web_calcf.inc", "tests/web/992_reales.html", "tests/web/ancha.ttf", "docs/PARCHE_992_REALES.md", "src/apps/web_marcos.inc", "tests/web/991_marcos.html", "docs/PARCHE_991_MARCOS.md", "src/apps/web_partes.inc", "tests/web/990_partes.html", "docs/PARCHE_990_PARTES.md", "tests/web/989_retoques.html", "tests/web/989_retoques.css", "docs/PARCHE_989_RETOQUES.md", "src/apps/web_desplaza.inc", "tests/web/988_desplaza.html", "docs/PARCHE_988_DESPLAZA.md", "src/apps/web_trazo.inc", "src/apps/web_smil.inc", "tests/web/987_trazos.html", "docs/PARCHE_987_TRAZOS.md", "src/apps/web_ambito.inc", "src/apps/web_hojas.inc", "tests/web/986_ambitos.html", "docs/PARCHE_986_AMBITOS.md", "src/apps/web_js_clases.js", "src/apps/web_js_clases.h", "src/apps/web_js_mas.js", "src/apps/web_js_mas.h", "src/apps/web_zip.inc", "tools/banco_web/clases.py", "tests/web/985_clases.html", "docs/PARCHE_985_CLASES.md", "src/apps/web_ventanas.inc", "src/apps/web_js_ventana.js", "src/apps/web_js_ventana.h", "tests/web/984_ventanas.html", "docs/PARCHE_984_PESTANAS.md", "src/apps/web_dialogo.inc", "tests/web/983_dialogos.html", "docs/PARCHE_983_DIALOGOS.md", "src/apps/web_ws.inc", "src/apps/web_js_url.js", "src/apps/web_js_url.h", "tests/web/982_websocket.html", "tests/web/982_url.html", "docs/PARCHE_982_WEBSOCKET.md", "src/apps/web_efes.inc", "src/apps/web_efecto.inc", "tests/web/981_efectos.html", "docs/PARCHE_981_EFECTOS.md", "src/apps/web_mem.inc", "tests/web/980_memoria.html", "docs/PARCHE_980_MEMORIA.md", "src/apps/web_svg.h", "src/apps/web_svg1.inc", "src/apps/web_svg2.inc", "src/apps/web_svgd.inc", "src/apps/web_svgdom.inc", "src/apps/web_js_svg.js", "src/apps/web_js_svg.h", "tests/web/979_svg.html", "docs/PARCHE_979_SVG.md", "src/apps/web_orden.inc", "tests/web/978_orden.html", "docs/PARCHE_978_ORDEN.md", "src/apps/web_js_cripto.c", "src/apps/web_js_cripto.js", "src/apps/web_js_cripto.h", "tests/web/977_cripto.html", "docs/PARCHE_977_CRIPTO.md", "src/apps/web_emoji.inc", "src/user/web_letras.c", "src/fonts/respaldo/emoji_twemoji.woff2", "src/fonts/respaldo/simbolos.woff2", "tools/letras_976.py", "docs/FUENTES_976_LICENCIAS.md", "tests/web/976_emoji.html", "docs/PARCHE_976_EMOJI.md", "tests/web/975_retoques.html", "docs/PARCHE_975_RETOQUES.md", "tests/web/974_ambitos.html", "docs/PARCHE_974_AMBITOS.md", "src/apps/web_js_perezoso.inc", "src/apps/web_js_bc_comp.inc", "src/apps/web_js_bc_maq.inc", "tests/web/973_perezoso.html", "docs/PARCHE_973_PEREZOSO.md", "src/apps/web_campo.inc", "src/apps/web_valida.inc", "src/apps/web_teclas.inc", "src/apps/web_js_formas.js", "src/apps/web_js_formas.h", "tests/web/972_controles.html", "Makefile", "docs/PARCHE_972_CONTROLES.md", "src/apps/web_js_apis.js", "src/apps/web_js_apis.h", "src/apps/web_css_nombres.h", "tests/web/971_compat.html", "docs/PARCHE_971_COMPAT.md", "src/apps/web_raton.inc", "src/apps/web_js_raton.js", "src/apps/web_js_raton.h", "docs/PARCHE_970_RATON.md", "src/apps/web_js_edita.js", "src/apps/web_js_edita.h", "src/apps/web_sel.inc", "src/apps/web_js_sel.inc", "docs/PARCHE_969_EDITAR.md", "src/apps/web_js_base.js", "src/apps/web_js_base.h", "docs/PARCHE_968_LENGUA.md", "src/apps/web_flex.inc", "src/apps/web_pistas.inc", "docs/PARCHE_967_MAQUETA.md", "src/apps/web_capasl.inc", "docs/PARCHE_966_HOJAS.md", "src/apps/web_pintura.inc", "src/apps/web_fondo.inc", "docs/PARCHE_965_PINTURA.md", "src/apps/web_anim.inc", "src/apps/web_mueve.inc", "src/apps/web_js_anima.js", "src/apps/web_js_anima.h", "docs/PARCHE_964_ANIMACIONES.md", "src/apps/web_transf.inc", "src/apps/web_capas.inc", "docs/PARCHE_963_TRANSFORMA.md", "src/apps/web_media.inc", "src/apps/web_js_vista.js", "src/apps/web_js_vista.h", "docs/PARCHE_962_VISTA.md", "src/apps/web_galletas.inc", "src/apps/web_js_zona.c", "tests/test_web_galletas_961.c", "docs/PARCHE_961_GALLETAS.md", "src/apps/web_red.inc", "src/apps/web_js_red.js", "src/apps/web_js_red.h", "tools/js_a_h.py", "docs/PARCHE_960_FETCH.md", "src/apps/web_diag.h", "tools/banco_web/motor.c", "tools/banco_web/motor.sh", "tests/test_motor_web_959.py", "tests/web/*", "docs/PARCHE_959_NAVEGADOR_DIAGNOSTICO.md", "src/apps/web_page.[ch]", "src/apps/web_util.h", "src/user/websvc.c", "src/arch/x86_64/web_r3.[ch]",
                   "src/core/web_r3_abi.h", "src/apps/browser.c", "src/apps/nav_cerradas.h", "tests/test_privado_cerradas_942.c", "tests/test_privado_831.py", "docs/PARCHE_94[23]_*.md", "tests/test_navegador_memoria_341.c", "tests/prueba_navegador_341.py",
                   "src/apps/web_jpeg.c", "src/apps/web_layout.h", "tools/web_gateway.py", "tests/test_jpeg_reducido_342.c",
                   "tests/test_pasarela_342.py", "docs/PARCHE_342_NAVEGADOR_AGIL.md", "src/user/web_dl.c", "src/apps/web_dl.h",
                   "src/apps/web_net.[ch]", "tests/test_web_dl_343.c", "docs/PARCHE_343_DESCARGAS.md", "docs/PARCHE_344_RED_SCRIPTS_JS.md", "docs/PARCHE_345_NAVEGADOR_REAL.md", "docs/PARCHE_346_NAVEGADOR_RENDER.md", "tests/test_web_rem_346.c", "tests/test_web_paint_346.c", "docs/PARCHE_347_NAVEGADOR_CHROME.md", "tests/test_web_bgimg_347.c", "tests/test_web_serif_347.c", "docs/PARCHE_348_FUENTES_WEB.md", "src/apps/web_wfont.[ch]", "tests/test_web_fuentes_348.c", "docs/PARCHE_349_NAVEGADOR_MEDIDAS.md", "docs/PARCHE_350_NAVEGADOR_VIDEO.md", "docs/PARCHE_351_ESTILOS_RAPIDOS.md", "tests/test_web_estilos_351.c", "docs/PARCHE_352_MENOS_MAQUETAR.md", "tests/test_web_maquetar_352.c", "docs/PARCHE_353_CACHE_HTTP.md", "tests/test_web_cache_353.c", "src/apps/web_hcache.[ch]", "docs/PARCHE_354_CLIC_MODAL.md", "tests/test_web_clic_354.c", "tests/test_web_mutation_147.c",
                   "docs/PARCHE_341_NAVEGADOR_MEMORIA.md",
                   "src/apps/web_js_run.c", "src/apps/web_js_canvas.c", "src/apps/web_css.[ch]", "src/apps/web_layout.c", "src/apps/web_html.c",
                   "src/apps/browser.h", "tests/test_web_css_530.c", "tests/test_web_cols_534.c", "tests/test_web_sel_818.c", "tests/test_seleccion_818.py", "docs/PARCHE_818_*.md", "tests/test_web_campos_819.c", "tests/test_campos_819.py", "docs/PARCHE_819_*.md", "src/apps/web_hist.[ch]", "tests/test_web_hist_820.c", "tests/test_historial_820.py", "docs/PARCHE_820_*.md", "src/apps/web_marc.[ch]", "tests/test_web_marc_821.c", "tests/test_marcadores_821.py", "docs/PARCHE_821_*.md", "tests/test_pestanas_822.py", "docs/PARCHE_822_*.md", "tests/test_subir_823.py", "tests/prueba_subir_823.py", "docs/PARCHE_823_*.md", "src/apps/web_claves.[ch]", "tests/test_web_claves_824.c", "tests/test_claves_824.py", "tests/prueba_claves_824.py", "docs/PARCHE_824_*.md", "tests/test_descargas_825.py", "tests/prueba_descargas_825.py", "docs/PARCHE_825_*.md", "tests/test_pdf_826.py", "docs/PARCHE_826_*.md", "tests/test_consola_827.py", "docs/PARCHE_827_*.md", "tests/test_ia_828.py", "docs/PARCHE_828_*.md", "tests/test_lectura_829.py", "docs/PARCHE_829_*.md", "tests/test_web_buscar_830.c", "tests/test_buscar_830.py", "docs/PARCHE_830_*.md", "tests/test_privado_831.py", "docs/PARCHE_831_*.md", "tests/test_video_832.py", "tests/prueba_video_832.py", "docs/PARCHE_832_*.md", "src/apps/web_js_wasm.c", "tests/test_web_wasm_833.c", "tests/test_wasm_833.py", "docs/PARCHE_833_*.md",
                   "tests/jsrun_host_274/run.sh", "docs/NAVEGADOR_ANALISIS_523.md", "docs/PARCHE_52[3-7]_*.md", "docs/PARCHE_53[0-4]_*.md",
                   "src/apps/gestor_desc.[ch]", "src/apps/gestor_app.[ch]", "src/apps/web_tipo.h", "tests/test_gestor_733.c", "tests/test_gestor_app_733.c", "tests/prueba_descargas_733.py", "docs/PARCHE_733_GESTOR_DESCARGAS.md"],   # SOMA_538_GITHUB
                  "el navegador: motor en ring 3, memoria, imagenes, maquetacion, CSS, JavaScript y Canvas"),   # SOMA_341_NAVEGADOR_MEMORIA
    "soma-mac": (["docs/SOMA_MAC.md", "docs/PARCHE_1296_GITHUB_VERDE.md", "docs/PARCHE_1295_TRASPASO.md", "docs/PARCHE_1294_QUITAR_JUEGOS.md", "docs/PARCHE_1293_FICHAS_PC.md", "docs/PARCHE_1292_QUE_ESPERA.md", "docs/PARCHE_1291_COLORES_WINDOWS.md", "docs/PARCHE_1290_VENTANA_DOS.md", "docs/PARCHE_1289_DISCO_WINDOWS.md", "docs/PARCHE_1288_RATON_WINDOWS.md", "docs/PARCHE_1287_BANDERAS.md", "docs/PARCHE_1286_QUE_TECLADO.md", "docs/PARCHE_1285_LAR.md", "docs/PARCHE_1284_VUELTA.md", "docs/PARCHE_1283_MAS_A_MANO.md", "docs/PARCHE_1282_WINDOWS_APM.md", "docs/PARCHE_1281_INSTALAR.md", "src/apps/pc_suelta.c", "src/apps/maq_barra.h", "docs/PARCHE_1280_COMO_USUARIO.md", "src/ui/gui_minimizar.c", "docs/PARCHE_1279_FRECUENCIA.md", "src/user/pcsvc.c", "src/arch/x86_64/cpupower.c", "docs/PARCHE_1278_VENTANAS.md", "tests/test_pc_ventanas_1278.c", "src/apps/pc_cpu_rap_op.inc", "docs/PARCHE_1277_VELOCIDAD_DE_VERDAD.md", "src/apps/pc_app.c", "docs/PARCHE_1276_TECLAS_F.md", "tests/prueba_teclas_f_1276.py", "tests/asm/hkey_1276.asl", "docs/PARCHE_1275_OTRO_ARRANQUE.md", "tests/test_pc_otro_arranque_1275.c", "docs/PARCHE_1274_COMO_IBM.md", "tests/test_pc_como_ibm_1274.c", "docs/PARCHE_1273_REINICIO.md", "tests/test_pc_reinicio_1273.c", "docs/PARCHE_1272_RATON_DOS.md", "tests/test_pc_raton_dos_1272.c", "docs/PARCHE_1271_MAC_LIBRE.md", "tests/test_mac_libre_1271.c", "docs/PARCHE_1270_APAGAR.md", "tests/test_pc_apm_1270.c", "docs/PARCHE_1269_MAS_DEPRISA.md", "src/apps/pc_cpu_rap.inc", "tests/test_pc_deprisa_1269.c", "docs/PARCHE_1268_MIDI.md", "src/apps/pc_midi.inc", "tests/test_pc_midi_1268.c", "docs/PARCHE_1267_PUNTERO.md", "tests/test_pc_puntero_1267.c", "docs/PARCHE_1266_ARRANQUE_CD.md", "src/apps/pc_torito.inc", "tests/test_pc_torito_1266.c", "docs/PARCHE_1265_BIOS.md", "tests/test_pc_bios_1265.c", "docs/PARCHE_1264_SIESTA.md", "tests/test_pc_siesta_1264.c", "docs/PARCHE_1263_EMM386.md", "tests/test_pc_emm_1263.c", "docs/PARCHE_1262_VELOCIDAD.md", "docs/PARCHE_1261_UNIDADES.md", "docs/PARCHE_1260_RATON_PILA.md", "docs/PARCHE_1259_WINDOWS_95.md", "docs/PARCHE_1258_AZAR.md", "docs/PARCHE_1257_RATON_PAUSA.md", "docs/PARCHE_1256_ADELANTO.md", "src/apps/maq_adelanto.h", "docs/PARCHE_1255_CUADRO.md", "docs/PARCHE_1254_NITIDEZ.md", "docs/PARCHE_1253_DISQUETES.md", "docs/PARCHE_1252_BARRAS.md", "src/apps/maq_barra.h", "docs/PARCHE_1251_LISA.md", "src/apps/lisa_maq.c", "src/apps/lisa_maq.h", "docs/PARCHE_1250_AP1_MONITOR.md", "src/apps/ap1_monitor.inc", "tests/asm/ap1_monitor_1250.s", "docs/PARCHE_1249_MAC_QUADRA.md", "src/apps/mac_040.c", "docs/PARCHE_1248_MAC_040.md", "src/apps/mac_cpu_040.inc", "docs/PARCHE_1247_MAC_DISCOS.md", "docs/PARCHE_1244_MAC_LC.md", "src/apps/mac_lc.c", "src/apps/mac_egret.c", "docs/PARCHE_1243_APPLE_1_Y_II.md", "docs/PARCHE_1242_MAC_IICI.md", "docs/PARCHE_1241_MAC_MAS.md", "docs/PARCHE_1240_MAQ_NUCLEO.md", "docs/PARCHE_1239_CERROJOS_64.md", "docs/PARCHE_1238_LANZAR_RAPIDO.md", "docs/PARCHE_1237_QUE_INSTALAR.md", "docs/PARCHE_1236_DISCO_DE_CADA_UNO.md", "docs/PARCHE_1235_MAC_MEMORIA.md", "docs/PARCHE_1234_PC_WINDOWS.md", "docs/PARCHE_1233_MAQ_DISCOS.md", "docs/PARCHE_1232_EXFAT_AL_DIA.md", "docs/PARCHE_1231_CONCTEST_UNIDADES.md", "docs/PARCHE_1230_MENOS_ESPERAS.md", "docs/PARCHE_1229_MAQ_HILOS.md", "docs/PARCHE_1228_FICHAS_DATOS.md", "docs/PARCHE_1227_FICHAS.md", "src/apps/maq_fichas.txt", "src/apps/maq_ficha.c", "src/apps/maq_foto.c", "docs/PARCHE_1226_MAC_IICX.md", "tests/prueba_somamac_color_1226.py", "tests/mac_rom_1226.dat", "docs/PARCHE_1225_MAC_030.md", "tools/mac_prueba_cpu.py", "docs/PARCHE_1224_MAC_VENTANA.md", "src/user/macsvc.c", "src/core/mac_abi.h", "tests/prueba_somamac_1224.py", "docs/PARCHE_1223_MAC_HFS.md", "docs/PARCHE_1222_MAC.md", "src/apps/mac_*.[ch]", "src/apps/mac_*.inc", "tests/*mac_*_12*.[ch]", "tests/asm/mac_*"],
        "SOMA MAC: los primeros Macintosh (procesador 68000, maquina, discos y ventana)"),
    "soma-pc": (["docs/SOMA_PC.md", "docs/PARCHE_1246_PC_TECLADO.md", "docs/PARCHE_1245_PC_CIRRUS.md", "src/apps/pc_cirrus.c", "docs/PARCHE_1221_PC_VOODOO.md", "src/apps/pc_vudu.c", "docs/PARCHE_1220_PC_IDE.md", "src/apps/pc_ide.c", "docs/PARCHE_1219_PC_CD.md", "src/apps/pc_cd.c", "docs/PARCHE_1218_PC_ASPECTO.md", "src/apps/pc_aspecto.c", "docs/PARCHE_1217_PC_286_MMX.md", "tools/pc_prueba_mmx.c", "docs/PARCHE_1216_PC_TECLADO.md", "docs/PARCHE_1215_PC_SB16.md", "docs/PARCHE_1214_PC_SVGA.md", "docs/PARCHE_1213_PC_PENTIUM.md", "tools/pc_prueba_486.c", "docs/PARCHE_1212_PC_X87.md", "tools/pc_prueba_x87.c", "tools/pc_prueba_x87i.c", "docs/PARCHE_1211_PC_JUEGOS.md", "docs/PARCHE_1210_PC_COMPLETA.md", "src/ui/gui_pc_completa.c", "docs/PARCHE_1209_PC_386.md", "docs/PARCHE_1208_PC_PROTEGIDO.md", "docs/PARCHE_1207_PC_SONIDO.md", "docs/PARCHE_1206_PC_VGA.md", "tools/pc_prueba_vga.py", "docs/PARCHE_1205_PC_COMPARTIDA.md", "src/core/pc_red_abi.h", "docs/PARCHE_1204_PC_DISCO.md", "docs/PARCHE_1203_PC_VENTANA.md", "src/user/pcsvc.c", "src/core/pc_abi.h", "tests/prueba_somapc_*.py", "docs/PARCHE_1202_PC_MAQUINA.md", "docs/PARCHE_1201_PC_CPU.md", "src/apps/pc_*.[ch]", "src/apps/pc_*.inc", "tests/*pc_*_12*.[ch]", "tests/asm/pc_*", "tools/pc_prueba_cpu.py"],
        "SOMA PC: el ordenador con MS-DOS (procesador x86, maquina, BIOS y ventana)"),
    "observatorio": (["docs/PARCHE_1078_OBS_REPASO.md", "docs/PARCHE_1077_OBS_CIERRE.md", "docs/PARCHE_1076_OBS_GRABADORA.md", "docs/PARCHE_1075_OBS_HILOS.md", "docs/PARCHE_1074_OBS_FOCO.md", "docs/PARCHE_1073_OBS_MEDIR.md", "docs/PARCHE_1072_OBS_MOVIMIENTO.md", "docs/PARCHE_1071_OBS_PLANO.md", "docs/PARCHE_1070_OBS_ESFERA.md", "docs/PARCHE_1069_OBS_POSICION.md", "docs/PARCHE_1068_OBS_METADATOS.md", "docs/PARCHE_1067_OBS_PREGUNTA.md", "docs/PARCHE_1066_OBS_NOMBRES.md", "docs/PARCHE_1065_OBS_APP.md", "docs/PARCHE_1064_OBS_BLUETOOTH.md", "docs/PARCHE_1063_OBS_WIFI.md", "docs/PARCHE_1062_OBS_NUCLEO.md", "docs/OBSERVATORIO.md", "src/apps/obs_*.[ch]", "src/apps/obs_*.inc", "src/core/obs_*.h", "src/arch/x86_64/iwl_obs.inc", "tests/test_obs_*.c", "tests/prueba_observatorio.py"],
            "el Observatorio: lo que se oye por Wi-Fi y Bluetooth alrededor, sin conectarse a nada"),
    "red": (["src/net/*.[ch]", "tests/test_red_hostil_340.c", "tests/fuzz_net.c", "tests/test_httpd_policy.c",
             "docs/PARCHE_340_RED_HOSTIL.md"],
            "la pila de red del nucleo: TCP/IP, DNS, DHCP y el panel web"),   # SOMA_340_RED_HOSTIL
    # SOMA_377_GITHUB: las aplicaciones de los parches 357 a 376
    "contactos": (["src/apps/contactos*.[ch]", "src/agent/shell_contactos.c", "tests/*contactos*_357*", "docs/PARCHE_357_CONTACTOS.md"],
                  "Contactos: libreta con fotos, vCard y cumpleanos"),
    "hoja": (["src/apps/hoja*.[ch]", "src/apps/hoja*.inc", "src/agent/shell_hoja.c", "tests/*hoja*_35[89]*", "tests/*hoja*_360*", "docs/PARCHE_3[56][890]_HOJA*.md"],
             "la Hoja de calculo: motor, formatos, ventana, graficos e IA"),
    "textos": (["src/apps/doc.[ch]", "src/apps/doc_*.[ch]", "src/apps/oficina.[ch]", "src/agent/shell_textos.c", "tests/*doc*_368*", "tests/*textos_368*",
                "tests/*oficina_369*", "tests/*doc*_431*", "tests/*doc*_439*", "tests/*doc*_440*", "tests/*doc*_444*", "tests/*doc*_445*", "tests/stubs_textos/*", "docs/PARCHE_368_PROCESADOR.md", "docs/PARCHE_369_OFICINA.md", "docs/PARCHE_431_FORMATO.md", "docs/PARCHE_439_PARRAFO.md",
                "docs/PARCHE_440_PAGINA.md", "docs/PARCHE_444_TABLAS.md", "docs/PARCHE_445_IMAGENES.md",
                "docs/PARCHE_934_COMENTARIOS.md", "tests/test_comentarios_934.c",
                "docs/PARCHE_935_ODT_COMENTARIOS.md", "tests/test_odt_comentarios_935.c"],   # SOMA_934_COMENTARIOS
               "el Procesador de textos y la oficina con IA"),
    "ssh": (["src/apps/ssh_*.[ch]", "src/apps/vt_core.[ch]", "src/net/ssh_proto.[ch]", "src/core/ssh_abi.h", "src/agent/shell_ssh.c", "tests/*ssh*_370*",
             "tests/test_vt_370.c", "docs/PARCHE_370_SSH.md"],
            "el cliente SSH"),
    "vpn": (["src/apps/vpn_*.[ch]", "src/net/vpn.[ch]", "src/net/wg_core.[ch]", "src/agent/shell_vpn.c", "tests/*vpn*_371*", "tests/wg_cli_371.c", "docs/PARCHE_371_VPN.md"],
            "la VPN WireGuard"),
    "megadrive": (["src/apps/md_*.[ch]", "src/apps/sms.[ch]", "src/apps/emu_sis.[ch]", "src/apps/nes.[ch]", "src/apps/cpu6502.[ch]", "src/apps/snes*.[ch]", "src/apps/cpu65816.[ch]", "src/apps/spc700.[ch]",
                   "src/agent/shell_megadrive.c", "tests/*_372*", "tests/*sms*_378*", "tests/*nes*_379*", "tests/*snes*_380*", "tools/sst_convierte.py", "src/core/mandos.[ch]", "tests/*mandos*_382*", "docs/PARCHE_382_MANDOS.md", "docs/PARCHE_383_DUALSENSE.md", "docs/PARCHE_384_ROMS_USB.md", "docs/PARCHE_385_ROMS_MODELOS.md", "docs/PARCHE_386_CI_GCC15.md",
                   "docs/PARCHE_372_MEGADRIVE.md", "docs/PARCHE_378_MASTER_SYSTEM.md", "docs/PARCHE_379_NES.md", "docs/PARCHE_380_SNES.md",
                   "src/apps/a26*.[ch]", "tests/*a26*_690*", "tools/a26_paletas.py", "docs/PARCHE_690_ATARI2600.md", "docs/PARCHE_691_ATARI_MANDOS.md",
                   "src/apps/ng*.[ch]", "tests/*ng*_692*", "src/core/emu_abi.h", "src/user/emusvc.c", "docs/PARCHE_692_NEOGEO.md", "docs/PARCHE_1400_NEOGEO_VIDEO.md", "tests/test_ng_1400.c", "docs/PARCHE_1401_NEOGEO_INSPECTOR.md", "tests/test_ng_1401.c", "tests/prueba_neogeo_grande_1401.py", "docs/PARCHE_1402_NEOGEO_BIOS.md", "docs/PARCHE_1403_NEOGEO_MONTON.md", "docs/PARCHE_1404_COMPLETA_TURNO.md", "docs/PARCHE_1405_NEOGEO_ZIP.md", "docs/PARCHE_1406_NEOGEO_CHIPS.md", "docs/PARCHE_1407_NEOGEO_ENSAMBLADOR.md", "docs/PARCHE_1408_NEOGEO_PROYECTO.md", "tests/test_ng_1408.c", "tests/prueba_neogeo_proyecto_1408.py", "tests/prueba_neogeo_motor_1410.py", "src/apps/neo_proy.[ch]", "docs/PARCHE_1443_NEOGEO_MARCADOR.md", "tests/test_ng_1443.c", "docs/PARCHE_1442_NEOGEO_PISADAS.md", "tests/test_ng_1442.c", "docs/PARCHE_1441_NEOGEO_GRABA.md", "tests/test_ng_1441.c", "docs/PARCHE_1440_NEOGEO_SUGIERE.md", "tests/test_ng_1440.c", "docs/PARCHE_1439_NEOGEO_BUSCA.md", "tests/test_ng_1439.c", "docs/PARCHE_1438_NEOGEO_CAPAS.md", "tests/test_ng_1438.c", "docs/PARCHE_1437_NEOGEO_GOLPES.md", "tests/test_ng_1437.c", "docs/PARCHE_1436_NEOGEO_ENCOGE.md", "tests/test_ng_1436.c", "docs/PARCHE_1435_NEOGEO_TECLAS.md", "tests/test_ng_1435.c", "docs/PARCHE_1434_NEOGEO_DESMONTADO.md", "tests/test_ng_1434.c", "tests/prueba_neogeo_desmontado_1434.py", "docs/PARCHE_1433_DECO_CORTOS.md", "tests/test_deco_1433.c", "docs/PARCHE_1432_NEOGEO_SUELO.md", "tests/test_ng_1432.c", "docs/PARCHE_1431_NEOGEO_MIDI.md", "tests/test_ng_1431.c", "docs/PARCHE_1430_NEOGEO_COMPARA.md", "tests/test_ng_1430.c", "docs/PARCHE_1429_NEOGEO_ORDENES.md", "tests/test_ng_1429.c", "tests/prueba_neogeo_pasos_1429.py", "docs/PARCHE_1428_NEOGEO_LUCHA.md", "tests/test_ng_1428.c", "docs/PARCHE_1427_NEOGEO_ZONAS.md", "tests/test_ng_1427.c", "docs/PARCHE_1426_NEOGEO_PASOS.md", "tests/test_ng_1426.c", "docs/PARCHE_1425_NEOGEO_CAJAS.md", "tests/test_ng_1425.c", "docs/PARCHE_1424_NEOGEO_RAPIDO.md", "tests/test_ng_1424.c", "docs/PARCHE_1423_NEOGEO_GENEROS.md", "tools/neo_arte_generos.py", "tests/test_ng_1423.c", "docs/PARCHE_1422_NEOGEO_LINEAS.md", "src/apps/neo_est_cop.inc", "tests/test_ng_1422.c", "docs/PARCHE_1421_NEOGEO_CALIBRA.md", "tests/test_ng_1421.c", "docs/PARCHE_1420_NEOGEO_AVENTURA.md", "src/apps/neo_est_lis.inc", "tools/neo_arte_faro.py", "tests/test_ng_1420.c", "docs/PARCHE_1419_NEOGEO_DEPURADOR.md", "src/apps/ng_depura.h", "src/apps/neo_est_dep.inc", "tests/test_ng_1419.c", "docs/PARCHE_1418_NEOGEO_IA.md", "tests/test_ng_1418.c", "src/apps/neo_est_ia.inc", "docs/PARCHE_1417_NEOGEO_PRUEBAS.md", "tests/test_ng_1417.c", "src/apps/neo_prue.c", "src/apps/neo_prue.h", "src/apps/neo_est_pru.inc", "docs/PARCHE_1416_NEOGEO_HISTORIA.md", "tests/test_ng_1416.c", "src/apps/neo_est_his.inc", "src/apps/neo_textos.h", "docs/PARCHE_1415_NEOGEO_PARTIDA.md", "tests/test_ng_1415.c", "tests/ng_mot_1415.h", "src/apps/neo_tex.inc", "docs/PARCHE_1414_NEOGEO_MUSICA.md", "tests/test_ng_1414.c", "src/apps/neo_est_son.inc", "src/apps/neo_est_sac.inc", "docs/PARCHE_1413_NEOGEO_DIBUJO.md", "tests/test_ng_1413.c", "docs/PARCHE_1412_NEOGEO_NIVELES.md", "tests/test_ng_1412.c", "docs/PARCHE_1411_NEOGEO_ESTUDIO.md", "docs/NEOGEO_ESTUDIO.md", "src/apps/neo_est*", "src/apps/neo_juego.h", "src/apps/md_atras.inc", "src/apps/md_estudio.inc", "tests/test_ng_1411.c", "tests/ng_est_1411.h", "tests/prueba_neogeo_estudio_1411.py", "docs/PARCHE_1410_NEOGEO_MOTOR.md", "docs/NEOGEO_JUEGO.md", "src/apps/neo_dat*", "src/apps/neo_son*", "tests/test_ng_1410.c", "tools/neo_arte.py", "src/apps/neo_motor/*/*.*", "src/apps/neo_motor/*/*/*.*", "src/apps/md_proyecto.inc", "tools/neo_plantilla_hace.py", "docs/PARCHE_1409_NEOSCRIPT.md", "docs/NEOSCRIPT.md", "src/apps/neo_ns*", "tests/test_ng_1409.c", "tests/asm/ng_1409*", "docs/NEOGEO_ENSAMBLADOR.md", "tests/test_ng_1407.c", "tests/ng_ens_1407.h", "tests/asm/ng_1407_hace.py", "src/apps/neo_ens.c", "src/apps/neo_ens.h", "tests/test_ng_1406.c", "src/apps/ng_chip.inc", "tests/test_ng_1405.c", "tests/test_ng_1402.c", "tests/ng_cart_1402.h", "tests/asm/ng_1402.s", "src/apps/ng_bios.s", "tools/ng_bios_hace.py", "docs/PARCHE_693_NEOGEO_SONIDO.md", "tests/*ngson*_693*", "docs/PARCHE_694_NEOGEO_ZIP.md", "tests/*ng_zip_694*", "tests/*ngzip*_694*", "docs/PARCHE_884_NEOGEO_ZIP.md", "tests/ng_zip_884.py", "docs/PARCHE_885_SIN_DESGARRO.md", "src/arch/x86_64/barrido.[ch]", "tests/test_barrido_885.c", "docs/PARCHE_886_GRABAR_60.md", "tests/prueba_grabar_60_886.py",
                   "src/apps/emu_filtro.[ch]", "tests/*filtro_695*", "docs/PARCHE_695_FILTROS.md",
                   "src/apps/emu_medida.[ch]", "tests/*_759*", "docs/PARCHE_759_BANCO_SNES.md",   # SOMA_759_BANCO_SNES
                   "src/apps/emu_ritmo.h", "tests/*_795*", "docs/PARCHE_795_RITMO.md",   # SOMA_795_RITMO
                   "docs/PARCHE_796_CAMINO.md",   # SOMA_796_CAMINO
                   "docs/PARCHE_797_CRT.md",   # SOMA_797_CRT
                   "docs/PARCHE_798_JUEGOTECA_FLUIDA.md",   # SOMA_798_JUEGOTECA_FLUIDA
                   "src/apps/juegoteca*.[ch]", "src/apps/juegoteca/*.txt", "tools/juegoteca_gen.py", "tests/*juegoteca*", "docs/PARCHE_696_JUEGOTECA.md",
                   "src/apps/md_juegoteca.inc", "docs/PARCHE_697_JUEGOTECA_VENTANA.md",
                   "src/apps/jt_caratula.[ch]", "tests/*caratula_698*", "docs/PARCHE_698_CARATULAS.md",
                   "tests/banco_caratulas_760.c", "docs/PARCHE_760_CARATULAS_YA.md",   # SOMA_760_CARATULAS_YA
                   "tests/test_caratulas_todas_834.py", "docs/PARCHE_834_*.md",   # SOMA_834_CARATULAS_TODAS
                   "tests/test_fisico_835.py", "docs/PARCHE_835_*.md",   # SOMA_835_FISICO
                   "docs/PARCHE_836_*.md", "tests/test_srcfs_pack.py",   # SOMA_836_FUENTES_RESPALDO
                   "tests/test_trackpad_rescate_837.py", "docs/PARCHE_837_*.md",   # SOMA_837_TRACKPAD_RESCATE
                   "tests/test_wasm_838.py", "tests/test_web_wasm_838.c", "tests/gen_wasm_838.py", "tests/web_wasm_838_casos.h", "docs/PARCHE_838_*.md",   # SOMA_838_WASM_EXCEPCIONES
                   "tests/test_wasm_839.py", "tests/test_web_wasm_839.c", "tests/gen_wasm_839.py", "tests/web_wasm_839_casos.h", "docs/PARCHE_839_*.md",   # SOMA_839_WASM_SIMD
                   "src/apps/web_js_worker.c", "tests/test_worker_840.py", "tests/test_web_worker_840.c", "docs/PARCHE_840_*.md",   # SOMA_840_WEB_WORKERS
                   "src/apps/web_js_atomics.c", "tests/test_hilos_841.py", "tests/test_web_hilos_841.c", "tests/gen_wasm_841.py", "tests/web_wasm_841_casos.h", "docs/PARCHE_841_*.md",   # SOMA_841_HILOS
                   "tests/test_scripts_grandes_842.py", "docs/PARCHE_842_*.md",   # SOMA_842_SCRIPTS_GRANDES
                   "tests/banco_js_843.c", "tests/test_regex_843.c", "tests/gen_regex_843.py", "tests/regex_843_casos.h", "docs/PARCHE_843_*.md",   # SOMA_843_REGEX_RAPIDO
                   "tests/test_jpeg_rapido_844.c", "tests/banco_pagina_844.c", "tests/datos/img_844/*", "docs/PARCHE_844_*.md",   # SOMA_844_IMAGENES_RAPIDAS
                   "tests/test_f64_hw_845.c", "docs/PARCHE_845_*.md",   # SOMA_845_F64_HW
                   "tests/test_lexer_846.c", "docs/PARCHE_846_*.md",   # SOMA_846_LEXER_RAPIDO
                   "tests/test_enteros_847.c", "tests/gen_enteros_847.py", "tests/enteros_847_casos.h", "docs/PARCHE_847_*.md",   # SOMA_847_ENTEROS_53
                   "tests/test_numero_848.c", "tests/gen_numero_848.py", "tests/numero_848_casos.h", "docs/PARCHE_848_*.md",   # SOMA_848_NUMERO_A_TEXTO
                   "tests/test_red_actual_849.c", "docs/PARCHE_849_*.md",   # SOMA_849_RED_ACTUAL
                   "tests/test_scripts_enormes_850.c", "docs/PARCHE_850_*.md",   # SOMA_850_SCRIPTS_ENORMES
                   "tests/test_memoria_851.py", "docs/PARCHE_851_*.md",   # SOMA_851_MEMORIA_GRANDE
                   "tests/test_rastro_852.py", "docs/PARCHE_852_*.md",   # SOMA_852_RASTRO_RATON
                   "tests/test_duplicados_853.c", "docs/PARCHE_853_*.md",   # SOMA_853_DUPLICADOS
                   "tests/test_exporta_854.c", "tests/prueba_juegoteca_854.py", "src/apps/md_exporta.inc", "docs/PARCHE_854_*.md",   # SOMA_854_JUEGOTECA_EXPORTA
                   "docs/PARCHE_855_*.md",   # SOMA_855_DUPLICADOS_FLUIDOS
                   "docs/PARCHE_856_*.md",   # SOMA_856_YOUTUBE_ARRANCA
                   "docs/PARCHE_857_*.md",   # SOMA_857_EMULADOR_FLUIDO
                   "docs/PARCHE_858_*.md",   # SOMA_858_CHATGPT
                   "docs/PARCHE_859_*.md",   # SOMA_859_WEBS
                   "docs/PARCHE_860_*.md",   # SOMA_860_WEBS2
                   "tools/juegoteca_catalogo.py", "docs/PARCHE_714_JUEGOTECA_COMPLETA.md",
                   "src/apps/tms9918.[ch]", "src/apps/sn76489.[ch]", "src/apps/sg.[ch]", "tests/*sg_*703*", "tests/asm/*", "tools/ihx_a_bin.py", "tools/rom_prueba_py.py", "docs/PARCHE_703_SG1000.md",
                   "src/apps/coleco.[ch]", "tests/*coleco_704*", "tests/cv_*704*", "docs/PARCHE_704_COLECOVISION.md",
                   "src/apps/msx.[ch]", "src/apps/ay8910.[ch]", "tests/*msx*705*", "docs/PARCHE_705_MSX.md",
                   "src/apps/huc6280.[ch]", "src/apps/pce.[ch]", "tests/*pce*706*", "docs/PARCHE_706_PCENGINE.md",
                   "src/apps/gb.[ch]", "tests/*gb*707*", "docs/PARCHE_707_GAMEBOY.md",
                   "src/apps/a78.[ch]", "tests/*a78*708*", "docs/PARCHE_708_ATARI7800.md",
                   "src/apps/v30mz.[ch]", "src/apps/ws.[ch]", "tests/*ws*709*", "docs/PARCHE_709_WONDERSWAN.md",
                   "src/apps/arm7.[ch]", "src/apps/gba*.[ch]", "src/apps/dmg_son.[ch]", "tests/*gba*710*", "docs/PARCHE_710_GBA.md",
                   "src/apps/sh2.[ch]", "src/apps/s32x.[ch]", "tests/*32x*711*", "tests/asm/s32x_*", "docs/PARCHE_711_32X.md",
                   "src/apps/w65c02.[ch]", "src/apps/lynx*.[ch]", "tests/*lynx*712*", "tests/asm/lynx_712.s", "docs/PARCHE_712_LYNX.md",
                   "src/apps/tlcs900.[ch]", "src/apps/ngp.[ch]", "tests/*ngp*713*", "docs/PARCHE_713_NGP.md",
                   "src/apps/disco.[ch]", "src/apps/ngcd.[ch]", "tests/*ngcd*715*", "tests/asm/ngcd_715*", "docs/PARCHE_715_NEOGEO_CD.md",
                   "src/apps/mcd.[ch]", "tests/*mcd*716*", "tests/asm/mcd_716*", "docs/PARCHE_716_MEGACD.md",
                   "src/apps/emu_filtro.[ch]", "docs/PARCHE_717_REVISION_USUARIO.md",
                   "src/apps/md_vdp.[ch]", "src/apps/md_core.c", "tests/test_md_718.c", "tests/md_rom_718.py", "tests/asm/md_718*", "docs/PARCHE_718_MD_FLUIDEZ.md",
                   "src/apps/lynx_suzy.c", "tests/test_lynx_712.c", "docs/PARCHE_719_CONSOLAS_RITMO.md",
                   "src/apps/juegoteca.[ch]", "src/apps/md_app.c", "src/apps/md_juegoteca.inc", "docs/PARCHE_720_CARPETA_ROMS.md",
                   "src/apps/juegoteca/libres.tsv", "tools/juegoteca_libres.py", "tools/juegoteca_gen.py", "src/apps/jt_caratula.c", "docs/PARCHE_721_DESCARGAS.md",
                   "src/apps/md_iconos.inc", "docs/PARCHE_722_ICONOS.md",
                   "src/apps/mdpy*", "tools/mdpy_motor_hace.py", "tests/test_mdpy_723.c", "tests/test_coder_md_723.c", "docs/PARCHE_723_CREADOR_MD.md",
                   "src/apps/ng.[ch]", "tests/test_ng_692.c", "tests/test_ngzip_694.c", "tests/ng_zip_694.py", "docs/PARCHE_724_BARRAS_NEOGEO.md",
                   "src/apps/a78.[ch]", "tests/test_a78_708.c", "tests/test_caratula_698.c", "src/apps/jt_caratula.[ch]", "src/apps/coder_app.[ch]", "docs/PARCHE_725_CONSOLAS_REVISION.md",
                   "src/agent/jugador.[ch]", "src/apps/md_jugador.inc", "tests/test_jugador_726.c", "docs/PARCHE_726_JUGADOR.md",
                   "docs/PARCHE_727_MANDO_SOFA.md", "docs/PARCHE_728_CAJAS.md", "docs/PARCHE_729_PANTALLA_COMPLETA.md",
                   "tools/juegoteca_auditoria.py", "tools/juegoteca_sagas.py", "docs/PARCHE_730_SINOPSIS.md",
                   "src/apps/deco*.[ch]", "src/apps/md_deco.inc", "src/core/deco_abi.h", "src/user/decosvc.c", "tests/test_deco_731.c", "docs/PARCHE_731_DECONSTRUCTOR.md", "tests/test_deco_774.c", "docs/PARCHE_774_DECO_COMPLETO.md", "docs/PARCHE_775_DECO_GRAFICOS.md", "tests/test_deco_776.c", "docs/PARCHE_776_DECO_MD_COMPLETO.md", "tests/test_deco_887.c", "docs/PARCHE_887_DECO_MUSICA.md", "tests/test_deco_889.c", "docs/PARCHE_889_DECO_MD_COMPRIMIDOS.md", "tests/test_deco_777.c", "docs/PARCHE_777_DECO_NES.md", "tests/test_deco_778.c", "docs/PARCHE_778_DECO_SMS.md", "tests/test_deco_779.c", "docs/PARCHE_779_DECO_SNES.md", "tests/test_deco_780.c", "docs/PARCHE_780_DECO_PCE.md", "tests/test_deco_781.c", "tests/gba_rom_781.py", "tests/asm/gba_781/*", "docs/PARCHE_781_DECO_GBA.md", "tests/test_deco_782.c", "docs/PARCHE_782_DECO_A26.md", "tests/test_deco_783.c", "docs/PARCHE_783_DECO_SG.md", "tests/test_deco_784.c", "docs/PARCHE_784_DECO_MSX.md", "tests/test_deco_785.c", "docs/PARCHE_785_DECO_CV.md", "tests/test_deco_786.c", "docs/PARCHE_786_DECO_A78.md", "tests/test_deco_787.c", "docs/PARCHE_787_DECO_NG.md", "tests/test_deco_788.c", "docs/PARCHE_788_DECO_WS.md", "tests/test_deco_789.c", "docs/PARCHE_789_DECO_LYNX.md", "tests/test_deco_790.c", "docs/PARCHE_790_DECO_32X.md", "tests/test_deco_791.c", "docs/PARCHE_791_DECO_C64.md", "tests/test_deco_792.c", "docs/PARCHE_792_DECO_CPC.md", "tests/test_deco_793.c", "docs/PARCHE_793_DECO_NGP.md", "tests/test_deco_734.c", "docs/PARCHE_734_DECONSTRUCTOR_MD.md", "docs/PARCHE_735_CARATULAS_ATARI.md", "docs/PARCHE_737_LISTA_ROMS.md", "docs/PARCHE_738_ROM_DISCO_ZIP.md", "docs/PARCHE_739_CONSOLAS_RAPIDAS.md", "docs/PARCHE_740_TODAS_LAS_ROM.md", "docs/PARCHE_741_CBIOS.md", "docs/PARCHE_736_AMSTRAD_CPC.md", "docs/PARCHE_742_BUSCA_POCO_A_POCO.md", "docs/PARCHE_743_CUADRO_RAPIDO.md", "docs/PARCHE_744_COMMODORE64.md", "docs/PARCHE_745_JUEGOTECA_PULIDA.md", "docs/PARCHE_746_SIN_SOLAPES.md", "docs/PARCHE_747_GUIA.md", "docs/PARCHE_748_FLUIDEZ.md", "docs/PARCHE_749_NOTAS_PROPORCIONALES.md", "src/apps/c64*.[ch]", "tests/test_c64_744.c", "src/apps/cpc*.[ch]", "tests/test_cpc_736.c", "src/apps/emu_bios_libres.[ch]", "src/apps/jt_consolas_img.[ch]", "src/ui/textfield.[ch]", "third_party/cbios/LEEME.md", "third_party/retroarch_assets/LEEME.md", "tests/c64_prueba_744.py", "tests/prueba_consolas_577.py", "docs/PARCHE_733_GESTOR_DESCARGAS.md", "docs/PARCHE_750_GITHUB.md",   # SOMA_734_DECONSTRUCTOR_MD
                   "src/apps/md_roms.inc", "src/apps/md_elige.inc", "src/apps/md_desc.inc", "docs/PARCHE_732_CONSOLAS_ARREGLOS.md"],
                  "Consolas: 25 sistemas (de la Atari 2600 a la Game Boy Advance, CPC y C64), la Juegoteca, el jugador y el Deconstructor"),
    "matematico": (["src/apps/mate*.[ch]", "src/apps/calc_app.[ch]", "src/agent/matematico.[ch]", "src/agent/shell_mate.c", "tests/*mate*_37[34]*",
                    "tests/*calc_373*", "tests/*graf*_376*", "docs/PARCHE_37[346]_*.md"],
                   "el motor matematico, la Calculadora, las graficas y el matematico"),
    "pruebas": (["docs/NAVEGADOR_SIGUE.md,", "tools/banco_web/frente_a_chrome.sh,", "tools/banco_web/frente_a_chrome.js,", "tools/banco_web/red_sesion.py,", "tools/prueba_cambios.py", "docs/PARCHE_1020_RELEVO.md", "tools/soak_check.py,", "tests/test_soak_393.py", "docs/PARCHE_1017_PRUEBALARGA.md", "docs/PARCHE_958_CI_MAKE.md", "docs/PARCHE_957_MAC_947.md", "docs/PARCHE_956_PRUEBAS_AL_DIA.md", "tools/soma_viva.py", "tests/test_soma_viva_955.py", "docs/PARCHE_955_SOMA_VIVA.md", "tools/pruebas_rapidas.py", "tools/cc_cache.py", "tools/prueba_cambios.py", "tests/test_comprueba_cambios_946.py", "docs/PARCHE_946_COMPRUEBA_CAMBIOS.md", "tools/prueba_aarch64.py", "Makefile", "docs/PARCHE_374_PRUEBAS_RAPIDAS.md", "tests/test_ci_rapida_939.py", "docs/PARCHE_939_CI_RAPIDA.md", ".github/workflows/ci.yml"],
                "las pruebas: make test-rapido (paralelo y con cache) y make test-aarch64"),
    "compilar": (["Makefile", "ejecutar.py", "construyeimagen.py", "Dockerfile", "linker_*.ld", "protected.txt",
                  "aplicarparches.py", "publicar.py", "tests/test_publicar_751.py", "docs/PARCHE_751_PUBLICAR.md", "tools/cc_cache.py", "tests/test_cc_objetos_919.py", "docs/PARCHE_919_OBJETOS.md", "tests/stubs_fb_nada.c", "tests/test_stubs_fb_916.py", "docs/PARCHE_916_STUBS_FB.md", "tools/pruebas_sintaxis.py", "tests/test_github_verde_937.py", "docs/PARCHE_937_GITHUB_VERDE.md", "tests/test_aplicar_911.py", "docs/PARCHE_911_APLICAR_CONTENIDO.md", "docs/PARCHE_752_PUBLICAR_MAC.md", "docs/PARCHE_753_SESION.md", "docs/PARCHE_799_SESION_NTFS.md", "docs/PARCHE_754_LIMPIEZA.md", "docs/PARCHE_755_LEEME_IMAGEN.md", "docs/EMPEZAR_SESION.md", "tools/prepara_sesion.sh", "CLAUDE.md"],   # SOMA_751_PUBLICAR
                 "compilacion y arranque"),
    # SOMA_430_GITHUB: temas de los parches 387 a 429
    "minero": (["src/core/minero_*.[ch]", "src/core/ntfs.[ch]", "src/core/ntfsw.[ch]", "src/core/ext4.[ch]", "src/core/ext4w.[ch]", "src/core/fat.[ch]",
                "src/core/exfat.[ch]", "src/core/exfat_upcase.inc", "src/core/unidades.[ch]", "src/apps/minero*.[ch]", "tests/test_minero_*", "tests/prueba_minero_*",
                "tests/test_ntfs_408.*", "tests/test_ext4_409.*", "tests/test_ext4w_*", "tests/test_ntfsw_428.*", "tests/ntfs_revisa.py",
                "docs/PARCHE_40[89]_*.md", "docs/PARCHE_41[3-9]_*.md", "docs/PARCHE_42[0-57-9]_*.md"],
               "El Minero: discos internos (NTFS, ext4, FAT, exFAT), copiar, borrados, firmas, imagenes, clonar y escribir en ext4 y NTFS"),
    "seguridad": (["src/core/sesion.[ch]", "src/core/llavero.[ch]", "src/ui/gui_bloqueo.c", "src/agent/shell_seguridad.c", "src/agent/agent_lectura.h",
                   "src/agent/agent_ordenes.h", "src/agent/agent_protegidos.h", "src/core/wifi_politica.h", "src/apps/web_cors.h",
                   "tests/test_agent_lectura_387.c", "tests/test_wifi_politica_388.c", "tests/test_web_origen_390.c", "tests/test_parches_ia_392.py",
                   "tests/test_sesion_394.c", "tests/test_llavero_395.c", "tests/test_claves_red_397.c", "tests/test_ordenes_agente_398.c",
                   "docs/PARCHE_38[7-9]_*.md", "docs/PARCHE_39[0-2457-8]_*.md"],
                  "seguridad: bloqueo, llavero y lo que un agente no puede leer ni cambiar"),
    "primeros": (["src/ui/gui_primeros.c", "src/ui/primeros_logica.h", "tests/test_primeros_40*", "docs/PARCHE_40[0-36]_*.md"],
                 "el asistente de primeros pasos"),
    "iaservidor": (["tools/soma_lanzador.py", "tools/ia_equipo.py", "src/agent/llm_proto.[ch]", "src/agent/ia_ssh.[ch]", "src/apps/ia_prepara.[ch]",
                    "src/net/dns_ip.h", "tests/test_ia_equipo_410.*", "tests/test_ia_ssh_412.*", "tests/test_dns_ip_411.c", "docs/PARCHE_41[0-2]_*.md",
                    "tools/llm_server.py", "tests/test_seppia_537.py", "tests/prueba_seppia_qemu_537.py", "docs/PARCHE_53[67]_*.md", "src/agent/llm_limites*.inc"],   # SOMA_536_SEPPIA
                   "la IA de un servidor de la red: lanzador, IA.TXT y Preparar por SSH"),
    "fluidez": (["src/core/medidas.[ch]", "src/ui/gui_fotograma.c", "tests/test_medidas_396.c", "tests/test_soak_393.py",
                 "docs/GRAFICA_PLAN.md", "docs/PARCHE_1600_GPU_SONDA.md", "src/arch/x86_64/gpu_sonda.[ch]", "tests/test_gpu_sonda_1600.c", "tests/prueba_sonda_1600.py",
                 "docs/PARCHE_1601_BANCO.md", "src/core/banco_esc.[ch]", "src/core/banco_guion.h", "src/ui/gui_banco.c", "tests/test_banco_1601.c", "tests/prueba_banco_1601.py",
                 "docs/PARCHE_1602_CAMBIO_BUFER.md", "src/drivers/pantalla_ctl.h", "src/drivers/fb_cambio.h", "src/arch/x86_64/pc_bochs.[ch]", "tests/test_cambio_1602.c", "tests/prueba_cambio_1602.py",
                 "docs/PARCHE_1603_VIRTIO_GPU.md", "src/arch/x86_64/virtio_pci.[ch]", "src/arch/x86_64/virtio_gpu.[ch]", "src/arch/x86_64/vg_orden.h", "tests/test_virtio_gpu_1603.c", "tests/prueba_virtio_gpu_1603.py",
                 "docs/PARCHE_1604_PUNTERO.md", "tests/test_puntero_1604.c", "tests/prueba_puntero_1604.py",
                 "docs/PARCHE_1605_LATIDO_TRANSLUCIDO.md", "tests/test_orbe_1605.py", "tests/prueba_orbe_1605.py",
                 "docs/PARCHE_1606_CAPA_ARRASTRE.md", "src/ui/gui_capa.c", "tests/test_capa_1606.py", "tests/prueba_capa_1606.py",
                 "docs/PARCHE_1607_RITMO.md", "tests/test_ritmo_1607.py", "tests/prueba_ritmo_1607.py",
                 "docs/PARCHE_1608_INFORMES.md", "tests/test_informes_1608.py", "tests/prueba_informes_1608.py",
                 "docs/PARCHE_1609_SIN_CABLE.md", "tests/test_sin_cable_1609.c",
                 "docs/PARCHE_1610_ARRASTRE_LISO.md", "src/drivers/fb_liso.h", "tests/test_liso_1610.c",
                 "docs/PARCHE_1611_BANCO_PORTATIL.md", "docs/GRAFICA_T480S.md", "tests/prueba_velocidad_1611.py",
                 "docs/PARCHE_1612_RUEDA_CHARLA.md",
                 "docs/PARCHE_1613_RATON_QUIETO.md", "src/apps/raton_quieto.h", "tests/test_raton_quieto_1613.py", "tests/prueba_raton_quieto_1613.py",
                 "docs/PARCHE_1614_INTEL_CAMBIO.md", "src/arch/x86_64/pc_intel.[ch]", "tests/test_intel_cambio_1614.c", "tests/prueba_intel_cambio_1614.py",
                 "docs/PARCHE_1615_TERMINAL_QUIETA.md", "tests/prueba_terminal_quieta_1615.py",
                 "docs/PARCHE_1616_INTEL_PUNTERO.md", "tests/test_intel_puntero_1616.c", "tests/intel_simulada.h",
                 "docs/PARCHE_1617_INTEL_PLANO.md", "tests/test_intel_plano_1617.c", "tests/prueba_intel_plano_1617.py",
                 "docs/PARCHE_1618_SIN_GIRAR.md",
                 "docs/PARCHE_1619_BANCO_INTEL.md", "tests/prueba_banco_intel_1619.py",
                 "docs/PARCHE_1620_INTEL_MOTOR.md", "src/arch/x86_64/pc_intel_motor.[ch]", "tests/test_intel_motor_1620.c",
                 "docs/PARCHE_1621_TRES_MEMORIAS.md", "tests/test_tres_memorias_1621.py",
                 "docs/PARCHE_1622_INTEL_DE_SERIE.md",
                 "docs/PARCHE_1623_INTEL_CALCULO.md", "src/arch/x86_64/pc_intel_calculo.[ch]", "src/arch/x86_64/pc_intel_programas.h", "src/arch/x86_64/eu/filtro_crt.comp", "src/arch/x86_64/eu/filtro_reja.comp", "tools/eu_compila.py", "tests/eu_simulada.h", "tests/test_intel_calculo_1623.c",
                 "docs/PARCHE_1624_FILTRO_GRAFICA.md", "tests/prueba_filtro_grafica_1624.py",
                 "docs/PARCHE_1625_VIDEO_GRAFICA.md", "src/arch/x86_64/eu/video_yuv.comp", "tests/test_video_grafica_1625.py", "tests/prueba_video_grafica_1625.py",
                 "docs/PARCHE_1626_MODELADO_RAPIDO.md",
                 "docs/PARCHE_1627_INTEL_PANEL.md", "src/arch/x86_64/pc_intel_panel.[ch]", "tests/test_intel_panel_1627.c",
                 "docs/PARCHE_39[36]_*.md", "docs/PARCHE_40[4-57]_*.md", "docs/PARCHE_868_*.md", "tests/prueba_usb_fluido_868.py", "docs/PARCHE_882_*.md", "docs/PARCHE_888_DISCO_TARDE.md", "docs/PARCHE_1079_CARGA_DISCO.md", "docs/PARCHE_1080_OBS_ARREGLOS.md", "docs/PARCHE_1090_NAVEGA.md", "docs/PARCHE_1091_MENUS.md", "docs/PARCHE_1092_FIRME.md", "docs/PARCHE_1093_VISTOS.md", "docs/PARCHE_1094_ENCARGOS.md", "docs/PARCHE_1095_RESPUESTA.md", "docs/PARCHE_1096_CONTROLES.md", "docs/PARCHE_1097_SEGURO.md", "docs/PARCHE_1098_ENCAJE.md", "docs/PARCHE_1099_REALES.md", "docs/PARCHE_890_MEDIR_LECTURA.md", "docs/PARCHE_891_CERROJO_TURNO.md", "docs/PARCHE_892_EXFAT_BLOQUES.md", "docs/PARCHE_893_EXFAT_INDICE.md", "tests/test_exfat_indice_893.c", "tests/prueba_buscar_roms_893.py", "docs/PARCHE_894_BUSQUEDA_UNA.md", "tests/prueba_buscar_roms_894.py", "docs/PARCHE_895_LISTA_32000.md", "docs/PARCHE_896_DECO_ORIGEN.md", "tests/test_deco_896.c", "docs/PARCHE_897_VIDEO_ENTERO.md", "tests/mp4_intercala_897.py", "docs/PARCHE_898_DECO_TABLAS.md", "tests/test_deco_898.c", "docs/PARCHE_899_DECO_SLZ.md", "tests/test_deco_899.c", "docs/PARCHE_900_DECO_PERSONAJES.md", "tests/test_deco_900.c", "docs/PARCHE_901_DECO_IPS.md", "tests/test_deco_901.c", "docs/PARCHE_902_DECO_SONIDO_RUTINA.md", "tests/test_deco_902.c", "docs/PARCHE_903_MEDIR_VOLCADO.md", "tests/test_medida_903.c", "docs/PARCHE_904_LEER_BARRIDO.md", "tests/test_barrido_904.c", "docs/PARCHE_905_ATAR_RETRAZADO.md", "tests/test_atar_905.c", "docs/PARCHE_914_MEDIR_VISTOS.md", "docs/PARCHE_906_32X_JUEGOS.md", "tests/test_32x_906.c", "docs/PARCHE_920_32X_DATOS.md", "docs/PARCHE_922_Z80_VENTANA.md", "tests/test_32x_922.c", "docs/PARCHE_907_DECO_RECORRIDO.md", "tests/test_deco_907.c", "docs/PARCHE_917_PARTIDAS_SEGURAS.md", "tools/fuzz_partidas.py", "docs/PARCHE_915_RECORRIDO_TOPE.md", "docs/PARCHE_908_ISSUES.md", "tests/test_usb_908.c", "docs/PARCHE_909_BARRA_GRUPOS.md", "tests/prueba_barra_909.py", "docs/PARCHE_921_BARRA_FLOTANTE.md", "docs/PARCHE_924_INSTANCIAS.md", "docs/PARCHE_925_PANEL_SALUDO.md", "docs/PARCHE_926_SELECTOR.md", "docs/PARCHE_927_TEMA_BARRA.md", "docs/PARCHE_928_RUEDA_UNICA.md", "docs/PARCHE_929_TRANSICION.md", "docs/PARCHE_930_GRABADORA.md", "docs/PARCHE_931_CONSOLAS_COMPLETA.md", "docs/PARCHE_932_RECIENTES.md", "docs/PARCHE_936_CACHE_ATOMICA.md", "tests/test_cc_atomica_936.py", "docs/PARCHE_933_COPIAS_QUIETAS.md", "tests/test_copias_933.py", "tests/test_selector_932.c", "tests/test_consolas_931.py", "src/ui/gui_md_completa.c", "tests/test_grabadora_930.py", "tests/test_transicion_929.py", "tests/test_rueda_928.py", "tests/test_tema_barra_927.py", "src/ui/selector.h", "src/ui/selector_logica.h", "src/ui/selector.c", "tests/test_selector_926.c", "tests/prueba_selector_926.py", "tests/prueba_instancias_924.py", "tests/test_hz_barra_921.c", "docs/PARCHE_913_CONF_GUARDA.md", "src/core/medida_barrido.h", "tests/test_exfat_bloques_892.c", "tests/prueba_lectura_usb_890.py", "src/core/medida_es.h", "tests/test_medida_es_890.c", "tests/prueba_disco_fluido_882.py"],
                "fluidez del escritorio y la prueba larga; escribir en el pendrive sin parar el sistema (868); medir lo que cuesta leerlo (890)"),
    # SOMA_467_GITHUB: temas de los parches 431 a 466
    "compresor": (["src/apps/arc*.[ch]", "src/user/zdec.c", "tests/*arc*_46[0-2]*", "docs/PARCHE_46[0-2]_*.md"],
                  "el Compresor: ZIP, TAR, GZ, 7Z, XZ, BZ2, ZST, LZMA y RAR"),
    "partituras": (["src/apps/partitura*.[ch]", "src/apps/partitura_dibujo.inc", "src/apps/sinte.[ch]", "tests/*partitura*", "tests/test_sinte_451.c",
                    "docs/PARCHE_451_*.md", "docs/PARCHE_463_*.md"],
                   "Partituras: editor, sintetizador MIDI, MIDI/MusicXML/ABC y componer con la IA"),
    "problemas": (["src/apps/problema.[ch]", "src/apps/magnitudes.[ch]", "src/apps/mate_tex.[ch]", "src/apps/calc_problema.inc", "src/apps/calc_app.[ch]",
                   "src/agent/matematico.[ch]", "tests/test_problema_46*.c", "tests/test_calc_problema_464.c", "tests/test_unidades_466.c", "docs/PARCHE_46[4-6]_*.md"],
                  "problemas paso a paso: la IA dirige y la calculadora calcula (LaTeX, graficas, figuras, unidades, Maquetador)"),
    "wiki": (["src/apps/wiki*.[ch]", "src/apps/zim.[ch]", "src/apps/zstd_dec.[ch]", "tests/test_wiki_438.c", "docs/PARCHE_438_*.md",
              "src/apps/swk*.[ch]", "tools/zim_a_soma.c", "zim_a_soma.py", "tests/test_wiki_528.c", "tests/test_exfat_cadena_535.c",
              "docs/PARCHE_528_*.md", "docs/PARCHE_535_*.md"],   # SOMA_538_GITHUB
             "Wikipedia sin conexion (formato SWK; el .zim se prepara en el ordenador con zim_a_soma.py)"),
    "redlocal": (["src/apps/red.[ch]", "src/apps/red_gui.[ch]", "src/net/red_proto.[ch]", "tests/test_red_4*.c", "docs/PARCHE_437_*.md", "docs/PARCHE_450_*.md"],
                 "Red local: el mapa de los equipos de la red"),
    "horizonte": (["src/ui/gui_llave.c", "tests/test_llave_954.py", "docs/PARCHE_954_LLAVE.md", "src/ui/gui_salvo.c", "tests/test_salvo_953.c", "docs/PARCHE_953_A_SALVO.md", "tests/test_tildes_952.py", "docs/PARCHE_952_TILDES.md", "tests/test_uso_diario_951.py", "docs/PARCHE_951_USO_DIARIO.md", "src/drivers/fb.c", "src/drivers/fb.h", "tests/test_ventana_recortada_947.c", "docs/PARCHE_947_VENTANA_RECORTADA.md", "src/ui/gui_horizonte.c", "src/ui/gui_panel.c", "src/ui/gui_fondo.c", "src/ui/gui_pantalla.c", "src/ui/gui_borde.c", "src/ui/gui_voz.c",
                   "src/ui/gui_gelatina.c", "src/ui/gui_cajon.c", "src/ui/horizonte_*.h", "tests/test_barra_escondida_938.c", "docs/PARCHE_938_BARRA_ESCONDIDA.md", "tests/test_picos_barra_944.py", "docs/PARCHE_944_PICOS_BARRA.md", "tests/test_docks_suaves_945.*", "docs/PARCHE_945_DOCKS_SUAVES.md", "src/ui/esc_medida.[ch]", "tools/escritorio_banco.py", "tests/*_800*", "docs/PARCHE_800_*.md", "src/ui/gui_latido.c", "docs/PARCHE_801_*.md", "docs/PARCHE_802_*.md", "docs/PARCHE_803_*.md", "tests/test_latido_803.py", "docs/PARCHE_804_*.md", "tests/test_cuerpo_804.py", "docs/PARCHE_805_*.md", "tests/test_ventanas_805.py", "docs/PARCHE_806_*.md", "tests/test_vuelta_806.py", "docs/PARCHE_807_*.md", "tests/test_zona_807.py", "docs/PARCHE_808_*.md", "tests/test_mezcla_808.py", "docs/PARCHE_809_*.md", "tests/test_turno_809.py", "docs/PARCHE_810_*.md", "tests/test_turno_corto_810.py", "docs/PARCHE_811_*.md", "tests/test_resto_811.py", "docs/PARCHE_812_*.md", "tests/test_ceder_812.py", "docs/PARCHE_813_*.md", "src/apps/m3d*.[ch]", "tests/test_m3d_813.c", "tests/test_modelado_813.py", "docs/PARCHE_814_*.md", "tests/test_ventana_limpia_814.py", "docs/PARCHE_815_*.md", "tests/test_resto_desde_815.py", "docs/PARCHE_816_*.md", "tests/test_raton_primero_816.py", "docs/PARCHE_4[6-9]?_*.md", "docs/PARCHE_50[0-8]_*.md", "docs/HORIZONTE_FINAL.md"],
                  "el escritorio Horizonte: barra, panel de SOMA, ventanas fluidas, movimiento, fondo, tema y cajones (468-508)"),
    # SOMA_621_GITHUB: lo nuevo de la publicacion 539-620
    "captura": (["src/core/scrcap*.[ch]", "src/core/h264_enc.[ch]", "src/core/h264_tablas.inc", "src/core/mp4_wr.[ch]", "src/apps/capapp.[ch]",
                 "tests/test_h264_616.*", "tests/prueba_captura_614.py", "tests/prueba_grabacion_616.py", "docs/PARCHE_61[46]_*.md", "docs/PARCHE_869_*.md"],
                "captura y grabacion de pantalla: barra, H.264 (en cortes por nucleos, 869), MP4/MOV y la app Captura (614, 616, 869)"),
    "equipo": (["src/core/bt*.[ch]", "src/user/btsvc.c", "src/arch/x86_64/acpi_sys.[ch]", "src/arch/x86_64/acpi_mapa.h", "tests/test_acpi_aparte_817.c", "docs/PARCHE_817_*.md", "src/ui/bateria_aviso.h", "src/core/tactil.[ch]",
                "src/core/huella.[ch]", "src/ui/gui_bloqueo.c", "tests/*_61[579].*", "tests/*tactil_63[78]*", "tests/tactil_falso.py", "tests/huella_falsa.py",
                "docs/PARCHE_589_*.md", "docs/PARCHE_59[0-7]_*.md", "docs/PARCHE_608_*.md", "docs/PARCHE_61[579]_*.md", "docs/PARCHE_63[78]_*.md",
                "docs/PARCHE_910_TACTIL_DESLIZA.md", "docs/PARCHE_918_FUZZ_COBERTURA.md", "tests/*tactil_910*", "src/ui/gui_tactil.c"],   # SOMA_910_TACTIL_DESLIZA
               "hardware del portatil: Bluetooth, bateria, pantalla tactil y lector de huellas"),
    # SOMA_640_GITHUB: lo nuevo de la publicacion 622-639
    "montaje": (["src/apps/montaje*.[ch]", "src/core/aac_*.[ch]", "src/user/vplay/vp_cod.c", "src/user/vplay/vp_abi.h", "src/arch/x86_64/vplay_sys.c",
                 "tests/*montaje_6[23]?.*", "tests/*aac_625*", "docs/PARCHE_62[2-9]_*.md", "docs/PARCHE_63[01]_*.md",
                 "tests/test_montaje_870.c", "docs/PARCHE_870_*.md"],
                "Montaje, el editor de video: proyecto, linea de tiempo, sonido, filtros, IA y exportar en ring 3 (622-631; en varios nucleos, 870)"),
    "presentaciones": (["src/apps/pres*.[ch]", "src/apps/pres*.inc", "tests/*pres_63?*", "docs/PARCHE_63[2-6]_*.md", "docs/PARCHE_639_*.md"],
                       "Presentaciones: nucleo, ventana, presentar, PowerPoint, IA, tablas, graficos y patron (632-636, 639)"),
    # SOMA_645_GITHUB_ESTABLE: lo nuevo de la publicacion 641-645
    "github": ([".github/workflows/ci.yml", "Dockerfile", "tools/github_check.py", "tools/compiladores_github.sh", "tests/test_github_ci_645.py",
                "tools/size_check.py", "tools/boot_smoke.py", "docs/PARCHE_64[02]_*.md", "docs/PARCHE_645_*.md",
                "tools/audit.py", "tests/test_audit_mac_756.py", "docs/PARCHE_756_*.md",   # SOMA_756_CI_MAC_GESTOR
                "tools/mac_check.py", "tools/ci_mac/*.py", "tests/test_mac_check_757.py", "tests/stubs_cf_off.c", "docs/PARCHE_757_*.md", "docs/PARCHE_758_*.md",   # SOMA_757_CI_MAC_ENLAZA
                "docs/PARCHE_861_*.md"],   # SOMA_861_CI_GITHUB
               "las comprobaciones de GitHub: maquinas fijas, aviso de compilador nuevo y github_check antes de subir (640, 642, 645)"),
    "arranque": (["docs/PARCHE_1643_BIOS_ANTIGUA.md", "tests/test_bios_1643.py", "tests/prueba_bios_1643.py",
                 "docs/PARCHE_1634_QR_PANICO.md", "src/core/qr.[ch]", "src/arch/x86_64/panico_qr.[ch]", "tests/test_qr_1634.*",
                 "docs/PARCHE_1633_DIAGNOSTICO.md", "src/arch/x86_64/grubenv.h", "src/arch/x86_64/actualiza.c", "tests/test_diag_1633.*", "tests/prueba_diag_1633.py",
                 "docs/PARCHE_1632_CAJA_NEGRA.md", "src/arch/x86_64/caja*.[ch]", "tests/test_caja_1632.c",
                 "docs/PARCHE_1631_INFORME.md", "src/arch/x86_64/bootdiag.[ch]", "src/core/informe_tapa.h", "tests/test_informe_1631.c",
                 "docs/PARCHE_1630_MAQUINAS_MODULO.md", "src/arch/x86_64/sandbox.[ch]",
                 "docs/PARCHE_1629_ANILLOS.md", "src/net/tcp.c", "tests/test_tcp_anillos_1629.c",
                 "docs/PARCHE_1628_BSS_PEREZOSO.md", "src/arch/x86_64/perezosa.[ch]", "linker_x86_64.ld", "tests/test_perezosa_1628.*", "tests/prueba_perezosa_1628.py",
                 "src/arch/x86_64/progmod.[ch]", "src/arch/x86_64/progz.[ch]", "tools/programas_mod.py", "src/arch/x86_64/pmm_core.h",
                  "linker_x86_64.ld", "grub/grub.cfg", "grub/grub-t480s.cfg", "docs/PARCHE_923_SPLASH.md", "tests/test_splash_923.py", "tools/splash_soma.py", "tests/*programas*_643*", "docs/PARCHE_64[13]_*.md"],
                 "el nucleo x86_64: zona baja de 96 MiB y los programas grandes en el modulo de arranque programas.mod (641, 643)"),
    # SOMA_940_KPTI: la vista de usuario de las tablas de paginas (contra Meltdown) y los caminos de entrada y salida del nucleo
    "kpti": (["src/arch/x86_64/kpti.[ch]", "src/arch/x86_64/boot.s", "src/arch/x86_64/idt.c", "src/arch/x86_64/vmm.c", "src/arch/x86_64/usermode.c",
              "src/arch/x86_64/smp.c", "linker_x86_64.ld", "tests/test_kpti_940.c", "tests/test_kpti_940.py", "tests/test_vmm.c", "tools/sbx_check.py",
              "docs/PARCHE_940_KPTI.md"],
             "KPTI: dos PML4 por proceso, la sombra con el codigo de entrada y los trampolines, kpti_iret (940)"),
    # SOMA_863_VIDEO_SIMD: el reproductor aislado (sin las bibliotecas de terceros)
    "video": (["tests/test_montaje_arrastra_950.c", "tests/test_montaje_arrastra_950.py", "docs/PARCHE_950_MONTAJE_ARRASTRA.md", "tests/test_montaje_agil_949.py", "docs/PARCHE_949_MONTAJE_AGIL.md", "tests/test_vplay_252.py", "tests/vplay_host_252.c", "docs/PARCHE_948_VIDEO_REBOBINA.md", "src/user/vplay/*.[ch]", "src/arch/x86_64/vplay_sys.c", "src/apps/media.c", "tests/vplay_host_252.c", "tests/test_vplay_252.py",
               "tests/test_video_simd_863.py", "tests/prueba_media_579.py", "tests/test_video_hilos_864.py", "tests/test_vp9_simd_866.py", "tests/ithread_pthread_864.c",
               "tests/prueba_video_hilos_864.py", "third_party/libavc/README_SOMA.md", "third_party/libhevc/README_SOMA.md",
               "docs/PARCHE_252_*.md", "docs/PARCHE_58[0-3]_*.md", "docs/PARCHE_86[3-6]_*.md", "src/user/vplay/pthread/pthread.h", "third_party/libvpx/README_SOMA.md",
               "docs/PARCHE_912_PRUEBAS_QUIETAS.md", "tests/test_pruebas_quietas_912.py", "tools/fault_check.py"],   # SOMA_912_PRUEBAS_QUIETAS
              "el reproductor de video aislado: MP4/MKV/WebM, H.264, H.265, VP9, audio, rutinas SSE4.2/AVX2 y H.265 y VP9 en varios nucleos (252, 580-583, 863-865)"),
    # SOMA_862_NUCLEOS: el reparto entre los nucleos (modelo asimetrico: el 0 lleva el sistema, los demas calculan)
    "nucleos": (["docs/PARCHE_1642_AHORRO_A_PRUEBA.md", "src/arch/x86_64/ahorro.[ch]", "tests/test_ahorro_pci_1642.c", "tests/test_iwl_avisa_1642.c", "tests/prueba_ahorro_1642.py",
                 "docs/PARCHE_1641_DISCO_AVISA.md", "tests/prueba_discos_1641.py",
                 "docs/PARCHE_1640_USB_AVISA.md", "src/arch/x86_64/mmio_alto.h", "src/core/irq_espera.h", "tests/test_irq_espera_1640.c", "tests/prueba_avisos_1640.py",
                 "docs/PARCHE_1639_CIFRADO_AGIL.md", "src/arch/x86_64/cifra_simd.c", "tests/test_cifra_simd_1639.c",
                 "docs/PARCHE_1637_BLOQUES_GRANDES.md", "src/arch/x86_64/mem_grande.*", "tests/test_bloques_grandes_1637.c",
                 "docs/PARCHE_1636_CAPAS_JUSTAS.md", "tests/test_capas_1636.c",
                 "docs/PARCHE_1635_DIBUJO_SIMD.md", "src/drivers/fb_simd.h", "src/arch/x86_64/fb_simd.*", "tests/test_fb_simd_1635.c",
                 "src/core/smp.h", "src/core/smp_reparto.h", "src/arch/x86_64/smp.c", "src/arch/aarch64/smp.c", "src/arch/x86_64/cpupower.[ch]",
                 "tests/test_smp_reparto_862.c", "tests/prueba_nucleos_862.py", "docs/PARCHE_159_*.md", "docs/PARCHE_166_*.md",
                 "docs/PARCHE_449_*.md", "docs/PARCHE_857_*.md", "docs/PARCHE_862_*.md", "docs/PARCHE_867_*.md", "docs/PARCHE_871_*.md", "docs/PARCHE_872_*.md", "docs/PARCHE_873_*.md", "docs/PARCHE_874_*.md", "docs/PARCHE_875_*.md", "docs/PARCHE_876_*.md", "docs/PARCHE_877_*.md", "docs/PARCHE_878_*.md", "docs/PARCHE_879_*.md", "docs/PARCHE_880_*.md", "docs/PARCHE_881_*.md", "docs/PARCHE_883_*.md", "tests/prueba_nucleo_propio_871.py"],
                "los nucleos: arranque de los secundarios, reparto de smp_parallel, hilos de usuario (y su memoria, 867), nucleo propio (871), nucleo de la consola y energia (159, 166, 449, 857, 862, 867, 871)"),
    "sistema": (["src/core/permisos.[ch]", "src/ui/avisos.[ch]", "src/core/registro.[ch]", "src/net/cortafuegos*.[ch]", "src/apps/papelera.[ch]",
                 "src/apps/copias.[ch]", "src/apps/imprime.[ch]", "src/ui/accesib.[ch]", "src/apps/smb.[ch]", "src/user/smbsvc.c", "src/net/smb*.[ch]",
                 "src/core/emoji.[ch]", "docs/PARCHE_6[01]?_*.md", "docs/PARCHE_620_*.md"],
                "servicios del sistema: permisos, avisos, registro, cortafuegos, papelera, copias, imprimir, accesibilidad, SMB y emoji (600-620)"),
    "cola": (["src/agent/cola.[ch]", "src/ui/gui_agente.c", "tests/test_cola_496.c", "docs/PARCHE_496_*.md"],
             "la cola de peticiones a SOMA, la pausa y la reanudacion (496)"),
    "procesador": (["src/apps/doc_compara.inc", "tests/test_compara_1061.c", "tests/test_docgui_1061.c", "docs/PARCHE_1061_COMPARA.md", "src/apps/doc_cambios.inc", "tests/test_cambios_1060.c", "tests/test_doc_fmt_1060.py", "tests/doc_cli_1060.c", "tests/lo_cambios_1060.py", "tests/test_docgui_1060.c", "docs/PARCHE_1060_CAMBIOS.md", "src/apps/doc*.[ch]", "src/apps/ortografia*.[ch]", "src/apps/layout.[ch]", "tests/*doc*_4[3-5]*", "docs/PARCHE_43[19]_*.md",
                    "docs/PARCHE_44[05]_*.md", "docs/PARCHE_45[4-9]_*.md"],
                   "el Procesador de textos desde el 431 (y el Maquetador dentro)"),
}


def tapa(s):
    return URL_CRED.sub(r"\1[OCULTO]@", SECRETO.sub("[OCULTO]", CLAVE_PRIVADA.sub("[CLAVE PRIVADA OCULTA]", s)))


def ok_texto(r):
    b = r.lower()
    return not b.endswith(NUNCA) and not b.endswith(BINARIO) and os.path.basename(b) not in ("llm.conf", ".env")


def git(*a):
    try:
        r = subprocess.run(["git", *a], capture_output=True, text=True, timeout=60)
        return r.returncode, tapa((r.stdout + r.stderr).strip())
    except Exception as e:
        return 1, f"(no se pudo: {e})"


def volcar(out, ruta):
    if not ok_texto(ruta) or not os.path.isfile(ruta):
        return False
    try:
        if os.path.getsize(ruta) > 3_000_000:
            out.write(f"\n===== ARCHIVO: {ruta} | demasiado grande ({os.path.getsize(ruta) >> 20} MB): no se incluye =====\n")
            return False
        with open(ruta, encoding="utf-8", errors="replace") as f:
            lin = f.read().split("\n")
    except OSError:
        return False
    cortado = len(lin) > MAX_LINEAS
    out.write(f"\n===== ARCHIVO: {ruta} | {len(lin)} lineas{' (CORTADO a ' + str(MAX_LINEAS) + ')' if cortado else ''} =====\n")
    out.write(tapa("\n".join(lin[:MAX_LINEAS])))
    out.write(f"\n===== FIN: {ruta} =====\n")
    return True


def recorre():
    for raiz, dirs, fs in os.walk("."):
        dirs[:] = [d for d in dirs if d not in IGNORAR_DIR and not (d.startswith(".parche_") and d.endswith("_respaldo"))]
        for f in fs:
            yield os.path.relpath(os.path.join(raiz, f))


def cambiados():
    """lo modificado desde el ultimo commit y lo nuevo sin ignorar (como lo veria git add -A)"""
    try:                                                   # sin strip: la primera columna puede ser un espacio
        r = subprocess.run(["git", "status", "--porcelain", "-z", "--untracked-files=all"], capture_output=True, text=True, timeout=60)
    except Exception:
        return []
    if r.returncode != 0:
        return []
    s = r.stdout
    res = []
    for e in s.split("\0"):
        if len(e) > 3 and e[:2] != " D" and e[0] != "D":
            r = e[3:]
            if os.path.isfile(r):
                res.append(r)
    return res


def definida_en(funciones):
    if not funciones:
        return {}
    rx = re.compile(r"^[A-Za-z_][\w \*]*\b(" + "|".join(map(re.escape, funciones)) + r")\s*\([^;]*$")
    d = {}
    for r in recorre():
        if not r.startswith("src/") or not r.endswith((".c", ".h", ".inc", ".cpp")):
            continue
        try:
            for i, ln in enumerate(open(r, encoding="utf-8", errors="replace"), 1):
                m = rx.match(ln)
                if m:
                    d.setdefault(m.group(1), []).append((r, i))
        except OSError:
            pass
    return d


def main():
    ap = argparse.ArgumentParser(description="Prepara un .txt para Claude (sin claves ni binarios)")
    ap.add_argument("rutas", nargs="*", help="archivos o patrones (src/lang/*.c)")
    ap.add_argument("--tema", help="uno o varios temas separados por comas (--temas los lista)")
    ap.add_argument("--temas", action="store_true", help="lista los temas")
    ap.add_argument("--cambiados", action="store_true", help="lo cambiado desde el ultimo commit (por defecto si no se pide nada)")
    ap.add_argument("--funcion", action="append", default=[], help="incluye el archivo donde se define esta funcion (se puede repetir)")
    ap.add_argument("-o", "--salida", help="nombre del archivo (por defecto para_claude_FECHA.txt)")
    a = ap.parse_args()
    if a.temas:
        for k, (_, d) in TEMAS.items():
            print(f"  {k:12s} {d}")
        return
    if not os.path.isfile("src/agent/agent.c"):
        sys.exit("Ejecutalo desde la raiz de SOMA (donde esta src/agent/agent.c).")
    temas = [t.strip() for t in (a.tema or "").split(",") if t.strip()]
    malos = [t for t in temas if t not in TEMAS]
    if malos:
        sys.exit("Tema desconocido: " + ", ".join(malos) + ". Usa --temas para verlos.")
    pedir_cambiados = a.cambiados or not (temas or a.rutas or a.funcion)
    rutas = []
    for t in temas:
        for p in TEMAS[t][0]:
            rutas += sorted(glob.glob(p))
    for p in a.rutas:
        g = sorted(glob.glob(p))
        if not g and not os.path.exists(p):
            print("Aviso: no existe " + p)
        for x in g:
            rutas += sorted(recorre_dir(x)) if os.path.isdir(x) else [x]
    defs = definida_en(a.funcion)
    for f in a.funcion:
        rutas += [r for r, _ in defs.get(f, [])]
    if pedir_cambiados:
        rutas += cambiados()
    salida = a.salida or datetime.now().strftime("para_claude_%Y%m%d_%H%M.txt")
    vistos, n = set(), 0
    with open(salida, "w", encoding="utf-8") as out:
        out.write("########## SOMA -> Claude ##########\n")
        out.write(f"pedido: {' '.join(sys.argv[1:]) or '(lo cambiado desde el ultimo commit)'}\n")
        out.write("\n===== GIT =====\n")
        for t, args in (("rama", ("branch", "--show-current")), ("ultimos commits", ("log", "--oneline", "-12")),
                        ("ultima etiqueta", ("describe", "--tags", "--abbrev=0")), ("sin subir / sin confirmar", ("status", "--short"))):
            c, s = git(*args)
            ls = s.split("\n")
            out.write(f"--- {t}:\n" + "\n".join(ls[:200]) + (f"\n... ({len(ls) - 200} mas)" if len(ls) > 200 else "") + "\n")
        out.write("\n===== PARCHES APLICADOS CON RESPALDO (los .py de parche_NNN) =====\n")
        for d in sorted(os.listdir(".")):
            if d.startswith(".parche_") and d.endswith("_respaldo") and os.path.isfile(os.path.join(d, "manifiesto.json")):
                out.write(d + "\n")
        if os.path.isfile("parches/APLICADOS.txt"):
            out.write("\n===== parches/APLICADOS.txt (ultimas 25 lineas) =====\n")
            out.write(tapa("\n".join(open("parches/APLICADOS.txt", encoding="utf-8", errors="replace").read().splitlines()[-25:])) + "\n")
        out.write("\n===== ARCHIVOS DE MAS DE 20 MB =====\n")
        for r in recorre():
            try:
                tam = os.path.getsize(r)
            except OSError:
                continue
            if tam >= 20_000_000:
                c, s = git("check-ignore", "-q", r)
                out.write(f"{tam / 1e6:.1f} MB  {r}  ({'ignorado' if c == 0 else 'NO ignorado: se subiria'})\n")
        if a.funcion:
            out.write("\n===== FUNCIONES =====\n")
            for f in a.funcion:
                out.write(f"{f}: " + (", ".join(f"{r}:{i}" for r, i in defs[f]) if f in defs else "(no encontrada)") + "\n")
        out.write("\n===== TABLA DE ORDENES (shell.c) =====\n")
        try:
            s = open("src/agent/shell.c", encoding="utf-8", errors="replace").read()
            for m in re.finditer(r'^\s*\{\s*"[^"]+",\s*cmd_\w+,.*$', s, re.M):
                out.write(m.group(0).strip()[:240] + "\n")
        except OSError:
            pass
        for r in rutas:
            r = os.path.normpath(r)
            if r not in vistos and volcar(out, r):
                vistos.add(r); n += 1
    tam = os.path.getsize(salida)
    print(f"Creado {salida}: {tam / 1e6:.1f} MB, {n} archivos" + (" (lo cambiado desde el ultimo commit)" if pedir_cambiados else ""))
    if tam > 20_000_000:
        print("Es muy grande: mejor por temas (--tema) o archivos concretos.")
    print("No lleva claves ni binarios. Pasaselo a Claude.")


def recorre_dir(d):
    for raiz, dirs, fs in os.walk(d):
        dirs[:] = [x for x in dirs if x not in IGNORAR_DIR]
        for f in fs:
            yield os.path.join(raiz, f)


if __name__ == "__main__":
    main()
