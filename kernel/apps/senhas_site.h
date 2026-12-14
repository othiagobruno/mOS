/* mOS — Senhas: qual item do cofre serve a qual site (kernel/apps/scripts.c; teste de host em tools/senhas_host.c).
 * Sem includes: quem inclui já tem tolower, strstr, strchr, strncasecmp, strcmp e strlen. */
#pragma once

/* "https://usuario@www.Exemplo.com:8443/login" -> "exemplo.com"; "exemplo.com" fica como está */
static void site_norm(const char *in, char *out, int cap) {
    const char *p = strstr(in, "://");
    p = p ? p + 3 : in;
    const char *at = 0;
    for (const char *q = p; *q && *q != '/' && *q != '?' && *q != '#'; q++) if (*q == '@') at = q;
    if (at) p = at + 1;
    if (!strncasecmp(p, "www.", 4)) p += 4;
    int n = 0;
    for (; *p && *p != '/' && *p != ':' && *p != '?' && *p != '#' && n < cap - 1; p++) out[n++] = (char)tolower((unsigned char)*p);
    while (n > 0 && out[n - 1] == '.') n--;   /* "exemplo.com." */
    out[n] = 0;
}
/* o item serve ao host: mesmo domínio ou um subdomínio dele (login.exemplo.com usa o item de exemplo.com;
 * exemplo.com não usa o de login.exemplo.com, e maleexemplo.com não usa o de exemplo.com) */
static int site_match(const char *item_site, const char *host) {
    char a[128], h[128];
    site_norm(item_site, a, sizeof a);
    site_norm(host, h, sizeof h);
    if (!a[0] || !h[0]) return 0;
    if (!strcmp(a, h)) return 1;
    if (!strchr(a, '.')) return 0;   /* "com" ou "localhost": só o próprio nome, nunca os subdomínios */
    unsigned long la = strlen(a), lh = strlen(h);
    return lh > la && h[lh - la - 1] == '.' && !strcmp(h + lh - la, a);
}
