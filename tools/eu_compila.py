#!/usr/bin/env python3
"""SOMA_1623_INTEL_CALCULO: traduce los programas de src/arch/x86_64/eu/*.comp (GLSL) a instrucciones de los nucleos de la grafica Intel de generacion 9
y escribe src/arch/x86_64/pc_intel_programas.h. Solo hace falta si se cambia un programa: el resultado esta en el repositorio, y SOMA no lleva dentro
ningun traductor.

La traduccion la hace Mesa (https://mesa3d.org, licencia MIT), que trae para esto una grafica simulada: no hace falta tener una Intel. En Linux:
    sudo apt build-dep mesa && apt source mesa && cd mesa-*
    meson setup /tmp/mesa_b -Dbuildtype=release -Dgallium-drivers=iris -Dvulkan-drivers= -Dtools=intel,drm-shim -Dplatforms= -Dglx=disabled -Degl=enabled -Dgles2=enabled
    ninja -C /tmp/mesa_b
    python3 tools/eu_compila.py /tmp/mesa_b include        (include: el directorio include de las fuentes de Mesa)
Los programas son de SOMA. De Mesa solo sale la traduccion."""
import glob, os, re, subprocess, sys, tempfile
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if len(sys.argv) != 3: print(__doc__); sys.exit(2)
B, INC = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
C = r'''
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl31.h>
#include <stdio.h>
int main(int c, char **v) {
    (void)c; EGLDisplay d = eglGetPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, 0);
    if (!eglInitialize(d, 0, 0)) return puts("sin EGL"), 1;
    eglBindAPI(EGL_OPENGL_ES_API);
    EGLint a[] = { EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 1, EGL_NONE };
    eglMakeCurrent(d, 0, 0, eglCreateContext(d, EGL_NO_CONFIG_KHR, 0, a));
    FILE *f = fopen(v[1], "r"); static char b[1 << 16], l[8192]; b[fread(b, 1, sizeof b - 1, f)] = 0; const char *s = b; GLint ok;
    GLuint h = glCreateShader(GL_COMPUTE_SHADER); glShaderSource(h, 1, &s, 0); glCompileShader(h); glGetShaderiv(h, GL_COMPILE_STATUS, &ok);
    if (!ok) { glGetShaderInfoLog(h, sizeof l, 0, l); return puts(l), 1; }
    GLuint p = glCreateProgram(); glAttachShader(p, h); glLinkProgram(p); glUseProgram(p); GLuint B[6]; glGenBuffers(6, B);
    for (GLuint i = 0; i < 6; i++) { glBindBuffer(GL_SHADER_STORAGE_BUFFER, B[i]); glBufferData(GL_SHADER_STORAGE_BUFFER, 1 << 20, 0, GL_STATIC_DRAW); glBindBufferBase(GL_SHADER_STORAGE_BUFFER, i, B[i]); }
    glDispatchCompute(4, 64, 1); glFinish(); return glGetError() != 0;
}'''
sal = ["/* SOMA_1623_INTEL_CALCULO: hecho por tools/eu_compila.py a partir de src/arch/x86_64/eu: no se toca a mano. Instrucciones de los nucleos de la",
       " * grafica Intel de generacion 9, de 128 bits, de 16 en 16 puntos */", "#ifndef SOMA_PC_INTEL_PROGRAMAS_H", "#define SOMA_PC_INTEL_PROGRAMAS_H", "#include <stdint.h>"]
with tempfile.TemporaryDirectory() as td:
    open(td + "/c.c", "w").write(C); open(td + "/egl.json", "w").write('{"file_format_version":"1.0.0","ICD":{"library_path":"%s/src/egl/libEGL_mesa.so.0"}}' % B)
    subprocess.check_call(["cc", td + "/c.c", "-I" + INC, "-o", td + "/c", "-lEGL", "-lGLESv2"])
    for f in sorted(glob.glob(os.path.join(R, "src/arch/x86_64/eu/*.comp"))):
        n = os.path.basename(f)[:-5]; d = os.path.join(td, n); os.mkdir(d)
        e = dict(os.environ, __EGL_VENDOR_LIBRARY_FILENAMES=td + "/egl.json", LD_LIBRARY_PATH=":".join(B + x for x in ("/src/egl", "/src/gallium/targets/dri", "/src/gbm")), GBM_BACKENDS_PATH=B + "/src/gbm/backends/dri",
                 INTEL_STUB_GPU="1", INTEL_STUB_GPU_PLATFORM="kbl", INTEL_STUB_GPU_DEVICE_ID="0x5917", MESA_SHADER_CACHE_DISABLE="true", LD_PRELOAD=B + "/src/intel/tools/libintel_noop_drm_shim.so",
                 INTEL_DEBUG="cs,nocompact", INTEL_SHADER_BIN_DUMP_PATH=d)
        r = subprocess.run([td + "/c", f], env=e, capture_output=True, text=True); t = r.stdout + r.stderr
        m = re.findall(r"SIMD(\d+) shader: (\d+) instructions.*?(\d+):(\d+) spills", t)
        if r.returncode or len(m) != 1 or m[0][0] != "16" or m[0][2:] != ("0", "0"): print(t[-3000:]); sys.exit("%s: no sale un programa de 16 puntos sin memoria auxiliar: %s" % (n, m))
        if re.search(r"load_subgroup_id.*\n", t) and "push constant" in t: sys.exit("%s: usa constantes" % n)
        b = next(x for x in (open(y, "rb").read() for y in glob.glob(d + "/*.bin")) if len(x) == 16 * int(m[0][1]))
        w = [int.from_bytes(b[i:i + 4], "little") for i in range(0, len(b), 4)]
        sal.append("static const uint32_t PROG_%s[%d] = {   /* eu/%s.comp: %s instrucciones */" % (n.upper(), len(w), n, m[0][1]))
        sal += ["    " + " ".join("0x%08xu," % x for x in w[i:i + 8]) for i in range(0, len(w), 8)] + ["};"]; print("%s: %s instrucciones" % (n, m[0][1]))
open(os.path.join(R, "src/arch/x86_64/pc_intel_programas.h"), "w").write("\n".join(sal + ["#endif", ""]))
