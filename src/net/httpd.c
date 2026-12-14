#include "arch.h"
#include "httpd.h"
#include "image.h"
#include "tcp.h"
#include "console.h"
#include "fs.h"
#include "mem.h"
#include "pmm.h"
#include "sysinfo.h"
#include "thread.h"
#include "shell.h"
#include "rtc.h"
#include "idt.h"
#include "virtio_net.h"
#include "httpd_policy.h"
#include "net.h"
#if defined(__x86_64__)
#include "cpupower.h"
#include "fwcfg.h"                                    /* SOMA_299_CI */
#endif
#include "soma_str.h"

static int httpd_listen_h = -1;
static uint32_t httpd_hits = 0;

static const char *httpd_strstr(const char *haystack, const char *needle)
{
    if (!haystack || !needle) return 0;
    if (!*needle) return haystack;
    for (; *haystack; haystack++) {
        const char *h = haystack;
        const char *n = needle;
        while (*h && *n && (*h == *n)) { h++; n++; }
        if (!*n) return haystack;
    }
    return 0;
}

static int str_eq(const char *a, const char *b)
{
    while (*a && *b) {
        if (*a != *b) return 0;
        a++; b++;
    }
    return (*a == *b);
}

/* PARCHE 031: el servidor entregaba cualquier ruta del VFS salvo tres patrones: historial del shell (/etc/history.txt),
 * conversaciones y memoria del agente (/mem/, /etc/mem_*.txt), temporales, etc. Ahora solo se sirven rutas "normales"
 * (sin .. ni // ni /./) fuera de las zonas privadas; /agent/ solo expone la pizarra publica. */
static int httpd_default_mode(void);   /* SOMA_795_SEGURIDAD_RED: la pizarra se sirve con la misma politica que /api/blackboard */

/* SOMA_795_SEGURIDAD_RED: lo que se escribe en el panel es texto, no HTML. La pizarra del agente lleva la ultima respuesta del modelo
 * (lo que has preguntado) y un nombre de archivo puede traer '<': antes se escribian tal cual y el navegador de quien mirara el panel
 * los ejecutaba como HTML (XSS) o los interpretaba. Se escapan los cinco caracteres significativos. */
static void put_html(char *out, uint32_t max, uint32_t *pos, const char *s)
{
    for (; s && *s; ++s) {
        switch (*s) {
        case '&':  soma_str_put(out, max, pos, "&amp;");  break;
        case '<':  soma_str_put(out, max, pos, "&lt;");   break;
        case '>':  soma_str_put(out, max, pos, "&gt;");   break;
        case '"':  soma_str_put(out, max, pos, "&quot;"); break;
        case '\'': soma_str_put(out, max, pos, "&#39;");  break;
        default: { char c[2]; c[0] = *s; c[1] = '\0'; soma_str_put(out, max, pos, c); } break;
        }
    }
}

static void render_dashboard(char *resp_body, uint32_t max_len, uint32_t *body_pos)
{
    uint64_t ms = timer_get_uptime_ms();
    uint32_t s = (uint32_t)(ms / 1000);
    uint32_t m = s / 60; s %= 60;
    uint32_t h = m / 60; m %= 60;

    size_t f_free = 0, f_used = 0, f_total = 0;
    pmm_get_stats(&f_free, &f_used, &f_total);

    size_t h_used = 0, h_free = 0;
    kheap_stats(&h_used, &h_free);

    uint32_t files_u = 0, bytes_u = 0, dirty_c = 0;
    vfs_get_stats(&files_u, &bytes_u, &dirty_c);

    soma_str_put(resp_body, max_len, body_pos,
        "<!DOCTYPE html>\n<html>\n<head>\n"
        "<title>SOMA v0.2 :: Bare-Metal Web Dashboard</title>\n"
        "<meta charset='utf-8'>\n"
        "<meta name='viewport' content='width=device-width, initial-scale=1'>\n"
        "<style>\n"
        ":root{--bg:#090d13;--card:#161b22;--border:#30363d;--text:#c9d1d9;--accent:#58a6ff;--green:#3fb950;--purple:#bc8cff;}\n"
        "body{background:var(--bg);color:var(--text);font-family:ui-monospace,SFMono-Regular,Consolas,monospace;padding:24px;margin:0 auto;max-width:1100px;}\n"
        "h1{color:var(--accent);display:flex;align-items:center;gap:12px;border-bottom:1px solid var(--border);padding-bottom:12px;margin-top:0;}\n"
        ".badge{background:#238636;color:#fff;padding:4px 10px;border-radius:12px;font-size:12px;font-weight:bold;}\n"
        ".badge-purple{background:#8957e5;color:#fff;padding:4px 10px;border-radius:12px;font-size:12px;font-weight:bold;}\n"
        ".grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(320px,1fr));gap:16px;margin-bottom:20px;}\n"
        ".card{background:var(--card);border:1px solid var(--border);border-radius:8px;padding:18px;}\n"
        ".card h3{margin-top:0;color:var(--accent);border-bottom:1px solid var(--border);padding-bottom:8px;}\n"
        "pre{background:#04070a;padding:14px;border-radius:6px;color:#7ee787;overflow-x:auto;font-size:13px;line-height:1.4;}\n"
        "table{width:100%;border-collapse:collapse;}\n"
        "th,td{text-align:left;padding:8px;border-bottom:1px solid var(--border);font-size:13px;}\n"
        "th{color:var(--accent);}\n"
        "a{color:var(--accent);text-decoration:none;font-weight:bold;}\n"
        "a:hover{text-decoration:underline;}\n"
        ".btn-link{background:#21262d;border:1px solid var(--border);color:var(--text);padding:4px 8px;border-radius:4px;font-size:12px;}\n"
        ".btn-link:hover{background:#30363d;color:#fff;}\n"
        "</style>\n</head>\n<body>\n"
        "<h1>SOMA v0.2 <span class='badge'>Ring 0 HTTP Server</span> <span class='badge-purple'>Bare-Metal</span></h1>\n"
        "<div class='grid'>\n"
        "<div class='card'>\n"
        "<h3>Telemetria de Hardware</h3>\n"
        "<table>\n"
        "<tr><td><b>Uptime:</b></td><td>"
    );
    if (h > 0) { soma_str_put_dec(resp_body, max_len, body_pos, h); soma_str_put(resp_body, max_len, body_pos, "h "); }
    soma_str_put_dec(resp_body, max_len, body_pos, m); soma_str_put(resp_body, max_len, body_pos, "m ");
    soma_str_put_dec(resp_body, max_len, body_pos, s); soma_str_put(resp_body, max_len, body_pos, "s</td></tr>\n"
        "<tr><td><b>RAM (PMM):</b></td><td>"
    );
    soma_str_put_dec(resp_body, max_len, body_pos, (f_used * 4096ULL) / (1024ULL * 1024ULL));
    soma_str_put(resp_body, max_len, body_pos, " / ");
    soma_str_put_dec(resp_body, max_len, body_pos, (f_total * 4096ULL) / (1024ULL * 1024ULL));
    soma_str_put(resp_body, max_len, body_pos, " MiB</td></tr>\n"
        "<tr><td><b>Heap Dinamico:</b></td><td>"
    );
    soma_str_put_dec(resp_body, max_len, body_pos, h_free / 1024ULL);
    soma_str_put(resp_body, max_len, body_pos, " KiB libres</td></tr>\n"
        "<tr><td><b>Almacenamiento:</b></td><td>"
    );
    soma_str_put_dec(resp_body, max_len, body_pos, files_u);
    soma_str_put(resp_body, max_len, body_pos, "/64 inodos (");
    soma_str_put_dec(resp_body, max_len, body_pos, bytes_u / 1024ULL);
    soma_str_put(resp_body, max_len, body_pos, " KiB usados)</td></tr>\n"
        "<tr><td><b>Hits HTTP:</b></td><td>"
    );
    soma_str_put_dec(resp_body, max_len, body_pos, httpd_hits);
    soma_str_put(resp_body, max_len, body_pos, "</td></tr>\n</table>\n</div>\n");

    soma_str_put(resp_body, max_len, body_pos,
        "<div class='card'>\n"
        "<h3>Pizarra Multi-Agente (/agent/blackboard.txt)</h3>\n"
        "<pre>"
    );
    static char bb_txt[1024];
    /* SOMA_795_SEGURIDAD_RED: la pizarra lleva lo que has preguntado. En un equipo real con 'httpd on' la veia toda la WiFi: se sirve
     * solo con la misma condicion que /api/blackboard (maquina virtual). Y escapada: el modelo puede escribir '<script>'. */
    int r = httpd_default_mode() ? vfs_read("/agent/blackboard.txt", bb_txt, sizeof(bb_txt) - 1) : -1;
    if (r > 0) {
        bb_txt[r] = '\0';
        put_html(resp_body, max_len, body_pos, bb_txt);
    } else {
        soma_str_put(resp_body, max_len, body_pos, "(Pizarra no disponible en este equipo)");
    }
    soma_str_put(resp_body, max_len, body_pos, "</pre>\n</div>\n</div>\n");

    soma_str_put(resp_body, max_len, body_pos,
        "<div class='card'>\n"
        "<h3>Explorador de Archivos VFS V2 (Espacio de Trabajo y Usuario)</h3>\n"
        "<table>\n"
        "<tr><th>Ruta</th><th>Tamano</th><th>Accion</th></tr>\n"
    );

    static char file_list_buf[2048];
    int flen = vfs_format_list_ext(0, 0, file_list_buf, sizeof(file_list_buf) - 1);
    if (flen > 0) {
        file_list_buf[flen] = '\0';
        const char *p = file_list_buf;
        if (httpd_strstr(p, "Archivos: ") == p) p += 10;

        while (*p) {
            while (*p == ' ' || *p == ',') p++;
            if (!*p) break;

            char fname[64];
            uint32_t fp = 0;
            while (*p && *p != ',' && fp < sizeof(fname) - 1) {
                fname[fp++] = *p++;
            }
            fname[fp] = '\0';

            {   /* PARCHE 123: el panel solo lista lo que el servidor sirve (el nombre de un archivo privado tampoco se filtra) */
                char full[sizeof fname + 1]; uint32_t fl = 0;
                if (fname[0] != '/') full[fl++] = '/';
                for (uint32_t q = 0; fname[q] && fl < sizeof full - 1; ++q) full[fl++] = fname[q];
                full[fl] = '\0';
                if (!httpd_path_allowed(full)) continue;
            }
            soma_str_put(resp_body, max_len, body_pos, "<tr><td><b>");
            put_html(resp_body, max_len, body_pos, fname);      /* SOMA_795_SEGURIDAD_RED: el nombre puede traer '<' */
            soma_str_put(resp_body, max_len, body_pos, "</b></td><td>");

            static char test_read[64];
            int fsize = vfs_read(fname, test_read, sizeof(test_read) - 1);
            if (fsize >= 0) {
                soma_str_put_dec(resp_body, max_len, body_pos, (uint64_t)fsize);
                soma_str_put(resp_body, max_len, body_pos, " B");
            } else {
                soma_str_put(resp_body, max_len, body_pos, "-");
            }

            soma_str_put(resp_body, max_len, body_pos, "</td><td><a class='btn-link' href='");
            put_html(resp_body, max_len, body_pos, fname);      /* SOMA_795_SEGURIDAD_RED: tambien en el atributo href */
            soma_str_put(resp_body, max_len, body_pos, "' target='_blank'>Ver Archivo</a></td></tr>\n");
        }
    }

    soma_str_put(resp_body, max_len, body_pos,
        "</table>\n</div>\n"
        "<div class='card' style='margin-top:16px;'>\n"
        "<h3>Endpoints REST API</h3>\n"
        "<p>"
        "<a class='btn-link' href='/api/telemetry'>/api/telemetry</a> "
        "<a class='btn-link' href='/api/fs'>/api/fs</a> "
        "<a class='btn-link' href='/api/blackboard'>/api/blackboard</a> "
        "<a class='btn-link' href='/proc/version'>/proc/version</a> "
        "<a class='btn-link' href='/proc/meminfo'>/proc/meminfo</a> "
        "<a class='btn-link' href='/dev/rtc'>/dev/rtc</a>"
        "</p>\n</div>\n</body>\n</html>\n"
    );
}

static int httpd_default_mode(void);

static void serve_client(int h)
{
    static char rx_buf[2048];
    static char *resp_body = 0;
    static char resp_hdr[512];

    if (!resp_body) {
        resp_body = (char *)kmalloc(16384);
        if (!resp_body) return;
    }

    int n = tcp_recv(h, rx_buf, sizeof(rx_buf) - 1, 1500);
    if (n <= 0) return;
    rx_buf[n] = '\0';
    httpd_hits++;

    char path[128];
    path[0] = '\0';
    int req_status = 0;                                          /* PARCHE 123: 405 metodo no permitido, 414 ruta demasiado larga */
    if (rx_buf[0] == 'G' && rx_buf[1] == 'E' && rx_buf[2] == 'T' && rx_buf[3] == ' ') {
        const char *p = rx_buf + 4;
        while (*p == ' ') p++;
        uint32_t pp = 0;
        while (*p && *p != ' ' && *p != '?' && pp < sizeof(path) - 1) {
            path[pp++] = *p++;
        }
        path[pp] = '\0';
        if (*p && *p != ' ' && *p != '?') { req_status = 414; path[0] = '\0'; }      /* la ruta no cabia: antes se CORTABA y se servia otra distinta */
    } else {
        req_status = 405;
    }

    uint32_t body_pos = 0;
    const char *content_type = "text/html; charset=utf-8";
    int status_code = 200;
    if (req_status) {                                              /* PARCHE 123: peticion rechazada antes de tocar el VFS */
        status_code = req_status;
        soma_str_put(resp_body, 16384, &body_pos, req_status == 405 ? "405 Method Not Allowed\n" : "414 URI Too Long\n");
        content_type = "text/plain; charset=utf-8";
    } else

    if (str_eq(path, "/") || str_eq(path, "/index.html") || str_eq(path, "/dashboard")) {
        render_dashboard(resp_body, 16384, &body_pos);
    } else if (str_eq(path, "/api/telemetry") || str_eq(path, "/api/status")) {
        content_type = "application/json";
        uint64_t ms = timer_get_uptime_ms();
        size_t f_free = 0, f_used = 0, f_total = 0;
        pmm_get_stats(&f_free, &f_used, &f_total);
        size_t h_used = 0, h_free = 0;
        kheap_stats(&h_used, &h_free);
        uint32_t tx_p = 0, rx_p = 0; uint64_t tx_b = 0, rx_b = 0;
        virtio_net_stats(&tx_p, &rx_p, &tx_b, &rx_b);

        soma_str_put(resp_body, 16384, &body_pos, "{\n");
        soma_str_put(resp_body, 16384, &body_pos, "  \"os\": \"SOMA\",\n");
        soma_str_put(resp_body, 16384, &body_pos, "  \"version\": \"0.2-release\",\n");
        soma_str_put(resp_body, 16384, &body_pos, "  \"arch\": \"" MYOS_ARCH_NAME "\",\n");
        soma_str_put(resp_body, 16384, &body_pos, "  \"uptime_ms\": ");
        soma_str_put_dec(resp_body, 16384, &body_pos, ms);
        soma_str_put(resp_body, 16384, &body_pos, ",\n  \"ram_used_mb\": ");
        soma_str_put_dec(resp_body, 16384, &body_pos, (f_used * 4096ULL) / (1024ULL * 1024ULL));
        soma_str_put(resp_body, 16384, &body_pos, ",\n  \"ram_total_mb\": ");
        soma_str_put_dec(resp_body, 16384, &body_pos, (f_total * 4096ULL) / (1024ULL * 1024ULL));
        soma_str_put(resp_body, 16384, &body_pos, ",\n  \"heap_free_kb\": ");
        soma_str_put_dec(resp_body, 16384, &body_pos, h_free / 1024ULL);
        soma_str_put(resp_body, 16384, &body_pos, ",\n  \"net_tx_bytes\": ");
        soma_str_put_dec(resp_body, 16384, &body_pos, tx_b);
        soma_str_put(resp_body, 16384, &body_pos, ",\n  \"net_rx_bytes\": ");
        soma_str_put_dec(resp_body, 16384, &body_pos, rx_b);
        soma_str_put(resp_body, 16384, &body_pos, ",\n  \"http_hits\": ");
        soma_str_put_dec(resp_body, 16384, &body_pos, (uint64_t)httpd_hits);
        soma_str_put(resp_body, 16384, &body_pos, "\n}\n");
    } else if (str_eq(path, "/api/blackboard")) {
        content_type = "application/json";
        static char bb_txt[1024];
        /* SOMA_340_RED_HOSTIL: la pizarra lleva la ultima respuesta del agente (lo que has preguntado). En una maquina virtual solo la
         * ve el anfitrion; en un equipo real con `httpd on` la veria toda la WiFi: ahi no se sirve. */
        int r = httpd_default_mode() ? vfs_read("/agent/blackboard.txt", bb_txt, sizeof(bb_txt) - 1) : -1;
        if (r > 0) bb_txt[r] = '\0'; else bb_txt[0] = '\0';

        soma_str_put(resp_body, 16384, &body_pos, "{\n  \"blackboard\": \"");
        for (int i = 0; bb_txt[i] && body_pos < 16000; ++i) {
            if (bb_txt[i] == '\"' || bb_txt[i] == '\\') {
                soma_str_put(resp_body, 16384, &body_pos, "\\");
            }
            if (bb_txt[i] == '\n') {
                soma_str_put(resp_body, 16384, &body_pos, "\\n");
                continue;
            }
            if ((unsigned char)bb_txt[i] >= 32) {
                char ch[2] = { bb_txt[i], 0 };
                soma_str_put(resp_body, 16384, &body_pos, ch);
            }
        }
        soma_str_put(resp_body, 16384, &body_pos, "\"\n}\n");
    } else if (str_eq(path, "/api/fs")) {
        content_type = "application/json";
        uint32_t files_u = 0, bytes_u = 0, dirty_c = 0;
        vfs_get_stats(&files_u, &bytes_u, &dirty_c);

        soma_str_put(resp_body, 16384, &body_pos, "{\n  \"inodos_usados\": ");
        soma_str_put_dec(resp_body, 16384, &body_pos, files_u);
        soma_str_put(resp_body, 16384, &body_pos, ",\n  \"inodos_max\": 64,\n  \"bytes_usados\": ");
        soma_str_put_dec(resp_body, 16384, &body_pos, bytes_u);
        soma_str_put(resp_body, 16384, &body_pos, ",\n  \"max_file_size\": 16384\n}\n");
    } else {
        if (!httpd_path_allowed(path)) {
            status_code = 403;
            soma_str_put(resp_body, 16384, &body_pos, "403 Forbidden - Acceso denegado a archivo protegido de sistema\n");
        } else {
            content_type = "text/plain; charset=utf-8";
            if (httpd_strstr(path, ".bmp")) content_type = "image/bmp";
            else if (httpd_strstr(path, ".html")) content_type = "text/html; charset=utf-8";

            int r = vfs_read(path, resp_body, 16383);
            if (r >= 0) {
                body_pos = (uint32_t)r;
            } else {
                status_code = 404;
                soma_str_put(resp_body, 16384, &body_pos, "404 Not Found - Archivo no encontrado en RamFS\n");
            }
        }
    }

    uint32_t hdr_pos = 0;
    if (status_code == 200) {
        soma_str_put(resp_hdr, sizeof(resp_hdr), &hdr_pos, "HTTP/1.1 200 OK\r\n");
    } else if (status_code == 403) {
        soma_str_put(resp_hdr, sizeof(resp_hdr), &hdr_pos, "HTTP/1.1 403 Forbidden\r\n");
    } else if (status_code == 405) {
        soma_str_put(resp_hdr, sizeof(resp_hdr), &hdr_pos, "HTTP/1.1 405 Method Not Allowed\r\nAllow: GET\r\n");
    } else if (status_code == 414) {
        soma_str_put(resp_hdr, sizeof(resp_hdr), &hdr_pos, "HTTP/1.1 414 URI Too Long\r\n");
    } else {
        soma_str_put(resp_hdr, sizeof(resp_hdr), &hdr_pos, "HTTP/1.1 404 Not Found\r\n");
    }
    soma_str_put(resp_hdr, sizeof(resp_hdr), &hdr_pos, "Server: SOMA-Kernel/0.2\r\n");
    soma_str_put(resp_hdr, sizeof(resp_hdr), &hdr_pos, "Content-Type: ");
    soma_str_put(resp_hdr, sizeof(resp_hdr), &hdr_pos, content_type);
    soma_str_put(resp_hdr, sizeof(resp_hdr), &hdr_pos, "\r\nContent-Length: ");
    soma_str_put_dec(resp_hdr, sizeof(resp_hdr), &hdr_pos, (uint64_t)body_pos);
    soma_str_put(resp_hdr, sizeof(resp_hdr), &hdr_pos, "\r\nConnection: close\r\n\r\n");

    tcp_send(h, resp_hdr, hdr_pos);
    if (body_pos > 0) {
        tcp_send(h, resp_body, body_pos);
    }
}

/* SOMA_197: el servidor web ya no esta siempre encendido. Publica el panel, la telemetria, la pizarra de los agentes y /www y
 * /public a quien se conecte, sin contrasena: en QEMU es comodo (solo lo ve el anfitrion por localhost:8090), pero en un portatil
 * conectado a una WiFi lo veia toda la red. Ahora:
 *   - por defecto esta ACTIVO en maquina virtual y APAGADO en un equipo real (puerto 80 cerrado);
 *   - `httpd on` / `httpd off` lo cambian al momento y lo recuerdan en /etc/httpd.conf;
 *   - encendido, solo atiende a equipos de la misma red local. */
static volatile int httpd_mode = -1;                   /* -1 = sin decidir (por defecto + /etc/httpd.conf), 0 apagado, 1 activo */
static uint32_t httpd_refused;
static int httpd_default_mode(void)
{
#if defined(__x86_64__)
    /* SOMA_299_CI: QEMU sin KVM (TCG, como en la CI) no siempre marca el bit de hipervisor de CPUID; fw_cfg solo existe en QEMU */
    return (cpupower_info()->hypervisor || fwcfg_open("etc/e820") != 0) ? 1 : 0;
#elif defined(PLATFORM_qemu_virt)
    return 1;
#else
    return 0;
#endif
}
static void httpd_load_conf(void)
{
    char t[96]; int n = vfs_read("/etc/httpd.conf", t, sizeof t - 1);
    t[n > 0 ? n : 0] = 0;
    httpd_mode = httpd_conf_mode(t, httpd_default_mode());
}
static struct despertador httpd_desp;                    /* SOMA_569_REPOSO_VACIO */
static void httpd_avisa(void) { despertador_avisa(&httpd_desp); }

void httpd_thread_func(void *arg)
{
    (void)arg;
    int said = -1;
    thread_sleep(1500);                                 /* el disco (y con el /etc/httpd.conf) se monta durante el arranque */
    httpd_load_conf();
    for (;;) {
        int want = httpd_mode == 1;
        if (want && httpd_listen_h < 0) {
            httpd_listen_h = tcp_listen(80);
            if (httpd_listen_h < 0) { if (said != 2) kprint("HTTPD: Error abriendo socket listen en puerto 80\n"); said = 2; thread_sleep(2000); continue; }
            if (said != 1) kprint("HTTPD: Servidor Web Bare-Metal activo en puerto 80 (http://localhost:8090/), solo para la red local\n");
            said = 1;
        } else if (!want && httpd_listen_h >= 0) {
            tcp_close(httpd_listen_h); httpd_listen_h = -1;
            kprint("HTTPD: servidor web apagado (puerto 80 cerrado)\n"); said = 0;
        }
        if (httpd_listen_h < 0) {
            if (said < 0) { kprint("HTTPD: servidor web apagado en este equipo (se enciende con: httpd on)\n"); said = 0; }
            thread_sleep(500);
            continue;
        }
        /* SOMA_199: antes esperaba 200 ms seguidos dentro de tcp_accept, que no duerme: el hilo se despertaba en cada tic del reloj
         * (unas 1000 veces por segundo) aunque nadie se conectase nunca. El saludo TCP lo completa la pila de red por su cuenta; aqui
         * basta mirar 50 veces por segundo si hay una conexion establecida. */
        /* SOMA_522_RED_REPOSO: y aun asi, cada mirada daba vueltas 1 ms sondeando la tarjeta (un 5 % de la CPU sin que nadie se
         * conectase). Ahora solo se mira la tabla de conexiones (la tarjeta la vacia netd); en reposo cada 50 ms y, durante 2 s
         * despues de atender a alguien, cada 5 ms (una pagina trae varias peticiones seguidas). */
        static uint64_t ultima_visita;
        int client = tcp_accept_listo(httpd_listen_h);
        if (client >= 0) {
            ultima_visita = timer_get_uptime_ms();
            uint8_t peer[4];
            if (tcp_peer_ip(client, peer) == 0 && httpd_peer_allowed(peer, net_ip, net_netmask)) serve_client(client);
            else httpd_refused++;                       /* de fuera de la red local: se cierra sin responder */
            tcp_close(client);
            continue;                                   /* puede haber mas en cola */
        }
        /* SOMA_569_REPOSO_VACIO: en reposo ya no mira 20 veces por segundo: la pila TCP le avisa al establecerse una conexion
         * entrante (tcp_aviso_aceptada) y, por si acaso, mira una vez por segundo. Tras atender a alguien, cada 5 ms como antes. */
        if (timer_get_uptime_ms() - ultima_visita < 2000) thread_sleep(5);
        else { tcp_aviso_aceptada = httpd_avisa; despertador_espera(&httpd_desp, 1000); }
    }
}

static int httpd_arg(const char *a, const char *w) { while (*a == ' ') a++; while (*w && *a == *w) { a++; w++; } return !*w && (!*a || *a == ' '); }
int cmd_httpd(const char *args, char *out_buf, uint32_t max_out)
{
    uint32_t p = 0;
    int on = httpd_arg(args, "on") || httpd_arg(args, "activar"), off = httpd_arg(args, "off") || httpd_arg(args, "apagar");
    if (on || off) {                                                       /* SOMA_197 */
        struct tcb *th = thread_current();
        if (th && th->agent_mode) { kprint("httpd: encender o apagar el servidor web es cosa del usuario, no de un agente\n"); soma_str_put(out_buf, max_out, &p, "httpd: denegado a los agentes"); return 1; }
        const char *t = on ? "# Servidor web de SOMA (parche 197): httpd on | httpd off\nservidor=activo\n" : "# Servidor web de SOMA (parche 197): httpd on | httpd off\nservidor=apagado\n";
        uint32_t n = 0; while (t[n]) n++;
        if (vfs_write("/etc/httpd.conf", t, n) < 0) kprint("httpd: no se pudo guardar /etc/httpd.conf (el cambio vale hasta reiniciar)\n");
        httpd_mode = on ? 1 : 0;
        kprint(on ? "httpd: servidor web ENCENDIDO. Lo ve cualquier equipo de tu red local (panel, telemetria, pizarra de agentes, /www y /public).\n"
                  : "httpd: servidor web APAGADO (el puerto 80 se cierra en un momento).\n");
        soma_str_put(out_buf, max_out, &p, on ? "HTTPD: encendido" : "HTTPD: apagado");
        return 1;
    }
    int active = httpd_listen_h >= 0;
    kprint("\nESTADO DEL SERVIDOR WEB HTTPD (Ring 0):\n----------------------------------------\n");
    kprint("  Estado:           "); kprint(active ? "ESCUCHANDO en el puerto 80 (solo equipos de la red local)\n" : httpd_mode == 1 ? "encendiendo...\n" : "APAGADO (puerto 80 cerrado)\n");
    kprint("  Por defecto:      "); kprint(httpd_default_mode() ? "activo (maquina virtual)\n" : "apagado (equipo real)\n");
    kprint("  Peticiones (Hits): "); kprint_dec(httpd_hits); kprint("   Rechazadas (fuera de la red local): "); kprint_dec(httpd_refused); kprint("\n");
    if (active) {
        kprint("  Dashboard URL:    http://localhost:8090/ (QEMU) o http://<ip de SOMA>/\n");
        kprint("  REST Endpoints:   /api/telemetry , /api/fs , /api/blackboard\n");
    }
    kprint("  Cambiar:          httpd on | httpd off  (se recuerda en /etc/httpd.conf)\n");
    kprint("----------------------------------------\n");

    soma_str_put(out_buf, max_out, &p, active ? "HTTPD: Puerto 80 activo | Hits: " : "HTTPD: apagado | Hits: ");
    soma_str_put_dec(out_buf, max_out, &p, (uint64_t)httpd_hits);
    return 1;
}
