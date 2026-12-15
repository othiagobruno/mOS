/* mOS — teste de host do pote de cookies (kernel/net/cookies.c): Set-Cookie e Cookie pela RFC 6265 / 6265bis.
 *
 *   gcc -std=gnu11 -w -DMOS_HOST_TEST -Ikernel/include tools/cookies_host.c kernel/net/cookies.c -o /tmp/cookies_host && /tmp/cookies_host
 */
#include "kernel.h"
#include "cookies.h"
int printf(const char *fmt, ...);
void *malloc(usize n);
void *calloc(usize a, usize b);
void *realloc(void *p, usize n);
void free(void *p);
int strcmp(const char *a, const char *b);

void *kmalloc(usize n) { return malloc(n ? n : 1); }
void *kcalloc(usize a, usize b) { return calloc(a ? a : 1, b ? b : 1); }
void *krealloc(void *p, usize n) { return realloc(p, n ? n : 1); }
void kfree(void *p) { free(p); }
void kprintf(const char *fmt, ...) { (void)fmt; }

extern i64 cookie_test_now;
static int ok, bad;
#define CHECK(c, ...) do { if (c) ok++; else { bad++; printf("FALHOU %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static char hb[8192];
static const char *H(const char *url) { cookie_header(url, true, cookie_test_now, hb, sizeof hb); return hb; }
static const char *D(const char *url) { cookie_header(url, false, cookie_test_now, hb, sizeof hb); return hb; }
#define EQH(url, want) do { const char *r_ = H(url); CHECK(!strcmp(r_, want), "%s -> [%s], esperado [%s]", url, r_, want); } while (0)
#define EQD(url, want) do { const char *r_ = D(url); CHECK(!strcmp(r_, want), "doc %s -> [%s], esperado [%s]", url, r_, want); } while (0)
#define S(url, sc) cookie_store(url, sc, true, cookie_test_now)
#define SD(url, sc) cookie_store(url, sc, false, cookie_test_now)

static void datas(void) {
    struct { const char *s; long long want; } v[] = {
        { "Wed, 21 Oct 2015 07:28:00 GMT", 1445412480LL },
        { "Sunday, 06-Nov-94 08:49:37 GMT", 784111777LL },        /* RFC 850 */
        { "Sun Nov  6 08:49:37 1994", 784111777LL },              /* asctime */
        { "Thu, 01 Jan 1970 00:00:00 GMT", 0LL },
        { "Fri, 31 Dec 9999 23:59:59 GMT", 253402300799LL },
        { "Tue, 29 Feb 2028 12:00:00 GMT", 1835438400LL },
        { "Mon, 29 Feb 2027 12:00:00 GMT", -1LL },                /* 2027 não é bissexto */
        { "Wed, 31 Jun 2026 12:00:00 GMT", -1LL },
        { "Wed, 21 Oct 2015 25:28:00 GMT", -1LL },
        { "21 Oct 2015", -1LL },                                  /* sem hora */
        { "2015-10-21 07:28:00", -1LL },                          /* sem mês por nome */
        { "Wed, 21-Oct-2015 7:28:0 GMT", 1445412480LL },          /* 1 dígito vale */
        { "Wed, 21 Oct 69 07:28:00 GMT", 3149566080LL },          /* 69 → 2069 */
        { "Wed, 21 Oct 70 07:28:00 GMT", 25342080LL },            /* 70 → 1970 */
    };
    for (unsigned i = 0; i < sizeof v / sizeof v[0]; i++) {
        long long t = cookie_parse_date(v[i].s, (int)__builtin_strlen(v[i].s));
        CHECK(t == v[i].want, "data [%s] -> %lld, esperado %lld", v[i].s, t, v[i].want);
    }
}

static void basico(void) {
    cookie_clear_all();
    CHECK(S("http://ex.com/a/b/c.html", "sid=123"), "guardar sid");
    EQH("http://ex.com/a/b/x", "sid=123");
    EQH("http://ex.com/a/bb", "");               /* caminho padrão /a/b: /a/bb não casa */
    EQH("http://ex.com/a/b", "sid=123");
    EQH("http://ex.com/", "");
    EQH("http://sub.ex.com/a/b/", "");           /* host-only */
    EQH("https://ex.com/a/b/z", "sid=123");      /* sem Secure vai também no https */
    EQH("http://EX.com:8080/a/b/z?q#f", "sid=123");  /* porta não conta, host sem caixa */
    S("http://ex.com/a/b/c.html", "sid=456");    /* troca o valor */
    EQH("http://ex.com/a/b/", "sid=456");
    CHECK(cookie_count() == 1, "um só depois da troca (%d)", cookie_count());
    S("http://ex.com/", "  espaco = com espaço  ; Path=/");
    EQH("http://ex.com/", "espaco=com espaço");
    S("http://ex.com/", "semnome");              /* sem '=': nome vazio, valor "semnome" */
    EQH("http://ex.com/x", "espaco=com espaço; semnome");
    CHECK(!S("http://ex.com/", "=") , "nome e valor vazios recusados");
    CHECK(!S("http://ex.com/", "a=b\001c"), "controle recusado");
    CHECK(!S("ftp://ex.com/", "a=1"), "esquema que não é http recusado");
    CHECK(!S("about:blank", "a=1"), "about: recusado");
}

static void dominio(void) {
    cookie_clear_all();
    CHECK(S("https://www.loja.com.br/", "d=1; Domain=.loja.com.br; Path=/"), "Domain do pai");
    EQH("https://loja.com.br/", "d=1");
    EQH("https://outra.loja.com.br/x", "d=1");
    EQH("https://a.b.loja.com.br/", "d=1");
    EQH("https://xloja.com.br/", "");
    CHECK(!S("https://www.loja.com.br/", "e=1; Domain=com.br"), "sufixo público recusado");
    CHECK(!S("https://www.loja.com.br/", "e=1; Domain=br"), "TLD recusado");
    CHECK(!S("https://www.loja.com.br/", "e=1; Domain=outra.com.br"), "domínio que não cobre o host");
    CHECK(!S("https://loja.com.br/", "e=1; Domain=www.loja.com.br"), "subdomínio do host recusado");
    CHECK(S("https://usuario.github.io/", "g=1; Domain=github.io") == false, "github.io é sufixo público");
    CHECK(S("https://github.io/", "g=2; Domain=github.io"), "o próprio sufixo como host vira host-only");
    EQH("https://github.io/", "g=2");
    EQH("https://usuario.github.io/", "");
    CHECK(S("http://192.168.0.10/", "ip=1; Domain=192.168.0.10"), "IP com Domain igual");
    CHECK(!S("http://192.168.0.10/", "ip=2; Domain=168.0.10"), "IP não casa por sufixo");
    EQH("http://192.168.0.10/", "ip=1");
    CHECK(S("http://[::1]:8080/", "v6=1"), "IPv6");
    EQH("http://[::1]/", "v6=1");
    CHECK(S("http://exemplo.com./", "ponto=1"), "host com ponto final");
    EQH("http://exemplo.com/", "ponto=1");
    CHECK(cookie_clear_domain("loja.com.br") == 1, "apagar o domínio");
    EQH("https://loja.com.br/", "");
}

static void seguranca(void) {
    cookie_clear_all();
    CHECK(!S("http://ex.com/", "s=1; Secure"), "Secure por http recusado");
    CHECK(S("https://ex.com/", "s=1; Secure; Path=/"), "Secure por https");
    EQH("http://ex.com/", "");
    EQH("https://ex.com/", "s=1");
    EQH("wss://ex.com/chat", "s=1");
    CHECK(!S("http://ex.com/", "s=2; Path=/"), "http não pisa no Secure");
    CHECK(!S("http://ex.com/", "s=2; Path=/sub"), "nem num caminho coberto por ele");
    EQH("https://ex.com/", "s=1");
    CHECK(S("https://ex.com/", "h=1; HttpOnly; Path=/"), "HttpOnly");
    EQH("https://ex.com/", "s=1; h=1");
    EQD("https://ex.com/", "s=1");
    CHECK(!SD("https://ex.com/", "h=2; Path=/"), "document.cookie não troca HttpOnly");
    CHECK(!SD("https://ex.com/", "n=1; HttpOnly"), "document.cookie não cria HttpOnly");
    CHECK(SD("https://ex.com/", "js=1; path=/"), "document.cookie comum");
    EQD("https://ex.com/", "s=1; js=1");
    CHECK(!S("https://ex.com/", "__Secure-a=1"), "__Secure- sem Secure");
    CHECK(S("https://ex.com/", "__Secure-a=1; Secure"), "__Secure- com Secure");
    CHECK(!S("https://ex.com/", "__Host-b=1; Secure; Path=/; Domain=ex.com"), "__Host- com Domain");
    CHECK(!S("https://ex.com/x/y", "__Host-b=1; Secure"), "__Host- fora da raiz");
    CHECK(S("https://ex.com/x/y", "__Host-b=1; Secure; Path=/"), "__Host- certo");
    CHECK(!S("https://ex.com/", "ss=1; SameSite=None"), "SameSite=None sem Secure");
    CHECK(S("https://ex.com/", "ss=1; SameSite=None; Secure"), "SameSite=None com Secure");
}

static void validade(void) {
    cookie_clear_all();
    cookie_test_now = 1765800000;
    S("http://ex.com/", "m=1; Max-Age=60");
    S("http://ex.com/", "e=1; Expires=Wed, 21 Oct 2099 07:28:00 GMT");
    S("http://ex.com/", "v=1; Expires=Wed, 21 Oct 2015 07:28:00 GMT");   /* já venceu: nem entra */
    S("http://ex.com/", "p=1; Expires=Wed, 21 Oct 2015 07:28:00 GMT; Max-Age=100");   /* Max-Age vence */
    S("http://ex.com/", "s=1");
    EQH("http://ex.com/", "m=1; e=1; p=1; s=1");
    cookie_test_now += 61;
    EQH("http://ex.com/", "e=1; p=1; s=1");
    S("http://ex.com/", "e=; Max-Age=0");
    EQH("http://ex.com/", "p=1; s=1");
    S("http://ex.com/", "s=; Max-Age=-5");
    EQH("http://ex.com/", "p=1");
    S("http://ex.com/", "x=1; Max-Age=abc");    /* Max-Age inválido é ignorado: sessão */
    EQH("http://ex.com/", "p=1; x=1");
    cookie_test_now += 100;
    EQH("http://ex.com/", "x=1");
}

static void ordem_e_limites(void) {
    cookie_clear_all();
    S("http://ex.com/", "a=raiz; Path=/");
    cookie_test_now++;
    S("http://ex.com/", "b=fundo; Path=/x/y");
    S("http://ex.com/", "c=meio; Path=/x");
    S("http://ex.com/", "d=raiz2; Path=/");
    EQH("http://ex.com/x/y/z", "b=fundo; c=meio; a=raiz; d=raiz2");
    S("http://ex.com/", "a=raiz-nova; Path=/");   /* a troca mantém a criação: continua antes do d */
    EQH("http://ex.com/", "a=raiz-nova; d=raiz2");
    EQH("http://ex.com/x/", "c=meio; a=raiz-nova; d=raiz2");
    EQH("http://ex.com/xy", "a=raiz-nova; d=raiz2");
    cookie_clear_all();
    char sc[64], url[64];
    for (int i = 0; i < 60; i++) { snprintf(sc, sizeof sc, "k%d=%d; Path=/", i, i); S("http://lim.com/", sc); cookie_test_now++; }
    CHECK(cookie_count() == COOKIE_MAX_DOMAIN, "limite por domínio (%d)", cookie_count());
    CHECK(__builtin_strstr(H("http://lim.com/"), "k0=") == 0 && __builtin_strstr(H("http://lim.com/"), "k59=59"), "saíram os mais antigos");
    for (int i = 0; i < 10; i++) { snprintf(url, sizeof url, "http://d%d.com/", i); S(url, "z=1"); }
    CHECK(cookie_count() == COOKIE_MAX_DOMAIN + 10, "outros domínios entram (%d)", cookie_count());
    char big[COOKIE_MAX_BYTES + 16];
    memset(big, 'x', sizeof big - 1); big[0] = 'g'; big[1] = '='; big[sizeof big - 1] = 0;
    CHECK(!S("http://lim.com/", big), "cookie maior que 4096 recusado");
    char small[40];
    int n = cookie_header("http://lim.com/", true, cookie_test_now, small, sizeof small);
    CHECK(n > 0 && n < 40 && small[n - 1] != ' ' && small[n - 1] != ';', "cabeçalho cortado no último cookie inteiro [%s]", small);
}

static void persistencia(void) {
    cookie_clear_all();
    cookie_take_dirty();
    S("https://ex.com/", "sessao=1; Path=/");
    CHECK(!cookie_take_dirty(), "cookie de sessão não suja o arquivo");
    S("https://ex.com/", "fica=sim; Max-Age=3600; Path=/; Secure; HttpOnly; SameSite=Lax");
    S("https://www.ex.com/", "dom=1; Domain=ex.com; Max-Age=3600; Path=/p");
    CHECK(cookie_take_dirty(), "persistente suja");
    int len = 0;
    char *t = cookie_serialize(&len, cookie_test_now);
    CHECK(t && len > 20, "serializou");
    cookie_clear_all();
    CHECK(cookie_count() == 0, "limpou");
    CHECK(cookie_load(t, len, cookie_test_now) == 2, "carregou 2 (a sessão não foi gravada)");
    free(t);
    EQH("https://ex.com/", "fica=sim");
    EQD("https://ex.com/", "");
    EQH("http://ex.com/", "");
    EQH("https://sub.ex.com/p/q", "dom=1");
    CHECK(cookie_load("lixo\tsem\tcampos\n# comentário\n", 30, cookie_test_now) == 0, "lixo ignorado");
    t = cookie_serialize(&len, cookie_test_now + 7200);   /* depois de vencer, nada sai */
    CHECK(t && !__builtin_strstr(t, "fica"), "vencido não é gravado");
    free(t);
    char doms[8][128];
    S("http://a.com/", "x=1");
    int nd = cookie_domains(doms, 8, cookie_test_now);
    CHECK(nd == 1 && !strcmp(doms[0], "a.com"), "domínios (%d)", nd);
}

int main(void) {
    datas();
    basico();
    dominio();
    seguranca();
    validade();
    ordem_e_limites();
    persistencia();
    printf("cookies_host: %d ok, %d falha(s)\n", ok, bad);
    return bad ? 1 : 0;
}
