/*
 * mOS libSystem — CoreFoundation: as funções públicas do CFString.h e do CFSocket.h que faltavam.
 *
 *  - CFStringCreateStringWithValidatedFormat(AndArguments): o formato só é usado se os especificadores dele forem os
 *    mesmos, na mesma ordem e com o mesmo tipo de argumento, que os do formato de referência (validFormatSpecifiers);
 *    senão, NULL e um CFError NSCocoaErrorDomain 2048 (NSFormattingError), como no macOS. É a proteção contra um
 *    formato vindo de tradução ou de fora que pediria argumentos que o chamador não passou.
 *  - CFStringGetPascalStringPtr devolve NULL: o CFString do mOS não guarda o texto como string Pascal, e o header diz
 *    que a função pode devolver NULL sempre que não houver esse armazenamento (o chamador usa CFStringGetPascalString).
 *    CFStringAppendPascalString acrescenta o texto decodificado.
 *  - O registro de nomes do CFSocket (CFSocketRegisterValue, CFSocketCopyRegisteredValue...) conversa com um servidor
 *    de nomes na porta CFSocketGetDefaultNameRegistryPortNumber (2454 por padrão). O mOS não tem esse servidor, e o
 *    macOS também não traz um rodando: as chamadas devolvem kCFSocketError e NULL, que é o que o chamador recebe no
 *    macOS quando ninguém atende. A porta padrão é guardada e devolvida de verdade.
 */
#include "foundation.h"
#include "libc.h"

id objc_retain(id o);
void objc_release(id o);
id CFStringCreateWithBytes(void *alloc, const u8 *b, long n, u32 enc, u8 ext);
id CFStringCreateWithFormatAndArguments(void *alloc, void *opts, id fmt, va_list ap);
id CFErrorCreate(void *alloc, id domain, long code, id info);

/* ---------------------------------------------------------------- formato validado */
/* o tipo de argumento de cada especificador: 'i' inteiro (com o tamanho), 'd' ponto flutuante, 's' C string,
 * 'S' unichar*, '@' objeto, 'p' ponteiro, 'c' caractere, 'n' ponteiro para contagem. Posições explícitas (%2$@)
 * são aceitas e comparadas pela posição. */
#define MAXSPEC 64
typedef struct { int n; char kind[MAXSPEC]; char size[MAXSPEC]; } specs_t;
static int parse_specs(const char *f, specs_t *o) {
    int next = 0, max = 0;
    memset(o, 0, sizeof *o);
    for (; *f; f++) {
        if (*f != '%') continue;
        f++;
        if (*f == '%') continue;
        if (!*f) return -1;
        int pos = -1;
        {   /* posição explícita n$ */
            const char *p = f;
            int v = 0;
            while (*p >= '0' && *p <= '9') v = v * 10 + (*p++ - '0');
            if (*p == '$' && v > 0) { pos = v - 1; f = p + 1; }
        }
        while (*f && strchr("-+ #0'", *f)) f++;
        if (*f == '*') { if (pos < 0) { if (next >= MAXSPEC) return -1; o->kind[next] = 'i'; o->size[next] = 0; next++; } f++; }
        else while (*f >= '0' && *f <= '9') f++;
        if (*f == '.') {
            f++;
            if (*f == '*') { if (pos < 0) { if (next >= MAXSPEC) return -1; o->kind[next] = 'i'; o->size[next] = 0; next++; } f++; }
            else while (*f >= '0' && *f <= '9') f++;
        }
        char sz = 0;
        for (;;) {
            if (*f == 'h') { sz = sz == 'h' ? 'H' : 'h'; f++; }
            else if (*f == 'l') { sz = sz == 'l' ? 'L' : 'l'; f++; }
            else if (*f == 'q' || *f == 'j' || *f == 't' || *f == 'z' || *f == 'L') { sz = 'L'; f++; }
            else break;
        }
        char k;
        switch (*f) {
        case 'd': case 'i': case 'o': case 'u': case 'x': case 'X': case 'D': case 'U': case 'O': k = 'i'; break;
        case 'e': case 'E': case 'f': case 'F': case 'g': case 'G': case 'a': case 'A': k = 'd'; sz = 0; break;
        case 'c': case 'C': k = 'c'; break;
        case 's': k = 's'; break;
        case 'S': k = 'S'; break;
        case '@': k = '@'; break;
        case 'p': k = 'p'; break;
        case 'n': k = 'n'; break;
        default: return -1;                                      /* especificador desconhecido: inválido */
        }
        int at = pos >= 0 ? pos : next++;
        if (at >= MAXSPEC) return -1;
        if (o->kind[at] && (o->kind[at] != k || o->size[at] != sz)) return -1;   /* a mesma posição com dois tipos */
        o->kind[at] = k;
        o->size[at] = sz;
        if (at + 1 > max) max = at + 1;
    }
    o->n = max > next ? max : next;
    return 0;
}
static int same_specs(id fmt, id valid) {
    const char *a = fmt ? MSG0(const char *, fmt, "UTF8String") : 0, *b = valid ? MSG0(const char *, valid, "UTF8String") : 0;
    specs_t sa, sb;
    if (!a || !b || parse_specs(a, &sa) || parse_specs(b, &sb) || sa.n != sb.n) return 0;
    for (int i = 0; i < sa.n; i++) if (sa.kind[i] != sb.kind[i] || sa.size[i] != sb.size[i]) return 0;
    return 1;
}
id CFStringCreateStringWithValidatedFormatAndArguments(void *alloc, void *opts, id valid, id fmt, va_list ap, id *err) {
    if (err) *err = 0;
    if (!same_specs(fmt, valid)) {
        if (err) *err = CFErrorCreate(alloc, cx_str("NSCocoaErrorDomain"), 2048 /* NSFormattingError */, 0);
        return 0;
    }
    return CFStringCreateWithFormatAndArguments(alloc, opts, fmt, ap);
}
id CFStringCreateStringWithValidatedFormat(void *alloc, void *opts, id valid, id fmt, id *err, ...) {
    va_list ap;
    va_start(ap, err);
    id r = CFStringCreateStringWithValidatedFormatAndArguments(alloc, opts, valid, fmt, ap, err);
    va_end(ap);
    return r;
}

/* ---------------------------------------------------------------- string Pascal */
const u8 *CFStringGetPascalStringPtr(id s, u32 enc) { (void)s; (void)enc; return 0; }
void CFStringAppendPascalString(id m, const u8 *p, u32 enc) {
    if (!m || !p || !p[0]) return;
    id s = CFStringCreateWithBytes(0, p + 1, p[0], enc, 0);
    if (s) { MSG(void, m, "appendString:", s); objc_release(s); }
}

/* ---------------------------------------------------------------- registro de nomes do CFSocket */
enum { kCFSocketSuccess = 0, kCFSocketError = -1, kCFSocketTimeout = -2 };
static u16 g_name_port = 2454;                                  /* __CFSocketDefaultNameRegistryPortNumber */
u16 CFSocketGetDefaultNameRegistryPortNumber(void) { return g_name_port; }
void CFSocketSetDefaultNameRegistryPortNumber(u16 port) { g_name_port = port; }
long CFSocketRegisterValue(const void *sig, double timeout, id name, id value) {
    (void)sig; (void)timeout; (void)name; (void)value;
    return kCFSocketError;                                     /* sem servidor de nomes para atender */
}
long CFSocketCopyRegisteredValue(const void *sig, double timeout, id name, id *value, id *server) {
    (void)sig; (void)timeout; (void)name;
    if (value) *value = 0;
    if (server) *server = 0;
    return kCFSocketError;
}
long CFSocketRegisterSocketSignature(const void *sig, double timeout, id name, const void *signature) {
    (void)sig; (void)timeout; (void)name; (void)signature;
    return kCFSocketError;
}
typedef struct { i32 family, type, protocol; id address; } cfsock_sig_t;
long CFSocketCopyRegisteredSocketSignature(const void *sig, double timeout, id name, cfsock_sig_t *signature, id *server) {
    (void)sig; (void)timeout; (void)name;
    if (signature) memset(signature, 0, sizeof *signature);
    if (server) *server = 0;
    return kCFSocketError;
}
long CFSocketUnregister(const void *sig, double timeout, id name) { (void)sig; (void)timeout; (void)name; return kCFSocketError; }
