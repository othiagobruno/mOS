/*
 * mOS libSystem — as requisições IPP do libcups sobre http_t (POST application/ipp): cupsSendRequest,
 * cupsWriteRequestData, cupsGetResponse, cupsReadResponseData, cupsDo(IO|File)Request; os trabalhos
 * (create/send-document, cancel, get-jobs, print-files), get-devices, get-ppd, GET/PUT de arquivos; os destinos
 * por URI e o padrão; as opções de mídia; a administração do cupsd.conf; e cupsGet/ResolveConflicts.
 * Com http NULL o libcups usa a conexão padrão com cupsServer(): o mOS não tem cupsd, essa conexão não abre e as
 * funções devolvem o que o CUPS devolve sem servidor (NULL, 0, -1, HTTP_STATUS_SERVICE_UNAVAILABLE ou
 * IPP_STATUS_ERROR_SERVICE_UNAVAILABLE).
 */
#include "cups_onda13.h"

int cupsSetDests2(http_t *http, int n, cups_dest_t *d);
http_t *cupsConnectDest(cups_dest_t *d, unsigned flags, int msec, int *cancel, char *res, size_t reslen, cups_dest_cb_t cb, void *ud);
int cupsEnumDests(unsigned flags, int msec, int *cancel, cups_ptype_t type, cups_ptype_t mask, cups_dest_cb_t cb, void *ud);

/* ---------------------------------------------------------------- conexão padrão */
static http_t *cups13_http_padrao;
static http_t *conexao(http_t *h) {
    if (h) return h;
    if (cups13_http_padrao) return cups13_http_padrao;
    cups13_http_padrao = httpConnect2(cupsServer(), ippPort(), 0, AF_UNSPEC, (http_encryption_t)cupsEncryption(), 1, 30000, 0);
    return cups13_http_padrao;
}

/* ---------------------------------------------------------------- requisição e resposta */
http_status_t cupsSendRequest(http_t *http, ipp_t *req, const char *rec, size_t tam) {
    if (!req || !rec) return HTTP_STATUS_ERROR;
    if (!(http = conexao(http))) return HTTP_STATUS_SERVICE_UNAVAILABLE;
    /* se sobrou resposta de outro pedido, descarta */
    http_state_t e = httpGetState(http);
    if (e == HTTP_STATE_GET_SEND || e == HTTP_STATE_POST_SEND) httpFlush(http);
    for (int tentativa = 0; tentativa < 2; tentativa++) {
        httpClearFields(http);
        httpSetField(http, HTTP_FIELD_CONTENT_TYPE, "application/ipp");
        httpSetLength(http, tam);
        httpSetExpect(http, (http_status_t)0);
        if (!httpPost(http, rec)) {
            ippSetState(req, IPP_STATE_IDLE);
            ipp_state_t s;
            while ((s = ippWrite(http, req)) != IPP_STATE_DATA)
                if (s == IPP_STATE_ERROR) return HTTP_STATUS_ERROR;
            if (!tam) return HTTP_STATUS_CONTINUE;
            if (httpCheck(http)) return httpUpdate(http);
            return HTTP_STATUS_CONTINUE;
        }
        if (httpReconnect2(http, 30000, 0)) return HTTP_STATUS_SERVICE_UNAVAILABLE;
    }
    return HTTP_STATUS_ERROR;
}
http_status_t cupsWriteRequestData(http_t *http, const char *b, size_t n) {
    if (!(http = conexao(http))) return HTTP_STATUS_ERROR;
    if (httpWrite2(http, b, n) < 0) return HTTP_STATUS_ERROR;
    if (httpCheck(http)) return httpUpdate(http);
    return HTTP_STATUS_CONTINUE;
}
ipp_t *cupsGetResponse(http_t *http, const char *rec) {
    (void)rec;
    if (!(http = conexao(http))) return 0;
    http_state_t e = httpGetState(http);
    if (e != HTTP_STATE_POST_RECV && e != HTTP_STATE_POST_SEND && e != HTTP_STATE_POST) return 0;
    if (e == HTTP_STATE_POST && httpWrite2(http, "", 0) < 0) return 0;  /* fecha o corpo em pedaços */
    http_status_t st;
    do st = httpUpdate(http); while (st == HTTP_STATUS_CONTINUE);
    if (st != HTTP_STATUS_OK) { httpFlush(http); return 0; }
    ipp_t *r = ippNew();
    if (!r) return 0;
    ipp_state_t s;
    while ((s = ippRead(http, r)) != IPP_STATE_DATA)
        if (s == IPP_STATE_ERROR) { ippDelete(r); httpFlush(http); return 0; }
    return r;
}
ssize_t cupsReadResponseData(http_t *http, char *b, size_t n) {
    if (!(http = conexao(http))) return -1;
    return httpRead2(http, b, n);
}
ipp_t *cupsDoIORequest(http_t *http, ipp_t *req, const char *rec, int ent, int sai) {
    if (!req || !rec) { ippDelete(req); return 0; }
    if (!(http = conexao(http))) { ippDelete(req); return 0; }
    size_t tam = ippLength(req);
    if (ent >= 0) {
        struct stat sb;
        if (fstat(ent, &sb) || S_ISDIR(sb.st_mode)) { ippDelete(req); return 0; }
        if (S_ISREG(sb.st_mode)) tam += (size_t)sb.st_size;
        else tam = 0;                                    /* pipe: corpo em pedaços */
    }
    ipp_t *r = 0;
    for (int tentativa = 0; tentativa < 2 && !r; tentativa++) {
        http_status_t st = cupsSendRequest(http, req, rec, tam);
        if (st == HTTP_STATUS_CONTINUE && ent >= 0) {
            char b[32768];
            ssize_t k;
            lseek(ent, 0, SEEK_SET);
            while ((k = read(ent, b, sizeof b)) > 0)
                if ((st = cupsWriteRequestData(http, b, (size_t)k)) != HTTP_STATUS_CONTINUE) break;
        }
        if (st == HTTP_STATUS_CONTINUE || st == HTTP_STATUS_OK) r = cupsGetResponse(http, rec);
        /* 401 com Bearer: pede o token ao callback do cupsSetBearerTokenCB e repete uma vez */
        const char *www = httpGetField(http, HTTP_FIELD_WWW_AUTHENTICATE);
        if (r || httpGetStatus(http) != HTTP_STATUS_UNAUTHORIZED || !www || strncasecmp(www, "Bearer", 6)) break;
        char *tok = cups13_http_token(http, rec);
        if (!tok) break;
        httpSetAuthString(http, "Bearer", tok);
    }
    if (r && sai >= 0) {
        char b[32768];
        ssize_t k;
        while ((k = httpRead2(http, b, sizeof b)) > 0) if (write(sai, b, (size_t)k) != k) break;
    }
    if (r) httpFlush(http);
    ippDelete(req);
    return r;
}
ipp_t *cupsDoFileRequest(http_t *http, ipp_t *req, const char *rec, const char *arq) {
    int fd = -1;
    if (arq && (fd = open(arq, O_RDONLY)) < 0) { ippDelete(req); return 0; }
    ipp_t *r = cupsDoIORequest(http, req, rec, fd, -1);
    if (fd >= 0) close(fd);
    return r;
}
ipp_t *cupsDoRequest(http_t *http, ipp_t *req, const char *rec) { return cupsDoIORequest(http, req, rec, -1, -1); }

/* status IPP de uma resposta; sem resposta, serviço indisponível */
static ipp_status_t status_de(ipp_t *r) {
    if (!r) return IPP_STATUS_ERROR_SERVICE_UNAVAILABLE;
    ipp_status_t s = ippGetStatusCode(r);
    ippDelete(r);
    return s;
}
static void uri_impressora(char *b, size_t n, const char *nome) {
    httpAssembleURIf(HTTP_URI_CODING_ALL, b, (int)n, "ipp", 0, "localhost", ippPort(), "/printers/%s", nome ? nome : "");
}

/* ---------------------------------------------------------------- trabalhos */
int cupsCreateJob(http_t *http, const char *nome, const char *titulo, int nopc, cups_option_t *opc) {
    if (!nome) return 0;
    char uri[HTTP_MAX_URI], rec[256];
    uri_impressora(uri, sizeof uri, nome);
    snprintf(rec, sizeof rec, "/printers/%s", nome);
    ipp_t *q = ippNewRequest(IPP_OP_CREATE_JOB);
    ippAddString(q, IPP_TAG_OPERATION, IPP_TAG_URI, "printer-uri", 0, uri);
    ippAddString(q, IPP_TAG_OPERATION, IPP_TAG_NAME, "requesting-user-name", 0, cupsUser());
    if (titulo) ippAddString(q, IPP_TAG_OPERATION, IPP_TAG_NAME, "job-name", 0, titulo);
    cupsEncodeOptions2(q, nopc, opc, IPP_TAG_OPERATION);
    cupsEncodeOptions2(q, nopc, opc, IPP_TAG_JOB);
    cupsEncodeOptions2(q, nopc, opc, IPP_TAG_SUBSCRIPTION);
    ipp_t *r = cupsDoRequest(http, q, rec);
    ipp_attribute_t *a = r ? ippFindAttribute(r, "job-id", IPP_TAG_INTEGER) : 0;
    int id = a ? ippGetInteger(a, 0) : 0;
    ippDelete(r);
    return id;
}
http_status_t cupsStartDocument(http_t *http, const char *nome, int job, const char *doc, const char *fmt, int ultimo) {
    if (!nome || job < 1) return HTTP_STATUS_ERROR;
    char uri[HTTP_MAX_URI], rec[256];
    uri_impressora(uri, sizeof uri, nome);
    snprintf(rec, sizeof rec, "/printers/%s", nome);
    ipp_t *q = ippNewRequest(IPP_OP_SEND_DOCUMENT);
    ippAddString(q, IPP_TAG_OPERATION, IPP_TAG_URI, "printer-uri", 0, uri);
    ippAddInteger(q, IPP_TAG_OPERATION, IPP_TAG_INTEGER, "job-id", job);
    ippAddString(q, IPP_TAG_OPERATION, IPP_TAG_NAME, "requesting-user-name", 0, cupsUser());
    if (doc) ippAddString(q, IPP_TAG_OPERATION, IPP_TAG_NAME, "document-name", 0, doc);
    if (fmt) ippAddString(q, IPP_TAG_OPERATION, IPP_TAG_MIMETYPE, "document-format", 0, fmt);
    ippAddBoolean(q, IPP_TAG_OPERATION, "last-document", (char)ultimo);
    http_status_t st = cupsSendRequest(http, q, rec, CUPS_LENGTH_VARIABLE);
    ippDelete(q);
    return st;
}
ipp_status_t cupsFinishDocument(http_t *http, const char *nome) {
    char rec[256];
    snprintf(rec, sizeof rec, "/printers/%s", nome ? nome : "");
    return status_de(cupsGetResponse(http, rec));
}
ipp_status_t cupsCancelJob2(http_t *http, const char *nome, int job, int purgar) {
    if (job < -1 || (!nome && job == 0)) return IPP_STATUS_ERROR_INTERNAL;
    ipp_t *q = ippNewRequest(job < 0 ? IPP_OP_PURGE_JOBS : IPP_OP_CANCEL_JOB);
    char uri[HTTP_MAX_URI];
    if (nome) {
        uri_impressora(uri, sizeof uri, nome);
        ippAddString(q, IPP_TAG_OPERATION, IPP_TAG_URI, "printer-uri", 0, uri);
        ippAddInteger(q, IPP_TAG_OPERATION, IPP_TAG_INTEGER, "job-id", job);
    } else if (job > 0) {
        httpAssembleURIf(HTTP_URI_CODING_ALL, uri, sizeof uri, "ipp", 0, "localhost", ippPort(), "/jobs/%d", job);
        ippAddString(q, IPP_TAG_OPERATION, IPP_TAG_URI, "job-uri", 0, uri);
    }
    ippAddString(q, IPP_TAG_OPERATION, IPP_TAG_NAME, "requesting-user-name", 0, cupsUser());
    if (purgar && job >= 0) ippAddBoolean(q, IPP_TAG_OPERATION, "purge-jobs", 1);
    else if (!purgar && job < 0) ippAddBoolean(q, IPP_TAG_OPERATION, "purge-jobs", 0);
    return status_de(cupsDoRequest(http, q, "/jobs/"));
}
int cupsCancelJob(const char *nome, int job) { return cupsCancelJob2(0, nome, job, 0) < IPP_STATUS_REDIRECTION_OTHER_SITE; }
ipp_status_t cupsCancelDestJob(http_t *http, cups_dest_t *d, int job) {
    const char *uri = d ? cupsGetOption("printer-uri-supported", d->num_options, d->options) : 0;
    if (!uri) return IPP_STATUS_ERROR_INTERNAL;
    ipp_t *q = ippNewRequest(IPP_OP_CANCEL_JOB);
    ippAddString(q, IPP_TAG_OPERATION, IPP_TAG_URI, "printer-uri", 0, uri);
    ippAddInteger(q, IPP_TAG_OPERATION, IPP_TAG_INTEGER, "job-id", job);
    ippAddString(q, IPP_TAG_OPERATION, IPP_TAG_NAME, "requesting-user-name", 0, cupsUser());
    return status_de(cupsDoRequest(http, q, "/jobs/"));
}

static const char *const cups13_attrs_job[] = {
    "document-format", "job-id", "job-k-octets", "job-name", "job-originating-user-name", "job-printer-uri",
    "job-priority", "job-state", "time-at-completed", "time-at-creation", "time-at-processing"};
int cupsGetJobs2(http_t *http, cups_job_t **jobs, const char *nome, int meus, int quais) {
    if (!jobs) return -1;
    *jobs = 0;
    char uri[HTTP_MAX_URI];
    if (nome) uri_impressora(uri, sizeof uri, nome);
    else snprintf(uri, sizeof uri, "ipp://localhost/");
    ipp_t *q = ippNewRequest(IPP_OP_GET_JOBS);
    ippAddString(q, IPP_TAG_OPERATION, IPP_TAG_URI, "printer-uri", 0, uri);
    ippAddString(q, IPP_TAG_OPERATION, IPP_TAG_NAME, "requesting-user-name", 0, cupsUser());
    if (meus) ippAddBoolean(q, IPP_TAG_OPERATION, "my-jobs", 1);
    if (quais == CUPS_WHICHJOBS_COMPLETED) ippAddString(q, IPP_TAG_OPERATION, IPP_TAG_KEYWORD, "which-jobs", 0, "completed");
    else if (quais == CUPS_WHICHJOBS_ALL) ippAddString(q, IPP_TAG_OPERATION, IPP_TAG_KEYWORD, "which-jobs", 0, "all");
    ippAddStrings(q, IPP_TAG_OPERATION, IPP_TAG_KEYWORD, "requested-attributes",
                  (int)(sizeof cups13_attrs_job / sizeof *cups13_attrs_job), 0, cups13_attrs_job);
    ipp_t *r = cupsDoRequest(http, q, "/");
    if (!r) return -1;
    if (ippGetStatusCode(r) > IPP_STATUS_OK_CONFLICTING) { ippDelete(r); return -1; }
    int n = 0, cap = 0;
    cups_job_t *v = 0;
    ipp_attribute_t *a = ippFirstAttribute(r);
    while (a) {
        while (a && ippGetGroupTag(a) != IPP_TAG_JOB) a = ippNextAttribute(r);
        if (!a) break;
        cups_job_t j;
        memset(&j, 0, sizeof j);
        j.priority = 50;
        j.format = 0;
        const char *dest = 0, *titulo = "untitled", *usuario = 0, *fmt = "application/octet-stream";
        for (; a && ippGetGroupTag(a) == IPP_TAG_JOB; a = ippNextAttribute(r)) {
            const char *an = ippGetName(a);
            if (!an) continue;
            ipp_tag_t t = ippGetValueTag(a);
            if (!strcmp(an, "job-id") && t == IPP_TAG_INTEGER) j.id = ippGetInteger(a, 0);
            else if (!strcmp(an, "job-state") && t == IPP_TAG_ENUM) j.state = (ipp_jstate_t)ippGetInteger(a, 0);
            else if (!strcmp(an, "job-priority") && t == IPP_TAG_INTEGER) j.priority = ippGetInteger(a, 0);
            else if (!strcmp(an, "job-k-octets") && t == IPP_TAG_INTEGER) j.size = ippGetInteger(a, 0);
            else if (!strcmp(an, "time-at-completed") && t == IPP_TAG_INTEGER) j.completed_time = ippGetInteger(a, 0);
            else if (!strcmp(an, "time-at-creation") && t == IPP_TAG_INTEGER) j.creation_time = ippGetInteger(a, 0);
            else if (!strcmp(an, "time-at-processing") && t == IPP_TAG_INTEGER) j.processing_time = ippGetInteger(a, 0);
            else if (!strcmp(an, "job-printer-uri") && t == IPP_TAG_URI) {
                const char *u = ippGetString(a, 0, 0), *b = u ? strrchr(u, '/') : 0;
                dest = b ? b + 1 : u;
            } else if (!strcmp(an, "job-originating-user-name")) usuario = ippGetString(a, 0, 0);
            else if (!strcmp(an, "job-name")) titulo = ippGetString(a, 0, 0);
            else if (!strcmp(an, "document-format") && t == IPP_TAG_MIMETYPE) fmt = ippGetString(a, 0, 0);
        }
        if (!dest || !j.id) continue;
        if (n == cap) {
            cap = cap ? cap * 2 : 8;
            cups_job_t *t = realloc(v, sizeof *v * (size_t)cap);
            if (!t) break;
            v = t;
        }
        j.dest = strdup(dest);
        j.title = strdup(titulo ? titulo : "untitled");
        j.user = strdup(usuario ? usuario : "");
        j.format = strdup(fmt ? fmt : "application/octet-stream");
        v[n++] = j;
    }
    ippDelete(r);
    *jobs = v;
    return n;
}
int cupsGetJobs(cups_job_t **jobs, const char *nome, int meus, int quais) { return cupsGetJobs2(0, jobs, nome, meus, quais); }
void cupsFreeJobs(int n, cups_job_t *jobs) {
    if (!jobs) return;
    for (int i = 0; i < n; i++) { free(jobs[i].dest); free(jobs[i].title); free(jobs[i].user); free(jobs[i].format); }
    free(jobs);
}
int cupsGetClasses(char ***classes) {
    if (!classes) return 0;
    *classes = 0;
    ipp_t *q = ippNewRequest(IPP_OP_CUPS_GET_CLASSES);
    ippAddString(q, IPP_TAG_OPERATION, IPP_TAG_KEYWORD, "requested-attributes", 0, "printer-name");
    ipp_t *r = cupsDoRequest(0, q, "/");
    if (!r) return 0;
    int n = 0;
    for (ipp_attribute_t *a = ippFirstAttribute(r); a; a = ippNextAttribute(r)) {
        const char *an = ippGetName(a);
        if (!an || strcmp(an, "printer-name") || ippGetValueTag(a) != IPP_TAG_NAME) continue;
        char **t = realloc(*classes, sizeof(char *) * (size_t)(n + 1));
        if (!t) break;
        *classes = t;
        t[n++] = strdup(ippGetString(a, 0, 0));
    }
    ippDelete(r);
    return n;
}
ipp_status_t cupsGetDevices(http_t *http, int timeout, const char *incl, const char *excl, cups_device_cb_t cb, void *ud) {
    if (!cb) return IPP_STATUS_ERROR_INTERNAL;
    if (!(http = conexao(http))) return IPP_STATUS_ERROR_SERVICE_UNAVAILABLE;
    ipp_t *q = ippNewRequest(IPP_OP_CUPS_GET_DEVICES);
    if (timeout > 0) ippAddInteger(q, IPP_TAG_OPERATION, IPP_TAG_INTEGER, "timeout", timeout);
    if (incl) ippAddString(q, IPP_TAG_OPERATION, IPP_TAG_NAME, "include-schemes", 0, incl);
    if (excl) ippAddString(q, IPP_TAG_OPERATION, IPP_TAG_NAME, "exclude-schemes", 0, excl);
    ipp_t *r = cupsDoRequest(http, q, "/");
    if (!r) return IPP_STATUS_ERROR_SERVICE_UNAVAILABLE;
    const char *cl = 0, *id = 0, *info = 0, *marca = 0, *uri = 0, *local = 0;
    for (ipp_attribute_t *a = ippFirstAttribute(r);; a = ippNextAttribute(r)) {
        if (!a || !ippGetName(a)) {
            if (cl && info && uri) cb(cl, id ? id : "", info, marca ? marca : "unknown", uri, local ? local : "", ud);
            cl = id = info = marca = uri = local = 0;
            if (!a) break;
            continue;
        }
        const char *an = ippGetName(a), *v = ippGetString(a, 0, 0);
        if (!strcmp(an, "device-class")) cl = v;
        else if (!strcmp(an, "device-id")) id = v;
        else if (!strcmp(an, "device-info")) info = v;
        else if (!strcmp(an, "device-make-and-model")) marca = v;
        else if (!strcmp(an, "device-uri")) uri = v;
        else if (!strcmp(an, "device-location")) local = v;
    }
    return status_de(r);
}
int cupsPrintFiles2(http_t *http, const char *nome, int narq, const char **arqs, const char *titulo, int nopc, cups_option_t *opc) {
    if (!nome || narq < 1 || !arqs) return 0;
    int job = cupsCreateJob(http, nome, titulo, nopc, opc);
    if (job < 1) return 0;
    const char *fmt = cupsGetOption("document-format", nopc, opc);
    if (cupsGetOption("raw", nopc, opc)) fmt = "application/vnd.cups-raw";
    for (int i = 0; i < narq; i++) {
        const char *doc = strrchr(arqs[i], '/');
        doc = doc ? doc + 1 : arqs[i];
        int fd = open(arqs[i], O_RDONLY);
        if (fd < 0 || cupsStartDocument(http, nome, job, doc, fmt ? fmt : CUPS_FORMAT_AUTO, i == narq - 1) != HTTP_STATUS_CONTINUE) {
            if (fd >= 0) close(fd);
            cupsCancelJob2(http, nome, job, 0);
            return 0;
        }
        char b[32768];
        ssize_t k;
        http_status_t st = HTTP_STATUS_CONTINUE;
        while ((k = read(fd, b, sizeof b)) > 0)
            if ((st = cupsWriteRequestData(http, b, (size_t)k)) != HTTP_STATUS_CONTINUE) break;
        close(fd);
        if (st != HTTP_STATUS_CONTINUE || cupsFinishDocument(http, nome) > IPP_STATUS_OK_CONFLICTING) {
            cupsCancelJob2(http, nome, job, 0);
            return 0;
        }
    }
    return job;
}
int cupsPrintFiles(const char *nome, int narq, const char **arqs, const char *titulo, int nopc, cups_option_t *opc) {
    return cupsPrintFiles2(0, nome, narq, arqs, titulo, nopc, opc);
}

/* ---------------------------------------------------------------- arquivos do servidor */
http_status_t cupsGetFd(http_t *http, const char *rec, int fd) {
    if (!http || !rec || fd < 0) return HTTP_STATUS_ERROR;
    http_status_t st;
    for (int tentativa = 0; tentativa < 2; tentativa++) {
        httpClearFields(http);
        if (httpGet(http, rec)) { if (httpReconnect2(http, 30000, 0)) return HTTP_STATUS_ERROR; continue; }
        do st = httpUpdate(http); while (st == HTTP_STATUS_CONTINUE);
        if (st == HTTP_STATUS_OK) {
            char b[32768];
            ssize_t k;
            while ((k = httpRead2(http, b, sizeof b)) > 0) if (write(fd, b, (size_t)k) != k) return HTTP_STATUS_ERROR;
        } else httpFlush(http);
        return st;
    }
    return HTTP_STATUS_ERROR;
}
http_status_t cupsGetFile(http_t *http, const char *rec, const char *arq) {
    if (!http || !rec || !arq) return HTTP_STATUS_ERROR;
    int fd = open(arq, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return HTTP_STATUS_ERROR;
    http_status_t st = cupsGetFd(http, rec, fd);
    close(fd);
    if (st != HTTP_STATUS_OK) unlink(arq);
    return st;
}
http_status_t cupsPutFd(http_t *http, const char *rec, int fd) {
    if (!http || !rec || fd < 0) return HTTP_STATUS_ERROR;
    httpClearFields(http);
    httpSetField(http, HTTP_FIELD_TRANSFER_ENCODING, "chunked");
    httpSetExpect(http, (http_status_t)0);
    if (httpPut(http, rec)) { if (httpReconnect2(http, 30000, 0) || httpPut(http, rec)) return HTTP_STATUS_ERROR; }
    char b[32768];
    ssize_t k;
    lseek(fd, 0, SEEK_SET);
    while ((k = read(fd, b, sizeof b)) > 0) if (httpWrite2(http, b, (size_t)k) < 0) return HTTP_STATUS_ERROR;
    if (httpWrite2(http, "", 0) < 0) return HTTP_STATUS_ERROR;
    http_status_t st;
    do st = httpUpdate(http); while (st == HTTP_STATUS_CONTINUE);
    httpFlush(http);
    return st;
}
http_status_t cupsPutFile(http_t *http, const char *rec, const char *arq) {
    if (!http || !rec || !arq) return HTTP_STATUS_ERROR;
    int fd = open(arq, O_RDONLY);
    if (fd < 0) return HTTP_STATUS_ERROR;
    http_status_t st = cupsPutFd(http, rec, fd);
    close(fd);
    return st;
}
char *cupsGetServerPPD(http_t *http, const char *nome) {
    if (!nome) return 0;
    if (!(http = conexao(http))) return 0;
    char tmp[1024];
    int fd = cupsTempFd(tmp, sizeof tmp);
    if (fd < 0) return 0;
    ipp_t *q = ippNewRequest(IPP_OP_CUPS_GET_PPD);
    ippAddString(q, IPP_TAG_OPERATION, IPP_TAG_NAME, "ppd-name", 0, nome);
    ipp_t *r = cupsDoIORequest(http, q, "/", -1, fd);
    close(fd);
    if (!r || ippGetStatusCode(r) > IPP_STATUS_OK_CONFLICTING) { ippDelete(r); unlink(tmp); return 0; }
    ippDelete(r);
    return strdup(tmp);
}

/* ---------------------------------------------------------------- destinos */
/* os blocos do Clang chamam a função 'invoke' com o próprio bloco como primeiro argumento */
typedef struct { void *isa; int flags, reservado; int (*invoke)(void *bloco, unsigned flags, cups_dest_t *d); } cups13_bloco;
static int chama_bloco(void *ud, unsigned flags, cups_dest_t *d) {
    cups13_bloco *b = ud;
    return b && b->invoke ? b->invoke(b, flags, d) : 0;
}
int cupsEnumDestsBlock(unsigned flags, int msec, int *cancel, cups_ptype_t tipo, cups_ptype_t mascara, cups_dest_block_t bloco) {
    return cupsEnumDests(flags, msec, cancel, tipo, mascara, chama_bloco, bloco);
}
http_t *cupsConnectDestBlock(cups_dest_t *d, unsigned flags, int msec, int *cancel, char *rec, size_t rtam, cups_dest_block_t bloco) {
    return cupsConnectDest(d, flags, msec, cancel, rec, rtam, chama_bloco, bloco);
}
cups_dest_t *cupsGetDestWithURI(const char *nome, const char *uri) {
    if (!uri) return 0;
    char esq[32], usu[256], host[256], rec[1024];
    int porta;
    if (httpSeparateURI(HTTP_URI_CODING_ALL, uri, esq, sizeof esq, usu, sizeof usu, host, sizeof host, &porta, rec, sizeof rec) < HTTP_URI_STATUS_OK ||
        (strncmp(esq, "ipp", 3) && strncmp(esq, "http", 4)))
        return 0;
    char base[256];
    if (!nome) {
        const char *b = strrchr(rec, '/');
        if (b && b[1]) snprintf(base, sizeof base, "%s", b + 1);
        else snprintf(base, sizeof base, "%s", host);
        for (char *p = base; *p; p++) if (*p == '.' || *p == ' ' || *p == '/') *p = '_';
        nome = base;
    }
    cups_dest_t *d = calloc(1, sizeof *d);
    if (!d || !(d->name = strdup(nome))) { free(d); return 0; }
    d->num_options = cupsAddOption("device-uri", uri, d->num_options, &d->options);
    d->num_options = cupsAddOption("printer-info", nome, d->num_options, &d->options);
    return d;
}
void cupsSetDefaultDest(const char *nome, const char *inst, int n, cups_dest_t *d) {
    if (!nome || n <= 0 || !d) return;
    for (int i = 0; i < n; i++)
        d[i].is_default = d[i].name && !strcasecmp(nome, d[i].name) &&
                          ((!inst && !d[i].instance) || (inst && d[i].instance && !strcasecmp(inst, d[i].instance)));
    cupsSetDests2(0, n, d);
}
/* dinfo só nasce no cupsCopyDestInfo de um destino de verdade; sem ele não há o que mesclar nem consultar */
int cupsAddDestMediaOptions(http_t *http, cups_dest_t *d, cups_dinfo_t *info, unsigned flags, cups_size_t *t, int n, cups_option_t **o) {
    (void)http; (void)flags;
    if (!d || !info || !t || !o) return n;
    char col[1024];
    n = cupsAddOption("media", t->media, n, o);
    snprintf(col, sizeof col, "{media-size={x-dimension=%d y-dimension=%d} media-bottom-margin=%d media-left-margin=%d "
             "media-right-margin=%d media-top-margin=%d}", t->width, t->length, t->bottom, t->left, t->right, t->top);
    return cupsAddOption("media-col", col, n, o);
}
ipp_attribute_t *cupsFindDestReady(http_t *http, cups_dest_t *d, cups_dinfo_t *info, const char *opc) {
    (void)http; (void)d; (void)info; (void)opc;
    return 0;
}
int cupsCopyDestConflicts(http_t *http, cups_dest_t *d, cups_dinfo_t *info, int n, cups_option_t *o, const char *nova,
                          const char *valor, int *nconf, cups_option_t **conf, int *nres, cups_option_t **res) {
    (void)http; (void)n; (void)o;
    if (nconf) *nconf = 0;
    if (conf) *conf = 0;
    if (nres) *nres = 0;
    if (res) *res = 0;
    if (!d || !info || !nova || !valor || (nconf != 0) != (conf != 0) || (nres != 0) != (res != 0)) return -1;
    return 0;                                              /* sem restrições conhecidas, nada conflita */
}

/* ---------------------------------------------------------------- administração */
/* o CUPS 2.x não exporta mais drivers para o Samba nem gera o PPD do Windows */
char *cupsAdminCreateWindowsPPD(http_t *http, const char *dest, char *b, int n) {
    (void)http; (void)dest;
    if (b && n > 0) *b = 0;
    return 0;
}
int cupsAdminExportSamba(const char *dest, const char *ppd, const char *srv, const char *usu, const char *senha, FILE *log) {
    (void)dest; (void)ppd; (void)srv; (void)usu; (void)senha; (void)log;
    errno = ENOTSUP;
    return 0;
}
static char *pega_conf(http_t *http, char *tmp, size_t n) {
    int fd = cupsTempFd(tmp, (int)n);
    if (fd < 0) return 0;
    http_status_t st = cupsGetFd(http, "/admin/conf/cupsd.conf", fd);
    close(fd);
    if (st != HTTP_STATUS_OK) { unlink(tmp); return 0; }
    return tmp;
}
int cupsAdminGetServerSettings(http_t *http, int *n, cups_option_t **o) {
    if (!n || !o) return 0;
    *n = 0;
    *o = 0;
    if (!(http = conexao(http))) return 0;
    char tmp[1024];
    if (!pega_conf(http, tmp, sizeof tmp)) return 0;
    cups_file_t *f = cupsFileOpen(tmp, "r");
    if (!f) { unlink(tmp); return 0; }
    int compartilha = 0, debug = 0, remoto = 0, cancelar = 0, nivel = 0;
    char linha[1024];
    while (cupsFileGets(f, linha, sizeof linha)) {
        char *p = linha;
        while (*p == ' ' || *p == '\t') p++;
        if (!*p || *p == '#') continue;
        if (*p == '<') { if (!strncasecmp(p, "</", 2)) nivel--; else nivel++; continue; }
        char *v = p;
        while (*v && *v != ' ' && *v != '\t') v++;
        if (*v) *v++ = 0;
        while (*v == ' ' || *v == '\t') v++;
        if (!strcasecmp(p, "Browsing")) compartilha = !strcasecmp(v, "on") || !strcasecmp(v, "yes");
        else if (!strcasecmp(p, "LogLevel")) debug = !strncasecmp(v, "debug", 5);
        else if (!strcasecmp(p, "Port") || (!strcasecmp(p, "Listen") && strncmp(v, "localhost", 9) && strncmp(v, "/", 1))) remoto = 1;
        else if (!strcasecmp(p, "JobPrivateAccess") || !strcasecmp(p, "Require")) { if (nivel > 0 && strstr(v, "all")) cancelar = 1; }
        if (nivel == 0) *n = cupsAddOption(p, v, *n, o);
    }
    cupsFileClose(f);
    unlink(tmp);
    *n = cupsAddOption("_debug_logging", debug ? "1" : "0", *n, o);
    *n = cupsAddOption("_remote_admin", remoto ? "1" : "0", *n, o);
    *n = cupsAddOption("_remote_any", remoto ? "1" : "0", *n, o);
    *n = cupsAddOption("_share_printers", compartilha ? "1" : "0", *n, o);
    *n = cupsAddOption("_user_cancel_any", cancelar ? "1" : "0", *n, o);
    return 1;
}
int cupsAdminSetServerSettings(http_t *http, int n, cups_option_t *o) {
    if (n < 1 || !o) return 0;
    if (!(http = conexao(http))) return 0;
    char tmp[1024], novo[1024];
    if (!pega_conf(http, tmp, sizeof tmp)) return 0;
    cups_file_t *f = cupsFileOpen(tmp, "r");
    int fd = cupsTempFd(novo, sizeof novo);
    if (!f || fd < 0) { if (f) cupsFileClose(f); if (fd >= 0) close(fd); unlink(tmp); return 0; }
    const char *dbg = cupsGetOption("_debug_logging", n, o), *sh = cupsGetOption("_share_printers", n, o);
    char linha[1024];
    while (cupsFileGets(f, linha, sizeof linha)) {
        char chave[128];
        size_t k = 0;
        const char *p = linha;
        while (*p == ' ' || *p == '\t') p++;
        while (p[k] && p[k] != ' ' && p[k] != '\t' && k + 1 < sizeof chave) { chave[k] = p[k]; k++; }
        chave[k] = 0;
        const char *v = 0;
        if (dbg && !strcasecmp(chave, "LogLevel")) v = atoi(dbg) ? "debug" : "warn";
        else if (sh && !strcasecmp(chave, "Browsing")) v = atoi(sh) ? "On" : "Off";
        else if (*chave && *chave != '#' && *chave != '<') v = cupsGetOption(chave, n, o);
        char saida[1100];
        int m = v ? snprintf(saida, sizeof saida, "%s %s\n", chave, v) : snprintf(saida, sizeof saida, "%s\n", linha);
        if (write(fd, saida, (size_t)m) != m) break;
    }
    cupsFileClose(f);
    unlink(tmp);
    http_status_t st = cupsPutFd(http, "/admin/conf/cupsd.conf", fd);
    close(fd);
    unlink(novo);
    return st == HTTP_STATUS_CREATED || st == HTTP_STATUS_OK;
}
