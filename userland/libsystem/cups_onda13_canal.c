/*
 * mOS libSystem — o lado do backend do CUPS (cups/backend.h, cups/sidechannel.h): a URI do dispositivo, o relatório
 * de descoberta, o canal de volta (fd 3) e o canal lateral (fd 4) com o formato do CUPS
 * [comando, status, tamanho de 16 bits big-endian, dados], incluindo SNMP get/walk. Fora de um backend do cupsd
 * esses descritores não existem e as funções devolvem erro de E/S, como no macOS.
 */
#include "cups_onda13.h"

#define FD_VOLTA 3
#define FD_LATERAL 4
#define MAX_DADOS 65535

/* ---------------------------------------------------------------- backend */
const char *cupsBackendDeviceURI(char **argv) {
    const char *u = getenv("DEVICE_URI");
    if (u) return u;
    if (!argv || !argv[0] || !strchr(argv[0], ':')) return 0;
    return argv[0];
}
static void com_aspas(char *b, size_t n, const char *s) {
    size_t k = 0;
    if (n < 3) { if (n) *b = 0; return; }
    b[k++] = '"';
    for (; s && *s && k + 3 < n; s++) {
        if (*s == '\\' || *s == '"') b[k++] = '\\';
        b[k++] = *s;
    }
    b[k++] = '"';
    b[k] = 0;
}
void cupsBackendReport(const char *esquema, const char *uri, const char *marca, const char *info, const char *id,
                       const char *local) {
    if (!esquema || !uri) return;
    char m[1024], i[1024], d[1024], l[1024];
    com_aspas(m, sizeof m, marca ? marca : "unknown");
    com_aspas(i, sizeof i, info ? info : "");
    com_aspas(d, sizeof d, id ? id : "");
    com_aspas(l, sizeof l, local ? local : "");
    printf("%s %s %s %s %s %s\n", esquema, uri, m, i, d, l);
}

/* ---------------------------------------------------------------- espera */
static int espera(int fd, short ev, double timeout) {
    struct pollfd p;
    p.fd = fd; p.events = ev; p.revents = 0;
    int ms = timeout < 0.0 ? -1 : (int)(timeout * 1000.0);
    for (;;) {
        int r = poll(&p, 1, ms);
        if (r < 0 && (errno == EINTR || errno == EAGAIN)) continue;
        if (r <= 0) { if (!r) errno = ETIMEDOUT; return -1; }
        if (p.revents & POLLNVAL) { errno = EBADF; return -1; }
        return 0;
    }
}

/* ---------------------------------------------------------------- canal de volta */
ssize_t cupsBackChannelRead(char *b, size_t n, double timeout) {
    if (!b || !n) return -1;
    if (espera(FD_VOLTA, POLLIN, timeout)) return -1;
    ssize_t r;
    do r = read(FD_VOLTA, b, n); while (r < 0 && (errno == EINTR || errno == EAGAIN));
    return r;
}
ssize_t cupsBackChannelWrite(const char *b, size_t n, double timeout) {
    if (!b) return -1;
    size_t feito = 0;
    while (feito < n) {
        if (espera(FD_VOLTA, POLLOUT, timeout)) return -1;
        ssize_t w = write(FD_VOLTA, b + feito, n - feito);
        if (w < 0) { if (errno == EINTR || errno == EAGAIN) continue; return -1; }
        feito += (size_t)w;
    }
    return (ssize_t)feito;
}

/* ---------------------------------------------------------------- canal lateral */
int cupsSideChannelWrite(cups_sc_command_t cmd, cups_sc_status_t st, const char *d, int n, double timeout) {
    if (cmd < CUPS_SC_CMD_SOFT_RESET || cmd >= CUPS_SC_CMD_MAX || n < 0 || n > MAX_DADOS || (n && !d)) return -1;
    if (espera(FD_LATERAL, POLLOUT, timeout)) return -1;
    unsigned char *b = malloc((size_t)n + 4);
    if (!b) return -1;
    b[0] = (unsigned char)cmd;
    b[1] = (unsigned char)st;
    b[2] = (unsigned char)(n >> 8);
    b[3] = (unsigned char)n;
    if (n) memcpy(b + 4, d, (size_t)n);
    ssize_t w;
    do w = write(FD_LATERAL, b, (size_t)n + 4); while (w < 0 && (errno == EINTR || errno == EAGAIN));
    free(b);
    return w == (ssize_t)n + 4 ? 0 : -1;
}
int cupsSideChannelRead(cups_sc_command_t *cmd, cups_sc_status_t *st, char *d, int *n, double timeout) {
    if (!cmd || !st) return -1;
    *cmd = CUPS_SC_CMD_NONE;
    *st = CUPS_SC_STATUS_NONE;
    if (espera(FD_LATERAL, POLLIN, timeout)) { *st = errno == ETIMEDOUT ? CUPS_SC_STATUS_TIMEOUT : CUPS_SC_STATUS_IO_ERROR; return -1; }
    unsigned char *b = malloc(MAX_DADOS + 4);
    if (!b) { *st = CUPS_SC_STATUS_IO_ERROR; return -1; }
    ssize_t r;
    do r = read(FD_LATERAL, b, MAX_DADOS + 4); while (r < 0 && (errno == EINTR || errno == EAGAIN));
    if (r < 0) { free(b); *st = CUPS_SC_STATUS_IO_ERROR; return -1; }
    int tam = r >= 4 ? (b[2] << 8) | b[3] : 0;
    if (r < 4 || b[0] < CUPS_SC_CMD_SOFT_RESET || b[0] >= CUPS_SC_CMD_MAX || tam != r - 4) {
        free(b);
        *st = CUPS_SC_STATUS_BAD_MESSAGE;
        return -1;
    }
    *cmd = (cups_sc_command_t)b[0];
    if (!n || (tam && !d)) { *st = tam ? CUPS_SC_STATUS_TOO_BIG : (cups_sc_status_t)b[1]; if (n) *n = 0; free(b); return 0; }
    if (tam > *n) { *st = CUPS_SC_STATUS_TOO_BIG; *n = 0; free(b); return 0; }
    *st = (cups_sc_status_t)b[1];
    *n = tam;
    if (tam) memcpy(d, b + 4, (size_t)tam);
    free(b);
    return 0;
}
cups_sc_status_t cupsSideChannelDoRequest(cups_sc_command_t cmd, char *d, int *n, double timeout) {
    if (cupsSideChannelWrite(cmd, CUPS_SC_STATUS_NONE, 0, 0, timeout)) return CUPS_SC_STATUS_TIMEOUT;
    cups_sc_command_t rc;
    cups_sc_status_t st;
    if (cupsSideChannelRead(&rc, &st, d, n, timeout)) return CUPS_SC_STATUS_TIMEOUT;
    if (rc != cmd) return CUPS_SC_STATUS_BAD_MESSAGE;
    return st;
}
/* resposta SNMP: "oid\0valor"; devolve o valor e o OID respondido */
static cups_sc_status_t snmp(cups_sc_command_t cmd, const char *oid, char *b, int *n, double timeout) {
    if (cupsSideChannelWrite(cmd, CUPS_SC_STATUS_NONE, oid, (int)strlen(oid) + 1, timeout)) return CUPS_SC_STATUS_TIMEOUT;
    cups_sc_command_t rc;
    cups_sc_status_t st;
    if (cupsSideChannelRead(&rc, &st, b, n, timeout)) return CUPS_SC_STATUS_TIMEOUT;
    if (rc != cmd) return CUPS_SC_STATUS_BAD_MESSAGE;
    return st;
}
cups_sc_status_t cupsSideChannelSNMPGet(const char *oid, char *d, int *n, double timeout) {
    if (!oid || !*oid || !d || !n || *n < 2) return CUPS_SC_STATUS_BAD_MESSAGE;
    *d = 0;
    int tam = MAX_DADOS;
    char *b = malloc(MAX_DADOS + 1);
    if (!b) return CUPS_SC_STATUS_IO_ERROR;
    cups_sc_status_t st = snmp(CUPS_SC_CMD_SNMP_GET, oid, b, &tam, timeout);
    if (st == CUPS_SC_STATUS_OK) {
        b[tam] = 0;
        int k = (int)strlen(b) + 1;
        int vl = tam - k;
        if (vl < 0) st = CUPS_SC_STATUS_BAD_MESSAGE;
        else if (vl >= *n) st = CUPS_SC_STATUS_TOO_BIG;
        else { memcpy(d, b + k, (size_t)vl); d[vl] = 0; *n = vl; }
    }
    free(b);
    return st;
}
cups_sc_status_t cupsSideChannelSNMPWalk(const char *oid, double timeout, cups_sc_walk_func_t cb, void *ctx) {
    if (!oid || !*oid || !cb) return CUPS_SC_STATUS_BAD_MESSAGE;
    size_t pl = strlen(oid);
    char atual[2048], ultimo[2048];
    snprintf(atual, sizeof atual, "%s", oid);
    ultimo[0] = 0;
    char *b = malloc(MAX_DADOS + 1);
    if (!b) return CUPS_SC_STATUS_IO_ERROR;
    cups_sc_status_t st;
    for (;;) {
        int tam = MAX_DADOS;
        st = snmp(CUPS_SC_CMD_SNMP_GET_NEXT, atual, b, &tam, timeout);
        if (st != CUPS_SC_STATUS_OK) break;
        b[tam] = 0;
        int k = (int)strlen(b) + 1;
        if (k > tam + 1) { st = CUPS_SC_STATUS_BAD_MESSAGE; break; }
        /* acabou a subárvore, ou o agente repetiu o mesmo OID */
        if (strncmp(b, oid, pl) || (b[pl] && b[pl] != '.') || !strcmp(b, ultimo)) break;
        cb(b, b + k, tam - k, ctx);
        snprintf(ultimo, sizeof ultimo, "%s", b);
        snprintf(atual, sizeof atual, "%s", b);
    }
    free(b);
    return st;
}
