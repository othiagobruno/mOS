/* mOS — pote de cookies HTTP do sistema (RFC 6265 e o essencial do 6265bis), em kernel/net/cookies.c.
 * O cliente HTTP do kernel (kernel/net/http.c) manda o cabeçalho Cookie e guarda cada Set-Cookie, inclusive nos saltos
 * de redirecionamento; o document.cookie do motor web lê e grava aqui (sem os HttpOnly); o Horizonte grava os cookies
 * persistentes em ~/Biblioteca/Horizonte/cookies.tsv. Todas as funções que dependem da hora recebem `now` em segundos
 * Unix (UTC); cookie_now() dá a hora do relógio do sistema. */
#pragma once
#include "types.h"

#define COOKIE_MAX_BYTES   4096   /* nome + valor de um cookie */
#define COOKIE_MAX_DOMAIN  50     /* por domínio (o mais antigo no acesso sai) */
#define COOKIE_MAX_TOTAL   3000

i64  cookie_now(void);
/* guarda um Set-Cookie (só o valor do cabeçalho) recebido de `url`. from_http = false para document.cookie: não cria nem
 * troca cookie HttpOnly. Devolve true se o pote mudou. */
bool cookie_store(const char *url, const char *set_cookie, bool from_http, i64 now);
/* "a=1; b=2" para mandar a `url` (sem HttpOnly se !for_http). Devolve o tamanho (0 = nenhum); corta no último cookie
 * inteiro que cabe em cap. */
int  cookie_header(const char *url, bool for_http, i64 now, char *out, int cap);
int  cookie_count(void);
void cookie_clear_all(void);
int  cookie_clear_domain(const char *host);   /* apaga os do host e dos subdomínios; devolve quantos */
/* domínios distintos com cookie (para "Gerenciar Dados de Sites"); devolve quantos escreveu */
int  cookie_domains(char (*out)[128], int max, i64 now);
/* persistência: só os cookies com validade (os de sessão morrem com o sistema) */
char *cookie_serialize(int *len, i64 now);   /* kmalloc; NULL se não há o que gravar */
int  cookie_load(const char *text, int len, i64 now);   /* devolve quantos entraram */
bool cookie_take_dirty(void);   /* true uma vez depois de cada mudança nos persistentes */
/* data de cookie (RFC 6265 5.1.1) em segundos Unix; -1 se inválida */
i64  cookie_parse_date(const char *s, int n);
/* disco (kernel/net/cookies_disk.c, só no kernel): carrega o arquivo da conta da sessão na primeira chamada e quando
 * a conta muda; grava os persistentes que mudaram (no máximo a cada 2 s). Chame antes de usar a web. */
void cookies_sync(void);
void cookies_save_now(void);
