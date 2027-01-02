// SOMA_1646_DICTADO_FIEL: lo que hacia perder texto a los dictados: el corte a los 30 s justos, el filtro de frases de subtitulos que tiraba el dictado
// entero y el detector de voz con ruido o con la senal desplazada (src/user/voz/voz_filtros.h).
#include <cstdio>
#include <cstdlib>
#include "../src/user/voz/voz_filtros.h"

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; std::printf("FALLO (linea %d): ", __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)
static const int R = 16000;
static unsigned sem = 46;
static float azar() { sem = sem * 1103515245u + 12345u; return (float)((sem >> 16) & 0x7FFF) / 32768.0f - 0.5f; }
// "voz": silabas de 180 ms con 60 ms mas flojos entre ellas
static void habla(std::vector<float> & v, double s, float a = 0.2f, float ruido = 0.002f) {
    size_t n = (size_t)(s * R), b = v.size();
    for (size_t i = 0; i < n; i++) { double t = (double)(b + i) / R, f = t / 0.24 - std::floor(t / 0.24); v.push_back(a * (f < 0.75 ? 1.0f : 0.35f) * (float)std::sin(t * 2 * 3.14159265 * 180) + azar() * ruido); }
}
static void calla(std::vector<float> & v, double s, float ruido = 0.002f) { for (size_t i = 0; i < (size_t)(s * R); i++) v.push_back(azar() * ruido); }

int main() {
    {   // un dictado corto no se corta
        std::vector<float> a; habla(a, 20);
        CHECK(voz_corte(a, 0, R, 26) == 0, "20 s no hay que cortarlos");
        habla(a, 8.9); CHECK(voz_corte(a, 0, R, 26) == 0, "28,9 s caben en una ventana de 30: %zu", voz_corte(a, 0, R, 26));
        CHECK(voz_corte(a, 0, R, 0) == 0, "con 0 no se corta nunca");
    }
    {   // el corte cae en la pausa larga, no en la corta ni en mitad de la voz
        std::vector<float> a; habla(a, 15); calla(a, 0.3); habla(a, 4); calla(a, 0.9); habla(a, 4); calla(a, 0.2); habla(a, 30);
        double c = (double)voz_corte(a, 0, R, 26) / R;
        CHECK(c > 19.3 && c < 20.2, "corte en %.2f s (la pausa larga va de 19,3 a 20,2)", c);
        // y sale el mismo corte cuando solo se ha grabado el principio: asi se puede reconocer el trozo mientras se sigue hablando
        for (double s = 29.1; s < 50; s += 3.7) { std::vector<float> p(a.begin(), a.begin() + (long)(s * R)); CHECK(voz_corte(p, 0, R, 26) == voz_corte(a, 0, R, 26), "con %.1f s grabados sale otro corte", s); }
    }
    {   // 20 s de voz con pausas de 3 s: dura 41 s, pero a whisper le llegan unos 27: no se parte. Con 40 s de voz, si, y siempre por el mismo sitio
        std::vector<float> a; for (int i = 0; i < 8; i++) { habla(a, 2.5); calla(a, 3); }
        CHECK(voz_corte(a, 0, R, 26) == 0, "las pausas no cuentan: corte en %.1f s", (double)voz_corte(a, 0, R, 26) / R);
        for (int i = 0; i < 8; i++) { habla(a, 2.5); calla(a, 3); }
        const size_t c = voz_corte(a, 0, R, 26); int n = 0; CHECK(c != 0, "con 40 s de voz hay que cortar");
        for (double s = 42; s < 88; s += 1.3) { std::vector<float> p(a.begin(), a.begin() + (long)(s * R)); size_t q = voz_corte(p, 0, R, 26); if (q) { n++; CHECK(q == c, "con %.1f s grabados sale otro corte", s); } }
        CHECK(n > 10, "el corte tiene que salir bastante antes del final (%d)", n);
    }
    {   // sin ninguna pausa: se corta por donde menos suena, y el trozo nunca pasa de lo pedido
        std::vector<float> a; habla(a, 90); size_t ini = 0; int n = 0;
        for (size_t c; (c = voz_corte(a, ini, R, 26)) != 0; ini = c) { n++; CHECK(c > ini + 12 * (size_t)R && c <= ini + 26 * (size_t)R, "trozo de %.1f s", (double)(c - ini) / R); if (n > 20) break; }
        CHECK(n >= 3 && n <= 6, "%d cortes en 90 s", n);
        CHECK(a.size() - ini > 3 * (size_t)R, "el ultimo trozo no puede quedarse en nada (%.1f s)", (double)(a.size() - ini) / R);
    }
    {   // la senal desplazada (nivel continuo) no es ruido
        std::vector<float> a; calla(a, 0.5); habla(a, 3, 0.1f); calla(a, 0.5); for (float & v : a) v += 0.12f;
        voz_vad_info in{}; std::vector<float> b = a; CHECK(voz_vad_trim(b, R, &in), "con 0,12 de continua no se oia la voz"); CHECK(in.speech_ms > 2500 && in.speech_ms < 3400, "voz %d ms", in.speech_ms);
    }
    {   // voz sobre un ventilador fuerte: se reconoce entera en vez de decir que no hay voz. El ventilador solo sigue siendo "sin voz"
        std::vector<float> a; calla(a, 1, 0.10f); for (int k = 0; k < 4; k++) { habla(a, 0.7, 0.10f, 0.10f); calla(a, 0.4, 0.10f); }
        std::vector<float> b = a; voz_vad_info in{}; CHECK(voz_vad_trim(b, R, &in), "voz con mucho ruido: no se oye (ruido %.4f)", in.noise);
        std::vector<float> c; calla(c, 5, 0.10f); CHECK(!voz_vad_trim(c, R), "un ventilador no es voz");
        std::vector<float> d; calla(d, 5, 0.002f); CHECK(!voz_vad_trim(d, R), "el silencio no es voz");
    }
    // las frases de subtitulos, de una en una
    auto q = [](const char * t) { return voz_quita_coletillas(t); };
    { const char * t = "Gracias por ver el informe tan rápido. He puesto un enlace a la página y suscríbete si quieres recibir los avisos."; CHECK(q(t) == t, "dictado valido: '%s'", q(t).c_str()); }
    CHECK(q("Mañana llego a las nueve. Subtítulos realizados por la comunidad de Amara.org") == "Mañana llego a las nueve.", "cola de subtitulos: '%s'", q("Mañana llego a las nueve. Subtítulos realizados por la comunidad de Amara.org").c_str());
    CHECK(q("¡Suscríbete al canal!").empty(), "suscribete"); CHECK(q("Gracias por ver el vídeo.").empty(), "gracias por ver");
    CHECK(q("Nos vemos el lunes. ¡Gracias por ver el vídeo!") == "Nos vemos el lunes.", "despedida al final: '%s'", q("Nos vemos el lunes. ¡Gracias por ver el vídeo!").c_str());
    CHECK(q("La página es www.ejemplo.es y el libro está traducido por Marta.") == "La página es www.ejemplo.es y el libro está traducido por Marta.", "direccion web");
    CHECK(q("").empty() && q("...").size() <= 3, "vacio");
    std::printf("[voz 1646: dictados largos y fieles] %d comprobaciones, %d fallos\n", checks, fails);
    return fails ? 1 : 0;
}
