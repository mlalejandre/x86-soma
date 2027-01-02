// SOMA_241_VOZ: reconocimiento de voz (voz a texto) con whisper.cpp, como programa de ring 3 de SOMA.
//
//   voz.elf -H <MiB> [-m modelo] [-l idioma] [-t hilos] [-v] [-n] archivo.wav
//
// Lo lanza el nucleo (orden "voz", ver src/core/voz.c) con una region de memoria grande bajo demanda en VOZ_HEAP_VA
// (-H dice cuantos MiB). Lee el modelo ggml y el WAV del almacen BIGFS, pasa el audio a 16 kHz mono y escribe el texto
// en la salida: una linea por segmento. Las lineas que empiezan por "[voz]" son informacion, no texto reconocido.
#include "whisper.h"
#include "ggml.h"
#include "voz_filtros.h"   // SOMA_245: contra las alucinaciones
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <vector>
#include <string>
#include <cmath>

extern "C" {
void voz_heap_init(void * base, size_t size);
size_t voz_heap_peak(void);
uint64_t voz_uptime_ms(void);
void voz_flush(void);
void voz_exit(int code) __attribute__((noreturn));
extern int voz_quiet_stderr;
extern int voz_pretouch;
extern int ggml_soma_de_cuatro;          // SOMA_1645: ggml-cpu.c
int voz_threads_free(void);
long voz_getargs(char * buf, long n);
int voz_map_heap(void * va, unsigned long size);
}

#define VOZ_HEAP_VA 0x8040000000ULL                 // USER_BASE + 1 GiB (ver usermode.h del nucleo)

static int g_verbose;
static void log_cb(enum ggml_log_level level, const char * text, void *) {
    if (g_verbose) std::fputs(text, stdout);
    else if (level == GGML_LOG_LEVEL_ERROR) std::printf("[voz] %s", text);   // sin la marca, el dictado lo escribiria como texto
}

// ---- WAV -> float 16 kHz mono
static int16_t rd16(const uint8_t * p) { return (int16_t)(p[0] | p[1] << 8); }
static uint32_t rd32(const uint8_t * p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

static bool load_wav(const char * path, std::vector<float> & out, std::string & err, double & secs) {
    FILE * f = std::fopen(path, "rb");
    if (!f) { err = "no se puede abrir el audio (debe estar en el almacen BIGFS)"; return false; }
    std::fseek(f, 0, SEEK_END); long size = std::ftell(f); std::fseek(f, 0, SEEK_SET);
    if (size < 44 || size > 512L * 1024 * 1024) { std::fclose(f); err = "tamano de WAV no valido"; return false; }
    std::vector<uint8_t> d((size_t)size);
    size_t got = std::fread(d.data(), 1, d.size(), f);
    std::fclose(f);
    if (got != d.size() || std::memcmp(d.data(), "RIFF", 4) || std::memcmp(d.data() + 8, "WAVE", 4)) { err = "no es un WAV (RIFF/WAVE)"; return false; }
    uint32_t rate = 0, ch = 0, bits = 0, fmt = 0; const uint8_t * pcm = nullptr; size_t pcm_len = 0;
    for (size_t o = 12; o + 8 <= d.size();) {
        uint32_t id_len = rd32(&d[o + 4]);
        if (!std::memcmp(&d[o], "fmt ", 4) && id_len >= 16 && o + 8 + 16 <= d.size()) {
            fmt = (uint16_t)rd16(&d[o + 8]); ch = (uint16_t)rd16(&d[o + 10]); rate = rd32(&d[o + 12]); bits = (uint16_t)rd16(&d[o + 22]);
            if (fmt == 0xFFFE && id_len >= 40) fmt = (uint16_t)rd16(&d[o + 32]);   // WAVE_FORMAT_EXTENSIBLE: subformato
        } else if (!std::memcmp(&d[o], "data", 4)) {
            pcm = &d[o + 8]; pcm_len = std::min<size_t>(id_len, d.size() - o - 8);
            break;
        }
        o += 8 + id_len + (id_len & 1);
    }
    if (!pcm || !rate || !ch || ch > 8) { err = "WAV sin datos o sin formato"; return false; }
    if (!((fmt == 1 && (bits == 8 || bits == 16 || bits == 24 || bits == 32)) || (fmt == 3 && bits == 32))) { err = "formato de WAV no soportado (PCM de 8/16/24/32 bits o float)"; return false; }
    size_t bps = bits / 8, frames = pcm_len / (bps * ch);
    std::vector<float> mono(frames);
    for (size_t i = 0; i < frames; i++) {
        float acc = 0;
        for (uint32_t c = 0; c < ch; c++) {
            const uint8_t * p = pcm + (i * ch + c) * bps;
            float v;
            if (fmt == 3) { uint32_t u = rd32(p); float fv; std::memcpy(&fv, &u, 4); v = fv; }
            else if (bits == 8) v = ((int)p[0] - 128) / 128.0f;
            else if (bits == 16) v = rd16(p) / 32768.0f;
            else if (bits == 24) v = (float)((int32_t)((uint32_t)p[0] << 8 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 24) >> 8) / 8388608.0f;
            else v = (float)(int32_t)rd32(p) / 2147483648.0f;
            acc += v;
        }
        mono[i] = acc / (float)ch;
    }
    secs = (double)frames / rate;
    if (rate == WHISPER_SAMPLE_RATE) { out.swap(mono); return true; }
    // remuestreo con un filtro sinc enventanado (Hann, 32 coeficientes por lado): pasa banda hasta ~7,2 kHz, sin el aliasing
    // que da la interpolacion lineal al bajar de 44,1/48 kHz a 16 kHz (whisper se equivoca bastante mas con el audio "sucio")
    size_t n_out = (size_t)((double)frames * WHISPER_SAMPLE_RATE / rate);
    out.resize(n_out);
    const double ratio = (double)WHISPER_SAMPLE_RATE / rate;              // < 1 al bajar de frecuencia
    const double fc = 0.45 * (ratio < 1.0 ? ratio : 1.0);                 // corte relativo a la frecuencia de origen
    const int half = (int)(16.0 / (ratio < 1.0 ? ratio : 1.0));           // coeficientes por lado (en muestras de origen)
    const double PI = 3.14159265358979323846;
    for (size_t j = 0; j < n_out; j++) {
        double x = j / ratio;
        long c = (long)x;
        double acc = 0, wsum = 0;
        for (long k = c - half + 1; k <= c + half; k++) {
            if (k < 0 || k >= (long)frames) continue;
            double d = x - (double)k;
            double sx = 2 * PI * fc * d;
            double sinc = d == 0 ? 1.0 : std::sin(sx) / sx;
            double w = 0.5 + 0.5 * std::cos(PI * d / half);
            double h = 2 * fc * sinc * w;
            acc += mono[(size_t)k] * h; wsum += h;
        }
        out[j] = (float)(wsum != 0 ? acc / wsum : 0);
    }
    return true;
}

static void progress_cb(struct whisper_context *, struct whisper_state *, int progress, void *) {
    static int last = -1;
    if (progress / 25 != last / 25 && progress < 100) { std::printf("[voz] %d %%\n", progress); voz_flush(); }
    last = progress;
}

// SOMA_1644_BANCO_DICTADO: lo que se elige en la linea de ordenes. Los valores de aqui son los del dictado; las opciones sueltas
// (-C -V -G -M -F -b) sirven para medir cada pieza por separado con tools/banco_dictado.py.
struct voz_opc {
    const char * model = "/modelos/ggml-base-q5_1.bin", * lang = "es", * prompt = nullptr;
    int threads = 0, beam = 5;
    bool no_ts = true;               // -T: con marcas de tiempo
    bool short_ctx = true;           // -C: ventana completa de 30 s en el codificador
    bool use_vad = true;             // -V: sin recortar silencios
    bool filtros = true;             // -F: sin los filtros de texto (245 y 249)
    bool fiel = true;                // -W: como antes del parche 1646 (una frase de subtitulos tira el tramo entero)
    bool detalle = false;            // -D: una linea "#" con los tiempos de cada etapa y la confianza
    int margen = 192;                // -M: posiciones (20 ms) que se le dan de mas al codificador con la ventana recortada
    int pre = 10, post = 15, pausa = 20;   // -G: margenes del recorte, en tramas de 20 ms
    int trozo = 26;                  // -S: SOMA_1646: lo que dure mas de estos segundos (y 3) se parte en las pausas (0 = no se parte)
    bool marcas = false;             // -K: decodifica con marcas de tiempo aunque no se escriban
};
struct voz_res {
    std::string text;
    int printed = 0, dropped = 0;
    double lp = 0, lpmin = 0;        // media del logaritmo de la probabilidad de las palabras; la peor media de 5 seguidas
    bool susp = false;
};

static whisper_full_params voz_params(const voz_opc & o, double secs) {
    // SOMA_245: decodificacion conservadora contra alucinaciones: busqueda en haz (5), sin texto previo como contexto, sin tokens de
    // "no habla" (musica, aplausos), y los umbrales de OpenAI para repetir con mas temperatura o descartar un tramo sin voz.
    whisper_full_params p = whisper_full_default_params(o.beam > 1 ? WHISPER_SAMPLING_BEAM_SEARCH : WHISPER_SAMPLING_GREEDY);
    if (o.beam > 1) p.beam_search.beam_size = o.beam;
    p.suppress_nst = true;
    p.temperature = 0.0f;
    p.temperature_inc = 0.2f;
    p.entropy_thold = 2.4f;
    p.logprob_thold = -1.0f;
    p.no_speech_thold = 0.6f;
    p.n_threads = o.threads;
    p.language = o.lang;
    p.translate = false;
    p.no_context = true;
    p.no_timestamps = o.no_ts && !o.marcas;
    p.print_progress = false;
    p.print_realtime = false;
    p.print_special = false;
    p.print_timestamps = false;
    p.suppress_blank = true;
    p.progress_callback = progress_cb;
    // el codificador trabaja siempre sobre 30 s; con audios cortos se le da solo lo necesario (cada posicion son 20 ms, mas margen):
    // varias veces mas rapido para dictados cortos. Con -C se usa la ventana completa (un poco mas preciso).
    if (o.short_ctx && secs < 28.0) { int ctx = (int)(secs * 50.0) + o.margen; p.audio_ctx = ctx < 1500 ? ctx : 0; }
    p.initial_prompt = o.prompt;       // -p: vocabulario inicial (ojo: con la voz sintetica a veces se salta frases; por defecto ninguno)
    // SOMA_249_REPES: tope de tokens por tramo segun lo que dura el audio (unos 8 tokens por segundo de habla como mucho): un bucle
    // de repeticion no puede llenar la salida. Sin marcas de tiempo todo el dictado es un solo tramo.
    if (o.no_ts && !o.marcas) p.max_tokens = (int)(secs * 9.0) + 24;
    return p;
}

// SOMA_245: limpieza de cada tramo: probabilidad de "no hay voz", confianza media de sus palabras, anotaciones, frases tipicas
// de subtitulos y bucles de repeticion. Lo descartado se cuenta (con -v se ve por que).
// SOMA_249_REPES: los tramos que se quedan se juntan y se limpian de repeticiones TODOS juntos (whisper repite a veces la frase
// entera en tramos seguidos), y se escriben una sola vez al final.
static bool voz_decodifica(whisper_context * ctx, const voz_opc & o, const whisper_full_params & p, const float * pcm, int n_pcm, double secs, voz_res & r) {
    r = voz_res();
    if (whisper_full(ctx, p, pcm, n_pcm) != 0) return false;
    int n = whisper_full_n_segments(ctx);
    std::string raw;
    std::vector<float> lps;
    for (int i = 0; i < n; i++) {
        float nsp = whisper_full_get_segment_no_speech_prob(ctx, i);
        double psum = 0; int pn = 0;
        for (int k = 0; k < whisper_full_n_tokens(ctx, i); k++) {
            whisper_token_data td = whisper_full_get_token_data(ctx, i, k);
            if (td.id >= whisper_token_eot(ctx)) continue;            // tokens especiales y marcas de tiempo
            psum += td.p; pn++; lps.push_back(td.plog);
        }
        float pavg = pn ? (float)(psum / pn) : 0.0f;
        const char * crudo = whisper_full_get_segment_text(ctx, i);
        std::string t = voz_strip_annotations(crudo);
        if (o.filtros) t = voz_collapse_repeats(o.fiel ? voz_quita_coletillas(t) : t);
        const char * why = nullptr; bool weak = false;
        if (t.empty()) why = "vacio o solo anotaciones";
        else if (!o.filtros) why = nullptr;
        else if (nsp > 0.6f && pavg < 0.5f) why = "sin voz";
        else if (voz_is_stock_phrase(t, &weak) && (!o.fiel || pavg < 0.5f)) why = "frase tipica de subtitulos";
        else if (weak && (nsp > 0.3f || pavg < 0.55f)) why = "frase corta dudosa";
        else if (pavg < 0.3f) why = "confianza muy baja";
        if (why) { r.dropped++; if (g_verbose) std::printf("[voz] descartado (%s; no-voz %.2f, confianza %.2f): %s\n", why, nsp, pavg, t.c_str()); continue; }
        if (!o.no_ts) {
            char ts[64];
            int64_t a0 = whisper_full_get_segment_t0(ctx, i), b0 = whisper_full_get_segment_t1(ctx, i);   // centesimas
            std::snprintf(ts, sizeof ts, "[%02d:%02d.%02d -> %02d:%02d.%02d] ", (int)(a0 / 6000), (int)(a0 / 100 % 60), (int)(a0 % 100), (int)(b0 / 6000), (int)(b0 / 100 % 60), (int)(b0 % 100));
            r.text += ts; r.text += t; r.text += "\n";
        } else { if (!raw.empty()) raw += ' '; raw += t; }
        r.printed++;
    }
    if (!lps.empty()) {
        double s = 0; for (float v : lps) s += v;
        r.lp = s / (double)lps.size(); r.lpmin = r.lp;
        for (size_t i = 0; i + 5 <= lps.size(); i++) { double q = 0; for (size_t k = 0; k < 5; k++) q += lps[i + k]; if (q / 5 < r.lpmin) r.lpmin = q / 5; }
    }
    if (o.no_ts && !raw.empty()) {
        std::string c = o.filtros ? voz_collapse_repeats(raw) : raw;
        r.susp = o.filtros && (c.size() + 8 < raw.size() || voz_words_per_sec(c, secs) > 5.5);
        if (g_verbose && c != raw) std::printf("[voz] repeticion quitada: %s\n", raw.c_str());
        r.text = c + "\n";
    }
    return true;
}

// Un audio ya recortado -> su texto.
static bool voz_reconoce(whisper_context * ctx, const voz_opc & o, const float * pcm, int n_pcm, voz_res & r) {
    double secs = (double)n_pcm / WHISPER_SAMPLE_RATE;
    whisper_full_params p = voz_params(o, secs);
    if (!voz_decodifica(ctx, o, p, pcm, n_pcm, secs, r)) return false;
    // con la ventana de audio recortada whisper entra a veces en bucle: si huele a repeticion, otra vez con la ventana completa
    if (r.susp && p.audio_ctx != 0) {
        if (g_verbose) std::printf("[voz] posible bucle de repeticion: repito con la ventana de audio completa\n");
        p.audio_ctx = 0;
        voz_res r2;
        if (voz_decodifica(ctx, o, p, pcm, n_pcm, secs, r2) && !r2.text.empty() && (!r2.susp || r2.text.size() < r.text.size())) r = r2;
    }
    return true;
}

// Lo que se va juntando de un dictado: los trozos ya reconocidos y las cuentas.
struct voz_suma {
    std::string text;
    int printed = 0, dropped = 0, trozos = 0, mudos = 0;
    double lp = 0, lpmin = 0, secs = 0;      // secs: segundos reconocidos (sin los silencios)
    void junta(const voz_res & r, const voz_opc & o, double s) {
        printed += r.printed; dropped += r.dropped; lp += r.lp; trozos++; secs += s;
        if (r.lpmin < lpmin) lpmin = r.lpmin;
        std::string x = r.text; while (!x.empty() && x.back() == '\n') x.pop_back();
        if (x.empty()) return;
        if (!text.empty()) text += o.no_ts ? " " : "\n";
        text += x;
    }
};
// SOMA_245: detector de voz. Sin voz no se reconoce nada (whisper rellenaria el silencio con frases inventadas); con voz se
// recortan los silencios del principio y del final y se acortan las pausas largas. Con -T (marcas de tiempo) o -V no se recorta.
static bool voz_prepara(const voz_opc & o, const std::vector<float> & todo, size_t ini, size_t fin, std::vector<float> & x, voz_vad_info * info = nullptr) {
    voz_vad_info vi{};
    x.assign(todo.begin() + (long)ini, todo.begin() + (long)fin);
    std::vector<float> rec = x;
    bool any = voz_vad_trim(rec, WHISPER_SAMPLE_RATE, &vi, o.pre, o.post, o.pausa);
    if (info) *info = vi;
    if (!any) return false;
    if (g_verbose) std::printf("[voz] voz detectada: %d ms en %d tramos (ruido %.4f, umbral %.4f); se reconocen %d ms\n", vi.speech_ms, vi.regions, vi.noise, vi.thr, vi.kept_ms);
    if (o.use_vad && o.no_ts) x.swap(rec);
    return true;
}
static void voz_escribe(const voz_opc & o, whisper_context * ctx, const voz_suma & s, uint64_t ms) {
    if (!s.text.empty()) std::printf("%s\n", s.text.c_str());
    if (s.trozos == 0) std::printf("[voz] no se oye ninguna voz: habla mas cerca del microfono o comprueba su volumen\n");
    else if (!s.printed) std::printf(s.dropped ? "[voz] no se entendio con seguridad lo que se dijo: prueba otra vez\n" : "[voz] (no se reconocio ninguna palabra)\n");
    if (o.detalle && ctx) {
        int64_t us[4]; int v[4]; whisper_soma_tiempos(ctx, us, v);
        std::printf("[voz] # audio %.2f total %llu espectro %lld codificador %lld decodificador %lld eleccion %lld pasadas %d palabras %d repes %d lp %.3f lpmin %.3f trozos %d\n",
                    s.secs, (unsigned long long)ms, (long long)(us[0] / 1000), (long long)(us[1] / 1000), (long long)(us[2] / 1000), (long long)(us[3] / 1000),
                    v[1], v[2], v[0], s.trozos ? s.lp / s.trozos : 0.0, s.lpmin, s.trozos);
    }
}
// Un archivo WAV entero en memoria -> texto escrito. 0 = bien; 5 = fallo; 6 = sin voz.
static int voz_entero(whisper_context * ctx, const voz_opc & o, const std::vector<float> & pcm, voz_suma & s) {
    uint64_t t0 = voz_uptime_ms();
    whisper_reset_timings(ctx);
    for (size_t ini = 0; ini < pcm.size();) {
        size_t c = o.no_ts ? voz_corte(pcm, ini, WHISPER_SAMPLE_RATE, o.trozo) : 0, fin = c ? c : pcm.size();
        std::vector<float> x; voz_res r;
        if (voz_prepara(o, pcm, ini, fin, x)) {
            if (!voz_reconoce(ctx, o, x.data(), (int)x.size(), r)) { std::printf("[voz] fallo el reconocimiento\n"); return 5; }
            s.junta(r, o, (double)x.size() / WHISPER_SAMPLE_RATE);
        } else s.mudos++;
        ini = fin;
    }
    voz_escribe(o, ctx, s, voz_uptime_ms() - t0);
    return s.trozos ? 0 : 6;
}

static whisper_context * voz_carga(const voz_opc & o) {
    whisper_context_params cp = whisper_context_default_params();
    cp.use_gpu = false;
    whisper_context * ctx = whisper_init_from_file_with_params(o.model, cp);
    if (!ctx) std::printf("[voz] no se pudo cargar el modelo %s (instalalo con: voz instalar)\n", o.model);
    return ctx;
}

int voz_main(int argc, char ** argv) {
    voz_opc o; const char * wav = nullptr, * lista = nullptr;
    for (int i = 1; i < argc; i++) {
        if (!std::strcmp(argv[i], "-m") && i + 1 < argc) o.model = argv[++i];
        else if (!std::strcmp(argv[i], "-l") && i + 1 < argc) o.lang = argv[++i];
        else if (!std::strcmp(argv[i], "-t") && i + 1 < argc) o.threads = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "-H") && i + 1 < argc) ++i;                 // ya lo uso el arranque
        else if (!std::strcmp(argv[i], "-v")) { g_verbose = 1; voz_quiet_stderr = 0; }
        else if (!std::strcmp(argv[i], "-T")) o.no_ts = false;
        else if (!std::strcmp(argv[i], "-C")) o.short_ctx = false;
        else if (!std::strcmp(argv[i], "-V")) o.use_vad = false;                 // sin recortar silencios
        else if (!std::strcmp(argv[i], "-F")) o.filtros = false;                 // SOMA_1644: sin filtros de texto
        else if (!std::strcmp(argv[i], "-W")) o.fiel = false;
        else if (!std::strcmp(argv[i], "-X")) ggml_soma_de_cuatro = 0;
        else if (!std::strcmp(argv[i], "-D")) o.detalle = true;
        else if (!std::strcmp(argv[i], "-K")) o.marcas = true;
        else if (!std::strcmp(argv[i], "-M") && i + 1 < argc) o.margen = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "-S") && i + 1 < argc) o.trozo = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "-G") && i + 3 < argc) { o.pre = std::atoi(argv[++i]); o.post = std::atoi(argv[++i]); o.pausa = std::atoi(argv[++i]); }
        else if (!std::strcmp(argv[i], "-L") && i + 1 < argc) lista = argv[++i];  // SOMA_1644: muchos audios con el modelo cargado una vez
        else if (!std::strcmp(argv[i], "-b") && i + 1 < argc) o.beam = std::atoi(argv[++i]);   // 1 = voraz (mas rapido)
        else if (!std::strcmp(argv[i], "-p") && i + 1 < argc) { static std::string pr; pr = argv[++i]; for (char & c : pr) if (c == '_') c = ' '; o.prompt = pr.c_str(); }   // palabras_unidas_con_guiones
        else wav = argv[i];
    }
    if (!wav && !lista) { std::printf("[voz] uso: voz [-m modelo] [-l idioma] [-T] [-C] [-V] [-b haz] [-p palabras_clave] [-v] archivo.wav\n"); return 2; }
    // SOMA_244_HILOS: un hilo por nucleo libre (el principal + los secundarios), hasta 4: con mas, el reparto de whisper no gana
    if (o.threads <= 0) { int f = voz_threads_free(); if (f < 0) f = 0; o.threads = 1 + (f < 3 ? f : 3); }
    if (o.threads > 8) o.threads = 8;
    if (o.threads > 1) voz_pretouch = 1;                  // los hilos secundarios no pueden provocar fallos de pagina
    whisper_log_set(log_cb, nullptr);
    ggml_log_set(log_cb, nullptr);

    uint64_t t0 = voz_uptime_ms();
    std::vector<float> pcm; double secs = 0;
    if (wav) {
        std::string err;
        if (!load_wav(wav, pcm, err, secs)) { std::printf("[voz] %s: %s\n", wav, err.c_str()); return 3; }
        if (secs < 0.3) { std::printf("[voz] el audio es demasiado corto (%.1f s)\n", secs); return 3; }
        std::vector<float> x = pcm;                        // sin voz ni siquiera se carga el modelo
        if (!voz_vad_trim(x, WHISPER_SAMPLE_RATE, nullptr)) { voz_escribe(o, nullptr, voz_suma(), 0); return 6; }
    }
    whisper_context * ctx = voz_carga(o);
    if (!ctx) return 4;
    uint64_t t1 = voz_uptime_ms();
    if (g_verbose) std::printf("[voz] modelo cargado en %llu ms; audio %.1f s\n", (unsigned long long)(t1 - t0), secs);

    if (lista) {                                           // SOMA_1644_BANCO_DICTADO: una ruta por linea
        FILE * f = std::fopen(lista, "rb");
        if (!f) { std::printf("[voz] no se puede abrir la lista %s\n", lista); return 3; }
        std::string todo; char b[4096]; size_t k;
        while ((k = std::fread(b, 1, sizeof b, f)) > 0) todo.append(b, k);
        std::fclose(f);
        for (size_t i = 0; i < todo.size();) {
            size_t j = todo.find('\n', i); if (j == std::string::npos) j = todo.size();
            std::string r = todo.substr(i, j - i), err; i = j + 1;
            while (!r.empty() && (r.back() == '\r' || r.back() == ' ')) r.pop_back();
            if (r.empty()) continue;
            std::printf("[voz] == %s\n", r.c_str());
            std::vector<float> a; double sa = 0; voz_suma s;
            if (!load_wav(r.c_str(), a, err, sa)) std::printf("[voz] %s\n", err.c_str());
            else (void)voz_entero(ctx, o, a, s);
            voz_flush();
        }
        whisper_free(ctx);
        return 0;
    }
    voz_suma s;
    int e = voz_entero(ctx, o, pcm, s);
    if (e) { whisper_free(ctx); return e; }
    uint64_t t2 = voz_uptime_ms();
    std::printf("[voz] %.1f s de audio en %.1f s (modelo %.1f s, reconocimiento %.1f s, %d hilo%s, memoria %zu MiB)\n",
                s.secs, (t2 - t0) / 1000.0, (t1 - t0) / 1000.0, (t2 - t1) / 1000.0, o.threads, o.threads == 1 ? "" : "s", voz_heap_peak() >> 20);
    whisper_free(ctx);
    return 0;
}

// ---- arranque: pila propia de 2 MiB (la del proceso es de 64 KiB), constructores globales, argumentos y monton
extern "C" { uint8_t voz_stack[2u << 20] __attribute__((aligned(64), used)); }
int habla_main(int argc, char ** argv);              // SOMA_247_HABLA: habla.cpp
extern "C" void (*__init_array_start[])(void);
extern "C" void (*__init_array_end[])(void);
extern "C" [[noreturn]] void voz_cstart(void) {
    static char args[1024];
    static char * argv[48];
    long n = voz_getargs(args, (long)sizeof args - 1);
    int argc = 0; argv[argc++] = (char *)"voz";
    size_t heap_mib = 256;
    if (n > 0) {
        char * s = args;
        while (*s && argc < 47) {
            while (*s == ' ') *s++ = 0;
            if (!*s) break;
            argv[argc++] = s;
            while (*s && *s != ' ') s++;
        }
    }
    for (int i = 1; i + 1 < argc; i++) if (!std::strcmp(argv[i], "-H")) heap_mib = (size_t)std::atoi(argv[i + 1]);
    if (voz_map_heap((void *)VOZ_HEAP_VA, heap_mib << 20) != 0) { std::printf("[voz] sin memoria para el monton\n"); voz_flush(); voz_exit(4); }
    voz_heap_init((void *)VOZ_HEAP_VA, heap_mib << 20);
    for (void (**f)(void) = __init_array_start; f < __init_array_end; f++) (*f)();
    int r = (argc > 1 && !std::strcmp(argv[1], "--habla")) ? habla_main(argc - 1, argv + 1) : voz_main(argc, argv);   // SOMA_247: texto a voz
    voz_flush();
    voz_exit(r);
}
extern "C" __attribute__((naked, section(".text._start"))) void _start(void) {
    __asm__ volatile ("lea voz_stack+%c0(%%rip), %%rsp\n\tand $-64, %%rsp\n\tcall voz_cstart\n\tud2" : : "i"(sizeof voz_stack));
}
