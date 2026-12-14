/* mOS — as tags de valor do formato do os_log ("%{public,bool}d", "%{darwin.errno}d", "%{bytes}ld", "%{uuid_t}.*P"...)
 * decodificadas para texto. Funções puras (só snprintf/strerror/memcpy/strcmp), incluídas pelo oslog.c e pelo teste de
 * host tools/oslog_fmt_host.c. A anotação entre chaves junta privacidade e tag; a privacidade não muda o texto aqui
 * (o mOS não esconde argumentos privados no log do sistema). */

/* a tag de uma anotação "public,uuid_t" / "private,mask.hash,bytes" / "bool": o primeiro item que não é privacidade */
static const char *oslog_tag_of(const char *annot, char *buf, size_t cap) {
    const char *p = annot;
    while (*p) {
        const char *e = p;
        while (*e && *e != ',') e++;
        size_t n = (size_t)(e - p);
        int priv = (n == 6 && !memcmp(p, "public", 6)) || (n == 7 && !memcmp(p, "private", 7)) ||
                   (n == 9 && !memcmp(p, "sensitive", 9)) || (n > 5 && !memcmp(p, "mask.", 5));
        if (!priv && n) {
            if (n >= cap) n = cap - 1;
            memcpy(buf, p, n);
            buf[n] = 0;
            return buf;
        }
        p = *e ? e + 1 : e;
    }
    buf[0] = 0;
    return buf;
}

/* "4.1 KB" (base 1000) ou "4 KiB" (base 1024), com uma casa decimal só quando ela não é zero */
static int oslog_fmt_scaled(char *out, size_t cap, unsigned long long v, int iec, const char *unit, const char *small) {
    static const char *si[] = { "", "K", "M", "G", "T", "P", "E" };
    unsigned long long base = iec ? 1024 : 1000;
    if (v < base) return snprintf(out, cap, "%llu %s", v, small);
    int k = 0;
    unsigned long long whole = v, rem = 0;
    while (whole >= base && k < 6) { rem = whole % base; whole /= base; k++; }
    unsigned tenth = (unsigned)((rem * 10 + base / 2) / base);
    if (tenth == 10) { whole++; tenth = 0; }
    if (tenth) return snprintf(out, cap, "%llu.%u %s%s%s", whole, tenth, si[k], iec ? "i" : "", unit);
    return snprintf(out, cap, "%llu %s%s%s", whole, si[k], iec ? "i" : "", unit);
}

/* dias desde 1970-01-01 para ano/mês/dia (algoritmo civil de Howard Hinnant, domínio público) */
static void oslog_civil(long long z, long long *y, unsigned *m, unsigned *d) {
    z += 719468;
    long long era = (z >= 0 ? z : z - 146096) / 146097;
    unsigned doe = (unsigned)(z - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long long yy = (long long)yoe + era * 400;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153;
    *d = doy - (153 * mp + 2) / 5 + 1;
    *m = mp < 10 ? mp + 3 : mp - 9;
    *y = yy + (*m <= 2);
}

static const char *oslog_signame(long long s) {
    static const char *n[] = { 0, "SIGHUP", "SIGINT", "SIGQUIT", "SIGILL", "SIGTRAP", "SIGABRT", "SIGEMT", "SIGFPE",
                               "SIGKILL", "SIGBUS", "SIGSEGV", "SIGSYS", "SIGPIPE", "SIGALRM", "SIGTERM", "SIGURG",
                               "SIGSTOP", "SIGTSTP", "SIGCONT", "SIGCHLD", "SIGTTIN", "SIGTTOU", "SIGIO", "SIGXCPU",
                               "SIGXFSZ", "SIGVTALRM", "SIGPROF", "SIGWINCH", "SIGINFO", "SIGUSR1", "SIGUSR2" };
    return s > 0 && s < (long long)(sizeof n / sizeof n[0]) ? n[s] : 0;
}

/* inteiro com tag; devolve o tamanho escrito, ou -1 se a tag não é conhecida (o chamador formata o número) */
static int oslog_fmt_int_tag(char *out, size_t cap, const char *tag, long long v, int is_signed) {
    unsigned long long u = (unsigned long long)v;
    if (!strcmp(tag, "bool")) return snprintf(out, cap, "%s", v ? "true" : "false");
    if (!strcmp(tag, "BOOL")) return snprintf(out, cap, "%s", v ? "YES" : "NO");
    if (!strcmp(tag, "errno") || !strcmp(tag, "darwin.errno"))
        return snprintf(out, cap, "[%lld: %s]", v, strerror((int)v));
    if (!strcmp(tag, "darwin.signal")) {
        const char *s = oslog_signame(v);
        return s ? snprintf(out, cap, "[%s]", s) : snprintf(out, cap, "[%lld]", v);
    }
    if (!strcmp(tag, "darwin.mode")) {
        static const char tipo[16] = { '?', 'p', 'c', '?', 'd', '?', 'b', '?', '-', '?', 'l', '?', 's', '?', 'w', '?' };
        char m[11];
        m[0] = tipo[(u >> 12) & 15];
        const char *rwx = "rwxrwxrwx";
        for (int i = 0; i < 9; i++) m[1 + i] = (u >> (8 - i)) & 1 ? rwx[i] : '-';
        m[10] = 0;
        return snprintf(out, cap, "%s", m);
    }
    if (!strcmp(tag, "mach.errno")) return snprintf(out, cap, "[0x%llx]", u & 0xffffffffULL);
    if (!strcmp(tag, "bytes")) return oslog_fmt_scaled(out, cap, is_signed && v < 0 ? 0 : u, 0, "B", "bytes");
    if (!strcmp(tag, "iec-bytes")) return oslog_fmt_scaled(out, cap, is_signed && v < 0 ? 0 : u, 1, "B", "bytes");
    if (!strcmp(tag, "bitrate")) return oslog_fmt_scaled(out, cap, is_signed && v < 0 ? 0 : u, 0, "bps", "bps");
    if (!strcmp(tag, "iec-bitrate")) return oslog_fmt_scaled(out, cap, is_signed && v < 0 ? 0 : u, 1, "bps", "bps");
    if (!strcmp(tag, "time_t")) {
        long long days = v >= 0 ? v / 86400 : -((-v + 86399) / 86400);
        long long secs = v - days * 86400;
        long long y; unsigned mo, d;
        oslog_civil(days, &y, &mo, &d);
        return snprintf(out, cap, "%04lld-%02u-%02u %02lld:%02lld:%02lld UTC", y, mo, d, secs / 3600, secs / 60 % 60,
                        secs % 60);
    }
    if (!strcmp(tag, "network:in_addr")) {
        unsigned w = (unsigned)u;
        const unsigned char *b = (const unsigned char *)&w;   /* in_addr em ordem de rede: os bytes como estão */
        return snprintf(out, cap, "%u.%u.%u.%u", b[0], b[1], b[2], b[3]);
    }
    return -1;
}

/* %.*P: n bytes em p, com a tag do formato */
static int oslog_fmt_ptr_tag(char *out, size_t cap, const char *tag, const unsigned char *p, unsigned n) {
    if (!p) return snprintf(out, cap, "<null>");
    if (!strcmp(tag, "uuid_t") && n == 16)
        return snprintf(out, cap, "%02X%02X%02X%02X-%02X%02X-%02X%02X-%02X%02X-%02X%02X%02X%02X%02X%02X", p[0], p[1],
                        p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13], p[14], p[15]);
    if (!strcmp(tag, "network:in6_addr") && n == 16) {
        int o = 0;
        for (int i = 0; i < 16 && (size_t)o < cap; i += 2)
            o += snprintf(out + o, cap - (size_t)o, i ? ":%x" : "%x", (unsigned)(p[i] << 8 | p[i + 1]));
        return o;
    }
    if ((!strcmp(tag, "timeval") || !strcmp(tag, "timespec")) && n == 16) {
        long long s, f;
        memcpy(&s, p, 8);
        memcpy(&f, p + 8, 8);
        return snprintf(out, cap, tag[4] == 's' ? "%lld.%09lld" : "%lld.%06lld", s, f);
    }
    /* sem tag (ou desconhecida): os bytes em hexa, até 64 */
    int o = snprintf(out, cap, "<");
    for (unsigned i = 0; i < n && i < 64 && (size_t)o + 3 < cap; i++) o += snprintf(out + o, cap - (size_t)o, "%02x", p[i]);
    if (n > 64 && (size_t)o + 4 < cap) o += snprintf(out + o, cap - (size_t)o, "...");
    if ((size_t)o + 1 < cap) o += snprintf(out + o, cap - (size_t)o, ">");
    return o;
}
