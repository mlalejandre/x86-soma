// SOMA_1647_DICTADO_ADELANTADO y SOMA_1648_DICTADO_PAUSA: el dictado mientras se habla da EXACTAMENTE el mismo texto que el audio entero al final, calle
// quien calle y cuando calle. Se compila voz.cpp con un whisper de mentira cuyo "texto" es la huella de las muestras que recibe: una muestra de mas o de
// menos cambia el texto. El reloj tambien es de mentira: reconocer "tarda" lo que se diga y mientras tanto el microfono sigue grabando.
#define VOZ_PRUEBA
#include "../src/user/voz/voz.cpp"

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; std::printf("FALLO (linea %d): ", __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static voz_buzon buzon; static std::vector<std::string> seguros;   // SOMA_1651: lo que en cada momento "ya no va a cambiar"
static uint64_t reloj = 1000; static int tarda = 900, cargar = 2000, pasadas, completas; static std::string texto;
extern "C" {
int voz_quiet_stderr, voz_pretouch, ggml_soma_de_cuatro = 1;
uint64_t voz_uptime_ms(void) { return reloj; }
void voz_duerme(unsigned ms) { reloj += ms; }
void voz_flush(void) { } void voz_exit(int c) { std::exit(c); }
size_t voz_heap_peak(void) { return 0; } int voz_threads_free(void) { return 0; }
void ggml_log_set(ggml_log_callback, void *) { }
void whisper_log_set(ggml_log_callback, void *) { }
whisper_context_params whisper_context_default_params(void) { return whisper_context_params{}; }
whisper_full_params whisper_full_default_params(whisper_sampling_strategy) { whisper_full_params p; std::memset((void *)&p, 0, sizeof p); return p; }
whisper_context * whisper_init_from_file_with_params(const char *, whisper_context_params) { reloj += (uint64_t)cargar; return (whisper_context *)&texto; }
void whisper_free(whisper_context *) { } void whisper_reset_timings(whisper_context *) { }
void whisper_soma_tiempos(whisper_context *, int64_t us[4], int v[4]) { for (int i = 0; i < 4; i++) { us[i] = 0; v[i] = 0; } }
int whisper_full(whisper_context *, whisper_full_params p, const float * x, int n) {
    uint64_t h = 1469598103934665603ull; for (int i = 0; i < n; i++) { uint32_t u; std::memcpy(&u, x + i, 4); h = (h ^ u) * 1099511628211ull; }
    pasadas++; if (buzon.seguro && !buzon.parcial_desde) seguros.push_back(std::string(buzon.parcial).substr(0, buzon.seguro));
    for (int t = 0; t < tarda; t += 10) { reloj += 10; if (p.abort_callback && p.abort_callback(p.abort_callback_user_data)) return -6; }
    completas++; texto = "h" + std::to_string(h); return 0;
}
int whisper_full_n_segments(whisper_context *) { return 1; }
const char * whisper_full_get_segment_text(whisper_context *, int) { return texto.c_str(); }
float whisper_full_get_segment_no_speech_prob(whisper_context *, int) { return 0; }
int64_t whisper_full_get_segment_t0(whisper_context *, int) { return 0; } int64_t whisper_full_get_segment_t1(whisper_context *, int) { return 0; }
int whisper_full_n_tokens(whisper_context *, int) { return 1; }
whisper_token_data whisper_full_get_token_data(whisper_context *, int, int) { whisper_token_data d; std::memset((void *)&d, 0, sizeof d); d.p = 0.9f; d.plog = -0.1f; return d; }
whisper_token whisper_token_eot(whisper_context *) { return 50257; }
}

static unsigned sem = 7;
static float azar() { sem = sem * 1103515245u + 12345u; return (float)((sem >> 16) & 0x7FFF) / 32768.0f - 0.5f; }
static void suena(std::vector<int16_t> & v, double s, double a) { size_t n = (size_t)(s * 16000); for (size_t i = 0; i < n; i++) { double t = (double)v.size() / 16000, f = t / 0.24 - std::floor(t / 0.24); v.push_back((int16_t)(32767 * (a * (f < 0.75 ? 1.0 : 0.4) * std::sin(t * 1131) + azar() * 0.002))); } }

static std::string entero(const std::vector<int16_t> & a, const voz_opc & o) {
    std::vector<float> x; for (int16_t v : a) x.push_back((float)v / 32768.0f);
    voz_suma s; (void)voz_entero((whisper_context *)&texto, o, x, s); return s.text;
}
struct res { std::string text; uint64_t espera; int codigo; };
static res vivo(const std::vector<int16_t> & a, const voz_opc & o, uint64_t cancela = 0) {
    std::memset((void *)&buzon, 0, sizeof buzon);
    voz_micro m; m.b = &buzon; m.audio = a.data(); m.ensayo = true; m.total = (uint32_t)a.size(); m.t0 = reloj - 350;
    if (cancela) { m.ensayo = false; buzon.muestras = (uint32_t)a.size(); buzon.orden = VOZ_O_CANCELA; }
    res r; r.codigo = voz_en_vivo(o, m); r.espera = m.t_fin ? reloj - m.t_fin : 0; r.text = std::string(buzon.parcial); return r;
}

int main() {
    FILE * nada = std::freopen("/dev/null", "w", stdout);          // lo que escribe el programa no interesa aqui
    voz_opc o; o.threads = 1; o.pausa_ya = true; voz_opc sin = o; sin.pausa_ya = false;
    int distintos = 0, n = 0, nseg = 0, malseg = 0; std::string malos;
    for (int k = 0; k < 48; k++) {                                // dictados al azar: de 1 a 70 s, con pausas de 0,1 a 2 s y acabando callado o no
        sem = 1000u + (unsigned)k * 77u; std::vector<int16_t> a;
        suena(a, 0.1 + (azar() + 0.5) * 0.4, 0);
        const int tr = 1 + (int)((azar() + 0.5) * (k % 3 == 0 ? 14 : 4));
        for (int i = 0; i < tr; i++) { suena(a, 0.6 + (azar() + 0.5) * 5, 0.2); if (i + 1 < tr || k % 2) suena(a, 0.1 + (azar() + 0.5) * 1.9, 0); }
        tarda = 50 + (k * 37) % 3000; cargar = (k * 911) % 5000; o.trozo = sin.trozo = k % 4 == 0 ? 14 : 26;
        const std::string e = entero(a, o), v = (seguros.clear(), vivo(a, o).text), w = vivo(a, sin).text;
        for (auto & q : seguros) { nseg++; if (e.compare(0, q.size(), q)) malseg++; }
        n++; if (e != v || e != w || e.empty()) { distintos++; malos += " " + std::to_string(k); }
    }
    CHECK(distintos == 0, "%d de %d dictados con otro texto:%s", distintos, n, malos.c_str());
    CHECK(nseg > 20 && malseg == 0, "lo dado por seguro cambio despues %d veces de %d", malseg, nseg);
    o.trozo = sin.trozo = 26; tarda = 900; cargar = 1000;
    {   // 4 s de voz y 1,5 s callado antes de soltar: con la pausa ya esta hecho
        std::vector<int16_t> a; suena(a, 0.3, 0); suena(a, 4, 0.2); suena(a, 1.5, 0);
        res s = vivo(a, sin), c = vivo(a, o);
        CHECK(s.espera >= 900 && s.espera < 1100, "sin la pausa: %llu ms", (unsigned long long)s.espera);
        CHECK(c.espera < 60, "con la pausa: %llu ms", (unsigned long long)c.espera);
    }
    {   // se sigue hablando a los 0,5 s: lo adelantado se deja enseguida y no retrasa el final
        std::vector<int16_t> a; suena(a, 0.3, 0); suena(a, 3, 0.2); suena(a, 0.5, 0); suena(a, 3, 0.2);
        pasadas = completas = 0; res c = vivo(a, o);
        CHECK(pasadas - completas >= 1, "tenia que haber dejado un calculo a medias (%d pasadas, %d completas)", pasadas, completas);
        CHECK(c.espera < 1100, "espera %llu ms", (unsigned long long)c.espera);
    }
    {   // un dictado de 60 s: al soltar solo queda el ultimo trozo
        std::vector<int16_t> a; for (int i = 0; i < 15; i++) { suena(a, 3.5, 0.2); suena(a, 0.5, 0); }
        suena(a, 2, 0.2); tarda = 3000; res c = vivo(a, sin); CHECK(c.espera <= 3100, "espera %llu ms con trozos de 3 s", (unsigned long long)c.espera); tarda = 900;
    }
    {   // cancelar, y un dictado mudo
        std::vector<int16_t> a; suena(a, 2, 0.2); CHECK(vivo(a, o, 1).codigo == 0 && !buzon.parcial[0], "cancelado: sin texto");
        std::vector<int16_t> z; suena(z, 3, 0); res r = vivo(z, o); CHECK(r.codigo == 6 && r.text.empty(), "mudo: codigo %d", r.codigo);
    }
    if (nada) std::fflush(stdout);
    std::fprintf(stderr, "[voz 1647: el dictado mientras se habla] %d comprobaciones (%d dictados al azar), %d fallos\n", checks, n, fails);
    return fails ? 1 : 0;
}
