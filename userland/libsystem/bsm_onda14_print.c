/*
 * mOS libSystem — libbsm, parte 3: a impressão de tokens (au_print_tok, au_print_flags_tok, au_print_tok_xml,
 * au_print_xml_header, au_print_xml_footer) no texto do praudit do macOS: rótulo e campos separados pelo delimitador,
 * a forma crua (ids e números), a curta (nome do evento em vez da descrição), sem resolver usuários, e o XML.
 * Os formatos foram conferidos linha a linha contra o libbsm do Mac, inclusive as particularidades dele (o tid sem
 * espaço no XML dos sujeitos _ex e 64, o "<IPCipc-type", o "</group>" depois de cada gid, os dados arbitrários lidos na
 * ordem da máquina).
 */
#include "bsm_onda14.h"

struct bsm_pw { char *nome; };
void *getpwuid(bu32 uid);
void *getgrgid(bu32 gid);
const char *inet_ntop(int af, const void *src, char *dst, bu32 size);
char *ctime_r(const long *t, char *buf);

typedef struct { BFILE *f; const char *del; int raw, sfrm, xml, nores; } pr_t;

static void sai(pr_t *p, const char *s) { fputs(s, p->f); }
static void saif(pr_t *p, const char *fmt, ...) {
    char b[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    fputs(b, p->f);
}
static void del(pr_t *p) { fputs(p->del, p->f); }
/* texto do XML com as entidades */
static void sai_xml(pr_t *p, const char *s, bsize n) {
    for (bsize i = 0; i < n && s[i]; i++) {
        switch (s[i]) {
        case '&': sai(p, "&amp;"); break;
        case '<': sai(p, "&lt;"); break;
        case '>': sai(p, "&gt;"); break;
        case '"': sai(p, "&quot;"); break;
        case '\'': sai(p, "&apos;"); break;
        default: fputc(s[i], p->f);
        }
    }
}
static void sai_txt(pr_t *p, const char *s, bsize n) {
    if (!s) return;
    if (p->xml) { sai_xml(p, s, n); return; }
    for (bsize i = 0; i < n && s[i]; i++) fputc(s[i], p->f);
}
/* abre o elemento ("<nome") ou escreve o rótulo (ou o id, na forma crua) */
static void rotulo(pr_t *p, bu8 id, const char *txt, const char *xmlnome) {
    if (p->xml) { if (xmlnome) saif(p, "<%s", xmlnome); return; }
    if (p->raw) saif(p, "%u", id); else sai(p, txt);
}
/* um campo: no texto, "delimitador valor"; no XML, ' atributo="valor"' */
static const char *campo_attr;                       /* o último atributo aberto (0 = valor solto no XML) */
static void campo_ini(pr_t *p, const char *attr) {
    campo_attr = attr;
    if (!p->xml) del(p);
    else if (attr) saif(p, " %s=\"", attr);
}
static void campo_fim(pr_t *p) { if (p->xml && campo_attr) sai(p, "\""); }
static void campo_u(pr_t *p, const char *attr, const char *fmt, bu64 v) { campo_ini(p, attr); saif(p, fmt, v); campo_fim(p); }
static void campo_s(pr_t *p, const char *attr, const char *s, bsize n) { campo_ini(p, attr); sai_txt(p, s, n); campo_fim(p); }
static void fecha(pr_t *p) { if (p->xml) sai(p, " />"); }

static void usuario(pr_t *p, const char *attr, bu32 uid) {
    campo_ini(p, attr);
    struct bsm_pw *pw = (p->raw || p->nores) ? 0 : getpwuid(uid);
    if (pw && pw->nome) sai_txt(p, pw->nome, 256); else saif(p, "%u", uid);
    campo_fim(p);
}
static void grupo(pr_t *p, const char *attr, bu32 gid) {
    campo_ini(p, attr);
    struct bsm_pw *gr = (p->raw || p->nores) ? 0 : getgrgid(gid);
    if (gr && gr->nome) sai_txt(p, gr->nome, 256); else saif(p, "%u", gid);
    campo_fim(p);
}
static void ender_txt(char *b, bu32 tipo, const bu32 *a) {
    b[0] = 0;
    if (tipo == AU_IPv6) inet_ntop(30 /* AF_INET6 */, a, b, 64);
    else inet_ntop(2 /* AF_INET */, a, b, 64);
}
static void campo_ender(pr_t *p, const char *attr, bu32 tipo, const bu32 *a) {
    char b[64];
    ender_txt(b, tipo, a);
    campo_s(p, attr, b, sizeof b);
}
static bu16 ntoh16(bu16 v) { return (bu16)(v >> 8 | v << 8); }
static void campo_hora(pr_t *p, bu64 s, bu64 ms) {
    if (p->raw) { campo_u(p, "time", "%llu", s); campo_u(p, "msec", "%llu", ms); return; }
    char b[64];
    long t = (long)s;
    if (!ctime_r(&t, b)) b[0] = 0;
    bsize n = strlen(b);
    if (n && b[n - 1] == '\n') b[n - 1] = 0;
    campo_s(p, "time", b, sizeof b);
    campo_ini(p, "msec"); saif(p, " + %llu msec", ms); campo_fim(p);
}
static void campo_evento(pr_t *p, bu16 ev) {
    campo_ini(p, "event");
    char nome[AU_EVENT_NAME_MAX], desc[AU_EVENT_DESC_MAX];
    struct au_event_ent e = {0, nome, desc, 0};
    if (!p->raw && getauevnum_r(&e, ev)) sai_txt(p, p->sfrm ? e.ae_name : e.ae_desc, 256);
    else saif(p, "%u", ev);
    campo_fim(p);
}
static void campo_hex(pr_t *p, const char *attr, const bu8 *d, bsize n) {
    campo_ini(p, attr);
    sai(p, "0x");
    for (bsize i = 0; i < n; i++) saif(p, "%02x", d[i]);
    campo_fim(p);
}

/* sujeito e processo: o tid tem porta e endereço; no XML só o subject32 põe espaço entre os dois */
static void proc_campos(pr_t *p, bu32 auid, bu32 euid, bu32 egid, bu32 ruid, bu32 rgid, bu32 pid, bu32 sid,
                        bu64 porta, bu32 tipo, const bu32 *ad, int espaco) {
    usuario(p, "audit-uid", auid); usuario(p, "uid", euid); grupo(p, "gid", egid);
    usuario(p, "ruid", ruid); grupo(p, "rgid", rgid);
    campo_u(p, "pid", "%llu", pid); campo_u(p, "sid", "%llu", sid);
    char b[64];
    ender_txt(b, tipo, ad);
    if (p->xml) { saif(p, " tid=\"%llu%s", porta, espaco ? " " : ""); sai_txt(p, b, sizeof b); sai(p, "\""); }
    else { campo_u(p, 0, "%llu", porta); campo_s(p, 0, b, sizeof b); }
}

static const char *ret_txt(char *b, bsize n, bu8 st) {
    if (!st) return "success";
    snprintf(b, n, "failure : %s", au_strerror(st));
    return b;
}

void au_print_flags_tok(BFILE *outfp, tokenstr_t *tok, char *delim, int oflags) {
    if (!outfp || !tok) return;
    pr_t P = {outfp, delim ? delim : ",", oflags & AU_OFLAG_RAW, oflags & AU_OFLAG_SHORT, oflags & AU_OFLAG_XML,
              oflags & AU_OFLAG_NORESOLVE}, *p = &P;
    char b[128];
    bu8 id = tok->id;
    switch (id) {
    case AUT_HEADER32: case AUT_HEADER64: case AUT_HEADER32_EX: case AUT_HEADER64_EX: {
        int ex = id == AUT_HEADER32_EX || id == AUT_HEADER64_EX;
        bu32 size; bu8 ver; bu16 ev, mod; bu64 s, ms; bu32 tipo = 0; const bu32 *ad = 0;
        if (id == AUT_HEADER32) { size = tok->tt.hdr32.size; ver = tok->tt.hdr32.version; ev = tok->tt.hdr32.e_type; mod = tok->tt.hdr32.e_mod; s = tok->tt.hdr32.s; ms = tok->tt.hdr32.ms; }
        else if (id == AUT_HEADER64) { size = tok->tt.hdr64.size; ver = tok->tt.hdr64.version; ev = tok->tt.hdr64.e_type; mod = tok->tt.hdr64.e_mod; s = tok->tt.hdr64.s; ms = tok->tt.hdr64.ms; }
        else if (id == AUT_HEADER32_EX) { size = tok->tt.hdr32_ex.size; ver = tok->tt.hdr32_ex.version; ev = tok->tt.hdr32_ex.e_type; mod = tok->tt.hdr32_ex.e_mod; s = tok->tt.hdr32_ex.s; ms = tok->tt.hdr32_ex.ms; tipo = tok->tt.hdr32_ex.ad_type; ad = tok->tt.hdr32_ex.addr; }
        else { size = tok->tt.hdr64_ex.size; ver = tok->tt.hdr64_ex.version; ev = tok->tt.hdr64_ex.e_type; mod = tok->tt.hdr64_ex.e_mod; s = tok->tt.hdr64_ex.s; ms = tok->tt.hdr64_ex.ms; tipo = tok->tt.hdr64_ex.ad_type; ad = tok->tt.hdr64_ex.addr; }
        rotulo(p, id, ex ? "header_ex" : "header", "record");
        if (!p->xml) campo_u(p, 0, "%llu", size);
        campo_u(p, "version", "%llu", ver);
        campo_evento(p, ev);
        campo_u(p, "modifier", "%llu", mod);
        if (ex) campo_ender(p, "host", tipo, ad);
        campo_hora(p, s, ms);
        if (p->xml) sai(p, " >");
        break;
    }
    case AUT_TRAILER:
        if (p->xml) { sai(p, "</record>"); break; }
        rotulo(p, id, "trailer", 0); campo_u(p, 0, "%llu", tok->tt.trail.count);
        break;
    case AUT_ARG32: case AUT_ARG64: {
        int a64 = id == AUT_ARG64;
        rotulo(p, id, "argument", "argument");
        campo_u(p, "arg-num", "%llu", a64 ? tok->tt.arg64.no : tok->tt.arg32.no);
        campo_u(p, "value", "0x%llx", a64 ? tok->tt.arg64.val : tok->tt.arg32.val);
        campo_s(p, "desc", a64 ? tok->tt.arg64.text : tok->tt.arg32.text, a64 ? tok->tt.arg64.len : tok->tt.arg32.len);
        fecha(p);
        break;
    }
    case AUT_DATA: {
        static const char *como[] = {"binary", "octal", "decimal", "hex", "string"};
        static const char *tipo[] = {"byte", "short", "int", "int64"};
        static const int tam[] = {1, 2, 4, 8};
        au_arb_t *a = &tok->tt.arb;
        if (!p->xml) sai(p, p->raw ? "33" : "arbitrary");
        if (a->howtopr > AUP_STRING || a->bu > AUR_INT64) { if (!p->xml) del(p); break; }
        if (p->xml) saif(p, "<arbitrary print=\"%s\" type=\"%d\" count=\"%u\" >", como[a->howtopr], tam[a->bu], a->uc);
        else { del(p); sai(p, como[a->howtopr]); del(p); sai(p, tipo[a->bu]); del(p); saif(p, "%u", a->uc); del(p); }
        if (a->howtopr == AUP_STRING) sai_txt(p, (const char *)a->data, (bsize)a->uc * tam[a->bu]);
        else
            for (int i = 0; i < a->uc; i++) {
                const bu8 *d = a->data + i * tam[a->bu];
                bu64 v = 0;
                memcpy(&v, d, (bsize)tam[a->bu]);            /* os dados vão na ordem da máquina, como no macOS */
                long long sv = a->bu == AUR_BYTE ? (signed char)v : a->bu == AUR_SHORT ? (short)v : (int)(bu32)v;
                switch (a->howtopr) {
                case AUP_BINARY: sai(p, " "); fputc((int)(v & 0xff), p->f); break;   /* o byte cru, como no macOS */
                case AUP_OCTAL: saif(p, " %o", (bu32)v); break;
                case AUP_DECIMAL: saif(p, " %lld", sv); break;
                case AUP_HEX: saif(p, " %x", (bu32)v); break;
                }
            }
        if (p->xml) sai(p, "</arbitrary>");
        break;
    }
    case AUT_ATTR: case AUT_ATTR32: case AUT_ATTR64: {
        int a64 = id == AUT_ATTR64;
        rotulo(p, id, "attribute", "attribute");
        campo_u(p, "mode", "%llo", a64 ? tok->tt.attr64.mode : tok->tt.attr32.mode);
        usuario(p, "uid", a64 ? tok->tt.attr64.uid : tok->tt.attr32.uid);
        grupo(p, "gid", a64 ? tok->tt.attr64.gid : tok->tt.attr32.gid);
        campo_u(p, "fsid", "%llu", a64 ? tok->tt.attr64.fsid : tok->tt.attr32.fsid);
        campo_u(p, "nodeid", "%llu", a64 ? tok->tt.attr64.nid : tok->tt.attr32.nid);
        campo_u(p, "device", "%llu", a64 ? tok->tt.attr64.dev : tok->tt.attr32.dev);
        fecha(p);
        break;
    }
    case AUT_EXIT:
        rotulo(p, id, "exit", "exit");
        campo_u(p, "errval", "Error %llu", tok->tt.exit.status);
        campo_u(p, "retval", "%llu", tok->tt.exit.ret);
        fecha(p);
        break;
    case AUT_EXEC_ARGS: case AUT_EXEC_ENV: case AUT_CERT_HASH: case AUT_KRB5_PRINCIPAL: {
        const char *rot, *xe, *xi; bu32 n; char **v;
        if (id == AUT_EXEC_ARGS) { rot = "exec arg"; xe = "exec_args"; xi = "arg"; n = tok->tt.execarg.count; v = tok->tt.execarg.text; }
        else if (id == AUT_EXEC_ENV) { rot = "exec env"; xe = "exec_env"; xi = "env"; n = tok->tt.execenv.count; v = tok->tt.execenv.text; }
        else if (id == AUT_CERT_HASH) { rot = "cert hash"; xe = "cert_hash"; xi = "hash"; n = tok->tt.cert_hash.count; v = tok->tt.cert_hash.text; }
        else { rot = "principal"; xe = "krb5_principal"; xi = "principal"; n = tok->tt.krb5_principal.count; v = tok->tt.krb5_principal.text; }
        if (p->xml) saif(p, "<%s>", xe); else rotulo(p, id, rot, 0);
        for (bu32 i = 0; i < n; i++) {
            if (p->xml) { saif(p, "<%s>", xi); sai_txt(p, v[i], 4096); saif(p, "</%s>", xi); }
            else { del(p); sai_txt(p, v[i], 4096); }
        }
        if (p->xml) saif(p, "</%s>", xe);
        break;
    }
    case AUT_OTHER_FILE32:
        rotulo(p, id, "file", "file");
        campo_hora(p, tok->tt.file.s, tok->tt.file.ms);
        if (p->xml) { sai(p, " >"); sai_txt(p, tok->tt.file.name, tok->tt.file.len); sai(p, "</file>"); }
        else campo_s(p, 0, tok->tt.file.name, tok->tt.file.len);
        break;
    case AUT_NEWGROUPS:
        if (p->xml) sai(p, "<group>"); else rotulo(p, id, "group", 0);
        for (int i = 0; i < tok->tt.grps.no && i < AUDIT_MAX_GROUPS; i++) {
            if (p->xml) { sai(p, "<gid>"); grupo(p, 0, tok->tt.grps.list[i]); sai(p, "</gid></group>"); }
            else grupo(p, 0, tok->tt.grps.list[i]);
        }
        break;
    case AUT_IN_ADDR: case AUT_IN_ADDR_EX: {
        if (id == AUT_IN_ADDR) ender_txt(b, AU_IPv4, &tok->tt.inaddr.addr);
        else ender_txt(b, tok->tt.inaddr_ex.type, tok->tt.inaddr_ex.addr);
        if (p->xml) { sai(p, "<ip_address>"); sai_txt(p, b, sizeof b); sai(p, "</ip_address>"); }
        else { rotulo(p, id, id == AUT_IN_ADDR ? "ip addr" : "ip addr ex", 0); campo_s(p, 0, b, sizeof b); }
        break;
    }
    case AUT_IP: {
        au_ip_t *ip = &tok->tt.ip;
        rotulo(p, id, "ip", "ip");
        campo_u(p, "version", "0x%02llx", ip->version); campo_u(p, "service_type", "0x%02llx", ip->tos);
        campo_u(p, "len", "%llu", ip->len); campo_u(p, "id", "%llu", ip->id); campo_u(p, "offset", "%llu", ip->offset);
        campo_u(p, "time_to_live", "0x%02llx", ip->ttl); campo_u(p, "protocol", "0x%02llx", ip->prot);
        campo_u(p, "cksum", "%llu", ip->chksm);
        campo_ender(p, "src_addr", AU_IPv4, &ip->src); campo_ender(p, "dest_addr", AU_IPv4, &ip->dest);
        fecha(p);
        break;
    }
    case AUT_IPC: {
        static const char *nomes[] = {0, "Message IPC", "Semaphore IPC", "Shared Memory IPC"};
        bu8 t = tok->tt.ipc.type;
        rotulo(p, id, "IPC", "IPC");
        if (p->xml) {                                   /* sem espaço antes do atributo, como no macOS */
            sai(p, "ipc-type=\"");
            if (!p->raw && t >= 1 && t <= 3) sai(p, nomes[t]); else saif(p, "%u", t);
            sai(p, "\"");
        } else {
            del(p);
            if (!p->raw && t >= 1 && t <= 3) sai(p, nomes[t]); else saif(p, "%u", t);
        }
        campo_u(p, "ipc-id", "%llu", tok->tt.ipc.id);
        fecha(p);
        break;
    }
    case AUT_IPC_PERM: {
        au_ipcperm_t *ip = &tok->tt.ipcperm;
        rotulo(p, id, "IPC perm", "IPC_perm");
        usuario(p, "uid", ip->uid); grupo(p, "gid", ip->gid);
        usuario(p, "creator-uid", ip->puid); grupo(p, "creator-gid", ip->pgid);
        campo_u(p, "mode", "%llo", ip->mode); campo_u(p, "seq", "%llu", ip->seq); campo_u(p, "key", "%llu", ip->key);
        fecha(p);
        break;
    }
    case AUT_IPORT:
        if (p->xml) saif(p, "<ip_port>0x%x</ip_port>", tok->tt.iport.port);
        else { rotulo(p, id, "ip port", 0); del(p); saif(p, "0x%x", tok->tt.iport.port); }
        break;
    case AUT_OPAQUE:
        if (p->xml) { sai(p, "<opaque>"); sai(p, "0x"); for (int i = 0; i < tok->tt.opaque.size; i++) saif(p, "%02x", (bu8)tok->tt.opaque.data[i]); sai(p, "</opaque>"); }
        else { rotulo(p, id, "opaque", 0); campo_u(p, 0, "%llu", tok->tt.opaque.size); campo_hex(p, 0, (const bu8 *)tok->tt.opaque.data, tok->tt.opaque.size); }
        break;
    case AUT_PATH: case AUT_TEXT: {
        const char *s = id == AUT_PATH ? tok->tt.path.path : tok->tt.text.text;
        bsize n = id == AUT_PATH ? tok->tt.path.len : tok->tt.text.len;
        const char *nome = id == AUT_PATH ? "path" : "text";
        if (p->xml) { saif(p, "<%s>", nome); sai_txt(p, s, n); saif(p, "</%s>", nome); }
        else { rotulo(p, id, nome, 0); campo_s(p, 0, s, n); }
        break;
    }
    case AUT_ZONENAME:
        rotulo(p, id, "zone", "zone");
        campo_s(p, "name", tok->tt.zonename.zonename, tok->tt.zonename.len);
        fecha(p);
        break;
    case AUT_PROCESS32: case AUT_SUBJECT32: case AUT_PROCESS64: case AUT_SUBJECT64:
    case AUT_PROCESS32_EX: case AUT_SUBJECT32_EX: case AUT_PROCESS64_EX: case AUT_SUBJECT64_EX: {
        int proc = id == AUT_PROCESS32 || id == AUT_PROCESS64 || id == AUT_PROCESS32_EX || id == AUT_PROCESS64_EX;
        int ex = id == AUT_PROCESS32_EX || id == AUT_SUBJECT32_EX || id == AUT_PROCESS64_EX || id == AUT_SUBJECT64_EX;
        if (p->xml) saif(p, "<%s", proc ? "process" : "subject");
        else rotulo(p, id, proc ? (ex ? "process_ex" : "process") : (ex ? "subject_ex" : "subject"), 0);
        if (id == AUT_PROCESS32 || id == AUT_SUBJECT32) {
            au_proc32_t *x = &tok->tt.proc32;
            proc_campos(p, x->auid, x->euid, x->egid, x->ruid, x->rgid, x->pid, x->sid, x->tid.port, AU_IPv4, &x->tid.addr, id == AUT_SUBJECT32);
        } else if (id == AUT_PROCESS64 || id == AUT_SUBJECT64) {
            au_proc64_t *x = &tok->tt.proc64;
            proc_campos(p, x->auid, x->euid, x->egid, x->ruid, x->rgid, x->pid, x->sid, x->tid.port, AU_IPv4, &x->tid.addr, 0);
        } else if (id == AUT_PROCESS32_EX || id == AUT_SUBJECT32_EX) {
            au_proc32ex_t *x = &tok->tt.proc32_ex;
            proc_campos(p, x->auid, x->euid, x->egid, x->ruid, x->rgid, x->pid, x->sid, x->tid.port, x->tid.type, x->tid.addr, 0);
        } else {
            au_proc64ex_t *x = &tok->tt.proc64_ex;
            proc_campos(p, x->auid, x->euid, x->egid, x->ruid, x->rgid, x->pid, x->sid, x->tid.port, x->tid.type, x->tid.addr, 0);
        }
        fecha(p);
        break;
    }
    case AUT_RETURN32: case AUT_RETURN64: {
        int r64 = id == AUT_RETURN64;
        bu8 st = r64 ? tok->tt.ret64.err : tok->tt.ret32.status;
        rotulo(p, id, "return", "return");
        if (p->raw) campo_u(p, "errval", "%llu", st);
        else campo_s(p, "errval", ret_txt(b, sizeof b, st), sizeof b);
        campo_u(p, "retval", "%llu", r64 ? tok->tt.ret64.val : tok->tt.ret32.ret);
        fecha(p);
        break;
    }
    case AUT_SEQ:
        rotulo(p, id, "sequence", "sequence");
        campo_u(p, "seq-num", "%llu", tok->tt.seq.seqno);
        fecha(p);
        break;
    case AUT_SOCKET:
        rotulo(p, id, "socket", "socket");
        campo_u(p, "sock_type", "%llu", tok->tt.socket.type);
        campo_u(p, "lport", "%llu", ntoh16(tok->tt.socket.l_port));
        campo_ender(p, "laddr", AU_IPv4, &tok->tt.socket.l_addr);
        campo_u(p, "fport", "%llu", ntoh16(tok->tt.socket.r_port));
        campo_ender(p, "faddr", AU_IPv4, &tok->tt.socket.r_addr);
        fecha(p);
        break;
    case AUT_SOCKET_EX: {
        au_socket_ex32_t *s = &tok->tt.socket_ex32;
        rotulo(p, id, "socket", "socket");
        campo_u(p, "sock_dom", "0x%llx", s->domain);
        campo_u(p, "sock_type", "0x%llx", s->type);
        if (p->xml) {                                   /* no XML o remoto vem endereço antes da porta */
            campo_u(p, "lport", "0x%llx", ntoh16(s->l_port));
            campo_ender(p, "laddr", s->atype, s->l_addr);
            campo_ender(p, "faddr", s->atype, s->r_addr);
            campo_u(p, "fport", "0x%llx", ntoh16((bu16)s->r_port));
        } else {
            campo_u(p, 0, "0x%llx", ntoh16(s->l_port)); campo_ender(p, 0, s->atype, s->l_addr);
            campo_u(p, 0, "0x%llx", ntoh16((bu16)s->r_port)); campo_ender(p, 0, s->atype, s->r_addr);
        }
        fecha(p);
        break;
    }
    case AUT_SOCKINET32: case AUT_SOCKINET128: {
        au_socketinet_ex32_t *s = &tok->tt.sockinet_ex32;
        int v6 = id == AUT_SOCKINET128;
        rotulo(p, id, v6 ? "socket-inet6" : "socket-inet", v6 ? "socket-inet6" : "socket-inet");
        campo_u(p, "type", "%llu", s->family);
        campo_u(p, "port", "%llu", v6 ? s->port : ntoh16(s->port));   /* o inet6 sai como foi lido, como no macOS */
        campo_ender(p, "addr", v6 ? AU_IPv6 : AU_IPv4, s->addr);
        fecha(p);
        break;
    }
    case AUT_SOCKUNIX:
        rotulo(p, id, "socket-unix", "socket-unix");
        campo_u(p, "type", "%llu", tok->tt.sockunix.family);
        if (p->xml) sai(p, " port=\"\"");
        campo_s(p, "addr", tok->tt.sockunix.path, sizeof tok->tt.sockunix.path);
        fecha(p);
        break;
    case AUT_IDENTITY: {
        au_identity_t *d = &tok->tt.identity;
        rotulo(p, id, "identity", "identity");
        campo_u(p, "signer-type", "%llu", d->signer_type);
        campo_s(p, "signing-id", d->signing_id, d->signing_id_len);
        if (p->xml) campo_s(p, "signing-id-truncated", d->signing_id_truncated ? "yes" : "no", 4);
        else campo_s(p, 0, d->signing_id_truncated ? "truncated" : "complete", 10);
        campo_s(p, "team-id", d->team_id, d->team_id_len);
        if (p->xml) campo_s(p, "team-id-truncated", d->team_id_truncated ? "yes" : "no", 4);
        else campo_s(p, 0, d->team_id_truncated ? "truncated" : "complete", 10);
        campo_hex(p, "cdhash", d->cdhash, d->cdhash_len);
        fecha(p);
        break;
    }
    default:                                          /* desconhecido: só no texto, com os bytes em hex */
        if (p->xml) break;
        sai(p, "unknown");
        campo_hex(p, 0, (const bu8 *)tok->tt.invalid.data, tok->tt.invalid.length);
        break;
    }
}
void au_print_tok(BFILE *outfp, tokenstr_t *tok, char *delim, char raw, char sfrm) {
    au_print_flags_tok(outfp, tok, delim, (raw ? AU_OFLAG_RAW : 0) | (sfrm ? AU_OFLAG_SHORT : 0));
}
void au_print_tok_xml(BFILE *outfp, tokenstr_t *tok, char *delim, char raw, char sfrm) {
    au_print_flags_tok(outfp, tok, delim, AU_OFLAG_XML | (raw ? AU_OFLAG_RAW : 0) | (sfrm ? AU_OFLAG_SHORT : 0));
}
void au_print_xml_header(BFILE *outfp) { fputs("<?xml version='1.0' encoding='UTF-8'?>\n<audit>\n", outfp); }
void au_print_xml_footer(BFILE *outfp) { fputs("</audit>\n", outfp); }
