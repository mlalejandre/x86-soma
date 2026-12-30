#ifndef SOMA_ICONS_H
#define SOMA_ICONS_H

#include <stdint.h>
#include "fb.h"
#include "icons/icon_agent.h"
#include "icons/icon_terminal.h"
#include "icons/icon_browser.h"
#include "icons/icon_files.h"
#include "icons/icon_image.h"
#include "icons/icon_notes.h"
#include "icons/icon_memory.h"
#include "icons/icon_layout.h"
#include "icons/icon_agents.h"
#include "icons/icon_paint.h"
#include "icons/icon_coder.h"
#include "icons/icon_media.h"

enum soma_icon_id {
    ICON_AGENT = 0,
    ICON_TERMINAL = 1,
    ICON_BROWSER = 2,
    ICON_FILES = 3,
    ICON_IMAGE = 4,
    ICON_NOTES = 5,
    ICON_MEMORY = 6,
    ICON_LAYOUT = 7,
    ICON_AGENTS = 8,
    ICON_PAINT = 9,
    ICON_CODER = 10,
    ICON_MEDIA = 11,
    ICON_SETTINGS = 12,    /* PARCHE 085: engranaje (vectorial) */
    ICON_PDF = 13,         /* PARCHE 088: documento PDF (vectorial) */
    ICON_MONITOR = 14,     /* PARCHE 089: monitor del sistema (vectorial) */
    ICON_MIC = 15,         /* SOMA_177_T480S: grabadora (microfono, vectorial) */
    ICON_CAM = 16,         /* SOMA_178_T480S: camara web (vectorial) */
    ICON_SCR = 17,         /* SOMA_179_T480S: captura de pantalla (vectorial) */
    ICON_YOUTUBE = 18,     /* SOMA_250_YOUTUBE: YouTube (vectorial) */
    ICON_AGENDA = 19,      /* SOMA_272_AGENDA: calendario (vectorial) */
    ICON_CORREO = 20,      /* SOMA_295_CORREO: sobre (vectorial) */
    ICON_DISCOS = 21,      /* SOMA_331_DISCOS: disco (vectorial) */
    ICON_NOTICIAS = 22,    /* SOMA_337_NOTICIAS: periodico (vectorial) */
    ICON_CONTACTOS = 23,   /* SOMA_357_CONTACTOS: ficha con una persona (vectorial) */
    ICON_HOJA = 24,        /* SOMA_359_HOJA_VENTANA: hoja de calculo (vectorial) */
    ICON_DOCUMENTO = 25,   /* SOMA_368_DOCUMENTOS: procesador de textos (vectorial) */
    ICON_SSH = 26,         /* SOMA_370_SSH: terminal SSH (vectorial) */
    ICON_VPN = 27,         /* SOMA_371_VPN: escudo con candado (vectorial) */
    ICON_MEGADRIVE = 28,   /* SOMA_372_MEGADRIVE: mando (vectorial) */
    ICON_CALCULADORA = 29, /* SOMA_373_MATEMATICO: calculadora (vectorial) */
    ICON_PRIMEROS = 30,    /* SOMA_406_ASISTENTE: el asistente de primeros pasos (vectorial) */
    ICON_MINERO = 31,      /* SOMA_415_MINERO: un pico sobre un disco (vectorial); ICON_COUNT no se usa en ningun sitio */
    ICON_RED = 32,         /* SOMA_437_RED: red local (vectorial) */
    ICON_WIKI = 33,        /* SOMA_438_WIKIPEDIA: globo (vectorial) */
    ICON_PARTITURA = 34,   /* SOMA_451_PARTITURAS: dos corcheas en un pentagrama (vectorial) */
    ICON_COMPRESOR = 35,   /* SOMA_460_COMPRESOR: una caja con una cremallera (vectorial) */
    ICON_MONTAJE = 36,     /* SOMA_624_MONTAJE_APP: una claqueta (vectorial) */
    ICON_PRESENTA = 37,    /* SOMA_633_PRES_VENTANA: una pantalla con barras (vectorial) */
    ICON_DESCARGAS = 38,   /* SOMA_733_GESTOR_DESCARGAS: una flecha a una bandeja (vectorial) */
    ICON_MODELADO = 39,    /* SOMA_813_MODELADO_3D: un cubo en perspectiva (vectorial) */
    ICON_SOMAPC = 41,   /* SOMA_1203_PC_VENTANA: SOMA PC */
    ICON_SOMAMAC = 42,  /* SOMA_1224_MAC_VENTANA: SOMA MAC */
    ICON_NEOEST = 43,   /* SOMA_1411_NEOGEO_ESTUDIO: un mando con un lapiz (vectorial) */
    ICON_OBSERVATORIO = 40,   /* SOMA_1065_OBS_APP: un radar (vectorial) */
    ICON_COUNT = 33
};

static inline const uint8_t (*icon_get_data(int id))[16]
{
    switch (id) {
        case ICON_AGENT:    return icon_agent_bits;
        case ICON_TERMINAL: return icon_terminal_bits;
        case ICON_BROWSER:  return icon_browser_bits;
        case ICON_FILES:    return icon_files_bits;
        case ICON_IMAGE:    return icon_image_bits;
        case ICON_NOTES:    return icon_notes_bits;
        case ICON_MEMORY:   return icon_memory_bits;
        case ICON_LAYOUT:   return icon_layout_bits;
        case ICON_AGENTS:   return icon_agents_bits;
        case ICON_PAINT:    return icon_paint_bits;
        case ICON_CODER:    return icon_coder_bits;
        case ICON_MEDIA:    return icon_media_bits;
        default:            return icon_agent_bits;
    }
}

/* Dibuja un icono de 16x16 escalado en las coordenadas (x, y) */
static inline void icon_draw(uint32_t x, uint32_t y, int icon_id, uint32_t fg_color, int scale)
{
    const uint8_t (*data)[16] = icon_get_data(icon_id);
    if (scale <= 0) scale = 1;

    fb_damage((int32_t)x, (int32_t)y, 16 * scale, 16 * scale);

    for (int r = 0; r < 16; ++r) {
        for (int c = 0; c < 16; ++c) {
            uint8_t val = data[r][c];
            if (val == 0) continue;

            uint32_t col = (val == 1) ? fg_color : 0x00FFFFFF;
            if (scale == 1) {
                fb_draw_pixel(x + c, y + r, col);
            } else {
                fb_fill_rect(x + c * scale, y + r * scale, scale, scale, col);
            }
        }
    }
}

#endif
