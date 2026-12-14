/* mOS — ioreg(1): mostra o registro do IOKit do processo (userland/libsystem/iokit_registro.c), no formato do macOS.
 *   ioreg [-l] [-r] [-d profundidade] [-c classe] [-n nome] [-k chave] [-a]
 * O uso comum dos apps é "ioreg -rd1 -c IOPlatformExpertDevice" para ler IOPlatformUUID/IOPlatformSerialNumber
 * (VS Code, Electron, Chromium): a saída tem a linha "+-o nome  <class ...>" e o bloco de propriedades com
 * "\"chave\" = valor", que eles leem por expressão regular.
 * -r: as entradas que casam com -c/-n viram raízes; sem -r, a árvore toda a partir da raiz.
 * -l (ou -r com -c/-n): mostra as propriedades. -d: profundidade máxima. -k: só as propriedades com esse nome.
 * -a (XML) e -p (outro plano) não existem aqui: aviso em stderr e código 1. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef const void *CFTypeRef;
typedef long CFIndex;
typedef unsigned long CFTypeID;
typedef unsigned int io_object_t;
typedef unsigned long long u64;
int IOServiceGetMatchingServices(unsigned port, CFTypeRef matching, io_object_t *it);
CFTypeRef IOServiceMatching(const char *cls);
io_object_t IOIteratorNext(io_object_t it);
int IOObjectRelease(io_object_t o);
int IOObjectGetClass(io_object_t o, char *name);
int IORegistryEntryGetName(io_object_t e, char *name);
int IORegistryEntryGetRegistryEntryID(io_object_t e, u64 *id);
int IORegistryEntryCreateCFProperties(io_object_t e, CFTypeRef *props, CFTypeRef alloc, unsigned opts);
io_object_t IORegistryGetRootEntry(unsigned port);
int IORegistryEntryGetChildIterator(io_object_t e, const char *plane, io_object_t *it);
CFTypeID CFGetTypeID(CFTypeRef o);
CFTypeID CFStringGetTypeID(void);
CFTypeID CFNumberGetTypeID(void);
CFTypeID CFBooleanGetTypeID(void);
CFTypeID CFDataGetTypeID(void);
CFTypeID CFDictionaryGetTypeID(void);
CFTypeID CFArrayGetTypeID(void);
unsigned char CFStringGetCString(CFTypeRef s, char *buf, CFIndex n, unsigned enc);
unsigned char CFNumberGetValue(CFTypeRef n, long type, void *out);
unsigned char CFBooleanGetValue(CFTypeRef b);
CFIndex CFDataGetLength(CFTypeRef d);
const unsigned char *CFDataGetBytePtr(CFTypeRef d);
CFIndex CFDictionaryGetCount(CFTypeRef d);
void CFDictionaryGetKeysAndValues(CFTypeRef d, const void **keys, const void **values);
CFIndex CFArrayGetCount(CFTypeRef a);
CFTypeRef CFArrayGetValueAtIndex(CFTypeRef a, CFIndex i);
void CFRelease(CFTypeRef o);
#define UTF8 0x08000100u
enum { kCFNumberSInt64Type = 4 };

static int o_props, o_root, o_depth = -1;
static const char *o_class, *o_name, *o_key;

static void valor(CFTypeRef v, int nivel);

static void str_de(CFTypeRef s, char *buf, size_t cap) { buf[0] = 0; if (s) CFStringGetCString(s, buf, (CFIndex)cap, UTF8); }

static void dicionario_inline(CFTypeRef d, int nivel) {
    CFIndex n = CFDictionaryGetCount(d);
    const void **k = calloc((size_t)n + 1, sizeof *k), **v = calloc((size_t)n + 1, sizeof *v);
    CFDictionaryGetKeysAndValues(d, k, v);
    putchar('{');
    for (CFIndex i = 0; i < n; i++) {
        char nome[256];
        str_de(k[i], nome, sizeof nome);
        printf("%s\"%s\"=", i ? "," : "", nome);
        valor(v[i], nivel + 1);
    }
    putchar('}');
    free(k); free(v);
}

static void valor(CFTypeRef v, int nivel) {
    CFTypeID t = v ? CFGetTypeID(v) : 0;
    if (!v) { printf("<null>"); return; }
    if (t == CFStringGetTypeID()) { char b[4096]; str_de(v, b, sizeof b); printf("\"%s\"", b); return; }
    if (t == CFNumberGetTypeID()) { long long x = 0; CFNumberGetValue(v, kCFNumberSInt64Type, &x); printf("%lld", x); return; }
    if (t == CFBooleanGetTypeID()) { printf(CFBooleanGetValue(v) ? "Yes" : "No"); return; }
    if (t == CFDataGetTypeID()) {
        const unsigned char *p = CFDataGetBytePtr(v);
        CFIndex n = CFDataGetLength(v);
        /* como o ioreg: dado que é texto terminado em NUL sai entre <"...">, o resto em hexadecimal */
        int texto = n > 0 && p[n - 1] == 0;
        for (CFIndex i = 0; texto && i < n - 1; i++) if (p[i] < 0x20 || p[i] > 0x7e) texto = 0;
        if (texto) { printf("<\"%s\">", (const char *)p); return; }
        putchar('<');
        for (CFIndex i = 0; i < n; i++) printf("%02x", p[i]);
        putchar('>');
        return;
    }
    if (t == CFDictionaryGetTypeID()) { dicionario_inline(v, nivel); return; }
    if (t == CFArrayGetTypeID()) {
        CFIndex n = CFArrayGetCount(v);
        putchar('(');
        for (CFIndex i = 0; i < n; i++) { if (i) putchar(','); valor(CFArrayGetValueAtIndex(v, i), nivel + 1); }
        putchar(')');
        return;
    }
    printf("<?>");
}

static void recuo(int nivel, int filho) {
    for (int i = 0; i < nivel; i++) printf("  ");
    if (filho) printf("| ");
}

static void entrada(io_object_t e, int nivel, int com_props) {
    char nome[256] = "", classe[256] = "";
    u64 id = 0;
    IORegistryEntryGetName(e, nome);
    IOObjectGetClass(e, classe);
    IORegistryEntryGetRegistryEntryID(e, &id);
    recuo(nivel, 0);
    printf("+-o %s  <class %s, id 0x%llx, registered, matched, active, busy 0 (0 ms), retain 6>\n", nome, classe, id);
    if (!com_props) return;
    CFTypeRef props = 0;
    if (IORegistryEntryCreateCFProperties(e, &props, 0, 0) || !props) return;
    CFIndex n = CFDictionaryGetCount(props);
    const void **k = calloc((size_t)n + 1, sizeof *k), **v = calloc((size_t)n + 1, sizeof *v);
    CFDictionaryGetKeysAndValues(props, k, v);
    recuo(nivel, 1); printf("  {\n");
    for (CFIndex i = 0; i < n; i++) {
        char chave[256];
        str_de(k[i], chave, sizeof chave);
        if (o_key && strcmp(o_key, chave)) continue;
        recuo(nivel, 1); printf("    \"%s\" = ", chave);
        valor(v[i], 0);
        putchar('\n');
    }
    recuo(nivel, 1); printf("  }\n");
    recuo(nivel, 1); putchar('\n');
    free(k); free(v);
    CFRelease(props);
}

static void arvore(io_object_t e, int nivel) {
    entrada(e, nivel, o_props);
    if (o_depth >= 0 && nivel + 1 >= o_depth) return;
    io_object_t it = 0;
    if (IORegistryEntryGetChildIterator(e, "IOService", &it) || !it) return;
    for (io_object_t c; (c = IOIteratorNext(it)); IOObjectRelease(c)) arvore(c, nivel + 1);
    IOObjectRelease(it);
}

static int casa(io_object_t e) {
    char b[256] = "";
    if (o_class) { IOObjectGetClass(e, b); if (strcmp(b, o_class)) return 0; }
    if (o_name) { IORegistryEntryGetName(e, b); if (strcmp(b, o_name)) return 0; }
    return 1;
}

static void procura(io_object_t e) {
    if (casa(e)) { arvore(e, 0); return; }
    io_object_t it = 0;
    if (IORegistryEntryGetChildIterator(e, "IOService", &it) || !it) return;
    for (io_object_t c; (c = IOIteratorNext(it)); IOObjectRelease(c)) procura(c);
    IOObjectRelease(it);
}

int main(int argc, char **argv) {
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (a[0] != '-') goto uso;
        for (const char *p = a + 1; *p; p++) {
            switch (*p) {
            case 'l': o_props = 1; break;
            case 'r': o_root = 1; break;
            case 'x': case 'b': case 'i': case 't': case 'f': case 'S': break;   /* formatação: sem efeito aqui */
            case 'd': case 'c': case 'n': case 'k': case 'w': {
                const char *val = p[1] ? p + 1 : (i + 1 < argc ? argv[++i] : 0);
                if (!val) goto uso;
                if (*p == 'd') o_depth = atoi(val);
                else if (*p == 'c') o_class = val;
                else if (*p == 'n') o_name = val;
                else if (*p == 'k') o_key = val;
                (void)p;
                goto prox;
            }
            case 'a': fprintf(stderr, "ioreg: -a (XML) não existe no mOS\n"); return 1;
            case 'p': fprintf(stderr, "ioreg: só o plano IOService existe no mOS\n"); return 1;
            default: goto uso;
            }
        }
    prox:;
    }
    if (o_root && (o_class || o_name)) {
        if (!o_props && (o_class || o_name)) o_props = 1;   /* como no macOS: -r -c mostra as propriedades */
        if (o_class) {
            io_object_t it = 0;
            if (IOServiceGetMatchingServices(0, IOServiceMatching(o_class), &it) || !it) return 0;
            for (io_object_t e; (e = IOIteratorNext(it)); IOObjectRelease(e))
                if (casa(e)) arvore(e, 0);
            IOObjectRelease(it);
        } else {                                            /* só -n: procura na árvore */
            io_object_t raiz = IORegistryGetRootEntry(0);
            if (raiz) { procura(raiz); IOObjectRelease(raiz); }
        }
        return 0;
    }
    io_object_t raiz = IORegistryGetRootEntry(0);
    if (!raiz) return 1;
    arvore(raiz, 0);
    IOObjectRelease(raiz);
    return 0;
uso:
    fprintf(stderr, "usage: ioreg [-lr] [-d depth] [-c class] [-n name] [-k key]\n");
    return 1;
}
