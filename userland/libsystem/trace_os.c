/*
 * mOS libSystem — libsystem_trace: consultas de habilitação do os_log, o modo do os_trace, o nome dos tipos,
 * os_log_with_args (o caminho que o CoreFoundation usa para um va_list) e o breadcrumb de atividade.
 * O envio é o de oslog.c (_os_log_impl, logd); aqui só se monta o buffer de argumentos.
 */
#include "sys.h"
#include <stdarg.h>

int os_log_type_enabled(void *log, unsigned char type);
void _os_log_impl(void *dso, void *log, unsigned char type, const char *fmt, void *buf, unsigned size);
int vsnprintf(char *b, size_t n, const char *fmt, va_list ap);
void *malloc(size_t n);
void free(void *p);
size_t strlcpy(char *d, const char *s, size_t n);
extern char _os_log_default[];

/* OS_LOG_TYPE_*: 0 padrão, 1 info, 2 debug, 0x10 erro, 0x11 falha */
int os_log_is_enabled(void *log) { return os_log_type_enabled(log, 0); }
int os_log_is_debug_enabled(void *log) { return os_log_type_enabled(log, 2); }
int os_trace_info_enabled(void) { return os_log_type_enabled(_os_log_default, 1); }
const char *os_log_type_get_name(unsigned char type) {
    switch (type) {
    case 0: return "Default";
    case 1: return "Info";
    case 2: return "Debug";
    case 0x10: return "Error";
    case 0x11: return "Fault";
    default: return "Unknown";
    }
}

/* modo do os_trace (OS_TRACE_MODE_INFO 0x1, DEBUG 0x2, STREAM_LIVE 0x400, DISABLE 0x100...): guardado no processo;
 * o filtro efetivo do mOS continua o de OS_ACTIVITY_MODE (oslog.c) */
static u32 modo_trace;
u32 os_trace_get_mode(void) { return modo_trace; }
void os_trace_set_mode(u32 modo) { modo_trace = modo; }

/* tira as anotações %{public}, %{private}, %{bool}... para o vsnprintf (o mOS não esconde dados privados) */
static void sem_anotacoes(const char *f, char *o, size_t cap) {
    size_t n = 0;
    for (; *f && n + 1 < cap; f++) {
        o[n++] = *f;
        if (*f == '%' && f[1] == '{') { f++; while (*f && *f != '}') f++; if (!*f) break; }
        else if (*f == '%' && f[1] == '%') { if (n + 1 < cap) o[n++] = '%'; f++; }
    }
    o[n] = 0;
}
/* formata no processo e manda como um único argumento string (descritor 0x22: string, pública) */
void os_log_with_args(void *log, unsigned char type, const char *fmt, va_list args, void *ret_addr) {
    if (!fmt || !os_log_type_enabled(log, type)) return;
    char f2[1024];
    sem_anotacoes(fmt, f2, sizeof f2);
    char *texto = malloc(8192);
    if (!texto) return;
    va_list ap; va_copy(ap, args);
    int n = vsnprintf(texto, 8192, f2, ap);
    va_end(ap);
    if (n >= 0) {
        unsigned char buf[12] = {2, 1, 0x22, 8};
        const char *p = texto;
        __builtin_memcpy(buf + 4, &p, 8);
        _os_log_impl(ret_addr, log, type, "%s", buf, sizeof buf);
    }
    free(texto);
}

/* breadcrumb da atividade corrente: o último nome fica no processo (o mOS não anexa breadcrumbs a relatórios) */
static char breadcrumb[128];
void _os_activity_set_breadcrumb(const char *name) { strlcpy(breadcrumb, name ? name : "", sizeof breadcrumb); }
const char *cx_os_activity_breadcrumb(void) { return breadcrumb; }
