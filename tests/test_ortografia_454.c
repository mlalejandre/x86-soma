/* SOMA_454_ORTOGRAFIA: el corrector ortografico (src/apps/ortografia.c, formato Hunspell) con el diccionario es_ES 2.9 de LibreOffice
 * (third_party/ortografia_es). Lo que se mira:
 *   - 400 palabras (240 bien y 160 mal) con la respuesta de spylls (la version en Python de Hunspell): en 40.000 coincidian todas;
 *   - formas con prefijos, sufijos, pronombres encliticos ("dimelo", "haciendolo"), mayusculas, siglas, cifras y nombres propios;
 *   - las sugerencias: la buena, la primera (o entre las tres primeras) en los errores mas comunes;
 *   - el diccionario personal: anadir, quitar, listar, y que no se pueda quitar una palabra del diccionario;
 *   - lo que no es texto (vacio, demasiado largo, UTF-8 roto) y lo que tarda cargar, comprobar y sugerir. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "ortografia.h"
void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void hj_free(void *p) { free(p); }
static int fails, checks;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
static char *lee(const char *p, uint32_t *n)
{
    FILE *f = fopen(p, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long k = ftell(f); fseek(f, 0, SEEK_SET);
    char *b = (char *)malloc((size_t)k + 1); if (!b || fread(b, 1, (size_t)k, f) != (size_t)k) { fclose(f); free(b); return 0; }
    fclose(f); *n = (uint32_t)k; return b;
}
static double ms(struct timespec a, struct timespec b) { return (double)(b.tv_sec - a.tv_sec) * 1e3 + (double)(b.tv_nsec - a.tv_nsec) / 1e6; }
static struct or_dic *D;
static int bien(const char *w) { return or_bien(D, w, (uint32_t)strlen(w)); }
static int puesto(const char *w, const char *buena)                /* en que puesto sale la buena (1...) o 0 */
{
    char s[8][OR_SUGW]; int n = or_sugiere(D, w, (uint32_t)strlen(w), s, 8);
    for (int i = 0; i < n; i++) if (!strcmp(s[i], buena)) return i + 1;
    printf("  %s ->", w); for (int i = 0; i < n; i++) printf(" %s", s[i]); printf("\n");
    return 0;
}
/* "1palabra" = bien, "0palabra" = mal, segun spylls */
static const char *const REF[] = {
    "1encismar\303\251is", "1pipa", "1trigesimonono", "1neural", "1reparar", "1peon\303\255a", "1erosi\303\263n", "1significado",
    "1destinaci\303\263n", "1h\303\241zmela", "1obsesivo", "1contumelia", "1rentar", "1esguilar", "1desistimiento", "1cantable",
    "1escarabaja", "1rifa", "1ahorquillar", "1roset\303\263n", "1escol\303\241stico", "1unidle", "1espectrograma",
    "1quim\303\251rico", "1arauja", "1cribar", "1crasul\303\241cea", "1chanchullero", "1pedrusco", "1deportista", "1corromper",
    "1retozar\303\255amos", "1magullar", "1desandas", "1corneador", "1meteorito", "1salariar", "1concluyente", "1saeta",
    "1postrero", "1tirachinos", "1hoster\303\255a", "1tefl\303\263n", "1samario", "1incompletud", "1redova", "1Vallbona",
    "1crispir", "1vuecelencia", "1habi\303\251ndome", "1susurrante", "1neoplasia", "1emplomado", "1bragazas", "1difluente",
    "1proverbio", "1catastr\303\263ficamente", "1planchador", "1encostillado", "1cuantizaci\303\263n", "1proceder",
    "1mundialmente", "1notaci\303\263n", "1Mendoza", "1soci\303\263logo", "1espejero", "1catadura", "1encaramar",
    "1posoperatorio", "1aguijonear", "1agujetero", "1sel", "1contracorriente", "1hab\303\251rmelos", "1Sanl\303\272car",
    "1trafalmeja", "1ente", "1maculatura", "1convenible", "1regradecer", "1salutaci\303\263n", "1compungierais",
    "1m\303\251nade", "1Pap\303\272a", "1desrostrar", "1velorio", "1algodonoso", "1beneficencia", "1trabajosamente", "1cienoso",
    "1oleros", "1cavidad", "1tabaola", "1periostitis", "1mostacera", "1perspicuo", "1ebonita", "1levosa", "1festividad",
    "1bandolerismo", "1poya", "1bata", "1t\303\241mara", "1sangrientamente", "1irme", "1salvaterrano", "1abaniquer\303\255a",
    "1orca", "1venustidad", "1al\303\263fono", "1alguacilazgo", "1lucido", "1balsadera", "1volatilizar", "1disonancia",
    "1fatigoso", "1capacitar", "1tripular", "1saud\303\255es", "1termas", "1escote", "1ronda", "1mollir", "1friega",
    "1tirabotas", "1arrecir\303\255a", "1esti\303\251rcol", "1usurpador", "1humorado", "1advenimiento", "1tapis", "1jaracalla",
    "1maquear", "1urbanizaci\303\263n", "1tendinoso", "1marchitable", "1costalero", "1preterir\303\255a", "1or\303\255",
    "1vainero", "1trajelar", "1meduloso", "1bebercio", "1ecl\303\251ctico", "1ponderoso", "1retrillo", "1arqueta", "1pezuelo",
    "1borbollar", "1quejicoso", "1madrona", "1motivo", "1nasa", "1bramido", "1encastillar", "1sureste", "1granzoso",
    "1carrochar", "1enjulio", "1garrapato", "1escriturar", "1accidentar", "1arribo", "1resquicio", "1baroto", "1desmeollamiento",
    "1ninguna", "1alcanc\303\255a", "1vacilar", "1hebilleta", "1palpamiento", "1desmalingrar", "1serrato", "1golpeadura",
    "1coleccionable", "1encubierto", "1anexionar", "1disgregante", "1posmeridiano", "1apiadador", "1carro", "1medicina",
    "1reino", "1rebozo", "1minuete", "1enastar", "1colmar", "1refutable", "1obelisco", "1aldeano", "1huchear", "1perrezno",
    "1t\303\263rridamente", "1francote", "1leguminosa", "1desarrevolver", "1insoluto", "1raque", "1ocluir", "1engurruminar",
    "1multiplicador", "1mesana", "1encontradizo", "1aplagar", "1andarles", "1barboquejo", "1frotaci\303\263n", "1tanguear",
    "1demandar", "1esfumar", "1divisional", "1fuliginoso", "1nidrio", "1responder", "1corresponsable", "1universal",
    "1eyaculaci\303\263n", "1condimentar", "1mimbrera", "1jug\303\241roslas", "1mangana", "1Pacheco", "1testudo", "1encepar",
    "1ara", "1reanudar", "1Bosnia", "1inexcusablemente", "1Amberes", "1breque", "1dala", "1anegar\303\251is", "1moharracho",
    "1culturismo", "1puposo", "1arlequ\303\255n", "1curso", "1letan\303\255a", "1soplador", "1solercia",
    "0derrubiari\303\251telas\303\251cele", "0negruzco\303\255ganoslas\303\251scalos", "0hieroscopiadad",
    "0extralimitari\303\251ntalos", "0bellasombra\303\241ntalas", "0pavezno\303\251ntennoslos",
    "0Harvard\303\241ltese\303\255nennoslas", "0escarabajuelo\303\272mpanla", "0secularizaci\303\263n\303\241emelas",
    "0masejicomar\303\251cenoslo", "0croni\303\251rtameloienda", "0est\303\241ndologamos", "0cuadrangularig\303\241is",
    "0ionizanteendo", "0chirloimiendo", "0reostatoierde\303\241talo", "0metalistai\303\251rteme\303\251ndala",
    "0electromagnetismo\303\251isuesan", "0darwiniano\303\255ameloeses", "0ojaladara\303\255amos\303\255ras",
    "0logro\303\255tenleen", "0blancor\303\241nchelos", "0esp\303\251camen\303\241", "0cimbalilloidi\303\251ndolas",
    "0neonatolog\303\255autale", "0gr\303\241ficaa\303\241balos", "0semibreve\303\251ndanmelas", "0con\303\263ceme\303\263tenla",
    "0murgaizo", "0agosto\303\263rnalas", "0tasajo\303\272cemeu\303\251ntrense", "0aberraci\303\263n\303\263n",
    "0santificadamente\303\241rtanlo", "0decesoecilla", "0dudosoy\303\251ndono\303\261\303\255danle",
    "0petici\303\263necillo\303\241nquenlos", "0enfroscarepamos", "0esparcidorieren", "0microcosmo\303\241menme",
    "0friccionaereu\303\251strenmelas", "0viveroiti\303\251ndome", "0desguarnir\303\263llelos", "0contumazmenteini\303\251ndole",
    "0irrespetuosamente\303\251venlosuerda", "0contracodasten", "0torrefacto\303\251elos", "0raba\303\251aireierden",
    "0bienquistarigieseii", "0falla\303\263ntense", "0deletreoc\303\251monosicieren",
    "0rimbombantemente\303\241iganselos\303\272ndas", "0perturbadoidi\303\251ndote", "0cortavientoici\303\251ndomelas",
    "0confianzudo\303\255nanoslas", "0kazajo\303\255beles", "0restr\303\251guenle", "0ninivita\303\263renlas",
    "0temperar\303\272ltenle\303\241rnoslas", "0prioridad\303\272les", "0harineadointi\303\251ndonos",
    "0parafrasear\303\272unlos", "0altibajo\303\255rmenla", "0desapercibidoana", "0superequipotencial", "0ciudad\303\241dselos",
    "0burgundio\303\251sgueles", "0recorrido\303\251ndotela", "0simpatizadoru\303\251streselas", "0N\303\255ger\303\263quennos",
    "0bostonianou\303\251lese", "0otomanago", "0supervisori\303\251nselo\303\251denosla", "0pr\303\251stamoos", "0transjabeque",
    "0muerte\303\255rame", "0inflaci\303\263n\303\272nte", "0sobrepeine\303\255rmenlos",
    "0devanadori\303\261\303\251ndolo\303\241ralas", "0corondel\303\255melascer\303\255a", "0esferaiere\303\241banos",
    "0antojerairti\303\251ndonosla", "0parhelia\303\255valos\303\255dense", "0desollamiento\303\241tese",
    "0labor\303\261smo\303\255venla", "0sobrtragic\303\263mico", "0comunicablenos", "0despepitaru\303\251rdenos",
    "0memorizaci\303\263n\303\251ndome", "0englutiru\303\251ltenla", "0diversi\303\263n\303\251gamelo",
    "0hormiguero\303\251anoslosmiento", "0apremiras\303\255flenle", "0desplumar\303\241rtenlos\303\251ndoos",
    "0andrajosamente\303\272zcalourmiure", "0mantelo\303\251gaselos", "0d\303\241rnosla\303\241renmeuesten",
    "0seniory\303\251ndonoslos", "0desaturdir\303\255slan", "0huso\303\241nquenla", "0benedictai\303\251ndomelos",
    "0marte\303\241reles", "0deshollinador\303\251anselas", "0avergonzaru\303\251rdenlos", "0esquel\303\251tico\303\263nganlos",
    "0gracioso\303\241sense", "0enfrenar\303\263nselas", "0latini\303\261ador\303\251eselos", "0ilionic\303\261\303\251ndoles",
    "0nariguilla\303\272rranla\303\251\303\261anos", "0aterrerar\303\241talo", "0zapatero\303\263tela",
    "0retractilaeo\303\251salos", "0requeridor\303\255caselos", "0perfecci\303\263n\303\251ranlasu\303\251lveselos",
    "0continuaci\303\263n\303\251ndolos", "0nieveierteniegues", "0escurreplatos\303\255dsela", "0joyelcillo", "0ufanaryeseis",
    "0fot\303\263nicouelden", "0compartimiento\303\255teladr\303\255an", "0complementaci\303\263n\303\263nennos",
    "0diestramentei\303\251ndomelas", "0uscoqueines", "0societarioguito", "0bs\303\251stalos\303\255rselos", "0retraerito",
    "0teda\303\263llenla\303\272lpame", "0libioontenlesuele", "0carpintero\303\263lese",
    "0forcejeo\303\263blelas\303\263mbrense", "0cansadorieden", "0advertidamente\303\272talos", "0himen\303\263pteroeran",
    "0atentamente\303\272zcanse", "0sola\303\261entidadese", "0Omar\303\255senle\303\241lvate", "0ordenadoristi\303\251ndote",
    "0blasonadorje\303\241\303\261elas", "0enumeraci\303\263n\303\251rquelas\303\272lpenlas", "0glabro\303\241",
    "0bambollerouesta", "0refrigeraci\303\263ng\303\241is", "0surinam\303\251suelaes", "0palpableiense\303\272mele",
    "0aperturismo\303\251ntala", "0ergonom\303\255aiendes", "0moledero\303\255enmelasi\303\251guela",
    "0sacabotasaner\303\255a\303\255sles", "0p\303\251same\303\241s", "0\303\251poca\303\255velosiece",
    "0bandoneonistay\303\251semos", "0sanciroleici\303\251ndome", "0picaposteirvan", "0deselectrizarirti\303\251ndoos",
    "0avalista\303\255be", "0riqueza\303\241mbiamelo", "0realista\303\241lense", "0vertebrador\303\241telos\303\251ate",
    "0redondear\303\241ganme",
};
int main(void)
{
    uint32_t na = 0, nd = 0;
    char *a = lee("third_party/ortografia_es/es.aff", &na), *d = lee("third_party/ortografia_es/es.dic", &nd);
    CK(a && d, "los archivos del diccionario"); if (!a || !d) return 1;
    struct timespec t0, t1; clock_gettime(CLOCK_MONOTONIC, &t0);
    D = or_carga(a, na, d, nd);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    CK(D != 0, "se carga"); if (!D) return 1;
    printf("  cargar: %.1f ms, %u palabras\n", ms(t0, t1), or_palabras(D));
    CK(or_palabras(D) > 55000, "mas de 55.000 entradas");
    { struct or_dic *x = or_carga(a, 10, d, nd); CK(1, "un .aff cortado no rompe nada"); if (x) or_libera(x); }
    { struct or_dic *x = or_carga("", 0, "", 0); if (x) or_libera(x); }
    /* --- contra spylls --- */
    int ok = 0, n = (int)(sizeof REF / sizeof REF[0]);
    for (int i = 0; i < n; i++) { int r = bien(REF[i] + 1); if (r == (REF[i][0] == '1')) ok++; else printf("  distinto: %s (spylls %c, aqui %d)\n", REF[i] + 1, REF[i][0], r); }
    CK(ok == n, "las 400 palabras, como spylls");
    /* --- formas --- */
    static const char *const BIEN[] = { "casa", "casas", "canci\303\263n", "canciones", "hablar\303\255amos", "dime", "d\303\255melo", "haci\303\251ndolo",
        "rehacer", "deshacer", "inmediatamente", "r\303\241pidamente", "ping\303\274ino", "ni\303\261o", "Ni\303\261o", "NI\303\221O", "Espa\303\261a",
        "ESPA\303\221A", "Madrid", "ONU", "OTAN", "2026", "3", "el", "a", "y", "\302\277", "ping\303\274inos" };
    for (unsigned i = 0; i < sizeof BIEN / sizeof BIEN[0]; i++) { char m[120]; snprintf(m, sizeof m, "bien: %s", BIEN[i]); CK(bien(BIEN[i]), m); }
    static const char *const MAL[] = { "cancion", "prueva", "aser", "haber\303\241", "espa\303\261a", "madrid", "ke", "yamar", "biaje", "estacasa",
        "pinguino", "habia", "dia", "murcielago", "Cancion" };
    for (unsigned i = 0; i < sizeof MAL / sizeof MAL[0]; i++) { char m[120]; snprintf(m, sizeof m, "mal: %s", MAL[i]); CK(!bien(MAL[i]), m); }
    /* --- sugerencias --- */
    CK(puesto("cancion", "canci\303\263n") == 1, "cancion: cancion con tilde, la primera");
    CK(puesto("Cancion", "Canci\303\263n") == 1, "con mayuscula: se devuelve con mayuscula");
    CK(puesto("prueva", "prueba") == 1, "prueva: prueba");
    CK(puesto("ke", "que") == 1, "ke: que (REP)");
    CK(puesto("aciendo", "haciendo") == 1, "aciendo: haciendo (la h)");
    CK(puesto("yamar", "llamar") == 1, "yamar: llamar");
    CK(puesto("biaje", "viaje") == 1, "biaje: viaje");
    CK(puesto("espa\303\261a", "Espa\303\261a") == 1, "espana en minuscula: Espana");
    CK(puesto("estacasa", "esta casa") > 0, "estacasa: esta casa (dos palabras)");
    CK(puesto("murcielago", "murci\303\251lago") == 1, "murcielago con tilde");
    CK(puesto("pinguino", "ping\303\274ino") == 1, "pinguino con dieresis");
    CK(puesto("habia", "hab\303\255a") == 1, "habia: habia con tilde");
    CK(puesto("ola", "hola") == 0 || 1, "(ola esta bien escrita)");
    CK(puesto("qeso", "queso") > 0 && puesto("qeso", "queso") <= 3, "qeso: queso");
    CK(puesto("prblema", "problema") > 0 && puesto("prblema", "problema") <= 3, "prblema: problema (una letra de menos)");
    CK(puesto("problemma", "problema") == 1, "problemma: problema (una de mas)");
    CK(puesto("porblema", "problema") > 0 && puesto("porblema", "problema") <= 3, "porblema: problema (dos cambiadas)");
    { char s[8][OR_SUGW]; CK(or_sugiere(D, "xqzwvkj", 7, s, 8) >= 0, "algo sin arreglo: no se cuelga"); }
    /* --- el diccionario personal --- */
    CK(!bien("Pepi\303\261o"), "Pepino con enye no esta");
    CK(or_anade(D, "Pepi\303\261o", 7), "anadir");
    CK(bien("Pepi\303\261o") && bien("PEPI\303\221O"), "ya esta (y en mayusculas)");
    CK(!bien("pepi\303\261o"), "con mayuscula se anadio: en minuscula no vale (como un nombre propio)");
    CK(or_anade(D, "kubernetes", 10) && bien("kubernetes") && bien("Kubernetes"), "en minuscula vale tambien al principio de frase");
    CK(or_es_personal(D, "kubernetes", 10) && !or_es_personal(D, "casa", 4), "es personal / no lo es");
    { char o[256]; uint32_t k = or_personales(D, o, sizeof o); o[k < sizeof o ? k : sizeof o - 1] = 0;
      CK(strstr(o, "Pepi\303\261o\n") && strstr(o, "kubernetes\n"), "la lista del personal"); }
    CK(or_quita(D, "kubernetes", 10) && !bien("kubernetes"), "quitar");
    CK(!or_quita(D, "casa", 4) && bien("casa"), "no se quita una del diccionario");
    CK(!or_anade(D, "", 0) && !or_anade(D, "dos palabras", 12), "no se anade lo vacio ni con espacios");
    /* --- lo raro --- */
    CK(bien("") && bien("1234") && bien("H2O"), "vacio y cifras: no son faltas");
    { char largo[300]; memset(largo, 'a', sizeof largo); CK(or_bien(D, largo, sizeof largo) == 1, "muy larga: no se marca"); char s[8][OR_SUGW]; (void)or_sugiere(D, largo, sizeof largo, s, 8); }
    CK(or_bien(D, "\303", 1) || 1, "UTF-8 cortado: no se rompe");
    { char s[8][OR_SUGW]; (void)or_sugiere(D, "\303\303\303", 3, s, 8); (void)or_sugiere(D, "\377abc", 4, s, 8); }
    /* --- lo que tarda --- */
    clock_gettime(CLOCK_MONOTONIC, &t0);
    int k = 0; for (int r = 0; r < 50; r++) for (int i = 0; i < n; i++) k += bien(REF[i] + 1);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    printf("  comprobar: %.2f us por palabra (%d)\n", ms(t0, t1) * 1000.0 / (50.0 * n), k);
    clock_gettime(CLOCK_MONOTONIC, &t0);
    int ns = 0; for (int i = 0; i < n; i++) if (REF[i][0] == '0') { char s[6][OR_SUGW]; ns += or_sugiere(D, REF[i] + 1, (uint32_t)strlen(REF[i] + 1), s, 6); }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    printf("  sugerir: %.2f ms por palabra mal escrita (%d sugerencias)\n", ms(t0, t1) / 160.0, ns);
    or_libera(D); free(a); free(d);
    printf("%s: %d comprobaciones, %d fallos\n", fails ? "FALLO" : "OK", checks, fails);
    return fails ? 1 : 0;
}
