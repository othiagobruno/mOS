/*
 * mOS libSystem — credenciais X.509 do libcups (http_credential_t em cups_array_t): adicionar, liberar,
 * comparar, validade por nome, vencimento, confiança (cadeia pela lista de raízes do sistema, troca de
 * certificado guardado, primeiro uso), o texto "CN (issued by O) / data / algoritmo / impressão MD5" do macOS,
 * e a gravação/leitura em PEM (caminho/<nome>.crt, padrão ~/.cups/ssl). O mOS não tem TLS no libcups nem
 * chaveiro para identidades de servidor: os callbacks de certificado ficam guardados e não são chamados, e
 * cupsMakeServerCredentials não gera chave.
 */
#include "cups_onda13.h"

int cx_sectrust_verify(const unsigned char *const *ders, const unsigned *lens, unsigned n, const char *host);

/* ---------------------------------------------------------------- lista */
int httpAddCredential(cups_array_t *c, const void *d, size_t n) {
    if (!c || !d || !n) return -1;
    http_credential_t *x = malloc(sizeof *x);
    if (!x) return -1;
    if (!(x->data = malloc(n))) { free(x); return -1; }
    memcpy(x->data, d, n);
    x->datalen = n;
    return cupsArrayAdd(c, x) ? 0 : -1;
}
void httpFreeCredentials(cups_array_t *c) {
    if (!c) return;
    for (http_credential_t *x = cupsArrayFirst(c); x; x = cupsArrayNext(c)) { free(x->data); free(x); }
    cupsArrayDelete(c);
}
int httpCompareCredentials(cups_array_t *a, cups_array_t *b) {
    if (!a || !b || cupsArrayCount(a) != cupsArrayCount(b)) return 0;
    int n = cupsArrayCount(a);
    for (int i = 0; i < n; i++) {
        http_credential_t *x = cupsArrayIndex(a, i), *y = cupsArrayIndex(b, i);
        if (!x || !y || x->datalen != y->datalen || memcmp(x->data, y->data, x->datalen)) return 0;
    }
    return 1;
}

/* ---------------------------------------------------------------- DER mínimo */
typedef struct { const unsigned char *p; size_t n; } cups13_der;
/* lê um TLV; devolve o conteúdo e avança 'r' */
static int der_le(cups13_der *r, unsigned char *tag, cups13_der *conteudo) {
    if (r->n < 2) return -1;
    const unsigned char *p = r->p;
    size_t n = r->n;
    *tag = p[0];
    size_t L = p[1], h = 2;
    if (L & 0x80) {
        unsigned k = L & 0x7f;
        if (!k || k > 4 || n < 2 + k) return -1;
        L = 0;
        for (unsigned i = 0; i < k; i++) L = (L << 8) | p[2 + i];
        h += k;
    }
    if (L > n - h) return -1;
    conteudo->p = p + h;
    conteudo->n = L;
    r->p += h + L;
    r->n -= h + L;
    return 0;
}
typedef struct {
    cups13_der emissor, sujeito, alg, san;
    char nao_depois[20];
} cups13_cert;
static int cert_le(const http_credential_t *c, cups13_cert *o) {
    memset(o, 0, sizeof *o);
    cups13_der r = {c->data, c->datalen}, cert, tbs, x;
    unsigned char t;
    if (der_le(&r, &t, &cert) || t != 0x30) return -1;
    if (der_le(&cert, &t, &tbs) || t != 0x30) return -1;
    cups13_der alg2;
    cups13_der resto = cert;
    if (!der_le(&resto, &t, &alg2) && t == 0x30) {
        cups13_der a = alg2, oid;
        if (!der_le(&a, &t, &oid) && t == 0x06) o->alg = oid;
    }
    if (der_le(&tbs, &t, &x)) return -1;
    if (t == 0xa0 && der_le(&tbs, &t, &x)) return -1;          /* versão; depois o serial */
    if (der_le(&tbs, &t, &x) || t != 0x30) return -1;           /* algoritmo */
    if (der_le(&tbs, &t, &o->emissor) || t != 0x30) return -1;
    cups13_der val;
    if (der_le(&tbs, &t, &val) || t != 0x30) return -1;
    cups13_der antes, depois;
    if (der_le(&val, &t, &antes) || der_le(&val, &t, &depois)) return -1;
    /* UTCTime AAMMDDhhmmssZ ou GeneralizedTime AAAAMMDDhhmmssZ -> "AAAAMMDDhhmmss" */
    if (t == 0x17 && depois.n >= 12) {
        int aa = (depois.p[0] - '0') * 10 + (depois.p[1] - '0');
        snprintf(o->nao_depois, sizeof o->nao_depois, "%04d%.10s", aa < 50 ? 2000 + aa : 1900 + aa, (const char *)depois.p + 2);
    } else if (t == 0x18 && depois.n >= 14) snprintf(o->nao_depois, sizeof o->nao_depois, "%.14s", (const char *)depois.p);
    if (der_le(&tbs, &t, &o->sujeito) || t != 0x30) return -1;
    if (der_le(&tbs, &t, &x)) return -1;                        /* chave pública */
    while (tbs.n && !der_le(&tbs, &t, &x)) {
        if (t != 0xa3) continue;
        cups13_der exts, e;
        if (der_le(&x, &t, &exts) || t != 0x30) break;
        while (exts.n && !der_le(&exts, &t, &e)) {
            cups13_der oid, v;
            if (der_le(&e, &t, &oid) || t != 0x06) continue;
            if (der_le(&e, &t, &v)) continue;
            if (t == 0x01 && der_le(&e, &t, &v)) continue;    /* crítica */
            if (oid.n == 3 && !memcmp(oid.p, "\x55\x1d\x11", 3) && t == 0x04) {
                cups13_der s = v, seq;
                if (!der_le(&s, &t, &seq) && t == 0x30) o->san = seq;
            }
        }
    }
    return 0;
}
/* atributo de um Name pelo último byte do OID 2.5.4.x (3 = CN, 10 = O) */
static int nome_attr(cups13_der nome, unsigned char id, char *out, size_t n) {
    cups13_der set, seq, oid, v;
    unsigned char t;
    *out = 0;
    while (nome.n && !der_le(&nome, &t, &set)) {
        while (set.n && !der_le(&set, &t, &seq)) {
            if (der_le(&seq, &t, &oid) || t != 0x06 || der_le(&seq, &t, &v)) continue;
            if (oid.n == 3 && oid.p[0] == 0x55 && oid.p[1] == 0x04 && oid.p[2] == id) {
                size_t k = v.n < n - 1 ? v.n : n - 1;
                memcpy(out, v.p, k);
                out[k] = 0;
                return 1;
            }
        }
    }
    return 0;
}
static long long dias_civis(int a, int m, int d) {
    a -= m <= 2;
    long long era = (a >= 0 ? a : a - 399) / 400;
    long long ae = a - era * 400;
    long long dda = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    long long dde = ae * 365 + ae / 4 - ae / 100 + dda;
    return era * 146097 + dde - 719468;
}
static time_t para_time(const char *s) {
    if (strlen(s) < 14) return 0;
    int v[6], pos[6] = {0, 4, 6, 8, 10, 12}, tam[6] = {4, 2, 2, 2, 2, 2};
    for (int i = 0; i < 6; i++) {
        v[i] = 0;
        for (int j = 0; j < tam[i]; j++) v[i] = v[i] * 10 + (s[pos[i] + j] - '0');
    }
    return (time_t)(dias_civis(v[0], v[1], v[2]) * 86400 + v[3] * 3600 + v[4] * 60 + v[5]);
}
static int casa_nome(const char *padrao, const char *nome) {
    size_t a = strlen(padrao), b = strlen(nome);
    if (a > 2 && padrao[0] == '*' && padrao[1] == '.') {
        const char *ponto = strchr(nome, '.');
        return ponto && !strcasecmp(ponto + 1, padrao + 2);
    }
    if (a == b + 1 && padrao[a - 1] == '.' && !strncasecmp(padrao, nome, b)) return 1;
    return !strcasecmp(padrao, nome);
}

/* ---------------------------------------------------------------- consultas */
int httpCredentialsAreValidForName(cups_array_t *c, const char *nome) {
    http_credential_t *x = c ? cupsArrayFirst(c) : 0;
    cups13_cert k;
    if (!x || !nome || cert_le(x, &k)) return 0;
    char cn[256];
    if (nome_attr(k.sujeito, 3, cn, sizeof cn) && casa_nome(cn, nome)) return 1;
    cups13_der s = k.san, v;
    unsigned char t;
    while (s.n && !der_le(&s, &t, &v)) {
        if (t != 0x82 || v.n >= sizeof cn) continue;           /* dNSName */
        memcpy(cn, v.p, v.n);
        cn[v.n] = 0;
        if (casa_nome(cn, nome)) return 1;
    }
    return 0;
}
time_t httpCredentialsGetExpiration(cups_array_t *c) {
    http_credential_t *x = c ? cupsArrayFirst(c) : 0;
    cups13_cert k;
    if (!x || cert_le(x, &k)) return 0;
    return para_time(k.nao_depois);
}
static const char *nome_alg(cups13_der oid) {
    /* 1.2.840.113549.1.1.x (RSA) e 1.2.840.10045.4.x (ECDSA) */
    static const unsigned char rsa[8] = {0x2a, 0x86, 0x48, 0x86, 0xf7, 0x0d, 0x01, 0x01};
    static const unsigned char ec[6] = {0x2a, 0x86, 0x48, 0xce, 0x3d, 0x04};
    if (oid.n == 9 && !memcmp(oid.p, rsa, 8)) {
        switch (oid.p[8]) {
        case 4: return "MD5WithRSAEncryption";
        case 5: return "SHA1WithRSAEncryption";
        case 10: return "RSASSA-PSS";
        case 11: return "SHA256WithRSAEncryption";
        case 12: return "SHA384WithRSAEncryption";
        case 13: return "SHA512WithRSAEncryption";
        case 14: return "SHA224WithRSAEncryption";
        }
    }
    if (oid.n == 7 && !memcmp(oid.p, ec, 6) && oid.p[6] == 1) return "SHA1WithECDSA";
    if (oid.n == 8 && !memcmp(oid.p, ec, 6) && oid.p[6] == 3) {
        switch (oid.p[7]) {
        case 1: return "SHA224WithECDSA";
        case 2: return "SHA256WithECDSA";
        case 3: return "SHA384WithECDSA";
        case 4: return "SHA512WithECDSA";
        }
    }
    return "unknown";
}
size_t httpCredentialsString(cups_array_t *c, char *buf, size_t n) {
    if (!buf || !n) return 0;
    *buf = 0;
    http_credential_t *x = c ? cupsArrayFirst(c) : 0;
    cups13_cert k;
    if (!x || cert_le(x, &k)) return 0;
    char cn[256], org[256], data[64], imp[33];
    if (!nome_attr(k.sujeito, 3, cn, sizeof cn)) snprintf(cn, sizeof cn, "unknown");
    if (!nome_attr(k.emissor, 10, org, sizeof org) && !nome_attr(k.emissor, 3, org, sizeof org)) snprintf(org, sizeof org, "unknown");
    httpGetDateString2(para_time(k.nao_depois), data, sizeof data);
    unsigned char md[16];
    cupsHashData("md5", x->data, x->datalen, md, sizeof md);
    for (int i = 0; i < 16; i++) snprintf(imp + 2 * i, 3, "%02X", md[i]);
    snprintf(buf, n, "%s (issued by %s) / %s / %s / %s", cn, org, data, nome_alg(k.alg), imp);
    return strlen(buf);
}

/* ---------------------------------------------------------------- arquivos */
static int pasta(const char *caminho, char *b, size_t n) {
    if (caminho && *caminho) { snprintf(b, n, "%s", caminho); return 1; }
    const char *h = getenv("HOME");
    if (!h || !*h) return 0;
    snprintf(b, n, "%s/.cups/ssl", h);
    return 1;
}
static int arquivo_de(const char *caminho, const char *cn, char *b, size_t n) {
    char p[1024];
    if (!cn || !*cn || strchr(cn, '/') || !pasta(caminho, p, sizeof p)) return 0;
    snprintf(b, n, "%s/%s.crt", p, cn);
    return 1;
}
int httpSaveCredentials(const char *caminho, cups_array_t *c, const char *cn) {
    char arq[1100], tmp[1110], p[1024];
    if (!c || !cupsArrayCount(c) || !arquivo_de(caminho, cn, arq, sizeof arq)) return -1;
    pasta(caminho, p, sizeof p);
    if (!caminho || !*caminho) {
        char q[1024];
        snprintf(q, sizeof q, "%s", p);
        char *barra = strrchr(q, '/');
        if (barra) { *barra = 0; mkdir(q, 0700); }
    }
    mkdir(p, 0700);
    snprintf(tmp, sizeof tmp, "%s.N", arq);
    cups_file_t *f = cupsFileOpen(tmp, "w");
    if (!f) return -1;
    for (http_credential_t *x = cupsArrayFirst(c); x; x = cupsArrayNext(c)) {
        size_t cap = (x->datalen + 2) / 3 * 4 + 4;
        char *b64 = malloc(cap);
        if (!b64) { cupsFileClose(f); unlink(tmp); return -1; }
        httpEncode64_2(b64, (int)cap, x->data, (int)x->datalen);
        cupsFilePuts(f, "-----BEGIN CERTIFICATE-----\n");
        for (size_t i = 0, L = strlen(b64); i < L; i += 64) cupsFilePrintf(f, "%.64s\n", b64 + i);
        cupsFilePuts(f, "-----END CERTIFICATE-----\n");
        free(b64);
    }
    if (cupsFileClose(f)) { unlink(tmp); return -1; }
    if (rename(tmp, arq)) { unlink(tmp); return -1; }
    return 0;
}
int httpLoadCredentials(const char *caminho, cups_array_t **out, const char *cn) {
    char arq[1100];
    if (!out) return -1;
    *out = 0;
    if (!arquivo_de(caminho, cn, arq, sizeof arq)) return -1;
    cups_file_t *f = cupsFileOpen(arq, "r");
    if (!f) return -1;
    cups_array_t *c = cupsArrayNew(0, 0);
    char linha[256];
    char *acum = 0;
    size_t n = 0, cap = 0;
    int dentro = 0;
    while (cupsFileGets(f, linha, sizeof linha)) {
        if (!strcmp(linha, "-----BEGIN CERTIFICATE-----")) { dentro = 1; n = 0; continue; }
        if (!strcmp(linha, "-----END CERTIFICATE-----")) {
            if (dentro && acum && n) {
                acum[n] = 0;
                int len = (int)n;
                char *der = malloc(n);
                if (der && httpDecode64_2(der, &len, acum) && len > 0) httpAddCredential(c, der, (size_t)len);
                free(der);
            }
            dentro = 0;
            continue;
        }
        if (!dentro) continue;
        size_t L = strlen(linha);
        if (n + L + 1 > cap) {
            cap = (n + L + 1) * 2;
            char *t = realloc(acum, cap);
            if (!t) break;
            acum = t;
        }
        memcpy(acum + n, linha, L);
        n += L;
    }
    free(acum);
    cupsFileClose(f);
    if (!cupsArrayCount(c)) { httpFreeCredentials(c); return -1; }
    *out = c;
    return 0;
}
int httpDeleteCredentials(const char *cn) {
    char arq[1100];
    if (!arquivo_de(0, cn, arq, sizeof arq)) return -1;
    return unlink(arq) ? -1 : 0;
}

/* ---------------------------------------------------------------- confiança */
http_trust_t httpCredentialsGetTrust(cups_array_t *c, const char *cn) {
    if (!c || !cupsArrayCount(c) || !cn) return HTTP_TRUST_UNKNOWN;
    http_credential_t *x = cupsArrayFirst(c);
    cups13_cert k;
    if (cert_le(x, &k)) return HTTP_TRUST_INVALID;
    time_t fim = para_time(k.nao_depois);
    if (fim && fim < time(0)) return HTTP_TRUST_EXPIRED;
    int n = cupsArrayCount(c);
    const unsigned char **ders = malloc(sizeof *ders * (size_t)n);
    unsigned *lens = malloc(sizeof *lens * (size_t)n);
    int ok = 0;
    if (ders && lens && *cn) {
        for (int i = 0; i < n; i++) {
            http_credential_t *y = cupsArrayIndex(c, i);
            ders[i] = y->data;
            lens[i] = (unsigned)y->datalen;
        }
        ok = cx_sectrust_verify(ders, lens, (unsigned)n, cn);
    }
    free(ders); free(lens);
    if (ok) return HTTP_TRUST_OK;
    /* fora da cadeia de raízes: confiança no primeiro uso, mas avisa se o certificado guardado mudou */
    cups_array_t *g = 0;
    if (!httpLoadCredentials(0, &g, cn)) {
        int igual = httpCompareCredentials(c, g);
        httpFreeCredentials(g);
        if (!igual) return HTTP_TRUST_CHANGED;
    }
    return HTTP_TRUST_OK;
}

/* ---------------------------------------------------------------- credenciais do processo */
static cups_array_t *cups13_cred_cliente;
static cups_client_cert_cb_t cups13_cb_cliente;
static void *cups13_cb_cliente_dado;
static cups_server_cert_cb_t cups13_cb_servidor;
static void *cups13_cb_servidor_dado;
static char cups13_srv_caminho[1024], cups13_srv_nome[256];

int cupsSetCredentials(cups_array_t *c) {
    if (!c || cupsArrayCount(c) < 1) return -1;
    if (cups13_cred_cliente) httpFreeCredentials(cups13_cred_cliente);
    cups13_cred_cliente = cupsArrayNew(0, 0);
    for (http_credential_t *x = cupsArrayFirst(c); x; x = cupsArrayNext(c)) httpAddCredential(cups13_cred_cliente, x->data, x->datalen);
    return 0;
}
/* guarda onde o servidor procura a identidade, como o CUPS faz; ela só seria usada num handshake TLS */
int cupsSetServerCredentials(const char *caminho, const char *cn, int auto_criar) {
    (void)auto_criar;
    if (!cn) return 0;
    snprintf(cups13_srv_caminho, sizeof cups13_srv_caminho, "%s", caminho ? caminho : "");
    snprintf(cups13_srv_nome, sizeof cups13_srv_nome, "%s", cn);
    return 1;
}
/* gerar par de chaves e certificado autoassinado precisa da geração de chave RSA/EC, que o mOS não expõe ao libcups */
int cupsMakeServerCredentials(const char *caminho, const char *cn, int nalt, const char **alt, time_t venc) {
    (void)caminho; (void)cn; (void)nalt; (void)alt; (void)venc;
    errno = ENOTSUP;
    return 0;
}
void cupsSetClientCertCB(cups_client_cert_cb_t cb, void *dado) { cups13_cb_cliente = cb; cups13_cb_cliente_dado = dado; }
void cupsSetServerCertCB(cups_server_cert_cb_t cb, void *dado) { cups13_cb_servidor = cb; cups13_cb_servidor_dado = dado; }
