/* SOMA_1121_GUARDA: que es un archivo que acaba de llegar, por lo que lleva dentro y no por como dice la web que se llama. Solo mira los primeros octetos y
 * nunca pasa de n. Lo usan el motor (web_guarda.inc), la ventana (browser.c) y el banco de pruebas */
#ifndef SOMA_ARCHIVO_TIPO_H
#define SOMA_ARCHIVO_TIPO_H
#include <stdint.h>
enum { AT_OTRO = 0, AT_IMAGEN, AT_DOC, AT_AUDIO, AT_VIDEO, AT_COMPRIMIDO, AT_PROGRAMA, AT_WEB, AT_TEXTO };
struct at_info { int clase; const char *ext, *nom; int w, h; };          /* ext: ".jpg"; nom: "JPEG"; w y h: lo que mide una imagen (0 = no se sabe) */
static int at_es(const uint8_t *d, uint32_t n, uint32_t o, const char *s) { uint32_t i = 0; for (; s[i]; i++) if (o + i >= n || d[o + i] != (uint8_t)s[i]) return 0; return 1; }
static uint32_t at_b2(const uint8_t *d) { return (uint32_t)d[0] << 8 | d[1]; }
static uint32_t at_l2(const uint8_t *d) { return (uint32_t)d[1] << 8 | d[0]; }
static int at_pon(struct at_info *o, int c, const char *e, const char *m) { o->clase = c; o->ext = e; o->nom = m; return c; }
static void at_mide(struct at_info *o, uint32_t w, uint32_t h) { if (w && h && w < 100000 && h < 100000) { o->w = (int)w; o->h = (int)h; } }
static int at_busca(const uint8_t *d, uint32_t n, const char *s)       /* sin mirar mayusculas; s, en minusculas */
{
    for (uint32_t i = 0; i < n; i++) { uint32_t k = 0; while (s[k] && i + k < n && (d[i + k] >= 'A' && d[i + k] <= 'Z' ? d[i + k] + 32 : d[i + k]) == (uint8_t)s[k]) k++; if (!s[k]) return 1; }
    return 0;
}
static int at_mira(const uint8_t *d, uint32_t n, struct at_info *o)
{
    o->clase = AT_OTRO; o->ext = ""; o->nom = "archivo"; o->w = o->h = 0; if (!d || n < 4) return AT_OTRO;
    if (d[0] == 0xFF && d[1] == 0xD8 && d[2] == 0xFF) {
        for (uint32_t i = 2; i + 9 < n && i < (4u << 20); ) {
            if (d[i] != 0xFF) { i++; continue; }
            uint8_t m = d[i + 1]; if (m == 0xFF) { i++; continue; }
            if (m >= 0xC0 && m <= 0xCF && m != 0xC4 && m != 0xC8 && m != 0xCC) { at_mide(o, at_b2(d + i + 7), at_b2(d + i + 5)); break; }
            if (m == 0xD9 || m == 0xDA) break;
            i += m == 1 || (m >= 0xD0 && m <= 0xD8) ? 2 : 2 + at_b2(d + i + 2);
        }
        return at_pon(o, AT_IMAGEN, ".jpg", "JPEG");
    }
    if (n >= 24 && d[0] == 0x89 && at_es(d, n, 1, "PNG\r\n")) { at_mide(o, at_b2(d + 16) << 16 | at_b2(d + 18), at_b2(d + 20) << 16 | at_b2(d + 22)); return at_pon(o, AT_IMAGEN, ".png", "PNG"); }
    if (n >= 10 && at_es(d, n, 0, "GIF8")) { at_mide(o, at_l2(d + 6), at_l2(d + 8)); return at_pon(o, AT_IMAGEN, ".gif", "GIF"); }
    if (n >= 30 && at_es(d, n, 0, "RIFF") && at_es(d, n, 8, "WEBP")) {
        if (d[15] == ' ') at_mide(o, at_l2(d + 26) & 0x3FFF, at_l2(d + 28) & 0x3FFF);
        else if (d[15] == 'L') { uint32_t v = at_l2(d + 21) | at_l2(d + 23) << 16; at_mide(o, (v & 0x3FFF) + 1, (v >> 14 & 0x3FFF) + 1); }
        else if (d[15] == 'X') at_mide(o, (at_l2(d + 24) | (uint32_t)d[26] << 16) + 1, (at_l2(d + 27) | (uint32_t)d[29] << 16) + 1);
        return at_pon(o, AT_IMAGEN, ".webp", "WebP");
    }
    if (at_es(d, n, 4, "ftyp")) {
        if (at_es(d, n, 8, "avif") || at_es(d, n, 8, "avis")) return at_pon(o, AT_IMAGEN, ".avif", "AVIF");
        if (at_es(d, n, 8, "heic") || at_es(d, n, 8, "heix") || at_es(d, n, 8, "mif1")) return at_pon(o, AT_IMAGEN, ".heic", "HEIC");
        if (at_es(d, n, 8, "M4A")) return at_pon(o, AT_AUDIO, ".m4a", "M4A");
        return at_pon(o, AT_VIDEO, ".mp4", "MP4");
    }
    if (d[0] == 0x1A && d[1] == 0x45 && d[2] == 0xDF && d[3] == 0xA3) return at_busca(d, n < 64 ? n : 64, "webm") ? at_pon(o, AT_VIDEO, ".webm", "WebM") : at_pon(o, AT_VIDEO, ".mkv", "Matroska");
    if (at_es(d, n, 0, "RIFF") && at_es(d, n, 8, "AVI")) return at_pon(o, AT_VIDEO, ".avi", "AVI");
    if (at_es(d, n, 0, "RIFF") && at_es(d, n, 8, "WAVE")) return at_pon(o, AT_AUDIO, ".wav", "WAV");
    if (at_es(d, n, 0, "ID3")) return at_pon(o, AT_AUDIO, ".mp3", "MP3");
    if (at_es(d, n, 0, "OggS")) return at_busca(d, n < 128 ? n : 128, "theora") ? at_pon(o, AT_VIDEO, ".ogv", "Ogg") : at_pon(o, AT_AUDIO, ".ogg", "Ogg");
    if (at_es(d, n, 0, "fLaC")) return at_pon(o, AT_AUDIO, ".flac", "FLAC");
    { uint32_t i = 0; while (i < n && i < 1024 && !at_es(d, n, i, "%PDF-")) i++; if (i < n && i < 1024) return at_pon(o, AT_DOC, ".pdf", "PDF"); }
    if (at_es(d, n, 0, "PK\3\4")) {
        uint32_t m = n < 4096 ? n : 4096;
        if (at_es(d, n, 30, "mimetypeapplication/epub")) return at_pon(o, AT_DOC, ".epub", "EPUB");
        if (at_es(d, n, 30, "mimetypeapplication/vnd.oasis.opendocument.text")) return at_pon(o, AT_DOC, ".odt", "OpenDocument");
        if (at_es(d, n, 30, "mimetypeapplication/vnd.oasis.opendocument.spreadsheet")) return at_pon(o, AT_DOC, ".ods", "OpenDocument");
        if (at_busca(d, m, "[content_types].xml")) return at_pon(o, AT_DOC, at_busca(d, m, "xl/") ? ".xlsx" : at_busca(d, m, "ppt/") ? ".pptx" : ".docx", "Office");
        return at_pon(o, AT_COMPRIMIDO, ".zip", "ZIP");
    }
    if (d[0] == 0xD0 && d[1] == 0xCF && d[2] == 0x11 && d[3] == 0xE0) return at_pon(o, AT_DOC, "", "Office antiguo");
    if (at_es(d, n, 0, "Rar!") || at_es(d, n, 0, "7z\xBC\xAF") || (d[0] == 0x1F && d[1] == 0x8B) || at_es(d, n, 0, "\xFD" "7zXZ") || at_es(d, n, 0, "BZh") || (d[0] == 0x28 && d[1] == 0xB5 && d[2] == 0x2F && d[3] == 0xFD)) return at_pon(o, AT_COMPRIMIDO, "", "comprimido");
    if (at_es(d, n, 0, "MZ") || at_es(d, n, 0, "\x7F" "ELF") || at_es(d, n, 0, "#!") || at_es(d, n, 0, "\xCA\xFE\xBA\xBE") || at_es(d, n, 0, "\xCF\xFA\xED\xFE") || at_es(d, n, 0, "!<arch>")) return at_pon(o, AT_PROGRAMA, "", "programa");
    if (d[0] == 'B' && d[1] == 'M' && n > 30 && (d[14] == 40 || d[14] == 108 || d[14] == 124)) { at_mide(o, at_l2(d + 18), at_l2(d + 22)); return at_pon(o, AT_IMAGEN, ".bmp", "BMP"); }
    if (d[0] == 0xFF && (d[1] & 0xE0) == 0xE0 && (d[1] & 0x18) != 8 && (d[1] & 6) && (d[2] & 0xF0) != 0xF0 && (d[2] & 0x0C) != 0x0C) return at_pon(o, AT_AUDIO, ".mp3", "MP3");
    uint32_t m = n < 1024 ? n : 1024, i = 0, raros = 0; while (i < m && (d[i] <= 32 || d[i] >= 0xEF)) i++;
    if (i < m && d[i] == '<') {
        if (at_busca(d, m, "<svg")) return at_busca(d, m, "<html") ? at_pon(o, AT_WEB, ".html", "p\303\241gina web") : at_pon(o, AT_IMAGEN, ".svg", "SVG");
        if (at_busca(d, m, "<!doctype html") || at_busca(d, m, "<html") || at_busca(d, m, "<head") || at_busca(d, m, "<body") || at_busca(d, m, "<script")) return at_pon(o, AT_WEB, ".html", "p\303\241gina web");
    }
    for (uint32_t k = 0; k < m; k++) raros += d[k] < 9 || (d[k] > 13 && d[k] < 32);
    return raros ? AT_OTRO : at_pon(o, AT_TEXTO, "", "texto");
}
#endif
