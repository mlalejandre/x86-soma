/* SOMA_771_ESCRITORIO: a que carpeta va cada archivo al ordenar el escritorio (src/apps/esc_orden.h). */
#include <stdio.h>
#include <string.h>
#include "esc_orden.h"

static int ok_n, fallos_n;
#define CK(c, ...) do { if (c) ok_n++; else { fallos_n++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static const char *d(const char *n, int dir) { return esc_destino(n, dir, 0); }

int main(void)
{
    CK(!strcmp(d("Foto.JPG", 0), "/usuario/Im\303\241genes"), "una foto: %s", d("Foto.JPG", 0));
    CK(!strcmp(d("viaje.mp4", 0), "/usuario/V\303\255deos"), "un video");
    CK(!strcmp(d("cancion.mp3", 0), "/usuario/Audio"), "una cancion");
    CK(!strcmp(d("tema.mid", 0), "/usuario/Audio/MIDI"), "un MIDI, aparte");
    CK(!strcmp(d("factura.pdf", 0), "/usuario/Documentos/PDF"), "un PDF");
    CK(!strcmp(d("carta.txt", 0), "/usuario/Documentos/Notas"), "una nota");
    CK(!strcmp(d("leeme.md", 0), "/usuario/Documentos/Notas"), ".md es Markdown, no una ROM");
    CK(!strcmp(d("cuentas.xlsx", 0), "/usuario/Documentos/Hojas de c\303\241lculo"), "una hoja");
    CK(!strcmp(d("informe.docx", 0), "/usuario/Documentos"), "un documento");
    CK(!strcmp(d("main.py", 0), "/usuario/Proyectos/C\303\263digo"), "codigo");
    CK(!strcmp(d("fotos.tar.gz", 0), "/usuario/Descargas/Comprimidos"), "un comprimido");
    CK(!strcmp(d("mario.nes", 0), "/modelos/roms"), "una ROM");
    CK(!strcmp(d("raro.xyz", 0), "/usuario/Descargas"), "lo demas, a Descargas");
    CK(!strcmp(d("sin_extension", 0), "/usuario/Descargas"), "sin extension");
    CK(!strcmp(d(".oculto", 0), "/usuario/Descargas"), "el punto del principio no es extension");
    CK(!strcmp(d("Fotos.jpg", 1), "/usuario/Documentos"), "una carpeta (aunque se llame .jpg), a Documentos");
    const char *c = 0; d("x.pdf", 0); esc_destino("x.pdf", 0, &c);
    CK(c && !strcmp(c, "Documentos \342\200\272 PDF"), "como se dice");
    esc_destino("x.qqq", 0, &c); CK(!strcmp(c, "Descargas"), "y lo demas");
    CK(esc_tipo("a.JPEG", 0) == 0 && esc_tipo("a.jpegx", 0) == -1, "la extension entera");
    printf("test_esc_orden_771: %d comprobaciones, %d fallos\n", ok_n + fallos_n, fallos_n);
    return fallos_n ? 1 : 0;
}
