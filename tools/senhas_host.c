/* mOS — teste de host das regras de site do Senhas (kernel/apps/senhas_site.h): o navegador guarda e preenche
 * logins pelo host da página, e um item não pode vazar para outro domínio.
 *   cc -O2 -Wall -Wextra -o /tmp/senhas_host tools/senhas_host.c && /tmp/senhas_host */
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include "../kernel/apps/senhas_site.h"

static int ok, bad;
static void check(int c, const char *what) { if (c) ok++; else { bad++; printf("FALHA: %s\n", what); } }
static void norm(const char *in, const char *want) {
    char o[128];
    site_norm(in, o, sizeof o);
    char w[256]; snprintf(w, sizeof w, "norm(%s) = %s (esperado %s)", in, o, want);
    check(!strcmp(o, want), w);
}
static void match(const char *item, const char *host, int want) {
    char w[300]; snprintf(w, sizeof w, "match(%s, %s) = %d", item, host, !want);
    check(site_match(item, host) == want, w);
}

int main(void) {
    norm("exemplo.com", "exemplo.com");
    norm("https://www.Exemplo.com/login?x=1", "exemplo.com");
    norm("http://usuario:senha@login.exemplo.com:8443/a", "login.exemplo.com");
    norm("https://exemplo.com./", "exemplo.com");
    norm("EXEMPLO.COM#frag", "exemplo.com");
    norm("https://www.", "");
    norm("", "");
    /* o @ depois da barra é do caminho, não do usuário */
    norm("https://exemplo.com/@perfil", "exemplo.com");

    match("exemplo.com", "exemplo.com", 1);
    match("exemplo.com", "www.exemplo.com", 1);
    match("exemplo.com", "login.exemplo.com", 1);
    match("https://exemplo.com/entrar", "contas.exemplo.com", 1);
    match("exemplo.com", "EXEMPLO.com", 1);
    match("login.exemplo.com", "exemplo.com", 0);
    match("exemplo.com", "maleexemplo.com", 0);
    match("exemplo.com", "exemplo.com.evil.net", 0);
    match("exemplo.com", "evil.net", 0);
    match("", "exemplo.com", 0);
    match("exemplo.com", "", 0);
    match("com", "exemplo.com", 0);   /* item com só o TLD não vale para todo .com */
    match("localhost", "localhost", 1);
    match("localhost", "a.localhost", 0);
    /* um host comprido não estoura o buffer */
    char longo[400]; memset(longo, 'a', sizeof longo - 5); strcpy(longo + sizeof longo - 5, ".com");
    match("exemplo.com", longo, 0);

    printf("senhas_host: %d verificações ok, %d falha(s)\n", ok, bad);
    return bad != 0;
}
