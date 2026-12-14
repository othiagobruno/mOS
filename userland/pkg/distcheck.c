/*
 * mOS — checagens da Distribution de um product archive, como o Installer da Apple as faz:
 *   <options hostArchitectures="..." rootVolumeOnly="..." allow-external-scripts="..."/>
 *   <domains enable_localSystem enable_currentUserHome enable_anywhere/>
 *   <script> ... </script>                 (JavaScript; roda antes de tudo, no escopo global)
 *   <installation-check script="..."> com <ram min-gb="..."/>
 *   <volume-check script="..."> com <allowed-os-versions><os-version min="..." before="..."/></allowed-os-versions>
 *   <choice selected="..." enabled="..." visible="..." start_*="..."> e <pkg-ref active="...">
 * A linguagem é a de userland/pkg/minijs.c. Os objetos que o Installer expõe ao script:
 *   system.version (ProductVersion, ProductBuildVersion, ProductName), system.compareVersions(a, b),
 *   system.sysctl(nome), system.log(...), system.env, system.files.fileExistsAtPath/bundleAtPath/plistAtPath,
 *   system.localizedString(chave), system.localizedStringWithFormat(fmt, ...), system.run/runOnce (só com
 *   allow-external-scripts), system.applications.fromIdentifier/fromPID/all, system.ioregistry.*;
 *   my.target (mountpoint, systemVersion, availableKilobytes, receiptForIdentifier(id)), my.result (type, title,
 *   message), my.choice (a escolha avaliada), choices.<id>.
 * system.applications enumera os processos (proc_listpids) e devolve os que rodam de dentro de um .app.
 * Limites (stub honesto, ver docs/pkg-instalador.md): system.ioregistry devolve vazio, e de um plist binário plistAtPath/bundleAtPath só leem o dicionário de
 * cima com valores simples (string, número, booleano).
 * Incluído só por userland/cli-macos/installer.c, depois de pkgengine.c.
 */
#ifndef DISTCHECK_C
#define DISTCHECK_C
#include "minijs.c"
#include <sys/statvfs.h>
#include <sys/utsname.h>
#ifdef __APPLE__
#include <sys/sysctl.h>
#include <libproc.h>
#endif

typedef struct {
    pkg_t *p;
    const char *vol;
    int allow_ext;
    jo *my, *result, *choices, *target;
    jo *strings;                                /* Resources/<idioma>.lproj/Localizable.strings do pacote */
} dhost;

/* ------------------------------------------------------------------------ versões */
/* compara versões com pontos componente a componente (10.13 < 10.13.1 < 10.14 < 11): -1, 0 ou 1 */
static int dc_cmpver(const char *a, const char *b) {
    while (*a || *b) {
        long x = 0, y = 0;
        while (*a && (*a < '0' || *a > '9') && *a != '.') a++;
        while (*b && (*b < '0' || *b > '9') && *b != '.') b++;
        x = strtol(a, (char **)&a, 10);
        y = strtol(b, (char **)&b, 10);
        if (x != y) return x < y ? -1 : 1;
        if (*a == '.') a++;
        if (*b == '.') b++;
        if (!*a && !*b) break;
    }
    return 0;
}
static int dc_sysctl_str(const char *name, char *out, size_t cap) {
#ifdef __APPLE__
    size_t n = cap;
    if (sysctlbyname(name, out, &n, 0, 0) == 0 && n > 0 && n <= cap) { out[n < cap ? n : cap - 1] = 0; return 0; }
#else
    (void)name; (void)out; (void)cap;
#endif
    return -1;
}
/* versão do sistema que roda o instalador: no mOS e no macOS, kern.osproductversion e kern.osversion */
static void dc_sysversion(char *ver, size_t vc, char *build, size_t bc) {
    if (dc_sysctl_str("kern.osproductversion", ver, vc) < 0) snprintf(ver, vc, "14.0");
    if (dc_sysctl_str("kern.osversion", build, bc) < 0) snprintf(build, bc, "23A344");
}
/* objeto SystemVersion de um volume: "/" é o sistema em execução; outro volume, o SystemVersion.plist dele */
static jv dc_version_obj(js *J, const char *vol) {
    char ver[64] = "", build[64] = "";
    if (!strcmp(vol, "/")) dc_sysversion(ver, sizeof ver, build, sizeof build);
    else {
        char pth[1300];
        snprintf(pth, sizeof pth, "%s/System/Library/CoreServices/SystemVersion.plist", vol);
        plist_file_get(pth, "ProductVersion", ver, sizeof ver);
        plist_file_get(pth, "ProductBuildVersion", build, sizeof build);
        if (!ver[0]) return jnull();
    }
    jo *o = jnewo(J);
    jset(J, o, "ProductName", jsv("macOS"));
    jset(J, o, "ProductVersion", jsv(jstr(J, ver)));
    jset(J, o, "ProductUserVisibleVersion", jsv(jstr(J, ver)));
    jset(J, o, "ProductBuildVersion", jsv(jstr(J, build)));
    return jobjv(o);
}

/* ------------------------------------------------------------------------ plist XML → valor */
static jv dc_plist_val(js *J, xnode *v) {
    if (!v) return jundef();
    if (!strcmp(v->name, "string") || !strcmp(v->name, "date") || !strcmp(v->name, "data")) return jsv(jstr(J, xtext(v)));
    if (!strcmp(v->name, "integer") || !strcmp(v->name, "real")) return jnum(strtod(xtext(v), 0));
    if (!strcmp(v->name, "true")) return jbool(1);
    if (!strcmp(v->name, "false")) return jbool(0);
    if (!strcmp(v->name, "array")) {
        jo *a = jnewarr(J);
        for (xnode *c = v->child; c; c = c->next) jarr_push(J, a, dc_plist_val(J, c));
        return jobjv(a);
    }
    if (!strcmp(v->name, "dict")) {
        jo *o = jnewo(J);
        for (xnode *k = v->child; k; k = k->next) {
            if (strcmp(k->name, "key") || !k->next) continue;
            jset(J, o, xtext(k), dc_plist_val(J, k->next));
            k = k->next;
        }
        return jobjv(o);
    }
    return jundef();
}
typedef struct { js *J; jo *o; } dc_bp_t;
static void dc_bp_cb(void *ctx, const char *k, int kind, const char *s, double num) {
    dc_bp_t *b = ctx;
    jset(b->J, b->o, k, kind == 's' ? jsv(jstr(b->J, s)) : kind == 'b' ? jbool(num != 0) : jnum(num));
}
static jv dc_read_plist(js *J, const char *path) {
    u64 n;
    u8 *d = read_file(path, &n);
    if (!d) return jnull();
    if (n >= 8 && !memcmp(d, "bplist00", 8)) {                 /* binário: o dicionário de cima, valores simples */
        dc_bp_t b = {J, jnewo(J)};
        int r = bplist_top_each(d, n, dc_bp_cb, &b);
        free(d);
        return r == 0 ? jobjv(b.o) : jnull();
    }
    xnode *x = xparse((char *)d, n);
    free(d);
    xnode *pl = xfind(x, "plist");
    jv v = jnull();
    for (xnode *c = pl ? pl->child : 0; c; c = c->next) { v = dc_plist_val(J, c); break; }
    xfree(x);
    return v;
}

/* ------------------------------------------------------------------------ system.* */
static dhost *H(js *J) { return J->host; }
static jv s_compare(js *J, jv self, jv *a, int n) {
    (void)self;
    return jnum(dc_cmpver(args(J, a, n, 0, ""), args(J, a, n, 1, "")));
}
static jv s_sysctl(js *J, jv self, jv *a, int n) {
    (void)self;
    const char *name = args(J, a, n, 0, "");
#ifdef __APPLE__
    unsigned char buf[512];
    size_t len = sizeof buf - 1;
    if (sysctlbyname(name, buf, &len, 0, 0) == 0) {
        int str = len > 0 && buf[len - 1] == 0;
        for (size_t i = 0; str && i + 1 < len; i++) if (buf[i] < 0x20 && buf[i] != '\t' && buf[i] != '\n') str = 0;
        if (len == 1 && buf[0] == 0) str = 1;
        if (str) return jsv(jstrn(J, (char *)buf, len - 1));
        if (len == 4) { int v; memcpy(&v, buf, 4); return jnum(v); }
        if (len == 8) { long long v; memcpy(&v, buf, 8); return jnum((double)v); }
        if (len == 2) { short v; memcpy(&v, buf, 2); return jnum(v); }
        if (len == 1) return jnum(buf[0]);
    }
    return jundef();
#else
    struct utsname u;
    if (!strcmp(name, "hw.machine") && uname(&u) == 0) return jsv(jstr(J, u.machine));
    if (!strcmp(name, "kern.ostype") && uname(&u) == 0) return jsv(jstr(J, u.sysname));
    return jundef();
#endif
}
static jv s_log(js *J, jv self, jv *a, int n) {
    (void)self;
    if (pk_verbose) {
        printf("installer: [script]");
        for (int i = 0; i < n; i++) printf(" %s", jtostr(J, a[i]));
        printf("\n");
    }
    return jundef();
}
static jv s_env_get(js *J, jo *o, const char *k, int *found) {
    (void)o;
    const char *v = getenv(k);
    if (!v) return jundef();
    *found = 1;
    return jsv(jstr(J, v));
}
static jv s_file_exists(js *J, jv self, jv *a, int n) {
    (void)self;
    struct stat st;
    return jbool(n > 0 && stat(jtostr(J, a[0]), &st) == 0);
}
static jv s_bundle_at(js *J, jv self, jv *a, int n) {
    (void)self;
    if (n < 1) return jnull();
    const char *p = jtostr(J, a[0]);
    char ip[1300];
    snprintf(ip, sizeof ip, "%s/Contents/Info.plist", p);
    struct stat st;
    if (stat(ip, &st) < 0) snprintf(ip, sizeof ip, "%s/Resources/Info.plist", p);   /* framework */
    if (stat(ip, &st) < 0) snprintf(ip, sizeof ip, "%s/Info.plist", p);
    jv v = dc_read_plist(J, ip);
    if (v.t != JO) return jnull();
    jset(J, v.o, "path", jsv(p));
    return v;
}
static jv s_plist_at(js *J, jv self, jv *a, int n) { (void)self; return n > 0 ? dc_read_plist(J, jtostr(J, a[0])) : jnull(); }
/* .strings antigo ("chave" = "valor"; com comentários), em UTF-8 ou UTF-16 com BOM */
static char *dc_strings_utf8(const u8 *d, u64 n, u64 *outn) {
    int le = n >= 2 && d[0] == 0xFF && d[1] == 0xFE, be = n >= 2 && d[0] == 0xFE && d[1] == 0xFF;
    char *o = malloc(n * 2 + 4);
    if (!o) return 0;
    u64 k = 0;
    if (le || be) {
        for (u64 i = 2; i + 1 < n; i += 2) {
            unsigned c = le ? (unsigned)(d[i] | d[i + 1] << 8) : (unsigned)(d[i] << 8 | d[i + 1]);
            if (c < 0x80) o[k++] = (char)c;
            else if (c < 0x800) { o[k++] = (char)(0xC0 | c >> 6); o[k++] = (char)(0x80 | (c & 63)); }
            else { o[k++] = (char)(0xE0 | c >> 12); o[k++] = (char)(0x80 | ((c >> 6) & 63)); o[k++] = (char)(0x80 | (c & 63)); }
        }
    } else {
        u64 i = n >= 3 && d[0] == 0xEF && d[1] == 0xBB && d[2] == 0xBF ? 3 : 0;
        memcpy(o, d + i, (size_t)(n - i)); k = n - i;
    }
    o[k] = 0;
    *outn = k;
    return o;
}
static const char *dc_strings_tok(js *J, const char **pp, const char *end) {
    const char *p = *pp;
    for (;;) {
        while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++;
        if (p + 1 < end && p[0] == '/' && p[1] == '*') { const char *e = strstr(p + 2, "*/"); p = e ? e + 2 : end; continue; }
        if (p + 1 < end && p[0] == '/' && p[1] == '/') { while (p < end && *p != '\n') p++; continue; }
        break;
    }
    if (p >= end) { *pp = p; return 0; }
    char *o = ja(J, (size_t)(end - p) + 1);
    size_t k = 0;
    if (*p == '"') {
        p++;
        while (p < end && *p != '"') {
            if (*p == '\\' && p + 1 < end) {
                p++;
                if (*p == 'n') o[k++] = '\n'; else if (*p == 't') o[k++] = '\t'; else if (*p == 'r') o[k++] = '\r';
                else if (*p == 'U' || *p == 'u') {
                    char h[5] = {0}; int m = 0;
                    while (m < 4 && p + 1 < end) h[m++] = *++p;
                    put_utf8(o, &k, (unsigned)strtoul(h, 0, 16));
                } else o[k++] = *p;
                p++;
                continue;
            }
            o[k++] = *p++;
        }
        if (p < end) p++;
    } else if (*p == '=' || *p == ';') o[k++] = *p++;
    else while (p < end && *p != ' ' && *p != '=' && *p != ';' && *p != '\n' && *p != '\t' && *p != '\r') o[k++] = *p++;
    o[k] = 0;
    *pp = p;
    return o;
}
static void dc_load_strings(js *J, dhost *h) {
    h->strings = jnewo(J);
    if (h->p->bundle) return;
    const char *lang = getenv("LANG");
    char pref[16] = "";
    if (lang && lang[0] && lang[1]) snprintf(pref, sizeof pref, "%.2s", lang);
    const char *cands[] = {pref[0] ? pref : "pt", "pt_BR", "pt-BR", "pt", "en", "English", "Base", 0};
    for (int i = 0; cands[i]; i++) {
        char m[128];
        snprintf(m, sizeof m, "Resources/%s.lproj/Localizable.strings", cands[i]);
        xent_t *e = xar_find(&h->p->x, m);
        if (!e) continue;
        u64 n, un;
        u8 *d = xar_read(&h->p->x, e, &n);
        if (!d) continue;
        char *u = dc_strings_utf8(d, n, &un);
        free(d);
        if (!u) continue;
        const char *p = u, *end = u + un;
        for (;;) {
            const char *k = dc_strings_tok(J, &p, end);
            if (!k) break;
            const char *eqs = dc_strings_tok(J, &p, end);
            if (!eqs) break;
            if (!strcmp(eqs, ";")) { jset(J, h->strings, k, jsv(k)); continue; }
            if (strcmp(eqs, "=")) continue;
            const char *v = dc_strings_tok(J, &p, end);
            if (!v) break;
            jset(J, h->strings, k, jsv(v));
            const char *sc = dc_strings_tok(J, &p, end);
            if (sc && strcmp(sc, ";")) { /* sem ';': segue do próximo token */ }
        }
        free(u);
        return;
    }
}
static const char *dc_loc(js *J, const char *k) { jprop *p = jown(H(J)->strings, k); return p && p->v.t == JS ? p->v.s : k; }
static jv s_localized(js *J, jv self, jv *a, int n) { (void)self; return jsv(dc_loc(J, args(J, a, n, 0, ""))); }
/* %@, %d, %i, %s, %f e %% com os argumentos em ordem; %1$@ posicional */
static jv s_localized_fmt(js *J, jv self, jv *a, int n) {
    (void)self;
    const char *f = dc_loc(J, args(J, a, n, 0, ""));
    size_t cap = strlen(f) + 1;
    for (int i = 1; i < n; i++) cap += strlen(jtostr(J, a[i]));
    char *o = ja(J, cap + 16), *q = o;
    int next = 1;
    for (const char *s = f; *s; s++) {
        if (*s != '%') { *q++ = *s; continue; }
        if (s[1] == '%') { *q++ = '%'; s++; continue; }
        const char *t = s + 1;
        int pos = 0;
        if (*t >= '1' && *t <= '9' && t[1] == '$') { pos = *t - '0'; t += 2; }
        while (*t == 'l' || *t == 'q' || (*t >= '0' && *t <= '9') || *t == '.') t++;
        if (*t == '@' || *t == 'd' || *t == 'i' || *t == 's' || *t == 'f' || *t == 'u') {
            int ix = pos ? pos : next++;
            const char *v = ix < n ? jtostr(J, a[ix]) : "";
            size_t l = strlen(v);
            memcpy(q, v, l); q += l;
            s = t;
        } else *q++ = *s;
    }
    *q = 0;
    return jsv(o);
}
static jv s_run(js *J, jv self, jv *a, int n) {
    (void)self;
    if (!H(J)->allow_ext) {
        if (pk_verbose) printf("installer: system.run recusado: a Distribution não tem allow-external-scripts\n");
        return jundef();
    }
    if (n < 1) return jundef();
    char *argv[17];
    int k = 0;
    for (int i = 0; i < n && k < 16; i++) argv[k++] = (char *)jtostr(J, a[i]);
    argv[k] = 0;
    pid_t pid;
    if (posix_spawnp(&pid, argv[0], 0, 0, argv, environ)) return jundef();
    int st = 0;
    while (waitpid(pid, &st, 0) < 0 && errno == EINTR) {}
    return jnum(WIFEXITED(st) ? WEXITSTATUS(st) : -1);
}
static jv s_null(js *J, jv self, jv *a, int n) { (void)J; (void)self; (void)a; (void)n; return jnull(); }
static jv s_empty(js *J, jv self, jv *a, int n) { (void)self; (void)a; (void)n; return jobjv(jnewarr(J)); }

/* ------------------------------------------------------------------------ system.applications */
/* Os processos vêm de proc_listpids/proc_pidpath (libproc; no mOS, a lista de processos do kernel). Um processo
 * conta como aplicativo quando o executável está em <bundle>.app/Contents/MacOS/; o dicionário traz pid,
 * processIdentifier, bundleIdentifier/CFBundleIdentifier, CFBundleName, bundlePath e executablePath. */
static jv dc_app_of(js *J, int pid) {
#ifdef __APPLE__
    char path[PROC_PIDPATHINFO_MAXSIZE];
    if (proc_pidpath(pid, path, sizeof path) <= 0) return jnull();
    char *m = strstr(path, ".app/Contents/MacOS/");
    if (!m) return jnull();
    char bundle[PROC_PIDPATHINFO_MAXSIZE], ip[PROC_PIDPATHINFO_MAXSIZE + 32], id[256] = "", nm[256] = "";
    snprintf(bundle, sizeof bundle, "%.*s", (int)(m + 4 - path), path);
    snprintf(ip, sizeof ip, "%s/Contents/Info.plist", bundle);
    if (!plist_file_get(ip, "CFBundleIdentifier", id, sizeof id)) return jnull();
    plist_file_get(ip, "CFBundleName", nm, sizeof nm);
    jo *o = jnewo(J);
    jset(J, o, "pid", jnum(pid));
    jset(J, o, "processIdentifier", jnum(pid));
    jset(J, o, "bundleIdentifier", jsv(jstr(J, id)));
    jset(J, o, "CFBundleIdentifier", jsv(jstr(J, id)));
    if (nm[0]) jset(J, o, "CFBundleName", jsv(jstr(J, nm)));
    jset(J, o, "bundlePath", jsv(jstr(J, bundle)));
    jset(J, o, "executablePath", jsv(jstr(J, path)));
    return jobjv(o);
#else
    (void)J; (void)pid;
    return jnull();
#endif
}
/* todos os aplicativos em execução; com 'id', só os desse bundle id */
static jv dc_apps(js *J, const char *id) {
    jo *r = jnewarr(J);
#ifdef __APPLE__
    int cap = 4096;
    pid_t *pids = calloc((size_t)cap, sizeof *pids);
    if (!pids) return jobjv(r);
    int bytes = proc_listpids(PROC_ALL_PIDS, 0, pids, cap * (int)sizeof *pids);
    for (int i = 0; bytes > 0 && i < bytes / (int)sizeof *pids; i++) {
        if (pids[i] <= 0) continue;
        jv a = dc_app_of(J, pids[i]);
        if (a.t != JO) continue;
        if (id && strcmp(jtostr(J, getprop(J, a, "bundleIdentifier")), id)) continue;
        jarr_push(J, r, a);
    }
    free(pids);
#else
    (void)id;
#endif
    return jobjv(r);
}
static jv s_apps_all(js *J, jv self, jv *a, int n) { (void)self; (void)a; (void)n; return dc_apps(J, 0); }
static jv s_apps_id(js *J, jv self, jv *a, int n) { (void)self; return dc_apps(J, args(J, a, n, 0, "")); }
static jv s_apps_pid(js *J, jv self, jv *a, int n) { (void)self; return n ? dc_app_of(J, (int)jtonum(J, a[0])) : jnull(); }

/* ------------------------------------------------------------------------ my.target */
static jv t_receipt(js *J, jv self, jv *a, int n) {
    (void)self;
    receipt_t r;
    memset(&r, 0, sizeof r);
    if (n < 1 || receipt_read(H(J)->vol, jtostr(J, a[0]), &r) < 0) return jnull();
    jo *o = jnewo(J);
    jset(J, o, "identifier", jsv(jstr(J, r.id)));
    jset(J, o, "version", jsv(jstr(J, r.version)));
    jset(J, o, "installDate", jnum((double)r.date));
    return jobjv(o);
}
/* clean (não instalado), installed (mesma versão), upgrade, downgrade, ou mixed */
static const char *dc_upgrade_action(dhost *h, xnode *choice) {
    int seen = 0;
    const char *res = "clean";
    for (xnode *r = choice ? choice->child : 0; r; r = r->next) {
        if (strcmp(r->name, "pkg-ref") || !xattr_of(r, "id")) continue;
        const char *id = xattr_of(r, "id"), *ver = 0;
        for (int i = 0; i < h->p->nc; i++) if (!strcmp(h->p->c[i].id, id)) ver = h->p->c[i].version;
        if (!ver) continue;
        receipt_t rc;
        memset(&rc, 0, sizeof rc);
        const char *a = "clean";
        if (receipt_read(h->vol, id, &rc) == 0) { int c = dc_cmpver(rc.version, ver); a = c == 0 ? "installed" : c < 0 ? "upgrade" : "downgrade"; }
        if (!seen) res = a; else if (strcmp(res, a)) res = "mixed";
        seen = 1;
    }
    return res;
}

static js *dc_new(dhost *h) {
    js *J = js_new();
    if (!J) return 0;
    J->host = h;
    jo *sys = jnewo(J);
    jset(J, sys, "version", dc_version_obj(J, "/"));
    jset_fn(J, sys, "compareVersions", s_compare);
    jset_fn(J, sys, "sysctl", s_sysctl);
    jset_fn(J, sys, "log", s_log);
    jset_fn(J, sys, "localizedString", s_localized);
    jset_fn(J, sys, "localizedStringWithFormat", s_localized_fmt);
    jset_fn(J, sys, "localizedStandardStringWithFormat", s_localized_fmt);
    jset_fn(J, sys, "run", s_run);
    jset_fn(J, sys, "runOnce", s_run);
    jo *env = jnewo(J);
    env->getter = s_env_get;
    jset(J, sys, "env", jobjv(env));
    jo *files = jnewo(J);
    jset_fn(J, files, "fileExistsAtPath", s_file_exists);
    jset_fn(J, files, "bundleAtPath", s_bundle_at);
    jset_fn(J, files, "plistAtPath", s_plist_at);
    jset(J, sys, "files", jobjv(files));
    jo *apps = jnewo(J);
    jset_fn(J, apps, "fromIdentifier", s_apps_id);
    jset_fn(J, apps, "fromPID", s_apps_pid);
    jset_fn(J, apps, "all", s_apps_all);
    jset(J, sys, "applications", jobjv(apps));
    jo *io = jnewo(J);
    jset_fn(J, io, "fromPath", s_null);
    jset_fn(J, io, "matchingClass", s_empty);
    jset_fn(J, io, "matchingName", s_empty);
    jset(J, sys, "ioregistry", jobjv(io));
    jset(J, J->global, "system", jobjv(sys));

    h->my = jnewo(J);
    h->target = jnewo(J);
    jset(J, h->target, "mountpoint", jsv(jstr(J, h->vol)));
    jset(J, h->target, "systemVersion", dc_version_obj(J, h->vol));
    struct statvfs sv;
    double kb = statvfs(h->vol, &sv) == 0 ? (double)sv.f_bavail * (double)sv.f_frsize / 1024.0 : 0;
    jset(J, h->target, "availableKilobytes", jnum(floor(kb)));
    jset_fn(J, h->target, "receiptForIdentifier", t_receipt);
    jset(J, h->my, "target", jobjv(h->target));
    h->result = jnewo(J);
    jset(J, h->my, "result", jobjv(h->result));
    jset(J, J->global, "my", jobjv(h->my));
    dc_load_strings(J, h);
    h->choices = jnewo(J);
    jset(J, J->global, "choices", jobjv(h->choices));
    return J;
}

/* valor de um atributo booleano: literal ou expressão JavaScript; def quando não existe */
static int dc_attr_bool(js *J, const char *v, int def, int *err) {
    if (!v) return def;
    if (!strcmp(v, "true") || !strcmp(v, "TRUE") || !strcmp(v, "yes")) return 1;
    if (!strcmp(v, "false") || !strcmp(v, "FALSE") || !strcmp(v, "no")) return 0;
    jv r;
    if (js_eval(J, v, &r) < 0) { *err = 1; return def; }
    return jtruthy(r);
}
static void dc_reset_result(js *J, dhost *h) {
    h->result = jnewo(J);
    jset(J, h->my, "result", jobjv(h->result));
}
/* mensagem do my.result depois de uma checagem que deu falso */
static void dc_result_msg(js *J, dhost *h, char *out, size_t cap, const char *def, int *fatal) {
    jv t = getprop(J, jobjv(h->result), "type"), m = getprop(J, jobjv(h->result), "message"), ti = getprop(J, jobjv(h->result), "title");
    const char *ty = t.t == JS ? t.s : "Fatal";
    *fatal = strcmp(ty, "Warning") && strcmp(ty, "Warn");
    const char *msg = m.t == JS && m.s[0] ? m.s : ti.t == JS && ti.s[0] ? ti.s : def;
    snprintf(out, cap, "%s", msg);
}

static int dc_arch_ok(const char *list) {
    struct utsname u;
    char mach[64] = "x86_64";
#ifdef __APPLE__
    if (dc_sysctl_str("hw.machine", mach, sizeof mach) < 0 && uname(&u) == 0) snprintf(mach, sizeof mach, "%s", u.machine);
#else
    if (uname(&u) == 0) snprintf(mach, sizeof mach, "%s", u.machine);
#endif
    if (!strcmp(mach, "aarch64")) snprintf(mach, sizeof mach, "arm64");
    char buf[256];
    snprintf(buf, sizeof buf, "%s", list);
    for (char *t = strtok(buf, ", "); t; t = strtok(0, ", ")) {
        if (!strcmp(t, mach)) return 1;
        if (!strcmp(mach, "x86_64") && !strcmp(t, "i386")) return 1;   /* pacotes antigos dizem i386 para Intel */
    }
    return 0;
}

/* avalia a Distribution para o volume vol. checks: 1 = instalação (scripts, opções, installation-check, volume-check
 * e escolhas); 0 = só as escolhas (-showChoicesXML). Devolve -1 com pk_err; *warn recebe avisos (não fatais). */
static int pkg_dist_eval(pkg_t *p, const char *vol, int home_target, int checks, char *warn, size_t wcap) {
    if (warn && wcap) warn[0] = 0;
    xnode *gs = pkg_dist_root(p);
    if (!gs) return 0;
    xnode *opt = xchild(gs, "options");
    dhost h;
    memset(&h, 0, sizeof h);
    h.p = p; h.vol = vol;
    const char *ae = opt ? xattr_of(opt, "allow-external-scripts") : 0;
    h.allow_ext = ae && (!strcmp(ae, "yes") || !strcmp(ae, "true"));
    if (checks && opt) {
        const char *ha = xattr_of(opt, "hostArchitectures");
        if (ha && ha[0] && !dc_arch_ok(ha)) return PKERR("o pacote é só para %s", ha);
        const char *rv = xattr_of(opt, "rootVolumeOnly");
        if (rv && !strcmp(rv, "true") && strcmp(vol, "/")) return PKERR("o pacote só instala no volume de inicialização");
    }
    xnode *dom = xchild(gs, "domains");
    if (checks && dom) {
        const char *ls = xattr_of(dom, "enable_localSystem"), *uh = xattr_of(dom, "enable_currentUserHome"), *an = xattr_of(dom, "enable_anywhere");
        int is_true_ls = ls && !strcmp(ls, "true"), is_true_uh = uh && !strcmp(uh, "true"), is_true_an = an && !strcmp(an, "true");
        if (home_target && !is_true_uh) return PKERR("o pacote não instala na pasta do usuário");
        if (!home_target && !strcmp(vol, "/") && !is_true_ls && !is_true_an && (uh || ls || an)) return PKERR("o pacote não instala no sistema");
    }
    js *J = dc_new(&h);
    if (!J) return PKERR("sem memória para os scripts da Distribution");
    int rc = 0, err = 0;
    /* <script> */
    for (xnode *s = gs->child; s; s = s->next) {
        if (strcmp(s->name, "script") || !s->text) continue;
        if (js_run(J, s->text, strlen(s->text)) < 0) { rc = PKERR("erro no script da Distribution: %s", J->err); goto out; }
    }
    if (checks) {
        /* installation-check: script e <ram min-gb> */
        xnode *ic = xchild(gs, "installation-check");
        if (ic) {
            xnode *ram = xchild(ic, "ram");
            if (ram && xattr_of(ram, "min-gb")) {
                double need = strtod(xattr_of(ram, "min-gb"), 0), have = -1;
#ifdef __APPLE__
                unsigned long long mem = 0;
                size_t ml = sizeof mem;
                if (sysctlbyname("hw.memsize", &mem, &ml, 0, 0) == 0) have = (double)mem / (1024.0 * 1024.0 * 1024.0);
#endif
                if (have >= 0 && have + 0.01 < need) { rc = PKERR("o pacote pede %.4g GB de memória", need); goto out; }
            }
            const char *sc = xattr_of(ic, "script");
            if (sc && sc[0]) {
                dc_reset_result(J, &h);
                jv r;
                if (js_eval(J, sc, &r) < 0) { rc = PKERR("erro no installation-check: %s", J->err); goto out; }
                if (!jtruthy(r)) {
                    char m[400]; int fatal;
                    dc_result_msg(J, &h, m, sizeof m, "o pacote não pode ser instalado neste computador", &fatal);
                    if (fatal) { rc = PKERR("%s", m); goto out; }
                    if (warn) snprintf(warn, wcap, "%s", m);
                }
            }
        }
        /* volume-check: allowed-os-versions e script */
        xnode *vc = xchild(gs, "volume-check");
        if (vc) {
            xnode *ao = xchild(vc, "allowed-os-versions");
            if (ao) {
                jv sv = getprop(J, jobjv(h.target), "systemVersion");
                const char *ver = sv.t == JO ? jtostr(J, getprop(J, sv, "ProductVersion")) : 0;
                int okv = 0, any = 0;
                char want[200] = "";
                for (xnode *o = ao->child; o; o = o->next) {
                    if (strcmp(o->name, "os-version")) continue;
                    any = 1;
                    const char *mn = xattr_of(o, "min"), *bf = xattr_of(o, "before");
                    if (!want[0]) snprintf(want, sizeof want, "%s%s%s%s", mn ? "macOS " : "", mn ? mn : "", bf ? " até antes de " : "", bf ? bf : "");
                    if (ver && (!mn || dc_cmpver(ver, mn) >= 0) && (!bf || dc_cmpver(ver, bf) < 0)) okv = 1;
                }
                if (any && !okv) {
                    rc = ver ? PKERR("o volume %s tem macOS %s; o pacote pede %s", vol, ver, want)
                             : PKERR("o volume %s não tem um sistema que o pacote aceite (%s)", vol, want);
                    goto out;
                }
            }
            const char *sc = xattr_of(vc, "script");
            if (sc && sc[0]) {
                dc_reset_result(J, &h);
                jv r;
                if (js_eval(J, sc, &r) < 0) { rc = PKERR("erro no volume-check: %s", J->err); goto out; }
                if (!jtruthy(r)) {
                    char m[400]; int fatal;
                    dc_result_msg(J, &h, m, sizeof m, "o pacote não pode ser instalado neste volume", &fatal);
                    if (fatal) { rc = PKERR("%s", m); goto out; }
                    if (warn && !warn[0]) snprintf(warn, wcap, "%s", m);
                }
            }
        }
    }
    /* escolhas: objetos choices.<id> com o estado inicial, depois as expressões na ordem do documento */
    jo *cobj[128];
    for (int i = 0; i < p->nch; i++) {
        choice_t *c = &p->ch[i];
        jo *o = jnewo(J);
        cobj[i] = o;
        jset(J, o, "id", jsv(jstr(J, c->id)));
        jset(J, o, "title", jsv(jstr(J, c->title)));
        jset(J, o, "packageUpgradeAction", jsv(dc_upgrade_action(&h, c->x)));
        jset(J, h.choices, c->id, jobjv(o));
    }
    static const char *const sattr[3][2] = {{"start_selected", "selected"}, {"start_enabled", "enabled"}, {"start_visible", "visible"}};
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < p->nch; i++) {
            choice_t *c = &p->ch[i];
            jset(J, h.my, "choice", jobjv(cobj[i]));
            for (int k = 0; k < 3; k++) {
                int *dst = k == 0 ? &c->sel : k == 1 ? &c->en : &c->vis;
                const char *v = xattr_of(c->x, sattr[k][pass]);
                if (pass == 0) *dst = dc_attr_bool(J, v, 1, &err);
                else if (v) *dst = dc_attr_bool(J, v, *dst, &err);
                if (err) { rc = PKERR("erro no atributo %s da escolha %s: %s", sattr[k][pass], c->id, J->err); goto out; }
                jset(J, cobj[i], sattr[k][1], jbool(*dst));
            }
        }
    }
    /* pkg-ref active */
    for (xnode *r = gs->child; r; r = r->next) {
        if (strcmp(r->name, "pkg-ref") || !xattr_of(r, "active") || !xattr_of(r, "id")) continue;
        jset(J, h.my, "choice", jundef());
        int a = dc_attr_bool(J, xattr_of(r, "active"), 1, &err);
        if (err) { rc = PKERR("erro no active do pacote %s: %s", xattr_of(r, "id"), J->err); goto out; }
        for (int i = 0; i < p->nc; i++) if (!strcmp(p->c[i].id, xattr_of(r, "id"))) p->c[i].inactive = !a;
    }
    pkg_choices_to_comps(p);
out:
    js_free(J);
    return rc;
}
#endif
